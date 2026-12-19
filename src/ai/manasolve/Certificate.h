#pragma once
// THE CERTIFICATE CHECKER (H4 of docs/design/unified-mana-payment-solver.md §9.1).
//
// A prototype's "Payable" verdict comes with a certificate: the order it realises the line in, and the payment of
// every step. This replays it WITH THE ENGINE -- TurnSolver::ApplyPlan on a copy of the query's board, every
// outermost payment served from the certificate through the oracle's scripted route (manaoracle::Hook ->
// manaoracle::ScriptedPay: the scripted taps through the viewer's manual-tap routes, then a FLOAT-ONLY payment, so
// the payer cannot substitute a tap of its own) -- and confirms that every action resolved. A false "payable" is
// therefore caught without the oracle, so two prototypes that disagree are resolved even where the oracle is CAPPED.
//
// THE THREE CERTIFICATE FORMS (LineQuery.h, Certificate):
//   * `script` non-empty -- the oracle's native form (one PayOption per OUTERMOST payment, in apply order, tap-ahead
//     and tap-choice entries included). Served verbatim.
//   * `per_step` non-empty -- a model's form: one StepPayment per realised step (parallel to `order`). Turned into a
//     script by ScriptFromSteps (the rule is there); a step whose payment count differs from the rule says so in
//     StepPayment::payments.
//   * both empty -- "the engine's own payments" (the H6 null prototype's certificate): the plan is applied with no
//     hook at all, so the check is the engine's own verdict again.
// The realised ORDER (Certificate::order) is applied as a searched order (PlanInOrder) when it differs from the anchor.
//
// CHECKER ONLY. Everything runs on a copy, inside TurnSolver::ObserverIsolationScope and RevealLogPause, so play is
// untouched whether or not a check runs.
#include "LineQuery.h"

#include <string>
#include <vector>

namespace manasolve
{

struct CertCheck
{
    enum Result : std::uint8_t
    {
        Pass,          // every action resolved, every script entry consumed, the active player alive
        NoPlan,        // the query carries no plan to replay (a hand-built query)
        BadOrder,      // Certificate::order is not a permutation of the steps
        TapRefused,    // a scripted tap was refused (the source is tapped / gone / cannot make that face)
        PayFailed,     // the taps went in but the float-only payment did not pay the bill
        ScriptShort,   // the apply asked for a payment past the script's end (a FRONTIER)
        ScriptLong,    // the apply ended with script entries unconsumed
        Dropped,       // an action was dropped (a cast or activation did not resolve)
        Died,          // every action resolved, but the line leaves the active player at <= 0 life
    };
    Result result = NoPlan;
    bool ok() const { return result == Pass; }
    // A SHAPE failure (ScriptShort / ScriptLong on a script DERIVED from per_step) means the per-step rule mapped the
    // certificate onto the wrong number of payments, not necessarily that the payment is wrong: the report counts
    // it apart from a false payable.
    bool ShapeOnly() const { return derived && (result == ScriptShort || result == ScriptLong); }
    bool derived         = false;   // the script was derived from per_step
    bool engine_payments = false;   // an empty certificate: the engine's own payments were replayed
    bool order_approx    = false;   // the certificate's order could not be expressed exactly as a plan (PlanInOrder)
    int  fail_step  = -1;           // index into LineQuery::steps of the first step not realised (best effort)
    int  fail_entry = -1;           // index into the served script of the entry that failed
    std::size_t entries = 0;        // script entries served
    std::string why;
    std::vector<std::string> cast_drops, act_drops;
    long long ns = 0;               // wall time of the check
};
const char* CertResultName(CertCheck::Result r);

// The query's plan realised in `order` (indices into q.steps; -1 entries are not used -- the land is a step with
// action_index -1). The anchor order, or an empty `order`, returns the plan unchanged (the apply then orders it
// exactly as it does in search). Any other order becomes a SEARCHED order (Plan::searched_order, the oracle's
// OtherOrders convention): the actions in that order, the land first (land_slot 0) when it is the first step,
// after the casts (land_slot -1) when it is the last; a land anywhere else keeps the plan's own land_slot and sets
// `*approx`. Requires q.plan.
TurnSolver::Plan PlanInOrder(const LineQuery& q, const std::vector<int>& order, bool* approx = nullptr);

// THE PER-STEP RULE: the script a per_step certificate stands for. Each realised step contributes
// StepPayment::payments entries when that is >= 0, and otherwise: 0 for a Land, ManaAction or Special step; for a
// Cast, 1 when its effective cost (Pins::cost) is non-empty; for an Activation, Pins::activations when its cost is
// non-empty. The step's taps and stash go on its FIRST entry (the rest are empty, paid from the float). A step that
// contributes 0 entries but carries taps is an error (`why`). `entry_step` (optional) receives the step index of each
// entry, for CertCheck::fail_step.
std::vector<manaoracle::PayOption> ScriptFromSteps(const LineQuery& q, const Certificate& c,
                                                   std::vector<int>* entry_step = nullptr, std::string* why = nullptr);

// Replay `script` for `plan` on a copy of `board` (the core of the check; also the unit-test entry point). An EMPTY
// script with `engine_payments` replays the engine's own payments (no hook). `end_board` (optional) receives the board
// the apply ended on.
CertCheck CheckScript(const GameState& board, const TurnSolver::Plan& plan, bool pre_combat,
                      const std::vector<manaoracle::PayOption>& script, bool engine_payments = false,
                      GameState* end_board = nullptr, bool record_continuations = false);

// A fixed recorded tail containing only land plays. Its main bills can be solved as a prefix,
// provided SAFE recording reproduces those exact land records before the witness is installed.
bool HasRecordedLandTail(const TurnSolver::Plan& plan);

// The live SAFE hook, on an isolated copy. Recording changes inline continuation behavior;
// callers certifying a complete plan prove both contexts before installing the same script.
bool CheckSafeScript(const GameState& board, const TurnSolver::Plan& plan, bool pre_combat,
                     const std::vector<manaoracle::PayOption>& script, std::string* why = nullptr,
                     bool record_continuations = false);

// Complete a candidate prefix using only the engine's existing suffix payments.
// Requires the whole replay to reproduce every recorded action, then proves the
// completed script strictly and in both SAFE contexts. Failure leaves it unchanged.
bool CompletePrefixScript(const GameState& board, const TurnSolver::Plan& plan, bool pre_combat,
                          std::vector<manaoracle::PayOption>& script);

// Does the engine's OWN payment realise this recorded plan: its complete recording apply drops nothing and
// re-derives exactly `plan.breakpoint_actions`? True for a plan with no records. A recording-free probe of a
// recorded plan re-solves its breakpoint on the ordinary payer's board and can pass on a different child (fd
// NivMizzetCombo 1541369: one Generator Servant where the committed records hold two).
bool OrdinaryApplyKeepsRecords(const GameState& board, const TurnSolver::Plan& plan, bool pre_combat);

// Check a Payable verdict's certificate against the query (the form is picked as described at the top).
CertCheck CheckCertificate(const LineQuery& q, const Certificate& c, GameState* end_board = nullptr);

// Prove a complete witness in strict replay and both SAFE apply contexts. On
// success its native script carries the actual bill labels required by SAFE.
bool CheckCompleteCertificate(const LineQuery& q, Certificate& c, std::string* why = nullptr);

}  // namespace manasolve
