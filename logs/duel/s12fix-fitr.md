# s12fix-fitr: carry the learned FIT R across forecast games (FIX-QUEUE #29)

Branch `wip/s12fix-fitr`, based on `origin/wip/s12fix-budget` 12a1531cd7 (the parent's exception to the brief: it holds
`MTG_FIT_CAL_REUSE` + verify and `MTG_DUEL_FC_CARRY_LEARNED`, and its record `logs/duel/s12fix-budget.md` has the root cause).
Nothing was built (brief: inference first). Code checked with `-fsyntax-only` through the lane (section 6). The one replay
(b0, section 4) ran on `build/scratch/int13k/mtg-int13k-a`, which lacks the int13k-b/-c fixes and this branch: it measures the
BASELINE the carry acts on, not the carry.

USER rulings this rests on (verbatim, set-10 brief / 2026-12-31 / CLAUDE.md):
* *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't want it
  taking longer than a minute to make its plays."*
* *"I don't think cutting the forecast games or turns is a particularly good idea because it misses too much."* /
  *"we should aim to help the search out with prunes rather than just cutting it short"*
* *"If we do set a budget it should be relatively permissive to ensure we only sacrifice on quality in cases that are really
  difficult. (and maybe flag those as potential cases to prune)"*
* CLAUDE.md: a budget may re-price work, never make a line unfindable at a large budget; NO GREEDY in the search window; a
  user-owned default (a lossy or play-changing lever) is never settled by an agent.

## 1. What is paid today (s12fix-budget sections 1.1-1.3b, restated)

A FIT deck's model (value_play ladder "single": Unpredictable Cyclone, Merfolk, Midrange Burn) prices a rollout pass at
`probe_cost[d] + R x probe_leaves[d]` and runs the deepest depth that fits `1.10 x Remaining()`, else d1. R (units per rollout
leaf) is **calibrated once per game** at the first FIT decision (`TurnSolver.cpp` `CalibrateSingleR`, lazy call in the FIT block of
`FullSearchLineHybrid`): a d1 leafless pass + a d1 rollout pass from the root, charged to the decision, exempt from its start gate
(25x ceiling). R is keyed `deck | value profile | game seed` (`g_single_R_key`), and `ClearPerGameCaches` empties the key.

Every development forecast game starts with `ClearPerGameCaches()` (`DuelRunner.cpp` `PlayForecast`), so every one of them --
each of the K=8 main games and every counterfactual played from its start (removal / counter / land / mana / hand / addition set)
-- recalibrates. S10r__Cyclone__EE__00 r1 (b1, additions off): the 8 calibrations were 296,529 of Cyclone's 1,062,319 forecast
units (28%), 38% of the units past the decisions' limits; in 8 of 8 the calibration left `rem = 0`, so the walk fell to d1 and the
FIT pass (62% of the overrun) searched the d1 rollout pass the calibration had just searched (Fix A, `MTG_FIT_CAL_REUSE`).

**What R is keyed on, and when a carried R can differ from a fresh one.** The key is deck + value profile + game seed. Inside one
duel every forecast game of one model has the same key (the scratch state comes from `SetupGame(model.deck, model.seed, gi)`, so
`game_seed` is the same every half-turn; the determinisation does not touch it). R is NOT keyed on the phase, the depth, the
budget or the position, but it depends on all of them: it is the d1 rollout cost per leaf at the game's first FIT decision. In
the Cyclone forecasts it ranges 600-2,000 units/leaf across worlds of ONE half-turn (b2 `[p12fit]`), so a carried R is "another
position's measurement of the same model" -- no closer to or further from this position's d1 cost than one world's R is to
another's. Each FIT pass then refines R as an EMA (`R = 0.6 R + 0.4 sample`), in a fresh game as in a seeded one.

## 2. The fix: `MTG_DUEL_FC_R_CARRY` (DEFAULT OFF) + `MTG_DUEL_FC_R_CARRY_VERIFY` (diagnostic)

**Mechanism** (`DuelRunner.cpp` "THE FIT R CARRY", above `PlayForecast`):
1. **Record.** The MAIN forecast game records, at its end, the FIT R it holds (`TurnSolver::FitRGet` -> `Forecast::fit_r`,
   `PlayForecast`'s `det_out`; recorded whatever the lever says, nothing reads it with the lever off).
2. **Harvest.** At the end of the forecaster's half-turn -- every read of that half-turn's forecasts is done, they die with the
   scope -- `X.fitr_carry = FcFitRHarvest(fc, X.fitr_carry)` (`DuelLandForecast.cpp`): the world-0 main forecast's R when that game
   was played and learned one, else the previous carry. Both drivers: `RunDuel` (DuelRunner.cpp, before the `[duel-turn]` log) and
   the split driver's `Half` (DuelSplit.inc, after `Y.EndHalf()`).
3. **Seed.** The next half-turn's `MakeForecast` calls (ScratchForecast, the direct `ForecastInto`) take `FcFitRFor(X)`, frozen for
   every game of that half-turn: `FillForecast` opens `FcFitRScope` for the main game and the alternatives it plays on its thread,
   and every lazy game built there (`CounterAltsFor` replays, the removal alternatives, the removal/land/mana/hand/addition maker
   `make_u`) captures it and opens the same scope on its own scratch thread. `PlayForecast`, right after its game-start clear,
   seeds the game (`FcFitRApply` -> `TurnSolver::FitRSeed(key, R, n, apply)`): key, R and count set as if the game had calibrated
   them. The first FIT decision finds R learned and skips the calibration. A game whose own key differs (another model) is reset
   by the existing key check and calibrates as before (`fitrcarry::t_pending` cleared there too).
4. **Inside a forecast game**, the end-step window (`ForecastEndStepWindow`) clears the per-game caches after its candidates'
   playouts; with the lever the game's R as it stood before the candidates is put back after that clear (`TurnSolver::FitRPut`), so
   the game's next FIT decision does not recalibrate either.
5. **Resumed games** (`MTG_DUEL_CTR_RESUME`) are not seeded: they start at a recorded turn whose R comes from the snapshot
   (`MTG_DUEL_FC_CARRY_LEARNED`) -- the carry's own descendant -- so the resume stays an identity.

**Determinism.** The seed is frozen when the half-turn's forecasts are made, is the same for all of that half-turn's games, and
comes from ONE game (world 0's main game of the previous half-turn, itself a pure function of its frozen inputs) read at a serial
point of the duel driver. No game's seed depends on thread scheduling or on which other worlds a vote read (world 0 only, for
that reason). The first half-turn of a duel has no carry: every game calibrates exactly as today.

**Soundness: it is not an identity, so it is OFF.** Three channels move play when it is on:
1. R is the previous half-turn's world-0 estimate (EMA over its FIT passes), not this position's d1 measurement. It picks a
   different depth only when some depth above d1 is affordable. In the Cyclone forecasts d2 is never affordable (b2: d2 estimates
   42K-6.1M units vs an 18,000-unit decision), so there it picks d1 either way; Merfolk / Midrange Burn can differ.
2. The calibration's units stay with the decision. Today the FIT pass often runs on a budget the calibration exhausted (its
   in-search enumerations stop at `Exhausted()`); seeded, it runs on what the probe left. So the seeded FIT pass is, if anything,
   better resourced -- a quality change in the direction of less starvation, but a change.
3. A calibration its 25x ceiling would have cut ends the decision on the probe's line today (`calib_cut_now`); seeded, the FIT
   pass runs instead (under its own 25x ceiling, stepping shallower / escalating as any FIT pass does).
It IS a re-pricing in the CLAUDE.md sense: nothing becomes unfindable at a large budget (the FIT walk and the calibration exist
only at a finite budget: `single_mode >= 1 && !budget->Unlimited()`), no forecast is dropped or shortened, and the search still
branches over everything it admits (no greedy pick; "do nothing more" untouched). But its decisions differ, so by the brief's rule
and CLAUDE.md's user-owned-default rule it ships OFF with a USER question (section 7).

**Relation to `MTG_FIT_CAL_REUSE` (Fix A) and its verify.** They compose. In a seeded game there is no calibration, so Fix A has
nothing to reuse (its `cal_ran` is false) and the decision runs exactly one d1 rollout pass (the FIT pass) where today it runs two
(calibration + FIT) -- the carry removes the whole calibration, Fix A only the repeated d1 rollout half. In unseeded games (a duel's
first half-turn) Fix A still applies. Fix A's verify (`same=` of the searched d1 pass vs the calibration's rollout line) is also
the closest measurable proxy for channel 2: the calibration's rollout half runs from the same root on the budget the probe left,
which is what the seeded FIT pass gets (minus the leafless half's units and TT entries). A high `same=` rate in repro A of
s12fix-budget therefore also bounds how often channel 2 changes the FIT line.

**Verify arm** (`MTG_DUEL_FC_R_CARRY_VERIFY=1`, play byte-identical): the carry is harvested and handed to the games, but only
remembered (`FitRSeed(..., apply=false)`, a thread-local shadow cleared by every `ClearPerGameCaches`). At each seeded game's first
lazy FIT decision it prints
`[fitr-carry] verify job= T= cut=0 R_carry= R_cal= rem_pre= rem_post= dpass_cal= dpass_carry= cal_units=` -- `dpass_carry` is the
same walk (same fidelity floor) run with the carried R on the budget left BEFORE the calibration -- or `cut=1` when the
calibration's ceiling cut it (channel 3). At exit: `[fitr-carry] total seeded= skipped= verified= same_dpass= both_d1= cal_cut=
cal_units=` (with the lever on, `seeded` / `skipped` count the seeds given and the calibrations skipped).

Code: `TurnSolver.cpp` namespace `fitrcarry` (after `g_single_R_n`), `HybridLearnedStateClear`, `FitRGet` / `FitRSeed` / `FitRPut`
(after `RestoreHybridLearnedState`), the skip count in `calibrate_single_R`, the key-check reset, the verify in the FIT block;
`TurnSolver.h` the three statics + `FitRCarrySkipsForTest`; `DuelChannel.h` `FcFitR`, `Forecast::fit_r`, `FcRCarryOn`,
`FcRCarryVerifyOn`, `FcFitRHarvest`; `DuelLandForecast.cpp` their definitions; `DuelRunner.cpp` `Side::fitr_carry`, `t_fc_fitr`,
`FcFitRScope`, `FcFitRApply`, `FcFitRFor`, `PlayForecast` (seed + record), `ForecastEndStepWindow`, `CounterAltsFor`,
`FillForecast`, `MakeForecast`, the harvest in `RunDuel`, the test entry `DuelPlayForecastFitRForTest`; `DuelSplit.inc`
`ScratchForecast`, the direct `ForecastInto`, the harvest in `Half`.

## 3. The d1 fallback pass (62% of the overrun): can it be made cheaper soundly?

* **Across forecast games of the same decision: only where the state is the same, and that is already the resume route.** The
  fallback is a d1 rollout search from the forecast game's root. Different worlds have different hidden zones (their rollouts draw
  different cards), so their passes are different searches. The games whose first decisions ARE the main game's -- counter
  replays before the first strike, addition sets before their entry round -- replay those decisions byte for byte today, and the
  sound way to skip that prefix (whole turns, not one pass) is already built: `MTG_DUEL_CTR_RESUME` + `MTG_DUEL_FC_ADD_RESUME`
  (+ `MTG_DUEL_FC_CARRY_LEARNED`), OFF pending the USER's call (s12fix-cf Q1). A per-pass memo on top would only cover what the
  resume covers. Not built.
* **After the calibration, in the same decision:** `MTG_FIT_CAL_REUSE` (s12fix-budget Fix A, OFF pending its verify count).
  With the carry on, seeded games have no calibration, so this saving becomes the carry's.
* **Charging it to the budget (honouring the limit):** the pass IS charged (its units count); what it escapes is the start gate,
  by design, because it is the decision's only ranked pass (a leafless line "is worth nothing"). Refusing it at `rem = 0`, or
  reserving room for it by cutting the probe, re-prices forecast quality down -- the "cutting it short" the USER ruled against.
  The lever for that already exists, default OFF (`MTG_FCAST_TURN_POOL`), and the question is s12fix-budget Q1. Nothing new.
* **Cheaper rollouts (per node, sound):** a Cyclone rollout leaf costs 600-2,000 units because on these boards neither side can
  win inside the horizon, so every rollout plays to `max_turns`, calling the opponent-combat hook each notional turn (s12fix-budget
  1.3: 54,849 hook calls in one 162,564-unit decision, with EE holding no creature that can attack: `attacks=0`, `x_creatures=[]`).
  Two candidates, both identities if done right, proposed for a next round (not analysed to code level here): (a) a fast path in
  the duel's opponent-combat hook when the passive side has no creature that could attack or block in the rollout's horizon
  (nothing to compute, same result); (b) a no-win certificate for the rollout (the `proven_no_win` / winless-certificate route the
  goldfish search already has), ending a rollout as soon as a win within the horizon is provably out of reach. Either lowers R
  itself, i.e. the price of every FIT pass and of every remaining calibration.

## 4. Measurement: b0 (baseline the carry acts on; int13k-a, so NOT the carry itself)

S10r__Cyclone__EE__00 to round 2 (`logs/duel/s12fix-fitr/cyc_ee00_r2.json`), additions off (`MTG_DUEL_FC_ADD_CF=0`),
`MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1`, one lane slot, `build/scratch/s12fix-fitr/b0/batch.err` (stopped by me after EE's round-2
half-turn, which is all it was for: rc=143 is that kill). Round 1 reproduces b1 exactly. Read with
`logs/duel/s12fix-fitr/carrysplit.py <batch.err> Cyclone 18000` (per half-turn; pairs each calibrating decision's `[p16]` and
`[p12fit]` lines and re-runs the FIT walk with a carried R on the budget left before the calibration).

| EE half-turn (forecasts of Cyclone, 18,000-unit decisions) | decisions | units (x limit) | calibrations | calibration units | share |
|---|---|---|---|---|---|
| round 1 (no carry exists: unchanged by the lever) | 22 | 1,062,319 (2.68x) | 8 | 296,529 | 27.9% |
| round 2 (the first with a carry: every one of these calibrations goes) | 47 | 4,351,121 (5.14x) | 15 | 1,562,400 | **35.9%** |

Round 2 is where the money is: 15 forecast games of Cyclone were played (the 8 main games and the counterfactuals EE's lines
read), each recalibrating, at ~104K units per calibration (EE's round-2 half-turn: dev 396 s of 544 s CPU, against 97 s in round 1).

**Depth-pick agreement (the verify's question, estimated offline):** the carried R was stood in for by the median R of round 1's
`[p12fit]` lines (987 units/leaf; the real carry is world 0's final R, which the trace does not print). Of the 15 round-2
calibrations, 13 reach the walk (2 were cut by their 25x ceiling, see below): **13/13 pick the same depth, d1 on both sides** (d2 is
never affordable at an 18,000-unit decision). The two d2 picks in the whole run (T3/T4 of later turns) had 0 probe leaves at d2,
so R does not enter their estimate at all. So for Cyclone the carry's channel 1 (R picks another depth) did not fire once.

**What does change (channels 2 and 3):**
* In 8 of the 13 the probe had left 7,834-11,829 units that the calibration then spent; seeded, the FIT pass gets them (today it
  starts on an exhausted budget in 42 of the run's 55 FIT passes).
* **A calibration started on an exhausted budget measures nothing, at full price.** 7 of round 2's 15 calibrations (3 of round
  1's 8) started with 0 left. Their leafless half then counts no leaves (the search stops at its first `Exhausted()` test), so
  `l1 = 0` and R falls to the deck-agnostic prior **120** (vs the 600-3,000 measured elsewhere), yet the rollout half still runs
  on credit: 25,175-149,210 units, and 2 of them ran into the 25x ceiling at **450,002 and 450,665 units**, which ends the decision
  on the probe's line (`calib_cut_now`). Those 7 are 1,317,310 units = **84% of round 2's calibration units** (round 1: 143,445 =
  48%), spent to learn the prior. The carry replaces all of them (those games start with R ~ 987 instead of 120).
* Channel 3: for the 2 cut cases the seeded decision runs its FIT pass instead of stopping. Their d1 rollout pass is probably as
  expensive (a similar T3 position in the run: `d1 est 1.67M`, FIT pass OVERRUN at 450,198), so it would hit the same 25x ceiling
  and then step / escalate: those two decisions may cost as much as today, or more. Hence the range in section 7.

## 5. Unit test (`test/unit/test_s12fix_fitr.cpp`, registered in CMakeLists.txt; syntax-checked, not built)

1. `s12fix-fitr: flag defaults` -- `FcRCarryOn()` and `FcRCarryVerifyOn()` false.
2. `... the FIT R seam seeds, shadows, puts back, and is forgotten by the per-game clear` -- verify seeds nothing; apply sets key /
   R / n; `ClearPerGameCaches` forgets; invalid seeds ignored; `FitRPut` sets without a seed.
3. `... the harvest keeps world 0's learned R, else the previous carry` -- nullopt / unlearned / learned / deferred-unplayed /
   deferred-played.
4. `... a FIT deck's forecast game seeded with a carried R skips the calibration; verify plays the cold game` -- Merfolk (FIT shape,
   real profile + value sidecar, as s12fix-budget's test 3): a cold forecast game (calibrations c > 0, R recorded); the same game
   in verify mode with that R = the cold game (calibrations, turns fingerprint, units); seeded (apply) = 0 calibrations, 1 skip,
   the same key, and the same game twice (deterministic); seeded under a foreign key = the cold game (the key check resets it).

## 6. Syntax check

`-fsyntax-only` through the lane (one slot), ctl-int13k's Release compile commands rewritten to this tree
(`build/scratch/s12fix-fitr/tools/syntax.py`, `syntax_run.sh`): `src/ai/TurnSolver.cpp`, `src/duel/DuelRunner.cpp` (includes
`DuelSplit.inc`), `src/duel/DuelLandForecast.cpp`, `test/unit/test_s12fix_fitr.cpp`: 4 OK, 0 errors, no warnings on the new code.

## 7. Repro (for the int13k-d build; manifest `logs/duel/s12fix-fitr/cyc_ee00_r2.json`)

S10r__Cyclone__EE__00 to `stop_after_round 2` (the s12fix-budget r1 manifest with round 2 added: EE's round-2 forecasts of
Cyclone are the first that have a carry). One lane slot per arm:

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 MTG_DUEL_FC_ADD_CF=0 \
  MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1 <ENV> <binary> --batch logs/duel/s12fix-fitr/cyc_ee00_r2.json --threads 1 \
  --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json --game-log-dir <dir> --game-trace-dir <dir>
python3 logs/duel/s12fix-fitr/carrysplit.py <batch.err> Cyclone 18000
```

| arm | ENV | expected |
|---|---|---|
| A default (control) | (none) | = b0: round 1 Cyclone forecasts 22 decisions / 1,062,319 units / 8 calibrations; round 2 47 / 4,351,121 / 15 (on int13k-d the numbers move with the int13k-b/-c/-d fixes; compare B and C to THIS arm on the same binary) |
| B verify | `MTG_DUEL_FC_R_CARRY_VERIFY=1` | play and units byte-identical to A; no `[fitr-carry] verify` line in round 1 (no carry yet); in round 2 one line per seeded game's first FIT decision: about 13 with `cut=0` and `dpass_cal == dpass_carry == 1`, about 2 with `cut=1`; exit line `verified=~15 same_dpass=~13 both_d1=~13 cal_cut=~2 cal_units=~1.56M` |
| C carry | `MTG_DUEL_FC_R_CARRY=1` | round 1 identical to A (byte for byte up to EE's round-2 forecasts, unless a Cyclone forecast game's end-step window fires: section 2 item 4 keeps R across its clear from round 1 on; `MTG_DUEL_FC_EOT_TRACE=1` shows whether it does); round 2: **0 calibrations** in the Cyclone forecast decisions (`[p16]` has no `C1`; exit `[fitr-carry] total seeded=N skipped=~15`), Cyclone forecast units **~2.8M-3.7M instead of 4.35M** (per decision ~59K-79K instead of 92.6K: -1.56M of calibrations, minus up to ~0.9M back if both formerly-cut decisions run their FIT pass to the ceiling); compare the forecast outputs (`[duel-dev]` / `[fc-trace] casts=` per world) and EE's round-2 play with A |

Also run once with `MTG_DUEL_CTR_RESUME=1 MTG_DUEL_CTR_RESUME_VERIFY=1 MTG_DUEL_FC_ADD_RESUME_VERIFY=1 MTG_DUEL_FC_R_CARRY=1`
(additions on) to confirm every `[ctr-resume] verify` / `[cf-resume] verify` line stays `same=1` with the seed in play (resumed games
are not seeded; they take the snapshot's R).

## 8. Follow-up found on the way (not built; for the next round)

**The R calibration should not pay its rollout half when its leafless half measured no leaves.** With `l1 = 0` the R formula
cannot use `h1` (R = the prior whatever the rollout half costs), so on an exhausted budget the rollout half buys only TT warmth
for the FIT pass and, when its 25x ceiling cuts it, the "keep the probe's line" stop. b0: 84% of round 2's calibration units
(1.32M) were such passes. The carry removes them in every seeded game, but not in a duel's first half-turn or in the real games
of a FIT deck. A fix has to keep the cut's role (today a cut calibration is what stops a FIT pass that would overrun 25x); the
sound shape is probably "skip the rollout half when `l1 == 0`, and keep the decision's FIT pass under its own ceiling", measured
as a play change. Not built here: it changes the cut path, which needs its own look.

## 9. USER questions (defaults taken; nothing waits on them)

**Q1. Turn `MTG_DUEL_FC_R_CARRY` on (forecast games start with the FIT R carried from the previous half-turn instead of
recalibrating)?** Default taken: **OFF** (it changes decisions, so it is your call). What it buys, measured on the baseline (b0,
S10r__Cyclone__EE__00, EE's round-2 forecasts of Cyclone): the 15 calibrations are 1,562,400 of 4,351,121 units (**35.9%**), all
removed; expected Cyclone forecast units in that half-turn 4.35M -> ~2.8-3.7M. It plays no fewer or shorter forecasts and is inert
at an unlimited budget. What it changes: (1) the depth the FIT walk picks -- estimated 13/13 identical here (d1 both ways; d2 is
never affordable at the model's 18,000-unit decisions), the verify arm (repro B) measures it on the real carry; (2) in 8 of those
13 the FIT pass gets the 7.8K-11.8K units the calibration spent, instead of starting on an exhausted budget; (3) the 2 decisions
whose calibration hit its 450K ceiling run their FIT pass instead of stopping on the probe's line (possibly as costly). Also, 7 of
the 15 calibrations measured nothing (exhausted budget -> R = the prior 120, ~8x too low); seeded games get ~987 instead. The first
half-turn of every duel is unchanged (no carry yet). **Recommendation: ON**, once repro B shows the depth picks agree and repro C's
forecast outputs look no worse than A's; for a wider check, an A/B over the FIT-deck duels (Cyclone, Merfolk, Midrange Burn, both
seats) on the set's held-out seeds.
