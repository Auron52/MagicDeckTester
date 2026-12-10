#pragma once
// THE MANA-SOLVER SPIKE'S SHADOWS AND SITE TIMERS (H2, H3, H5 of docs/design/unified-mana-payment-solver.md §9.1).
//
//   H2  ORACLE SHADOW (MTG_MANA_SHADOW=<solver> with MTG_MANA_ORACLE on): every plan the oracle audits -- each menu
//       plan and each gate-rejected plan it realises under observe -- is also handed to the selected solver, on a
//       copy. One `[mana-shadow] {json}` stderr line per plan: the engine's verdict (on the menu? does its apply drop
//       an action?), the oracle's (its classes; a clean realisation in the plan's own order, with its script), the
//       solver's (kind, ns, leaves, extra-search uses, UNMODELED reason) and the H4 check of its certificate.
//   H3  SITE SHADOW (MTG_MANA_SHADOW=<solver> with the oracle OFF): every Nth call (MTG_MANA_SHADOW_SAMPLE, default
//       64, per site and thread) of each of today's payability / payment sites builds the equivalent LineQuery and
//       runs the solver on it. One `[mana-shadow] {json}` line per sampled call: the site's own answer and time,
//       the solver's answer and time, and whether they agree.
//   H5  SITE CPU TIMERS (MTG_PAY_SITE_STATS=1): thread-CPU time and call counts per site, attributed to the
//       OUTERMOST site active (sites nest: a payment inside a walk inside the gate counts once, to the gate), and
//       the game's own thread-CPU time. One `[pay-site] ...` line per game (BatchRunner calls GameBegin / GameEnd).
//
// NOTHING HERE CHANGES PLAY. Every flag is off by default. A shadow works on copies inside
// TurnSolver::ObserverIsolationScope (the game's caches, decision epoch and work counters come back as they were),
// and the shadow is never re-entered: a site reached from inside a shadow (the solver's own applies) is not sampled.
// Play digests with the shadow on and off must match (the self-test in scripts/mana_shadow.py checks them).
#include "LineQuery.h"

#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace manasolve
{
namespace shadow
{

enum class Site : std::uint8_t
{
    Gate,       // EnumeratePlansCore's per-subset mana gate chain (flat pool .. colour-exact), the search menu
    Consider,   // Solve::consider's twin chain (the d0 / horizon playout's pick)
    Spwf,       // SubsetPayableWithFilters
    Sps,        // SubsetPayableSequential
    Ops,        // TurnSolver::OrderPaysSequentially
    Apco,       // ApplyPayableCastOrder (the order decider)
    Tfcs,       // the outermost TapForCostShared (one payment)
    kCount
};
const char* SiteName(Site s);

// Re-entrancy: true while a shadow (or a certificate check it runs) is on this thread's stack.
bool InShadow();

// ---- H2 ---------------------------------------------------------------------------------------------
// The oracle shadow is on: a solver is selected (and exists) and no shadow is running on this thread.
bool OracleShadowOn();
// One audited plan. `engine_full`: 1 = the engine's apply realised every action, 0 = it dropped one, -1 = not known
// (a gate-rejected plan: the shadow applies it itself).
void OraclePlan(const GameState& root, bool pre, const TurnSolver::Plan& plan, bool on_menu, int engine_full,
                const manaoracle::ShadowPlanInfo& info);

// ---- H3 ---------------------------------------------------------------------------------------------
// Sample this call? (A solver is selected, the oracle is off, no shadow is running, and this is the site's Nth call.)
bool SiteSample(Site s);
// A sampled call of a subset site. `acts` / `sel`: the site's candidates and the selected subset, IN THE ORDER the
// site treats as given (the line's anchor). `engine_payable` / `engine_order` (indices into `acts`; Apco only):
// the site's own answer; `engine_ns` its wall time (0 = not timed). `recompute` (optional) re-asks the site on
// copies: what the null prototype answers (nullptr = it answers the recorded verdict -- the gate chains, which are
// inline code with no entry point to re-ask).
using Recompute = std::function<bool(std::vector<int>* order_in_acts)>;
void SiteRun(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
             OrderPolicy policy, bool engine_payable, const std::vector<int>* engine_order, long long engine_ns,
             const Recompute& recompute);
// (R4/R5 addition) WHAT A SITE'S ANSWER MEANS, so the engine verdict a solver is compared with is the one the engine
// actually reaches for the line. Three sites answer "payable" with something that is not a payment:
//   * the gate chains (Gate, Consider) ADMIT on bounds (a flat pool with a same-subset rock's float credited, the
//     colour models): an admitted subset is realised by the APPLY that scores it, which may drop a cast;
//   * Consider DEFERS its land-Aura payer and filter-board rescue (MTG_SOLVE_AURA_PAYER_DEFER / _RESCUE_DEFER) to the
//     subsets that would become the new best, so its admit there is PROVISIONAL;
//   * Apco is an order decider: it always returns an order, payable or not.
// And Solve::consider judges an UNDECIDED plan, whose apply plays the greedy pre-combat land drop first, on the board
// BEFORE that drop (R4): the line it admits is "drop + subset".
struct AdmitCheck
{
    // The engine's verdict on an admit is the engine's own apply of the line (TurnSolver::ApplyPlan on a copy, the
    // engine's payments; Apco: in the order it chose): payable iff no action is dropped. A reject stays final.
    bool apply = false;
    // The line is applied with its plan land drop first: the query is built on TurnSolver::BoardWithPlanLandDrop
    // (an undecided plan's greedy drop) -- what the prototype is asked to pay is the line the engine plays.
    bool plan_land = false;
    // The site's admit is provisional: the deferred check the engine asks before it keeps the subset (true = passes).
    // Asked here, on the shadow's isolated caches; an admit it refuses is an engine refusal.
    std::function<bool()> deferred;
};
void SiteRun(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
             OrderPolicy policy, bool engine_payable, const std::vector<int>* engine_order, long long engine_ns,
             const Recompute& recompute, const AdmitCheck& admit);
// A sampled outermost payment (Tfcs): the bill, and the payer's own answer. The query has one step and no plan.
void SitePayment(const GameState& st, const ManaCost& cost, bool for_creature, bool engine_ok, long long engine_ns,
                 const std::function<bool()>& recompute);

// ---- H5 ---------------------------------------------------------------------------------------------
bool SiteStatsOn();   // MTG_PAY_SITE_STATS (default OFF)
long long ThreadCpuNs();
// RAII: times one call of a site (inert unless SiteStatsOn()).
class SiteTimer
{
public:
    explicit SiteTimer(Site s);
    ~SiteTimer();
    SiteTimer(const SiteTimer&) = delete;
    SiteTimer& operator=(const SiteTimer&) = delete;
private:
    int       m_site = -1;   // -1 = inert
    bool      m_outer = false;
    long long m_t0 = 0;
};
// BatchRunner, around each game: reset this thread's per-game counters, and print the game's `[pay-site]` line.
void GameBegin();
void GameEnd(const char* job, int gi, unsigned long long seed);

}  // namespace shadow
}  // namespace manasolve

// ---- the site wrappers' shared shape (H3 + H5) --------------------------------------------------------
namespace manasolve
{
namespace shadow
{
// A boolean subset site: time it (H5), and on a sampled call (H3) time the real call and shadow it. `body` is the
// site's own call (its answer is returned unchanged); `recompute` re-asks it for the null prototype, on the shadow's
// isolated caches, and must not write anything the caller reads.
template <class Body, class Again>
bool SubsetSite(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
                OrderPolicy policy, Body&& body, Again&& recompute)
{
    SiteTimer timer(s);
    if (!SiteSample(s)) { return body(); }
    const auto t0 = std::chrono::steady_clock::now();
    const bool r = body();
    const long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count();
    SiteRun(s, st, acts, sel, policy, r, nullptr, ns, [&](std::vector<int>*) { return recompute(); });
    return r;
}
// An inline gate chain's verdict (Gate / Consider): recorded, never re-asked. An admit is checked by the engine's own
// apply (AdmitCheck::apply), so the verdict the null prototype returns is the engine's final one.
inline void SiteVerdict(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
                        bool payable)
{
    if (SiteSample(s))
    {
        AdmitCheck a;
        a.apply = true;
        SiteRun(s, st, acts, sel, OrderPolicy::NearestPayable, payable, nullptr, 0, Recompute(), a);
    }
}
// (R4/R5 addition) ...with the site's AdmitCheck (Consider: the plan land drop and the deferred payer check).
inline void SiteVerdict(Site s, const GameState& st, const std::vector<Action>& acts, const std::vector<int>& sel,
                        bool payable, const AdmitCheck& admit)
{
    if (SiteSample(s)) { SiteRun(s, st, acts, sel, OrderPolicy::NearestPayable, payable, nullptr, 0, Recompute(), admit); }
}
}  // namespace shadow
}  // namespace manasolve
