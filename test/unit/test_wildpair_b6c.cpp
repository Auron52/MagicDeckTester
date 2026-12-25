// Unit tests for the WILD PAIR onboarding, fix batch B6c (2026-12-25): the Stage 2d SECOND-PASS review's findings
// (docs/design/wildpair-research/review_round2.md).
//
//  (BUG 1 -- the Garruk emblem's fallback -- is in test/unit/test_greenstompy_garruk.cpp, beside the emblem's tests.)
//  2. RISK 2: a breakpoint continuation on a Wild Pair-deck state opens its OWN champion scope even with no pins, so its
//     events never read (or advance) the outer plan's list; another deck keeps the "unset field leaves the outer pin"
//     rule. (The end-to-end line is test/scenarios/wildpair_griselbrand_draws_horror_under_wild_pair.json.)
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/ContPinScope.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{

void LoadWp6c()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw6c(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState StampedWp6c(bool wild_pair_deck)
{
    GameState s;
    s.active_player_index         = 0;
    s.turn_number                 = 5;
    s.game_seed                   = 1225;
    s.players[0].life             = 20;
    s.players[1].life             = 20;
    s.deck_has_wild_pair          = wild_pair_deck;
    s.deck_has_sac_power_etb      = wild_pair_deck;
    s.deck_has_enter_dies_choice  = wild_pair_deck;
    s.deck_has_prophets           = false;
    return s;
}

}   // namespace

// ---- 2. RISK 2 ---------------------------------------------------------------------------------------------------
TEST_CASE("Wild Pair B6c RISK 2: a pin-less continuation opens its own champion scope on a Wild Pair-deck state")
{
    LoadWp6c();
    const std::vector<int> outer{ 1, -2, 0 };
    ScriptedProphetsChampion outer_scope(outer);
    const int outer_depth = g_champion_scope_depth;
    bool exhausted = false;
    REQUIRE(ConsumeChampionStreamPin(3, true, exhausted) == 1);   // the outer plan's first event, before the breakpoint
    REQUIRE(g_prophets_champion_cursor == 1);

    GameState s = StampedWp6c(true);
    const ContPins none;
    REQUIRE_FALSE(none.Any());
    CHECK(ContPinsFreshChampionScope(s));
    CHECK(ContPinScopeWanted(none, s));
    {
        ContPinScope cont(&none, s);
        CHECK(g_champion_scope_depth == outer_depth + 1);          // a scope of its own (the probe ignores it)
        CHECK(g_prophets_champion_pins == nullptr);                // no list: every event reads the front
        bool ex = true;
        CHECK(ConsumeChampionStreamPin(3, true, ex) == -1);        // NOT the outer -2
        CHECK_FALSE(ex);
        CHECK(ConsumeChampionStreamPin(2, false, ex) == -1);       // NOT the outer 0
    }
    CHECK(g_champion_scope_depth == outer_depth);
    CHECK(g_prophets_champion_pins == &outer);
    CHECK(g_prophets_champion_cursor == 1);                        // the outer cursor did not move
    CHECK(ConsumeChampionStreamPin(3, true, exhausted) == -2);     // the outer plan's next event reads its own pin

    // A continuation WITH pins reads its own list, as before.
    {
        ContPins mine;
        mine.champion = { 0, 1 };
        ContPinScope cont(&mine, s);
        bool ex = false;
        CHECK(ConsumeChampionStreamPin(3, true, ex) == 0);
        CHECK(ConsumeChampionStreamPin(3, true, ex) == 1);
        CHECK(ConsumeChampionStreamPin(3, true, ex) == -1);
        CHECK(ex);                                                  // past its own list, never the outer one
    }
    CHECK(g_prophets_champion_cursor == 2);
}

TEST_CASE("Wild Pair B6c RISK 2: another deck keeps the outer champion stream across a pin-less continuation")
{
    LoadWp6c();
    const std::vector<int> outer{ 1, -2 };
    ScriptedProphetsChampion outer_scope(outer);
    const int outer_depth = g_champion_scope_depth;
    GameState s = StampedWp6c(false);
    const ContPins none;
    CHECK_FALSE(ContPinsFreshChampionScope(s));
    CHECK_FALSE(ContPinScopeWanted(none, s));                       // the call sites install no scope at all
    {
        ContPinScope cont(&none, s);                                // even when installed: the champion field is unset
        CHECK(g_champion_scope_depth == outer_depth);
        CHECK(g_prophets_champion_pins == &outer);
    }
    bool ex = false;
    CHECK(ConsumeChampionStreamPin(2, true, ex) == 1);
}
