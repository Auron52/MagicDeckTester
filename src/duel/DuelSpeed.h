#pragma once
// duel-speed (2026-12-31): the budget-faithful duel levers and the per-decision cost instrumentation. A header of its
// own, included only by the translation units that use it (AIEngine.cpp, TurnSolver.cpp, DuelChannel.cpp,
// DuelLandForecast.cpp, DuelRunner.cpp), so adding a lever does not rebuild the tree. The levers are env-only for now
// (no heurarm slot): a pooled per-job A/B of them needs slots added when they are integrated.
// USER 2026-12-31: "One thing that we absolutely need to deal with is those super slow games. The duel running needs to
// be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."
#include "../ai/SearchBudget.h"
#include <atomic>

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
bool TraceOn();   // MTG_DUEL_DCOST
}  // namespace duelcost

// duel-speed P6 (MTG_NCK_RESCORE_BASE_CEIL, DEFAULT OFF; AIEngine.cpp's deciding-cell re-score): while a re-score search
// runs on this thread, the PROPORTIONAL overrun ceiling (TurnSolver.cpp kOverrunBudgetMult x ...) is a multiple of the
// BASE decision budget instead of the re-score's own 4x budget. 0 (everywhere else) = the budget's own limit,
// byte-identical. The re-score never runs at an unlimited budget, so this is inert there.
namespace duelspeed
{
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
