#pragma once
#include <climits>
#include <cstdint>

#include "ai/SearchBudget.h"

// REPEAT-ABORT SKIP (MTG_REPEAT_ABORT_SKIP; heurarm slot REPEAT_ABORT_SKIP; DEFAULT ON -- a USER-owned lossy re-price, adopted by the USER 2026-12-27:
// "Okay, let's turn it on." after the held-out A/B: 1,800 paired games, Cantrips 77/80 chunks identical, avg 5.2825 ->
// 5.2838 (one game T5 -> T6, recovers at d6 b1000), wall -8.3%; Cantrips 2HG identical, -6.9%; Extra Turns identical, +0.4%).
//
// THE WASTE IT TARGETS (Cantrips cost tail, docs/design/cantrips-cost-tail-20261226.md). A decision root's iterative-
// deepening pass k can run into the proportional overrun ceiling (25 x the budget) or the priced per-decision
// ceiling, abort, and roll back to the last completed pass -- every unit of it discarded. A cantrip deck then
// RE-SOLVES the same turn after each draw, and each re-solve starts the same pass from a board one card different
// and aborts at the same ceiling again: Cantrips s3003 gi56 T3 ran five FullSearchLineHybrid decisions that each
// stopped pass 1 at 450,0xx units, then each fell back to the same SolveWithLookahead. The rule: once a root's pass
// k aborted with NO anytime rescue, a later decision of the SAME root kind in the SAME turn and phase does not START
// pass k or any deeper pass; it commits what it has, exactly as the aborted decision did.
//
// WHY IT ONLY RE-PRICES WORK. The memory is written only where a ceiling tripped, and a ceiling exists only under a
// finite budget: at an unlimited budget EffectiveLimit() is LLONG_MAX (the proportional ceiling saturates), the
// priced ceiling is never armed, and DecisionBudget() is nullptr -- so nothing is recorded and nothing is skipped
// (and Skip() also refuses a null or unlimited budget outright). Raising the budget raises the ceiling, so a pass
// that aborted at a small budget completes at a large one and is never remembered there: every line stays findable
// at a large budget. It is still LOSSY at the budget where it fires (the re-solve's pass might have completed on the
// new board), which is why its adoption was the USER's call after a held-out A/B (adopted, default ON, 2026-12-27).
//
// SCOPE: real decision roots of the game in progress only -- never a rollout, a nested solve, or a mulligan
// bottoming / keep trial game (turncensus::t_probe), which must stay byte-identical (no bottoming change before the
// mulligan profile). The memory is per thread, keyed on (game seed, turn sequence, phase) and cleared at every game
// start (TurnSolver::ClearPerGameCaches), so a pooled batch's arms that share a seed on one worker cannot see each
// other's aborts.
namespace repeatabort
{
enum Root : int { kFullSearch = 0, kLookahead = 1, kRoots = 2 };
constexpr int kModes = 3;   // FullSearchLine's deviation-sequence mode: 0 plain, 1 two-pass pass 1, 2 two-pass pass 2

struct Key
{
    std::uint64_t seed = 0; int turn_seq = -1; bool pre = false;
    bool operator==(const Key& o) const { return seed == o.seed && turn_seq == o.turn_seq && pre == o.pre; }
};

struct Memory
{
    Key key;
    bool live = false;
    int min_abort[kRoots][kModes] = {};   // the shallowest aborted pass this turn, INT_MAX = none

    void Clear() { live = false; }
    // An abort (no anytime rescue) of pass `pass` at root `root`, mode `mode`, in the turn/phase `k`.
    void Note(const Key& k, int root, int mode, int pass)
    {
        if (root < 0 || root >= kRoots || mode < 0 || mode >= kModes || pass < 0) { return; }
        if (!live || !(key == k))
        {
            key = k; live = true;
            for (auto& r : min_abort) { for (int& m : r) { m = INT_MAX; } }
        }
        if (pass < min_abort[root][mode]) { min_abort[root][mode] = pass; }
    }
    // The shallowest pass a decision in turn/phase `k` must not start (INT_MAX = no restriction).
    int SkipFrom(const Key& k, int root, int mode) const
    {
        if (!live || !(key == k) || root < 0 || root >= kRoots || mode < 0 || mode >= kModes) { return INT_MAX; }
        return min_abort[root][mode];
    }
    // MTG_REPEAT_ABORT_CROSS: the same bound for the executor's no-win FALLBACK (kLookahead), which also heeds the full
    // search's aborts. The fallback runs right after FullSearchLineHybrid on the identical board with a fresh budget,
    // and its pass k plays the same rollouts that search's pass k did (Coin Flip 276000043 T1: 450,009 units, then
    // 450,073), so a pass that aborted there aborts here too. Any of the full search's modes counts.
    int SkipFromFallback(const Key& k) const
    {
        int from = SkipFrom(k, kLookahead, 0);
        for (int m = 0; m < kModes; ++m)
        { const int f = SkipFrom(k, kFullSearch, m); if (f < from) { from = f; } }
        return from;
    }
};

// The one decision: skip pass `pass`? `lever_on` is the flag, `root_ok` the caller's real-decision-root predicate.
// A null or unlimited budget never skips (see WHY IT ONLY RE-PRICES WORK above).
inline bool Skip(const Memory& m, const Key& k, int root, int mode, int pass, bool lever_on, bool root_ok,
                 const SearchBudget* budget)
{
    if (!lever_on || !root_ok || budget == nullptr || budget->Unlimited()) { return false; }
    return pass >= m.SkipFrom(k, root, mode);
}
// The fallback's twin of Skip (MTG_REPEAT_ABORT_CROSS). Pass 0 is never skipped, so it always has a plan to commit.
inline bool SkipFallback(const Memory& m, const Key& k, int pass, bool lever_on, bool root_ok, const SearchBudget* budget)
{
    if (!lever_on || !root_ok || pass <= 0 || budget == nullptr || budget->Unlimited()) { return false; }
    return pass >= m.SkipFromFallback(k);
}
}
