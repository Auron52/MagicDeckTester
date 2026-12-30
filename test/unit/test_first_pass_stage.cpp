// FIRST-PASS BUDGET STAGING (MTG_FIRST_PASS_STAGE, heurarm FIRST_PASS_STAGE; PROTOTYPE, default OFF).
// docs/design/first-pass-budget-staging.md, TurnSolver.cpp FirstPassStageOn. The ladder's first pass is staged as
// wave 0 (every option of this turn, greedy horizon leaf, own tables) then the ordinary pass with its overrun ceiling
// at the decision budget's limit. Pinned here:
//   * CONVERGENCE: at a budget the ordinary pass fits (large finite, and unlimited) the staged search commits the
//     unstaged line exactly -- staging only adds wave 0's units;
//   * the CUT: under a budget the ordinary first pass overshoots, the staged search stops it at the limit, commits a
//     scored line (wave 0's, or the partial ordinary line when it wins no later), and spends fewer units.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <string>

namespace
{

void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(
            ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void Put(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = Def(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

void Hand(GameState& s, const std::string& name, int number)
{
    Card c = Def(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

// Turn 6, pre-combat main, land drop spent, a library of Swamps; several castable creatures (the test_leaf_kill_only
// NoKillBoard shape) and an opponent at `opp_life`.
GameState Board(int opp_life)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Vampires/Vampires.cod")));
    for (int k = 0; k < 20; ++k)
    {
        Card c = Def("Swamp").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    for (int k = 0; k < 4; ++k) { Put(s, "Swamp", 50 + k); }
    Put(s, "Blackcleave Cliffs", 60);
    Put(s, "Bloodghast", 1);
    Hand(s, "Falkenrath Gorger", 10);
    Hand(s, "Legion Lieutenant", 11);
    Hand(s, "Markov Baron", 12);
    Hand(s, "Stromkirk Condemned", 13);
    return s;
}

struct ArmScope   // pin one heurarm slot for the scope
{
    heurarm::Slot s;
    explicit ArmScope(heurarm::Slot slot, int v) : s(slot) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm[s] = -1; }
};

constexpr int kMaxTurns = 8;

struct R
{
    TurnSolver::SearchLine line;
    long long units = 0;
    TurnSolver::FirstPassStageCounts d;   // counter deltas over the call
};

R Run(const GameState& s, int depth, long long limit, int arm)
{
    ArmScope a(heurarm::FIRST_PASS_STAGE, arm);
    TurnSolver::ClearPerGameCaches();   // each arm is a fresh game: no game-persistent cache answers it
    R r;
    SearchBudget b(limit);
    const TurnSolver::FirstPassStageCounts c0 = TurnSolver::FirstPassStageCountsForTest();
    r.line  = TurnSolver::FullSearchLine(s, depth, kMaxTurns, /*second_main=*/true, nullptr, &b);
    r.units = b.Used();
    const TurnSolver::FirstPassStageCounts c1 = TurnSolver::FirstPassStageCountsForTest();
    r.d.staged = c1.staged - c0.staged; r.d.w0_units = c1.w0_units - c0.w0_units; r.d.cut = c1.cut - c0.cut;
    r.d.commit_up = c1.commit_up - c0.commit_up; r.d.commit_w0 = c1.commit_w0 - c0.commit_w0;
    r.d.w0_overrun = c1.w0_overrun - c0.w0_overrun;
    return r;
}

void CheckSameLine(const TurnSolver::SearchLine& a, const TurnSolver::SearchLine& b)
{
    CHECK(a.win_turn == b.win_turn);
    REQUIRE(a.phases.size() == b.phases.size());
    for (std::size_t i = 0; i < a.phases.size(); ++i)
    {
        CHECK(a.phases[i].is_pre_combat == b.phases[i].is_pre_combat);
        CHECK(a.phases[i].plan.actions == b.phases[i].plan.actions);
    }
}

}   // namespace

TEST_CASE("First-pass staging: OFF by default -- nothing is staged")
{
    EnsureCardsLoaded();
    const GameState s = Board(7);
    const R def = Run(s, 2, 1LL << 40, -1);
    CHECK(def.d.staged == 0);
    CHECK(def.d.w0_units == 0);
}

TEST_CASE("First-pass staging: at a budget the ordinary pass fits, the staged search commits the unstaged line")
{
    EnsureCardsLoaded();
    const GameState s = Board(7);   // a win inside the horizon
    const R off = Run(s, 3, 1LL << 40, 0);
    const R on  = Run(s, 3, 1LL << 40, 1);
    CHECK(off.d.staged == 0);
    CHECK(on.d.staged == 1);
    CHECK(on.d.cut == 0);
    CHECK(on.d.w0_units > 0);
    CHECK(on.line.win_turn <= kMaxTurns);
    CheckSameLine(on.line, off.line);
}

TEST_CASE("First-pass staging: at an UNLIMITED budget the staged search converges to the unstaged one")
{
    EnsureCardsLoaded();
    // The default unlimited-budget leafless probe may prove the win before
    // either arm reaches the rollout ladder whose staging this test measures.
    ArmScope no_leafless(heurarm::LAZY_LEAF, 0);
    for (int opp : { 7, 20 })
    {
        CAPTURE(opp);
        const GameState s = Board(opp);
        const R off = Run(s, 2, 0, 0);
        const R on  = Run(s, 2, 0, 1);
        CHECK(on.d.staged == 1);
        CHECK(on.d.cut == 0);
        CheckSameLine(on.line, off.line);
    }
}

TEST_CASE("First-pass staging: when the first pass overshoots the budget it is stopped at the limit and a scored line commits")
{
    EnsureCardsLoaded();
    for (int opp : { 7, 20 })
    {
        CAPTURE(opp);
        const GameState s = Board(opp);
        // The unstaged first pass's own cost, then a budget a third of it (inside the 25x ceiling, so unstaged the
        // pass runs to completion past the budget and commits).
        const R probe = Run(s, 1, 1LL << 40, 0);
        REQUIRE(probe.units >= 30);
        const long long limit = probe.units / 3;
        const R off = Run(s, 3, limit, 0);
        const R on  = Run(s, 3, limit, 1);
        CHECK(off.units > limit);                      // unstaged: the first pass ran on past the budget
        CHECK(on.d.staged == 1);
        CHECK(on.d.cut == 1);                          // staged: the ordinary pass was cut at the limit
        CHECK(on.d.commit_up + on.d.commit_w0 == 1);
        CHECK(!on.line.phases.empty());                // a scored line commits, never an empty one
        // Wave 0 is additional work. On a tiny board its cost can exceed the
        // ordinary-pass work saved, even though that pass really was cut.
        CHECK(on.d.w0_units > 0);
        CHECK(on.units - on.d.w0_units < off.units);
        if (opp == 7) { CHECK(on.line.win_turn <= kMaxTurns); }
    }
}
