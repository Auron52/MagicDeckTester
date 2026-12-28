# Duel forecast: the opponent cannot react to what we deploy this turn (deploy counterfactual)

Status: DESIGN ONLY (set7 fix group `tera`, item 3, 2026-12-28). Not implemented: it is a new counterfactual family
in the development forecast, not a narrow fix. Nothing here is a USER-owned default yet.

## 1. The defect (set7 Merfolk-Stompy review)

* `S7__Stompy__Merfolk__02` seq 31 (decided the game): Stompy puts a lone Craterhoof onto the battlefield for 16, leaving
  Merfolk at 4 with 3 cards, 2 lands and Aether Vial. Merfolk runs 4 Phantasmal Image. On its turn it Vials Mistbinder,
  casts Image copying Craterhoof (X = 4) and swings 24 into 20. All 8 of Stompy's NC-K samples committed the Hoof on a
  single scored root option; the forecast for Merfolk read `[atk=2 perms=9] [atk=5 perms=10]`.
* `S7__Stompy__Merfolk__01` seq 30: Natural Order -> Ghalta; Merfolk's Image copies Ghalta and the copy's ETB puts both
  Lords of Atlantis in, which set up the lethal crack-back.

A strong player prices "Image copies the fatty we just landed" (about a 21% chance Merfolk holds one of 4 Images in 3
cards, and with Vial + 2 lands it is lethal) against a hold line.

## 2. Mechanism (code-read at 4ed09bb76)

* The development forecast of the other side Y is made ONCE, before our turn: `DuelSplit.inc` `Half()` (and
  `DuelRunner.cpp`'s twin) snapshots OUR board as it stands (`xv = Snapshot(X.st)`) and calls `Y.ForecastInto(...)` ->
  `MakeForecast` (`DuelRunner.cpp`), which plays Y's next turns with Y's own engine on one determinisation of Y's hidden
  zones per NC-K sample (`DeterminiseSample`), against our board AS IT WAS BEFORE OUR TURN.
* Our own-turn search reads it through the race lookahead (`DuelChannel.cpp` `LookaheadOpponentCombat`): per notional
  Y turn it applies the forecast's burn, its hits on our permanents (`ForecastHit`), and brings Y's board to the
  forecast's views (`DevelopTo`: Y's new permanents as the forecast had them, attackers added from `ForecastTurn::combat`).
* So everything Y's engine decided in the forecast was decided against our PRE-turn board. A Phantasmal Image in Y's
  sampled hand can only copy what was on that board (or decline); a Craterhoof / Ghalta we put onto the battlefield this
  turn does not exist for it. `DevelopTo` then adds Y's Image as whatever it copied in the forecast.
* The existing counterfactual families are all keyed on what our line does to Y's side: `alt` (one of Y's noncreature
  permanents removed), `removal` (Y's lands / starting permanents removed, `RemovalCounterfactual`), `ctr` (a counter of a
  forecast spell, H5), the hand edits (a discard, H3). None is keyed on what our line ADDS to our own board.
* This is not Image-specific: the same blind spot covers Y's removal aimed at our new threat, a steal, a blocker choice,
  and a Y turn that would race differently because our board grew.

## 3. Proposed design: the deploy counterfactual (DCF)

A lazily computed, memoised replay of the forecast against our board as the line leaves it, in the shape of the
existing `ForecastRemovalAlt` (`DuelChannel.h`):

1. **Key.** At the crossing (our end of turn in the lookahead line), the set of OUR permanents that are not in the
   forecast's `xv` start view, identity-folded: (printed name, copied face if any, power, toughness, counters, tapped).
   Tokens fold by (name, P/T). Empty key = the forecast as today (byte-identical).
2. **Gate (cheap, public + sampled information only).** Replay only when the key is non-empty AND the forecast side's
   pool for this sample (`Forecast::det_hand` plus its library) holds a card whose play reads OUR board: an
   `enter_as_copy_of_creature` card, targeted creature removal / bounce / steal, or a sweeper; and its board could cast
   it (mana or an Aether Vial at the right charge). Every other line reads the forecast unchanged.
3. **Replay.** `MakeForecast` with the same determinisation, the same seed (common random numbers: turns before the
   divergence agree) and `xv' = xv + the keyed permanents` (projected exactly as `Snapshot` would project them next
   turn: summoning sickness cleared, until-end-of-turn pumps gone). Y's engine then decides freely: copy the Hoof, copy
   something else, hold. No hand-written "Image copies the biggest ETB creature" rule (that would be a heuristic in the
   model and wrong whenever Y has a better play).
4. **Memo.** Per (sample, key), shared by every lookahead line with that key, `std::call_once` as `ForecastAlt::Lazy`.
   Composes with the removal key the way `RemovalCounterfactual` composes land and hand removals (one replay keyed on
   both); a counter chain (H5) replays on top of it.
5. **Budget.** Each replay costs a forecast game. Price it in the side's decision units (re-pricing, inert at an
   unlimited budget, so completeness at large budget holds); at a binding budget a line whose replay is not yet paid
   reads the base forecast (today's model), so nothing is made unfindable.
6. **Instrumentation.** `[duel-dev]` gains `dcf=<replays>/<reads>`; the A/B reads win% per deck pair (USER 12-26 objective).

## 4. Why not narrower

* A rule in `LookaheadOpponentCombat` that "an Image in the sampled hand copies our best creature" would need its own
  mana, timing, target and Vial logic, duplicating what Y's engine already does correctly when shown the board, and it
  is the forbidden shape (a heuristic standing in for the opponent's search).
* The defender model in `ai/DuelDefenderModel.h` (Wave, and set7's free Force of Vigor) covers answers during OUR turn;
  this defect is about Y's NEXT turn, which only the forecast plays.

## 5. Cost and scope

* Code: `DuelChannel.h/.cpp` (a `ForecastDeployAlt` beside `ForecastRemovalAlt`, the key at the crossing, the read in
  `LookaheadOpponentCombat`), `DuelRunner.cpp` (`MakeForecast` taking the extended `xv`), the gate's card classification
  (CardParams reads only). Estimated a few hundred lines plus unit tests (Image copies a Craterhoof deployed this turn;
  an empty key reads the base forecast byte-identically; the memo is shared).
* CPU: one extra forecast game per distinct deployed set per sample, gated to opponents whose pool can react. Measure on
  the small set (Merfolk vs Stompy first) before adoption.
* Default: a model completeness change (no option removed). Proposed default ON after the A/B; the adoption call is the
  USER's.

## 6. Repros the implementation must confirm

* `S7__Stompy__Merfolk__02` seq 31 (A T3): with the DCF, the Hoof-now line's win% drops in the samples whose Merfolk
  hand holds an Image (lethal crack-back), and a hold line (Mystic + Llanowar + Tutor now, a two-NO T4) is weighed.
* `S7__Stompy__Merfolk__01` seq 30: Natural Order -> Ghalta is priced against Image-Ghalta's Lord dump.
