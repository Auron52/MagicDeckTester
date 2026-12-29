# Duel forecast: the opponent cannot react to what we deploy this turn (deploy counterfactual)

Status: DESIGN ONLY (set7 fix group `tera`, item 3, 2026-12-28). Set8 evidence, measured options and costs: section 7
(set8 fix group `floor`, item 2, 2026-12-29). Not implemented: it is a new counterfactual family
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

## 7. Set8 evidence: the defender's NEXT-turn Parallax Wave (S8__Stompy__EE__01 seq 31-32; set8 fix group `floor`, item 2)

Added 2026-12-29 (logs/duel/s8fix-floor.md item 2). The same defect, with the defender's sorcery-speed answer instead of a
copy, and this time decided by a replay that prints every sample's dealt hand and forecast board.

### 7.1 The game

* Stompy (A, on the play) R3 main 1: Natural Order (sacrificing Elvish Mystic) fetched **Worldspine Wurm**. All 8 NC-K
  worlds read "win T4" for it (agree0=8, a single candidate, so no vote ran). The review's better line: NO -> Ghalta,
  putting Terastodon (on EE's two lands) and Elderscale Wurm from hand.
* Enchanted Evening (B) R3, holding Parallax Wave with Worldspine on the board: cast Wave (and played no land). R4: Stompy
  attacked with the Wurm, EE's Wave exiled it; R5 Opalescence and the loop exiled it for good; EE won R7.

### 7.2 What each sample's forecast did (replay `build/scratch/s8fix-floor/r1/`, set8 binary, digest 846614b81693a39a =
set8's; `MTG_DUEL_FC_TRACE=1 MTG_NCK_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=3`)

The forecast Stompy's R3 search reads is EE's own engine playing EE's next three turns, on one determinisation of EE's
hidden hand per NC-K sample (`MakeForecast` -> `DeterminiseSample`, DuelRunner.cpp), against **Stompy's board as it was
before Stompy's R3** (Forest, Turntimber Symbiosis, Elvish Mystic, Fyndhorn Elves: no Worldspine). EE's dealt hands (4 hidden cards + the
public Opalescence on top, from Sterling Grove) and its first two forecast turns (k=1 = EE's R3, k=2 = EE's R4):

| sample | dealt hand | k=1 (EE's R3) | k=2 (EE's R4) |
|---|---|---|---|
| 0 | Enchanted Evening, Sterling Grove, Plains, Enchantress's Presence | Presence + Grove | Enchanted Evening |
| 1 | Exploration, Heath, Foothills, Wild Growth | Wild Growth + Exploration | Presence + Opalescence |
| **2** | Enchanted Evening, **Parallax Wave**, Temple Garden, Presence | **Enchanted Evening** | Sprawl + **Wave** |
| 3 | Forest, Sterling Grove, Calming Verse, Idyllic Tutor | Grove | Opalescence |
| 4 | Temple Garden, Plains, Idyllic Tutor, Forest | -- | Opalescence |
| 5 | Forest, Calming Verse, Foothills, Utopia Sprawl | Sprawl + Opalescence | -- |
| 6 | Calming Verse, Wild Growth, Idyllic Tutor, Presence | Presence + Wild Growth | Sprawl + Opalescence |
| **7** | Foothills, **Parallax Wave**, Enchanted Evening, Sterling Grove | **Enchanted Evening** | Presence + Grove (Wave kept) |

So:

* **Wave is in the sampled hands**: 2 of 8 (the expected rate: 4 Waves in about 50 unseen cards, 4 dealt, about 29%), and
  four more samples hold a tutor (Sterling Grove, Idyllic Tutor) that can find one.
* **The forecast does not cast it on R3**: against two lands and two mana elves EE's engine spends its R3 on Enchanted
  Evening (5 mana), which is the right play against THAT board. Sample 2 casts the Wave on R4, after Stompy's R4 attack.
* **The defender model could not apply.** `dueldef::ApplyDefenderAttackerExile` (TurnSolver SimulateCombat, every
  search and rollout combat on a duel side) reads only a Parallax Wave PROJECTION on the defender's board at our
  combat. On R3 EE had none, and in the lookahead EE's board at Stompy's R4 is what `DevelopTo` copies from the forecast's
  k=1 end view: no Wave in any sample. Had the forecast cast one, the chain would have worked unchanged: DevelopTo
  carries `fade_counters` (Snapshot copies them), and Stompy's R4 rollout combat would have exiled the Wurm. (The la-trace
  of the s8fix-pin replay shows the same: 128 Worldspine-board lines, no Wave.)
* `dueldef::ApplyDefenderHandForce` (set7 tera-4) reads the dealt hand, but only for a FREE instant (Force of Vigor) in
  our declare-attackers window of the forecast's own turn. A Wave is a sorcery-speed permanent the defender must choose to
  cast INSTEAD of its development, so a hand rule "the Wave would have been cast" would replace EE's engine's choice
  with a hand-written one -- the forbidden shape of section 4.

### 7.3 Verdict: no contained fix; this is section 3's deploy counterfactual

The answer depends on what the defender's engine does when shown the board our line leaves, which only a replay of its
turn can say. Nothing narrower is sound: a "removal in the sampled hand is cast at our new creature" rule is the
heuristic section 4 rules out, and it would also be wrong here in the samples where EE's best R3 is still Enchanted
Evening (a one-turn clock through Wave + Opalescence may well outrank answering one Wurm).

### 7.4 Options and cost (measured on this replay)

The forecast's first turn (k=1) cost 0.4-4.8 s wall per sample on the 100 ms side budget (mean about 2.1 s; three turns:
28.6 s CPU for all 8 samples, `[duel-dev] round=3 by=A cpu_ms=28572`). Stompy's whole R3 decision was 80.6 s CPU.

1. **Full DCF (section 3).** Lazy, memoised per (sample, deployed-set key), every turn of the horizon replayed. Cost:
   about 3.6 s per (sample, key); Stompy's R3 deploys tens of distinct sets (each NO target, each Ghalta put subset), so
   tens of seconds to minutes per decision before the gate. Completeness-safe with the R1-style re-pricing (an unpaid
   replay reads the base forecast).
2. **Root-turn DCF, k=1 only (recommended first step).** Key only on what the line added during OUR CURRENT turn (the
   root turn), replay only the defender's next turn (k=1) and read the base forecast's k>=2 after it (stated
   approximation: k=2 onward develops as if k=1 had gone as forecast). This is exactly the set8 case (the Wave cast on
   R3, the attack on R4) and set7's Image (copy on the next turn). Cost: about 2.1 s per (sample, key); at 8 samples and
   5-20 distinct root deploy keys, +85 to +340 s of CPU per decision with no gate, i.e. 2-5x a Stompy turn.
3. **Gate (either option).** Replay only when the sample's dealt hand (`Forecast::det_hand`) holds a card whose play
   reads our board -- a fade-exile Wave, an exile/destroy-target (Oblivion Ring, Swords), a copy (Phantasmal Image), a
   steal -- **or a tutor that can fetch one** (Sterling Grove, Idyllic Tutor). Card-param driven, sample-specific, never
   a guess about the choice. Here: samples 2 and 7 (Wave) plus 0, 3, 4, 6 (tutors): 6 of 8, so for EE the gate buys
   little; for Burn (every burn spell targets creatures) nothing. The gate is honest but not a cost cure.
4. **Fold the key.** Our added permanents by (printed name, P/T, counters, tapped); a Ghalta put of Archdruid vs of
   nothing differ, two NO targets of equal name fold. Lines that add only lands, or only permanents no card in the gate's
   class can interact with, read the base forecast.
5. **Budget.** Charge each replay to the reading decision's units (re-pricing, inert at an unlimited budget), so a finite
   budget reads the base forecast for keys it cannot pay for and nothing becomes unfindable at a large budget.

Expected effect on the repro: in samples 2 and 7, EE's replayed R3 (Worldspine on the board) casts the Wave, the
lookahead's R4 attack meets it, and NO -> Worldspine falls from 8/8 "win T4" to at most 6/8; NO -> Ghalta (Terastodon
on EE's Forest + Temple Garden, killing Sprawl and Wild Growth with them) keeps EE off 4 mana and is not answered.
Whether that flips the vote also depends on the NO target being compared at all (s8fix-pin item 3: the target IS keyed,
`#tutK`; at R3 all worlds proposed the base target and no vote ran).

### 7.5 Owed before adoption

A build of option 2 with the gate and the re-pricing, its unit tests (EE with Wave in the dealt hand casts it at a
Worldspine deployed this turn and the next attack is exiled; an empty key reads the base forecast byte-identically; the
memo is shared across lines), then the repro (S8__Stompy__EE__01 R3) and a duel A/B on win% per pairing with the
CPU/turn reported (USER 12-26 objective). Model completeness, no option removed: proposed default ON after that A/B; the
adoption call is the USER's.
