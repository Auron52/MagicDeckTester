// The USER-approved Silverblade slot and equal-power partner tie.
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
    explicit WkArm(int value) { heurarm::t_arm[heurarm::WK_SILVERBLADE_ORDER] = value; }
    ~WkArm() { heurarm::t_arm[heurarm::WK_SILVERBLADE_ORDER] = -1; }
};

void WkPut(GameState& state, const char* name, int number, bool fresh = false, bool tapped = false)
{
    Permanent p;
    p.card = WkDef(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = fresh;
    p.tapped = tapped;
    state.battlefield.push_back(p);
}
} // namespace

TEST_CASE("White Knights Silverblade rank follows a ready unpaired two-power creature")
{
    const WhiteKnightsProvider provider;
    GameState state;
    state.m_provider = &provider;
    state.active_player_index = 0;
    state.turn_number = 4;
    const CardDefinition& silverblade = WkDef("Silverblade Paladin");
    WkPut(state, "Venerable Knight", 1);
    {
        WkArm arm(0);
        CHECK(provider.CastOrderRank(state, silverblade) == 10);
    }
    {
        WkArm arm(1);
        CHECK(provider.CastOrderRank(state, silverblade) == 9);
        state.battlefield[0].tapped = true;
        CHECK(provider.CastOrderRank(state, silverblade) == 11);
        state.battlefield[0].tapped = false;
        state.battlefield[0].entered_this_turn = true;
        CHECK(provider.CastOrderRank(state, silverblade) == 11);
    }
}

TEST_CASE("White Knights Silverblade equal-power tie prefers an attacker")
{
    const WhiteKnightsProvider provider;
    GameState state;
    state.active_player_index = 0;
    state.turn_number = 4;
    WkPut(state, "Worthy Knight", 1, true);
    WkPut(state, "Venerable Knight", 2);
    Permanent source;
    source.card = WkDef("Silverblade Paladin").card;
    source.card.m_number = 3;
    source.controller_index = 0;
    source.owner_index = 0;
    const std::vector<int> candidates = {0, 1};
    {
        WkArm arm(0);
        CHECK(provider.SoulbondPartner(state, 0, source, candidates) == 1);
    }
    {
        WkArm arm(1);
        CHECK(provider.SoulbondPartner(state, 0, source, candidates) == 2);
    }
}
