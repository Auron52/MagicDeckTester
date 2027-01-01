# s12fix-fc: the searching side's model of the opponent's next turns (set11 fix queue items 9 and 11; speed 6 / 14)

Agents s12fix-fc (two, the second from `logs/duel/s12fix-fc-handoff.md`), 2027-01-01. Branch `wip/s12fix-fc` off
`origin/wip/ctl-int13kb` (888bbf2175). Inputs: logs/duel/set11-review/FIX-QUEUE.md items 9, 11 (and 6, 14),
EE-Merfolk.md, the s10fix-forecast and s11fix-fcast records, s11fix-lethal (in the base).

Inference first: the tree was never built. Syntax: `build/scratch/s12fix-fc/syntax_run.sh` (ctl-int13k's Release
compile_commands, paths rewritten to this tree; `-fsyntax-only` on DuelChannel.cpp, ManaPayment.cpp and the new unit
test), through the lane. RESULT: `SYNTAX DONE bad=0` at 8e30a117f0 + record (all three files OK, no warnings in the changed code; the first run,
queued by the previous agent, checked nothing because it resolved relative paths under the scratch dir). Two replays (r1, r2) through the lane on `build/scratch/duel/set11/mtg.s11`, the
exact set11 binary (int13k-b had not been built when they were queued), so they show the BASELINE behaviour, without any
fix of this branch or of int13k-b.

## Flags

| flag | default | kind |
|---|---|---|
| MTG_DUEL_LA_ISLANDIZE | **ON** | correctness (a rules fact the lookahead reads): a forecast Seas / kicked Tide Shaper / Harbinger developed into our lookahead state makes our land an Island there, and its "Enchant Forest" Aura falls off |
| MTG_DUEL_FC_HEX_COUNTS | **ON** (USER question Q1) | model of the other side: a Vodalian Hexcatcher the forecast cast is one our later own turns' counter model meets. Reverses the 12-10 cand11 exclusion |
| MTG_DUEL_LA_OPP_LOOP_SWEEP | **ON** | model of the other side: the forecast side's live Parallax Wave + Opalescence loop exiles every creature of ours its Wave may target, in its notional turn (before its attack and at its end), including creatures our line added and turns beyond the forecast horizon |

No prune, no lever on a choice of ours: every change corrects what the searching side believes the OTHER side will do or
what a rule makes of the board. No line of ours is removed at any budget, and "do nothing more" is untouched.

## Item 9: EE's forecast under-models Merfolk's next turns (S11__EE__Merfolk__01)

Three parts. 9a and 9b are fixed here. 9c is covered by int13k-b fixes from other branches and is listed as a repro check.

### 9a. The lookahead never islandized a forecast Spreading Seas -- FIXED (commit b7b2afda2d)

* **Mechanism.** `src/duel/DuelChannel.cpp` `DevelopTo` (the helpers `LaIslandizeOn` / `ProjectionIslandizes` sit just
  above it). Enchanted Evening's goldfish setup clears `GameState::deck_has_islandize` (GameState.h ~1740, default true),
  because EE holds no islandizer of its own. `DevelopTo` adds Merfolk's forecast Spreading Seas, with `islandize_target`
  set (Snapshot maps the link into our numbering, DuelChannel.cpp ~853), into EE's lookahead state, but it never set the
  stamp. So `LandTypeChangedToIsland` (SpellEffects.h ~3529) returned false at once. The Seas'd Forest kept tapping for
  {G}, Utopia Sprawl stayed attached and kept making mana (CR 305.7, 704.5m), and islandwalk never applied. The real
  channel's `Project` does stamp the state (DuelChannel.cpp ~1123), so only the lookahead was wrong.
* **Fix.** When any developed permanent islandizes (it has `islandize_target`, or its card has
  `nonbasic_lands_are_islands`), set `s.deck_has_islandize = true` and run `SweepOrphanedAuras(s)` before the type-statics
  refresh. A stamp is sound: it only gates a scan, and with no islandizer present the scan finds nothing.
* **Flag.** `MTG_DUEL_LA_ISLANDIZE`, default ON.
* **Unit test.** `test/unit/test_s12fix_fc.cpp`, "a Spreading Seas the forecast puts on our Forest makes it an Island in
  our lookahead state": the Seas islandizes our Forest #17 and sweeps Utopia Sprawl #45 in `LookaheadOpponentCombat`.

### 9b. Forecast Hexcatchers were left out of the own-turn counter model -- FIXED (commit b7b2afda2d), USER question Q1

* **Mechanism.** `src/ai/ManaPayment.cpp` `DuelOtherSideShowsHexcatcher` returned `n > duel_fc_hex`: a Hexcatcher the
  forecast added to the line was ignored. That came from the cand11 decision of 12-10 (duel-handoff.md: "Reacts to a
  predicted-future Hexcatcher too early"), made in the single-determinisation era, when one sampled hand decided every
  line. Under the NC-K vote each world's forecast is that world's own sample of the hidden hand, and the lookahead
  already trusts it for everything else the forecast side does (attackers, lords, removal hits). Excluding only its
  counter made every EE line optimistic against Merfolk. In S11__EE__Merfolk__01 r4 Merfolk's forecast cast Hexcatcher on
  its turn (as the real Merfolk did), and EE's next-turn Parallax Wave resolved in the lookahead in every world (the Wave
  + Opalescence lock, "win T6-T9"), while the real Wave was countered three times (seq 61-64).
* **Fix.** With the flag ON, every controller-1 Hexcatcher counts, the forecast ones included (`n > 0`). The root turn is
  untouched: no forecast turn has run there, so `duel_fc_hex` is 0 and both forms agree. Only a LATER own turn of a line,
  after the notional turn that cast it, meets the Hexcatcher.
* **Flag.** `MTG_DUEL_FC_HEX_COUNTS`, default ON (`DuelFcHexCountsOn()`; ManaPayment.h is deliberately untouched, the test
  declares it).
* **Unit test.** "a Vodalian Hexcatcher the forecast casts is one our later turns' counter model reads": after the
  forecast turn `duel_fc_hex == 1` and `DuelOtherSideShowsHexcatcher(s) == DuelFcHexCountsOn()`; with the flag on the
  fodder index is found.

### 9c. What else seq 40-45 and seq 76 need (int13k-b fixes, not changed here)

* **seq 76 (r6): `[duel-dev]` forecast turn 1 had `atk=1`.** Merfolk's Image, flashed with Vial during EE's own turn,
  was missing. The int13k-b `MTG_DUEL_FC_EOT_WINDOW` (s11fix-fcast: the forecast side's searched end-step window, which
  includes the Vial put at EE's end step) should put it in. Islandwalk in the mirror combat is s11fix-lethal's
  `LaMirrorRelink`, also in int13k-b. Both are in the int13k-c repros; left alone here as instructed.
* **What would confirm them (int13k-c, S11__EE__Merfolk__01, `stop_after_round 6`, `MTG_DUEL_FC_TRACE=1
  MTG_DUEL_LA_TRACE=1`):** at r6 A main 1 (seq 76), the `[fc-trace]`/`[duel-dev]` forecast turn 1 for Merfolk shows an
  end-step Vial put of Phantasmal Image (copying Master) and `atk >= 2`; the `[la-trace]` combat for that turn shows the
  islandwalkers unblocked against EE's Seas'd Forest (with 9a, the Forest reads as an Island in EE's own state too, and
  Utopia Sprawl is gone from `ours:`); and the vote reads EE's death that turn (no 8/8 `T7-T8` row).
* **seq 40 vote, reproduced by r1 (S11__EE__Merfolk__01, stop 4, the set11 binary).** Identical to set11: cand 1 (played,
  the attack line) `nw nw T6 T7 nw nw T9 T7` (4/8); cand 0 (`#refl`, the attack hold) `nw T10 T8 T8 nw nw nw nw` (3/8),
  dropped by the sound bound; then Presence attacks at seq 45 (EE 18 -> 15, Merfolk's return swing takes EE to 7 later).
  In EE's r4 lookahead the forecast-developed Hexcatchers are on Merfolk's board (`theirs: ... Vodalian Hexcatcher
  (opp)(3)`), which the set11 binary's counter model ignores: that is 9b's input. No Merfolk forecast casts Spreading
  Seas in EE's r4 horizon (the Seas came in r6), so r1 cannot show 9a; the stop-6 repro on int13k-c does. With 9a, 9b
  and the int13k-b window in, the expected play at seq 40-45 is fewer attack wins or a hold.
* **Not coded: the single-counter Hexcatcher model.** TurnSolver `apply_one` (~88370) models one counter per spell, but
  each untapped Merfolk can pay for another activation (seq 61-64: three counters on one Wave). Proposal: a lever
  (default OFF) that lets the model counter again while Merfolk fodder remains and the caster cannot pay; USER question
  Q2. It overlaps FIX-QUEUE item 13 (Opalescence with 0 spare into an untapped Hexcatcher), so it should be built
  together with that item.

## Item 11: Merfolk's forecast is optimistic one turn before EE's lock (S10r__Merfolk__EE__00 seq 46)

* **The question the review left open** was "no sampled EE hand held Opalescence" versus "the forecast omits the loop".
  The set11 trace already refutes the first for sample 0: its forecast of EE holds the lock (turn 2 `hit=5`; turn 3
  Enchanted Evening `hit=3`), yet world 0 read `win T7`. r2 (S10r__Merfolk__EE__00, stop 4, the set11 binary) reproduced the
  set11 vote exactly (cand 2 `T7 T7 T7 T6 T11 T7 T7 T10`, played; even `<pass>` reads 8/8). Its `[fc-trace]` of the 8 EE
  samples at r4 A: **4 of 8 (samples 0, 1, 3, 5) forecast the full lock** (Opalescence in round 6 with `x_creatures=[]`
  after it, Enchanted Evening in round 7); samples 2, 4, 6, 7 hold no Opalescence route in the horizon (Calming Verse /
  Presence / a second Wave hands). So "no sampled hand held Opalescence" is refuted, and the 8/8 is a lookahead defect.
* **Mechanism (a), confirmed in code.** Our lookahead removed our creatures in the forecast side's turns only by the
  forecast's hits (`apply_hits` in `LookaheadOpponentCombatImpl`, DuelChannel.cpp ~5178), and a hit names one of OUR card
  numbers on the board the forecast was made from. A creature the line ADDED (Silvergill Adept and Tide Shaper cast at
  seq 46, and every creature of a later notional turn) is in no forecast game: `FcAddEligible` (DuelChannel.cpp ~881)
  keeps creature additions out of the addition counterfactual ("a creature we add already fights the forecast's
  attackers in the lookahead's own combat"), which holds for combat but not for a removal engine. The lookahead's only
  loop sweep, "ALWAYS-SWEEP IN THE LOOKAHEAD", is OUR loop sweeping THEIR creatures (it runs when our own provider is
  Enchanted Evening). `PerformWaveOpalSweep` (SpellEffects.h ~32142) sweeps for the active player's own Wave only. So
  EE's loop never met Merfolk's new creatures in Merfolk's lookahead.
* **Mechanism (c), the same gap beyond the horizon.** Beyond the forecast horizon no turn of the other side removes
  anything. Only our attackers meet the loop, through `dueldef::ApplyDefenderAttackerExile` in our own combat (which
  does know the loop). Creatures kept home survive, and so does every creature that does not attack into it.
* **Mechanism (d), the larger one, found in r2: the Wave's counters never reconcile between our line and the
  forecast.** In the r2 `[la-trace]` for cand `Tide Shaper`, EE's Wave in Merfolk's state is at `[fc=2]` after the T4
  attack and `[fc=0]` after the T5 attack. The defender model (`dueldef::ApplyDefenderAttackerExile`,
  DuelDefenderModel.cpp ~339-415) spends a counter on every attacker whose exile removes damage, until the counters run
  out. The real EE did not: at seq 50 it exiled 2 of 3 attackers and kept 3 counters, cast Opalescence in r5, and looped
  at its end step (seq 63-64: Tide Shaper x2 and Silvergill exiled, Lord and Mistbinder re-exiled for good). So when the
  forecast's round-6 Opalescence develops into Merfolk's state, the Wave there has no counter, the loop is not live, and
  nothing sweeps. Of about 13.1k lookahead exits at T5-T6 with Opalescence developed, only 656 have a Wave with counters
  (the rest `fc=0` or no Wave). Two rules gaps sit on the same path: `DevelopTo` copies a present projection's card and
  until-end-of-turn pumps but not its `fade_counters` (DuelChannel.cpp ~4736-4752), so the forecast's refilled Wave
  never reaches our state; and nothing applies fading at the forecast side's upkeep (CR 702.32a), so a 0-counter Wave
  stays on its board as a 4/4 attacker and keeps our linked creatures exiled forever. **Not coded; next fix, in order:**
  (d1) the forecast side's upkeep in `one_turn`: each of its fading projections loses a counter, or is sacrificed with
  none (its linked exiles return to us): a rules fact, default ON; (d2) `DevelopTo` takes the view's `fade_counters`
  when the view's Wave has MORE than ours (a Wave gains counters only by re-entering, i.e. the forecast's loop or blink
  refilled it): a sound sync, default ON; (d3) the defender model keeps a Wave's last counter (so the loop stays
  reachable) when the defender's sampled hand or the forecast shows Opalescence next turn: a model of the opponent's
  choice, lever default OFF until measured, USER question Q3. Only (d1)+(d2)+(d3) together make the r4 lines meet the
  lock; `LaOppLoopSweep` is the sweep they then trigger.
* **Mechanism (b), an Image copying the Wave, read as unanswered.** This is not a separate defect. With the loop live,
  the fix below exiles an animated Image-Wave like any other creature of ours. With the loop broken (our Image-Wave
  exiled EE's Wave in our line), EE's later answer is the forecast's business (in the real game an Oblivion Ring, r6).
  The O-Ring on an Image that did not exist when the forecast was made is the same addition gap for noncreature
  additions, which the addition counterfactual already covers (an Image-Wave is a creature only under Opalescence;
  `FcAddEligible` reads the PRINTED card, so an Image is out). Left as a stated gap.
* **Fix.** `LaOppLoopSweep` (DuelChannel.cpp, above `DevelopTo`), called in `one_turn` before the forecast side's attack
  (after its hits and its precombat development, beside our own always-sweep) and at its end (after the end-of-turn
  development, for a loop its main 2 completed). When the forecast side's PUBLIC board in our state shows the live loop
  (`dueldef::DefenderAttackerExile(s).loop`: an Opalescence, at most one Sterling Grove, a Wave holding the counters to
  exile its enablers and itself), every creature of ours its Wave may target (`FadeExileTargetLegal(s, q, 1)`: no
  shroud, hexproof or protection from white) is exiled for good through `ctrlinject::ApplyOwnerOp(Exile)`. This is what
  the real Enchanted Evening does: it sweeps every targetable creature at the first window of its turn while the loop is
  live (USER 2026-12-11 Q2, "Always sweep makes sense for any opponent creatures"; its provider's
  `DuelAlwaysSweepsCreatures`), and the loop costs it nothing. It runs on turns beyond the horizon too (`tf == nullptr`),
  because the sweep sits before the early return.
* **Stated approximations.** Always-sweep is assumed for any list that shows the loop (only Enchanted Evening's does in
  the small set). The Wave's counters in our state stay as the view has them (the loop refills them; the next development
  syncs them). A creature we flash in at its end step (the hold walk's end step runs after `one_turn`) is not swept in
  that same turn.
* **Flag.** `MTG_DUEL_LA_OPP_LOOP_SWEEP`, default ON (a model of the other side's play: it removes no line of ours at any
  budget). `=0` restores the int13k-b lookahead.
* **Unit tests.** "the forecast side's live Wave + Opalescence loop sweeps a creature our line added" (Silvergill #39,
  not on the forecast's board, is exiled in the notional turn), and "no loop (no Opalescence on its board) sweeps nothing"
  (a Wave alone is the defender model's business in our attacks, not a sweep).
* **Tide Shaper's kicker on Merfolk's own lands (#43, #8).** Not dominated: Kumena's Speaker gets +1/+1 while its
  controller controls an Island (or another Merfolk), and the parent's vote review found the kicker on an own land legal
  and useful in some cases. No change and no prune, as instructed.

## Speed items 6 and 14 (not coded)

* Dev time in those turns is almost all counterfactual games, not main forecasts: S10r r6 B has 11 s of main forecast
  against 15.33M cpu_ms of development; r5 A has 4.9 s against 10.64M.
* The likely driver: addition-counterfactual games (Merfolk is not on the addition blind list) played against lock
  boards, whose no-win tails are expensive. No sound fold was found. The Wave's fade counter matters to the defender
  leaf, so additions cannot be folded by name.
* Item 11's sweep may change this shape on Merfolk's side: against a live loop its lines now lose their creatures in the
  notional turn, so the later turns of those lines are shorter. This is a side effect, not a speed fix, and it is
  unmeasured.
* Next step (not run: a set11 r6 turn costs 4+ CPU-hours on one lane slot): replay S10r__Merfolk__EE__00 r6 with
  `MTG_DUEL_CF_TRACE=1` (`[duel-cf] made set=... units=` lines) to attribute the units per counterfactual family, then
  look for sound cuts. Never fewer or shorter forecasts (USER 12-31).

## Next round (not started here; no new replays were run, per the parent)

1. **Item 11 mechanism (d), in this order** (details under item 11): (d1) fading at the forecast side's upkeep in
   `one_turn` (a 0-counter Wave projection is sacrificed and its linked exiles return; otherwise it loses a counter),
   default ON, rules fact; (d2) `DevelopTo` takes the view's `fade_counters` when the view's Wave has more than ours
   (a refill by the forecast's loop or blink), default ON, sound sync; (d3) the defender model keeps a Wave's last counter
   when the defender's sample or forecast shows Opalescence next turn, lever default OFF, USER Q3. Repro:
   S10r__Merfolk__EE__00 stop 4 with `MTG_DUEL_LA_TRACE=1 "MTG_DUEL_LA_TRACE_CAND=Tide Shaper"`; expected: the T5-T6
   exits with Opalescence developed show a Wave with counters, `opp loop sweep` lines fire, and fewer than 8/8 wins.
2. **Item 9: the multi-counter Hexcatcher model** (Q2), together with FIX-QUEUE item 13.
3. **Item 11 residual (b):** an Oblivion Ring on an Image that did not exist when the forecast was made (noncreature
   addition read by its printed card). Stated gap; look at it only if the int13k-c repro shows it deciding a vote.
4. **Speed items 6 / 14:** the `MTG_DUEL_CF_TRACE=1` attribution replay of S10r__Merfolk__EE__00 r6 (4+ CPU-hours on one
   slot), then sound cuts per counterfactual family. Never fewer or shorter forecasts.

## Repros (for int13k-c)

All through the lane, from the set11 manifest (build/scratch/duel/set11/manifest.json), with `MTG_DUEL_FC_TRACE=1
MTG_DUEL_LA_TRACE=1`. Manifests: `build/scratch/s12fix-fc/r1/m.json` and `r2/m.json` (copy them and set
`stop_after_round`).

| repro | stop | expected play with this branch |
|---|---|---|
| S11__EE__Merfolk__01 | 4 | seq 40-45: fewer attack wins in the vote, or a hold of Presence. In `[la-trace]` for cand `Utopia Sprawl(x1)@17 #rad1`, the Wave of EE's next turn meets the forecast Hexcatcher (9b) |
| S11__EE__Merfolk__01 | 6 | seq 76: EE reads its death (no 8/8 win row). After a forecast Seas on Forest #17, `[la-trace]` `ours:` shows #17 as an Island and no Utopia Sprawl (9a). The 9c items confirm the int13k-b window and relink |
| S10r__Merfolk__EE__00 | 4 | seq 46: `[la-trace]` shows `opp loop sweep (pre-attack) exiled=N` in the lines where EE's developed Wave still has counters with Opalescence (about 5% of the T5-T6 exits in r2). The 8/8 itself is expected to stay until (d1)-(d3) land: most lines drain the Wave to `fc=0` first |
| unit | -- | `mtg-test -tc="s12fix-fc*"`: 4 cases |

## USER questions (default taken in each case; nothing waits on an answer)

* **Q1. Reverse the 12-10 cand11 exclusion of forecast Hexcatchers? Default taken: YES (`MTG_DUEL_FC_HEX_COUNTS` ON).**
  The exclusion was made when one sampled hand decided every line ("reacts to a predicted-future Hexcatcher too early").
  Under the NC-K vote each world's Hexcatcher is that world's own sample, and the lookahead already trusts the same
  forecast for the opponent's attackers, lords and removal. Numbers: S11__EE__Merfolk__01 r4, Merfolk's forecast cast
  Hexcatcher in its turn in the worlds that held it, and EE's next-turn Wave resolved in the lookahead in every world
  (the lock, "win T6-T9"); the real Wave was countered three times (seq 61-64) and EE lost in round 6. The risk on the
  other side of the call is the original one: a world whose sampled hand holds a Hexcatcher now plays around it a turn
  early. No A/B was run (the tree is not built); the int13k-c repro above is the first measurement.
* **Q2. Model more than one Hexcatcher counter per spell?** Proposal: a lever, default OFF, letting the own-turn model
  counter again while Merfolk fodder remains and the caster cannot pay the {1}. Seq 61-64 shows three counters on one
  Wave; the current model stops at one. Not built here; it belongs with FIX-QUEUE item 13.
* **Q3. Should the defender model keep a Wave's last counter for the loop?** Default taken: not built (it is the
  opponent's choice, so a lever default OFF plus an A/B). Numbers: S10r__Merfolk__EE__00 r4, the model drained EE's
  Wave from 5 to 0 over Merfolk's T4 and T5 attacks in most lines, while the real EE spent 2 and kept 3 for its
  Opalescence loop; with the Wave empty, the lock never forms in Merfolk's lookahead, and 8/8 worlds read wins that
  the real game (EE won in round 8) did not give.
* Information, not a question: the Tide Shaper own-land kicker is left branched (legal, useful with Kumena's Speaker).
