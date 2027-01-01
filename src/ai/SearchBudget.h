#pragma once
#include <climits>
#include "GameWorkMeter.h"
#include "DecisionWorkMeter.h"

// Deterministic replacement for the wall-clock search deadline.
//
// The lookahead search used to stop on a steady_clock deadline, which made the
// result depend on real machine timing — the only non-RNG source of
// nondeterminism in the engine, and the cause of the spurious "depth-4 is
// worse" signal chased at length (see project-deterministic-budget memory).
//
// SearchBudget instead counts atomic rollout work units — one per simulated
// turn-step — and the search stops when the count is spent. Identical seed +
// budget therefore does an identical amount of work, and reaches an identical
// result, on every machine and every run. The "a deeper pass is never worse"
// property becomes exact rather than statistical.
//
// User-facing budgets are expressed in "virtual milliseconds": a fixed,
// calibrated NODES_PER_VIRTUAL_MS constant maps the familiar ms-style knob onto
// a work-unit count, so the --timeout-ms / --budget-ms flags keep their old
// feel while becoming reproducible. The constant is calibrated so a ~200
// virtual-ms budget is comfortably adequate on the reference deck (the search
// converges, matching the old 200 wall-ms result) without being wasteful — at
// an adequate budget the exact value barely matters, which is the whole point.

// BUDGET BINDS: how many times, on this thread, a budget test came back BINDING (Exhausted() or
// Overrun() true, or an enumeration bound refused for want of budget). It is the watermark for the
// memo stores that are armed under a budget (the leaf no-win memo, the FS no-win cache, the rollout
// main-1 memo): an entry may only be stored when no budget bound anywhere beneath it, because a
// result computed after a bind can be a cut rather than an answer. The truncation counter
// (g_fs_trunc_events) misses some of those cuts -- the charged greedy walk stops on Exhausted()
// without booking one, so does the equip route -- so this is counted AT THE TEST, where no cut site
// can forget it. Over-counting is safe (it only declines a store). An unlimited budget never binds,
// so unbudgeted play never moves it.
namespace budgetbind
{
inline thread_local unsigned long long t_binds = 0;
// (t_reads, the read counter beside t_binds, lives in DecisionWorkMeter.h.)
}

class SearchBudget
{
public:
    // Calibrated work-units per virtual millisecond. One unit == one simulated
    // turn-step in a rollout. See project-deterministic-budget memory for the
    // calibration procedure.
    static constexpr long long NODES_PER_VIRTUAL_MS = 900;

    // An owned mandatory node needs a complete shallow comparison before it
    // can deepen. This allowance suspends only the soft per-decision limit;
    // the same object still counts every unit and preserves inherited overrun,
    // decision-work and game-work ceilings. It never clears a bind watermark.
    class ShallowPassCompletionScope
    {
    public:
        ShallowPassCompletionScope(SearchBudget* budget, bool enable)
            : m_budget(enable ? budget : nullptr), m_previous(m_budget ? m_budget->m_soft_limit_suspended : false)
        { if (m_budget) { m_budget->m_soft_limit_suspended = true; } }
        ~ShallowPassCompletionScope() { if (m_budget) { m_budget->m_soft_limit_suspended = m_previous; } }
        ShallowPassCompletionScope(const ShallowPassCompletionScope&) = delete;
        ShallowPassCompletionScope& operator=(const ShallowPassCompletionScope&) = delete;
    private:
        SearchBudget* m_budget;
        bool m_previous;
    };

    SearchBudget() = default;
    explicit SearchBudget(long long limit_units) : m_limit(limit_units) {}

    // Build a budget from a virtual-ms knob; <= 0 means unlimited.
    static SearchBudget FromVirtualMs(int virtual_ms)
    {
        if (virtual_ms <= 0) { return SearchBudget(0); }
        return SearchBudget(static_cast<long long>(virtual_ms) * NODES_PER_VIRTUAL_MS);
    }

    bool      Unlimited() const { return m_limit <= 0; }
    bool      SoftLimitSuspended() const { return m_soft_limit_suspended; }
    // The limit with UNLIMITED spelled as the number it means. Limit() reports 0 for an unlimited
    // budget -- fine as an Unlimited() sentinel, but poison for arithmetic: `k * Limit()` is 0, so
    // any allowance derived from it COLLAPSES TO ZERO exactly where it should be infinite, and the
    // caller has to bolt on an `if (!Unlimited())` arm to hide that. Use this instead wherever the
    // budget's size is an input to a formula, and unlimited stops being a special case: it is just
    // the value the formula tends to as the budget grows. See SatAdd/SatMulD.
    long long EffectiveLimit() const { return Unlimited() ? LLONG_MAX : m_limit; }
    // Every unit also folds into the per-GAME meter. This is the one place that sees all of a
    // game's search work: budgets are per DECISION (a game has many, and a search builds sub-budgets
    // for its probe passes), so no single SearchBudget can bound a game. Counting here counts each
    // simulated turn-step exactly once regardless of how many budget objects wrap it, because the
    // recursion consumes from ONE budget per node. See ai/GameWorkMeter.h.
    void      Consume(long long n = 1) { m_used += n; gamework::Add(n); decisionwork::Add(n); }
    long long Used() const { return m_used; }
    // Give units back to THIS decision's allowance (never below zero). Only the decision meter moves: the per-game and
    // per-decision work meters (gamework / decisionwork) keep every unit, so the real cost stays counted. Used by the
    // sampled-gate lookahead (P18j, _plrf): a lookahead that commits nothing hands the ladder its whole budget back.
    void      Refund(long long n) { if (n > 0) { m_used = n < m_used ? m_used - n : 0; } }
    long long Limit() const { return m_limit; }
    // DIAGNOSTIC ONLY (MTG_PB_LAZY_CANDS_VERIFY): set this decision's used units, so a verifier that runs an
    // enumeration twice can give the second run the budget the first one saw, then put the first run's spend back.
    // The game / decision work meters keep every unit either run consumed.
    void      RestoreUsedForVerify(long long used) { m_used = used < 0 ? 0 : used; }

    bool Exhausted() const
    {
        if (!Unlimited()) { ++budgetbind::t_reads; }
        const bool b = !m_soft_limit_suspended && !Unlimited() && m_used >= m_limit;
        if (b) { ++budgetbind::t_binds; }
        return b;
    }

    // Mid-pass OVERRUN guard. The iterative-deepening start gate only decides whether to
    // BEGIN a pass (from an estimate); a pass whose real cost explodes far past the estimate
    // would otherwise run to completion unbounded (a single flooded turn deep in a line can
    // branch orders of magnitude beyond the ~6x growth assumption -> a multi-minute / hung
    // search). SetOverrunLimit arms an ABSOLUTE used-unit ceiling for the running pass; the
    // recursion polls Overrun() and bails out so the caller can roll back to the last pass
    // that completed. Set to 0 to disarm (the default -> no guard, so unset callers and
    // unlimited budgets are byte-identical to before). Normal passes finish far under any
    // sane ceiling, so the guard never fires for them (parity preserved).
    void SetOverrunLimit(long long abs_units) { m_overrun_limit = abs_units; }
    // The armed ceiling (0 = disarmed), so a host that arms its own can restore an enclosing one.
    long long OverrunLimit() const { return m_overrun_limit; }
    // Also true once the per-GAME meter has been spent, so the recursion unwinds promptly instead of
    // finishing a search whose result is about to be discarded. This is only the UNWIND: the game is
    // marked void by the meter's own flag (gamework::Abandoned), which RunGame reads. The two are
    // deliberately not the same signal -- a pass overrun leaves a playable line and is recorded as
    // such, an abandonment means no result should be reported at all.
    bool Overrun() const
    {
        // decisionwork::Exceeded is the per-DECISION total ceiling (see DecisionWorkMeter.h):
        // tripping it makes every running pass bail through this existing rollback path and
        // iterative deepening commits the deepest COMPLETED pass. Disarmed by default.
        // decisionwork::PricedExceeded is the PRICED per-decision ceiling (MTG_DECISION_PRICED_X): it trips the
        // same rollback, and nothing else -- unlike Exceeded() it does not switch off caches or rollouts.
        ++budgetbind::t_reads;
        const bool b = OverrunQuiet();
        if (b) { ++budgetbind::t_binds; }
        return b;
    }
    // THE BUDGET IS SPENT although ShallowPassCompletionScope hides it from Exhausted(). That scope lets a response
    // node's first pass SCORE every candidate; it is no licence for one candidate's boundary fan to walk every priority
    // sequence, so a fan that already holds a completed crossing reads this and stops. Never true at an unlimited budget.
    bool SpentWhileSuspendedQuiet() const { return m_soft_limit_suspended && !Unlimited() && m_used >= m_limit; }
    bool SpentWhileSuspended() const
    {
        if (Unlimited()) { return false; }
        ++budgetbind::t_reads;
        const bool b = SpentWhileSuspendedQuiet();
        if (b) { ++budgetbind::t_binds; }
        return b;
    }
    // The same predicates with no side effect on the bind / read counters (a cache's hit test).
    bool ExhaustedQuiet() const { return !m_soft_limit_suspended && !Unlimited() && m_used >= m_limit; }
    bool OverrunQuiet() const
    {
        return (m_overrun_limit > 0 && m_used >= m_overrun_limit) || gamework::Abandoned()
            || decisionwork::Exceeded() || decisionwork::PricedExceededQuiet();
    }

    // Units left before exhaustion, clamped to >= 0 (LLONG_MAX if unlimited).
    // Clamping keeps the start-gate / overrun arithmetic well-behaved once the
    // budget has been overrun by a pass running to completion.
    long long Remaining() const
    {
        if (Unlimited() || m_soft_limit_suspended) { return LLONG_MAX; }
        long long r = m_limit - m_used;
        return r > 0 ? r : 0;
    }

    // ---- SATURATING ARITHMETIC ON UNIT COUNTS -------------------------------------------------
    // UNLIMITED IS NOT A SPECIAL CASE -- it is the limit that increasing budgets converge toward
    // (user directive, 2026-09-09). Remaining() already encodes "unlimited" as LLONG_MAX, which is
    // the faithful numeric stand-in for that limit; these helpers keep it so under the arithmetic
    // the overrun ceiling does to it. Without saturation, `2 * Remaining()` overflows to a NEGATIVE
    // ceiling at unlimited and the guard fires immediately -- i.e. the discontinuity comes back as
    // a wrap-around bug. With saturation the ceiling grows monotonically with the budget and simply
    // stops being reachable in the limit, so callers need NO `if (Unlimited())` branch.
    static long long SatAdd(long long a, long long b)
    {
        if (a > LLONG_MAX - b) { return LLONG_MAX; }
        return a + b;
    }
    static long long SatMulD(double k, long long v)
    {
        if (k <= 0.0 || v <= 0) { return 0; }
        const double r = k * static_cast<double>(v);
        if (r >= static_cast<double>(LLONG_MAX)) { return LLONG_MAX; }
        return static_cast<long long>(r);
    }

private:
    bool m_soft_limit_suspended = false;
    long long m_limit         = 0;   // 0 (or negative) == unlimited
    long long m_used          = 0;
    long long m_overrun_limit = 0;   // 0 == disarmed (no mid-pass abort)
};
