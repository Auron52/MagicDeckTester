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

#include <algorithm>
#include <set>
#include <string>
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
