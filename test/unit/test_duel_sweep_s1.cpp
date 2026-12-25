// DUEL CLAUDE-PLAY SWEEP, work package S1 (engine correctness; docs/design/duel-claude-play-sweep-triage.md, flags 2-3).
//   * Flag 2: a Phantasmal Image copying an OPPONENT's creature copied the duel projection ("<name> (opp)", no definition,
//     baked P/T): an Image copy of the opponent's Craterhoof Behemoth got no enter pump, no haste and kept the "(opp)"
//     name (Merfolk G2-F1). CopiableCardOf now takes the printed card behind a projection. The copy faces the cross-audit
//     listed as open (Ghalta, Terastodon, enchantments animated by Opalescence) are each checked here, including the
//     copied face's searched axes on the Image cast (Terastodon targets + own K, Ghalta hold-back).
//   * Flag 3: human play's Terastodon target picks stopped when OUR side had no victim left, so an opposing noncreature
//     permanent could never be named in that case (MBurn F1's card).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "deck/DeckLoader.h"
#include "ai/SearchBudget.h"
#include "ai/AIEngine.h"
#include "core/GameEngine.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& SDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card SCard(const std::string& name, int number)
{
    Card c = SDef(name).card;
    c.m_number = number;
    return c;
}
void SPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = SCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
GameState SFresh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    duel::PrepareDuelState(s);
    return s;
}
// `mine` gets `theirs`'s board as the foreign side (player 1 projections numbered kProjBase + n), the duel channel's
// own Snapshot + Project.
void ProjectInto(GameState& mine, const GameState& theirs) { duel::Project(mine, duel::Snapshot(theirs)); }
const Permanent* SFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
// Resolve a Phantasmal Image cast (number 12) copying the permanent numbered `source` (the executor's stack entry).
void ResolveImage(GameState& s, int source, const std::string& pin = std::string(), int chosen_x = 0)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = SCard("Phantasmal Image", 12);
    e.controller_index = 0;
    e.enchant_target = source;
    e.tutor_target = pin;
    if (chosen_x > 0) { e.chosen_x = chosen_x; }
    REQUIRE(EffectHandler::Resolve(s, e, SDef("Phantasmal Image")));
}
int Elephants(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.is_token && p.controller_index == controller && CardHasSubtype(p.card, "Elephant")) { ++n; } }
    return n;
}
struct ImageFaceProvider : GenericProvider
{
    bool SearchesOpposingEtbTargets() const override { return true; }
    bool OffersPutSubset(const GameState&, int, const CardDefinition&) const override { return true; }
};
}  // namespace

TEST_CASE("Duel sweep S1: an Image copy of the opponent's Craterhoof is the printed card, with haste and the team pump")
{
    GameState stompy = SFresh();
    SPut(stompy, "Craterhoof Behemoth", 40);
    GameState mer = SFresh();
    SPut(mer, "Kumena's Speaker", 10);
    ProjectInto(mer, stompy);
    const int hoof = duel::kProjBase + 40;
    REQUIRE(SFind(mer, hoof) != nullptr);
    CHECK(SFind(mer, hoof)->card.m_name == "Craterhoof Behemoth (opp)");   // the projection the copy used to take
    const int speaker_power = SFind(mer, 10)->EffectivePower();

    ResolveImage(mer, hoof);
    const Permanent* copy = SFind(mer, 12);
    REQUIRE(copy != nullptr);
    CHECK(copy->controller_index == 0);
    CHECK(copy->card.m_name == "Craterhoof Behemoth");
    CHECK(copy->copy_printed_name == "Phantasmal Image");
    CHECK(CardHasSubtype(copy->card, "Illusion"));
    CHECK(copy->card.HasKeyword(Keyword::Haste));
    CHECK(copy->card.m_power.value_or(0) == 5);   // printed, not the projection's baked P/T
    // The copied enter trigger fires for the COPIER's team: X = 2 (Speaker and the copy).
    CHECK(SFind(mer, 10)->EffectivePower() == speaker_power + 2);
    CHECK(SFind(mer, hoof)->controller_index == 1);   // the original stays the opponent's
}

TEST_CASE("Duel sweep S1: CopiableCardOf keeps own cards and reads the printed card behind a live twin")
{
    GameState own = SFresh();
    SPut(own, "Kumena's Speaker", 10);
    CHECK(CopiableCardOf(own.battlefield.front()).m_name == "Kumena's Speaker");

    // Serra Ascendant travels as a WP9 live twin ("<name> (opp)" with a definition holding only its live statics).
    GameState other = SFresh();
    SPut(other, "Serra Ascendant", 41);
    GameState mine = SFresh();
    ProjectInto(mine, other);
    const Permanent* proj = SFind(mine, duel::kProjBase + 41);
    REQUIRE(proj != nullptr);
    const Card face = CopiableCardOf(*proj);
    CHECK(face.m_name == "Serra Ascendant");
    CHECK(face.m_number == duel::kProjBase + 41);
}

TEST_CASE("Duel sweep S1: an Image copy of the opponent's Ghalta puts the copier's hand and offers its hold-back")
{
    GameState stompy = SFresh();
    SPut(stompy, "Ghalta, Stampede Tyrant", 40);
    GameState mer = SFresh();
    for (int k = 0; k < 2; ++k) { SPut(mer, "Island", 200 + k); }
    ProjectInto(mer, stompy);
    mer.players[0].hand.push_back(SCard("Phantasmal Image", 12));
    mer.players[0].hand.push_back(SCard("Silvergill Adept", 13));
    mer.players[0].hand.push_back(SCard("Master of the Pearl Trident", 14));
    const int ghalta = duel::kProjBase + 40;

    // The searched cast: the copied trigger's hold-back rides the Image cast (put all = chosen_x 0 plus held masks).
    static const ImageFaceProvider prov;
    mer.m_provider = &prov;
    std::set<int> masks;
    for (const Action& a : TurnSolver::CollectActionsForTest(mer, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Phantasmal Image" && a.enchant_target == ghalta)
        { masks.insert(a.chosen_x); }
    }
    CHECK(masks.count(0) == 1);
    CHECK(masks.size() >= 3);   // put all, hold Adept, hold Master, hold both

    // Resolution (unpinned = put all): the copy is the legendary Ghalta under our control, and it puts OUR creature
    // cards from OUR hand.
    mer.m_provider = nullptr;
    mer.players[0].hand.erase(mer.players[0].hand.begin());   // the Image is on the stack
    ResolveImage(mer, ghalta);
    const Permanent* copy = SFind(mer, 12);
    REQUIRE(copy != nullptr);
    CHECK(copy->card.m_name == "Ghalta, Stampede Tyrant");
    CHECK(copy->controller_index == 0);
    CHECK(SFind(mer, 13) != nullptr);
    CHECK(SFind(mer, 14) != nullptr);
    CHECK(mer.players[0].hand.empty());
    CHECK(SFind(mer, ghalta) != nullptr);   // the opponent's Ghalta (a different controller: no legend rule)
}

TEST_CASE("Duel sweep S1: an Image copy of the opponent's Terastodon searches its targets, the opponent's included")
{
    GameState stompy = SFresh();
    SPut(stompy, "Terastodon", 40);
    SPut(stompy, "Forest", 41);
    SPut(stompy, "Sol Ring", 42);
    GameState mer = SFresh();
    for (int k = 0; k < 2; ++k) { SPut(mer, "Island", 200 + k); }
    ProjectInto(mer, stompy);
    mer.players[0].hand.push_back(SCard("Phantasmal Image", 12));
    const int tera = duel::kProjBase + 40, ring = duel::kProjBase + 42;

    static const ImageFaceProvider prov;
    mer.m_provider = &prov;
    std::set<std::pair<std::string, int>> pins;
    for (const Action& a : TurnSolver::CollectActionsForTest(mer, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Phantasmal Image" && a.enchant_target == tera)
        { pins.insert({ a.tutor_target.str(), a.chosen_x }); }
    }
    // One variant per (opposing set, own K): destroy nothing, our Islands, the opponent's Sol Ring / Forest, mixed.
    CHECK(pins.count({ "TD", 0 }) == 1);
    CHECK(pins.count({ TeraOppPin({ ring }), 0 }) == 1);
    CHECK(pins.size() > 4);
    for (const auto& p : pins) { CHECK(p.first.rfind("TD", 0) == 0); }   // no unpinned (provider-picked) variant

    // The executor resolves a pinned variant: the opponent's Sol Ring is destroyed and ITS controller gets the Elephant.
    mer.m_provider = nullptr;
    mer.players[0].hand.clear();
    ResolveImage(mer, tera, TeraOppPin({ ring }), 0);
    CHECK(SFind(mer, 12) != nullptr);
    CHECK(SFind(mer, 12)->card.m_name == "Terastodon");
    CHECK(SFind(mer, ring) == nullptr);
    CHECK(Elephants(mer, 1) == 1);
    CHECK(Elephants(mer, 0) == 0);
}

TEST_CASE("Duel sweep S1: human Terastodon picks can name the opponent's permanent when our side has no victim")
{
    // Our side: creatures only (no own noncreature permanent, so the rule's victim order is empty). The opponent:
    // Chandra (a planeswalker) and a Mountain. K = 1 must still ask, and the pick may be Chandra.
    GameState burn = SFresh();
    SPut(burn, "Chandra, Torch of Defiance", 40);
    SPut(burn, "Mountain", 41);
    GameState st = SFresh();
    SPut(st, "Llanowar Elves", 10);
    ProjectInto(st, burn);
    const int chandra = duel::kProjBase + 40;
    int asked = 0;
    LoyaltyTargetChooser fn = [&](const GameState& s, int, const std::string&, const std::string&,
                                  const std::vector<int>& legal, int) -> int
    {
        ++asked;
        for (std::size_t i = 0; i < legal.size(); ++i)
        { if (s.battlefield[static_cast<std::size_t>(legal[i])].card.m_number == chandra) { return static_cast<int>(i); } }
        return -1;
    };
    LoyaltyTargetChooser* saved = g_play_loyalty_chooser;
    g_play_loyalty_chooser = &fn;
    AskHumanEtbDestroyVictims(st, 0, SDef("Terastodon"), 1);
    g_play_loyalty_chooser = saved;
    CHECK(asked == 1);
    CHECK(SFind(st, chandra) == nullptr);
    CHECK(Elephants(st, 1) == 1);
    CHECK(SFind(st, duel::kProjBase + 41) != nullptr);
}

TEST_CASE("Duel sweep S1: an Image copy of an Opalescence-animated Parallax Wave is the printed Wave, animated again")
{
    // Enchanted Evening's side: Opalescence animates its Parallax Wave (a 4/4 creature there).
    GameState ee = SFresh();
    SPut(ee, "Opalescence", 40);
    SPut(ee, "Parallax Wave", 41);
    ee.deck_has_type_statics = true;
    RefreshTypeStatics(ee);
    REQUIRE(SFind(ee, 41)->card.IsCreature());
    GameState mer = SFresh();
    mer.deck_has_type_statics = true;   // ArmCrossSide's arming for the opponent's Opalescence
    ProjectInto(mer, ee);
    RefreshTypeStatics(mer);
    const int wave = duel::kProjBase + 41;
    REQUIRE(SFind(mer, wave) != nullptr);
    REQUIRE(SFind(mer, wave)->card.IsCreature());

    ResolveImage(mer, wave);
    RefreshTypeStatics(mer);
    const Permanent* copy = SFind(mer, 12);
    REQUIRE(copy != nullptr);
    CHECK(copy->card.m_name == "Parallax Wave");
    CHECK(copy->controller_index == 0);
    CHECK(copy->card.HasType(CardType::Enchantment));
    CHECK(CardHasSubtype(copy->card, "Illusion"));
    CHECK(copy->fade_counters == SDef("Parallax Wave").params.fading_counters);
    // The opponent's Opalescence applies to our copy too ("each other non-Aura enchantment"): a creature with base
    // power equal to the Wave's mana value.
    CHECK(copy->card.IsCreature());
    CHECK(copy->EffectivePower() == SDef("Parallax Wave").card.m_mana_cost.ManaValue());
}

// FLAG 1 (the Merfolk-vs-EE "hang"): EE's development forecast of Merfolk ran FullSearchLineHybrid decisions on a no-win
// board (every rollout plays to max_turns), and the FIT escalation's per-game R calibration -- the one charged pass with
// no overrun ceiling -- spent up to 46x its decision's budget before the FIT gate decided anything. It now carries the
// proportional ceiling every other pass has (25 x the budget, MTG_OVERRUN_MULT): unreachable at an unlimited budget, so
// it re-prices work and makes nothing unfindable there.
bool DuelSweepS1CalibrateSingleRForTest(const GameState& state, int max_turns, SearchBudget* budget, long long out[3]);   // TurnSolver.cpp

namespace
{
GameState NoWinCalibrationBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = 500;   // no line wins inside the horizon: every rollout runs to max_turns
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Vampires/Vampires.cod")));
    for (int k = 0; k < 30; ++k)
    {
        Card c = SDef(k % 2 == 0 ? "Swamp" : "Mountain").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    const char* lands[] = { "Swamp", "Swamp", "Swamp", "Mountain", "Mountain" };
    for (int k = 0; k < 5; ++k)
    {
        Permanent p;
        p.card = SDef(lands[k]).card; p.card.m_number = 50 + k;
        p.controller_index = 0; p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    const char* hand[] = { "Vampire of the Dire Moon", "Bloodghast", "Asylum Visitor", "Markov Baron",
                           "Falkenrath Pit Fighter" };
    for (int k = 0; k < 5; ++k)
    {
        Card c = SDef(hand[k]).card; c.m_number = 10 + k;
        s.players[0].hand.push_back(c);
    }
    return s;
}
}   // namespace

TEST_CASE("Duel sweep S1: the FIT R calibration stops at the proportional overrun ceiling")
{
    constexpr int kMaxTurns = 12;
    const GameState s = NoWinCalibrationBoard();
    long long u[3] = { 0, 0, 0 };
    TurnSolver::ClearPerGameCaches();
    SearchBudget unlimited(0);
    CHECK_FALSE(DuelSweepS1CalibrateSingleRForTest(s, kMaxTurns, &unlimited, u));   // unlimited: the ceiling saturates
    const long long full_units = u[0] + u[1];
    MESSAGE("unlimited calibration units ", full_units, " (t1 ", u[0], ", h1 ", u[1], ", leaves ", u[2], ")");
    REQUIRE(full_units > 100);                   // the board must cost more than the small budget's ceiling below

    // A 2-unit budget: ceiling 50 units. The recursion polls the ceiling per rollout step and unwinds the rollouts in
    // flight, so the stop lands a little past it (95 units measured), against 26,202 uncut on this board.
    TurnSolver::ClearPerGameCaches();
    SearchBudget small(2);
    CHECK(DuelSweepS1CalibrateSingleRForTest(s, kMaxTurns, &small, u));
    MESSAGE("2-unit budget: units ", small.Used());
    CHECK(small.Used() < full_units);
    CHECK(small.Used() <= 4 * 2 * 25);
    CHECK(small.OverrunLimit() == 0);            // the enclosing (disarmed) ceiling is restored

    // An enclosing ceiling tighter than the proportional one is kept, never widened.
    TurnSolver::ClearPerGameCaches();
    SearchBudget outer(1000);
    outer.SetOverrunLimit(30);
    CHECK(DuelSweepS1CalibrateSingleRForTest(s, kMaxTurns, &outer, u));
    CHECK(outer.Used() <= 4 * 30);
    CHECK(outer.OverrunLimit() == 30);
}

// FLAG 1, the missing opponent clock (USER 2026-12-24: "That makes no sense that nothing kills it. With the combo active we
// should be attacking with at least Parallax Wave every turn."). Enchanted Evening's development forecast of Merfolk
// plays Merfolk's turns with a COPY of Merfolk's engine on a scratch thread. Merfolk's own thread searches with the
// race-aware lookahead armed (the projected opponent attacks at every notional opponent turn), but the scratch thread
// never armed it: inside the forecast Enchanted Evening's Opalescence-animated Parallax Wave and Presence never
// attacked, so Merfolk's rollouts could not die (and, unable to win through the animated blockers, ran to max_turns).
// The forecast now searches as the side it models: the hook runs in its lookahead, and Merfolk at 4 life dies to the
// 4/4 Wave + 3/3 Presence there.
namespace duel
{
void DuelSweepS1PlayForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns,
                                    std::uint64_t seed, int gi, long long out[4]);   // DuelRunner.cpp
}

TEST_CASE("Duel sweep S1: the development forecast's model of the opponent is attacked by our animated enchantments")
{
    (void)SDef("Opalescence");   // loads cards.json
    const Decklist mer = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    constexpr int kGi = 7;
    constexpr std::uint64_t kSeed = 31;
    duel::SideConfig y;
    y.name = "B";
    y.deck = &mer;
    y.profile = std::make_shared<MulliganProfile>(MulliganProfile::DefaultProfile());
    y.depth = 1;
    y.budget_ms = 5;
    y.seed = kSeed;
    y.game_index = kGi;
    y.nc = false;
    y.develop = false;

    // Merfolk (the forecast side, player 0): its kept hand, four Islands, no creature, 4 life.
    GameState st = GoldFishRunner::SetupGame(mer, kSeed, kGi);
    GoldFishRunner::PopulateOpponentSpawns(st, kGi);
    AIEngine ai(*y.profile, y.depth, y.budget_ms);
    {
        GameEngine eng(ai);
        eng.BeginDuelGame(st, 15);
    }
    duel::PrepareDuelState(st);
    for (int k = 0; k < 4; ++k) { SPut(st, "Island", 800 + k); }
    st.players[0].life = 4;
    // Enchanted Evening's board (player 1 projections): Opalescence animates the Wave (4/4) and the Presence (3/3).
    GameState es = SFresh();
    SPut(es, "Opalescence", 26);
    SPut(es, "Parallax Wave", 30);
    es.battlefield.back().fade_counters = 5;
    SPut(es, "Enchantress's Presence", 8);
    es.deck_has_type_statics = true;
    RefreshTypeStatics(es);
    ProjectInto(st, es);
    duel::ArmCrossSide(st, ee.mainboard);
    RefreshTypeStatics(st);
    const Permanent* wave = SFind(st, duel::kProjBase + 30);
    REQUIRE(wave != nullptr);
    REQUIRE((wave->card.IsCreature() || wave->is_animated));
    REQUIRE(CombatPowerOf(*wave, st) == 4);

    long long on[4] = { 0, 0, 0, 0 }, off[4] = { 0, 0, 0, 0 };
    y.race = true;
    duel::DuelSweepS1PlayForecastForTest(y, ai, st, 3, 99, kGi, on);
    y.race = false;   // the control: a side that does not race has no clock in its forecast either
    duel::DuelSweepS1PlayForecastForTest(y, ai, st, 3, 99, kGi, off);
    MESSAGE("race on: hook calls ", on[0], ", deaths ", on[1], ", units ", on[2], ", turns ", on[3],
            "; race off: hook calls ", off[0], ", units ", off[2], ", turns ", off[3]);
    CHECK(off[0] == 0);
    CHECK(on[0] > 0);    // the lookahead's notional opponent turns ran inside the forecast
    CHECK(on[1] > 0);    // ...and the animated Wave + Presence killed Merfolk there
    CHECK(on[3] >= 1);
    CHECK(on[2] < off[2]);   // dead rollouts stop early: the forecast is cheaper than with no clock
}

// THE SCRATCH-THREAD COPIES, ALL OF THEM (the same defect as the forecast above, in the other copies of a side's engine
// on scratch threads). The window scorer (FovForecast: both sides), the searched variant choice (SearchVariants: the
// Force pitch, the resolution choices) and the boundary playouts (SearchBoundary: the fetch crack, the gifts, the sweep
// windows) each play a side's turns with a COPY of that side's engine on a scratch thread prepared by
// InstallThreadSettings alone: no opponent-combat hook (the copy's searches never saw the other side attack), and none
// (or, for the boundary playouts, five) of the side's land / fetch / Evening / Devil / Orchard switches. Each now opens a
// ScratchModelScope with the modelled side's full switch set (ModelSwitchesOf). Checked per site: with `race` the hook is
// armed and runs inside the copy's searches (and Merfolk at 4 life dies to the animated Wave + Presence there), without
// it nothing runs; the switches are the side's config.
namespace duel
{
int DuelScratchVariantsForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int n,
                               std::uint64_t seed, int gi);
int DuelScratchBoundaryForTest(const SideConfig& xcfg, const AIEngine& xai, const GameState& st, int n,
                               std::uint64_t seed, int gi);
int DuelScratchFovForTest(const SideConfig& xcfg, const AIEngine& xai, const GameState& xst, const SideConfig& ycfg,
                          const AIEngine& yai, const GameState& yst, std::uint64_t seed, int gi);
}   // namespace duel

namespace
{
duel::SideConfig ScratchCfg(const char* name, const Decklist& deck, std::uint64_t seed, int gi)
{
    duel::SideConfig c;
    c.name = name;
    c.deck = &deck;
    c.profile = std::make_shared<MulliganProfile>(MulliganProfile::DefaultProfile());
    c.depth = 1;
    c.budget_ms = 5;
    c.seed = seed;
    c.game_index = gi;
    c.nc = false;
    c.develop = false;
    // Non-default switch values, so a copy that searched with the thread-local defaults is told apart.
    c.blocks = duel::Blocks::Rule;
    c.respond = false;
    c.land_life = true;
    c.fetch_mode = 3;
    c.ee_tutor = 2;
    c.ee_cast_draft = true;
    c.vexing_defender = true;
    c.gifts = true;
    return c;
}
// A side's duel state right after its mulligan (the side's own engine took it), as RunDuel prepares one.
GameState ScratchState(const Decklist& deck, std::uint64_t seed, int gi, AIEngine& ai)
{
    GameState st = GoldFishRunner::SetupGame(deck, seed, gi);
    GoldFishRunner::PopulateOpponentSpawns(st, gi);
    {
        GameEngine eng(ai);
        eng.BeginDuelGame(st, 15);
    }
    duel::PrepareDuelState(st);
    return st;
}
void CheckSwitches(const duel::ScratchModelRec& r, const duel::SideConfig& c, bool orchard)
{
    CHECK(r.land_life == c.land_life);
    CHECK(r.fetch_mode == c.fetch_mode);
    CHECK(r.ee_tutor == c.ee_tutor);
    CHECK(r.ee_cast == c.ee_cast_draft);
    CHECK(r.vexing == c.vexing_defender);
    CHECK(r.orchard == orchard);
    if (c.race)
    {
        CHECK(r.blocks == c.blocks);
        CHECK(r.respond == c.respond);
        CHECK(r.unlimited == false);
    }
}
std::vector<duel::ScratchModelRec> RecsAt(const char* site)
{
    std::vector<duel::ScratchModelRec> out;
    for (const duel::ScratchModelRec& r : duel::ScratchModelRecsForTest()) { if (r.site == site) { out.push_back(r); } }
    return out;
}
}  // namespace

TEST_CASE("Duel scratch race: every scratch-thread copy of a side searches with that side's clock and switches")
{
    (void)SDef("Opalescence");   // loads cards.json
    const Decklist mer = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    constexpr int kGi = 7;
    duel::SideConfig y = ScratchCfg("B", mer, 31, kGi);   // Merfolk: the modelled side of the variants / boundary sites
    duel::SideConfig x = ScratchCfg("A", ee, 57, kGi);    // Enchanted Evening: the window scorer's active side

    // Enchanted Evening (player 0 of its own state): Opalescence animates the Wave (4/4) and the Presence (3/3).
    AIEngine xai(*x.profile, x.depth, x.budget_ms);
    GameState xst = ScratchState(ee, x.seed, kGi, xai);
    SPut(xst, "Opalescence", 926);
    SPut(xst, "Parallax Wave", 930);
    xst.battlefield.back().fade_counters = 5;
    SPut(xst, "Enchantress's Presence", 908);
    for (int k = 0; k < 4; ++k) { SPut(xst, "Plains", 940 + k); }
    xst.deck_has_type_statics = true;
    RefreshTypeStatics(xst);
    duel::ArmCrossSide(xst, mer.mainboard);
    // Merfolk (player 0 of its own state): four Islands, no creature, 4 life; Enchanted Evening's board projected in.
    AIEngine yai(*y.profile, y.depth, y.budget_ms);
    GameState yst = ScratchState(mer, y.seed, kGi, yai);
    for (int k = 0; k < 4; ++k) { SPut(yst, "Island", 800 + k); }
    yst.players[0].life = 4;
    ProjectInto(yst, xst);
    duel::ArmCrossSide(yst, ee.mainboard);
    RefreshTypeStatics(yst);
    const Permanent* wave = SFind(yst, duel::kProjBase + 930);
    REQUIRE(wave != nullptr);
    REQUIRE(CombatPowerOf(*wave, yst) == 4);

    for (const bool race : { true, false })
    {
        CAPTURE(race);
        x.race = race;
        y.race = race;
        duel::ScratchModelRecordForTest(true);
        (void)duel::DuelScratchVariantsForTest(y, yai, yst, 2, 99, kGi);
        (void)duel::DuelScratchBoundaryForTest(y, yai, yst, 2, 99, kGi);
        (void)duel::DuelScratchFovForTest(x, xai, xst, y, yai, yst, 99, kGi);
        duel::ScratchModelRecordForTest(false);
        for (const char* site : { "variants", "boundary", "fov_x", "fov_y" })
        {
            CAPTURE(site);
            const std::vector<duel::ScratchModelRec> recs = RecsAt(site);
            REQUIRE(recs.size() == 1);
            const duel::ScratchModelRec& r = recs[0];
            const duel::SideConfig& c = std::string(site) == "fov_x" ? x : y;
            MESSAGE(std::string(site), " race=", race, ": hook calls ", r.hook_calls, ", deaths ", r.kills);
            CHECK(r.race == race);
            CHECK(r.hook == race);
            if (race) { CHECK(r.hook_calls > 0); }   // the copy's searches ran the other side's notional turns
            else      { CHECK(r.hook_calls == 0); }
            CheckSwitches(r, c, /*orchard=*/false);
        }
        // Merfolk's copies die to the animated Wave + Presence inside their searches (Merfolk at 4 life, no blocker).
        if (race)
        {
            CHECK(RecsAt("variants")[0].kills > 0);
            CHECK(RecsAt("boundary")[0].kills > 0);
            CHECK(RecsAt("fov_y")[0].kills > 0);
        }
    }
    // The development forecast's copy carries the same switch set (its hook: the test above).
    {
        duel::ScratchModelRecordForTest(true);
        long long out[4] = { 0, 0, 0, 0 };
        y.race = true;
        duel::DuelSweepS1PlayForecastForTest(y, yai, yst, 1, 99, kGi, out);
        duel::ScratchModelRecordForTest(false);
        const std::vector<duel::ScratchModelRec> recs = RecsAt("forecast");
        REQUIRE(recs.size() == 1);
        CHECK(recs[0].hook);
        CHECK(recs[0].hook_calls == out[0]);
        CheckSwitches(recs[0], y, /*orchard=*/false);
    }
}

TEST_CASE("Duel scratch race: a scratch copy of a Forbidden Orchard deck taps the Orchard as printed iff the side gifts")
{
    (void)SDef("Forbidden Orchard");
    const Decklist cg = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Creature Giving/Creature Giving.cod"));
    constexpr int kGi = 3;
    duel::SideConfig c = ScratchCfg("A", cg, 41, kGi);
    c.race = false;   // the Orchard switch alone
    AIEngine ai(*c.profile, c.depth, c.budget_ms);
    const GameState st = ScratchState(cg, c.seed, kGi, ai);
    for (const bool gifts : { true, false })
    {
        CAPTURE(gifts);
        c.gifts = gifts;
        duel::ScratchModelRecordForTest(true);
        (void)duel::DuelScratchVariantsForTest(c, ai, st, 1, 5, kGi);
        duel::ScratchModelRecordForTest(false);
        const std::vector<duel::ScratchModelRec> recs = RecsAt("variants");
        REQUIRE(recs.size() == 1);
        CheckSwitches(recs[0], c, /*orchard=*/gifts);
    }
}

// THE SIDE'S DEVELOPMENT FORECAST IN ITS OWN-TURN COPIES (scratch-race forecast follow-up, 2026-12-25). A side's real turn
// searches with its forecast of the other side installed (t_lookahead.forecast). Two scratch copies predict that same
// side straight after: the window scorer's copy of the ACTIVE side (FovForecast: the rest of its turn and its later plies;
// the window opens on its thread, inside its turn) and the own-end-step sweep window's playout of its next turn
// (SweepWindow -> SearchBoundary). Both now search with the forecast the real turn holds (ModelSwitchesOf `fc`). The
// forecast here burns 100 at the other side's 2nd and 3rd turns (none at its 1st), so a copy that reads it dies inside
// its searches of its next turn, while without it (Merfolk has no creature) nothing can kill Enchanted Evening. A lazy
// counterfactual (absent permanent, so every forecast read consults it) is first read on the copy's scratch thread, once.
namespace duel
{
bool DuelScratchSweepForTest(const SideConfig& xcfg, const AIEngine& xai, const GameState& xst, bool own_end,
                             const Forecast* fc, int gi);
}   // namespace duel

TEST_CASE("Duel scratch race: a lazy forecast counterfactual is played once when many threads read it first")
{
    std::atomic<int> calls{ 0 };
    const duel::ForecastAlt fa = duel::ForecastAlt::MakeLazy(duel::kProjBase + 5, [&calls]
    {
        calls.fetch_add(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));   // a slow build: the readers overlap it
        std::vector<duel::ForecastTurn> t(3);
        t[1].burn = 7;
        return t;
    });
    CHECK_FALSE(fa.Ready());
    const duel::ForecastAlt copy = fa;   // a copy made before the first read shares the build
    std::vector<const std::vector<duel::ForecastTurn>*> seen(8, nullptr);
    {
        std::vector<std::thread> th;
        for (std::size_t i = 0; i < seen.size(); ++i)
        { th.emplace_back([&, i] { seen[i] = &(i % 2 == 0 ? fa : copy).Turns(); }); }
        for (std::thread& t : th) { t.join(); }
    }
    CHECK(calls.load() == 1);
    CHECK(fa.Ready());
    CHECK(copy.Ready());
    for (const std::vector<duel::ForecastTurn>* v : seen)
    {
        REQUIRE(v == &fa.Turns());
        REQUIRE(v->size() == 3);
        CHECK((*v)[1].burn == 7);
    }
    // An up-front alternative (no lazy state) is ready and returns its own turns.
    duel::ForecastAlt eager{ duel::kProjBase + 6, std::vector<duel::ForecastTurn>(2) };
    CHECK(eager.Ready());
    CHECK(eager.Turns().size() == 2);
}

TEST_CASE("Duel scratch race: the active side's window copy and its own-end-step sweep playout search with its forecast")
{
    (void)SDef("Opalescence");   // loads cards.json
    const Decklist mer = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Merfolk/Merfolk.cod"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    constexpr int kGi = 7;
    duel::SideConfig y = ScratchCfg("B", mer, 31, kGi);   // Merfolk: the responder (the forecast's side)
    duel::SideConfig x = ScratchCfg("A", ee, 57, kGi);    // Enchanted Evening: the active side, holding the forecast
    x.race = y.race = true;

    // Enchanted Evening: Opalescence, a Parallax Wave with four fade counters (the sweep tops it up: SweepChanges), the
    // Presence, four Plains. Merfolk: four Islands, no creature, 4 life, Enchanted Evening's board projected in.
    AIEngine xai(*x.profile, x.depth, x.budget_ms);
    GameState xst = ScratchState(ee, x.seed, kGi, xai);
    SPut(xst, "Opalescence", 926);
    SPut(xst, "Parallax Wave", 930);
    xst.battlefield.back().fade_counters = 4;
    SPut(xst, "Enchantress's Presence", 908);
    for (int k = 0; k < 4; ++k) { SPut(xst, "Plains", 940 + k); }
    xst.deck_has_type_statics = true;
    xst.deck_has_wave_opal_sweep = true;
    RefreshTypeStatics(xst);
    duel::ArmCrossSide(xst, mer.mainboard);
    REQUIRE(duel::SweepChanges(xst));
    AIEngine yai(*y.profile, y.depth, y.budget_ms);
    GameState yst = ScratchState(mer, y.seed, kGi, yai);
    for (int k = 0; k < 4; ++k) { SPut(yst, "Island", 800 + k); }
    yst.players[0].life = 4;
    ProjectInto(yst, xst);
    duel::ArmCrossSide(yst, ee.mainboard);
    RefreshTypeStatics(yst);

    // X's forecast of Y, made for X's current turn: Y's 1st turn harmless, its 2nd and 3rd burn X out.
    std::atomic<int> alt_calls{ 0 };
    auto turns = [] { std::vector<duel::ForecastTurn> t(3); t[1].burn = 100; t[2].burn = 100; return t; };
    duel::Forecast fc;
    fc.base_turn = xst.turn_number;
    fc.turns = turns();
    fc.alt.push_back(duel::ForecastAlt::MakeLazy(duel::kProjBase + 4242, [&alt_calls, turns]
    {
        alt_calls.fetch_add(1);
        return turns();
    }));

    for (const bool with_fc : { true, false })
    {
        CAPTURE(with_fc);
        const duel::Forecast* const f = with_fc ? &fc : nullptr;
        duel::ScratchModelRecordForTest(true);
        // The window opens inside X's turn on X's thread, X's forecast installed there (as RunDuel installs it).
        const duel::Forecast* const saved = duel::t_lookahead.forecast;
        duel::t_lookahead.forecast = f;
        (void)duel::DuelScratchFovForTest(x, xai, xst, y, yai, yst, 99, kGi);
        duel::t_lookahead.forecast = saved;
        (void)duel::DuelScratchSweepForTest(x, xai, xst, /*own_end=*/true, f, kGi);
        duel::ScratchModelRecordForTest(false);
        const std::vector<duel::ScratchModelRec> fx = RecsAt("fov_x"), fy = RecsAt("fov_y"), bd = RecsAt("boundary");
        REQUIRE(fx.size() == 1);
        REQUIRE(fy.size() == 1);
        REQUIRE(bd.size() == 1);
        MESSAGE("with_fc=", with_fc, ": fov_x hook calls ", fx[0].hook_calls, ", deaths ", fx[0].kills, ", alt reads ",
                fx[0].dev_alt_used, "; boundary hook calls ", bd[0].hook_calls, ", deaths ", bd[0].kills, ", alt reads ",
                bd[0].dev_alt_used, "; fov_y hook calls ", fy[0].hook_calls, "; alt builds ", alt_calls.load());
        CHECK(fx[0].forecast == f);         // the active side's copy holds the forecast its real turn holds
        CHECK(bd[0].forecast == f);         // ...and so does the playout of its next turn after its own end step
        CHECK(fy[0].forecast == nullptr);   // the responder's copy: no forecast exists for its next turn yet
        CHECK(fx[0].hook_calls > 0);
        CHECK(bd[0].hook_calls > 0);
        if (with_fc)
        {
            CHECK(fx[0].kills > 0);          // its 2nd / 3rd forecast turns burn the copy out inside its searches
            CHECK(bd[0].kills > 0);
            CHECK(fx[0].dev_alt_used > 0);   // the lazy counterfactual was read on the copy's thread...
            CHECK(bd[0].dev_alt_used > 0);
        }
        else
        {
            CHECK(fx[0].kills == 0);         // nothing on Merfolk's side can kill Enchanted Evening
            CHECK(bd[0].kills == 0);
        }
    }
    CHECK(alt_calls.load() == 1);   // ...and built once, for every copy and every read
    // The opponent's end step holds no forecast for our next turn (it is built after that window).
    {
        duel::ScratchModelRecordForTest(true);
        (void)duel::DuelScratchSweepForTest(x, xai, xst, /*own_end=*/false, &fc, kGi);
        duel::ScratchModelRecordForTest(false);
        const std::vector<duel::ScratchModelRec> bd = RecsAt("boundary");
        REQUIRE(bd.size() == 1);
        CHECK(bd[0].forecast == nullptr);
    }
}
