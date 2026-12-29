// White Knights' USER-approved Silverblade placement and equal-power partner tie (Q121/Q123).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <vector>

namespace
{
const CardDefinition& WkDef(const char* name)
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

struct WkArm
{
    explicit WkArm(int v) { heurarm::t_arm[heurarm::WK_SILVERBLADE_ORDER] = v; }
    ~WkArm() { heurarm::t_arm[heurarm::WK_SILVERBLADE_ORDER] = -1; }
};

void WkPut(GameState& s, const char* name, int number, bool fresh = false, bool tapped = false)
{
    Permanent p;
    p.card = WkDef(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = fresh;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
} // namespace

TEST_CASE("White Knights Silverblade rank uses a ready unpaired partner with power at least two")
{
    const WhiteKnightsProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    const CardDefinition& silverblade = WkDef("Silverblade Paladin");
    WkPut(s, "Venerable Knight", 1);
    {
        WkArm arm(0);
        CHECK(provider.CastOrderRank(s, silverblade) == 10);
    }
    {
        WkArm arm(1);
        CHECK(provider.CastOrderRank(s, silverblade) == 9);
        s.battlefield[0].tapped = true;
        CHECK(provider.CastOrderRank(s, silverblade) == 11);
        s.battlefield[0].tapped = false;
        s.battlefield[0].entered_this_turn = true;
        CHECK(provider.CastOrderRank(s, silverblade) == 11);
    }
}

TEST_CASE("White Knights Silverblade equal-power pairing prefers the attacker")
{
    const WhiteKnightsProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    WkPut(s, "Worthy Knight", 1, true);  // 2 power, summoning sick, lower card number
    WkPut(s, "Venerable Knight", 2);     // 2 power, attack-ready
    Permanent source;
    source.card = WkDef("Silverblade Paladin").card;
    source.card.m_number = 3;
    source.controller_index = 0;
    source.owner_index = 0;
    const std::vector<int> candidates = {0, 1};
    {
        WkArm arm(0);
        CHECK(provider.SoulbondPartner(s, 0, source, candidates) == 1);
    }
    {
        WkArm arm(1);
        CHECK(provider.SoulbondPartner(s, 0, source, candidates) == 2);
    }
}
