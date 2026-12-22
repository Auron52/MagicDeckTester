# Held mana intent for non-clairvoyant duel play

**Status:** interface proposal, no code. The one-applier branch owns the shared payment boundary; `feature/control-mode` owns response windows. This document records the agreed boundary before either side adds a hold mechanism.

## Decision

The turn search chooses **what it wants to preserve mana for**. The payer alone chooses which sources to tap and which colours to make. A duel response window may spend the mana still available when it opens. It must not reserve particular lands, creatures, or colours itself.

A hold is an intent with these fields:

| Field | Meaning |
|---|---|
| `demand` | A card identity when known, or a cost shape and legal timing when the card is unknown. This includes additional costs and restrictions such as creature-only mana. |
| `class` | `line`, `planned_hold`, `hand`, or `deck`. |
| `weight` | Expected use of this demand after the current payment; meaningful only among soft demands. |
| `window` | The future information or priority point until which the hold matters, including whether a phase or turn boundary clears floating mana before it opens. An expired hold contributes nothing. |

The payer ranks feasible payments lexicographically:

1. Legal payment of the current bill.
2. Every demand already committed to the current line. These are hard constraints.
3. Soft demands by expected use: a hold the search chose (for example Memory Lapse), then a card already in hand likely to be cast after a draw or priority point, then deck-weighted likely draws. Within a class, preserve the greater expected value. The payer may release a soft hold when it cannot satisfy both the current bill and that hold.

`planned_hold` includes an explicit **hold nothing** choice. The search compares intents, never source allocations or colour assignments. The payer must return the actual payment and the unsatisfied soft demands for diagnosis; the search scores the resulting game state, not a promise that every hold survived.

## Information boundary

Clairvoyant search may calculate the deck tier from the cards it knows will be drawn. Non-clairvoyant 1v1 and the play viewer use only public deck composition and currently visible cards. In particular, a viewer payment must not betray the hidden next card through a source choice. A known tutor target belongs in the planned or hand tier, because that information is available before payment.

The current base plan already runs past a cantrip breakpoint and uses its tail as a hand-based hold while paying earlier casts. After the draw, the engine re-solves. If the base-plan tail is later truncated, `docs/design/breakpoint-truncation-via-reservation-axis.md` must replace it with an **intent axis** (card or cost shape, including hold nothing); it must not enumerate sources or colours.

## Duel integration

The active side's turn search currently drops its committed line and re-plans after a real response window (`docs/design/duel-stack-priority.md` §1.5 on `feature/control-mode`). Before a window, it can choose an intent to hold for its own legal answer, such as Memory Lapse, Ice-Fang Coatl, or Skred. The shared payer applies that intent during the main-phase payments. At the window, the duel code tests the response against the *actual remaining state* and pays through the same payer. The held intent gives no permission to cast an illegal response and is not a second payment algorithm.

The control-mode rebase needs special attention where `DropCommittedLineForCtrlInject` currently calls the executor's `TakeTurn` body. Step 4 of the one-applier work deletes that body; the window must keep the line-drop/re-plan behavior at the shared phase boundary.

## Acceptance checks for a later implementation

- A searched hold for a known answer preserves it when a legal current-line payment permits that; when it cannot, the current line remains payable.
- Two source arrangements with the same intent are one search option. The payer may choose different taps after a draw or a changed board without changing the intent.
- The non-clairvoyant viewer and 1v1 make the same payment on states with the same visible information, even when hidden library order differs.
- A response window spends only mana that is actually open and uses the shared payer. The independent mana oracle checks each committed payment.
- A hold after a mana-pool reset must be backed by sources available at that window; floating an extra unit now cannot satisfy it.

This is the interface to reconcile with the control-mode session before adding duel-side holds; it does not change current play.
