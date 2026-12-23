#pragma once
// POST-APPLY MANA ORACLE CHECK (MTG_POST_APPLY_ORACLE, DIAGNOSTIC, DEFAULT OFF; =1 enables). One-applier step 3.
//
// The mana oracle (MTG_MANA_ORACLE, ManaOracle.h) audits a real decision BEFORE anything moves, so it cannot see a
// payment the applier makes differently from the executor. USER 2026-12-21: "the Oracle should remain separate so it
// can hopefully catch any such issues." This check runs AFTER the real phase's apply, the one applier's
// (TurnSolver::ApplyPlanLive, called by AIEngine::TakeTurn), and audits every OUTERMOST payment made on
// the real board during that TakeTurn with the oracle's own payment tables -- never the payer:
//
//   UNPAYABLE    the oracle finds no payment of the bill on the board the payment found (manaoracle::MinimalPayments
//                is empty and names nothing unmodeled): either the payment was illegal or the oracle has a gap.
//   FOREIGN-TAP  the payment tapped a permanent the active player does not control.
//   DOMINATED    the oracle has a payment of the same bill out of a SUBSET of the taps that gives back sources able to
//                make every unit this one left floating, at no more life / energy (manaoracle::RefinePayment): a
//                needless tap.
//   END-FLOAT    (informational, per phase) the apply ended with more mana floating than it started with, which empties
//                at the step's end: some tap of the phase was not needed (or a multi-unit source overproduced).
//
// Comparing a lever-OFF and a lever-ON run of the same suite names the payment differences the one applier introduces.
// The recording is keyed on the real state object, so payments on copies (search, probes, the oracle's own scratch)
// are never recorded. The audit itself runs on copies under the census's isolation (CopyApplyIsolation), so play is
// byte-identical with the check on: the smoke proves it.
//
// Output: one JSON line per audited TakeTurn with a finding to $MTG_POST_APPLY_ORACLE_OUT (appended; stderr when
// unset), a process-exit summary line on stderr, and -- when the census is on -- a "pa" field on the phase record.
#include "../core/EnvFlags.h"
#include "../core/GameState.h"
#include "ManaOracle.h" // PayOption for the default-off copied payer selector
#include "TurnSolver.h"   // Action in the default-off ordered-line study receipt
#include <functional>
#include <optional>
#include <vector>

namespace postapply
{
inline bool On() { static const bool v = EnvOn("MTG_POST_APPLY_ORACLE"); return v; }
// MTG_POST_APPLY_ORACLE_ROLLOUT (diagnostic, default off; needs MTG_POST_APPLY_ORACLE=1; report 8): ALSO audit the main
// phases of TRIAL games (RolloutWinTurnFrom: bottoming / cleanup-discard trials), whose records carry "rollout":1. A trial
// has no game index of its own: its record carries the real game's job / gi and the trial state's seed / turn.
inline bool RolloutOn() { static const bool v = EnvOn("MTG_POST_APPLY_ORACLE_ROLLOUT"); return v; }

// One outermost payment the real board made: the board before and after it, the bill, and its paying context.
struct PayRec
{
    GameState pre, post;
    ManaCost  cost;
    ManaCost  line_owed;            // payer's hard line total at this bill (study receipt)
    std::vector<Action> line_actions; // current cast then remaining ordered casts, study only
    int       reserved_host = 0;   // land Aura host temporarily hidden during this bill
    bool      line_opens_unseen = false;
    bool      ok = false;
    bool      for_creature = false;
    bool      creature_ability = false;
    bool      has_spell = false;
    Card      spell;
    bool      has_src = false;
    Card      src;
    int       sac_victim = 0;
};

// Armed by AIEngine::TakeTurn for the real board only; null everywhere else (every search, rollout and probe).
inline thread_local const GameState*   t_target = nullptr;
inline thread_local std::vector<PayRec>* t_recs  = nullptr;
// Default-off prepayment probe: called synchronously on the real outer bill,
// before the payer changes the board. The observer may only inspect copies.
using BeforePayObserveFn = std::function<void(const PayRec&, std::size_t)>;
inline thread_local BeforePayObserveFn* t_before_pay = nullptr;
struct BeforePayObserveScope
{
    BeforePayObserveFn* saved;
    explicit BeforePayObserveScope(BeforePayObserveFn* fn) : saved(t_before_pay)
    { t_before_pay = fn; }
    ~BeforePayObserveScope() { t_before_pay = saved; }
    BeforePayObserveScope(const BeforePayObserveScope&) = delete;
    BeforePayObserveScope& operator=(const BeforePayObserveScope&) = delete;
};
// Prototype selector armed around a whole TakeTurn, including search and real
// apply. It proposes an option; the shared payer's SAFE hook validates it and
// falls back to native payment if serving fails. The oracle never proposes it.
using BeforePaySelectFn = std::function<std::optional<manaoracle::PayOption>(
    const GameState&, const PayRec&)>;
inline thread_local BeforePaySelectFn* t_before_pay_select = nullptr;
struct BeforePaySelectScope
{
    BeforePaySelectFn* saved;
    explicit BeforePaySelectScope(BeforePaySelectFn* fn) : saved(t_before_pay_select)
    { t_before_pay_select = fn; }
    ~BeforePaySelectScope() { t_before_pay_select = saved; }
    BeforePaySelectScope(const BeforePaySelectScope&) = delete;
    BeforePaySelectScope& operator=(const BeforePaySelectScope&) = delete;
};
// TapForCostShared's own nesting (a payment inside a payment is part of the outer one).
inline thread_local int                t_depth  = 0;
inline thread_local bool               t_capture_line_actions = false;
struct LineActionCaptureScope
{
    bool saved;
    explicit LineActionCaptureScope(bool on) : saved(t_capture_line_actions)
    { t_capture_line_actions = on; }
    ~LineActionCaptureScope() { t_capture_line_actions = saved; }
    LineActionCaptureScope(const LineActionCaptureScope&) = delete;
    LineActionCaptureScope& operator=(const LineActionCaptureScope&) = delete;
};
}   // namespace postapply
