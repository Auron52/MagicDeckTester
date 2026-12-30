#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <vector>

namespace
{
const CardDefinition& KnightDef(const char* name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}

Action KnightCast(const char* name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = &KnightDef(name);
    return a;
}

Action KnightVial(const char* name)
{
    Action a = KnightCast(name);
    a.kind = Action::Kind::ActivateVial;
    return a;
}

struct FullOrderArm
{
    FullOrderArm() { heurarm::t_arm[heurarm::KNIGHTS_FULL_ORDER] = 1; }
    ~FullOrderArm() { heurarm::t_arm[heurarm::KNIGHTS_FULL_ORDER] = -1; }
};
}

TEST_CASE("Knights: Contender follows the first selected Knight and Worthy Knight")
{
    FullOrderArm arm;
    const KnightsProvider provider;
    const WhiteKnightsProvider white_provider;
    GameState s;
    s.active_player_index = 0;
    CHECK(provider.LandDropCastOrderRank() == 0);
    CHECK(white_provider.LandDropCastOrderRank() == -1);

    std::vector<Action> actions = {
        KnightCast("Worthy Knight"), KnightCast("Venerable Knight"),
        KnightCast("Acclaimed Contender"), KnightCast("Aether Vial")
    };
    std::vector<int> order = {0, 1, 2, 3};
    provider.ArrangeCastOrder(s, actions, order);
    CHECK(order == std::vector<int>{0, 2, 1, 3});

    actions.erase(actions.begin());
    order = {0, 1, 2};
    provider.ArrangeCastOrder(s, actions, order);
    CHECK(order == std::vector<int>{0, 1, 2});

    Permanent knight;
    knight.card = KnightDef("Venerable Knight").card;
    knight.controller_index = 0;
    s.battlefield.push_back(knight);
    order = {0, 1, 2};
    provider.ArrangeCastOrder(s, actions, order);
    CHECK(order == std::vector<int>{1, 0, 2});

    actions = {KnightVial("Worthy Knight"), KnightCast("Acclaimed Contender"),
               KnightCast("Venerable Knight")};
    order = {0, 2, 1};
    provider.ArrangeCastOrder(s, actions, order);
    CHECK(order == std::vector<int>{0, 1, 2});
}
