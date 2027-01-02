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
#include <cstdio>
#include <ctime>
#include <functional>
#include <thread>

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
// MTG_DUEL_PRTRACE (DIAGNOSTIC, LOG ONLY, default off): one "[duel-pr]" line per armed priced-ceiling decision root
// (TurnSolver.cpp, both roots) and one "[duel-prv]" line per vote-pool search (VoteSearchScope): the armed ceiling, the
// priced work the ceiling saw (raw t_priced since the arm), the monotone priced work, and the thread's CPU. Reads a clock
// for the LOG only; nothing reads it back.
bool PrTraceOn();
inline unsigned ThreadTag() { return static_cast<unsigned>(std::hash<std::thread::id>{}(std::this_thread::get_id()) % 100000u); }
inline long long ThreadCpuUs()
{
#if defined(_WIN32)
    return 0;
#else
    timespec ts{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return static_cast<long long>(ts.tv_sec) * 1000000LL + ts.tv_nsec / 1000;
#endif
}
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
long long VotePoolRefNs();   // (declared again with the vote pool below; CapPriced's window floor reads it)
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
// THE WINDOW'S OWN-TURN PRICE (idea-mburn item A, docs/design/duel-idea-mburn.md; MTG_DUEL_WINDOW_OWN_TURN_FULL, DEFAULT
// OFF; read in DuelRunner.cpp FovForecast). The window scorer plays the responder's NEXT turn (its first forecast ply, y1)
// with a forecast copy priced at the window's per-decision price `window_ms` (FovForecastMs: the model budget, or the old
// split share with MTG_DUEL_FOV_MODEL_PRICE=0), while the responder's real turn searches each decision at its play budget
// `play_ms` (SideConfig::PlayBudgetMs). The pass branch's value is "the held card, used on that turn", so on the lever
// y1 is priced at the play budget instead, in EVERY branch the window scores (pass and cast alike: common random numbers
// hold). A budget RE-PRICE: it never removes a branch or a forecast, only gives one ply more search; it is never below
// the window price (monotone), and it changes nothing when the window already searches unlimited (window_ms 0) or the
// side plays unlimited (play_ms 0: the window's price is then already the model's, which this lever does not touch).
// The extra search runs inside the leaf's priced work, so an armed window pool (MTG_DUEL_WINDOW_POOL) charges it to the
// window's budget and the per-move abandon cap still bounds it. Pure; unit-tested (test_idea_mburn.cpp).
inline int FovOwnTurnMs(bool on, int window_ms, int play_ms)
{
    if (!on || window_ms <= 0 || play_ms <= 0) { return window_ms; }
    return std::max(window_ms, play_ms);
}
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
// MTG_NCK_VOTE_POOL_W0 (DEFAULT OFF, with MTG_NCK_VOTE_POOL; a RE-PRICE): world 0's own search -- the side's K = 1 search,
// run before the vote -- draws from the vote's pool as one more search of the first phase (worlds 0..K-1, then about K
// cells: 2K searches), instead of only its own priced ceiling (MTG_DECISION_PRICED_X = 100 budgets). Panel R's worst
// decision (Cyclone T1, 348 s CPU): world 0 ~279 s of it, the whole vote 46 s. (MTG_DUEL_PRTRACE, 2026-12-31: world 0 stops at
// exactly its 225 s priced ceiling; the rest of that decision is the resolution choosers' n x K roots: MTG_DUEL_OUTCOME_POOL.) Same cut path as every vote search (the root's
// priced ceiling capped at the search's share: it rolls back to its deepest completed pass), inert at an unlimited budget
// (the pool is never armed there), deterministic (fixed mode: the phase's cap is set before world 0 runs).
bool VotePoolW0On();
// duel-speed7: MTG_NCK_VOTE_POOL_W0_SHARES (value-carrying, default 1 = world 0 is ONE search of the first phase, as before):
// world 0 counts as W searches of the first phase (the phase is planned as 2K - 1 + W searches) and its cap is W of the
// phase's per-search shares. Sizing (logs/duel/duel-speed7.md): world 0 is the side's full search (p95 ~55 s priced in
// speed5/6) against a 4.5 s share at MULT 4K; a permissive W0 needs several shares, not one. Fixed mode keeps its
// determinism (the phase cap is set before world 0 runs). Inert unless MTG_NCK_VOTE_POOL_W0 is on.
int VotePoolW0Shares();
// duel-speed6: THE K-SAMPLE CHOOSERS' POOL (MTG_DUEL_OUTCOME_POOL, DEFAULT OFF until its A/B and the USER's call; a RE-PRICE).
// WHY (MTG_DUEL_PRTRACE on panel R's worst decision, Cyclone__EE__00 T1 pre=1, 2026-12-31): the decision's 460 s priced was
// world 0 at exactly its 225 s ceiling, the vote's 7 searches (33.7 s), and SIXTEEN more decision roots of 225 s ceiling each
// after the vote: the executor's resolution choosers (AIEngine.cpp BlindChooseOutcome, MTG_DUEL_OUTCOME_K -- a scry /
// surveil / look-take disposition -- and BlindChooseDrawSpell, MTG_DUEL_CHOOSER_K) value each of n options on K = 8 joint
// samples by a full executor search (BlindValueFrom: FullSearchLineHybrid or SolveWithLookahead under a fresh
// DecisionBudget), and each of those n x K searches is an outermost decision root that arms its OWN full priced ceiling:
// ~200 s priced, 207 s CPU, for a 2-option resolution. No pool covered them (they run while the committed line executes,
// after the vote). WHAT: one fixed-mode VotePool per chooser call, MTG_DUEL_OUTCOME_POOL_MULT (0 = 4 x K, the vote's) decision
// budgets of priced work, one phase of n x K searches, each cut at max(floor, pool / (n x K)) -- the vote's cut path (the root's
// priced ceiling capped at the share: it rolls back to its deepest completed pass). Every option is still valued on every
// sample. Inert at an unlimited budget (never armed), deterministic (fixed mode: one cap set before the first search).
bool OutcomePoolOn();     // MTG_DUEL_OUTCOME_POOL (DEFAULT OFF)
int OutcomePoolMult();    // MTG_DUEL_OUTCOME_POOL_MULT (value-carrying; 0 = 4 x K)
int VotePoolMult();       // MTG_NCK_VOTE_POOL_MULT (value-carrying; 0 = 4 x K)
int VotePoolFloorPct();   // MTG_NCK_VOTE_POOL_FLOOR_PCT (value-carrying; default 25)
long long VotePoolRefNs();   // MTG_DECISION_PRICED_REF_NS (the priced ceiling's reference ns per unit, default 25,000)

// > 0 while a vote search runs on this thread: the PricedNow() value at which it is cut.
inline thread_local long long t_vote_pr_end = 0;
// > 0 while a WINDOW LEAF's ply runs on this (scratch) thread (MTG_DUEL_WINDOW_POOL, WinLeafPlyScope below): the PricedNow()
// value at which the leaf's share is spent.
inline thread_local long long t_win_pr_end = 0;
// The priced ceiling a decision root arms (TurnSolver.cpp): its own (`own_ns`, 0 = none) capped at what the vote search in
// flight has left, and at what the window leaf in flight has left -- the latter never below ONE decision budget of priced
// work (`budget_units` x the reference ns), so every forecast decision of a leaf whose share is spent still searches (its
// depth-1 pass), a re-price within the frame, never a skipped decision. Outside both: `own_ns`, byte-identical.
inline long long CapPriced(long long own_ns, long long budget_units = 0)
{
    long long r = own_ns;
    if (t_vote_pr_end > 0)
    {
        const long long left = std::max(1LL, t_vote_pr_end - PricedNow());
        r = r > 0 ? std::min(r, left) : left;
    }
    if (t_win_pr_end > 0)
    {
        const long long floor = budget_units > 0 ? SearchBudget::SatMulD(static_cast<double>(VotePoolRefNs()), budget_units) : 1;
        const long long left = std::max(std::max(1LL, floor), t_win_pr_end - PricedNow());
        r = r > 0 ? std::min(r, left) : left;
    }
    return r;
}

// MTG_DUEL_PRTRACE (DIAGNOSTIC, LOG ONLY): placed right AFTER a decision root's decisionwork::PricedScope (so it is
// destroyed first, while the root's own ceiling is still installed). Prints the armed ceiling, whether an outer ceiling was
// already armed (a NESTED root re-arming), what the ceiling saw (raw t_priced since the arm), the monotone priced work,
// the part of it banked by t_priced resets inside the root, and the thread CPU. Reads nothing back into play.
struct PrRootTrace
{
    bool on = false;
    const char* site = "";
    int turn = 0;
    long long lim = 0, outer_left = -1, p0 = 0, carry0 = 0, c0 = 0;
    PrRootTrace(const decisionwork::PricedScope& sc, const char* s, int t)
    {
        if (!sc.armed || !duelcost::PrTraceOn()) { return; }
        on = true; site = s; turn = t; lim = decisionwork::t_pr_limit;
        if (sc.prev_limit > 0) { outer_left = sc.prev_limit - (workctr::t_priced - sc.prev_start); }
        p0 = PricedNow(); carry0 = t_priced_carry; c0 = duelcost::ThreadCpuUs();
    }
    ~PrRootTrace()
    {
        if (!on) { return; }
        std::fprintf(stderr, "[duel-pr] tid=%u site=%s T%d limit_ms=%lld nested=%d outer_left_ms=%lld seen_ms=%lld spent_ms=%lld "
                     "reset_banked_ms=%lld cpu_ms=%lld vote=%d\n", duelcost::ThreadTag(), site, turn, lim / 1000000, outer_left >= 0 ? 1 : 0,
                     outer_left / 1000000, (workctr::t_priced - decisionwork::t_pr_start) / 1000000,
                     (PricedNow() - p0) / 1000000, (t_priced_carry - carry0) / 1000000,
                     (duelcost::ThreadCpuUs() - c0) / 1000, t_vote_pr_end > 0 ? 1 : 0);
    }
    PrRootTrace(const PrRootTrace&) = delete;
    PrRootTrace& operator=(const PrRootTrace&) = delete;
};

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

// "[budget-bind]" (LOG ONLY, printed whenever an ARMED pool binds; USER 2026-12-31: when a pool/ceiling binds, the run
// should say so, and those cases are candidates for a prune). Same shape as the [budget-bind] line of the budget-bind
// branch: side, turn, what bound, plus the share and the priced work. The context below is set by the site that arms the
// pool (AIEngine.cpp TakeTurn for the vote, DuelRunner.cpp for the window); it reads nothing back into play.
inline thread_local int t_bind_side = -1, t_bind_turn = 0;
inline thread_local const char* t_bind_job = "-";
inline thread_local const char* t_bind_what = "vote_search";
inline void BudgetBindLine(int side, int turn, const char* what, const char* job, long long cap_ns, long long spent_ns)
{
    std::fprintf(stderr, "[budget-bind] side=%c turn=%d what=%s job=%s cap_ms=%lld spent_ms=%lld\n",
                 side == 0 ? 'A' : side == 1 ? 'B' : '?', turn, what, job != nullptr ? job : "-", cap_ns / 1000000, spent_ns / 1000000);
}
// Scoped set of the bind context (restores the previous one: a vote inside a window's forecast keeps its own).
struct BindCtxScope
{
    int ps, pt; const char* pj; const char* pw;
    BindCtxScope(int side, int turn, const char* job, const char* what)
        : ps(t_bind_side), pt(t_bind_turn), pj(t_bind_job), pw(t_bind_what)
    { t_bind_side = side; t_bind_turn = turn; t_bind_job = job != nullptr ? job : "-"; t_bind_what = what; }
    ~BindCtxScope() { t_bind_side = ps; t_bind_turn = pt; t_bind_job = pj; t_bind_what = pw; }
    BindCtxScope(const BindCtxScope&) = delete;
    BindCtxScope& operator=(const BindCtxScope&) = delete;
};

// RAII around ONE vote search: arms its priced cut at now + share (never past an enclosing one), books its priced work
// into the pool on exit. An unarmed pool: nothing is armed or booked.
struct VoteSearchScope
{
    VotePool* pool = nullptr;
    long long prev_end = 0, p0 = 0, cap = 0, c0 = 0;
    // `weight` (duel-speed7, MTG_NCK_VOTE_POOL_W0_SHARES): this search's cap is `weight` shares (1 = one share, as before).
    VoteSearchScope(VotePool& p, long long left, long long weight = 1)
    {
        if (!p.Armed()) { return; }
        pool = &p;
        prev_end = t_vote_pr_end;
        p0 = PricedNow();
        if (duelcost::PrTraceOn()) { c0 = duelcost::ThreadCpuUs(); }   // LOG ONLY
        cap = weight > 1 ? SearchBudget::SatMulD(static_cast<double>(weight), p.Share(left)) : p.Share(left);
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
        if (d >= cap) { ++duelcost::t_vote_cut; BudgetBindLine(t_bind_side, t_bind_turn, t_bind_what, t_bind_job, cap, d); }
        ++duelcost::t_vote_searches;
        if (d > duelcost::t_vote_max_search_ns) { duelcost::t_vote_max_search_ns = d; }
        if (duelcost::PrTraceOn())   // LOG ONLY
        {
            std::fprintf(stderr, "[duel-prv] tid=%u cap_ms=%lld spent_ms=%lld cpu_ms=%lld cut=%d\n", duelcost::ThreadTag(), cap / 1000000, d / 1000000,
                         (duelcost::ThreadCpuUs() - c0) / 1000, d >= cap ? 1 : 0);
        }
        t_vote_pr_end = prev_end;
    }
    VoteSearchScope(const VoteSearchScope&) = delete;
    VoteSearchScope& operator=(const VoteSearchScope&) = delete;
};

// MTG_DUEL_OUTCOME_POOL: the chooser call's pool in force on this thread (null = none); BlindValueFrom opens a
// VoteSearchScope on it around each option x sample search.
inline thread_local VotePool* t_outcome_pool = nullptr;
struct OutcomePoolScope
{
    VotePool pool;
    VotePool* prev = nullptr;
    bool on = false;
    // `budget_units` <= 0 (unlimited): unarmed. `searches` = n options x K samples (the chooser's one phase).
    OutcomePoolScope(long long budget_units, int k, long long searches)
    {
        if (!OutcomePoolOn() || k <= 1 || budget_units <= 0) { return; }
        pool = VotePool::Make(true, budget_units, k, OutcomePoolMult(), VotePoolFloorPct(), VotePoolRefNs(), /*fixed=*/true);
        if (!pool.Armed()) { return; }
        pool.Phase(std::max(1LL, searches));
        prev = t_outcome_pool; t_outcome_pool = &pool; on = true;
    }
    ~OutcomePoolScope() { if (on) { t_outcome_pool = prev; } }
    OutcomePoolScope(const OutcomePoolScope&) = delete;
    OutcomePoolScope& operator=(const OutcomePoolScope&) = delete;
};

// duel-speed5: THE PER-WINDOW PRICED POOL (MTG_DUEL_WINDOW_POOL, DEFAULT OFF until its A/B and the USER's call; a RE-PRICE).
// USER 2026-12-31: "The duel running needs to be fast enough for a Human to play against at minimum."
// WHY (docs/design/duel-speed.md, panel E1): a response window (end step, after a cast, a Force of Vigor window, ...) scores
// every candidate leaf by a forecast game (DuelRunner.cpp FovForecast: fov_turns plies of searched play on scratch
// threads). FovForecastMs prices each forecast DECISION at a share of the window's budget, but each of those decisions is a
// fresh decision root with its own priced ceiling (X = 100 of its budgets), and nothing sums across the window: one
// end-step window of Merfolk with a menu of one option plus pass scored 16 leaves at ~11 s each, 182 s. No decision pool
// covers windows: they run on the active side's turn, outside its decisions.
// WHAT: one allowance per window, MTG_DUEL_WINDOW_POOL_MULT (default 32: a vote pool's 4 x K at K = 8) of the window's
// budget (the responder's PlayBudgetMs) in priced work, armed at the window's start (WinPoolScope, DuelRunner.cpp) and
// shared by its leaves: each leaf may spend a fixed fair share, the pool / (the candidate bound fc_n x the determinisations
// fov_k), never more than the pool has left and never less than the floor (MTG_NCK_VOTE_POOL_FLOOR_PCT of one window
// budget). A leaf's forecast plies run on scratch
// threads, one ply at a time (PooledThread::Run joins), so the leaf's priced work is the sum of its plies' (each measured on
// the thread that ran it, WinLeafPlyScope); every forecast decision root of a ply caps its priced ceiling at what the leaf
// has left, never below one decision budget of its own (CapPriced), so a leaf past its share still plays every decision of
// every ply (each searches its first pass). Every candidate is still scored. INERT AT AN UNLIMITED BUDGET: the pool is
// never armed when the responder's budget is unlimited. Deterministic: the leaves of a window are scored in a fixed order
// on the sequential route, and each share reads only the priced work (integer counts x prices) of the leaves before it.
// The parallel route (leaves scored on several threads) would need fixed per-phase shares, as MTG_NCK_VOTE_POOL_FIXED.
bool WinPoolOn();         // MTG_DUEL_WINDOW_POOL (DEFAULT OFF)
int WinPoolMult();        // MTG_DUEL_WINDOW_POOL_MULT (value-carrying; default 32 window budgets)
// One leaf's share and spend (priced ns). `left` < 0: no pool armed (every ply scope is a no-op).
struct WinLeaf
{
    long long left = -1;
    long long cap = 0;
    long long spent = 0;
};
// RAII on the SCRATCH thread around one ply of a leaf: arms t_win_pr_end at now + what the leaf has left, and debits the
// ply's priced work from the leaf on exit. A null or unarmed leaf: nothing.
struct WinLeafPlyScope
{
    WinLeaf* leaf = nullptr;
    long long p0 = 0, prev_end = 0;
    explicit WinLeafPlyScope(WinLeaf* l)
    {
        if (l == nullptr || l->left < 0) { return; }
        leaf = l;
        prev_end = t_win_pr_end;
        p0 = PricedNow();
        t_win_pr_end = SearchBudget::SatAdd(p0, std::max(1LL, l->left));
    }
    ~WinLeafPlyScope()
    {
        if (leaf == nullptr) { return; }
        const long long d = std::max(0LL, PricedNow() - p0);
        leaf->spent += d;
        leaf->left = std::max(0LL, leaf->left - d);
        t_win_pr_end = prev_end;
    }
    WinLeafPlyScope(const WinLeafPlyScope&) = delete;
    WinLeafPlyScope& operator=(const WinLeafPlyScope&) = delete;
};
}  // namespace duelspeed

namespace duelcost
{
// MTG_DUEL_WINDOW_POOL on this thread (the responder's window context, LOG ONLY): windows armed, their allowance and what
// their leaves booked (priced ns), leaves scored under a pool, leaves that spent their whole share.
inline thread_local long long t_win_pools = 0, t_win_pool_ns = 0, t_win_spent_ns = 0, t_win_leaves = 0, t_win_cut = 0;
}  // namespace duelcost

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
