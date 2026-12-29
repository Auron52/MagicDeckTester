// slow-merfolk sweep-axis gate (f86266ada2, MTG_SWEEP_AXIS_ENGINE_GATE, default ON; logs/duel/slow-merfolk-nck.md):
// an ARMED board (dmg_events_armed) emits the searched end-of-main-1 "sweep anyway" variant (Plan::sweep_choice = 1)
// only when a gain engine -- params.noncreature_damage_lifegain (Tamanoa) or params.prevent_noncombat_to_self_gain
// (Purity) -- is on the battlefield (any controller) or in the active player's hand / library / graveyard / sideboard,
// or in exile. Without one TapPainSourcesIfUseful taps nothing, so the variant was a guaranteed identity twin.
//
// The gate's flag is a function-static read at first use (default ON); these cases test the default and never set it.
// g_axis_sweep_vars is process-global, so every count is a before/after delta.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <cstddef>
#include <string>
#include <vector>

namespace
{
void GtLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card GtCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void GtPut(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = GtCard(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}

// T3 main 1, the land drop spent: Karplusan Forest (a pain land) + Forest untapped, Llanowar Elves in hand (castable),
// a library of Forests. No gain engine anywhere.
GameState GtBoard(bool armed)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    s.dmg_events_armed = armed;
    GtPut(s, "Karplusan Forest", 1, 0);
    GtPut(s, "Forest", 2, 0);
    s.players[0].hand.push_back(GtCard("Llanowar Elves", 40));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(GtCard("Forest", 900 + k)); }
    return s;
}

// Two base plans of one main-1 node: the pass and "cast Llanowar Elves".
std::vector<TurnSolver::Plan> GtBasePlans()
{
    TurnSolver::Plan pass;
    pass.land_decided = true;
    TurnSolver::Plan elves;
    elves.land_decided = true;
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName("Llanowar Elves");
    elves.actions.push_back(a);
    return { pass, elves };
}

// Sweep variants the axes append to the base plans, checked against the emission counter's delta.
std::size_t GtSweeps(const GameState& s)
{
    const long long before = TurnSolver::AxisSweepVarsForTest();
    const std::vector<TurnSolver::Plan> all = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, GtBasePlans());
    std::size_t n = 0;
    for (const TurnSolver::Plan& p : all) { n += (p.sweep_choice == 1) ? 1u : 0u; }
    CHECK(TurnSolver::AxisSweepVarsForTest() - before == static_cast<long long>(n));
    return n;
}

// The same count over a real main-1 search (depth 1, unbudgeted): every node it fans goes through the axes.
long long GtSolveSweeps(const GameState& s)
{
    const long long before = TurnSolver::AxisSweepVarsForTest();
    (void)TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/1);
    return TurnSolver::AxisSweepVarsForTest() - before;
}
}   // namespace

TEST_CASE("sweep-axis engine gate: the card data the gate reads")
{
    GtLoad();
    const CardDefinition* purity = CardDatabase::Instance().Lookup("Purity");
    const CardDefinition* tamanoa = CardDatabase::Instance().Lookup("Tamanoa");
    const CardDefinition* karplusan = CardDatabase::Instance().Lookup("Karplusan Forest");
    REQUIRE(purity != nullptr);
    REQUIRE(tamanoa != nullptr);
    REQUIRE(karplusan != nullptr);
    CHECK(purity->params.prevent_noncombat_to_self_gain);
    CHECK(tamanoa->params.noncreature_damage_lifegain);
    CHECK_FALSE(karplusan->params.prevent_noncombat_to_self_gain);
    CHECK_FALSE(karplusan->params.noncreature_damage_lifegain);
}

TEST_CASE("sweep-axis engine gate: an armed board with a pain land and NO gain engine emits no sweep variant")
{
    GtLoad();
    const GameState s = GtBoard(/*armed=*/true);
    CHECK(GtSweeps(s) == 0);              // before f86266ada2: one per base plan (2)
    CHECK(GtSolveSweeps(s) == 0);
}

TEST_CASE("sweep-axis engine gate: a reachable gain engine keeps the axis")
{
    GtLoad();
    SUBCASE("Purity in our library")
    {
        GameState s = GtBoard(/*armed=*/true);
        s.players[0].library.push_back(GtCard("Purity", 950));
        CHECK(GtSweeps(s) >= 2);          // one per base plan
        CHECK(GtSolveSweeps(s) > 0);
    }
    SUBCASE("Tamanoa on the battlefield under the OPPONENT's control")
    {
        GameState s = GtBoard(/*armed=*/true);
        GtPut(s, "Tamanoa", 60, /*controller=*/1);
        CHECK(GtSweeps(s) >= 2);
        CHECK(GtSolveSweeps(s) > 0);
    }
    SUBCASE("Purity in exile")
    {
        GameState s = GtBoard(/*armed=*/true);
        s.exile.push_back(GtCard("Purity", 951));
        CHECK(GtSweeps(s) >= 2);
    }
}

TEST_CASE("sweep-axis engine gate: an unarmed board emits nothing even with an engine in the library")
{
    GtLoad();
    GameState s = GtBoard(/*armed=*/false);
    s.players[0].library.push_back(GtCard("Purity", 950));
    CHECK(GtSweeps(s) == 0);
}
