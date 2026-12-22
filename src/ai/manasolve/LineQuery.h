#pragma once
// THE MANA-SOLVER SPIKE'S QUERY INTERFACE (H1 of docs/design/unified-mana-payment-solver.md §9.1).
//
// One question, asked the same way by every harness site and answered by every prototype: "can this
// LINE -- these steps, in this order (or the nearest payable order), on this board, leaving this reserve
// and these keeps -- be paid, and how?" A prototype (A: the resource-time solver, D: the engine-replay
// line search, the H6 null prototype that wraps today's engine) implements IPaySolver; the harness picks
// one by name (MTG_MANA_SHADOW=<name>) and runs it beside the engine, on copies, to compare.
//
// NOTHING HERE CHANGES PLAY. No engine path reads a Verdict. A solver receives a const board and must
// copy it before mutating anything (D's replay applies on its own copy); the registry is off unless
// MTG_MANA_SHADOW names a solver. Play digests with the shadow on and off must be identical (§9).
//
// THE TWO VIEWS OF A LINE, so both prototype families can implement the interface unchanged:
//   * `steps` -- the plan flattened into ordered steps, each carrying its action (a copy, every per-action
//     pin) and the mana-relevant pins pulled out (Pins). This is what a MODEL (prototype A) reads.
//   * `plan`  -- the source plan itself, every plan-level pin intact (land position, fetch target, tap
//     mode, breakpoint continuation, ...). This is what a REPLAY (prototype D, the null prototype) feeds
//     back to TurnSolver::ApplyPlan. A replay never needs to rebuild a plan from steps.
//
// And the two views of a CERTIFICATE (the payment a "Payable" verdict comes with), for the same reason:
//   * `per_step` -- the taps per realised step, as viewer pre-tap tokens (TurnSolver::PreTap), what a
//     model naturally produces;
//   * `script`   -- the oracle's native payment script (manaoracle::PayOption, one per OUTERMOST payment in
//     apply order), what a replay naturally produces. The H4 checker serves `script` verbatim when it is
//     non-empty and otherwise derives one from `per_step`.
#include "../ManaOracle.h"    // manaoracle::PayOption (the engine-native certificate form)
#include "../SearchBudget.h"
#include "../TurnSolver.h"    // TurnSolver::Plan / PreTap, Action
#include "../../core/Card.h"  // ManaCost, Color
#include "../../core/GameState.h"
#include "../../core/ManaPool.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace manasolve
{

// ---- THE LINE ---------------------------------------------------------------------------------------

enum class StepKind : std::uint8_t
{
    Land,        // the plan's land drop (Plan::land_to_play) or an explicit Action::Kind::PlayLand
    Cast,        // a spell cast: CastFromHand (incl. sacrifice-land casts), CastFromGraveyard, an Aether Vial put
    Activation,  // a hand / board / graveyard ability (cycling, trailing activations, Eternalize, Unearth, ...)
    ManaAction,  // a declared mana action: SacForMana (Lotus Bloom, Generator Servant), BankManaTap
    Special,     // anything else the plan declares (Suspend, Land's Edge discard, ComboRoute, ...)
};

enum class AltCost : std::uint8_t
{
    None, Generic /* Action::alt_cost */, Evoke, Emerge, Bestow, Adventure, Awaken, FaceDown, FreeCast,
};

// The mana-relevant pins of one step, pulled out of its Action (and, for the land step, out of the Plan) so a
// model does not have to know which Action field means what for which kind. The step's `action` copy still
// carries every pin, including the ones not repeated here.
struct Pins
{
    ManaCost cost;                 // Action::cost: the enumeration's effective cost (X, kicker, Phyrexian life already folded in)
    int  x              = 0;       // the X value, when the cast's printed cost has {X} (Action::chosen_x); 0 otherwise
    int  etb_choice     = 0;       // Action::chosen_x as an ETB-choice pin (EtbChoiceCandidates: colour+1, or a mode); 0 = none
    int  chosen_colour  = -1;      // Color-as-int the plan pinned: a Utopia Sprawl / Gauntlet ETB colour, or a SacForMana's
                                   // chosen float colour (Action::chosen_float_color). -1 = not pinned
    int  aura_host      = 0;       // Action::enchant_target: the host's Card::m_number (a land for a land Aura); 0 = none
    bool kicked         = false;
    int  kick_count     = 0;       // multikicker / squad repeats
    AltCost alt         = AltCost::None;
    int  phyrexian_life = 0;       // life paid for Phyrexian pips (already stripped from `cost`)
    int  twobrid_colored = 0;      // {2/B} pips paid with the colour
    int  convoke_green  = 0;       // creatures tapped for convoke (the convoke tap set is decided by the apply)
    int  convoke_other  = 0;
    int  splice_count   = 0;
    int  replicate_count = -1;
    int  activations    = 1;       // ActivateBlink / ActivateUntap repeat count (Action::chosen_x); 1 elsewhere
    int  source_id      = 0;       // Action::sac_source_id: the activated permanent / SacForMana source / outlet
    int  victim_id      = 0;       // Action::sac_victim_id: the sacrificed or targeted creature
    bool sacrifice_land = false;   // additional cost: sacrifice a land (Shard Volley)
    // Land step only (from the Plan):
    std::string land_name;
    std::string land_face;         // MDFC face ("" / "front" / "back")
    std::string fetch_target;
    bool land_from_top  = false;
    int  land_slot      = 0;       // Plan::land_slot (0 first, -1 after the casts, k >= 1 after the k-th watcher, <= -2 Karoo)
    int  bounce_choice  = -1;      // Plan::bounce_choice (a Karoo's returned land)
    int  rad_mode       = -1;      // chosen optional entry mode, from Plan or an explicit PlayLand action
    bool karoo          = false;   // etb_bounce_land
};

struct Step
{
    StepKind kind         = StepKind::Special;
    int      action_index = -1;    // index into plan->actions; -1 = the plan's land drop (no Action)
    Action   action;               // a copy (for the land step, a synthesised PlayLand action)
    const CardDefinition* def = nullptr;   // the card the step casts / activates / plays (nullptr if unknown)
    Pins     pins;
    // The step's place in the ANCHOR order is approximate (see LineQueryFromPlan): a positioned land whose
    // watcher count could not be placed, or a cast the apply orders by a rule the builder does not reproduce.
    bool     anchor_approx = false;
};

enum class OrderPolicy : std::uint8_t
{
    Fixed,            // is the steps' order, exactly, payable?
    NearestPayable,   // the anchor (steps' order) if it pays, else the nearest payable order (today's decider contract)
};

struct ReserveDemand
{
    ManaCost    cost;              // what must still be payable after the line (a main-2 payload, a provider hold)
    bool        for_creature = false;
    std::string why;               // attribution for the report
    // A response window after a phase/turn boundary cannot spend mana floated
    // by this line. The current resource-time model has no pool-reset event,
    // so such a query is explicitly unmodeled until it can certify that hold.
    bool        after_pool_reset = false;
};
struct Reserve
{
    std::vector<ReserveDemand> demands;
    bool Empty() const { return demands.empty(); }
};

struct LineQuery
{
    const GameState* board = nullptr;  // NOT owned and NEVER mutated: a solver copies before it applies anything
    int   controller = 0;
    Phase phase      = Phase::PreCombatMain;
    bool  pre_combat = true;           // the ApplyPlan argument (phase == PreCombatMain)
    std::vector<Step> steps;           // the ANCHOR order (NearestPayable's anchor)
    OrderPolicy order = OrderPolicy::NearestPayable;
    Reserve reserve;                   // main-2 payload, provider holds
    std::vector<int> keep_untapped;    // hard keeps (Card::m_number): declared attackers, {T}-ability sources
    // Study-only soft value of leaving a board source untapped. Costs are per
    // unit, keyed by Card::m_number, and must stay below the energy tier.
    std::vector<std::pair<int, int>> source_prices;
    // Study-only: a land Aura's host is temporarily marked tapped during the
    // first bill and reopens before the next cast. This source may first tap
    // after step 0, not while paying step 0.
    int source_ready_after_first = 0;
    SearchBudget* budget = nullptr;    // nullptr = unlimited; a solver charges units per choice leaf / backtrack
    // The source plan, every plan-level pin intact (null for a hand-built query). Shared, so copying a query
    // for a second prototype is cheap.
    std::shared_ptr<const TurnSolver::Plan> plan;
    // The plan carries a breakpoint continuation (bp_choice / breakpoint_actions): casts the steps do NOT list
    // (cards drawn mid-line). A model may answer Unmodeled; a replay simply replays the plan.
    bool  has_continuation = false;
    std::string site;                  // the harness site that asked (attribution only)
    // AUGMENT (MTG_MANA_SOLVER_AUGMENT, in play): today's checks refused this line; is it payable after all? The
    // direct route first (one flow per order, every choice at its first value, the plan's order then the engine
    // rule's reorders), the choice DFS only as the extension (`augment_ext`). Never an order search.
    bool  augment = false;
    bool  augment_ext = true;
    bool  want_fail_step = true;       // Unpayable: locate the first unreachable step (reporting; play skips it)
    bool  want_cert = true;            // Payable: build the certificate (augment in play skips it outside the audit)
    // (H3 addition) At a SITE shadow: the engine's answer, recomputed on copies -- true = payable, and for an order
    // site the order it chose (indices into `steps`) in *order. This is what the H6 null prototype ("engine")
    // returns, so its 100% agreement checks the harness's plumbing. Empty outside a site shadow; a prototype ignores it.
    // It is the engine's FINAL verdict on the line (Shadow.h, AdmitCheck): an admit at the gate / consider / apco sites
    // counts only when the deferred checks pass and the engine's own apply realises every action.
    std::function<bool(std::vector<int>* order)> engine_site;
};

// ---- THE ANSWER -------------------------------------------------------------------------------------

// One tap of a certificate: which permanent, which face / combo / land-Aura colours, a sacrifice crack, a
// sacrifice-fodder eat, a feed colour -- exactly the viewer's pre-tap token, which the engine's scripted
// route (ApplyHumanPreTap / manaoracle::PerformPayTaps) already executes.
struct Tap
{
    TurnSolver::PreTap tap;
    bool creature_route = false;   // through the restricted creature-only route (manaoracle::OracleCreatureTap)
    int  units          = 1;       // units the solver modelled this tap yielding (informational; the checker verifies)
};

// The payment of one realised step.
struct StepPayment
{
    std::vector<Tap> taps;         // in order, made before the step's own payment
    ManaPool stash;                // floating units set aside during this payment (kept for a later step / the reserve)
    int      stash_haste = 0;      // ...of which haste-tagged {C}
    int      life        = 0;      // modelled life paid (pain, Phyrexian) -- informational
    int      energy      = 0;      // modelled energy spent -- informational
    // (H4 addition) How many OUTERMOST payments the engine makes for this step: -1 = the checker's rule
    // (Certificate.h, ScriptFromSteps: 0 for a land / mana action / special step, 1 for a cast with a cost,
    // `activations` for an activation with a cost). The taps and stash go on the first; the rest pay from the float.
    int      payments    = -1;
};

struct Certificate
{
    std::vector<int>         order;     // the realised order: indices into LineQuery::steps, each exactly once
    std::vector<StepPayment> per_step;  // parallel to `order` (may be empty when `script` is filled)
    ManaPool                 floats_after;   // units the solver expects floating at the end (the reserve's share)
    // OPTIONAL engine-native form: the outermost payments in apply order, as the oracle's hook serves them.
    // Non-empty = the H4 checker serves it verbatim and ignores per_step.
    std::vector<manaoracle::PayOption> script;
    bool Empty() const { return order.empty() && per_step.empty() && script.empty(); }
};

// The lexicographic payment objective (§6.4), as the solver evaluated its chosen payment. Informational in the
// spike (compared against today's payer); lower is better on every axis.
struct Objective
{
    int one_shots      = 0;   // Treasures, sacrifice bodies, Lotus Bloom, storage / depletion counters spent
    int attackers      = 0;   // creatures that could attack, tapped
    int life           = 0;
    int energy         = 0;
    int haste_c_wasted = 0;   // haste-tagged {C} spent on a non-creature
    long long provider_rank = 0;   // the provider's value of the sources tapped (ManaSourceRank / HoldValue)
};

// One EXTRA-SEARCH site's use in one query (USER 2026-12-10, §11 Q2: "we want to keep this to a minimum ...
// Most cases we want to be solved without any extra search"). Extra search is anything beyond the base solve:
// a choice-point enumeration around the flow (A), a backtrack over payment options or orders (D). A prototype
// fills one entry per site it entered; the H7 report sums them per site for the USER's review (§9.3 item 7).
struct ChoiceUse
{
    std::string kind;          // the site / choice-point kind ("aura-window", "filter-mode", "minpay-backtrack", ...)
    int         fires  = 0;    // how many times the site branched in this query
    long long   leaves = 0;    // leaves it visited
    long long   ns     = 0;    // time spent inside it (for its cost share)
};

struct Stats
{
    long long ns          = 0;  // wall time of the Solve call (filled by SolveChecked)
    long long leaves      = 0;  // total leaves / complete candidate payments examined
    int       choice_points = 0;// choice points branched on
    long long units       = 0;  // budget units charged
    bool      memo_hit    = false;
    // Which route answered (ResourceSolver): 0 none; 1 the order-free bound refused; 2 the plan's order, direct;
    // 3 an engine-rule reorder, direct; 4 the choice DFS (augment's extension / mode 1's search); 5 refused after
    // every route; 6 the diagnostic order search (MTG_RESOURCE_ORDER_SEARCH) paid.
    int       route       = 0;
    long long ext_ns      = 0;  // time spent in augment's extension
    std::vector<ChoiceUse> uses;
};

struct Verdict
{
    // Payable: `cert` pays every step (in cert.order). Unpayable: proven -- no payment within the modelled
    // scope pays the line. Unmodeled: the line holds something the solver does not model (`unmodeled_reason`);
    // never "refuse". Capped: the budget ran out before an answer (priced, never a lossy cap: at budget == nullptr
    // a solver must not return Capped).
    enum Kind : std::uint8_t { Payable, Unpayable, Unmodeled, Capped } kind = Unmodeled;
    int         fail_step = -1;   // Unpayable: the first step (index into LineQuery::steps) no payment reaches
    Certificate cert;
    Objective   obj;
    std::string unmodeled_reason;
    Stats       stats;
};
const char* KindName(Verdict::Kind k);

// ---- THE SOLVER INTERFACE AND REGISTRY --------------------------------------------------------------

class IPaySolver
{
public:
    virtual ~IPaySolver() = default;
    virtual const char* Name() const = 0;
    // Non-const: a solver may keep per-instance state (a memo, a board model cache). The registry hands each
    // thread its own instance, so no locking is needed.
    virtual Verdict Solve(const LineQuery& q) = 0;
    // Sound prefilter: false only when Solve could never be Payable. The default never refuses.
    virtual bool Relaxed(const LineQuery& q) { (void)q; return true; }
};

using SolverFactory = std::unique_ptr<IPaySolver> (*)();

// Register a solver under `name` (first registration wins; false if the name was taken). The built-in list is
// src/ai/manasolve/SolverList.cpp -- ONE line per prototype -- because a self-registering static in a static
// library is dropped by the linker when nothing else references its object file.
bool RegisterSolver(const std::string& name, SolverFactory factory);
std::vector<std::string> RegisteredSolverNames();
std::unique_ptr<IPaySolver> MakeSolver(const std::string& name);   // nullptr = unknown name

// MTG_MANA_SHADOW=<name> (value-carrying; unset, empty or "0" = off). Read once per process.
const std::string& ShadowName();
bool ShadowOn();
// This thread's instance of the selected solver (created on first use); nullptr when off or the name is unknown
// (an unknown name is reported once on stderr).
IPaySolver* ShadowSolver();

// Run `s` on `q` the way every harness site must: times the call into stats.ns, and enforces the DO NOTHING
// rule -- the empty line is always Payable. A solver that answers otherwise for an empty line is overridden and
// counted (DoNothingViolations), so a broken prototype is visible without being able to refuse the idle pass.
Verdict SolveChecked(IPaySolver& s, const LineQuery& q);
long long DoNothingViolations();

// ---- BUILDING A QUERY FROM A PLAN -------------------------------------------------------------------

// Flatten `plan` into a LineQuery on `state` (which must outlive the query: board = &state). The steps are the
// plan's ANCHOR order -- the order ApplyPlanDirect starts from BEFORE its payable-order rescue
// (ApplyPayableCastOrder), which is the solver's own job under OrderPolicy::NearestPayable:
//   1. the land drop, when it is played first (land_slot 0, not a Karoo);
//   2. declared mana actions (SacForMana) and Suspend, in plan order (the apply's pre-pass);
//   3. the cast section: plan order when plan.searched_order; otherwise CastOrderLess, then the deck's
//      arrangement (ApplyDeckCastArrangement), the range ladder and the enabler-wipe recheck -- the shared
//      helpers both apply worlds use. A positioned land (land_slot k >= 1) goes right after the k-th
//      landfall-watcher cast, a positioned Karoo right before the r-th counted action;
//   4. sacrifice-land casts and graveyard casts not already in the cast section, then Land's Edge discards;
//   5. the land drop when deferred (land_slot -1, an unreached position, a Karoo at slot 0);
//   6. trailing activations, then anything else, in plan order.
// Steps whose place is approximate are flagged (Step::anchor_approx): an ORDERING-OPAQUE deck's enabler pass
// and mint hoist, and a human sequence, are not reproduced. Every action of the plan appears exactly once.
LineQuery LineQueryFromPlan(const GameState& state, const TurnSolver::Plan& plan, bool pre_combat);

// Default-off MTG_MANA_IDEAL_ORDER: realise the approved ideal only on an A-admitted plan.
// Shared by query construction and both apply worlds, including oracle-hook applies. Existing
// searched orders, explicit continuations and deferred tails remain scope limits. No payment search.

// The steps' action_index list in step order (-1 for the land) -- for tests and the report's repro lines.
std::vector<int> StepActionOrder(const LineQuery& q);

}  // namespace manasolve
