# Triple live ordered-tutor frontier — integration proposal

Read-only review at Triple 0dde42f18. Parent remains sole integrator. No source edit/build/run. Primitive patch and proposed tests only, not an implementation/coverage claim.

## Scope and existing evidence

Direct hand/upkeep package emission and existing seven tests are implemented. Current free/nested resolution remains OPEN: EffectHandler calls PerformOrderedTutorToTop at ~674 with entry.tutor_target; apply_one calls it at ~85647 with tutor_target. Cascade/Creative/Breaching/Cyclone callers pass no ordered package. Ripple feeds the old rank marker through RippleNextFreeTutorTarget (~SpellEffects.h68486), whose 4-bit/4-ordinal representation cannot encode a full package or an arbitrary number of resolutions. Empty string currently becomes explicit fail-to-find by Decode; this is the critical unbound-vs-empty ambiguity.

Closest complete adaptive pattern: AppendSubdecisionAxes dredge block TurnSolver.cpp~114980. It replays a pinned prefix on a copy, captures FIRST unbound live menu, pushes every answer, repeats, and admits only a completed prefix. ScriptedDredge installation ~80927 restricts probes to the owning ApplyPlanDirect depth; nested speculative derivations cannot consume the caller's stream. Copy this mechanism rather than inventing a cast-time free-spell rank product.

## First independently reviewable primitive

triple-ordered-tutor-frontier-primitive.patch adds core/OrderedTutorChoices.h plus four doctests in existing test_ordered_tutor.cpp (already in CMake). It is inert until integrated. Pin contains source/controller/physical card ID plus FULL encoded package. Cursor::Read returns Bound/Unbound/Stale, validates a pin against the LIVE menu, captures the first unanswered menu, and never chooses a fallback. Encode({}) is a bound empty selection. Scopes nest, snapshots restore cursor and first-offer capture, identity is length-prefixed full bytes including event boundaries. No nibble/rank/menu/resolution-count cap. git apply --check passed; tests NOT built/run.

Source identity is a replay guard, not a way to choose a favorable physical copy. Use existing canonical physical-copy policy. Copies sharing a source ID still own separate stream positions; actual stack resolution order distinguishes them.

## Resolution helper and worlds

1. Extend PerformOrderedTutorToTop declaration/definition to receive the actual resolving source identity (EffectHandler: entry.source.m_number; apply_one: cast_number ~83567), not def.card.m_number (database number0). Its single shared selection helper computes OrderedTutorTopPackages(state,controller,def.params) HERE, before selecting/removing/shuffling anything. Human mode continues existing set chooser + private ReorderNoShuffle. A live searched cursor consumes literal package or reports the frontier; d0/beyond-horizon mode may take the provider-ranked front. A missing pin inside a searched window must never silently Decode({})/take front.
2. Each free/nested Congregation reaches this helper automatically: cascade, Creative/demonstrate, Breaching, Cyclone, ripple, copied spells, paid/exile/top casts. No special package rank parameter is needed on PushFreeCast. The stream spans the actual stack resolutions under its owning plan. In the executor it must outlive ResolveStack/drain of every nested cast, not merely the push operation.
3. Distinguish probe, complete replay and d0 modes explicitly. In the first-offer COPY probe, the existing dredge pattern can complete the discarded walk with an explicit legal empty-package placeholder after capturing the first offer. This is only probe control flow: NEVER score, memoize a plan result, mark proof, or emit a candidate while an unanswered offer exists. Actual children each carry one selected literal package and replay from the ORIGINAL entry state. Do not add exception-based abort until all mutable pending queues/manual globals inside ApplyPlanDirect are audited for unwind safety.
4. At every next replay, rebuild each menu after all earlier effects. A stale source/package is not clamped or partial-whiffed; reject that candidate/rebase its frontier. A complete real certificate should match; if it does not, invalidate/research from the live resolution state before mutating the library, not by recasting and paying again. This stale-live-resolution recovery needs an explicit host and remains OPEN until implemented; a silent provider fallback would violate the requirement.

## Adaptive search host

Add Plan::ordered_tutor_pins vector<orderedtutor::Pin> and the corresponding ContPins payload. Use the AppendSubdecisionAxes dredge worklist as the correctness reference for BOTH ordinary plans and breakpoint-continuation lists (during-cast axis). For each prefix, install cursor/probe only on the owning apply depth (as dredge); replay copy from original state. If first offer pending, for EVERY live legal package append Pin{offer.source,package} to a clone, set bp_wave0=false, price the child using normal search work, and push it. If no offer, accept only !stale and cursor.next==pins.size(); never accept a partial unresolved path. Frontier work is budget-priced, not capped; unlimited budget drains it. On finite abort propagate truncation and retain the existing completed-pass behavior, not a no-win certificate.

Complete direct-path integration must stop cast-time menus from bounding resolution-time choices. Existing Action::tutor_target packages can initially be ordering hints only under the live searched cursor: every first unresolved resolution still offers the complete live menu. This creates redundant work if every cast-time package becomes a base. The clean final form is one unbound ordered-tutor Action per cast origin, all packages supplied by the live frontier, with direct emitter tests rewritten to assert frontier completeness. Do not preload cast-time pins and claim rebasing: a creature becoming available after a previous draw/shuffle would remain unfindable.

Cross-axis warning: a one-time ordered fan at the very end is NOT generally complete. Earlier package choices can change later draw/discard/dredge/Keranos/free-cast events; old adaptive pins must be revalidated/rebased too. Prefer a joint chronological first-unanswered frontier for the affected live axes, or an explicit fixed-point expansion that replays/refans every invalidated axis until no unanswered event remains. Do not silently reuse an old dredge/Keranos default after a changed package. Independently resolved free tutors need independent pins even when they share a spell name.

For ripple, route tutor_top_count>1 OUTSIDE the old free_tutor rank reader/enumerator in BOTH EffectHandler and apply_one; keep the old ordinal policy synchronized for remaining scalar tutors. Update the RippleChainSummary tutors count/width calculation too. Do not merely pass Encode through the nibble marker, increase bits, or max the rank at15. Existing reveal/decline-mask limitations are separate and must not accidentally cap the new package stream or be reported fixed by this work.

## Exact transport / key / rollback insertion map

| Site | Required integration |
|---|---|
| TurnSolver.h Plan near land_search_pins~1880; ContPins~42 | Full Pin vector in both; Any includes it. Do not use fixed-size rank fields. |
| ContPinScope.h ContPinsOf / ContPinScope | Copy and install this continuation's OWN tape; ensure an explicit empty continuation scope shadows an earlier nonempty tape. |
| TurnSolver.cpp ContPinFrame~80434 | Record payload on first realized action, including an empty reset after prior tagged segment; existing behavior is the model. |
| ApplyPlanDirect preamble~80920; AIEngine::TakeTurn scopes~5580 | Install equivalent stream in both worlds, covering all nested free resolves; collector only at matching apply depth. |
| AIEngine record replay / searched extra routes~6460,7090,7847,10014 | Install same continuation payload, including DigDraw/Cyclone segments and empty resets. |
| BpPrefixSnap~78252 and resume~89174/captures~89785,89831 | Save/restore ordered cursor position, stale state, and any first-offer capture state; do not restart ordinal0 on suffix resume. |
| PinScripts Save/Restore~119790 | Walk every active ordered scope; snapshot/restore cursor + first-offer mutations so muted recompute equals cache hit. |
| BuildBreakpointKey~145774 (remaining land-search suffix model~145883) | Fold full remaining string pins + cursor/source guards, every relevant live scope, probe/complete mode. |
| BuildSimKeyBase / BuildDedupKey / scalar and line memo contexts | Same live-choice context when a result can depend on unconsumed stream; a probe result must not answer complete replay. Line/game caches need the context too. Payment-only keys can skip only if that path provably never resolves choices. |
| Both plan-signature builders + AppendOrderedTutorSequenceSignature~40866 | Include complete ordered pin sequence with event boundaries; distinguish local event order relative to draws. Old #OT cast-time string alone is insufficient for nested free events. |
| PlanDomKey~116100; SamePlan~67504 / exact plan diff~116350; IsApplyEmptyPlan~34594 / PlanIsAxisVariant~34662 | Include full payload; a tape-bearing plan is not apply-empty. Dominance/copy folds cannot erase different unresolved scripts. |
| Census fingerprint~142303 / action identity and BpCandFingerprint / SPSX_FIELDS~15064 | Fold/copy payload wherever plans/actions/ContPins are serialized or compared; default empty should preserve unrelated identities. |
| ApproxPlanBytes / ApproxReplayTraitsBytes~118723 | Charge vector + nested source/package string storage, including ContPins retained by records; keep memo memory budgets honest. |
| BoundaryFan / paid upkeep crossing | Existing direct upkeep package still works, but a nested free Congregation outside ApplyPlanDirect needs a boundary-owned full stream and a live frontier host too. Do not borrow a stale main-phase cursor. |
| RouteTape.h / aaroute record/play | Route-recorded Plans/ContPins preserve new literals; every route's nested derivation must suspend/shadow outer cursor consistently. Replaying only old scalar tutor name does not cover Congregation. |
| ObserverIsolationScope / per-game resets | If new global probe state or cache is introduced, swap/reset it with existing observer isolation; pure scoped cursors must close before the observer exits. |

## Oracle and viewer invariants

Every completed resolution selects 0..3 creature copies from current library with legal multiplicity; public reveal is the selected SET, privately ordered top-first; selected cards leave before exactly one unconditional shuffle (including explicit fail-to-find), then all selected go on top. No extra shuffle for ordering. Do not expose package order in public reveal/log payload. Existing human set+private reorder UI can be reused for all cast origins because the shared helper is reached at resolution; verify free-hit prompts actually drain through it. Model pins identify order privately and must not be rendered as public revelations.

## Integration tests required before calling free/nested searched

- Direct two Congregations A/B vs B/A, draw between them, creature shuffled into library between resolutions; full live menu includes the newly eligible sequence and respects removed copies.
- Cascade, Creative original+demonstrate copy, Breaching ETB chain and Cyclone DigDraw each hit Congregation: nonempty package, full menu completeness, record/replay same library physical order/search_count.
- Ripple multiple free copies: >15 packages and >4 actual ordered-tutor resolutions; no rank wrap/clamp, each event rebases after preceding resolution. Keep nonordered tutor ordinals in sync.
- Breakpoint continuation nested under a pinned parent; a later empty continuation does not inherit prior pins. Include source-ID and literal-package mismatch tests, duplicate same-source copies, zero-event complete tape, partial/unbound prefix never scored.
- Muted memo-hit/recompute and BpPrefixSnap resumed apply: identical cursor/offer state and phase records. New pin suffix changes every relevant key; consumed prefix can fold only when remaining behavior is identical.
- Cross-axis order: package changes later draw/discard/dredge choices; all dynamic frontiers refill; no in-window provider-front fallback or GreedyPermit violation.
- Viewer free/nested resolution: identical legal selection/order surface and public-set/private-order separation; exactly one shuffle even empty.
- Complete default d0 provider ordering with every legal package retained in searched menus; serial/pooled deterministic results. Primitive tests alone prove none of this integration.

## Production cost/host constraint

AppendSubdecisionAxes(~106959) has no explicit SearchBudget parameter. Eagerly expanding every package product there would do substantial unpriced work before a budgeted host can choose anything; do not copy that cost shape blindly. A production implementation needs the equivalent lazy pending-frontier walker (existing BpWaveWalker / PbLazyCandidates show host-level priced generation), yielding only COMPLETE child plans to the scorer and retaining pending siblings for proportional exploration. Charge each probe replay and emitted package through the owning decision's meter; budget stop must mark truncation, not complete/refuted. Apply this in all score hosts: FSLineWin pre (~133630), FSLineTail second main (~130700), SolveWithLookahead candidates (~143400), earliest-win enumeration, and breakpoint-list derivation. A separate exhaustive materializer can serve human menus/CheckLine and tiny oracle tests. Do not score the original unbound base as a cheap fallback while later package waves remain. A first eager implementation is a correctness reference only until its budget charging/lazy host behavior is reviewed.
