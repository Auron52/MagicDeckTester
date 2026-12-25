# Viewer and NC partial-line payment: let the human state the rest of the line (deferred, 2026-12-25)

Status: **deferred design**, not started. It follows the line payer (`docs/design/line-payer-plan-2026-12-24.md`), which
repairs payments only within a line it knows.

## The problem, in the USER's words

> "Essentially partial line payments are all about the viewer or non-clairvoyant turn segments where the system doesn't
> know what will be played next."

> "For the viewer we are a bit restricted in a way that we could partially resolve. The part that is restricted is that
> say tutors or casts after which we an ability of the new permanent are things that the user actually plans to do, but
> cannot express them currently in the viewer. The only really tricky part are the "hold up mana after draws" whether it
> be for a card in hand or a card in the deck. We may be able to express the card in hand idea and mitigate the card in
> the deck in some fashion."

## What exists today

* The viewer's queue can name only what exists now: hand cards and permanents on the battlefield. A segment commits up to
  its breakpoint. Whatever is still queued behind it reaches the engine only as `need=<COLOURS>` (the non-generic pips of
  the queued remainder as a letter set, `tools/play/linebuild.js` `untapNeed`). The engine reads it for the untap pick
  between macro iterations (`docs/design/viewer-line-macros.md`), and for nothing else.
* The line payer runs in the viewer, but under the NC guard (`linepay::NcGuardOn()`, true when `HumanPlayActive()`): a
  restart re-chooses only payments made after the last hidden event, never across one. The native hold rungs are still
  live there (`RungsRetired()` is false under the guard). Measured 2026-12-25: all 797 scenarios pass with
  `MTG_LINE_PAYER=0`, so no viewer scenario depends on the line payer today.
* The engine already has the machinery to protect a known rest across a breakpoint. The one-cast demand
  (`MTG_LINE_PAYER_ONECAST`) and the demand walk (`MTG_LINE_PAYER_DEMAND`) pay a cast so that the line's known rest stays
  payable. Both read only the line and the board, never the library, so they are NC-safe by construction.

## The three cases

### 1. Tutor, then cast the tutored card; cast a permanent, then activate its ability (no hidden information)

Library CONTENTS are known to the player; only the order is hidden. A permanent cast from hand is known before it
resolves. So "tutor X, then cast X" and "cast Y, then activate Y's ability" read nothing hidden.

* **Viewer:** add queue entries for things that do not exist yet:
  * "cast <card from the library>" behind a tutor, chosen from the library's contents;
  * "activate <ability of the permanent this queued cast makes>".

  Each entry is bound to the earlier step that creates its object.
* **Engine:** send the queued remainder as a real rest (cards, costs, order), not only as `need=` colours. Feed it to the
  line payer's demand as the line's known rest across the breakpoint. This is the step-1c breakpoint carry with the rest
  supplied by the human. The NC guard allows it because nothing in it depends on the hidden order.
* **Limit:** a "tutor" that looks at a hidden subset (top N: Impulse, Ancient Stirrings) cannot be named ahead, because
  what it finds is hidden.

### 2. Hold up mana after a draw for a card in HAND (expressible)

Same mechanism: queue "cast <hand card>" behind the draw. The card is known, so the demand is NC-safe. One caveat: the
draw can change what the card costs or what pays for it (a drawn land played, a cost reducer). The demand is evaluated
on the board at payment time, before the draw, so it is an approximation exactly when the draw changes the cost.

### 3. Hold up mana after a draw for a card in the DECK (mitigate)

The card is unknown. Two mitigations, which can coexist:

* **(a) Declared reservation:** the human states "keep {U} open". This extends `need=` into a demand the payer must
  satisfy where it can. It is simple, and the judgement stays with the human.
* **(b) Rule 2, the K-world up-front choice** (designed in `logs/line-payer/step1c-report.md`, not built):
  1. Sample draws from the library's contents, never its real order.
  2. Run the line payer in each sampled world.
  3. Pin the pre-draw payment that keeps the most worlds payable.

  This is the same mechanism NC search and 1v1 need, so building it once serves all three. In NC search, the guard-lifted
  A/B found nothing to recover on the tractable decks; the viewer and 1v1 are where it is expected to matter.

## USER follow-up (2026-12-25), verbatim

> "I think for 3a we could just use the manual tap to solve that part. The tougher part is 3b and I'm not sure your option
> is good enough for a 1v1 player since a counterexample could be the Hinata deck. Say you are on 5 mana, but missing
> Hinata. If you draw you would actually like to keep up mana for Hinata to play it that turn, so you wouldn't just
> reserve blue or something because there is something specific you need. 2. Does that work in the current viewer? Also
> note that you don't actually always want to cast it after even if you do this. 1. We should also allow drawing a card
> when you know what it is and things of that nature. Essentially anything that gets a known card should be something we
> can handle in this way. Naturally if you played in 1v1 and the line was interrupted you would get to adjust it."

Consequences for the design above:

* **3a is dropped.** A human holds a colour open with a manual tap; nothing new is needed.
* **Case 1 is widened to "anything that gets a KNOWN card or object":** a tutor from known library contents, a draw
  whose card is known (a top set by Brainstorm's put-back, a scry, a look such as Sensei's Divining Top), a permanent cast
  from hand and then activated, a token made and then used, a card returned from the graveyard. The test is whether the
  player knows the object when they queue it. In 1v1 an interruption (an opponent's response) lets the player restate
  the rest at the next frame. The stated rest is always re-stated per frame and never carried blindly.
* **Case 2 must be a HOLD, not a queued cast.** The player may decide not to cast the card after seeing the draw. A
  queued cast today is a step: it commits with its segment (`LB.segmentParts` keeps a cast after a cantrip in the same
  segment, and later segments auto-commit through `advanceTo`'s chain), so it is cast whatever the draw. The viewer
  needs a distinct "hold for <card>" marker: a payment demand that commits nothing.
* **3b: "keep the most draws payable" is not good enough.** Hinata counterexample: on 5 mana without Hinata, drawing Hinata
  should leave exactly Hinata's mana up to cast it that turn. A count of payable draws treats that one world like any
  other, and a colour reservation cannot express a specific cost. The objective must be the VALUE of each world's best
  continuation, not its payability. So the pre-reveal payment becomes a SEARCHED choice under NC:
  1. The line payer enumerates the candidate payments, folded to distinct leftover-mana classes. The fold is sound: two
     payments that leave the same sources untapped are the same option.
  2. NC search evaluates each candidate over its sampled worlds (draws from library contents, never the real order). It
     plays out each world's continuation after the reveal, so the world where Hinata is drawn and cast counts for what it
     is worth.
  3. The payment with the best expected value is chosen before the reveal.

  This turns part of the standing mana-payment greedy exemption into search, before a reveal and under NC only. Its cost
  is (classes x worlds) per arming. It should arm only where a reveal precedes a later possible spend and the leftover
  classes differ.

## USER ruling on 3b (2026-12-25), verbatim

> "Yeah, that case is messy. I don't want searches to generally be a part of the mana engine but, in regular 1v1 or
> non-clairvoyant play, we could search ahead in multiple possible futures and decide some of the mana decisions based
> on what they find. So essentially it would not be that the mana system searches, but that the search informs the mana
> system. In the viewer, its possible we could live with paying the search cost since we don't need it otherwise."

This SUPERSEDES the "payment becomes a searched choice" shape above. The mana system does not search futures and does
not evaluate value. The search informs it:

1. **The search looks ahead.** Under NC or in 1v1, before a reveal (a draw, an opponent's window), the search samples
   possible futures from the information set (never the real order) and solves each world's continuation, as NC search
   already does.
2. **It hands the payer demands.** From those worlds it extracts the rests worth protecting, each with a weight: the
   casts the best continuation makes, and how much that world gains from them. In the Hinata example, the world where
   Hinata is drawn yields "keep Hinata's cost payable" with a high weight.
3. **The payer honours them.** The payer takes these as soft demands, in the search's priority order, through the same
   machinery as the known-rest demand (`MTG_LINE_PAYER_ONECAST` / `MTG_LINE_PAYER_DEMAND`). It checks only payability, as
   it does today. When the demands conflict, the search's order decides, never the payer. The line payer's bounded
   enumeration of payments for a GIVEN line stays as it is; it evaluates no futures.
4. **Where it runs:**
   * NC search and 1v1: at the frames where a reveal precedes a later possible spend.
   * The viewer: the search cost is acceptable there, since the viewer does not otherwise need it. Run it on request,
     or at a commit that ends before a reveal (a cantrip, a draw step). This also covers case 2 (hold for a card in
     hand), as one of the rests the search proposes.

USER (same day), on the "hold for <card>" marker of case 2: *"We could try just doing it without the hold idea first and
see if it is sufficient."* So build the search-informed demands WITHOUT a hold marker first. Add the marker only if
measurement shows the search's demands miss holds the human wants.

## USER rules this must respect

* **The mana system NEVER adds search branches** (USER 2026-12-25): *"Yes, and even in the case where the search does
  inform the mana system the mana system itself is not adding the branches. The search is seeing what it might need and
  letting the mana system know. The mana system NEVER adds branches."* Same day, on attacker-aware payment: *"best way to
  pay turn with plan X is not something that should add branches."* Within-turn payment quality is optimised inside the
  payer for the plan it is given; only the search, sampling unknown futures, may hand the payer demands.
* The viewer uses exactly the human's order (`docs/design/human-line-order-as-is.md`). A stated rest is a DEMAND on
  payments, never steps the engine performs by itself. The human still commits each segment, and a later deviation
  forces nothing.
* NC rulings (2026-12-24): "We need to make the tricky payment decision before we reveal the new cards." / "Importantly
  we cannot look at our actual future first." So a stated rest may name only known objects (hand, battlefield, library
  contents chosen by a tutor), and a world sample never reads the real order.

## Suggested order

1. **Measure first.** Use the USER's saved reference games under `references/`, which record whole human turns. For each
   turn, pay it step by step with no knowledge of the rest, then pay it knowing the whole turn. Count the turns where the
   first strands a later human cast, split by case (1 / 2 / 3).
   **DONE 2026-12-25** (branch `wip/partial-line-measure-20261225`, report `logs/partial-line/measure-report.md`).
   1,159 references and 3,912 turns tested: arm P strands a later human step on 5 turns. All 5 stranded objects were
   known at the stranding payment. By class: case 1 none, case 2 one, case 3 none. The other four: two known rests that
   existed but crossed a viewer-forced commit (a tutor's resolution; a cycle), and two attacks by a creature the payment
   tapped. Of 13 manual taps, 6 were necessary. `need=` was never load-bearing. Implication: build the engine half of
   case 1 (a stated known rest read by the line payer's demand) first; case 3 last.
2. **Cases 1 and 2:** new viewer queue entries plus the rest sent to the line payer's demand.
3. **Case 3:** search-informed demands (the USER ruling on 3b), shared with NC search and 1v1; in the viewer, on request.
