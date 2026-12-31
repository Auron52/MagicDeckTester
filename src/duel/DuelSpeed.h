#pragma once
// duel-speed (2026-12-31): the budget-faithful duel levers and the per-decision cost instrumentation. A header of its
// own, included only by the translation units that use it (AIEngine.cpp, TurnSolver.cpp, DuelChannel.cpp,
// DuelLandForecast.cpp, DuelRunner.cpp), so adding a lever does not rebuild the tree. The levers are env-only for now
// (no heurarm slot): a pooled per-job A/B of them needs slots added when they are integrated.
// USER 2026-12-31: "One thing that we absolutely need to deal with is those super slow games. The duel running needs to
// be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."
#include "../ai/SearchBudget.h"
#include "../core/WorkCounters.h"   // workctr::t_priced (the vote pool's currency)
#include <algorithm>
#include <atomic>
#include <climits>

namespace duel
{
// duel-speed (USER 2026-12-31: "The duel running needs to be fast enough for a Human to play against at minimum."):
// THE AFFORDABILITY ADMISSION OF EVERY LAZY COUNTERFACTUAL GAME (MTG_FCAST_AFFORD, heurarm FCAST_AFFORD; a RE-PRICE,
// DEFAULT OFF until its A/B and the USER's call). MTG_DUEL_FC_ADD_CF_AFFORD's rule, widened from addition sets to every
// lazy forecast game a lookahead line reads INSIDE the horizon: the set-keyed land / mana / hand / addition games
// (RemovalCounterfactual) and the ForecastAlt removal games (DuelChannel.cpp's least-burning scan).
// WHY: each such game is a whole forecast game (13k-338k game units, at ~16x the CPU per unit of the deciding search),
// played the first time any line reaches its key and charged to no budget, so a decision of 18,000 units could spend
// hours (set10 P__EE__Stompy__01 round 4 side A: 7,801 s of forecast CPU in one half-turn).
// WHAT: a game NOT YET PLAYED is played only when the reading decision's remaining budget covers its estimate
// (ForecastRemovalAlt::base_units, the forecast's own game, x MTG_FCAST_CPU_PRICE when on); the decision that plays it is
// charged the game's units (x the same price) -- PAY ON PLAY, since that is when the CPU is spent. A game already played
// reads free. Refused: an addition set drops its additions (the read with MTG_DUEL_FC_ADD_CF=0), any other set reads no
// set game (ForecastAlt / the forecast), a ForecastAlt is skipped in the scan (the line reads as if it had not removed
// that permanent). While on it supersedes FCOST R1's once-per-decision charge (ChargeForecastCf returns 0).
// INERT AT AN UNLIMITED BUDGET: TurnSolver::DecisionBudget() is null there (and outside a decision frame), and a null
// budget admits every game and is never charged. Deterministic: forecast games are played synchronously on the reading
// thread's behalf (a scratch thread it joins), so whether a game was played before a read is a function of the game's
// own decision order. A budget consulted by the admission marks the computation in flight as budget-dependent
// (TurnSolver::NoteChargingSubsearch), as the charges do.
bool FcastAffordOn();
// MTG_FCAST_POOL (with MTG_FCAST_AFFORD): debit `units` (game units, unpriced; priced here) from this thread's armed
// forecast pool without charging any budget -- for a game whose budget charge is made elsewhere (a counter replay: P1's
// ChargeCtrReplay). Unarmed pool: nothing.
void FcastPoolDebit(long long units);
// MTG_FCAST_POOL (DuelLandForecast.cpp): arm this thread's pool at `units` (< 0 = unarmed), returning the previous value;
// the switch and the multiplier (0 = the side's K). AIEngine::TakeTurn arms it per real NC-K decision.
long long FcastPoolSwap(long long units);
bool FcastPoolOn();
int FcastPoolMult();
// The admission for a game in `played` state with estimate `est_units` (game units, unpriced): true when the read may
// play / read it. Null or unlimited budget: true. Notes the budget read.
bool FcastAffordAdmits(const SearchBudget* budget, bool played, long long est_units);
// Charge `units` (game units, unpriced; priced here) to the reading decision for a game it just played. Null budget: 0.
long long FcastAffordCharge(SearchBudget* budget, long long units);
// duel-speed P1 (MTG_DUEL_BLOCK_PRICE, heurarm DUEL_BLOCK_PRICE; a RE-PRICE, DEFAULT OFF): SearchBlocks charges each
// scored declaration MTG_DUEL_BLOCK_PRICE_UNITS (default 4) and every 64 staged declarations 1 unit to
// TurnSolver::DecisionBudget() (null at an unlimited budget: inert).
bool DuelBlockPriceOn();
}  // namespace duel

// duel-speed: PER-DECISION COST INSTRUMENTATION (LOG ONLY; MTG_DUEL_DCOST=1 prints one "[duel-dcost]" line per real
// NC-K main-phase decision, AIEngine::TakeTurn). A forecast game's CPU is booked, by kind, into the accumulator of the
// thread that READ it (its maker captures the reader's t_acc before handing the game to its scratch thread), so each
// game's deciding threads see only their own forecasts even with several games in one process. The block and vote
// figures are the deciding thread's own. Counting changes no game.
namespace duelcost
{
enum Kind { kMain = 0, kAlt, kSet, kAdd, kCtr, kKinds };
struct Acc
{
    std::atomic<long long> cpu_us[kKinds] = {};
    std::atomic<long long> games[kKinds] = {};
    std::atomic<long long> units[kKinds] = {};
};
inline thread_local Acc t_acc;   // this thread's reads (the deciding thread of a duel side)
inline void Book(Acc* a, int kind, long long cpu_us, long long units)
{
    if (a == nullptr || kind < 0 || kind >= kKinds) { return; }
    a->cpu_us[kind].fetch_add(cpu_us, std::memory_order_relaxed);
    a->games[kind].fetch_add(1, std::memory_order_relaxed);
    a->units[kind].fetch_add(units, std::memory_order_relaxed);
}
inline thread_local long long t_blk_calls = 0, t_blk_decl = 0, t_blk_us = 0;   // SearchBlocks on this thread
inline thread_local long long t_vote_extra = 0, t_vote_rounds = 0, t_votes = 0, t_vote_cells = 0;
inline thread_local long long t_vote_rescore_units = 0, t_vote_rescores = 0;
inline thread_local long long t_afford_refused = 0, t_afford_paid_units = 0;   // MTG_FCAST_AFFORD on this thread
// MTG_NCK_VOTE_POOL on this thread: the vote's own-thread CPU (us) and priced work (ns) from world 1's search to the pick,
// the vote searches its pool cut (spent their share), the re-score / round searches it declined.
inline thread_local long long t_vote_cpu_us = 0, t_vote_priced_ns = 0, t_vote_cut = 0, t_vote_declined = 0;
// ... and the pool itself: its allowance and what its searches booked (both priced ns, summed over votes), the searches it
// scoped, and the largest single search's priced work (a running max; the cost line prints and resets it per decision).
inline thread_local long long t_vote_pool_ns = 0, t_vote_spent_ns = 0, t_vote_searches = 0, t_vote_max_search_ns = 0;
// THE LOOKAHEAD'S COMBAT WORK on this thread (always counted; deterministic counts, read by [duel-dcost] and, under
// MTG_DUEL_COMBAT_PRICED, billed into workctr::t_priced -- duelspeed::CombatWork). kCwLa: notional opponent combats
// (duel::LookaheadOpponentCombat calls); kCwStaged: block declarations staged by SearchBlocks; kCwDecl: declarations it
// scored (probe + leaf each).
enum CombatWorkKind { kCwLa = 0, kCwStaged, kCwDecl, kCwKinds };
inline thread_local long long t_cw[kCwKinds] = {};
bool TraceOn();   // MTG_DUEL_DCOST
}  // namespace duelcost

// duel-speed P6 (MTG_NCK_RESCORE_BASE_CEIL, DEFAULT OFF; AIEngine.cpp's deciding-cell re-score): while a re-score search
// runs on this thread, the PROPORTIONAL overrun ceiling (TurnSolver.cpp kOverrunBudgetMult x ...) is a multiple of the
// BASE decision budget instead of the re-score's own 4x budget. 0 (everywhere else) = the budget's own limit,
// byte-identical. The re-score never runs at an unlimited budget, so this is inert there.
namespace duelspeed
{
// A MONOTONE PRICED CLOCK for this thread (the vote pool's and [duel-dcost]'s currency). workctr::t_priced is reset by every
// TurnSolver::ClearPerGameCaches (workctr::BeginGame), and the duel calls that on the DECIDING thread inside a decision:
// DuelRunner.cpp InstallNcKSample clears the per-game caches each time the vote switches world (a forecast must not read
// another world's cache entries). So a raw t_priced difference across a world switch is meaningless (the 2026-12-31 panel D
// first run printed priced_ms=0 and a NEGATIVE vote_priced_ms). ClearPerGameCaches banks t_priced here right before the
// reset; PricedNow() = banked + current never goes backwards. Read only by the vote pool and the cost line: no play reads it.
inline thread_local long long t_priced_carry = 0;
inline long long PricedNow() { return t_priced_carry + workctr::t_priced; }
inline void NotePricedReset() { t_priced_carry += workctr::t_priced; }
inline thread_local long long t_overrun_base = 0;
inline long long OverrunBase(const SearchBudget& b)
{
    const long long e = b.EffectiveLimit();
    if (b.Unlimited()) { return e; }   // an unlimited (sub-)budget keeps its unreachable ceiling, scope or not
    return (t_overrun_base > 0 && t_overrun_base < e) ? t_overrun_base : e;
}
struct OverrunBaseScope
{
    long long prev;
    explicit OverrunBaseScope(long long base) : prev(t_overrun_base) { if (base > 0) { t_overrun_base = base; } }
    ~OverrunBaseScope() { t_overrun_base = prev; }
};
}  // namespace duelspeed

// duel-speed: THE NC-K VOTE'S POOL (MTG_NCK_VOTE_POOL, DEFAULT OFF until its A/B and the USER's call; a RE-PRICE).
// USER 2026-12-31: "The duel running needs to be fast enough for a Human to play against at minimum."
// WHY (panel B, docs/design/duel-speed.md): a real NC-K decision runs K world searches, then scores every candidate on
// every world (stage 2), then completeness rounds, re-scores and death-rank searches -- and EVERY one of those searches is
// handed a fresh copy of the decision budget AND is an outermost decision root (TurnSolver.cpp fs_decision_root /
// SolveWithLookahead's decision_root), so each arms its OWN proportional overrun ceiling (25 x the budget per pass) and its
// OWN priced ceiling (MTG_DECISION_PRICED_X = 100 budgets of real work). Nothing sums across them. The only cross-search
// meter, `extra` against K x the budget, is read once per completeness ROUND -- after stage 2 has already run in full --
// so MTG_NCK_COMPLETENESS_PRICE never binds where the cost is (panel B: every heavy vote ran 0 rounds; Cyclone T1
// 20.5M units against a 90,000-unit budget, 40 cells + 7 world searches at 3-45x the budget each).
// WHAT: one allowance per vote, MTG_NCK_VOTE_POOL_MULT (0 = 4 x K) decision budgets of PRICED work (workctr::t_priced,
// the real-cost currency of the priced ceiling, valued at MTG_DECISION_PRICED_REF_NS per unit), shared by worlds 1..K-1,
// every stage-2 cell, the completeness rounds, the fidelity / re-score cells and the death-rank searches. Each search runs
// under a priced ceiling of its FAIR SHARE of what is left (the pool left / the searches left, an estimate) and never less
// than MTG_NCK_VOTE_POOL_FLOOR_PCT (default 25) % of one decision budget; a search past its share rolls back to its
// deepest COMPLETED pass through the existing priced-ceiling path (SearchBudget::Overrun), so the cut bounds work WITHIN
// every frame: every world (K stays), every candidate on every world, and the idle pass are still searched. The optional
// searches (a completeness round, a re-score cell) start only while the pool can pay one decision budget each.
// INERT AT AN UNLIMITED BUDGET: the pool is never armed there (and a root arms no priced ceiling at an unlimited budget),
// and a larger budget gives every search proportionally more. Bound: the vote's own-thread priced work <= the pool plus
// one floor per search (plus each cut search's unwind).
namespace duelspeed
{
bool VotePoolOn();        // MTG_NCK_VOTE_POOL (DEFAULT OFF)
bool VotePoolFixedOn();   // MTG_NCK_VOTE_POOL_FIXED (DEFAULT OFF): fixed per-phase allotments (VotePool::Phase)
int VotePoolMult();       // MTG_NCK_VOTE_POOL_MULT (value-carrying; 0 = 4 x K)
int VotePoolFloorPct();   // MTG_NCK_VOTE_POOL_FLOOR_PCT (value-carrying; default 25)
long long VotePoolRefNs();   // MTG_DECISION_PRICED_REF_NS (the priced ceiling's reference ns per unit, default 25,000)

// > 0 while a vote search runs on this thread: the PricedNow() value at which it is cut.
inline thread_local long long t_vote_pr_end = 0;
// The priced ceiling a decision root arms (TurnSolver.cpp): its own (`own_ns`, 0 = none) capped at what the vote search in
// flight has left. Outside a vote search: `own_ns`, byte-identical.
inline long long CapPriced(long long own_ns)
{
    if (t_vote_pr_end <= 0) { return own_ns; }
    const long long left = std::max(1LL, t_vote_pr_end - PricedNow());
    return own_ns > 0 ? std::min(own_ns, left) : left;
}

struct VotePool
{
    long long total = -1;   // priced ns; < 0 = unarmed (off, or an unlimited budget)
    long long spent = 0;
    long long floor = 0;    // the least any one search may spend
    long long unit = 0;     // one decision budget, priced (the optional searches' admission)
    // FIXED MODE (MTG_NCK_VOTE_POOL_FIXED; USER 2026-12-31: the duel "does need to maintain determinism", and the human route
    // will search the K worlds in PARALLEL). The default mode's share -- what is left / the searches left -- reads the pool
    // AFTER each earlier search of the same phase, so it fixes a sequential order: run in parallel, a search's cut would
    // depend on which siblings finished first. Fixed mode sets ONE cap per PHASE, at the phase's start, from the pool left at
    // that barrier and the phase's planned search count (Phase): every search of the phase gets the same cap whatever order
    // or thread runs it. The barriers are real data dependencies (stage 2 needs every world's proposal; a round needs the
    // vote so far), so the pool left at each one is the order-independent sum of the completed phases' work. The optional
    // searches of a phase are admitted up front too (Admissible). Under a parallel route `spent` must be summed at the
    // barrier (or made atomic): Spend below is the sequential route's.
    bool fixed = false;
    long long phase_cap = 0;   // fixed mode: this phase's per-search cap (0 = no phase set: the default share)
    // `budget_units` <= 0 (unlimited) or !on: unarmed.
    static VotePool Make(bool on, long long budget_units, int k, int mult, int floor_pct, long long ref_ns, bool fixed_mode = false)
    {
        VotePool p;
        if (!on || budget_units <= 0 || ref_ns <= 0) { return p; }
        p.fixed = fixed_mode;
        const long long m = mult > 0 ? mult : 4LL * std::max(1, k);
        p.unit = SearchBudget::SatMulD(static_cast<double>(ref_ns), budget_units);
        p.total = SearchBudget::SatMulD(static_cast<double>(m), p.unit);
        p.floor = std::max(1LL, SearchBudget::SatMulD(std::max(0, floor_pct) / 100.0, p.unit));
        return p;
    }
    bool Armed() const { return total >= 0; }
    long long Remaining() const { return Armed() ? std::max(0LL, total - spent) : LLONG_MAX; }
    // The priced ceiling of the next search with `left` searches (it included) still to run. 0 = none (unarmed).
    long long Share(long long left) const
    {
        if (!Armed()) { return 0; }
        if (fixed && phase_cap > 0) { return phase_cap; }
        return std::max(floor, Remaining() / std::max(1LL, left));
    }
    // Fixed mode: a phase of `n` planned searches starts; each gets max(floor, pool left / n). Default mode: nothing.
    void Phase(long long n)
    {
        if (!Armed() || !fixed) { return; }
        phase_cap = std::max(floor, Remaining() / std::max(1LL, n));
    }
    // Fixed mode: how many optional searches of `n` decision budgets each the pool left pays for, counted at the phase's
    // start (so their admission does not depend on the order the phase runs them). Unarmed or default mode: -1 (= use CanPay).
    long long Admissible(long long n) const
    {
        if (!Armed() || !fixed) { return -1; }
        const long long c = SearchBudget::SatMulD(static_cast<double>(std::max(1LL, n)), unit);
        return c > 0 ? Remaining() / c : 0;
    }
    // An optional search (a completeness round's, a re-score) starts only while the pool can pay `n` decision budgets.
    bool CanPay(long long n) const { return !Armed() || Remaining() >= SearchBudget::SatMulD(static_cast<double>(n), unit); }
    void Spend(long long ns) { if (Armed() && ns > 0) { spent += ns; } }
};

// RAII around ONE vote search: arms its priced cut at now + share (never past an enclosing one), books its priced work
// into the pool on exit. An unarmed pool: nothing is armed or booked.
struct VoteSearchScope
{
    VotePool* pool = nullptr;
    long long prev_end = 0, p0 = 0, cap = 0;
    VoteSearchScope(VotePool& p, long long left)
    {
        if (!p.Armed()) { return; }
        pool = &p;
        prev_end = t_vote_pr_end;
        p0 = PricedNow();
        cap = p.Share(left);
        const long long end = SearchBudget::SatAdd(p0, cap);
        t_vote_pr_end = (prev_end > 0 && prev_end < end) ? prev_end : end;
    }
    long long Spent() const { return pool != nullptr ? PricedNow() - p0 : 0; }
    bool Cut() const { return pool != nullptr && Spent() >= cap; }
    ~VoteSearchScope()
    {
        if (pool == nullptr) { return; }
        const long long d = Spent();
        pool->Spend(d);
        if (d >= cap) { ++duelcost::t_vote_cut; }
        ++duelcost::t_vote_searches;
        if (d > duelcost::t_vote_max_search_ns) { duelcost::t_vote_max_search_ns = d; }
        t_vote_pr_end = prev_end;
    }
    VoteSearchScope(const VoteSearchScope&) = delete;
    VoteSearchScope& operator=(const VoteSearchScope&) = delete;
};
}  // namespace duelspeed

// duel-speed: THE LOOKAHEAD'S COMBAT WORK IN THE PRICED CURRENCY (MTG_DUEL_COMBAT_PRICED, DEFAULT OFF until its A/B and the
// USER's call; a RE-PRICE). WHY (panel D2, 2026-12-31): workctr::t_priced is a fit of GOLDFISH work kinds (plan enumeration,
// applies, payments, state keys, rollout steps); the duel's notional opponent combat -- the lookahead's attack declaration,
// the block search's staging (ctrlblock::IncomingDamage / OneOnOne, ComputeLordBonus per creature per query) and its scored
// declarations -- is in none of them. A perf profile of D__Stompy__Merfolk__00 (control, 2,049 s CPU) put 61% of the CPU in
// duel::LookaheadOpponentCombat (39% in SearchBlocks), and the vote's priced work read ~1/10 of its CPU (D2F EE vs Stompy T1:
// vote 90 s CPU, 9 s priced), so neither the vote pool nor the per-search priced ceiling (MTG_DECISION_PRICED_X) saw the
// cost they exist to bound. WHAT: each counted event (duelcost::t_cw) also adds its fixed price to workctr::t_priced:
// MTG_DUEL_COMBAT_PRICE_{LA,STAGED,DECL}_NS (value-carrying). Deterministic (constant x count; no clock is read). INERT AT AN
// UNLIMITED BUDGET: t_priced is read only by ceilings armed at a budgeted root (the priced ceiling, the vote pool), so an
// unlimited search finds the same lines. Honours workctr::t_mute (a muted recompute counts nothing). Not replayed by the plan
// caches' priced ledger (it replays the per-kind counts only): a cache hit bills less than its recompute did.
namespace duelspeed
{
bool CombatPricedOn();                  // MTG_DUEL_COMBAT_PRICED (DEFAULT OFF)
long long CombatPriceNs(int kind);      // MTG_DUEL_COMBAT_PRICE_{LA,STAGED,DECL}_NS
inline void CombatWork(int kind, long long n)
{
    if (n <= 0 || kind < 0 || kind >= duelcost::kCwKinds) { return; }
    duelcost::t_cw[kind] += n;
    if (workctr::t_mute == 0 && CombatPricedOn()) { workctr::t_priced += CombatPriceNs(kind) * n; }
}
}  // namespace duelspeed
