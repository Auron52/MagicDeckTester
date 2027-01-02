#include "DuelProviders.h"
#include "DeckPrunes.h"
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
#include "WizardsDuel.h"
#include "CounterspellsDuel.h"
#include "AtemsisDuel.h"
#include "BorosControlDuel.h"
#include "CrucibleDuel.h"
#include "SwampsDuel.h"
#include "EightRackDuel.h"
#include "IsochronDuel.h"
#include "MadnessDuel.h"
#include "BlueLifegainDuel.h"
#include "ArtifactDestructionDuel.h"
#include "RedLandDestructionDuel.h"
#include "IndestructibleControlDuel.h"
#include "DiscardLandDestructionDuel.h"
#include "ArcaneDuel.h"
#include "GrandeurDuel.h"
#include "HumilityDuel.h"
#include "PingerDuel.h"
#include "ReduceCostSorceriesDuel.h"
#include "DelverCounterspellDuel.h"
#include "GorgonsDuel.h"
#include "ZombiesDuel.h"
#include "../HeuristicArm.h"
#include "../../cards/CardDatabase.h"
#include "../../core/DuelHooks.h"
#include "../../core/EnvFlags.h"
#include "../../core/GameState.h"
#include "../../core/OpponentDiscard.h"   // oppdiscard::IsOpponentDiscardCard (hand_disruption)
#include "../../core/SpellEffects.h"
#include "../Blocking.h"
#include "../../core/SubtypeRegistry.h"
#include "../../deck/DeckLoader.h"
#include <algorithm>
#include <cstdio>
#include <functional>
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

// Mass CREATURE removal: one card that can remove or shrink several opposing creatures at once, Toxic Deluge included
// (pay_x_life_all_creatures_minus_x, cast in a duel since WP13). Reverent Silence's destroy-all-enchantments is an ENCHANTMENT sweeper: recorded separately
// and kept out of has_sweepers (ruling 6's "sweepers" are what Ghalta's held-back creatures dodge).
bool IsCreatureSweeper(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (p.damage_all_creatures > 0 || p.damage_all_creatures_count_creatures || p.bounce_all_creatures
        || p.x_damage_each_creature_and_player || p.x_damage_all_creatures || p.ping_all_amount > 0 || p.etb_opp_creatures_debuff > 0
        || p.exile_all_permanents_hands_graveyards || p.pay_x_life_all_creatures_minus_x
        || p.destroy_target_threshold_damage_each > 0   // Rancid Earth: a 1-damage sweep once threshold is on
        || (p.destroy_all_type_mask & CardParams::kDestroyAllCreature) != 0   // P2: Wrath, Day of Judgment, Jokulhaups
        || p.destroy_each_nonland_mv_le_x)                                    // Gorgons: Gaze of Granite
    { return true; }
    // Austere Command: a creature destroy-all mode (either MV half) makes it a creature sweeper.
    for (const ModalMode mm : p.modal_modes)
    { if (mm == ModalMode::DestroyAllCreaturesMvLe3 || mm == ModalMode::DestroyAllCreaturesMvGe4) { return true; } }
    for (const auto& la : p.loyalty_abilities)
    {
        if (la.effect == "exile_all_opponent_artifacts_creatures") { return true; }   // Ajani, Strength of the Pride's 0
        if (la.effect == "destroy_all_creatures_min_power") { return true; }          // P2: Elspeth, Sun's Champion's -3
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
        && !p.bounce_target_spell && !p.bounce_target_permanent)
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
        || p.counters_target_spell_to_library_top || p.counter_unless_pays > 0   // Memory Lapse, Miscalculation
        || p.counter_unless_discards_hand                                         // W1-10 Perplex
        || p.bounce_opponent_nonland_permanent || p.bounce_target_permanent || p.bounce_target_creatures > 0
        || p.destroy_target_creature_max_mv > 0)
    { return true; }
    // Gorgons: Vraska the Unseen's -3 and Visara the Dreadful's "{T}: Destroy target creature." are interaction with an
    // opposing threat. (Only the new Gorgons effects: every existing deck's profile is unchanged.)
    for (const auto& la : p.loyalty_abilities)
    { if (la.effect == "destroy_target_nonland_permanent") { return true; } }
    for (const auto& ta : p.tap_discard_abilities)
    { if (ta.effect == "destroy_target_creature") { return true; } }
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
        { typeid(WizardsProvider),               &Make<WizardsDuel> },
        // CONTROL DECKS (routing write-ahead 2026-12-24): one skeleton duel class per new deck.
        { typeid(CounterspellsProvider),         &Make<CounterspellsDuel> },
        { typeid(AtemsisProvider),               &Make<AtemsisDuel> },
        { typeid(BorosControlProvider),          &Make<BorosControlDuel> },
        { typeid(CrucibleProvider),              &Make<CrucibleDuel> },
        { typeid(SwampsProvider),                &Make<SwampsDuel> },
        { typeid(EightRackProvider),             &Make<EightRackDuel> },
        { typeid(IsochronProvider),              &Make<IsochronDuel> },
        { typeid(MadnessProvider),               &Make<MadnessDuel> },
        { typeid(BlueLifegainProvider),          &Make<BlueLifegainDuel> },
        { typeid(ArtifactDestructionProvider),   &Make<ArtifactDestructionDuel> },
        { typeid(RedLandDestructionProvider),    &Make<RedLandDestructionDuel> },
        { typeid(IndestructibleControlProvider), &Make<IndestructibleControlDuel> },
        { typeid(DiscardLandDestructionProvider), &Make<DiscardLandDestructionDuel> },
        { typeid(ArcaneProvider),                &Make<ArcaneDuel> },
        { typeid(GrandeurProvider),              &Make<GrandeurDuel> },
        { typeid(HumilityProvider),              &Make<HumilityDuel> },
        { typeid(PingerProvider),                &Make<PingerDuel> },
        { typeid(ReduceCostSorceriesProvider),   &Make<ReduceCostSorceriesDuel> },
        { typeid(DelverCounterspellProvider),    &Make<DelverCounterspellDuel> },
        { typeid(GorgonsProvider),               &Make<GorgonsDuel> },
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
        // Hand disruption (OpponentProfile::hand_disruption): a card that makes the other player discard from hand --
        // Sire of Insanity, Neheb, and every P20 opponent-discard card (oppdiscard::IsOpponentDiscardCard: Hymn to
        // Tourach, Mind Twist, Thoughtseize, Inquisition of Kozilek, Syphon Mind, Hypnotic Specter, Tourach, Dread
        // Cantor). A correctness fix of the EE land-drop prune's exception premise ("except perhaps against discard
        // decks"), which missed every P20 card before 2026-12-28.
        if (p.endstep_each_player_discards_hand || p.combat_damage_each_discards > 0 || oppdiscard::IsOpponentDiscardCard(p))
        { ++r.discard_cards; }
        // Nonbasic punisher (OpponentProfile::punishes_nonbasics): Price of Progress.
        if (p.damage_per_nonbasic_land > 0) { ++r.nonbasic_punisher_cards; }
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
    r.hand_disruption = r.discard_cards > 0;
    r.punishes_nonbasics = r.nonbasic_punisher_cards > 0;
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

// ---- THE UNTAPPED AXIS of the ruled prune's one-target outcomes (duel-fetchfix, 2026-12-28) ----
// CAN this fetched land enter UNTAPPED (its mana usable the turn it is fetched)? A shock: while paying its life leaves
// us alive (CR 119.4 / 119.8). Otherwise: no plain enters-tapped clause. A CONDITIONAL land (check / fast / reveal /
// control clause) counts as capable, and Blood Sun / Amulet of Vigor are not read (a triome they would untap still
// counts as tapped): both errors point the same way, since this axis only ever ADDS targets to a one-target outcome
// (RuledFetchPrune's keep_with_rivals), so over-counting widens the menu and never removes a line.
bool FetchedCanEnterUntapped(const GameState& state, int controller, const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (p.etb_pay_life_to_untap > 0)
    { return state.players[static_cast<std::size_t>(controller)].life > p.etb_pay_life_to_untap; }
    return !p.enters_tapped;
}
// Life paid to have it enter untapped (0 for a land that enters untapped for free).
int FetchedUntapLife(const CardDefinition& d) { return std::max(0, d.params.etb_pay_life_to_untap); }
// Is fetch target `u` at least as good as `t` on EVERY axis the ruled prune leaves open: untapped-capable, colours
// produced (a superset), land types (a superset: a later fetch / a type-reading card), and -- only while the opponent
// pressures our life (WP21's premise: "We only need to worry about life if ... [we] are against a deck that threatens
// our life total in the early-mid game") -- the life it costs to enter untapped. Basic-ness is not an axis here: vs a
// nonbasic punisher the basics rule already keeps its basic in front (BestBasicFirst / keep()).
bool FetchTargetCovers(const GameState& state, int controller, const CardDefinition& u, const CardDefinition& t,
                       bool life_matters)
{
    if (FetchedCanEnterUntapped(state, controller, t) && !FetchedCanEnterUntapped(state, controller, u)) { return false; }
    const int cu = ProducedColours(u), ct = ProducedColours(t);
    if ((cu & ct) != ct) { return false; }
    for (std::size_t k = 0; k < t.card.m_subtypes.size(); ++k)
    { if (!u.card.m_subtypes.HasId(t.card.m_subtypes.IdAt(k))) { return false; } }
    if (life_matters && FetchedUntapLife(u) > FetchedUntapLife(t)) { return false; }
    return true;
}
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
                     bool pressured, const CardDefinition* fetch, bool basics_first)
{
    if (cands.size() <= 1) { return; }
    // THE BASICS RULE (DuelProviders.h; USER 2026-12-26, verbatim: "Yes, against burn we should be using basics
    // whenever possible. (as long as it doesn't mess up our mana)"; USER 2026-12-28: "When I say basics against burn I
    // mean for fetch lands and even then it is not a hard prune as we need to fill in our colours."): against a
    // nonbasic punisher, the basic target that pays everything the best target pays (its need score is the best)
    // moves to the FRONT, on our turn or theirs. An ORDER: (a)-(c) below still decide what else stays, and a one-target
    // outcome keeps this basic beside its pick (keep() below), so neither the basic nor the rule-less pick becomes
    // unfindable.
    const bool basic_front = basics_first && BestBasicFirst(state, controller, cands, off_turn);
    // LAND NEED (MTG_DUEL_LAND_NEED, default on): each target's pip-level need score (LandNeedScore); 0 everywhere when
    // the lever is off, which leaves every choice below exactly as before.
    const bool use_need = DuelLandNeedOn();
    std::vector<int> need(cands.size(), 0);
    int best_need = 0;
    if (use_need)
    {
        for (std::size_t i = 0; i < cands.size(); ++i)
        {
            need[i] = LandNeedScoreOf(state, controller, { cands[i] });
            best_need = std::max(best_need, need[i]);
        }
    }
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
        if (d->card.IsLand() && d->card.HasSupertype(Supertype::Basic)
            && (cover > basic_cover
                || (cover == basic_cover && basic >= 0 && need[i] > need[static_cast<std::size_t>(basic)])))
        { basic = static_cast<int>(i); basic_cover = cover; }
        best_cover = std::max(best_cover, cover);
    }
    // One target -- plus, when the basics rule fronted a basic (cands[0]), that basic first: the rule orders, so a
    // single-target outcome here may not drop the basic it ranks first (nor may the rule drop this pick).
    // AGAINST A NONBASIC PUNISHER THE BASIC IS NEVER PRUNED (s7fix-ee item 5; S7__EE__MBurn__01 seq 87-88). When no basic
    // has the best need score (BestBasicFirst false: here Temple Garden added a third white source for a hand of WW
    // spells), a one-target outcome below kept the nonbasic ALONE -- the end-step crack offered "Temple Garden (of 1)"
    // with four Forests in the library against two Price of Progress. The WP21 single picks price only a shock's life, not
    // a punisher (the header above), and the USER's basics rule is an ORDER, "not a hard prune as we need to fill in our
    // colours" (2026-12-28): the colour-filling dual stays first and the best basic (`basic`: the most needs met, then
    // need) stays searched beside it, so the search weighs the extra source against the Price damage. Only while the
    // rule is live (`basics_first`: the opponent's list holds a punisher); off it, one target as before.
    auto keep = [&](int i)
    {
        const std::string n = cands[static_cast<std::size_t>(i)];
        if (basic_front && i != 0) { const std::string b = cands.front(); cands.assign({ b, n }); return; }
        if (basics_first && !basic_front && basic >= 0 && basic != i)
        { const std::string b = cands[static_cast<std::size_t>(basic)]; cands.assign({ n, b }); return; }
        cands.assign(1, n);
    };
    // THE UNTAPPED AXIS (duel-fetchfix, 2026-12-28). On OUR turn the one-target outcomes below that keep the
    // most-colours land rest on "the line uses its mana now" ((c): "paid: the line uses its mana now"). A land that
    // CANNOT enter untapped (Xander's Lounge, a tapped triome) breaks that premise: it does not dominate an
    // untapped-capable target, whose mana this turn may be exactly what casts a spell in hand. CEN__EE__Cyclone__00
    // gi7020 round 6 (int10): Cyclone, no black source, Toxic Deluge ({2}{B}) in hand, EE attacking with an animated
    // Exploration, Sterling Grove and Parallax Wave -- the only Scalding Tarn target offered was the TAPPED Lounge, so
    // the X = 4 Deluge off an untapped Watery Grave / Blood Crypt was unfindable at every budget; EE hit for 7 and
    // Cyclone died the next round. So the kept land comes with every untapped-capable target that no other target
    // covers on every axis (FetchTargetCovers), in list order; the search decides between them (and DuelLandTimingFold
    // still drops a paid shock whose mana the line does not use). A target the kept land DOES dominate stays dropped,
    // so a kept land that can enter untapped leaves the outcome exactly as before.
    auto keep_with_rivals = [&](int i)
    {
        std::vector<std::string> rivals;
        const CardDefinition* di = CardDatabase::Instance().Lookup(cands[static_cast<std::size_t>(i)]);
        if (di != nullptr && !FetchedCanEnterUntapped(state, controller, *di))
        {
            std::vector<const CardDefinition*> defs(cands.size(), nullptr);
            for (std::size_t k = 0; k < cands.size(); ++k) { defs[k] = CardDatabase::Instance().Lookup(cands[k]); }
            for (std::size_t t = 0; t < cands.size(); ++t)
            {
                if (static_cast<int>(t) == i || defs[t] == nullptr
                    || !FetchedCanEnterUntapped(state, controller, *defs[t])) { continue; }
                bool dominated = false;
                for (std::size_t u = 0; u < cands.size() && !dominated; ++u)
                {
                    if (u == t || defs[u] == nullptr
                        || !FetchTargetCovers(state, controller, *defs[u], *defs[t], pressured)) { continue; }
                    // u covers t: t goes unless they tie on every axis, where the earlier one stands for both.
                    dominated = u < t || !FetchTargetCovers(state, controller, *defs[t], *defs[u], pressured);
                }
                if (!dominated) { rivals.push_back(cands[t]); }
            }
        }
        keep(i);
        for (std::string& n : rivals)
        { if (std::find(cands.begin(), cands.end(), n) == cands.end()) { cands.push_back(std::move(n)); } }
    };
    // (a) false -- the mana is not needed this turn (the end-of-opponent's-turn crack): the most-colours land, tapped.
    // (No untapped axis: at the end step every target enters tapped -- a shock is not paid -- and untaps with ours.)
    if (off_turn) { keep(most); return; }
    // (b) false -- no needed colour that a basic would not give: a basic (the most-colours land when none is a target).
    // LAND NEED: and only when that basic pays every pip the best target pays (a second white source for WW: Plains,
    // not a third Forest); otherwise the dual stays in the choice. The basic enters untapped for free, so it needs no
    // rivals; the most-colours fallback gets the untapped axis.
    if (best_cover <= std::max(basic_cover, 0)
        && (basic < 0 || LandNeedCoarse(need[static_cast<std::size_t>(basic)]) >= LandNeedCoarse(best_need)))
    {
        if (basic >= 0) { keep(basic); } else { keep_with_rivals(most); }
        return;
    }
    // DUEL-FETCH (MTG_DUEL_FETCH_DEFER, default off; DuelFetchDeferBasic): the dual covers a needed colour no basic
    // does, yet that colour is covered elsewhere and the remaining sources pay the hand as well as the dual would --
    // take the basic and defer the dual. Off: byte-identical (the branch is never entered).
    if (DuelFetchDeferOn())
    {
        const int b = DuelFetchDeferBasic(state, controller, cands, most,
                                          fetch != nullptr ? &fetch->params.fetch_land_types : nullptr);
        if (b >= 0) { keep(b); return; }
    }
    // (c) false -- no early-mid pressure on our life: the most-colours land (paid: the line that cracks now uses it),
    // plus the untapped-capable targets it does not dominate when it cannot enter untapped itself (keep_with_rivals).
    if (!pressured) { keep_with_rivals(most); return; }
    // (a), (b) and (c) all hold: every target stays searched.
}

// ---- DUEL-FETCH (DuelProviders.h DuelFetchDeferBasic) ------------------------------------------------------------------
bool DuelFetchDeferOn()
{
    static const bool on = EnvOn("MTG_DUEL_FETCH_DEFER", false);   // DEFAULT OFF; =1 enables (per job: "flags")
    return heurarm::Flag(heurarm::DUEL_FETCH_DEFER, on);
}

namespace
{
bool SameFetchTypes(const CardDefinition& d, const std::vector<std::string>& types)
{
    const std::vector<std::string>& t = d.params.fetch_land_types;
    if (t.empty() || t.size() != types.size()) { return false; }
    for (const std::string& x : types) { if (std::find(t.begin(), t.end(), x) == t.end()) { return false; } }
    return true;
}
bool HasAnySubtype(const Card& c, const std::vector<std::string>& types)
{
    for (const std::string& want : types)
    { for (const std::string& cs : c.m_subtypes) { if (cs == want) { return true; } } }
    return false;
}
// One library land class: its colours, how many copies, its subtypes (a representative card).
struct LibLand
{
    int mask = 0;
    int count = 0;
    const Card* card = nullptr;
};
// A remaining fetch: the library classes it can reach (indices into the LibLand list).
struct FetchSrc
{
    std::vector<int> reach;
};
// The whole input of the deferral test, read once per call.
struct DeferInput
{
    std::vector<int> fixed;              // masks of the mana permanents we control (one source each)
    int board_mana = 0;                  // the mana they make
    std::vector<FetchSrc> held;          // fetches on the battlefield: usable now, no land drop
    std::vector<int> hand_lands;         // masks of non-fetch lands in hand (one land drop each)
    std::vector<FetchSrc> hand_fetches;  // fetches in hand (one land drop each)
    std::vector<LibLand> lib;            // the library's land classes
    std::vector<std::vector<int>> spells;   // per nonland hand spell: its coloured pips (one mask each)
    std::vector<int> mv;                    // ... and its mana value
};

int MaxMatch(const std::vector<int>& pips, const std::vector<int>& srcs)
{
    // Kuhn's augmenting paths, pips -> sources (a pip mask meets a source mask when they share a colour).
    std::vector<int> owner(srcs.size(), -1);
    std::vector<char> seen;
    int matched = 0;
    std::function<bool(std::size_t)> augment = [&](std::size_t p) -> bool
    {
        for (std::size_t s = 0; s < srcs.size(); ++s)
        {
            if ((pips[p] & srcs[s]) == 0 || seen[s]) { continue; }
            seen[s] = 1;
            if (owner[s] < 0 || augment(static_cast<std::size_t>(owner[s]))) { owner[s] = static_cast<int>(p); return true; }
        }
        return false;
    };
    for (std::size_t p = 0; p < pips.size(); ++p)
    {
        seen.assign(srcs.size(), 0);
        if (augment(p)) { ++matched; }
    }
    return matched;
}

// The best matching of `pips` over: the fixed sources + `now` (0 = none) + every held fetch + `k` of the future land
// drops (hand lands / hand fetches), each fetch assigned a distinct library copy (`left` = copies left per class), plus
// `extra` (0 = none: the unknown draw's colour, see PlanMatch). `work` caps the enumeration; -1 = exhausted (the caller
// then lets the dual stand).
int BestMatch(const DeferInput& in, int now, std::vector<int> left, int k, const std::vector<int>& pips, long& work,
              int extra)
{
    const int n_hl = static_cast<int>(in.hand_lands.size());
    const int n_u = n_hl + static_cast<int>(in.hand_fetches.size());
    const int take = std::min(k, n_u);
    const int want = static_cast<int>(pips.size());
    int best = 0;
    std::vector<int> base = in.fixed;
    if (now != 0) { base.push_back(now); }
    if (extra != 0) { base.push_back(extra); }
    for (unsigned sub = 0; sub < (1u << n_u) && best < want; ++sub)
    {
        int bits = 0;
        for (unsigned t = sub; t != 0; t &= t - 1) { ++bits; }
        if (bits != take) { continue; }
        std::vector<int> srcs = base;
        std::vector<const FetchSrc*> fetches;
        for (const FetchSrc& f : in.held) { fetches.push_back(&f); }
        for (int u = 0; u < n_u; ++u)
        {
            if (((sub >> u) & 1u) == 0) { continue; }
            if (u < n_hl) { srcs.push_back(in.hand_lands[static_cast<std::size_t>(u)]); }
            else { fetches.push_back(&in.hand_fetches[static_cast<std::size_t>(u - n_hl)]); }
        }
        // Assign the fetches to distinct library copies; one try per distinct mask at each fetch (same-mask classes
        // only differ in which later fetch they leave a copy for, and the first with copies left is taken).
        std::function<void(std::size_t)> assign = [&](std::size_t i)
        {
            if (best >= want || --work < 0) { return; }
            if (i == fetches.size())
            {
                best = std::max(best, MaxMatch(pips, srcs));
                return;
            }
            unsigned tried = 0;   // masks tried at this level (a 32-bit set of the colour masks)
            bool any = false;
            for (int c : fetches[i]->reach)
            {
                const int m = in.lib[static_cast<std::size_t>(c)].mask;
                if (left[static_cast<std::size_t>(c)] <= 0 || (m != 0 && ((tried >> m) & 1u))) { continue; }
                if (m != 0) { tried |= 1u << m; }
                any = true;
                --left[static_cast<std::size_t>(c)];
                srcs.push_back(m);
                assign(i + 1);
                srcs.pop_back();
                ++left[static_cast<std::size_t>(c)];
                if (best >= want || work < 0) { return; }
            }
            if (!any) { assign(i + 1); }   // nothing left to find: the fetch whiffs
        };
        assign(0);
        if (work < 0) { return -1; }
    }
    return best;
}

// A plan's matching for a spell set first castable `k` land drops from now. Past the known future drops one UNKNOWN draw
// is a land of a single colour the hand asks for -- ADVERSARIALLY: the plan scores its worst colour. This is what keeps a
// 3+ colour deck on its duals: a basic leaves the plan able to finish only off the right colour of the next draw, where
// the dual's plan finishes off any (USER: "In decks with more than 2 colours you much more often need to get multiple
// shocks taking 6 or more damage.").
int PlanMatch(const DeferInput& in, int now, const std::vector<int>& left, int k, const std::vector<int>& pips,
              int demanded, long& work)
{
    const int n_u = static_cast<int>(in.hand_lands.size() + in.hand_fetches.size());
    if (k <= n_u || demanded == 0) { return BestMatch(in, now, left, k, pips, work, 0); }
    int worst = -1;
    for (int c = 0; c < 5; ++c)
    {
        if (((demanded >> c) & 1) == 0) { continue; }
        const int m = BestMatch(in, now, left, k, pips, work, 1 << c);
        if (m < 0) { return -1; }
        worst = worst < 0 ? m : std::min(worst, m);
    }
    return worst;
}
}  // namespace

// ---- LAND NEED AND THE BASICS RULE (set6 fix A, 2026-12-26; DuelProviders.h) ------------------------------------------
bool DuelLandNeedOn()
{
    static const bool on = EnvOn("MTG_DUEL_LAND_NEED", true);   // DEFAULT ON; =0 -> the colour-level ruled prune only
    return heurarm::Flag(heurarm::DUEL_LAND_NEED, on);
}
bool BasicsVsPunisherOn()
{
    static const bool on = EnvOn("MTG_DUEL_BASICS_VS_PUNISHER", true);   // DEFAULT ON (USER rule 2026-12-26); =0 off
    return heurarm::Flag(heurarm::DUEL_BASICS_VS_PUNISHER, on);
}
bool BasicsRuleLive(const OpponentProfile& opp)
{
    return duelhook::t_land_life && opp.punishes_nonbasics && BasicsVsPunisherOn();
}
bool DuelLandOrderLive() { return duelhook::t_land_life && DuelLandNeedOn() && !ColourNeedLive(); }

// ---- THE END-OF-OPPONENT'S-TURN FETCH RULE (s10fix-cyc2 item 1; DuelProviders.h) -------------------------------------
const char* EotFetchHoldName(int why)
{
    switch (why)
    {
        case kEotCrack:        return "crack";
        case kEotHoldLandfall: return "landfall";
        case kEotHoldLife:     return "life";
        case kEotHoldKnownTop: return "known-top";
        default:               return "?";
    }
}
bool EotFetchRuleOn()
{
    static const bool on = EnvOn("MTG_DUEL_EOT_FETCH_RULE", true);   // DEFAULT ON (USER rule); =0 -> searched crack-vs-hold
    return heurarm::Flag(heurarm::DUEL_EOT_FETCH_RULE, on);
}
bool FetchHoldKnownTopOn()
{
    static const bool on = EnvOn("MTG_FETCH_HOLD_KNOWN_TOP", true);   // DEFAULT ON (USER 2026-12-31); =0 -> no exception
    return heurarm::Flag(heurarm::FETCH_HOLD_KNOWN_TOP, on);
}
bool LandfallPayoffHeld(const GameState& s, int me)
{
    auto payoff = [](const CardDefinition& d)
    { return DefHasLandfallTrigger(d.params) || d.params.landfall_damage > 0 || d.params.cast_lifegain_landfall > 0; };
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != me || q.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
        if (d != nullptr && DefHasLandfallTrigger(d->params)) { return true; }
    }
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && payoff(*d)) { return true; }
    }
    return false;
}
int OpposingBoardReach(const GameState& s, int me)
{
    const int opp_ix = 1 - me;
    // s11fix-repro: Grim Lavamancer's "{R}, {T}, exile two cards from your graveyard: 2 damage to any target" is a
    // tap-pinger too (it was missed: only tap_ping_damage was read). One activation per turn ({T}), and only while the
    // controller's graveyard holds the two cards it exiles (public).
    const bool gy2 = s.players[static_cast<std::size_t>(opp_ix)].graveyard.size() >= 2;
    int reach = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == me || q.def_absent) { continue; }
        int c = 0;
        if (q.card.IsCreature() || q.is_animated)
        { c = std::max(0, CombatPowerOf(q, s)) * (CreatureHasDoubleStrike(q, s) ? 2 : 1); }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
        int ping = d != nullptr ? d->params.tap_ping_damage : 0;
        if (d != nullptr && gy2) { ping = std::max(ping, d->params.tap_graveyard_exile_damage); }
        // s11fix-repro: a planeswalker's face-damage loyalty ability (Chandra, Torch of Defiance's +1: 2 damage to each
        // opponent unless it casts the exiled card), one per turn, at its current loyalty.
        if (d != nullptr && q.card.HasType(CardType::Planeswalker))
        {
            for (const auto& la : d->params.loyalty_abilities)
            {
                const bool face = la.effect == "exile_top_cast_or_damage" || la.effect == "face_damage"
                               || la.effect == "damage_any_gain_life";
                if (face && (la.delta >= 0 || q.loyalty >= -la.delta)) { ping = std::max(ping, la.amount); }
            }
        }
        reach += std::max(c, ping);
    }
    return reach;
}
bool EotLifeSaveOnlyOn()
{
    // DEFAULT ON (s11fix-repro; USER question pending: the life exception's definition); =0 -> the allowance band holds
    // even when the fetch's mana is needed on our coming turn.
    static const bool on = EnvOn("MTG_DUEL_EOT_LIFE_SAVE_ONLY", true);
    return on;
}
bool FetchManaNeededNextTurn(const GameState& s, int me)
{
    int src = 0;       // our mana sources on our coming turn, the fetch in question excepted
    int fetches = 0;   // held fetches (each one is a source; one of them is the fetch being decided)
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != me || q.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
        if (q.card.IsLand())
        {
            if (d != nullptr && !d->params.fetch_land_types.empty()) { ++fetches; }
            else { ++src; }
            continue;
        }
        if (d != nullptr && !d->params.produces.empty()) { ++src; }   // a mana creature / rock (untapped by then)
    }
    if (fetches > 1) { src += fetches - 1; }
    bool land_in_hand = false;
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand) { land_in_hand = land_in_hand || c.IsLand(); }
    if (land_in_hand) { ++src; }   // the coming turn's land drop
    for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
    {
        if (c.IsLand()) { continue; }
        if (c.m_mana_cost.ManaValue() == src + 1) { return true; }   // castable with the fetch's mana, not without it
    }
    return false;
}
bool FetchLifeUnaffordable(const GameState& s, int me, const OpponentProfile& opp)
{
    const int life = s.players[static_cast<std::size_t>(me)].life;
    if (life <= 1) { return true; }
    const int board = OpposingBoardReach(s, me);
    // Paying puts us within the visible board's reach: hold, and our turn's search decides whether the point is spent.
    if (life - 1 <= board) { return true; }
    if (!opp.pressures_life || life - 1 > board + kEotBurnAllowance) { return false; }
    // The burn allowance band (one Bolt from hand): hold only where holding can SAVE the point. When a card in hand needs
    // this fetch's mana on our coming turn, the point is paid there anyway, so the rule's crack stands ("crack it as late
    // as we can prior to needing the mana"), and the shuffle comes before our draw.
    return !(EotLifeSaveOnlyOn() && FetchManaNeededNextTurn(s, me));
}
std::vector<Card> KnownLibraryTop(const GameState& s, int me)
{
    std::vector<Card> out;
    const Library& lib = s.players[static_cast<std::size_t>(me)].library;
    const std::size_t n = std::min<std::size_t>(32, lib.size());
    for (std::size_t i = 0; i < n; ++i) { if (lib.KnownAt(i)) { out.push_back(lib.RawAt(i)); } }
    return out;
}
void EotNextTurnView(const GameState& s, int me, GameState& out)
{
    out = s;
    out.active_player_index = me;
    out.players[static_cast<std::size_t>(me)].lands_played_this_turn = 0;
    out.floating_mana = ManaPool{};
    for (Permanent& q : out.battlefield) { if (q.controller_index == me) { q.tapped = false; } }
}
int EotFetchHoldOf(const GameState& s, int me, const OpponentProfile& opp, const DecisionProvider& prov)
{
    if (!EotFetchRuleOn()) { return -1; }
    if (LandfallPayoffHeld(s, me)) { return kEotHoldLandfall; }
    if (FetchLifeUnaffordable(s, me, opp)) { return kEotHoldLife; }
    if (FetchHoldKnownTopOn())
    {
        const std::vector<Card> top = KnownLibraryTop(s, me);
        if (!top.empty())
        {
            GameState v;
            EotNextTurnView(s, me, v);
            if (prov.KnownTopWorthHolding(v, me, top)) { return kEotHoldKnownTop; }
        }
    }
    return kEotCrack;
}

bool IsBasicLandDef(const CardDefinition& d) { return d.card.IsLand() && d.card.HasSupertype(Supertype::Basic); }

namespace
{
int LandNeedScoreX(const GameState& state, int controller, const std::vector<const CardDefinition*>& lands,
                   int extra_src);
// A hand land as next turn's source: its colours; a fetch's, the basic types it finds (Windswept Heath: W or G).
int HandLandMask(const CardDefinition& d)
{
    if (d.params.fetch_land_types.empty()) { return ProducedColours(d) & 31; }
    int m = 0;
    for (const std::string& t : d.params.fetch_land_types)
    {
        if (t == "Plains") { m |= 1; }
        else if (t == "Island") { m |= 2; }
        else if (t == "Swamp") { m |= 4; }
        else if (t == "Mountain") { m |= 8; }
        else if (t == "Forest") { m |= 16; }
    }
    return m;
}
}  // namespace

int LandNeedScoreNext(const GameState& state, int controller, const std::vector<const CardDefinition*>& lands)
{
    int best = LandNeedScoreX(state, controller, lands, 0);
    std::vector<int> seen;
    for (const Card& c : state.players[static_cast<std::size_t>(controller)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || !d->card.IsLand()) { continue; }
        const int m = HandLandMask(*d);
        if (m == 0 || std::find(seen.begin(), seen.end(), m) != seen.end()) { continue; }
        seen.push_back(m);
        best = std::max(best, LandNeedScoreX(state, controller, lands, m));
    }
    return best;
}

int LandNeedScore(const GameState& state, int controller, const std::vector<const CardDefinition*>& lands)
{ return LandNeedScoreX(state, controller, lands, 0); }

namespace
{
int LandNeedScoreX(const GameState& state, int controller, const std::vector<const CardDefinition*>& lands,
                   int extra_src)
{
    // The hand's coloured pips, one entry per pip (a hybrid pip is one entry met by either colour; at most 4 of one
    // colour per card: a matching against a handful of sources never uses more).
    std::vector<int> pips;
    std::vector<std::string> hosts;   // a land Aura's host subtype (Utopia Sprawl: Forest)
    const Player& pl = state.players[static_cast<std::size_t>(controller)];
    for (const Card& c : pl.hand)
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
            pips.push_back((1 << a) | (1 << b));
        }
        for (int k = 0; k < 5; ++k) { for (int n = 0; n < std::min(flat[k], 4); ++n) { pips.push_back(1 << k); } }
        if (d->params.is_land_aura && !d->params.land_aura_host_subtype.empty())
        { hosts.push_back(d->params.land_aura_host_subtype); }
    }
    // Our mana sources (a battlefield fetchland makes no mana), then the candidate's lands.
    std::vector<int> srcs;
    bool have_host[8] = { false, false, false, false, false, false, false, false };
    auto has_sub = [](const Card& k, const std::string& sub)
    {
        const std::uint16_t id = SubtypeRegistry::Instance().Id(sub);
        return id != SubtypeRegistry::kNone && k.m_subtypes.HasId(id);
    };
    for (const Permanent& q : state.battlefield)
    {
        if (q.controller_index != controller || q.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
        if (d == nullptr || !d->params.fetch_land_types.empty()) { continue; }
        const int col = ProducedColours(*d) & 31;
        if (col != 0) { srcs.push_back(col); }
        if (q.card.IsLand())
        { for (std::size_t h = 0; h < hosts.size() && h < 8; ++h) { if (has_sub(q.card, hosts[h])) { have_host[h] = true; } } }
    }
    // Tie-break (below every other term): the colour the hand is most short of, pips minus the sources already in play.
    // Two sources meet two pips whichever colour the second one makes, so MaxMatch alone cannot tell Plains from Forest
    // beside Temple Garden for a hand of Opalescence, Sterling Grove and Idyllic Tutor (four W pips, three G).
    int deficit[5] = { 0, 0, 0, 0, 0 };
    for (int m : pips) { for (int k = 0; k < 5; ++k) { if (m == (1 << k)) { ++deficit[k]; } } }
    for (int c : srcs) { for (int k = 0; k < 5; ++k) { if ((c & (1 << k)) != 0) { --deficit[k]; } } }
    if (extra_src != 0) { srcs.push_back(extra_src); }
    int short_of = 0;
    for (const CardDefinition* d : lands)
    {
        if (d == nullptr) { continue; }
        const int col = ProducedColours(*d) & 31;
        for (int k = 0; k < 5; ++k) { if ((col & (1 << k)) != 0) { short_of = std::max(short_of, deficit[k]); } }
    }
    short_of = std::min(short_of, 7);
    int host_bonus = 0;
    std::vector<char> host_got(hosts.size(), 0);
    for (const CardDefinition* d : lands)
    {
        if (d == nullptr) { continue; }
        const int col = ProducedColours(*d) & 31;
        if (col != 0) { srcs.push_back(col); }
        for (std::size_t h = 0; h < hosts.size() && h < 8; ++h)
        {
            if (have_host[h] || host_got[h] || !has_sub(d->card, hosts[h])) { continue; }
            host_got[h] = 1;
            ++host_bonus;
        }
    }
    // ...and how many of the hand's distinct colour demands (a colour; a hybrid pair) some source meets at all: one dual
    // source pays one pip either way, yet it leaves both colours castable where a basic leaves one.
    std::vector<int> kinds;
    for (int m : pips) { if (std::find(kinds.begin(), kinds.end(), m) == kinds.end()) { kinds.push_back(m); } }
    int covered = 0;
    for (int m : kinds)
    { for (int c : srcs) { if ((m & c) != 0) { ++covered; break; } } }
    return 8 * (4 * MaxMatch(pips, srcs) + 2 * covered + std::min(host_bonus, 1)) + short_of;
}
}  // namespace

int LandNeedScoreOf(const GameState& state, int controller, const std::vector<std::string>& names)
{
    std::vector<const CardDefinition*> v;
    for (const std::string& n : names) { v.push_back(CardDatabase::Instance().Lookup(n)); }
    return LandNeedScore(state, controller, v);
}

bool BestBasicFirst(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn)
{
    if (cands.size() <= 1) { return false; }
    std::vector<int> need(cands.size(), 0);
    int best = -1;
    bool any_nonbasic = false;
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        // Off our turn (the end-of-turn crack) the land is next turn's mana, and next turn's land drop comes first.
        if (off_turn) { need[i] = LandNeedScoreNext(state, controller, { CardDatabase::Instance().Lookup(cands[i]) }); }
        else { need[i] = LandNeedScoreOf(state, controller, { cands[i] }); }
        best = std::max(best, need[i]);
        const CardDefinition* d = CardDatabase::Instance().Lookup(cands[i]);
        if (d == nullptr || !IsBasicLandDef(*d)) { any_nonbasic = true; }
    }
    if (!any_nonbasic) { return false; }   // all basic: the rule has nothing to order
    // A basic paying as much as the best target (coarse score); among those, the one making the short colour.
    int pick = -1;
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(cands[i]);
        if (d == nullptr || !IsBasicLandDef(*d) || LandNeedCoarse(need[i]) < LandNeedCoarse(best)) { continue; }
        if (pick < 0 || need[i] > need[static_cast<std::size_t>(pick)]) { pick = static_cast<int>(i); }
    }
    if (pick < 0) { return false; }
    // An ORDER (USER 2026-12-28: "not a hard prune"): the basic first, every other target kept in its order.
    std::rotate(cands.begin(), cands.begin() + pick, cands.begin() + pick + 1);
    return true;
}

void PutFirst(std::vector<std::string>& cands, const std::string& name)
{
    const auto it = std::find(cands.begin(), cands.end(), name);
    if (it != cands.end()) { std::rotate(cands.begin(), it, it + 1); }
    else { cands.insert(cands.begin(), name); }
}

void DuelLandPickOrder(const GameState& state, int controller, bool basics_first, bool by_need,
                       std::vector<std::vector<std::string>>& picks)
{
    if (picks.size() < 2) { return; }
    std::vector<int> need(picks.size(), 0), basic(picks.size(), 0);
    int best = -1;
    for (std::size_t i = 0; i < picks.size(); ++i)
    {
        need[i] = LandNeedScoreOf(state, controller, picks[i]);
        bool all_basic = !picks[i].empty();
        for (const std::string& n : picks[i])
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(n);
            if (d == nullptr || !IsBasicLandDef(*d)) { all_basic = false; }
        }
        basic[i] = all_basic ? 1 : 0;
        best = std::max(best, need[i]);
    }
    if (std::find(basic.begin(), basic.end(), 0) == basic.end()) { basics_first = false; }   // nothing to choose
    std::vector<std::size_t> o(picks.size());
    for (std::size_t i = 0; i < o.size(); ++i) { o[i] = i; }
    // The basics rule first (a basic that pays everything the best pick pays), then need, then the provider's order.
    auto top_basic = [&](std::size_t i)
    { return basics_first && basic[i] != 0 && LandNeedCoarse(need[i]) >= LandNeedCoarse(best); };
    std::stable_sort(o.begin(), o.end(), [&](std::size_t a, std::size_t b)
    {
        if (top_basic(a) != top_basic(b)) { return top_basic(a); }
        return (by_need || top_basic(a)) && need[a] > need[b];
    });
    std::vector<std::vector<std::string>> out;
    out.reserve(picks.size());
    for (std::size_t i : o) { out.push_back(std::move(picks[i])); }
    picks = std::move(out);
}

int DuelFetchDeferBasic(const GameState& state, int controller, const std::vector<std::string>& cands, int dual,
                        const std::vector<std::string>* fetch_types)
{
    if (dual < 0 || dual >= static_cast<int>(cands.size()) || cands.size() < 2) { return -1; }
    const CardDatabase& db = CardDatabase::Instance();
    const CardDefinition* dd = db.Lookup(cands[static_cast<std::size_t>(dual)]);
    // Only a pay-life shock: against any other dual a basic saves no life.
    if (dd == nullptr || dd->params.etb_pay_life_to_untap <= 0) { return -1; }
    const int dual_mask = ProducedColours(*dd);

    DeferInput in;
    const Player& pl = state.players[static_cast<std::size_t>(controller)];
    // The library's land classes (by name).
    std::vector<std::string> lib_names;
    for (const Card& c : pl.library)
    {
        const CardDefinition* d = db.LookupCached(c);
        const Card& card = d != nullptr ? d->card : c;
        if (!card.IsLand()) { continue; }
        const std::string& nm = c.m_name.str();
        auto it = std::find(lib_names.begin(), lib_names.end(), nm);
        if (it != lib_names.end()) { ++in.lib[static_cast<std::size_t>(it - lib_names.begin())].count; continue; }
        lib_names.push_back(nm);
        LibLand l;
        l.mask = d != nullptr ? ProducedColours(*d) : 0;
        l.count = 1;
        l.card = d != nullptr ? &d->card : &c;
        in.lib.push_back(l);
    }
    auto reach_of = [&](const CardDefinition& f)
    {
        FetchSrc r;
        for (std::size_t i = 0; i < in.lib.size(); ++i)
        { if (HasAnySubtype(*in.lib[i].card, f.params.fetch_land_types)) { r.reach.push_back(static_cast<int>(i)); } }
        return r;
    };
    bool dropped = fetch_types == nullptr;   // the cracking fetch: not a remaining one (a held copy first)
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = db.LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (!d->params.fetch_land_types.empty() && d->card.IsLand())
        {
            if (!dropped && SameFetchTypes(*d, *fetch_types)) { dropped = true; continue; }
            in.held.push_back(reach_of(*d));
            continue;
        }
        const int m = ProducedColours(*d);
        if (m == 0) { continue; }
        in.fixed.push_back(m);
        in.board_mana += std::max(1, d->params.produces_amount);
    }
    for (const Card& c : pl.hand)
    {
        const CardDefinition* d = db.LookupCached(c);
        if (d == nullptr) { continue; }
        if (d->card.IsLand())
        {
            if (!d->params.fetch_land_types.empty())
            {
                if (!dropped && SameFetchTypes(*d, *fetch_types)) { dropped = true; continue; }
                in.hand_fetches.push_back(reach_of(*d));
            }
            else { in.hand_lands.push_back(ProducedColours(*d)); }
            continue;
        }
        const ManaCost& m = d->card.m_mana_cost;
        int flat[5] = { m.white, m.blue, m.black, m.red, m.green };
        std::vector<int> pips;
        for (int h = 0; h < m.hybrid_count && h < 6; ++h)
        {
            const int a = m.hybrid_pair[h] >> 4, b = m.hybrid_pair[h] & 15;
            if (a < 0 || a > 4 || b < 0 || b > 4) { continue; }
            if (flat[a] > 0) { --flat[a]; }
            pips.push_back((1 << a) | (1 << b));
        }
        for (int k = 0; k < 5; ++k) { for (int n = 0; n < std::min(flat[k], 7); ++n) { pips.push_back(1 << k); } }
        in.spells.push_back(std::move(pips));
        in.mv.push_back(m.ManaValue());
    }
    const int n_sp = static_cast<int>(in.spells.size());
    const int n_u = static_cast<int>(in.hand_lands.size() + in.hand_fetches.size());
    if (n_sp > 10 || n_u > 7) { return -1; }

    // The colours the hand asks for (a hybrid pip asks for either: it never makes a colour "needed").
    int demanded = 0;
    for (const std::vector<int>& ps : in.spells) { for (int pm : ps) { if (Popcount(pm) == 1) { demanded |= pm; } } }

    // The spell sets to test, deduplicated by (mana value, sorted pips).
    std::set<std::pair<int, std::vector<int>>> sets;
    const int mana_now = in.board_mana + static_cast<int>(in.held.size()) + 1;
    for (unsigned sub = 1; sub < (1u << n_sp); ++sub)
    {
        int mvs = 0;
        std::vector<int> pips;
        for (int i = 0; i < n_sp; ++i)
        {
            if (((sub >> i) & 1u) == 0) { continue; }
            mvs += in.mv[static_cast<std::size_t>(i)];
            pips.insert(pips.end(), in.spells[static_cast<std::size_t>(i)].begin(),
                        in.spells[static_cast<std::size_t>(i)].end());
        }
        if (pips.empty() || mvs - mana_now > n_u + 1) { continue; }
        std::sort(pips.begin(), pips.end());
        sets.insert({ mvs, std::move(pips) });
    }

    std::vector<int> left_all(in.lib.size());
    for (std::size_t i = 0; i < in.lib.size(); ++i) { left_all[i] = in.lib[i].count; }
    auto lib_minus = [&](const std::string& nm)
    {
        std::vector<int> l = left_all;
        auto it = std::find(lib_names.begin(), lib_names.end(), nm);
        if (it != lib_names.end()) { --l[static_cast<std::size_t>(it - lib_names.begin())]; }
        return l;
    };
    const std::vector<int> left_dual = lib_minus(cands[static_cast<std::size_t>(dual)]);

    int pick = -1, pick_cover = -1;
    for (std::size_t bi = 0; bi < cands.size(); ++bi)
    {
        const CardDefinition* bd = db.Lookup(cands[bi]);
        if (bd == nullptr || !bd->card.IsLand() || !bd->card.HasSupertype(Supertype::Basic)) { continue; }
        const int bmask = ProducedColours(*bd);
        const std::vector<int> left_basic = lib_minus(cands[bi]);
        // (1) COVERAGE of every hand-asked colour the dual adds over this basic.
        bool covered = true;
        for (int c = 0; c < 5 && covered; ++c)
        {
            const int bit = 1 << c;
            if ((dual_mask & ~bmask & demanded & bit) == 0) { continue; }
            bool have = false;
            for (int m : in.fixed) { have = have || (m & bit) != 0; }
            for (int m : in.hand_lands) { have = have || (m & bit) != 0; }
            auto reaches = [&](const FetchSrc& f)
            {
                for (int i : f.reach)
                { if (left_basic[static_cast<std::size_t>(i)] > 0 && (in.lib[static_cast<std::size_t>(i)].mask & bit) != 0) { return true; } }
                return false;
            };
            for (const FetchSrc& f : in.held) { have = have || reaches(f); }
            for (const FetchSrc& f : in.hand_fetches) { have = have || reaches(f); }
            covered = have;
        }
        if (!covered) { continue; }
        // (2) SIMULTANEOUS NEED, turn by turn: the basic plan pays every spell set as much as the dual plan does.
        bool ok = true;
        long work = 20000;   // enumeration cap per basic; exhausted -> the dual stands
        for (const auto& st : sets)
        {
            const int k = std::max(0, st.first - mana_now);
            const int md = PlanMatch(in, dual_mask, left_dual, k, st.second, demanded, work);
            if (md < 0) { ok = false; break; }
            if (md == 0) { continue; }
            const int mb = PlanMatch(in, bmask, left_basic, k, st.second, demanded, work);
            if (mb < 0 || mb < md) { ok = false; break; }
        }
        if (!ok) { continue; }
        int cover = Popcount(bmask & demanded);
        if (cover > pick_cover) { pick = static_cast<int>(bi); pick_cover = cover; }
    }
    return pick;
}

void DuelFetchDeferFront(const GameState& state, int controller, const std::vector<std::string>& fetch_types,
                         std::vector<std::string>& ranked)
{
    if (ranked.size() < 2 || !duelhook::t_land_life || duelhook::t_fetch_off_turn || !DuelFetchDeferOn()) { return; }
    const int b = DuelFetchDeferBasic(state, controller, ranked, 0, &fetch_types);
    if (b > 0) { std::rotate(ranked.begin(), ranked.begin() + b, ranked.begin() + b + 1); }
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
                                           const DecisionProvider& opp_goldfish, OpponentProfile* profile_out,
                                           const LifeDanger* danger)
{
    // The opponent's lock pieces are named by ITS duel class; the answer does not depend on a profile, so a probe
    // instance with the empty profile asks it.
    const DecisionProvider* opp_duel = DuelProviderFor(opp_goldfish, OpponentProfile{});
    OpponentProfile prof = DeriveOpponentProfile(opp_deck, opp_duel);
    prof.threat_owner = opp_duel;   // E1: the owner's ThreatTier declaration (read only behind MTG_DUEL_THREAT_ORDER)
    prof.life_danger = danger;      // the measured life-danger curve (read only behind the NEED / life-leaf levers)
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
int TeraLandBreadth(const Permanent& q)
{
    const CardDefinition* d = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
    if (d == nullptr) { return 0; }
    std::vector<Color> colors = d->params.produces;
    std::sort(colors.begin(), colors.end());
    colors.erase(std::unique(colors.begin(), colors.end()), colors.end());
    return static_cast<int>(colors.size());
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
    // Within a land tier, extra mana and fixing matter more than its printed mana value.
    const int yield = q.card.IsLand() ? TeraYield(s, q) : 0;
    const int breadth = q.card.IsLand() ? TeraLandBreadth(q) : 0;
    return (tier << 24) + (static_cast<long long>(yield) << 16)
         + (static_cast<long long>(breadth) << 8) + (static_cast<long long>(mv) << 4)
         + (q.tapped ? 0 : 1);
}
}  // namespace

// S11FIX-LETHAL item 3: the land walks the opponent's creatures have against `controller` NOW (EvasionOf reads a lord's
// grant, a projection's included): bit 1 islandwalk, 2 swampwalk, 4 mountainwalk.
static int OpposingLandwalkMask(const GameState& s, int controller)
{
    int mask = 0;
    for (const Permanent& a : s.battlefield)
    {
        if (a.controller_index == controller || !(a.card.IsCreature() || a.is_animated)) { continue; }
        const std::uint16_t ev = ctrlblock::EvasionOf(s, a);
        if ((ev & CardParams::kEvIslandwalk) != 0 || a.card.HasKeyword(Keyword::Islandwalk)) { mask |= 1; }
        if (a.card.HasKeyword(Keyword::Swampwalk)) { mask |= 2; }
        if ((ev & CardParams::kEvMountainwalk) != 0) { mask |= 4; }
    }
    return mask;
}
static bool TeraLandwalkEnablerIn(const GameState& s, int controller, const Permanent& q, int mask)
{
    if (mask == 0 || q.controller_index != controller || !q.card.IsLand() || q.is_animated) { return false; }
    if ((mask & 1) != 0 && (CardHasSubtype(q.card, "Island") || LandTypeChangedToIsland(s, q))) { return true; }
    if ((mask & 2) != 0 && CardHasSubtype(q.card, "Swamp")) { return true; }
    if ((mask & 4) != 0 && CardHasSubtype(q.card, "Mountain")) { return true; }
    return false;
}

bool TeraLandwalkEnabler(const GameState& s, int controller, const Permanent& q)
{
    if (q.controller_index != controller || !q.card.IsLand()) { return false; }
    return TeraLandwalkEnablerIn(s, controller, q, OpposingLandwalkMask(s, controller));
}

int TeraOwnVictimClass(const GameState& s, int controller, const Permanent& q)
{
    const int base = DefaultEtbDestroyVictimClass(s, controller, q);
    if (base < 0) { return base; }
    int cls = base;
    // Plain one-mana Forests remain the cheapest victims. A land that produces
    // extra mana, fixes colours, or carries an Aura stays with the valuable lands.
    if (q.card.IsLand() && (TeraYield(s, q) > 1 || TeraLandBreadth(q) > 1 || TeraAuraHosted(s, q))) { cls = 2; }
    // S11FIX-LETHAL item 3 (USER item 9: "we need a good ranking here of the opponents and our permanents"): an own land
    // whose type lets the opponent's creatures walk past every blocker -- the Turntimber a kicked Tide Shaper made an
    // Island under lord-granted islandwalk (S11__Merfolk__Stompy__01 seq 39-40) -- is eaten FIRST (class 0); every
    // other victim moves one class back (up to kEtbVictimClassMax). Only while such a land and such a walker exist, so
    // every other board keeps its classes exactly. An order: the own count K stays the searched axis (K = 0 included).
    const int mask = OpposingLandwalkMask(s, controller);
    if (mask == 0) { return cls; }
    bool any = false;
    for (const Permanent& l : s.battlefield) { if (TeraLandwalkEnablerIn(s, controller, l, mask)) { any = true; break; } }
    if (!any) { return cls; }
    return TeraLandwalkEnablerIn(s, controller, q, mask) ? 0 : cls + 1;
}

void TeraOpposingOrder(const GameState& s, int controller, const OpponentProfile& opp, std::vector<int>& reps)
{
    // prunes-deck item 9 (MTG_DUEL_PERM_RANK, DEFAULT OFF): the shared permanent ranking -- the OWNER's declared threat
    // tier above this order's role classes (deckprune::PermanentRankKey), e.g. Merfolk's charged Aether Vial (T1) over
    // a Spreading Seas, EE's live-combo Opalescence first.
    const bool rank = deckprune::PermRankOn();
    auto key = [&](int i)
    {
        const long long c = TeraOrderScore(s, controller, opp, s.battlefield[static_cast<std::size_t>(i)]);
        return rank ? deckprune::PermanentRankKey(s, i, opp, c) : c;
    };
    std::stable_sort(reps.begin(), reps.end(), [&](int a, int b) { return key(a) > key(b); });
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
    // DESPERATE (life <= 5, or the opposing board's power is lethal next swing): no longer only an own-count widener.
    const bool desperate = me.life <= 5 || (opp_power > 0 && me.life <= opp_power);
    // MANA DENIAL vs a fast deck (set7 S7__MBurn__Stompy__01 seq 56: Stompy at 2 life, Burn on exactly two lands, and
    // destroying both was the only out -- the menu offered own lands only). "No Elephants against a fast deck" is the
    // right default while the race is open, but when we are desperate, or Terastodon reaches EVERY opposing land
    // (<= 3: the hand is stranded), the opposing lands are UNCERTAIN (0: searched), never collapsed out. This only
    // admits lines; the search decides whether the Elephants it hands over cost more than the stranded hand.
    const bool fast_land_margin = fast && (desperate || opp_lands <= 3);
    const bool combo_reach = deckprune::PermRankOn() && deckprune::ComboWithinLandReach(s, controller, opp);
    verdict.assign(reps.size(), 0);
    for (std::size_t i = 0; i < reps.size(); ++i)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(reps[i])];
        int v = 0;
        if (TeraLockPiece(opp, q) || TeraHoldsOurCard(s, controller, q)) { v = 1; }
        else if (fast) { v = (q.card.IsLand() && !fast_land_margin) ? -1 : 0; }
        else if (q.card.IsLand())
        {
            if (TeraAuraHosted(s, q) || TeraBounceLand(q) || TeraYield(s, q) > 1)
            { v = developing ? 1 : 0; }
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
        // prunes-deck item 9 (MTG_DUEL_PERM_RANK, DEFAULT OFF): a nonland permanent its OWNER declares T1 or above is
        // clearly worth an Elephant (as a lock piece is); and while the opponent's combo piece is within land reach
        // (deckprune::ComboWithinLandReach, USER 12-31: "you might even consider it against Cyclone destroying their
        // lands so they cannot land Cyclone at all") a land is never collapsed OUT: it becomes searched (0).
        if (deckprune::PermRankOn())
        {
            if (!q.card.IsLand() && deckprune::OwnerDeclaresKeyThreat(s, reps[i], opp)) { v = 1; }
            if (q.card.IsLand() && v < 0 && combo_reach) { v = 0; }
        }
        verdict[i] = v;
    }
    // OWN side (USER 2026-12-20: "hitting our own land when it prevents important followups is likely one of those
    // cases that we wouldn't want to do unless we are desperate"). The follow-up need is the largest mana value in hand
    // (a threat, a tutor, Natural Order, the next big body), at least 4 (a draw step's fatty). Own victims in the deck's
    // order are clearly worth less than an Elephant while the mana left still meets that need (collapsed IN). A
    // non-mana engine permanent is important even when its mana yield is zero (Call of the Wild is the obvious
    // example), so stop before one. Past that boundary, own victims are collapsed OUT unless we are DESPERATE
    // (life <= 5, or the opposing board's power is lethal next swing), when the rest reach the uncertain margin.
    int need = 4;
    bool self_skipped = false;   // the Terastodon being cast is not its own follow-up
    for (const Card& c : me.hand)
    {
        // Hand cards dealt from a decklist are name-only handles: their own cost
        // is {0}. Read the definition so an expensive follow-up actually
        // protects the mana it needs from our own Terastodon trigger.
        const CardDefinition* hd = CardDatabase::Instance().LookupCached(c);
        const Card& card = hd != nullptr ? hd->card : c;
        if (card.IsLand()) { continue; }
        if (!self_skipped && card.m_name == def.card.m_name) { self_skipped = true; continue; }
        need = std::max(need, card.m_mana_cost.ManaValue());
    }
    int mana = 0;
    for (const Permanent& q : s.battlefield) { if (q.controller_index == controller) { mana += TeraYield(s, q); } }
    const int own_cap = std::min(kmax, CountEtbDestroyTargets(s, controller));
    const std::vector<int> victims = TeraOwnVictims(s, controller, own_cap);
    own_kmin = 0;
    for (int num : victims)
    {
        int y = 0;
        bool important = false;
        for (const Permanent& q : s.battlefield)
        {
            if (q.card.m_number != num) { continue; }
            y = TeraYield(s, q);
            const CardDefinition* qd = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
            important = !q.card.IsLand() && (qd == nullptr || !qd->params.mana_rock);
            break;
        }
        if (important) { break; }
        if (mana - y < need) { break; }
        mana -= y;
        ++own_kmin;
    }
    own_kmax = desperate ? own_cap : own_kmin;
    // S11FIX-LETHAL item 3: own victims at the front of the order that turn OFF an opposing landwalk (TeraOwnVictimClass
    // ranks them first) are searched whatever their mana: losing one land to make every walker blockable again is
    // exactly the defensive line (S11__Merfolk__Stompy__01: Terastodon on our islandized Turntimber). K = 0 stays.
    {
        const int mask = OpposingLandwalkMask(s, controller);
        int walk = 0;
        for (int num : victims)
        {
            bool enabler = false;
            for (const Permanent& q : s.battlefield)
            { if (q.card.m_number == num) { enabler = TeraLandwalkEnablerIn(s, controller, q, mask); break; } }
            if (!enabler) { break; }
            ++walk;
        }
        own_kmax = std::max(own_kmax, std::min(walk, own_cap));
    }
    // An otherwise costly own target can still be worth an Elephant if the new 3/3
    // makes the next attack lethal. Keep that margin in the search instead of
    // declaring the permanent too important from its mana yield alone. This is
    // deliberately optimistic about blockers; the rollout evaluates the board.
    int next_power = std::max(0, def.card.m_power.value_or(0));
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == controller && (q.card.IsCreature() || q.is_animated))
        { next_power += std::max(0, q.EffectivePower() - q.temp_power_bonus); }
    }
    if (next_power < s.players[static_cast<std::size_t>(other)].life)
    {
        const int needed = (s.players[static_cast<std::size_t>(other)].life - next_power + 2) / 3;
        if (needed <= own_cap)
        {
            own_kmin = std::min(own_kmin, needed);
            own_kmax = std::max(own_kmax, needed);
        }
    }
    return true;
}

void TeraDefaultOpposingPick(const GameState& s, int controller, const CardDefinition& def,
                             const OpponentProfile& opp, std::vector<int>& out)
{
    std::vector<std::vector<int>> classes;
    TeraOppTargetClasses(s, controller, classes);   // ordered by this side's EtbDestroyOpposingOrder
    std::vector<int> reps;
    for (const auto& c : classes) { reps.push_back(c.front()); }
    std::vector<int> verdict;
    int own_min = 0, own_max = 0;
    if (!TeraMenuPrune(s, controller, def, opp, reps, verdict, own_min, own_max)) { return; }
    for (std::size_t i = 0; i < reps.size() && out.size() < 3; ++i)
    {
        if (verdict[i] > 0)
        { out.push_back(s.battlefield[static_cast<std::size_t>(reps[i])].card.m_number); }
    }
}
bool IslandizeIsNoOp(const GameState& s, const Permanent& land)
{
    if (LandTypeChangedToIsland(s, land)) { return true; }
    const CardDefinition* d = land.def_absent ? nullptr : CardDatabase::Instance().LookupCached(land.card);
    const Card& c = d != nullptr ? d->card : land.card;
    if (!c.HasSupertype(Supertype::Basic)) { return false; }
    bool island = false;
    for (const std::string& t : c.m_subtypes) { if (t == "Island") { island = true; } else { return false; } }
    return island;
}
}  // namespace duelprov

// s12fix-manaland: the early land-drop prune's STANDING MANA (declared and documented in DuelBase.h, namespace duelland).
// Per source the engine's own reading (ManaDefOf: grants, Living Plane, an opposing Karn; PermanentManaYield: land Auras,
// depletion / storage lands, Islandized lands, scaled dorks, Arbor Elf's gate), WITHOUT AvailableManaPool's "now" filters
// (tapped, CanTapNow) and WITHOUT its one-shot supply (sac-for-mana bodies, sac-outlet fodder, on-demand cracks, floating
// mana). An uncracked fetch land counts 1. A summoning-sick GRANTED body (Brightcap Badger's grant) is still skipped
// because ManaDefOf asks GrantedBodyCanTap; no small-set deck has a grant.
namespace duelland
{
int StandingMana(const GameState& s, int controller)
{
    const ManaGrant grant = LiveManaGrant(s, controller);
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller) { continue; }
        const CardDefinition* d = ManaDefOf(s, p, grant);
        if (d != nullptr && IsBaselineManaSource(*d))
        {
            if (d->params.sac_for_mana_amount > 0) { continue; }   // one-shot (Lotus Petal, Treasure, Lotus Bloom)
            n += std::max(0, PermanentManaYield(s, p, *d));
            continue;
        }
        // An uncracked fetch (Wooded Foothills, Scalding Tarn): no mana ability of its own, but by our next main it is
        // the land it fetches (the duel cracks it at the opponent's end step at the latest; DuelEotFetchHold).
        const CardDefinition* real = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
        if (real != nullptr && p.card.IsLand() && !real->params.fetch_land_types.empty()
            && real->params.land_search_activation_sacrifice_self)
        { ++n; }
    }
    return n;
}
}  // namespace duelland
