#include "DuelProviders.h"
#include "AccomplishedAlchemistDuel.h"
#include "AngelsDuel.h"
#include "AntiLifegainDuel.h"
#include "AurasDuel.h"
#include "BeastsDuel.h"
#include "BloodSunDuel.h"
#include "BoarsDuel.h"
#include "BreachingDragonstormDuel.h"
#include "BrunaDuel.h"
#include "BurnDuel.h"
#include "ColossusHammerDuel.h"
#include "CreatureBurnDuel.h"
#include "CreatureGivingDuel.h"
#include "CritterLifegainDuel.h"
#include "CycloneDuel.h"
#include "DragonsDuel.h"
#include "DragonstormDuel.h"
#include "EldraziFlickerDuel.h"
#include "ElvesDuel.h"
#include "EnchantedEveningDuel.h"
#include "EquipmentDuel.h"
#include "ExtraTurnsDuel.h"
#include "FiveColourDuel.h"
#include "FluctuatorDuel.h"
#include "FungusDuel.h"
#include "GaladrielDuel.h"
#include "GenericDuel.h"
#include "GiantsDuel.h"
#include "GoblinsDuel.h"
#include "GodsDuel.h"
#include "HinataDuel.h"
#include "HydrasDuel.h"
#include "JumboCactuarDuel.h"
#include "KithkinDuel.h"
#include "KnightsDuel.h"
#include "LandfallDuel.h"
#include "LandfallElementalsDuel.h"
#include "LifegainHeliodComboDuel.h"
#include "MartyrLifegainDuel.h"
#include "MazesEndDuel.h"
#include "MeliraPodDuel.h"
#include "MerfolkDuel.h"
#include "MerfolkTurnsDuel.h"
#include "MidrangeBurnDuel.h"
#include "MillDuel.h"
#include "MinotaurDuel.h"
#include "MirrorwingDuel.h"
#include "ModernRwBurnDuel.h"
#include "MorphDuel.h"
#include "NivMizzetComboDuel.h"
#include "OneDropBurnDuel.h"
#include "PiratesDuel.h"
#include "PreventDamageDuel.h"
#include "RedElementalsDuel.h"
#include "SeaCreaturesDuel.h"
#include "SelesnyaLifegainDuel.h"
#include "ShadowbornDuel.h"
#include "SliversDuel.h"
#include "SnowDuel.h"
#include "SoldiersDuel.h"
#include "SpiritsDuel.h"
#include "StompyDuel.h"
#include "StuffyDollDuel.h"
#include "TreasureHuntDuel.h"
#include "VampiresDuel.h"
#include "VialDuel.h"
#include "WhiteKnightsDuel.h"
#include "WorldfireDuel.h"
#include "ZombiesDuel.h"
#include "../../cards/CardDatabase.h"
#include "../../core/GameState.h"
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

// EARLY-MID LIFE PRESSURE (OpponentProfile::pressures_life; WP21). One copy counts once, whichever class it meets.
bool IsLifePressureCard(const CardDefinition& d)
{
    const Card& k = d.card;
    const CardParams& p = d.params;
    if (k.IsLand()) { return false; }
    const int mv = k.m_mana_cost.ManaValue();
    // A repeating player-damage source: Eidolon of the Great Revel / Spellshock's cast trigger, Manabarbs.
    if (p.on_cast_trigger_damage > 0 || p.land_tap_damage_each_player > 0) { return true; }
    // A cheap attacker (a mana creature is not one: Llanowar Elves, Smokebraider).
    if (k.IsCreature()) { return d.tmpl != CardTemplate::ManaDork && mv <= 2 && k.m_power.value_or(0) >= 1; }
    // A cheap spell that can damage a player.
    if (mv > 3) { return false; }
    if (d.tmpl == CardTemplate::DirectDamage
        && (p.targeting == Targeting::Any || p.targeting == Targeting::Player || p.targeting == Targeting::Multi))
    { return true; }
    return p.damage_each_opponent || p.boros_charm_modal || p.x_damage_each_creature_and_player;
}

// ANY INTERACTION with an opposing threat (OpponentProfile::has_interaction; ST3). Card-driven, read off the template and
// params: a counterspell (the template, Drown in the Loch's counter mode, Sink into Stupor's spell bounce), targeted
// removal (the removal template, a destroy cap, a permanent bounce, every exile / tuck class IsExileRemoval names, damage
// that can hit a creature), a creature sweeper, or a flash creature (a blocker the attacker cannot see coming).
bool IsInteraction(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (d.card.IsLand()) { return false; }
    if (d.tmpl == CardTemplate::CounterSpell || d.tmpl == CardTemplate::Removal) { return true; }
    if (d.tmpl == CardTemplate::DirectDamage && p.targeting != Targeting::None && p.targeting != Targeting::Player)
    { return true; }
    if (p.modal_counter_or_destroy_by_controller_graveyard || p.bounce_target_spell
        || p.bounce_opponent_nonland_permanent || p.destroy_target_creature_max_mv > 0)
    { return true; }
    if (IsCreatureSweeper(d) || IsExileRemoval(d)) { return true; }
    return d.card.IsCreature() && d.card.HasKeyword(Keyword::Flash);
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
        { typeid(AccomplishedAlchemistProvider), &Make<AccomplishedAlchemistDuel> },
        { typeid(AngelsProvider),                &Make<AngelsDuel> },
        { typeid(AntiLifegainProvider),          &Make<AntiLifegainDuel> },
        { typeid(AurasProvider),                 &Make<AurasDuel> },
        { typeid(BeastsProvider),                &Make<BeastsDuel> },
        { typeid(BloodSunProvider),              &Make<BloodSunDuel> },
        { typeid(BoarsProvider),                 &Make<BoarsDuel> },
        { typeid(BreachingDragonstormProvider),  &Make<BreachingDragonstormDuel> },
        { typeid(BrunaProvider),                 &Make<BrunaDuel> },
        { typeid(BurnProvider),                  &Make<BurnDuel> },
        { typeid(ColossusHammerProvider),        &Make<ColossusHammerDuel> },
        { typeid(CreatureBurnProvider),          &Make<CreatureBurnDuel> },
        { typeid(CreatureGivingProvider),        &Make<CreatureGivingDuel> },
        { typeid(CritterLifegainProvider),       &Make<CritterLifegainDuel> },
        { typeid(CycloneProvider),               &Make<CycloneDuel> },
        { typeid(DragonsProvider),               &Make<DragonsDuel> },
        { typeid(DragonstormProvider),           &Make<DragonstormDuel> },
        { typeid(EldraziFlickerProvider),        &Make<EldraziFlickerDuel> },
        { typeid(ElvesProvider),                 &Make<ElvesDuel> },
        { typeid(EnchantedEveningProvider),      &Make<EnchantedEveningDuel> },
        { typeid(EquipmentProvider),             &Make<EquipmentDuel> },
        { typeid(ExtraTurnsProvider),            &Make<ExtraTurnsDuel> },
        { typeid(FiveColourProvider),            &Make<FiveColourDuel> },
        { typeid(FluctuatorProvider),            &Make<FluctuatorDuel> },
        { typeid(FungusProvider),                &Make<FungusDuel> },
        { typeid(GaladrielProvider),             &Make<GaladrielDuel> },
        { typeid(GenericProvider),               &Make<GenericDuel> },
        { typeid(GiantsProvider),                &Make<GiantsDuel> },
        { typeid(GoblinsProvider),               &Make<GoblinsDuel> },
        { typeid(GodsProvider),                  &Make<GodsDuel> },
        { typeid(HinataProvider),                &Make<HinataDuel> },
        { typeid(HydrasProvider),                &Make<HydrasDuel> },
        { typeid(JumboCactuarProvider),          &Make<JumboCactuarDuel> },
        { typeid(KithkinProvider),               &Make<KithkinDuel> },
        { typeid(KnightsProvider),               &Make<KnightsDuel> },
        { typeid(LandfallProvider),              &Make<LandfallDuel> },
        { typeid(LandfallElementalsProvider),    &Make<LandfallElementalsDuel> },
        { typeid(LifegainHeliodComboProvider),   &Make<LifegainHeliodComboDuel> },
        { typeid(MartyrLifegainProvider),        &Make<MartyrLifegainDuel> },
        { typeid(MazesEndProvider),              &Make<MazesEndDuel> },
        { typeid(MeliraPodProvider),             &Make<MeliraPodDuel> },
        { typeid(MerfolkProvider),               &Make<MerfolkDuel> },
        { typeid(MerfolkTurnsProvider),          &Make<MerfolkTurnsDuel> },
        { typeid(MidrangeBurnProvider),          &Make<MidrangeBurnDuel> },
        { typeid(MillProvider),                  &Make<MillDuel> },
        { typeid(MinotaurProvider),              &Make<MinotaurDuel> },
        { typeid(MirrorwingProvider),            &Make<MirrorwingDuel> },
        { typeid(ModernRwBurnProvider),          &Make<ModernRwBurnDuel> },
        { typeid(MorphProvider),                 &Make<MorphDuel> },
        { typeid(NivMizzetComboProvider),        &Make<NivMizzetComboDuel> },
        { typeid(OneDropBurnProvider),           &Make<OneDropBurnDuel> },
        { typeid(PiratesProvider),               &Make<PiratesDuel> },
        { typeid(PreventDamageProvider),         &Make<PreventDamageDuel> },
        { typeid(RedElementalsProvider),         &Make<RedElementalsDuel> },
        { typeid(SeaCreaturesProvider),          &Make<SeaCreaturesDuel> },
        { typeid(SelesnyaLifegainProvider),      &Make<SelesnyaLifegainDuel> },
        { typeid(ShadowbornProvider),            &Make<ShadowbornDuel> },
        { typeid(SliversProvider),               &Make<SliversDuel> },
        { typeid(SnowProvider),                  &Make<SnowDuel> },
        { typeid(SoldiersProvider),              &Make<SoldiersDuel> },
        { typeid(SpiritsProvider),               &Make<SpiritsDuel> },
        { typeid(StompyProvider),                &Make<StompyDuel> },
        { typeid(StuffyDollProvider),            &Make<StuffyDollDuel> },
        { typeid(TreasureHuntProvider),          &Make<TreasureHuntDuel> },
        { typeid(VampiresProvider),              &Make<VampiresDuel> },
        { typeid(VialProvider),                  &Make<VialDuel> },
        { typeid(WhiteKnightsProvider),          &Make<WhiteKnightsDuel> },
        { typeid(WorldfireProvider),             &Make<WorldfireDuel> },
        { typeid(ZombiesProvider),               &Make<ZombiesDuel> },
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
        if (IsLifePressureCard(*d)) { ++r.life_pressure_cards; }
        if (IsInteraction(*d)) { ++r.interaction_cards; }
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
    r.pressures_life = r.life_pressure_cards >= OpponentProfile::kLifePressureCards;
    r.has_interaction = r.interaction_cards > 0;
    return r;
}

// ---- the USER's fetch ruling in duels (WP21; DuelProviders.h) ----

namespace
{
int ColourBit(Color c) { return c == Color::Colorless ? 0 : (1 << static_cast<int>(c)); }
int ProducedColours(const CardDefinition& d)
{
    int m = 0;
    for (Color c : d.params.produces) { m |= ColourBit(c); }
    return m;
}
int Popcount(int m) { int n = 0; for (; m != 0; m &= m - 1) { ++n; } return n; }
}  // namespace

std::vector<int> MissingColourRequirements(const GameState& state, int controller)
{
    // The same requirement model as DuelBasicFetchPrune (DecisionProviders.cpp): each hand card's coloured pips, a
    // hybrid pip one requirement met by either colour; MISSING = met by no land we control.
    int have = 0;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller || !p.card.IsLand()) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr) { have |= ProducedColours(*d); }
    }
    std::vector<int> missing;
    auto need = [&](int mask)
    {
        if ((mask & have) == 0 && std::find(missing.begin(), missing.end(), mask) == missing.end())
        { missing.push_back(mask); }
    };
    for (const Card& c : state.players[static_cast<std::size_t>(controller)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        const ManaCost& m = d->card.m_mana_cost;
        int flat[5] = { m.white, m.blue, m.black, m.red, m.green };
        for (int h = 0; h < m.hybrid_count && h < 6; ++h)
        {
            const int a = m.hybrid_pair[h] >> 4, b = m.hybrid_pair[h] & 15;
            if (a < 0 || a > 4 || b < 0 || b > 4) { continue; }
            if (flat[a] > 0) { --flat[a]; }
            need((1 << a) | (1 << b));
        }
        for (int k = 0; k < 5; ++k) { if (flat[k] > 0) { need(1 << k); } }
    }
    return missing;
}

void RuledFetchPrune(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn,
                     bool pressured)
{
    if (cands.size() <= 1) { return; }
    const std::vector<int> missing = MissingColourRequirements(state, controller);
    int most = -1, most_cols = -1, most_cover = -1;   // the most-colours land (then the most needs met; then order)
    int basic = -1, basic_cover = -1;                 // the basic meeting the most needs (then order)
    int best_cover = 0;
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(cands[i]);
        if (d == nullptr) { return; }   // unknown target: leave the fan whole (fail-open = searched)
        const int col = ProducedColours(*d);
        int cover = 0;
        for (int mk : missing) { if ((mk & col) != 0) { ++cover; } }
        const int nc = Popcount(col);
        if (nc > most_cols || (nc == most_cols && cover > most_cover))
        { most = static_cast<int>(i); most_cols = nc; most_cover = cover; }
        if (d->card.IsLand() && d->card.HasSupertype(Supertype::Basic) && cover > basic_cover)
        { basic = static_cast<int>(i); basic_cover = cover; }
        best_cover = std::max(best_cover, cover);
    }
    auto keep = [&](int i) { const std::string n = cands[static_cast<std::size_t>(i)]; cands.assign(1, n); };
    // (a) false -- the mana is not needed this turn (the end-of-opponent's-turn crack): the most-colours land, tapped.
    if (off_turn) { keep(most); return; }
    // (b) false -- no needed colour that a basic would not give: a basic (the most-colours land when none is a target).
    if (best_cover <= std::max(basic_cover, 0)) { keep(basic >= 0 ? basic : most); return; }
    // (c) false -- no early-mid pressure on our life: the most-colours land (paid: the line that cracks now uses it).
    if (!pressured) { keep(most); return; }
    // (a), (b) and (c) all hold: every target stays searched.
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
