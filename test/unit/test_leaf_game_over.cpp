// Unit test for MTG_LEAF_GAME_OVER (TurnSolver.cpp, the depth-0 frame of FSLineWin): a frame whose game is ALREADY
// WON is not a horizon leaf. SimulateEndAndStartNextTurn leaves the turn counter on the turn that ended when the game
// ended at the boundary (Maze's End's off-main win at our end step / their turn, a deck-out at their draw), so a depth-1
// node at turn T hands its depth-0 child a state already won AT T. The no-leaf constant answered "no win" there, so a
// leafless node at T with depth 1 missed T's end-step win while the same node at depth 2 found it -- the answer
// depended on the remaining depth, and the depth-free in-window proof cache (MTG_INWIN_CACHE) stored the depth-1
// "no win by T" and served it to the depth-2 node. Found by IDG-2, root-caused by DM-2 (logs/maze/DM2-handoff.md):
// Maze's End s3076 gi73 wins T5 at d5 b0 and T6 at d6/d8 b0; MTG_INWIN_CACHE_VERIFY=1 named the store as a LEAFLESS
// T5 node at depth 1 (cutoff 5) read by the leafless T5 node at depth 2.
//
// (This file held DM-1's MTG_INWIN_EXIT_GUARD game test on Martyr s2151 gi149; that game no longer reproduces on
// 8fbbc5023 and the in-process runner played it to T7, so it is replaced by this seam test of the real mechanism.)
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "ai/KeepModel.h"
#include "ai/ManaPayment.h"
#include "ai/ValueArm.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

namespace
{
void EnsureCardsLgo()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

constexpr int kMaxTurns = 8;

// Turn 5, the state SimulateEndAndStartNextTurn hands on after Maze's End's off-main win at our end step: the game is
// over (won_by_effect) and the counter still reads 5.
GameState WonAtBoundary()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.won_by_effect       = true;
    return s;
}
}   // namespace

TEST_CASE("Leaf game over: a depth-0 leafless frame whose game is already won answers that win, at every depth")
{
    EnsureCardsLgo();
    const GameState s = WonAtBoundary();
    REQUIRE(OpponentHasLost(s));
    // The fix: the horizon frame reports the realised win at the turn it happened.
    CHECK(TurnSolver::LeaflessFrameWinForTest(s, 0, kMaxTurns, 1) == 5);
    // The defect, pinned so the A/B hatch keeps meaning what it says: the constant leaf scored it "no win".
    CHECK(TurnSolver::LeaflessFrameWinForTest(s, 0, kMaxTurns, 0) == kMaxTurns + 1);
}

TEST_CASE("Leaf boundary: Grace can win the current round before a constant future leaf")
{
    EnsureCardsLgo();
    HumanPlaySuppress autonomous;
    struct Restore
    {
        valuearm::Arm saved = valuearm::t_arm;
        ~Restore() { valuearm::t_arm = saved; TurnSolver::ClearPerGameCaches(); }
    } restore;
    valuearm::t_arm.value_model = 1;
    valuearm::t_arm.ladder_emulated = 0;
    const MidGameEvaluator leaf = MidGameEvaluator::Constant();
    GameState state;
    state.turn_number = 3;
    state.phase = Phase::PreCombatMain;
    state.players[0].life = 20;
    state.players[1].life = 1;
    state.deck_has_endstep_reanimate = true;
    state.m_value_model = &leaf;
    int num = 1;
    for (const char* name : { "Abiding Grace", "Sanguine Bond" })
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Permanent p;
        p.card = def->card;
        p.card.m_number = num++;
        p.controller_index = 0;
        p.owner_index = 0;
        state.battlefield.push_back(p);
    }
    Card kami = CardDatabase::Instance().Lookup("Kami of False Hope")->card;
    kami.m_number = 100;
    state.players[0].graveyard.push_back(kami);
    for (int i = 0; i < 20; ++i)
    {
        Card land = CardDatabase::Instance().Lookup("Plains")->card;
        land.m_number = 200 + i;
        state.players[0].library.push_back(land);
    }
    const auto& grace = CardDatabase::Instance().Lookup("Abiding Grace")->params;
    const auto options = GraceOptions(state, 0, grace, nullptr);
    REQUIRE(options.size() == 2);
    CHECK(options[0] == kami.m_number);
    CHECK(options[1] == DecisionProvider::kGraceGainOption);
    GameState retained = state;
    retained.scripted_grace_choice = 0;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(retained));
    CHECK_FALSE(OpponentHasLost(retained));
    CHECK(retained.turn_number == 4);
    GameState omitted = state;
    omitted.scripted_grace_choice = 1;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(omitted));
    CHECK(OpponentHasLost(omitted));
    CHECK(omitted.turn_number == 3);
    // Actual iterative deepening, unlimited budget. A deeper pass must not reuse
    // a false "no win this round" answer from the constant-edge pass.
    bool second_main = false;
    SUBCASE("single main") { second_main = false; }
    SUBCASE("second main") { second_main = true; }
    SUBCASE("Replenish puts Grace onto the battlefield")
    {
        // The main-phase Grace pin fan counts Graces already out or cast by
        // this plan. Replenish needs the later, resolution-state boundary fan.
        const CardDefinition* def = CardDatabase::Instance().Lookup("Replenish");
        REQUIRE(def != nullptr);
        Card spell = def->card;
        spell.m_number = 400;
        state.players[0].hand.push_back(spell);
        state.players[0].graveyard.push_back(state.battlefield.front().card);
        state.battlefield.erase(state.battlefield.begin());
        for (int i = 0; i < 4; ++i)
        {
            Permanent p;
            p.card = CardDatabase::Instance().Lookup("Plains")->card;
            p.card.m_number = 300 + i;
            p.controller_index = 0;
            p.owner_index = 0;
            state.battlefield.push_back(p);
        }
    }
    SUBCASE("Grace becomes castable next turn")
    {
        state.turn_number = 2;
        Card future_grace = state.battlefield.front().card;
        state.battlefield.erase(state.battlefield.begin());
        state.players[0].hand.push_back(future_grace);
        for (int i = 0; i < 3; ++i)
        {
            Permanent p;
            p.card = CardDatabase::Instance().Lookup("Plains")->card;
            p.card.m_number = 300 + i;
            p.controller_index = 0;
            p.owner_index = 0;
            p.tapped = true;
            state.battlefield.push_back(p);
        }
        TurnSolver::ClearPerGameCaches();
        const auto future = TurnSolver::FullSearchLine(state, 8, kMaxTurns, false);
        CHECK(future.win_turn == 3);
        return;
    }
    TurnSolver::ClearPerGameCaches();
    CHECK(TurnSolver::FullSearchLine(state, 1, kMaxTurns, second_main).win_turn == 3);
    TurnSolver::ClearPerGameCaches();
    int committed = 0;
    const auto line = TurnSolver::FullSearchLine(state, 8, kMaxTurns, second_main,
                                                nullptr, nullptr, &committed);
    CHECK(line.win_turn == 3);
    REQUIRE_FALSE(line.phases.empty());
    GameState replay = state;
    bool first = true;
    for (const auto& phase : line.phases)
    {
        if (!first && phase.is_pre_combat) { break; }
        first = false;
        TurnSolver::ApplyPlan(replay, phase.plan, phase.is_pre_combat);
    }
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(replay));
    CHECK(OpponentHasLost(replay));
    CHECK(replay.turn_number == 3);
}

TEST_CASE("Leaf boundary: Awakening makes a useful Soulstoke put payable in the current round")
{
    EnsureCardsLgo();
    HumanPlaySuppress autonomous;
    struct Restore
    {
        valuearm::Arm saved = valuearm::t_arm;
        ~Restore() { valuearm::t_arm = saved; TurnSolver::ClearPerGameCaches(); }
    } restore;
    valuearm::t_arm.value_model = 1;
    valuearm::t_arm.ladder_emulated = 0;
    const MidGameEvaluator leaf = MidGameEvaluator::Constant();
    GameState state;
    state.turn_number = 3;
    state.phase = Phase::PreCombatMain;
    state.players[0].life = 20;
    state.players[1].life = 12;
    state.deck_has_eot_tap_put = true;
    state.m_value_model = &leaf;
    int num = 1;
    for (const char* name : { "Incandescent Soulstoke", "Awakening", "Mountain", "Mountain" })
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Permanent p;
        p.card = def->card;
        p.card.m_number = num++;
        p.controller_index = 0;
        p.owner_index = 0;
        p.tapped = p.card.IsLand();
        state.battlefield.push_back(p);
    }
    // Opponent nonbasics make Lynx's entry lethal; our basic lands are safe.
    for (int i = 0; i < 10; ++i)
    {
        Permanent p;
        p.card = CardDatabase::Instance().Lookup("Yavimaya Coast")->card;
        p.card.m_number = 20 + i;
        p.controller_index = 1;
        p.owner_index = 1;
        state.battlefield.push_back(p);
    }
    int id = 100;
    for (const char* name : { "Maelstrom Wanderer", "Sunspine Lynx" })
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Card c = def->card;
        c.m_number = id++;
        state.players[0].hand.push_back(c);
    }
    for (int i = 0; i < 20; ++i)
    {
        Card c = CardDatabase::Instance().Lookup("Mountain")->card;
        c.m_number = 200 + i;
        state.players[0].library.push_back(c);
    }
    // The main-phase put is unaffordable, but the opponent-upkeep untap pays it.
    CHECK(EotPutOptions(state, false).front().empty());
    GameState after_combat = state;
    RolloutSimulateCombat(after_combat);
    CHECK(after_combat.players[1].life == 10);
    REQUIRE(after_combat.battlefield.front().tapped);
    GameState window = after_combat;
    PerformUpkeepUntapAll(window, true);
    const auto menu = EotFaceUpMenu(window);
    REQUIRE(menu.size() == 3);
    REQUIRE(menu.front().puts.size() == 1);
    CHECK(menu.front().puts.front().name == "Maelstrom Wanderer");
    REQUIRE(menu[1].puts.size() == 1);
    CHECK(menu[1].puts.front().name == "Sunspine Lynx");
    GameState retained = after_combat;
    retained.scripted_eot_face_up = 0;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(retained));
    CHECK_FALSE(OpponentHasLost(retained));
    CHECK(retained.turn_number == 4);
    GameState omitted = after_combat;
    omitted.scripted_eot_face_up = 1;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(omitted));
    CHECK(OpponentHasLost(omitted));
    CHECK(omitted.turn_number == 3);
    bool second_main = false;
    SUBCASE("single main") { second_main = false; }
    SUBCASE("second main") { second_main = true; }
    TurnSolver::ClearPerGameCaches();
    const long long uncovered = TurnSolver::FaceUpSearchedFrameUnpinnedForTest();
    const auto line = TurnSolver::FullSearchLine(state, 8, kMaxTurns, second_main);
    CHECK(TurnSolver::FaceUpSearchedFrameUnpinnedForTest() == uncovered);
    CHECK(line.win_turn == 3);
    REQUIRE_FALSE(line.phases.empty());
    GameState replay = state;
    bool first = true;
    for (const auto& phase : line.phases)
    {
        if (!first && phase.is_pre_combat) { break; }
        first = false;
        TurnSolver::ApplyPlan(replay, phase.plan, phase.is_pre_combat);
        if (phase.is_pre_combat) { RolloutSimulateCombat(replay); }
    }
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(replay));
    CHECK(OpponentHasLost(replay));
    CHECK(replay.turn_number == 3);
}
