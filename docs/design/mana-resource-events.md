# Resource events for prototype A

Status: the first finite self-untap slice is implemented in `c66076b30`; independent colours for its pinned
retaps follow in `cd9458339`. This extends A's resource-time model. It adds no cast-order search and does
not replace the existing engine's accepted lines. The remaining sections describe the wider design,
including mechanics that are still unsupported.

## Implemented boundary and evidence

An explicit pure enchanted/soulbond self-untap with a finite count is compiled into private one-invocation
steps. Public actions and their order stay unchanged. Native payment entries map back to the original
action. Initially tapped plain mana sources remain inactive until a declared untap returns them. A
validated target-specific `tap-ahead` receipt runs before the shared resolver's automatic target tap.
Counts beyond the model's 250-event capacity return Unmodeled; loop-to-need and repeated compound
Staff/pump actions retain their earlier conservative boundary.

The engine completes the new K=2 fixture while the previous model refuses it: three lands fund the first
{2}{U}, a returned six-mana Alchemist funds the second, and the action ends with 3U plus the untapped
Alchemist. K=1/2/3, strict and SAFE replay, oversized counts and invalid receipt handling are covered.
A second fixture requires successive taps to choose U and G independently, while each six-unit tap
remains indivisible. Both now work in direct augment mode without enabling the choice extension.

Full units, the 144-game checked audit, 96-game off identity and separate 13,500-game comparisons pass
for both slices. Neither slice changes a selected win turn in those pools. This establishes specific model
recoveries and preserves earlier quality gains; it does not establish full-game analyzer convergence.
Report §§22–23 and `events71.json`, `events72-quality.json`, `colours75.json`, `colours76-quality.json`
retain the measurements.

## The structural gap

`EffectOfActivation` currently multiplies repeated blink/untap bills, places the total before the action,
and models one resulting untap. `extra_bills` can carry a second cost, but both costs share the same time.
This cannot represent a first activation creating mana availability for the second activation. Increasing
individual card exceptions cannot fix that time representation.

The shared `ApplyActivatedUntap` resolver also taps an untapped mana target **before** asking its payer.
A certificate served only at `TapForCostDirect` is too late to choose that tap's colour. Both the model's
event order and the shared resolver's witness boundary must agree.

Current code: `src/ai/manasolve/ResourceSolver.cpp` (`EffectOfActivation`, `BuildLine`, `BuildCertificate`),
`src/core/SpellEffects.h` (`ApplyActivatedUntap`). These observations concern the implementation; an exact
repeat fixture and engine replay must establish the first supported case before changing verdicts.

## One declared action can contain several resource events

Keep `LineQuery.steps` as the declared action list. Keep the selected cast order fixed. Compile each action
into a finite sequence in `LineModel`, with each event retaining its original step and invocation number:

```
untap action, explicit K=2
  invocation 0: witness pre-tap, pay unit cost, untap named target
  invocation 1: witness pre-tap, pay unit cost, untap named target
next declared action
```

Pay events own demand nodes. Supply, consumption and untap events change source availability on that same
time axis. Existing Aura windows, restrictions and source lifetimes remain flow constraints. A whole-colour
bundle remains a bundle; expanding time must not silently make it divisible.

The current time helpers (`TPay`, `TAfter`, `TFeed`, `TFedOut`, `PosOfTime`) assume a fixed span per declared
action. Update that mapping together: each internal payment needs its own ordered filter-feed slots, and
an event must map explicitly to its outer action. Do not recover an action index by dividing the new event
time. An invocation's output may fund the next invocation but cannot fund its own payment; the order-free
bound's cycle-breaking identities must preserve that distinction.

Do not expand the public action array into duplicate actions. The engine must execute the declared
K-activation action exactly once. The certificate keeps its outer action order and emits the native payment
and receipt entries for its internal events. This avoids teaching `PlanInOrder` to deduplicate actions.
The existing strict and SAFE checkers verify the complete native script on the original board.

## First contained slice

1. Add event time and originating action/invocation to the internal model. Initially compile existing
   one-payment actions identically. Demonstrate unchanged verdicts, scripts and play before widening support.
2. Model an explicit repeated activated untap with distinct unit payments and retap windows. Include initially
   tapped eligible mana creatures as inactive sources, activated only by the declared untap event.
3. Let the shared untap resolver consume the certificate's pre-tap receipt before its automatic pre-tap.
   Validate the named target and colour before any mutation. Unscripted execution keeps its current route.
4. Prove a two-activation fixture whose second payment requires the first untap. Check exact payments, target
   state, mana remainder, complete strict replay and SAFE replay. Preserve single-activation fixtures.
5. Re-run the known AA cases and the paired audit, then quality/CPU. Report this slice's recovery and any
   existing-case repairs separately. It is event expansion of an explicit count, not a new search site.

Finite expansion must be limited by an explicit finite count already chosen by the plan. The existing
loop-to-need sentinel is not such a count. Preserve its current conservative boundary until its closed-form
resource descriptor is proved; do not unroll a sentinel or silently cap the repeat count.

## Later mechanics use the same boundaries

- Fresh sources need birth references tied to the action/event that creates them, resolved to physical
  identities by an execution receipt. Initial board sources retain their physical ids. This covers repeated
  tokens and blinked objects without predicting the engine's next card number. Implement this separately
  from the first time-axis slice so failures remain attributable.
- A reveal or draw that creates a new decision ends a known segment. Ask for the next segment on its actual
  resulting board. Never install a prefix script as though it covers unknown continuation bills. Earlier
  payment choices that affect the continuation remain an explicit completeness problem to measure.
- Conditional automatic costs, such as investigate's fused Clue crack, need an explicit guarded event. The
  event representation alone does not prove which branch executes. Keep the existing conservative result
  until the selected witness reproduces that guard. Trying multiple branches would need its own search
  accounting and user review.

These are interfaces for shared mechanics. A new card should describe its resource events and use the same
flow and witness machinery; it should not require another payer or another payability approximation.
