// White Knights' USER-approved Silverblade placement and pairing alternatives (Q121-Q123).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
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

struct WkPairArm
{
    explicit WkPairArm(int v) { heurarm::t_arm[heurarm::WK_PAIR_ORDER] = v; }
    ~WkPairArm() { heurarm::t_arm[heurarm::WK_PAIR_ORDER] = -1; }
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
    s.m_provider = &provider;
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

TEST_CASE("White Knights searches pair-now and pair-with-new-strong-creature orders")
{
    const WhiteKnightsProvider provider;
    GameState s;
    s.m_provider = &provider;
    s.active_player_index = 0;
    s.turn_number = 4;
    WkPut(s, "Venerable Knight", 1); // ready 2-power partner
    WkArm rank(1);
    WkPairArm pair(1);
    std::vector<Action> actions;
    for (const char* name : {"Hero of Bladehold", "Silverblade Paladin", "Worthy Knight"})
    {
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = name;
        a.def = &WkDef(name);
        actions.push_back(a);
    }
    REQUIRE(provider.WantsCastOrderingSearch());
    std::vector<std::vector<int>> orders;
    REQUIRE(provider.CastOrderingCandidates(s, actions, actions, orders));
    REQUIRE(orders.size() == 2);
    CHECK((orders[0] == std::vector<int>{2, 1, 0})); // pair Silverblade now
    CHECK((orders[1] == std::vector<int>{2, 0, 1})); // cast Hero, then pair Silverblade with it
    s.battlefield[0].tapped = true; // no ready partner: the normal late Silverblade slot suffices
    orders.clear();
    REQUIRE(provider.CastOrderingCandidates(s, actions, actions, orders));
    REQUIRE(orders.size() == 1);
    CHECK((orders[0] == std::vector<int>{2, 0, 1}));

    s.battlefield[0].tapped = false;
    WkPut(s, "Worthy Knight", 2);
    WkPut(s, "Accorder Paladin", 3);
    WkPut(s, "Dauntless Bodyguard", 4);
    Action adeline;
    adeline.kind = Action::Kind::CastFromHand;
    adeline.card_name = "Adeline, Resplendent Cathar";
    adeline.def = &WkDef("Adeline, Resplendent Cathar");
    actions.push_back(adeline);
    orders.clear();
    REQUIRE(provider.CastOrderingCandidates(s, actions, actions, orders));
    REQUIRE(orders.size() == 2);
    CHECK(actions[static_cast<std::size_t>(orders[1][1])].card_name == "Adeline, Resplendent Cathar");
}
