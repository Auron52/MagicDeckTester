#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

TEST_CASE("Mill reviewed action order keeps fetch timing searched and cycles before the late Visions slot")
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const MillProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.m_provider = &provider;
    const std::vector<std::string> want = {
        "Ruin Crab", "Hedron Crab", "Glimpse the Unthinkable",
        "Fractured Sanity", "Archive Trap", "Visions of Beyond",
        "Surgical Extraction", "Tasha's Hideous Laughter",
        "Fatal Push", "Drown in the Loch", "Counterspell"
    };
    const CardDefinition* oboro = CardDatabase::Instance().Lookup("Oboro, Palace in the Clouds");
    const CardDefinition* island = CardDatabase::Instance().Lookup("Island");
    REQUIRE(oboro != nullptr);
    REQUIRE(island != nullptr);
    s.players[0].hand.push_back(island->card);
    struct Arm
    {
        explicit Arm(int value) { heurarm::t_arm[heurarm::MILL_REVIEWED_ORDER] = value; }
        ~Arm() { heurarm::t_arm[heurarm::MILL_REVIEWED_ORDER] = -1; }
    };
    {
        Arm off(0);
        CHECK_FALSE(provider.LandEntrySpotsRule(s));
        CHECK_FALSE(provider.CyclesAreSearched());
        CHECK_FALSE(provider.OrderOpaqueCastsByRank());
        CHECK_FALSE(provider.OffersSelfBounce(s, *oboro));
    }
    Arm on(1);
    CHECK(provider.LandEntrySpotsRule(s));
    CHECK_FALSE(provider.LandSearchActivationsTrail(s));
    CHECK(provider.CyclesAreSearched());
    CHECK(provider.OrderOpaqueCastsByRank());
    CHECK(provider.CastOrderTotalByName());
    CHECK(provider.OffersSelfBounce(s, *oboro));
    TurnSolver::Plan p;
    for (int i = static_cast<int>(want.size()) - 1; i >= 0; --i)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(want[static_cast<std::size_t>(i)]);
        REQUIRE(def != nullptr);
        Action action;
        action.kind = Action::Kind::CastFromHand;
        action.card_name = def->card.m_name;
        action.def = def;
        action.cost = def->card.m_mana_cost;
        p.actions.push_back(action);
        CHECK(provider.CastOrderTierName(provider.CastOrderRank(s, *def)) != nullptr);
    }
    CHECK(TurnSolver::PlanCastOrderNames(s, p) == want);
    const CardDefinition* fractured = CardDatabase::Instance().Lookup("Fractured Sanity");
    const CardDefinition* visions = CardDatabase::Instance().Lookup("Visions of Beyond");
    REQUIRE(fractured != nullptr);
    REQUIRE(visions != nullptr);
    s.players[0].hand.push_back(fractured->card);
    s.players[0].hand.push_back(visions->card);
    CHECK(provider.SearchedCycleSources(s) == std::vector<std::string>{"Fractured Sanity"});
    Action cycle;
    cycle.kind = Action::Kind::DigDraw;
    cycle.card_name = fractured->card.m_name;
    Action cast_vis;
    cast_vis.kind = Action::Kind::CastFromHand;
    cast_vis.card_name = visions->card.m_name;
    const std::vector<Action> cands = {cycle, cast_vis};
    CHECK(provider.PlanMoveOrderFront(s, cands, {0}, false));
    CHECK_FALSE(provider.PlanMoveOrderFront(s, cands, {0, 1}, false));
    CHECK_FALSE(provider.PlanMoveOrderFront(s, cands, {1}, false));
    CHECK(provider.NeverCast(*CardDatabase::Instance().Lookup("Fatal Push")));
}
