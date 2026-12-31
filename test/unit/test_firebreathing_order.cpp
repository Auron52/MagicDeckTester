#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <string>
#include <vector>

TEST_CASE("Firebreathing reviewed order places the two Akroma cast modes separately")
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const FirebreathingProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.m_provider = &provider;
    struct Arm
    {
        explicit Arm(int value) { heurarm::t_arm[heurarm::FIREBREATHING_FULL_ORDER] = value; }
        ~Arm() { heurarm::t_arm[heurarm::FIREBREATHING_FULL_ORDER] = -1; }
    };
    {
        Arm off(0);
        CHECK_FALSE(provider.CastOrderTotalByName());
        CHECK_FALSE(provider.OrderOpaqueCastsByRank());
        CHECK(provider.LandDropCastOrderRank() == -1);
    }
    Arm on(1);
    CHECK(provider.CastOrderTotalByName());
    CHECK(provider.OrderOpaqueCastsByRank());
    CHECK(provider.LandDropCastOrderRank() == 0);

    const std::vector<std::string> names = {
        "Extraplanar Lens", "Braid of Fire", "Wayfarer's Bauble", "Pyroclasm",
        "Akroma, Angel of Fury", "Skyship Stalker", "Moltensteel Dragon",
        "Inferno Titan", "Inferno of the Star Mounts", "Akroma, Angel of Fury",
        "Temur Battle Rage", "Lightning Bolt", "Comet Storm"
    };
    std::vector<Action> actions;
    for (int i = static_cast<int>(names.size()) - 1; i >= 0; --i)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(names[static_cast<std::size_t>(i)]);
        REQUIRE(d != nullptr);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = names[static_cast<std::size_t>(i)];
        a.def = d;
        a.cost = d->card.m_mana_cost;
        a.face_down = i == 4 ? 1 : 0;
        actions.push_back(a);
    }
    std::stable_sort(actions.begin(), actions.end(), [&](const Action& a, const Action& b)
    { return CastOrderLess(s, a, b); });
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        CHECK(actions[i].card_name == names[i]);
        if (i == 4) { CHECK(actions[i].face_down == 1); }
        if (i == 9) { CHECK(actions[i].face_down == 0); }
    }
}
