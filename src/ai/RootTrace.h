#pragma once
// ROOT CANDIDATE RECORDER (LOG ONLY; the duel replay's "why", tools/replay/duel.html).
//
// When a thread's `t_sink` is non-null, every OUTERMOST TurnSolver::SolveWithLookahead on that thread appends one
// Solve: the candidates of its last COMMITTED iterative-deepening pass, each with the score the search itself computed
// (the rollout's win turn, the graded no-win leaf key, the plan value), and the pass's best. Nothing here is read by the
// search: the recorder only copies values the search computed anyway, it disables no prune (unlike --trace-solve,
// which turns the exact tie prune off where it would apply) and it never runs inside a rollout (a nested solve has a
// root state already). Off (the default, null sink), the cost is one thread-local load per SolveWithLookahead call.
// Set only by the duel runner when a replay is recorded (src/duel/DuelRunner.cpp, ReplayRec).
#include <string>
#include <vector>

namespace roottrace
{
struct Cand
{
    std::string desc;          // PlanDesc: the plan's land and casts
    long long value = 0;       // Plan::value (the equal-win-turn fallback tiebreak; higher = better)
    int win = 0;               // the rollout's win turn as the search scored it (> max_turns = no win in the horizon)
    long long tb = 0;          // the graded no-win leaf key (lower = better); kInvalidTb when unmeasured
    bool wave = false;         // scored in a breakpoint / group wave after the main candidate loop (strict improvement)
};
constexpr long long kInvalidTb = 9223372036854775807LL;   // == leafeval::kInvalid (static_assert in TurnSolver.cpp)
constexpr long long kOwnDeathTb = kInvalidTb - 1;        // == leafeval::kOwnDeath (the line loses)
struct Solve
{
    int turn = 0;
    bool main1 = true;
    int depth = 0;
    int max_turns = 0;
    bool budgeted = false;     // enforce_budget at this root
    int sub_depth = -1;        // the committed pass (-1 = no pass committed: an early return)
    std::string chosen;        // the committed pass's best
    int chosen_win = 0;
    std::vector<Cand> cands;   // the committed pass's scored candidates, in the order they were scored
};
extern thread_local std::vector<Solve>* t_sink;
}   // namespace roottrace
