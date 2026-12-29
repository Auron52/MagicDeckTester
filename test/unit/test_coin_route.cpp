// The Coin Flip go-off route (CoinRouteTrial / CoinRouteApply, DecisionProviders.cpp; USER 2026-12-09:
// "It is pretty easy to go-off when you have the three combo pieces."). With Tavern Scoundrel, Frenetic
// Efreet and Braingeyser reachable this turn, the route casts what is missing, stacks the Efreet's free
// flips for Tavern Treasures and casts Braingeyser at the opponent for the lethal X. The trial runs on a
// copy; the apply plays the identical procedure on the live state (all-or-nothing).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
void EnsureCardsCr()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefCr(const std::string& name)
{
    EnsureCardsCr();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_cr_num = 9600;

void PutCr(GameState& s, const std::string& name)
{
    Permanent p;
    p.card             = DefCr(name).card;
    p.card.m_number    = g_cr_num++;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

void HandCr(GameState& s, const std::string& name)
{
    Card c = DefCr(name).card; c.m_number = g_cr_num++; s.players[0].hand.push_back(c);
}

const CoinFlipProvider& CoinProvCr()
{
    static const CoinFlipProvider p;
    return p;
}

// Turn 5, five untapped lands (two blue, three red), no land drop left, an opponent library of `opp` cards.
GameState FreshCr(int opp)
{
    EnsureCardsCr();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.game_seed           = 424242;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &CoinProvCr();
    for (const char* land : {"Island", "Island", "Mountain", "Mountain", "Mountain"}) { PutCr(s, land); }
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefCr("Island").card; c.m_number = 300 + k;
        s.players[0].library.push_back(c);
    }
    s.opponent_library_dealt = true;
    for (int k = 0; k < opp; ++k)
    {
        Card c = DefCr("Forest").card; c.m_number = opponentdeck::kNumberBase + k;
        s.players[1].library.push_back(c);
    }
    return s;
}
}   // namespace

TEST_CASE("coin route: the three pieces in hand on five lands go off this turn")
{
    GameState s = FreshCr(12);
    HandCr(s, "Tavern Scoundrel");
    HandCr(s, "Frenetic Efreet");
    HandCr(s, "Braingeyser");
    REQUIRE(CoinRoutePiecesInPlace(s, 0));
    CHECK(CoinRouteTrial(s, 0) == 1);
    // The trial ran on a copy: the live board is untouched.
    CHECK(s.players[0].hand.size() == 3);
    CHECK(s.players[1].library.size() == 12);
    // ...and the apply realises the same kill on the live state.
    CHECK(CoinRouteApply(s, 0) == 1);
    CHECK(OpponentHasLost(s));
}

TEST_CASE("coin route: Muddle stands in for Braingeyser, paid from the Treasures")
{
    GameState s = FreshCr(8);
    PutCr(s, "Tavern Scoundrel");
    HandCr(s, "Frenetic Efreet");
    HandCr(s, "Muddle the Mixture");
    Card g = DefCr("Braingeyser").card; g.m_number = 777;
    s.players[0].library.insert(s.players[0].library.begin() + 5, g);
    REQUIRE(CoinRoutePiecesInPlace(s, 0));
    CHECK(CoinRouteTrial(s, 0) == 1);
    CHECK(CoinRouteApply(s, 0) == 1);
    CHECK(OpponentHasLost(s));
}

TEST_CASE("coin route: oracle worst-case trial cannot suppress the live route")
{
    GameState s = FreshCr(12);
    HandCr(s, "Tavern Scoundrel");
    HandCr(s, "Frenetic Efreet");
    HandCr(s, "Braingeyser");

    const bool saved = g_coin_flip_worst_case;
    g_coin_flip_worst_case = true;
    const int worst_case_trial = CoinRouteTrial(s, 0);
    g_coin_flip_worst_case = saved;

    CHECK(worst_case_trial == 0);
    CHECK(CoinRouteTrial(s, 0) == 1);
    CHECK(CoinRouteApply(s, 0) == 1);
    CHECK(OpponentHasLost(s));
}

TEST_CASE("coin route: no finisher, or no mana for the pieces, emits nothing")
{
    GameState none = FreshCr(12);
    HandCr(none, "Tavern Scoundrel");
    HandCr(none, "Frenetic Efreet");
    CHECK_FALSE(CoinRoutePiecesInPlace(none, 0));
    CHECK(CoinRouteTrial(none, 0) == 0);

    GameState poor = FreshCr(12);
    for (int k = 0; k < 2; ++k) { poor.battlefield[static_cast<std::size_t>(k)].tapped = true; }
    HandCr(poor, "Tavern Scoundrel");
    HandCr(poor, "Frenetic Efreet");
    HandCr(poor, "Braingeyser");
    CHECK_FALSE(CoinRoutePiecesInPlace(poor, 0));     // three untapped lands cannot cast both creatures
    CHECK(CoinRouteApply(poor, 0) == 0);
    CHECK(poor.players[0].hand.size() == 3);          // all-or-nothing: nothing was played
}
