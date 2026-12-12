#pragma once
// Install a breakpoint continuation's during-cast sub-decision pins (ContPins, TurnSolver.h) for the
// duration of its apply -- in the search (ApplyPlanDirect's continuation sites) and in the executor
// (both breakpoint routes), so the two worlds resolve the continuation's casts identically.
// Only SET fields are installed: an unset field leaves any outer pin exactly as it was, so a
// continuation without pins behaves byte-identically to before this scope existed.
#include "TurnSolver.h"
#include "ManaOracle.h"
#include "../core/SpellEffects.h"

#include <optional>

struct ContPinScope
{
    // A full oracle hook is cold; keep it off ordinary continuation stacks.
    std::unique_ptr<manaoracle::RealPayScope> payment;
    std::optional<ScriptedEtbDig>     etbdig;
    std::optional<ScriptedSagaCh1>    saga_ch1;
    std::optional<ScriptedReorder>    ponder;
    std::optional<ScriptedEtbCounter> etbcounter;
    std::optional<ScriptedTutor>      tutor;
    std::optional<ScriptedSacLand>    sac;
    std::optional<ScriptedLandSearch> land_search;
    std::optional<ScriptedProphetsChampion> champion;
    std::optional<IncineratorPinScope> incinerator;
    std::optional<dmgrx::PinScope>     reflect;      // the continuation's damage-reflection targets
    std::optional<ScriptedLookTop>    look_top;     // the continuation's Risen Reef looks / trigger orders
    std::optional<ScriptedDredge>     dredge;
    std::optional<ScriptedPutBounce>  put_bounce;   // the continuation's Genesis Wave put Karoo
    std::optional<ScriptedPutBack>    putback;      // the continuation's Brainstorm put-back

    // `st` is the state the continuation's casts resolve on: the one pin kept in GameState (ContPins::mihail)
    // is written there.
    ContPinScope(const ContPins* p, GameState& st)
    {
        if (p == nullptr) { return; }
        if (p->payment_script)
        { payment = std::make_unique<manaoracle::RealPayScope>(st, *p->payment_script); }
        // Well of Lost Dreams: a continuation starts after its breakpoint's action, when the outer pin's group is over,
        // so the outer carry (a gain-capped leftover meant for that group's next event) ends here -- pinned or not, the
        // same as the executor's re-solve, whose WritePostApplyStatePins zeroes it. Sticky like the ordinal.
        st.lifegain_draw_carry = 0;
        // THE CONTINUATION'S OWN CAST-TRIGGER PAYMENTS (LOCKSTEP #21). A pinned continuation starts its own
        // ordinal stream: bit i is the i-th optional cast trigger of ITS casts, exactly as the plan enumeration
        // that emitted the variant counted them (EnumeratePlans' Visionary block runs in continuation lists).
        // Before this the field did not exist, so the continuation's casts read the OUTER plan's pin at the
        // continued ordinal -- always past its bits -- and every pay variant of a continuation was inert:
        // "pay {G} again for the Elf drawn off Visionary" was unfindable inside a searched continuation.
        // STICKY, deliberately not restored at scope exit: the ordinal is a cursor the casts advance, and the
        // two worlds bound a continuation differently (the rollout's frame closes after its block; the record
        // replay's scope lasts until the next tagged record; the executor's searched re-solve route has already
        // written this same plan's pin at ordinal 0 via WritePostApplyStatePins, which its scoring apply then
        // advanced through the rest of the phase). Writing once at the start and letting every later cast
        // advance the one cursor gives the same stream in all of them; a restore would rewind it in some.
        // Unpinned = nothing written (the outer stream continues), as for every other field here.
        if (p->mihail.IsPinned())
        {
            st.scripted_mihail_pay_choice     = p->mihail;
            st.scripted_mihail_trigger_ordinal = 0;
        }
        if (p->etbdig     >= 0) { etbdig.emplace(p->etbdig); }
        if (p->saga_ch1   >= 0) { saga_ch1.emplace(p->saga_ch1); }
        if (p->ponder     >= 0) { ponder.emplace(p->ponder); }
        if (p->etbcounter >= 0) { etbcounter.emplace(p->etbcounter); }
        if (p->tutor      >= 0) { tutor.emplace(p->tutor); }
        if (!p->sac.empty())    { sac.emplace(p->sac); }
        if (!p->land_search.empty()) { land_search.emplace(p->land_search); }
        if (!p->champion.empty()) { champion.emplace(p->champion); }
        if (!p->incinerator_targets.empty()) { incinerator.emplace(p->incinerator_targets); }
        if (!p->reflect_targets.empty()) { reflect.emplace(p->reflect_targets); }
        if (!p->look_top.empty())    { look_top.emplace(p->look_top); }
        if (!p->dredge.empty())      { dredge.emplace(p->dredge); }
        if (p->put_bounce >= 1)      { put_bounce.emplace(p->put_bounce); }
        if (p->putback >= 0)         { putback.emplace(p->putback); }
    }
    ContPinScope(const ContPinScope&) = delete;
    ContPinScope& operator=(const ContPinScope&) = delete;
};

// The continuation's own pins, read off its Plan.
inline ContPins ContPinsOf(const TurnSolver::Plan& p)
{
    ContPins c;
    c.etbdig     = p.etbdig_choice;
    c.saga_ch1   = p.saga_ch1_choice;
    c.ponder     = p.ponder_choice;
    c.etbcounter = p.etbcounter_choice;
    c.tutor      = p.tutor_choice;
    c.scry       = p.scry_choice;
    c.bounce     = p.bounce_choice;
    c.sac        = p.sac_pins;
    c.land_search = p.land_search_pins;
    c.champion = p.champion_pins;
    c.look_top    = p.look_top_pins;
    c.dredge      = p.dredge_pins;
    c.incinerator_targets = p.incinerator_targets;
    c.reflect_targets = p.reflect_targets;
    c.put_bounce  = PutBouncePinOf(p.bounce_choice, p.land_decided, p.land_to_play);
    c.putback     = p.putback_choice;
    c.mihail      = p.mihail_pay_choice;
    return c;
}

// Adds only a complete, strict and both-SAFE-checked payment repair. Shared by
// search continuations and the executor's re-derived continuations.
ContPins PrepareContinuationPins(const TurnSolver::Plan& p, const GameState& state, bool pre_combat);

// A plan's WHOLE-APPLY PAYMENT PINS: the searched hold-vs-tap of the mana creatures (Plan::tapmode_choice)
// and the fresh-mint release (Plan::freshmode_choice). Installed UNCONDITIONALLY -- 0 is the shipped rule,
// and an outer value must not leak in -- and NOT consumed by a reader: every payment of the apply sees the
// same pair, or one plan would be scored under two payment policies. ONE body for three sites: ApplyPlanDirect's
// preamble, the executor's committed plan (AIEngine::TakeTurn), and the executor's SEARCHED breakpoint
// re-solve, whose candidates ApplyPlanDirect scored under their own pair (adopt_resolve_post_apply). A
// rollout breakpoint CONTINUATION is different: it is paid inside the outer plan's apply, under the outer
// plan's pair, so it never installs one (ContPins holds during-cast pins only).
struct PlanPaymentPinScope
{
    ScriptedTapMode   tapmode;
    ScriptedFreshMode freshmode;
    explicit PlanPaymentPinScope(const TurnSolver::Plan& p)
        : tapmode(p.tapmode_choice), freshmode(p.freshmode_choice) {}
    PlanPaymentPinScope(const PlanPaymentPinScope&) = delete;
    PlanPaymentPinScope& operator=(const PlanPaymentPinScope&) = delete;
};
