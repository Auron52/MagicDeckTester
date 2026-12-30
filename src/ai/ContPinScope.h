#pragma once
// Install a breakpoint continuation's during-cast sub-decision pins (ContPins, TurnSolver.h) for the
// duration of its apply -- in the search (ApplyPlanDirect's continuation sites) and in the executor
// (both breakpoint routes), so the two worlds resolve the continuation's casts identically.
// Only SET fields are installed: an unset field leaves any outer pin exactly as it was, so a
// continuation without pins behaves byte-identically to before this scope existed.
#include "TurnSolver.h"
#include "../core/SpellEffects.h"

#include <optional>

// THE CHAMPION STREAM OF A CONTINUATION (Wild Pair 2d round-2 RISK 2, B6c): on a state whose deck can raise a Wild
// Pair-deck event (the Wild Pair fetch, Phyrexian Dreadnought's sacrifice set, Ashen Rider's target, Serra's Emissary's
// type -- ConsumeChampionStreamPin), EVERY continuation opens its OWN champion scope, pinned or not. A pin-less
// continuation is the all-front leaf of its own fan: the nested search scored it in its own ApplyPlanDirect (a fresh
// scope with no list, every event at its front). Without a scope of its own, its inline replay inside an outer plan read
// the OUTER plan's list at the outer cursor -- a non-front code in an outer child leaf, or "exhausted" -- so the
// continuation was chosen on a premise its replay did not keep, and the outer probe-and-fan (which accepts only its own
// scope's ordinals) fanned the same event a second time. The fresh scope makes the continuation's events its own
// derivation's alone, in BOTH worlds (ApplyPlanDirect's ContPinFrame, the executor's record replay and its three
// continuation appliers): an empty list reads -1 = the front, exactly what the nested search scored.
// WANDERWINE PROPHETS (fixed 2026-12-25; USER: "if there is a bug then yes it should be fixed" / "Okay, let's fix it when
// we have time to do so."): a Prophets deck had the same defect. The outer plan's Prophets fan sizes its champion list off
// the plan's OWN entries (TurnSolver AppendSubdecisionAxes counts p.actions, never a continuation's casts), so a pin-less
// continuation's Prophets entry, replayed inside an outer plan, read the OUTER list at the outer cursor -- a pin meant for
// another entry, or, past its end, -2 from ConsumeProphetsChampionPin: DECLINE, so the Prophets was sacrificed instead of
// championing a Merfolk, while the nested search had scored that continuation with no list (-1: champion the first legal
// Merfolk). deck_has_prophets now opens the fresh scope too. Expected mover: Merfolk Turns (the only Prophets list; it has
// no Well of Lost Dreams, whose carry a ContPinScope zeroes).
// Deck-gated, so every other deck keeps the "unset field leaves the outer pin" rule byte-identically.
inline bool ContPinsFreshChampionScope(const GameState& st)
{
    return st.deck_has_wild_pair || st.deck_has_sac_power_etb || st.deck_has_enter_dies_choice || st.deck_has_prophets;
}
// Should a continuation install a ContPinScope at all? Its pins, or the champion scope above.
inline bool ContPinScopeWanted(const ContPins& p, const GameState& st)
{
    return p.Any() || ContPinsFreshChampionScope(st);
}

struct ContPinScope
{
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
    std::optional<ScriptedLookTake>   looktake;     // the continuation's Dig Through Time take
    std::optional<ScriptedCastTriggerTarget> cast_trigger;   // the continuation's own per-instance cast-trigger tuple

    // `st` is the state the continuation's casts resolve on: the one pin kept in GameState (ContPins::mihail)
    // is written there.
    ContPinScope(const ContPins* p, GameState& st)
    {
        if (p == nullptr) { return; }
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
        if (!p->champion.empty() || ContPinsFreshChampionScope(st)) { champion.emplace(p->champion); }   // RISK 2 (above)
        if (!p->incinerator_targets.empty()) { incinerator.emplace(p->incinerator_targets); }
        if (!p->reflect_targets.empty()) { reflect.emplace(p->reflect_targets); }
        if (!p->look_top.empty())    { look_top.emplace(p->look_top); }
        if (!p->dredge.empty())      { dredge.emplace(p->dredge); }
        if (p->put_bounce >= 1)      { put_bounce.emplace(p->put_bounce); }
        if (p->putback >= 0)         { putback.emplace(p->putback); }
        if (p->looktake >= 0)        { looktake.emplace(p->looktake); }
        if (p->cast_trigger >= 0)    { cast_trigger.emplace(p->cast_trigger, st.TurnSeq(), st.cast_target_trigger_ordinal); }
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
    c.looktake    = p.looktake_choice;
    c.mihail      = p.mihail_pay_choice;
    c.cast_trigger = p.cast_trigger_target_choice;
    return c;
}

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
