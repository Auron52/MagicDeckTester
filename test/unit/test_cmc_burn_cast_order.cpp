// CMC Burn's complete USER-approved order, including draw/cascade casts.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

TEST_CASE("CMC Burn applies the reviewed nine-name order to an opaque cast set")
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CmcBurnProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.m_provider = &provider;
    const std::vector<std::string> want = {
        "Calibrated Blast", "Throes of Chaos", "Kaboom!", "Blast of Genius",
        "Shadow of Mortality", "Draco", "Earthquake Dragon",
        "Autochthon Wurm", "Emrakul, the Aeons Torn"
    };
    struct Arm
    {
        explicit Arm(int value) { heurarm::t_arm[heurarm::CMC_BURN_ORDER] = value; }
        ~Arm() { heurarm::t_arm[heurarm::CMC_BURN_ORDER] = -1; }
    };
    {
        Arm off(0);
        CHECK_FALSE(provider.OrderOpaqueCastsByRank());
        CHECK(provider.CastOrderRank(s, *CardDatabase::Instance().Lookup(want.front())) != 1);
    }
    Arm on(1);
    CHECK(provider.OrderOpaqueCastsByRank());
    CHECK(provider.CastOrderTotalByName());
    TurnSolver::Plan p;
    for (int i = static_cast<int>(want.size()) - 1; i >= 0; --i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(want[static_cast<std::size_t>(i)]);
        REQUIRE(d != nullptr);
        CHECK(provider.CastOrderRank(s, *d) == i + 1);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = want[static_cast<std::size_t>(i)];
        a.def = d;
        a.hand_index = i;
        a.cost = d->card.m_mana_cost;
        p.actions.push_back(a);
    }
    CHECK(TurnSolver::PlanCastOrderNames(s, p) == want);
}
