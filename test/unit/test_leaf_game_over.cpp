// A frame whose game is already won is terminal at every depth. SimulateEndAndStartNextTurn leaves the turn counter
// on the turn that ended when an end-step or draw event ends the game, so the child must report that turn. The
// FSLineWin entry check now handles this before either MTG_LEAF_GAME_OVER arm reaches the horizon leaf.
//
// (This file held DM-1's MTG_INWIN_EXIT_GUARD game test on Martyr s2151 gi149; that game no longer reproduces on
// 8fbbc5023 and the in-process runner played it to T7, so it is replaced by this seam test of the real mechanism.)
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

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
    // Both A/B arms see the same terminal state at entry, before leaf scoring.
    for (int depth = 0; depth <= 2; ++depth)
    {
        CHECK(TurnSolver::LeaflessFrameWinForTest(s, depth, kMaxTurns, 1) == 5);
        CHECK(TurnSolver::LeaflessFrameWinForTest(s, depth, kMaxTurns, 0) == 5);
    }
}
