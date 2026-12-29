#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

TEST_CASE("Creature Giving puts Crop after watchers and before givers when the reviewed amendment is on")
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CreatureGivingProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.m_provider = &provider;
    const std::vector<std::string> names = {
        "Massacre Wurm", "Enlightened Tutor", "Hunted Phantasm",
        "Crop Rotation", "Suture Priest", "Sylvan Scrying"
    };
    TurnSolver::Plan p;
    for (int i = 0; i < static_cast<int>(names.size()); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(names[static_cast<std::size_t>(i)]);
        REQUIRE(d != nullptr);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = names[static_cast<std::size_t>(i)];
        a.def = d;
        a.hand_index = i;
        a.cost = d->card.m_mana_cost;
        a.sacrifice_land = d->params.sacrifice_land;
        p.actions.push_back(a);
    }
    struct Arm
    {
        explicit Arm(int v) { heurarm::t_arm[heurarm::CG_CROP_ORDER] = v; }
        ~Arm() { heurarm::t_arm[heurarm::CG_CROP_ORDER] = -1; }
    };
    {
        Arm off(0);
        CHECK_FALSE(provider.SacLandCastsInOrder());
        CHECK(provider.CastOrderRank(s, *CardDatabase::Instance().Lookup("Crop Rotation")) == 5);
        const std::vector<std::string> want = {
            "Sylvan Scrying", "Suture Priest", "Hunted Phantasm",
            "Enlightened Tutor", "Massacre Wurm", "Crop Rotation"};
        CHECK(TurnSolver::PlanCastOrderNames(s, p) == want);
    }
    {
        Arm on(1);
        CHECK(provider.SacLandCastsInOrder());
        CHECK(provider.CastOrderRank(s, *CardDatabase::Instance().Lookup("Sylvan Scrying")) == 5);
        CHECK(provider.CastOrderRank(s, *CardDatabase::Instance().Lookup("Crop Rotation")) == 9);
        const std::vector<std::string> want = {
            "Sylvan Scrying", "Suture Priest", "Crop Rotation",
            "Hunted Phantasm", "Enlightened Tutor", "Massacre Wurm"};
        CHECK(TurnSolver::PlanCastOrderNames(s, p) == want);
    }
}
