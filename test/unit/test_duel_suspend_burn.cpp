#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <set>
#include <vector>

namespace
{
Card BurnCard(const char* name, int id)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    Card card = def->card;
    card.m_number = id;
    return card;
}

GameState DueBolts(int count, int creatures)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = s.players[1].life = 20;
    for (int i = 0; i < 10; ++i)
    { s.players[0].library.push_back(BurnCard("Island", 500 + i)); }
    for (int i = 0; i < count; ++i)
    { s.players[0].suspended_cards.push_back({ BurnCard("Rift Bolt", 10 + i), s.TurnSeq() + 1 }); }
    for (int i = 0; i < creatures; ++i)
    {
        Permanent p;
        p.card = BurnCard("Monastery Swiftspear", 100 + i);
        p.controller_index = p.owner_index = 1;
        s.battlefield.push_back(p);
    }
    return s;
}

bool OnBoard(const GameState& s, int id)
{
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_number == id) { return true; } }
    return false;
}
}

TEST_CASE("suspended Rift Bolt targets every legal player or creature when cast at upkeep")
{
    const auto branches = TurnSolver::SuspendBurnBoundaryForTest(DueBolts(1, 1));
    REQUIRE(branches.size() == 3);
    std::set<std::vector<int>> ranks;
    for (const auto& [pin, crossed] : branches)
    {
        ranks.insert(pin);
        if (pin == std::vector<int>{0})
        { CHECK(crossed.players[1].life == 17); CHECK(OnBoard(crossed, 100)); }
        if (pin == std::vector<int>{1})
        { CHECK(crossed.players[0].life == 17); CHECK(OnBoard(crossed, 100)); }
        if (pin == std::vector<int>{2})
        { CHECK(crossed.players[1].life == 20); CHECK_FALSE(OnBoard(crossed, 100)); }
    }
    const std::set<std::vector<int>> expected{{0}, {1}, {2}};
    CHECK(ranks == expected);
}

TEST_CASE("two suspended Bolts recheck the second target menu after the first kills a creature")
{
    const GameState s = DueBolts(2, 1);
    const auto branches = TurnSolver::SuspendBurnBoundaryForTest(s);
    std::set<std::vector<int>> ranks;
    for (const auto& [pin, crossed] : branches)
    {
        ranks.insert(pin);
        if (pin == std::vector<int>{2, 0})
        { CHECK_FALSE(OnBoard(crossed, 100)); CHECK(crossed.players[1].life == 17); }
    }
    const std::set<std::vector<int>> expected{
        {0, 0}, {0, 1}, {0, 2}, {1, 0}, {1, 1}, {1, 2}, {2, 0}, {2, 1}};
    CHECK(ranks == expected);
    GameState replay = s;
    replay.scripted_suspend_burn_targets = {2, 0};
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(replay));
    CHECK_FALSE(OnBoard(replay, 100));
    CHECK(replay.players[1].life == 17);
    CHECK(replay.scripted_suspend_burn_targets.empty());
}

TEST_CASE("suspended burn target ranks are not limited to a packed four-bit menu")
{
    const auto branches = TurnSolver::SuspendBurnBoundaryForTest(DueBolts(1, 17));
    REQUIRE(branches.size() == 19);  // two players and seventeen distinct creatures
    std::set<std::vector<int>> ranks;
    for (const auto& [pin, crossed] : branches)
    {
        ranks.insert(pin);
        if (pin == std::vector<int>{18})
        { CHECK_FALSE(OnBoard(crossed, 116)); CHECK(OnBoard(crossed, 115)); }
    }
    CHECK(ranks.size() == 19);
    CHECK(ranks.count({18}) == 1);
}
