#include "DuelProviders.h"
#include "AntiLifegainDuel.h"
#include "BreachingDragonstormDuel.h"
#include "BurnDuel.h"
#include "CreatureGivingDuel.h"
#include "CritterLifegainDuel.h"
#include "CycloneDuel.h"
#include "DragonsDuel.h"
#include "EnchantedEveningDuel.h"
#include "GiantsDuel.h"
#include "LandfallElementalsDuel.h"
#include "MerfolkDuel.h"
#include "MillDuel.h"
#include "ModernRwBurnDuel.h"
#include "OneDropBurnDuel.h"
#include "PreventDamageDuel.h"
#include "SpiritsDuel.h"
#include "StompyDuel.h"
#include "../../cards/CardDatabase.h"
#include "../../core/SubtypeRegistry.h"
#include "../../deck/DeckLoader.h"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <mutex>
#include <set>
#include <typeindex>
#include <typeinfo>
#include <vector>

namespace duelprov
{
namespace
{
// ---- the opponent profile's card classes (OpponentProfile.h) ----

// Mass CREATURE removal: one card that can remove or shrink several opposing creatures at once. The Toxic Deluge param
// joins this list when WP13 implements the card (today it carries only goldfish_inert, so Unpredictable Cyclone's two
// Deluges do not count yet). Reverent Silence's destroy-all-enchantments is an ENCHANTMENT sweeper: recorded separately
// and kept out of has_sweepers (ruling 6's "sweepers" are what Ghalta's held-back creatures dodge).
bool IsCreatureSweeper(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (p.damage_all_creatures > 0 || p.damage_all_creatures_count_creatures || p.bounce_all_creatures
        || p.x_damage_each_creature_and_player || p.ping_all_amount > 0 || p.etb_opp_creatures_debuff > 0
        || p.exile_all_permanents_hands_graveyards)
    { return true; }
    for (const auto& la : p.loyalty_abilities)
    {
        if (la.effect == "exile_all_opponent_artifacts_creatures") { return true; }   // Ajani, Strength of the Pride's 0
    }
    return false;
}

// Removal that does NOT put the creature into a graveyard: exile (Swords / Path: the removal template without a destroy
// clause; Oblivion Ring; Parallax Wave; Skyclave Apparition; Ulamog's cast trigger; Ajani's 0) or a tuck (Unexpectedly
// Absent). Ruling 7's point is the graveyard ("so that Worldspine Wurm is not so great"), so a tuck counts.
bool IsExileRemoval(const CardDefinition& d)
{
    const CardParams& p = d.params;
    // The removal template's no-destroy-clause case is Swords / Path. A removal-template card whose effect is a destroy
    // mode (Drown in the Loch) or a bounce (Sink into Stupor) is not exile.
    if (d.tmpl == CardTemplate::Removal && p.destroy_target_creature_max_mv == 0
        && !p.modal_counter_or_destroy_by_controller_graveyard && !p.bounce_opponent_nonland_permanent
        && !p.bounce_target_spell)
    { return true; }
    if (p.etb_exile_nonland_until_leaves || p.fade_exile_target_creature || p.etb_exile_opp_nonland_nontoken_max_mv >= 0
        || p.cast_trigger_exile_target_permanents > 0 || p.tuck_to_library)
    { return true; }
    for (const auto& la : p.loyalty_abilities)
    {
        if (la.effect == "exile_all_opponent_artifacts_creatures") { return true; }
    }
    return false;
}

bool IsAura(const Card& c)
{
    static const std::uint16_t aura = SubtypeRegistry::Instance().Id("Aura");
    return aura != SubtypeRegistry::kNone && c.m_subtypes.HasId(aura);
}

// ---- the registry: goldfish provider type -> its duel class ----

using Factory = std::unique_ptr<DecisionProvider> (*)(const OpponentProfile&);
template <class D>
std::unique_ptr<DecisionProvider> Make(const OpponentProfile& p) { return std::make_unique<D>(p); }

struct Reg { std::type_index goldfish; Factory make; };
const std::vector<Reg>& Registry()
{
    static const std::vector<Reg> r = {
        { typeid(AntiLifegainProvider),         &Make<AntiLifegainDuel> },
        { typeid(BreachingDragonstormProvider), &Make<BreachingDragonstormDuel> },
        { typeid(BurnProvider),                 &Make<BurnDuel> },
        { typeid(CreatureGivingProvider),       &Make<CreatureGivingDuel> },
        { typeid(CritterLifegainProvider),      &Make<CritterLifegainDuel> },
        { typeid(CycloneProvider),              &Make<CycloneDuel> },
        { typeid(DragonsProvider),              &Make<DragonsDuel> },
        { typeid(EnchantedEveningProvider),     &Make<EnchantedEveningDuel> },
        { typeid(GiantsProvider),               &Make<GiantsDuel> },
        { typeid(LandfallElementalsProvider),   &Make<LandfallElementalsDuel> },
        { typeid(MerfolkProvider),              &Make<MerfolkDuel> },
        { typeid(MillProvider),                 &Make<MillDuel> },
        { typeid(ModernRwBurnProvider),         &Make<ModernRwBurnDuel> },
        { typeid(OneDropBurnProvider),          &Make<OneDropBurnDuel> },
        { typeid(PreventDamageProvider),        &Make<PreventDamageDuel> },
        { typeid(SpiritsProvider),              &Make<SpiritsDuel> },
        { typeid(StompyProvider),               &Make<StompyDuel> },
    };
    return r;
}

struct Interned
{
    std::type_index goldfish;
    OpponentProfile opp;
    std::unique_ptr<DecisionProvider> prov;
};
std::mutex g_mx;
std::vector<Interned>& Pool() { static std::vector<Interned> v; return v; }   // never shrinks: pointers stay valid
}  // namespace

OpponentProfile DeriveOpponentProfile(const Decklist& opp, const DecisionProvider* opp_duel)
{
    OpponentProfile r;
    const CardDatabase& db = CardDatabase::Instance();
    bool wave = false, opal = false, animator = false;
    for (const Card& c : opp.mainboard)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d != nullptr && d->params.static_animate_other_nonaura_enchantments_mv) { animator = true; }
    }
    for (const Card& c : opp.mainboard)
    {
        const CardDefinition* d = db.LookupCached(c);
        {
            const std::string nm = c.m_name.str();
            auto it = std::find_if(r.decklist.begin(), r.decklist.end(), [&](const auto& e) { return e.first == nm; });
            if (it == r.decklist.end()) { r.decklist.emplace_back(nm, 1); } else { ++it->second; }
        }
        if (d == nullptr) { continue; }
        const Card& k = d->card;
        const CardParams& p = d->params;
        if (p.fade_exile_target_creature) { wave = true; }
        if (p.static_animate_other_nonaura_enchantments_mv) { opal = true; }
        if (IsCreatureSweeper(*d)) { ++r.creature_sweepers; }
        if (p.destroy_all_enchantments) { ++r.enchantment_sweepers; }
        if (IsExileRemoval(*d)) { ++r.exile_removal_cards; }
        if (k.IsLand()) { continue; }
        // A body: a printed creature, or a non-Aura enchantment an in-deck Opalescence animates (P/T = its MV). An
        // Opalescence counts too: another copy animates it.
        int toughness = -1;
        if (k.IsCreature()) { toughness = k.m_toughness.value_or(0); }
        else if (animator && k.IsEnchantment() && !IsAura(k)) { toughness = k.m_mana_cost.ManaValue(); }
        if (toughness >= 0)
        {
            ++r.creature_cards;
            if (toughness <= 2) { ++r.small_creature_cards; }
        }
        if (k.IsEnchantment() || k.HasType(CardType::Artifact)) { ++r.art_ench_cards; }
        if (opp_duel != nullptr && opp_duel->IsLockOrComboPiece(*d)) { ++r.lock_pieces; }
    }
    r.wave_opal_pair = wave && opal;
    r.has_sweepers = r.creature_sweepers > 0 || r.wave_opal_pair;
    r.exile_removal = r.exile_removal_cards > 0;
    r.small_creatures = r.creature_cards > 0 && 3 * r.small_creature_cards >= r.creature_cards;
    r.relies_on_art_ench = r.art_ench_cards >= 8 || r.lock_pieces > 0;
    return r;
}

const DecisionProvider* DuelProviderFor(const DecisionProvider& goldfish, const OpponentProfile& opp)
{
    const std::type_index t(typeid(goldfish));
    Factory make = nullptr;
    for (const Reg& g : Registry())
    {
        if (g.goldfish == t) { make = g.make; break; }
    }
    if (make == nullptr) { return nullptr; }
    std::lock_guard<std::mutex> lk(g_mx);
    for (const Interned& e : Pool())
    {
        if (e.goldfish == t && e.opp == opp) { return e.prov.get(); }
    }
    Pool().push_back(Interned{ t, opp, make(opp) });
    return Pool().back().prov.get();
}

const DecisionProvider& SelectDuelProvider(const DecisionProvider& self_goldfish, const Decklist& opp_deck,
                                           const DecisionProvider& opp_goldfish, OpponentProfile* profile_out)
{
    // The opponent's lock pieces are named by ITS duel class; the answer does not depend on a profile, so a probe
    // instance with the empty profile asks it.
    const DecisionProvider* opp_duel = DuelProviderFor(opp_goldfish, OpponentProfile{});
    const OpponentProfile prof = DeriveOpponentProfile(opp_deck, opp_duel);
    if (profile_out != nullptr) { *profile_out = prof; }
    if (const DecisionProvider* d = DuelProviderFor(self_goldfish, prof)) { return *d; }
    static std::mutex note_mx;
    static std::set<std::string> noted;
    {
        std::lock_guard<std::mutex> lk(note_mx);
        if (noted.insert(self_goldfish.Name()).second)
        {
            std::fprintf(stderr, "[duel] provider %s has no duel class: the side plays the goldfish provider\n",
                         self_goldfish.Name());
        }
    }
    return self_goldfish;
}

int RegisteredDuelClasses() { return static_cast<int>(Registry().size()); }
}  // namespace duelprov
