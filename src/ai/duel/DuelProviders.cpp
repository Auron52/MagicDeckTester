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
#include "../../core/SpellEffects.h"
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
        if (k.IsCreature()) { toughness = k.m_toughness.value_or(0); ++r.printed_creature_cards; }
        else if (animator && k.IsEnchantment() && !IsAura(k)) { toughness = k.m_mana_cost.ManaValue(); }
        if (toughness >= 0)
        {
            ++r.creature_cards;
            if (toughness <= 2) { ++r.small_creature_cards; }
        }
        if (k.IsEnchantment() || k.HasType(CardType::Artifact)) { ++r.art_ench_cards; }
        if (opp_duel != nullptr && opp_duel->IsLockOrComboPiece(*d))
        {
            ++r.lock_pieces;
            if (std::find(r.lock_piece_names.begin(), r.lock_piece_names.end(), k.m_name.str()) == r.lock_piece_names.end())
            { r.lock_piece_names.push_back(k.m_name.str()); }
        }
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

// ---- TERASTODON'S OPPOSING TARGETS: the ORDER and the "worth more or less than an Elephant" PRUNE (2026-12-20) ----
namespace
{
std::string TeraBaseName(const Permanent& q)
{
    std::string n = q.card.m_name.str();
    if (n.size() > 6 && n.compare(n.size() - 6, 6, " (opp)") == 0) { n.resize(n.size() - 6); }
    return n;
}
bool TeraLockPiece(const OpponentProfile& opp, const Permanent& q)
{
    const std::string n = TeraBaseName(q);
    return std::find(opp.lock_piece_names.begin(), opp.lock_piece_names.end(), n) != opp.lock_piece_names.end();
}
// A linked-exile source (Oblivion Ring, Parallax Wave) holding a card WE own: destroying it returns that card.
bool TeraHoldsOurCard(const GameState& s, int controller, const Permanent& q)
{
    for (const Card& c : s.exile)
    {
        if (CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == q.card.m_number
            && ExileUntilLeavesOwner(c) == controller) { return true; }
    }
    return false;
}
bool TeraAuraHosted(const GameState& s, const Permanent& q)
{
    for (const Permanent& a : s.battlefield) { if (a.aura_attached_to == q.card.m_number) { return true; } }
    return false;
}
bool TeraBounceLand(const Permanent& q)
{
    const CardDefinition* d = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
    return d != nullptr && d->params.etb_bounce_land;
}
bool TeraLandAura(const Permanent& q)
{
    const CardDefinition* d = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
    return d != nullptr && d->params.is_land_aura;
}
// The mana `q` adds per turn (a rough count: a land's produces_amount plus a mana Aura's extra; a mana rock's or a mana
// creature's produces_amount; anything else 0).
int TeraYield(const GameState& s, const Permanent& q)
{
    const CardDefinition* d = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
    if (d == nullptr) { return q.card.IsLand() ? 1 : 0; }
    int y = 0;
    if (q.card.IsLand()) { y = std::max(1, d->params.produces_amount); }
    else if (!d->params.produces.empty()) { y = std::max(1, d->params.produces_amount); }
    if (q.card.IsLand())
    {
        for (const Permanent& a : s.battlefield)
        {
            if (a.aura_attached_to != q.card.m_number) { continue; }
            const CardDefinition* ad = a.def_absent ? nullptr : CardDatabase::Instance().LookupCached(a.card);
            if (ad != nullptr) { y += ad->params.land_aura_extra_mana; }
        }
    }
    return y;
}
bool TeraFastOpponent(const OpponentProfile& opp)
{
    // "a fast deck like burn or tribal decks ... they empty their hands ... they often have other creatures on board".
    // PRINTED creatures: Enchanted Evening's Opalescence bodies make it "small_creatures" with a big creature_cards count,
    // and it is the slow lock deck the USER names as the case FOR hitting its pieces.
    return opp.pressures_life || (opp.small_creatures && opp.printed_creature_cards >= 16);
}
long long TeraOrderScore(const GameState& s, int controller, const OpponentProfile& opp, const Permanent& q)
{
    long long tier = 0;
    if (TeraLockPiece(opp, q) || TeraHoldsOurCard(s, controller, q)) { tier = 6; }
    else if (!q.card.IsLand() && !TeraLandAura(q))                    { tier = 5; }
    else if (q.card.IsLand() && (TeraAuraHosted(s, q) || TeraBounceLand(q))) { tier = 4; }
    else if (TeraLandAura(q))                                         { tier = 3; }
    else if (q.card.IsLand() && !q.card.HasSupertype(Supertype::Basic)) { tier = 2; }
    else                                                              { tier = 1; }
    const int mv = std::max(0, q.card.m_mana_cost.ManaValue());
    return (tier << 20) + (static_cast<long long>(mv) << 4) + (q.tapped ? 0 : 1);
}
}  // namespace

void TeraOpposingOrder(const GameState& s, int controller, const OpponentProfile& opp, std::vector<int>& reps)
{
    std::stable_sort(reps.begin(), reps.end(), [&](int a, int b)
    {
        return TeraOrderScore(s, controller, opp, s.battlefield[static_cast<std::size_t>(a)])
             > TeraOrderScore(s, controller, opp, s.battlefield[static_cast<std::size_t>(b)]);
    });
}

bool TeraMenuPrune(const GameState& s, int controller, const CardDefinition& def, const OpponentProfile& opp,
                   const std::vector<int>& reps, std::vector<int>& verdict, int& own_kmin, int& own_kmax)
{
    const int kmax = def.params.etb_destroy_own_noncreature_max;
    const int other = 1 - controller;
    const Player& me = s.players[static_cast<std::size_t>(controller)];
    const bool fast = TeraFastOpponent(opp);
    int opp_lands = 0, opp_power = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != other) { continue; }
        if (q.card.IsLand()) { ++opp_lands; }
        if (q.card.IsCreature() || q.is_animated) { opp_power += std::max(0, q.card.m_power.value_or(0)); }
    }
    // The opponent's HAND is not an input: a duel side's state never holds it (DuelChannel's PublicView projects the
    // board, life and poison only; NC samples may fill it at some roots and not others), so "hand empty" read as
    // "nothing left to cast" in the first sanity run and marked every land -1 against a developing Enchanted Evening.
    const bool developing = !fast && opp_lands <= 5;
    verdict.assign(reps.size(), 0);
    for (std::size_t i = 0; i < reps.size(); ++i)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(reps[i])];
        int v = 0;
        if (TeraLockPiece(opp, q) || TeraHoldsOurCard(s, controller, q)) { v = 1; }
        else if (fast) { v = q.card.IsLand() ? -1 : 0; }
        else if (q.card.IsLand())
        {
            if (TeraAuraHosted(s, q) || TeraBounceLand(q)) { v = developing ? 1 : 0; }
            else if (!q.card.HasSupertype(Supertype::Basic)) { v = developing ? 0 : -1; }
            else { v = (developing && opp_lands <= 3) ? 0 : -1; }
        }
        else if (TeraLandAura(q))
        {
            // Its host land is the better target when that is legal: destroying it takes the Aura too (CR 704.5m) for
            // the same one Elephant.
            v = 0;
            for (const Permanent& h : s.battlefield)
            {
                if (h.card.m_number == q.aura_attached_to && TeraOppTargetLegal(s, controller, h)) { v = -1; break; }
            }
        }
        verdict[i] = v;
    }
    // OWN side (USER 2026-12-20: "hitting our own land when it prevents important followups is likely one of those
    // cases that we wouldn't want to do unless we are desperate"). The follow-up need is the largest mana value in hand
    // (a threat, a tutor, Natural Order, the next big body), at least 4 (a draw step's fatty). Own victims in the deck's
    // order are clearly worth less than an Elephant while the mana left still meets that need (collapsed IN); past
    // that, clearly not (collapsed OUT) -- unless we are DESPERATE (life <= 5, or the opposing board's power is lethal
    // next swing), when the rest go to the searched, uncertain margin.
    int need = 4;
    bool self_skipped = false;   // the Terastodon being cast is not its own follow-up
    for (const Card& c : me.hand)
    {
        if (c.IsLand()) { continue; }
        if (!self_skipped && c.m_name == def.card.m_name) { self_skipped = true; continue; }
        need = std::max(need, c.m_mana_cost.ManaValue());
    }
    int mana = 0;
    for (const Permanent& q : s.battlefield) { if (q.controller_index == controller) { mana += TeraYield(s, q); } }
    const int own_cap = std::min(kmax, CountEtbDestroyTargets(s, controller));
    const std::vector<int> victims = TeraOwnVictims(s, controller, own_cap);
    own_kmin = 0;
    for (int num : victims)
    {
        int y = 0;
        for (const Permanent& q : s.battlefield) { if (q.card.m_number == num) { y = TeraYield(s, q); break; } }
        if (mana - y < need) { break; }
        mana -= y;
        ++own_kmin;
    }
    const bool desperate = me.life <= 5 || (opp_power > 0 && me.life <= opp_power);
    own_kmax = desperate ? own_cap : own_kmin;
    return true;
}
}  // namespace duelprov
