#pragma once
#include <algorithm>
#include "GameWorkMeter.h"

// FCOST R2 (logs/duel/forecast-cost.md R2; MTG_FCAST_TURN_POOL, DEFAULT OFF until its A/B and the USER's call): ONE UNIT
// POOL PER FORECAST TURN.
//
// WHY. A duel side's development forecast of the other side (duel/DuelRunner.cpp PlayForecast) plays that side's next
// turns with its engine at its MODEL budget, and every decision inside a forecast turn -- the executor's main-phase
// entries and every breakpoint re-solve after a mid-turn draw (Enchantress's Presence, cantrips, cycling) -- takes a FRESH
// AIEngine::DecisionBudget(). So a forecast turn's total has no bound but the number of its decisions: in the r1 trace 75%
// of Enchanted Evening's forecast units sat in turns that spent more than one decision budget, 46% in turns over 3x.
//
// WHAT. While PlayForecast plays a turn with the lever on, the decisions of that turn share a pool of
// MTG_FCAST_TURN_POOL_MULT (default 3) x the model's decision budget: a decision's budget is its usual one, capped at what
// the turn has left (never below 1 unit), where "spent" is the forecast game's own unit meter (gamework::Used(), which
// every SearchBudget::Consume feeds) since the turn began. The first decision of a turn gets its full budget as before.
// The cap bounds work WITHIN each turn of the forecast (CLAUDE.md: "a cut should bound work within each frame"); every
// turn starts a fresh pool.
//
// A RE-PRICE, INERT AT AN UNLIMITED BUDGET. PlayForecast arms the pool only when the model's decision budget is finite,
// and CapUnits() leaves an unlimited (or unarmed) budget untouched: at --budget-ms 0 every decision keeps its unlimited
// budget and nothing the search can find changes. Below that the pool is monotone in the budget (a larger model budget
// is a larger pool), and a binding pool behaves exactly like any other binding finite budget (the search's own anytime /
// turn-complete admission; no option is removed and nothing is picked greedily because the pool ran low).
//
// Thread-local: a forecast game runs on one scratch thread (its decisions included), and the scope saves / restores, so
// nothing leaks into the next job the pooled thread runs.
namespace fcastpool
{
inline thread_local long long t_limit = 0;   // the turn's pool in units; 0 = not armed
inline thread_local long long t_base  = 0;   // gamework::Used() when the turn began

// A decision budget's limit under the pool: `limit` (<= 0 = unlimited) when the pool is not armed or the budget is
// unlimited, else min(limit, what the turn has left), floored at 1 unit (a SearchBudget of 0 units would read as
// UNLIMITED, the opposite of a spent pool).
inline long long CapUnits(long long limit)
{
    if (t_limit <= 0 || limit <= 0) { return limit; }
    const long long left = t_limit - (gamework::Used() - t_base);
    return std::max(1LL, std::min(limit, left));
}

// Arms the pool for one forecast turn (pool_units <= 0: leaves it unarmed), restoring the enclosing state on exit.
struct TurnScope
{
    long long saved_limit;
    long long saved_base;
    explicit TurnScope(long long pool_units) : saved_limit(t_limit), saved_base(t_base)
    {
        t_limit = pool_units > 0 ? pool_units : 0;
        t_base  = gamework::Used();
    }
    ~TurnScope() { t_limit = saved_limit; t_base = saved_base; }
    TurnScope(const TurnScope&) = delete;
    TurnScope& operator=(const TurnScope&) = delete;
};
}  // namespace fcastpool
