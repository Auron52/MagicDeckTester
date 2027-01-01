// A helper engine (AIEngine::Helper) is built inside a running game, to announce one cast or play out one response window.
// It must leave the run's searched-play switch as the game set it; the ordinary constructor is what sets it.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "core/SpellEffects.h"

TEST_CASE("Helper engine: the run's searched-play switch is untouched, whatever depth the helper plays at")
{
    const bool saved = g_searched_play;
    for (const bool searched : { false, true })
    {
        AIEngine run(MulliganProfile::DefaultProfile(), searched ? 5 : 0);
        REQUIRE(g_searched_play == searched);
        for (const int depth : { 0, 1 })
        {
            AIEngine helper(AIEngine::Helper{ depth });
            CHECK(g_searched_play == searched);   // while the helper lives
        }
        CHECK(g_searched_play == searched);       // and for the rest of the game
    }
    TurnSolver::SetSearchedPlay(saved);
}
