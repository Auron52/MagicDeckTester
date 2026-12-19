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

    SearchBudget() = default;
    explicit SearchBudget(long long limit_units) : m_limit(limit_units) {}

    // Build a budget from a virtual-ms knob; <= 0 means unlimited.
    static SearchBudget FromVirtualMs(int virtual_ms)
    {
        if (virtual_ms <= 0) { return SearchBudget(0); }
        return SearchBudget(static_cast<long long>(virtual_ms) * NODES_PER_VIRTUAL_MS);
    }

    bool      Unlimited() const { return m_limit <= 0; }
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

    bool Exhausted() const
    {
        if (!Unlimited()) { ++budgetbind::t_reads; }
        const bool b = !Unlimited() && m_used >= CutLine();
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
    // The same predicates with no side effect on the bind / read counters (a cache's hit test).
    bool ExhaustedQuiet() const { return !Unlimited() && m_used >= CutLine(); }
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
        if (Unlimited()) { return LLONG_MAX; }
        long long r = CutLine() - m_used;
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

    // ---- THE AUGMENT ALLOWANCE (MTG_AUG_ALLOWANCE; comparison prototype, DEFAULT OFF) -------------------------
    // A second, capped meter beside the decision budget. Work the search does for a plan only prototype A's mana
    // solver admitted (Plan::mana_solver_added) -- its apply and its whole subtree -- is billed HERE instead of to
    // the decision budget, so the base search spends exactly the units the original engine would and keeps its
    // candidate sequence. While a scope is open the meter's own line is the exhaustion line (Exhausted(),
    // Remaining(), CutLine()) and the overrun ceiling, so the subtree stops when the allowance is spent; on the
    // outermost Leave its units move to the allowance and m_used returns to its entry value. The allowance never
    // refunds into, or borrows from, the base: m_used only ever returns to what it was. Every unit still reaches
    // the per-game and per-decision work meters (Consume), so the safety ceilings count both. FINITE BUDGETS
    // ONLY: an allowance is meaningless without a budget (the caller never opens one at an unlimited budget,
    // where every A line is already reachable and play stays byte-identical).
    bool      InAllowance() const { return m_allow_nest > 0; }
    long long AllowanceUsed() const { return m_allow_used; }
    // Units still available to a NEW outermost scope (cap - used, >= 0). Meaningful only once armed.
    long long AllowanceLeft(long long cap) const { return cap > m_allow_used ? cap - m_allow_used : 0; }
    // The absolute used-unit line the budget predicates test: the allowance's line inside a scope, else the limit.
    long long CutLine() const { return m_allow_nest > 0 ? m_allow_line : m_limit; }
    // `credit` (outermost scope only): units the scope may spend beyond the allowance without being billed for them
    // -- the original walk's own cost, which a split enumeration's A walk repeats (augview, TurnSolver.cpp).
    void EnterAllowance(long long cap, long long credit = 0)
    {
        if (m_allow_nest++ > 0) { return; }
        m_allow_entry = m_used;
        m_allow_saved_overrun = m_overrun_limit;
        m_allow_credit = credit > 0 ? credit : 0;
        m_allow_line = m_used + AllowanceLeft(cap) + m_allow_credit;
        m_overrun_limit = m_allow_line;   // the subtree's own ceiling; restored on the outermost Leave
    }
    // MTG_AUG_ALLOWANCE_PRICED_NS: extra units billed to an OPEN scope only (A's priced work beyond its charged units).
    // Moves m_used inside the scope, so the allowance line binds and Leave bills it to the allowance; the per-game and
    // per-decision work meters keep counting real units only (they are not touched here).
    void ChargeAllowance(long long n) { if (m_allow_nest > 0 && n > 0) { m_used += n; } }
    // Returns the units this scope billed to the allowance (outermost Leave only; 0 for a nested one).
    long long LeaveAllowance()
    {
        if (--m_allow_nest > 0) { return 0; }
        const long long spent = m_used > m_allow_entry ? m_used - m_allow_entry : 0;
        m_allow_used += spent > m_allow_credit ? spent - m_allow_credit : 0;
        m_allow_credit = 0;
        m_used = m_allow_entry;
        m_overrun_limit = m_allow_saved_overrun;
        m_allow_line = 0;
        return spent;
    }

private:
    long long m_limit         = 0;   // 0 (or negative) == unlimited
    long long m_used          = 0;
    long long m_overrun_limit = 0;   // 0 == disarmed (no mid-pass abort)
    // MTG_AUG_ALLOWANCE (see EnterAllowance). All zero = no scope ever opened = the original budget exactly.
    long long m_allow_used = 0;          // units billed to the allowance so far (this budget object)
    long long m_allow_entry = 0;         // m_used when the outermost scope opened
    long long m_allow_saved_overrun = 0; // the overrun ceiling the outermost scope replaced
    long long m_allow_line = 0;          // the absolute exhaustion line while a scope is open
    long long m_allow_credit = 0;        // the outermost scope's unbilled units (see EnterAllowance)
    int       m_allow_nest = 0;          // open scopes (nested A plans inside an A subtree just nest)
};
