# s12fix-calzero: an exhausted FIT R calibration does not pay its rollout half twice (FIX-QUEUE #30)

Branch `wip/s12fix-calzero`, based on `origin/wip/s12fix-fitr` c972842508 (parent's override of the brief's base). Nothing was
built (brief: inference first). Code checked with `-fsyntax-only` through the lane (section 6). No replay was run: the b0 log of
s12fix-fitr (`build/scratch/s12fix-fitr/b0/batch.err`, S10r__Cyclone__EE__00 to round 2 on int13k-a, `MTG_P16_TRACE=1
MTG_P12_FIT_TRACE=1`) already holds every number used here; the int13k-d binary was not built yet.

USER rulings this rests on (verbatim, set-10 brief / 2026-12-31 / CLAUDE.md):
* *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't want it
  taking longer than a minute to make its plays."*
* *"I don't think cutting the forecast games or turns is a particularly good idea because it misses too much."*
* CLAUDE.md: a budget may re-price work, never make a line unfindable at a large budget; NO GREEDY in the search window; "do
  nothing more" always offered; a play-changing default is the USER's call.

## 1. Mechanism (line numbers at the base, c972842508, `src/ai/TurnSolver.cpp`)

**Why the calibration runs with no budget left.** The FIT R calibration is lazy (`MTG_ESC_FIT_LAZY_R`, default ON): the FIT
block calls `calibrate_single_R()` unconditionally before the FIT walk (`:147054`) at the first FIT decision of every game
(`g_single_R_n == 0`, `:146784`; every forecast game is a new game: `ClearPerGameCaches` in `PlayForecast`). There is no start
gate: the calibration is "charged to the decision, exempt from its start gate". In the Cyclone forecasts the leafless probe
regularly stops at EXACTLY the limit (its constant-leaf passes stop at exhaustion: b0 `P2:17735` after `P1:265` = 18,000), so the
calibration starts with `Remaining() == 0`.

**What its halves do then.**
* Leafless half (`:146317`): `ForceConstantLeafGuard` + `ConstantLeafPassGuard`. A constant-leaf pass stops at budget exhaustion
  at its plan loops (`ConstantLeafExhausted`, `:132559`, tested at `:141200` before the first plan applies), so the d1 root
  expands no child: `l1 = 0` leaves, `t1` ~ a few units.
* Rollout half (`:146325`): only `ForceHeuristicLeafGuard` -- NOT a constant-leaf pass, so no exhaustion stop. It is a full d1
  rollout pass from the root: every root plan's child is a depth-0 leaf whose `SimulateToEnd` plays to `max_turns` (Cyclone: no
  win in the horizon, 600-2,000 units per leaf; "the rollout only CONSUMES the budget", `:139604`), bounded only by the 25x
  ceiling armed at the calibration's start (`Used + 25 x limit` = 468,000 at an 18,000-unit decision).
* R (`:146795`): `l1 > 0` is required to use the measurement, so with `l1 = 0` R = the prior (`escalation_r` else 120)
  whatever the rollout half cost. Its cost `h1` is discarded.

**Where the units go.** They are charged to the decision (`Used()`), so the walk then reads `rem = max(0, Remaining()) = 0`
(`:147090`), no depth fits, and `dpass = 1` (`:147132`) -- a FIT pass at depth 1, i.e. THE SAME d1 rollout pass from the same
root, on the same TT (`single_tt1 = tt`, `:147003`) that the rollout half just warmed (`:147225`). So:
* when the rollout half completes, the decision searches the d1 rollout pass twice and commits the second (warm-TT) result;
* when the rollout half hits its 25x ceiling, the decision stops on the probe's line (`calib_cut_now`, `:147075`) -- the "one d1
  rollout pass costs more than 25x here" stop, which is the only thing that keeps the FIT pass and then the escalation from each
  taking another 25x.

**Correction to the queue item's framing.** The 1.32M "learning nothing" (b0 round 2) splits as:

| b0, EE's forecasts of Cyclone | zero-case calibrations | their units | cut (450K-class) | the FIT pass that repeated the d1 rollout pass |
|---|---|---|---|---|
| round 1 (22 decisions, 1,062,319 units) | 3 | 143,445 | 0 | 107,680 (**10.1%** of the half-turn) |
| round 2 (47 decisions, 4,351,121 units) | 7 | 1,317,310 | 2 (450,002 + 450,665) | 339,803 (**7.8%**) |

(`logs/duel/s12fix-calzero/calzero.py build/scratch/s12fix-fitr/b0/batch.err Cyclone 18000` prints the table and each case.)
The 900,667 units of the two cut calibrations are NOT removable by skipping: without them the FIT pass runs the identical search
to the identical ceiling (and today's cut stop is what prevents a further escalation). In the other five (three in round 1) the
rollout half's units do buy something -- the d1 rollout line the decision needs -- but the decision throws it away and searches it
again; the removable waste is that REPEAT (F1 = 0.54-0.93 x its calibration's units). The realistic saving is therefore
~0.11M / ~0.34M units per half-turn (10% / 8%), not 1.32M.

## 2. The fix: `MTG_FIT_CAL_ZERO` (DEFAULT OFF) -- code `TurnSolver.cpp` "A CALIBRATION THAT CAN LEARN NOTHING"

When the leafless half counted **no leaf AND the budget is exhausted after it** (`cal.zero`; `ExhaustedQuiet`, so the test moves
no budget-read counter), the LAZY calibration stops after the leafless half (R = the prior, exactly as today) and hands its rollout
half to the FIT block as `deferred`, with the ceiling it would have run under (`cal.lim`). The walk's inputs are unchanged (R = the
prior either way, `Remaining() = 0` either way), so it picks the same `dpass`. Then, in the FIT block:
1. **dpass == 1, fit_gate not "ladder"** (every b0 case): the FIT pass IS the deferred half -- same state, depth 1, the
   calibration's `tt` (not `single_tt1`, which is a local table when `tt` is null), a fresh line cache, the same `Used()` at its
   start, and the calibration's ceiling (`cal_defer_lim`). `FSLineWinComplete` reports whether the FIRST search overran
   (`first_over`, new out-param), i.e. the calibration's cut test:
   * **over -> today's cut stop exactly**: enclosing ceiling restored, probe's line returned, no anytime keep, no step, no
     escalation (`[p12fit]   CALZERO-CUT`). Identical play and identical units (the same search to the same ceiling).
   * **completed ->** a normal FIT pass: its line is committed and R refined from its cost. That line is the calibration's own
     rollout line; today commits the second, warm-TT search instead.
2. **Otherwise** (dpass > 1 from the common-fidelity floor, fit_gate "ladder"): the deferred half runs just before the FIT loop
   (`CalibrateSingleRRolloutHalf`, the in-place half factored out): nothing searched or charged since the calibration, so state,
   `Used()`, TT and ceiling are as in place -- byte-identical to today, including its cut stop.
3. The crossover skip after the walk (`MTG_ESC_FIT_CROSSOVER`, off by default) returns the probe's line without the half: same
   line, same R, fewer units.

Only lazy FIT calibrations defer (the up-front RESERVE / non-lazy calibration runs on a fresh budget before the probe). Inert at an
unlimited budget (the calibration and the FIT walk run only at a finite budget; `ExhaustedQuiet` is false when unlimited). No
forecast, turn or option is dropped; the search still branches over everything it admits (no greedy pick); "do nothing more" is
untouched.

**Soundness verdict: NOT an exact identity, hence OFF.** Channels, in order of size:
1. **The committed d1 line in the completed case** (the only real one): flag on commits the search on the TT as it was (the
   calibration's search), flag off the same tree searched again on a TT/id-hint map warmed by that search. Values should agree;
   the line can differ among equal-valued alternatives. This is EXACTLY the identity question of `MTG_FIT_CAL_REUSE`
   (s12fix-budget Fix A, OFF, USER Q3): in these cases flag on commits precisely the line and the R refine that Fix A's fold would
   (the cold search and its cost). So the existing `MTG_FIT_CAL_REUSE_VERIFY` measures it; this branch adds `zero=0/1` to its
   per-case line and `zero_verified= zero_same=` to its total. `zero_same == zero_verified` on a replay = this flag is an identity
   on that replay.
2. **R after the first FIT pass**: refined from the cold pass's cost instead of the warm repeat's (b0: the warm pass is 0.54-0.93x
   the cold one, so the refined R is somewhat higher). It only matters where a depth above d1 is ever affordable; for Cyclone's
   18,000-unit decisions it never is (s12fix-fitr b0: d2 estimates 42K-6.1M).
3. **Later ceilings see fewer units**: the priced per-decision ceiling (`MTG_DECISION_PRICED_X`, default 100) and the per-game
   meter are cumulative. A FIT pass that tripped one today only because of the repeat may complete. That is re-pricing in the
   CLAUDE.md sense (monotone: every accumulation on the flag-on path is <= the flag-off one at the same point).
Channels 2-3 are re-pricing; channel 1 is a cache-state difference, not pricing, so by the brief's rule it ships OFF with a USER
question (section 7). (Search reads of R during the moved half: none -- `g_single_R*` is read only by `FullSearchLineHybrid`,
which is called from AIEngine only, never under `FSLineWin`.)

**Relation to `MTG_DUEL_FC_R_CARRY` (s12fix-fitr) and `MTG_FIT_CAL_REUSE` (s12fix-budget).** With the carry on, seeded forecast
games never calibrate, so this flag acts only in a duel's first half-turn and in real games. With Fix A on, the zero cases are a
subset of its fold (Fix A takes the calibration's line and skips the FIT search; this flag skips the calibration's rollout half and
lets the FIT pass do it) -- same line, same R, same units; this flag additionally covers dpass > 1 / "ladder" by running the half
late (no saving there) and keeps the cut path identical. If Fix A is adopted, this flag adds nothing in its cases. If the carry
verify (`MTG_DUEL_FC_R_CARRY_VERIFY`) is run together with this flag, a deferred calibration later cut at the FIT pass is counted as
`cut=0`: run the verify arms with this flag off.

Code: `TurnSolver.cpp` -- `SingleRCalibration` (+`deferred`, `lim`, `zero`), the block comment + `FitCalZeroOn` +
`fitcalzero::` counters (exit line `[fit-cal-zero] total deferred= as_fit= as_fit_cut= late= late_cut= unrun=`),
`CalibrateSingleRRolloutHalf`, `CalibrateSingleR(..., allow_defer)`, `FSLineWinComplete(..., first_over)`, the lambda
`calibrate_single_R(bool lazy)`, the deferred block before the FIT loop, the first FIT attempt (`as_cal`), the reuse verify's
`zero=`; seams `S12fixCalZeroCalibrateForTest`, `S12fixCalZeroRolloutHalfForTest`, `TurnSolver::SetFitCalZeroForTest` /
`FitCalZeroOnForTest` / `FitCalZeroDeferredForTest` (`TurnSolver.h`).

## 3. Unit test (`test/unit/test_s12fix_calzero.cpp`, registered in CMakeLists.txt; syntax-checked, not built)

1. `flag default` -- OFF.
2. `an exhausted calibration measures nothing; deferred, its rollout half is not run, and run late it is identical` -- the duel
   sweep S1 no-win board (opponent at 500 life, every rollout to max_turns) on a 4,000-unit budget already spent: in place
   `l1 = 0`, `zero = 1`, not cut, `h1 > 0` (the waste); deferred: `h1 = 0`, the same `t1`, `Used = limit + t1`, `lim = limit +
   25 x limit`, the enclosing ceiling restored; the half run late = the in-place half (units, cut, win turn, line signature,
   final `Used`). An enclosing ceiling tighter than 25x is handed over as the half's ceiling, never widened.
3. `a calibration with budget left, or unlimited, never defers`.
4. `a Merfolk forecast game is the flag-off game unless a calibration deferred, and is deterministic` -- Merfolk (FIT shape, as
   s12fix-fitr test 4), flag forced off/on through the seam: a game with no deferral is byte-identical (fingerprint, units, R);
   with one, the game is deterministic (printed: deferral count and units both ways).

## 4. Repro (for the next combined build; manifest `logs/duel/s12fix-fitr/cyc_ee00_r2.json`)

S10r__Cyclone__EE__00 to `stop_after_round 2`, additions off, traced. One lane slot per arm, both arms on the SAME binary:

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 MTG_DUEL_FC_ADD_CF=0 \
  MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1 <ENV> <binary> --batch logs/duel/s12fix-fitr/cyc_ee00_r2.json --threads 1 \
  --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json --game-log-dir <dir> --game-trace-dir <dir>
python3 logs/duel/s12fix-calzero/calzero.py <batch.err> Cyclone 18000
```

| arm | ENV | expected |
|---|---|---|
| A control + identity count | `MTG_FIT_CAL_REUSE_VERIFY=1` | play = the default (the verify keeps the searched pass). On int13k-a-equivalent play (b0): zero-case calibrations r1 3 (143,445 units, 0 cut, repeat F 107,680), r2 7 (1,317,310, 2 cut at 450,002 / 450,665, repeat 339,803); `[fit-cal-reuse] verify ... zero=1` on each non-cut zero case (3 + 5 = 8 before the run diverges); exit `zero_verified=8 zero_same=?` -- the answer to Q1. Numbers move on int13k-d/-e with the other fixes; compare B with THIS arm. |
| B flag | `MTG_FIT_CAL_ZERO=1` | exit `[fit-cal-zero] total deferred=10 as_fit=10 as_fit_cut=2 late=0 late_cut=0 unrun=0` on b0-equivalent play. Every decision up to the first zero case identical to A. Each zero case: `C1` = the leafless half only (a few units), then the F pass costs about what A's C1 did (the cold search); the two cut cases: `C1` tiny + `F1` ~450K with status 1 and a `[p12fit]   CALZERO-CUT` line, decision `used=` identical to A (468,002 / 468,667). Cyclone forecast units: **r1 ~1,062,319 - 107,680 = ~0.95M; r2 ~4,351,121 - 339,803 = ~4.01M** if the lines agree (zero_same = zero_verified in A); where a line differs the later decisions of that forecast game diverge, and the units with them. Compare forecast outputs (`[duel-dev]`, `[fc-trace] casts=` per world) and EE's play with A. |

## 5. Not fixed here (for the queue)

* **The two cut calibrations (0.90M of the 1.32M).** A d1 rollout pass that costs > 25x the decision is found out only by running
  it to the ceiling. Avoiding those 450K would need a cheaper predictor of "the d1 rollout pass will overrun" before running it
  (R is exactly that predictor, and with `l1 = 0` it is the prior, ~8x too low) -- with the carry on (s12fix-fitr), a seeded game's
  FIT walk has a real R, but its pass still runs and the same ceiling applies. The lasting lever is cheaper rollouts (s12fix-fitr
  section 3: the opponent-combat hook fast path; a no-win certificate ending a rollout once no win is reachable), which lowers the
  cost of every one of these passes.
* **The probe stopping at exactly the limit** leaves the FIT pass and the calibration with nothing (42 of 55 FIT passes in b0
  start exhausted). That is the `MTG_FCAST_TURN_POOL` / s12fix-budget Q1 question (reserving room = cutting the probe), unchanged.

## 6. Syntax check

`-fsyntax-only` through the lane (one slot), ctl-int13k's Release compile commands rewritten to this tree
(`build/scratch/s12fix-calzero/tools/syntax.py`, `syntax_run.sh`): `src/ai/TurnSolver.cpp`, `test/unit/test_s12fix_calzero.cpp`.
Result: 2 OK, 0 errors, no warnings on the new code (one `-Winvalid-pch` note from the borrowed PCH, ignored).

## 7. USER question (default taken; nothing waits on it)

**Q1. Turn `MTG_FIT_CAL_ZERO` on (an FIT R calibration that starts with the budget spent stops after its leafless half, and the
decision's FIT pass does the d1 rollout search once instead of twice)?** Default taken: **OFF**. What it buys, on b0
(S10r__Cyclone__EE__00, EE's forecasts of Cyclone, 18,000-unit decisions): 3 of 8 calibrations in round 1 and 7 of 15 in round 2
started with the budget spent; removing the repeated d1 rollout pass saves **107,680 units (10.1%) in round 1 and 339,803 (7.8%) in
round 2** of Cyclone's forecast units. The two 450K cut calibrations stay exactly as they are (same search, same ceiling, same
stop). It plays no fewer or shorter forecasts and is inert at an unlimited budget. What it changes: in the completed cases the FIT
pass commits the d1 rollout line from the TT as it was, where today it commits the same tree re-searched on a TT warmed by the
first search; R after that pass is refined from the cold cost (only matters where d2+ is affordable, never for Cyclone at 18,000
units). It is the same identity question as `MTG_FIT_CAL_REUSE` (s12fix-budget Q3), restricted to these cases; repro arm A
(`MTG_FIT_CAL_REUSE_VERIFY=1`) prints `zero_verified= zero_same=`. **Recommendation: ON if `zero_same == zero_verified`** on repro A
(then it is an identity on the replay and pure savings); if some differ, look at which line the differing cases commit before
deciding. If Fix A (`MTG_FIT_CAL_REUSE`) is turned on, this flag adds nothing in its cases and can stay off. If the FIT R carry
(`MTG_DUEL_FC_R_CARRY`) is turned on, this flag only acts in a duel's first half-turn and in real games.
