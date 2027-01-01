# s12fix-fc2: the forecast side's Parallax Wave in the searching side's lookahead (set11 item 11, mechanism (d))

Agent s12fix-fc2, 2027-01-01. Branch `wip/s12fix-fc2` off `wip/s12fix-fc` tip b60f17165e (which is int13k-b + the fc
fixes; this work extends fc's `LaOppLoopSweep` and `DevelopTo`). Scope: the fc record's "Next round" items 1(d1), 1(d2),
1(d3) (logs/duel/s12fix-fc.md, item 11, mechanism (d)). Evidence: build/scratch/s12fix-fc/r2/ (S10r__Merfolk__EE__00,
stop 4, the set11 binary, `MTG_DUEL_LA_TRACE=1 "MTG_DUEL_LA_TRACE_CAND=Tide Shaper"`), read only. No replay was run and
the tree was not built (inference first). Syntax: `build/scratch/s12fix-fc2/syntax_run.sh` (ctl-int13k's Release
compile_commands, paths rewritten to this tree; `-fsyntax-only` on DuelChannel.cpp, DuelDefenderModel.cpp and the new
unit test) through the lane: **`SYNTAX DONE bad=0`** (all three files OK; the only warning is the borrowed PCH's
`-Winvalid-pch`, no warning in the changed code). No header is touched, so the PCH mismatch cannot hide a change.

**No header was changed** (DuelChannel.h, DuelHooks.h, DuelDefenderModel.h are untouched, so the combined build stays
incremental): the d3 hook is a function pointer defined in DuelDefenderModel.cpp and declared `extern` in DuelChannel.cpp
and the unit test. Files: `src/duel/DuelChannel.cpp`, `src/ai/DuelDefenderModel.cpp`, `test/unit/test_s12fix_fc2.cpp`,
`CMakeLists.txt` (the test).

## Rules reading (checked against `.claude/skills/mtg-rules.md` and cards.json)

* Parallax Wave (cards.json): "Fading 5 ... At the beginning of your upkeep, remove a fade counter from it. If you can't,
  sacrifice it. / Remove a fade counter from this enchantment: Exile target creature. / When this enchantment leaves the
  battlefield, each player returns to the battlefield all cards they own exiled with it." Params `fading_counters 5`,
  `fade_exile_target_creature`.
* mtg-rules.md (keyword table): Fading N -- remove one at your upkeep; if you CAN'T (none left), sacrifice it (CR
  702.32a), so a Wave at 0 survives until its controller's next upkeep and dies then. Contrast Vanishing.
* The leave trigger returns every card exiled WITH THAT OBJECT (CR 607.2a, 610.3c); a Wave that exiles itself and comes
  back is a new object with five counters (CR 400.7), and the cards linked to the old object return when it leaves. This
  is the engine's model too (SpellEffects.h FadeExilePermanent / ReturnExiledUntilLeaves / PerformWaveOpalSweep), and a
  duel projection leaving returns our cards linked to it (FireLeavesBattlefieldTriggers: `m_number >= kDuelProjectionBase`).
* The real Enchanted Evening's top-up (PerformWaveOpalSweep, "NO TARGET"): with the loop legal and nothing to exile, a Wave
  below five with nothing attached is blinked back to five; a Wave whose linked cards are all the opponent's creature
  cards is RELEASED by the same cycle (they return, the fresh Wave exiles them for good). "So fading never kills a Wave
  that sits beside an Opalescence" (design 4.4).

## Flags

| flag | default | kind |
|---|---|---|
| MTG_DUEL_LA_FADE_UPKEEP | **ON** | (d1) rules fact of the other side's board: fading at the forecast side's upkeep in our lookahead, with the live loop's top-up |
| MTG_DUEL_LA_FADE_SYNC | **ON** | (d2) sound sync of the other side's public board: a Wave the forecast refilled takes the forecast's count (when ours could pay for that refill) |
| MTG_DUEL_DEF_WAVE_RESERVE | **OFF** | (d3) a model of the defender's CHOICE (a lever for the USER, Q3): the defender model keeps the Wave counters its coming loop needs |

None removes a line of ours at any budget; "do nothing more" and every root are untouched. (d1) and (d2) correct what
the searching side believes the other side's board does; (d3) changes only how the modelled defender spends counters.

## (d1) Fading at the forecast side's upkeep -- MTG_DUEL_LA_FADE_UPKEEP, default ON

* **Mechanism.** `src/duel/DuelChannel.cpp` `LookaheadOpponentCombatImpl`: the forecast side's notional turn untapped its
  projections ("Its untap step.") and went straight to its development; no upkeep ran, so its Wave kept its counters
  from one notional turn to the next, and a Wave at 0 stayed on its board for ever (a 4/4 attacker under Opalescence)
  while holding our linked exiles. In the r2 trace 25489 of the 31493 hook entries (81%) show EE's Wave at `[fc=0]`, and
  every one of the 11853 T5-T6 turns that began with a Wave and ended with an Opalescence began at `[fc=0]`.
* **Fix.** `LaOppUpkeepFading` (above `DevelopTo`), called right after the untap step of every notional turn (also beyond
  the forecast horizon: it is a rule of its board, not a forecast event) and after the untap of each forecast extra turn.
  Each fading permanent the forecast side controls in our state (`dueldef::ProjectionBaseDef(p)->params.fading_counters`)
  loses a counter, or with none is sacrificed: erased, then `FireLeavesBattlefieldTriggers(s, 1, card)`, which returns the
  cards of ours linked to it under our control (ReturnExiledUntilLeaves), then the type-statics refresh and the orphaned
  Aura sweep. Under `g_tap_speculating` (no play events).
* **The live loop's top-up first.** When its public board shows the loop legal for that Wave at its upkeep (an
  Opalescence, at most one Sterling Grove, and the Wave holding 1 + groves counters), a fade-exile Wave below its fading
  count, with nothing attached and only our creature cards linked (or none), is set to its fading count (its links become
  exile for good: the release) and then fading takes one. This is the real EE's top-up, which falls in OUR end step,
  before its upkeep. Without it, d1 would make a live loop decay away a few notional turns past the forecast horizon,
  where no view refills it.
* **Side effect to know.** A sacrificed Wave is missing from our state from then on, so the next notional turn's
  counterfactual selection (RemovalCounterfactual / ForecastAlt, which switch to the forecast played without a starting
  permanent the line "removed") reads the forecast played without that Wave -- which is what the rest of the game looks
  like without it. Cost: the same lazy alternative game a line that removed the Wave already reads (at most one per world).
* **Stated approximations.** A linked card that would not be targetable when it returns (hexproof) is treated as
  re-exiled by the top-up; a fading token-maker's tokens (Saproling Burst) are not shrunk (no small-set deck plays one).
* **Trace.** `[la-trace]   opp upkeep fading: <name> fc a->b [(loop top-up)]` / `... sacrificed (linked returned=N)`.
* **Unit tests** (`test/unit/test_s12fix_fc2.cpp`): "d1: at its upkeep the forecast side's Wave loses a counter, or with
  none is sacrificed and our card returns" (0 counters: Wave gone, our linked Adept #39 back on the battlefield; 2
  counters: 1 left, the Adept still linked in exile) and "d1: a live Wave + Opalescence loop tops its Wave up before
  fading, and its linked card stays exiled" (1 counter + Opalescence: 4 after the upkeep, #39 exiled for good, the Wave's
  link digest cleared).

## (d2) A Wave the forecast refilled takes the forecast's count -- MTG_DUEL_LA_FADE_SYNC, default ON

* **Mechanism.** `DevelopTo` (DuelChannel.cpp) copied a present projection's card and until-end-of-turn pumps from the
  view, but not its `fade_counters`. So when the forecast side's loop (or a blink) brought its Wave back with five, our
  state kept whatever our own combats had left (0 in every r2 line that reached the lock turn), and the loop the forecast
  played could never be live in our state.
* **The refill test, and why it is not "the view is higher than ours".** The forecast's other side is passive
  (PlayForecast: "X passive"), so the forecast's Wave never loses counters to our attacks, while the defender model
  spends them in every line that attacks. The view is therefore above ours almost always WITHOUT any refill (r4: ours
  5 -> 2 after the T4 attack, the forecast's 5 -> 4 after its upkeep), and syncing then would hand back counters the
  defender already spent. The brief's "when it is higher than ours" would have done exactly that, so the test is the
  FORECAST's own refill: (1) the view's count is at least the card's fading count (5) -- every view is taken after the
  forecast side's upkeep, which removed one from a Wave that was already there, so a 5 means it re-entered in that very
  turn; this covers the forecast's first turn, whose baseline the lookahead does not keep (adding one would have meant
  changing the Forecast struct in DuelChannel.h); or (2) the view's count is higher than the forecast's own count in the
  view before it (the previous turn's end board, or this turn's combat board for the end board).
* **And ours must be able to pay for that refill.** The sync is applied after the view's additions are on the board (the
  Opalescence the forecast cast that turn), and only where OUR state's Wave could have run the loop that refilled the
  forecast's: an Opalescence on its side, at most one Grove, and the Wave holding 1 + groves counters. A Wave our own
  combats drained below that cost cannot loop in our state, so it keeps its count (and d1 has usually sacrificed it at
  that upkeep). A synced Wave re-entered (a new object), so the cards of ours linked to the old one return at once; the
  live loop then re-exiles them for good at the next sweep point (fc's `LaOppLoopSweep` runs right after each
  development), which is the forecast's own release.
* **Trace.** `[la-trace]   fade sync (combat|end) N theirs: ...`.
* **Unit test.** "d2: a Wave the forecast's loop refilled takes the forecast's count; one it did not keeps ours": start
  Wave 4; (a) the forecast casts Opalescence and shows the Wave at 5, ours at 2 -> upkeep 1 -> synced to 5; (b) the
  forecast shows 3 (upkeep only, above ours all the same), ours 2 -> 1, not synced; (c) the forecast refilled, ours 0 ->
  sacrificed at the upkeep, not revived.

## (d3) The defender keeps the counters its loop needs -- MTG_DUEL_DEF_WAVE_RESERVE, default OFF (USER question Q3)

* **Mechanism.** `src/ai/DuelDefenderModel.cpp` `ApplyDefenderAttackerExile`: without the loop live, the modelled
  defender spends a counter on every attacker whose exile removes damage until the counters run out. S10r__Merfolk__EE__00
  r4 (seq 46-50): the model took EE's Wave 5 -> 2 at Merfolk's T4 attack and 2 -> 0 at T5 in every line that reached the
  lock turn, while the real EE exiled 2 of 3 attackers at seq 50, kept 3 counters, cast Opalescence in r5 and looped at
  its end step (seq 63-64).
* **Fix (the lever).** When this sample shows the defender's Opalescence arriving and the loop is not live yet, the
  most-charged Wave keeps `reserve = upkeeps + 1 (the self-exile) + groves (one Sterling Grove to exile first)` counters,
  and only the rest is spent. `upkeeps` comes from `dueldef::g_loop_upkeeps` (registered by DuelChannel.cpp
  `DefenderLoopUpkeepsForModel`): 1 when the sample's dealt hand holds an Opalescence (g_defender_hand, the root turn
  only), else `k' - k + 1` for the first forecast turn k' >= k (k = its next notional turn, the hook's convention) whose
  combat or end board shows one, read only inside the forecast horizon (where the lookahead hook reads the same forecast
  on the same line anyway); 0 = no signal, no reserve. The real EE's 3 is exactly `1 + 1 + 1` (Opalescence in hand, one
  Grove). Not kept when it cannot help (two or more Groves; the Wave already below the reserve), and never when this
  combat would then kill the defender (its unblocked damage after the reserved picks reaches its life): facing lethal it
  spends everything. `DefenderAttackerExile().capacity` (the kill-trust predicate DefenderShowsAnswer) is unchanged.
  With the lever off the code path is byte-identical (reserve 0).
* **Unit test.** "d3: the defender-loop hook reads this sample's forecast, and the reserve lever keeps the loop's
  counters": a forecast with Opalescence in its second turn gives upkeeps 2 at our turn 5 and 1 at turn 6; three 2/1
  attackers into Wave 5 + Grove: default arm exiles 3 (Wave at 2); with `MTG_DUEL_DEF_WAVE_RESERVE=1` it keeps 4 and
  exiles 1 (Wave at 4) at 20 life, and still exiles 3 at 2 life (lethal). Run the case once with the env var set to
  check the lever arm.

## Measured by reading: the fc record's 656 figure after (d1)+(d2)

Script: `logs/duel/s12fix-fc2-count2.py` (copy of build/scratch/s12fix-fc2/count2.py) over build/scratch/s12fix-fc/r2/err.txt (read only). It reproduces the fc
record's count (13137 T5-T6 lookahead exits with Opalescence in play -- an animated enchantment on EE's side -- of which
658 have a Wave with counters; the fc record said ~13.1k / 656), then applies (d1) and (d2) to each hook from its entry
board and its forecast view:

* **Every one of those turns ENTERS with EE's Wave at 0** (11853) or with no Wave (1284). The 658 with counters at the
  exit are all Waves the view developed that turn (a second Wave the forecast cast, `[fc=5]`), not the original.
* With (d1)+(d2): each 0-counter Wave is sacrificed at that upkeep (d2 cannot revive it: it refills only a Wave that
  could pay for the loop), and the new Waves keep their counts. **Result: still 658 of 13137** -- in both bounds of the
  estimate (this hook's upkeep only, and with the earlier upkeeps of the line subtracted too). (d1)+(d2) alone do not
  make the r4 lines meet the lock, exactly as the fc record predicted: the forecast's own end board showed its Wave
  beside an Opalescence (a looping board) in 9223 of those turns, and none of our drained copies could follow.
* **(d1) without (d3) moves the other way.** In the 11853 turns the drained Wave now dies at EE's upkeep and the
  attackers the model exiled with it come back to Merfolk. The model's over-drain therefore gets cheaper for the attacker
  (exiled attackers return a turn later), so S10r's seq 46 vote may read even more wins with (d1)+(d2) than on int13k-b.
  That is the rules applied to a wrong board; the board is wrong because of the drain, which is (d3)'s business.
* **With (d3) on (reasoned, not measured).** In the 4 worlds whose forecast casts Opalescence in round 6 (samples 0, 1,
  3, 5 in r2's `[fc-trace]`), at Merfolk's T4 attack `upkeeps = 2` (rounds 5 B and 6 B), so EE keeps 2 + 1 + 1 (Grove) =
  4 counters and exiles one attacker (unless the attack is lethal); at T5, `upkeeps = 1`, reserve 3, so it exiles none.
  Round 5 B upkeep 4 -> 3, round 6 B upkeep 3 -> 2; the forecast's Opalescence develops, the loop is affordable (2 >= 1 +
  1), d2 syncs the Wave to the forecast's 5, and fc's `LaOppLoopSweep` exiles every targetable creature of Merfolk's
  before EE's attack (`opp loop sweep (pre-attack) exiled=N`). In samples 2, 4, 6, 7 (no Opalescence in the horizon, none
  in hand) nothing changes. The expected play is fewer than 8/8 wins at seq 46 with the lever on; the 4 non-lock worlds
  keep their reads.

## Repros (for int13k-c; manifests written, not run)

`build/scratch/s12fix-fc2/r1/` (stop 4) and `r2/` (stop 6): S10r__Merfolk__EE__00 from the fc r2 manifest, `run.sh` with
`MTG_DUEL_FC_TRACE=1 MTG_DUEL_LA_TRACE=1 "MTG_DUEL_LA_TRACE_CAND=Tide Shaper"` and `BIN` = the int13k-c binary. Run each
twice: as is, and with `MTG_DUEL_DEF_WAVE_RESERVE=1` (the d3 arm).

| repro | arm | expected |
|---|---|---|
| S10r__Merfolk__EE__00 stop 4 | default (d1+d2) | `[la-trace]   opp upkeep fading: Parallax Wave (opp) sacrificed (linked returned=N)` at the first EE turn after a drain; no T5-T6 exit with Opalescence shows the original Wave with counters (about 658 of ~13.1k show a new Wave, as before); seq 46 still 8/8 or more wins |
| S10r__Merfolk__EE__00 stop 4 | MTG_DUEL_DEF_WAVE_RESERVE=1 | in the lock worlds the T4/T5 exits keep the Wave at >= 2; at T5 (round 6 B) `fade sync (combat\|end) 1` and `opp loop sweep (pre-attack) exiled=N`; seq 46 reads fewer than 8/8 wins |
| S10r__Merfolk__EE__00 stop 6 | both | the parent's int13k-c repro to round 6: the r5 line where the real EE looped (seq 63-64) should be met by the lookahead in the reserve arm |
| unit | -- | `mtg-test -tc="s12fix-fc2*"`: 4 cases; once more with `MTG_DUEL_DEF_WAVE_RESERVE=1` |

## USER question (default taken; nothing waits on it)

* **Q3 (from the fc record, now with the lever built). Should Merfolk's (and every opponent's) model of Enchanted
  Evening keep the Parallax Wave counters its coming Opalescence loop needs? Default taken: OFF
  (`MTG_DUEL_DEF_WAVE_RESERVE=0`), as the brief asked.** It is a model of the opponent's choice, so it needs your call and
  a measurement. Numbers: S10r__Merfolk__EE__00 r4, the model drained the Wave 5 -> 0 over the T4 and T5 attacks in all
  11853 T5-T6 lookahead turns that began with a Wave and ended with an Opalescence; the real EE spent 2 and kept 3
  (= 1 upkeep + 1 self-exile + 1 Grove, exactly the lever's reserve with Opalescence in hand) and locked Merfolk out.
  With (d1)+(d2) on and the lever off, the count of such turns with a live Wave stays 658 of 13137 (all of them a second,
  new Wave), and the drained Wave now dies at EE's upkeep and RETURNS the attackers it exiled, so the attack lines get
  cheaper, not dearer. With the lever on (reasoned): in the 4 of 8 worlds whose forecast reaches Opalescence, EE keeps 4
  counters at T4 and 3 at T5, the Wave survives to round 6, the forecast's refill syncs, and the loop sweeps Merfolk's
  board in the lookahead. The risk on the other side: EE takes the damage of the attackers it lets through (it still
  spends everything when the combat would kill it), and a sampled Opalescence that never comes makes EE keep counters
  for nothing in that world. Recommendation: run the int13k-c repro in both arms, and if the reserve arm's seq 46 vote
  moves toward the real game, A/B the lever on the EE pairings (Merfolk, Stompy, Cyclone, Burn vs EE).
* Information: (d1)'s 0-counter sacrifice also sends the next notional turns of that line to the forecast played
  without the Wave (the counterfactual selection reads a missing starting permanent as removed). Stated above; I think
  it is right, but it is a behaviour you may want to know about.
