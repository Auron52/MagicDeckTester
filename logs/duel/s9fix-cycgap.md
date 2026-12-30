# s9fix-cycgap: Unpredictable Cyclone vs Enchanted Evening, Gap B and Gap D (2026-12-29)

Branch `wip/s9fix-cycgap`, based on `origin/wip/ctl-int13` at bcd172d3d0. Review: `logs/duel/set9-review/Cyclone-EE.md`.
Brief: `logs/duel/set9-review/FIX-BRIEF.md` (inference first: no build and no unit-test run here; every changed
translation unit passed `g++ -fsyntax-only` with the ctl-int11 flags, `logs/duel/s9fix-cycgap-syntax.sh`).
Design doc: `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md` (Gap B "BUILT", Gap D "BUILT").

Stayed out of eecyc's area (Ulamog attack-trigger answers, the Wave-returned O-Ring ETB, the Seething Song over-tap) and
s9slow-cyc's (the CPU cost of forecasting EE's turns). Item 1 ADDS forecast work, so it touches s9slow-cyc's cost; see
"Cost" under item 1.

## Item 1: Gap B, a Cyclone cast that EE answers before it ever fires

**Mechanism.** The duel development forecast (`MakeForecast` / `FillForecast` / `PlayForecast`, `src/duel/DuelRunner.cpp`)
plays the other side's next turns once per determinisation, BEFORE our turn, against the board we had then. The
lookahead hook (`LookaheadOpponentCombatImpl`, `src/duel/DuelChannel.cpp`) reads that game at every crossing of a line.
Its counterfactuals covered only REMOVALS (a land / mana creature gone, hand edits; `RemovalCounterfactual`,
`src/duel/DuelLandForecast.cpp`) and the other side's noncreature permanents (`ForecastAlt`). A permanent WE added this
turn was never on the forecast side's board, so EE's own engine never answered it there: every Cyclone line read as if
the Cyclone survived EE's turn.
* S9__Cyclone__EE__01 r6 seq 70-71: Cyclone #2 cast tapped out (Curator + 3 Remands in hand); EE Calming Verses it.
* S9__Cyclone__EE__00 r6 seq 94-102: Cyclone into EE's live Wave + Opalescence with Toxic Deluge in hand. NOTE: the
  real removal there was the Wave loop at OUR begin combat, which this fix does not model (see "Not covered"). The
  "win T6" credit in all 8 worlds is also Gap D's shape (A seat: the end-step walk's extra turn after EE's r6 turn was
  labelled r6), so item 2 changes that credit too.

**Fix: the ADDITION counterfactual** (`MTG_DUEL_FC_ADD_CF`, heurarm `DUEL_FC_ADD_CF`, DEFAULT ON; `=0` = the forecast
as made, the A/B control). A model completeness fix.
* `FillForecast` records `Forecast::start_ours` (our projection numbers on the forecast's starting board) and always
  builds the set-keyed `ForecastRemovalAlt` maker.
* `RemovalCounterfactual` lists each of our permanents not in `start_ours` that is eligible (`FcAddEligible`: ours,
  nontoken, nonland, printed noncreature, not an Aura) as a `ForecastRemoval` with `dest = 8`, its projection
  (`SnapshotPerm`, Snapshot's per-permanent body, extracted) and the round it entered (`k` if `entered_this_turn`,
  else 1). The key packs the round and a 24-bit hash of the projection (`FcAddKey`), so a cached game is a pure function
  of its key. Additions share the cache and the game with land / hand counterfactuals.
* `PlayForecast` (new trailing `adds` parameter) puts each addition on the forecast side's board at the start of its
  round (`InsertForecastAdditions`, then the type statics, so under their Opalescence our Cyclone is a 5/5 there). Its
  hits (`ForecastHit`) reach the line as for any forecast turn.
* Approximations: a permanent added in round 2 and read at round 3 is dated to round 1; a line with an addition reads
  no H5 counter replay (as for a land counterfactual).
* Not covered: creatures (Emrakul put at the end step, the s9fix-deck copy face), and EE's answers inside OUR turn (a
  Force of Vigor pitched at our end step, the Wave + Opalescence loop at our begin combat). The forecast is the other
  side's turns only.

**Kind / default:** model completeness, DEFAULT ON, heurarm slot for the A/B.

**Cost (FLAG FOR THE PARENT TO MEASURE; overlaps s9slow-cyc).** One lazy forecast game per distinct addition set a
lookahead line reaches inside the horizon, per determinisation. For Cyclone that is about one key per round per world.
EE adds several enchantments a turn, and a Wave's fade count is in the key, so EE's own searches may build several
per world, and EE forecast games already cost ~16 s each in S9__Cyclone__EE__01. Measure CPU with
`MTG_DUEL_FC_ADD_CF=0` against `=1` on the Cyclone-EE pairings before integrating. If EE's side is the cost, the
narrowest cut is to read additions only where the forecast side holds an answer type; that would be a lever, not done here.

**Repro the build must confirm:** S9__Cyclone__EE__01 (`--seed 10410022 --game-index 9821`), r6 A, seq 70-71, with
`MTG_DUEL_STOP_AFTER_ROUND=6 MTG_NCK_TRACE=1`: the Cyclone-tapped-out candidate should lose its T7/T8 credit in the
worlds where EE holds Calming Verse / FoV, and `Mountain` (hold Remand) should win the vote. Compare `=0` / `=1`.
Unit tests: `test/unit/test_s9fix_cycgap.cpp` (item 1 cases).

## Item 2: Gap D, not cycling when the Cyclone resolves (4 of 6 games)

Cases: G1 S9__EE__Cyclone__00 r5 seq 70-73 (B); G2 S9__EE__Cyclone__01 r3 seq 32-36 (B, likely decided the game); G5
S9__Cyclone__EE__01 r4 seq 35-37 (A); G6 S9__Cyclone__EE__02 r5 seq 79-83 (A).

**Mechanism (root cause).** The own-turn search's crossing into the opponent's notional turn runs the duel hook, whose
H3 reaction axis lets our side walk at the OPPONENT's end step (`duel/DuelHold.cpp` `Walk::EndStep`: cycle Wraith /
Curator into Emrakul). Emrakul's cast trigger queues an extra turn for us DURING that opponent turn. The transition
(`TurnSolver.cpp` `SimulateEndAndStartNextTurn`, executor twin `GameEngine::RunTurnFrom`) then called
`GameState::AdvanceTurnCounter`, which takes a pending extra turn WITHOUT advancing the round. So the kill in that extra
turn, which comes after the opponent's whole turn, was labelled with the CURRENT round, and `DepthAcrossTurn` gave the
depth back. In `FSLineWin` a current-round win is a this-turn kill: the first one found ends the node (the
"first in-horizon win" return, TurnSolver.cpp ~141625), and the held-tie / progress-tie machinery only holds wins
with `win_turn > state.turn_number`. So "cycle now, kill before EE acts" and "pass, cycle at EE's end step, kill after
EE's turn" both scored T_cur, and whichever came first won. In every recurrence EE answered the Cyclone in the turn the
end-step line hands it (FoV pitched at our end step in 3 of 4).
The old shape had a second error: after that extra turn the model gave the opponent ANOTHER turn before our next one
(and the hook replayed forecast turn 1 for it). In the real game (DuelRunner round loop, WP-C2) the gained extra turn is
followed by our normal turn, and the driver labels it round T+1.

**Replay (set9 binary, `build/scratch/s9fix-cycgap/r1`, S9__EE__Cyclone__01 to r3, `MTG_FS_ROOT_DUMP=3
MTG_FSW_TRACE=1 MTG_FSW_TURN=3 MTG_FSW_PATH=1 MTG_FSW_LINE=1`).** B's r3 (hand Street Wraith, Curator, Cyclone, Myriad
Landscape, Mountain; EE at 18):
* `Tarn + Song + Cyclone` reached `[fs-root] tail win=3` in 3 roots at the d1 pass. Its `[fsw-line]` is the root plan
  followed by two more segments both labelled T3 (`| m1:land=Myriad Landscape; | m1:land=Mountain;Myriad Landscape,`),
  the first entered at `oppL=18` and leaving `after=3` (the Emrakul attack). Those are the extra turns gained at EE's
  end step, after EE's whole turn, scored as round 3.
* Every one of the 149 `Cyclone + Street Wraith[keep]` (cycle-now) root tails read `win=16` at that pass: one Emrakul
  now hits for 15 against 18, so cycle-now cannot kill in round 3. It kills in round 4 at best.
* So the mislabel did not just tie: it made the end-step line STRICTLY better (T3 vs T4), and the node returned at d1.
  With the fix the end-step line reads T4 and ties cycle-now at T4; item 1 then lets EE's forecast turn answer the
  Cyclone (Calming Verse / FoV / O-Ring) on the end-step line, which cycle-now (Cyclone used before EE acts; Emrakul is
  a creature, so not an addition) survives. Together they should flip G2. Item 2 alone leaves a T4 tie, broken by order
  (and by the progress tie where it is on).

**Fix** (`MTG_DUEL_GAINED_EXTRA_ROUND`, heurarm `DUEL_GAINED_EXTRA_ROUND`, DEFAULT ON; `=0` = the old labelling, the A/B
control). Reader `DuelGainedExtraRoundOn()` in `src/ai/EngineFlags.h` (both worlds read it).
* `GameState::AdvanceTurnCounter(bool regular_first = false)`: when set, the next round begins (`++turn_number`) and
  the pending extra turn stays pending.
* `SimulateEndAndStartNextTurn`: `regular_first = t_opp_combat != nullptr && NextExtraTurnIsOurs() && flag`, evaluated
  right after the opponent's REGULAR turn ran in this transition. The extra-turn `DayNightTurnBoundary` call is skipped
  then (the opponent's turn already ran it).
* `GameEngine::RunTurnFrom` (rollout twin): the same test at its end (plus `InRolloutForCtrlInject()`, the hook's own
  gate there), carried to the next `RunTurnFrom(NewTurn)` through `GameEngine::m_regular_first_state`, which is consumed
  there and cleared at every `PlayOutFrom` entry. `PlayOutFrom` stops (no win) when that next round would pass
  `max_turns` / the stop round, as for an ordinary turn. `AdvanceToFirstMainForTest` mirrors it.
* Result: the turn after the opponent's turn is our next round (as the driver labels it), the gained extra turn follows
  in the same round with no opponent turn between (CR 500.7; "extra turns do not count" still holds: two of our turns
  in round T+1), and the end-step line's kill scores T+1. The cycle-now kill (an extra turn BEFORE the opponent's turn,
  still the same round) now strictly beats it, and iterative deepening no longer stops at d1 on the end-step line.
* Inert outside a duel side's lookahead: only the duel hook can queue our extra turn during the opponent's turn
  (goldfish has no hook), so goldfish GT should not move. The real duel state is untouched (the driver's round loop
  already orders the turns correctly).

**Kind / default:** a model correction of the win-turn label and the turn order (not a tie re-rank, though it changes
duel play wherever the end-step walk line was credited): DEFAULT ON with the heurarm slot for the held-out duel A/B the
adoption bar wants on the Cyclone pairings. If the parent reads it as a tie re-rank instead, flip the default in
`EngineFlags.h` (one token).

**Not covered (residual):** the cycle-now line still has to EXIST and win in the model. EE's answers inside our own turn
(FoV pitched at our end step, the Wave loop at our begin combat) are not modelled, so a pass-and-hold line is never
punished for leaving the Cyclone exposed in our end step. With items 1 and 2 the end-step line loses its false T_cur
credit and, where EE's forecast turn holds an answer, its later credit too.

**`curator_spare` (USER rule, report only, not changed).** `CycloneCuratorSpare` / `CycleSeedAdmitOut`
(`src/ai/DecisionProviders.cpp` ~41841, ~43800) choose between cycler KINDS only when BOTH a free cycler (Street Wraith)
and a mana cycler (Curator) are held; with the Cyclone out they admit one kind (Curator when {U} plus the cheapest
put-back cantrip are spare, else the Wraith). In G6 A held two Curators and no Wraith, so the rule admits both Curators:
it is not why G6 had no Curator cycle-now root. The tie above is. Where both kinds are held (set8's S8__Cyclone__EE__00,
Curator + 2 Wraiths), it does remove the Curator-first chain from the menu, and that line can matter when a known
Ulamog/Emrakul is on top. No change; it is the USER's rule.

**Repro the build must confirm:** S9__EE__Cyclone__01 (`--seed 10400022 --game-index 9821`, B = Cyclone), r3 B seq 32-36,
`MTG_DUEL_STOP_AFTER_ROUND=3 MTG_NCK_TRACE=1 MTG_FS_ROOT_DUMP=3`: with the fix, no `Tarn + Song + Cyclone` root may read
`tail win=3` (the end-step walk's kill reads 4), and with items 1+2 the `Cyclone + Street Wraith[keep]` root should win
the vote at T4 in the worlds where EE's forecast holds an answer to the Cyclone. With `MTG_DUEL_GAINED_EXTRA_ROUND=0` the
three `win=3` tails come back (the control). Also G6 S9__Cyclone__EE__02 (`--seed 10410023 --game-index 9822`) r5 A seq 79: a Curator cycle-now
root should appear. Unit tests: `test/unit/test_s9fix_cycgap.cpp` (item 2 cases: both worlds, on and off, and the
unchanged own-turn extra turn and goldfish paths).

## Item 3 (report only)

**Long-Term Plans fetched Emrakul with no cycler in hand (G3).** `CycloneLtpTargets` (`src/ai/DecisionProviders.cpp`
~42296) admits an Eldrazi unless one is already in hand with a put-back cantrip; Street Wraith is admitted only when no
Eldrazi was. A KNOWN Emrakul already near the top is not counted, so the rule still blocks the cycler. This is the USER's
LTP rule: reported as a question, no change.

**The FoV counter step declined an affordable Remand (G6 r5 end step), and its stage-2 keys were not logged.** Added the
one-line log: `FovCounterStep` (`src/duel/DuelRunner.cpp` ~1400-1570) now appends ` x-vals pass=K | <answer>=K ...`
(the blind exchange's per-option keys, `er.vals`) to the `force of vigor counter step` line when the exchange ran.
Log only. Repro: S9__Cyclone__EE__02 (`--seed 10410023 --game-index 9822`), r5 A end step, the counter-step line.
Why Remand lost cannot be read until that line is printed by the new build.

## Commits

See `git log origin/wip/ctl-int13..wip/s9fix-cycgap`.
