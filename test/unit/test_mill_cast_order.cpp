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

TEST_CASE("Mill reviewed order cycles Fractured Sanity into a Visions threshold breakpoint")
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const std::int8_t old = heurarm::t_arm[heurarm::MILL_REVIEWED_ORDER];
    struct Restore { std::int8_t old; ~Restore() { heurarm::t_arm[heurarm::MILL_REVIEWED_ORDER] = old; } } restore{old};
    heurarm::t_arm[heurarm::MILL_REVIEWED_ORDER] = 1;
    static const MillProvider provider;
    GameState s;
    s.m_provider = &provider;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = s.players[1].life = 20;
    s.opponent_library_dealt = true;
    auto named = [](const char* name, int id)
    {
        Card card = CardDatabase::Instance().Lookup(name)->card;
        card.m_number = id;
        return card;
    };
    for (int i = 0; i < 3; ++i)
    {
        Permanent land;
        land.card = named("Island", 10 + i);
        land.controller_index = 0;
        s.battlefield.push_back(land);
    }
    s.players[0].hand.push_back(named("Fractured Sanity", 20));
    s.players[0].hand.push_back(named("Visions of Beyond", 21));
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(named("Island", 30 + i)); }
    for (int i = 0; i < 19; ++i) { s.players[1].graveyard.push_back(named("Swamp", 100 + i)); }
    for (int i = 0; i < 30; ++i) { s.players[1].library.push_back(named("Swamp", 200 + i)); }

    const auto first = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* cycle = nullptr;
    for (const auto& plan : first)
    {
        if (plan.actions.size() == 1 && plan.actions[0].kind == Action::Kind::DigDraw
            && plan.actions[0].card_name == "Fractured Sanity")
        { cycle = &plan; break; }
    }
    REQUIRE(cycle != nullptr);
    GameState after_cycle = s;
    TurnSolver::ApplyPlan(after_cycle, *cycle, true);
    CHECK(after_cycle.players[1].graveyard.size() == 23);
    CHECK(after_cycle.players[0].library.size() == 7);

    const auto second = TurnSolver::EnumerateMainPlans(after_cycle, true);
    const TurnSolver::Plan* visions = nullptr;
    for (const auto& plan : second)
    {
        if (plan.actions.size() == 1 && plan.actions[0].kind == Action::Kind::CastFromHand
            && plan.actions[0].card_name == "Visions of Beyond")
        { visions = &plan; break; }
    }
    REQUIRE(visions != nullptr);
    TurnSolver::ApplyPlan(after_cycle, *visions, true);
    CHECK(after_cycle.players[0].library.size() == 4);
}
