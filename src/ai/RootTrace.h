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

// THE FULL-LINE DECISION RECORDER (same contract: LOG ONLY, copies values, gates nothing). A deck that decides through
// the full-depth line search (TurnSolver::FullSearchLine / FullSearchLineHybrid, AIEngine's [fd] path -- Enchanted
// Evening) never reaches SolveWithLookahead's root, so it gets this record instead: when `t_fd_sink` is non-null, the
// OUTERMOST FullSearchLine* on the thread (not inside another full-line search or a rollout) appends one FdSolve. Each
// iterative-deepening pass root it runs (a nest-0 FSLineWin) is one FdPass: every root option it scored (the
// pre-combat plan, a breakpoint child, a wave / tranche variant) with the win turn its line reached, and the
// incumbent's win turn when it was scored (branch and bound: an option cut by the incumbent reads "no better", not
// "no win"). The decision's returned line names the committed pass (the last pass that returned that line).
// Off (null sink) the cost is one thread-local load per FullSearchLine* call and per FSLineWin node.
struct FdOpt
{
    std::string desc;          // the root option as text (FsPlanText: land, casts, hosts / targets / modes)
    long long value = 0;       // Plan::value (the static move-order value; the loop scores in that order)
    int win = 0;               // the option's line win turn (> max_turns = no win found, or cut by the incumbent)
    int incumbent = 0;         // the pass's best win turn when this option was scored (> max_turns = none yet)
    char kind = 'p';           // 'p' plan, 'c' breakpoint child, 'w' breakpoint wave, 't' group-wave tranche, 'r' package wave
};
struct FdPass
{
    int depth = 0;             // complete turns this pass searches
    int cutoff = 0;            // the pass's root cut (a win must be at or before it)
    char leaf = 'h';           // 'v' learned value leaf, 'c' constant (leafless), 'h' heuristic rollout
    int win = 0;               // the pass's returned win turn
    std::string first;         // the pass's returned first plan (FsPlanText; empty = no plan)
    std::vector<FdOpt> opts;   // in the order scored
};
struct FdSolve
{
    int turn = 0;
    int depth = 0;             // requested depth
    int max_turns = 0;
    bool budgeted = false;     // a finite decision budget
    bool hybrid = false;       // the outermost call was FullSearchLineHybrid (value-leaf probe + heuristic escalation)
    int committed_depth = -1;  // the depth the caller was told was searched (-1 unknown)
    int win = 0;               // the decision's line win turn
    std::string chosen;        // its first plan (FsPlanText; empty = no plan)
    int committed_pass = -1;   // index into passes of the last pass that returned the decision's line (-1 none)
    std::vector<FdPass> passes;
    // WHICH search this was (copied from t_fd_label when the record opens; empty = the side's own decision search). The
    // K-world vote (AIEngine, NcK.h) runs one full-line search per world and per (candidate, world) score, and every one
    // of them records here: without a label a world whose own search found no winning line reads "chose no cast" right
    // beside the step that cast the vote's pick (set6 review item B7).
    std::string label;
    // A NOTE record (no search ran; passes empty): a decision summary the replay prints as text -- the K-world vote's
    // candidates, their per-world win turns and the pick. Pushed by AIEngine only while t_fd_sink is armed.
    std::string note;
};
extern thread_local std::vector<FdSolve>* t_fd_sink;
// The label the next outermost FullSearchLine* record takes (above). Set and cleared by AIEngine's K-world vote only
// while t_fd_sink is armed; LOG ONLY (nothing reads it but FdTraceRecord).
extern thread_local std::string t_fd_label;
}   // namespace roottrace
