# s12fix-budget: forecast decisions over their budget (FIX-QUEUE #27) and the forecast resume's output change (#28)

Branch `wip/s12fix-budget`, based on `wip/s12fix-cf` ec4b95059d (int13k-c + the counterfactual-cost work; parent's exception
to the brief). Nothing was built (no binary of int13k-c yet: `build/scratch/int13kc/logs/build.DONE` absent), so both
measurement replays ran on **`build/scratch/int13k/mtg-int13k-a`** (lacks the int13k-b/-c fixes; every number below is from
it). Code checked with `-fsyntax-only` through the lane (section 5). Scratch: `build/scratch/s12fix-budget/` (b1, b2, tools/).

USER rulings this rests on (verbatim, set-10 brief / 2026-12-31):
* *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't want it
  taking longer than a minute to make its plays."* / *"we should aim to help the search out with prunes rather than just
  cutting it short"* / *"I don't think cutting the forecast games or turns is a particularly good idea because it misses too
  much."*
* *"If we do set a budget it should be relatively permissive to ensure we only sacrifice on quality in cases that are really
  difficult. (and maybe flag those as potential cases to prune)"*
* CLAUDE.md: a budget may re-price work, it may not make a line unfindable at a large budget; sound folds default ON, lossy
  levers default OFF until an A/B and the USER agree; no greedy in the search window.

## 0. Measurements (two short replays, one lane slot each, int13k-a)

* **b1** = the s12fix-cf r1 manifest (S10r__Cyclone__EE__00, `stop_after_round 1`, EE's T1 on the play) with
  `MTG_DUEL_FC_ADD_CF=0` (only the 8 main forecasts; the overrun is the same there as in the addition games, s12fix-cf
  section 3) and the log-only traces `MTG_P16_TRACE=1` (per-pass units of every decision), `MTG_DECISION_WORK_DEBUG=1`,
  `MTG_DUEL_FC_TRACE=1`, `MTG_DUEL_DCOST=1`. 10 min wall.
* **b2** = the same Cyclone job plus S10r__Stompy__EE__01 and S10r__Merfolk__EE__00 (set 11's jobs, `stop_after_round 1`),
  additions off, `MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1` (the FIT walk's R, remaining budget and per-depth estimates).
* Attribution tool: `logs/duel/s12fix-budget/p16split.py <batch.err> <deck> <limit>` (walks each decision's passes in order and
  books the units past the limit to the pass that spent them).

**b1 result (S10r__Cyclone__EE__00 r1, EE's T1; Cyclone's 22 main-forecast decisions, limit 18,000 each; b2's Cyclone job
reproduces it exactly):**

| pass | passes | units | share of units | units past the limit | share of the overrun |
|---|---|---|---|---|---|
| P leafless probe ladder | 56 | 319,321 | 30.1% | 0 | 0% |
| C R calibration | 8 | 296,529 | 27.9% | 265,348 | 38.4% |
| F FIT rollout pass (always d1) | 16 | 446,469 | 42.0% | 425,533 | 61.6% |
| total | 22 decisions | 1,062,319 vs 396,000 limit (2.68x; T1 4.40x, T2 1.71x, T3 1.68x; max 9.0x) | | | |

Calibrations starting with the budget already spent: 3 of 8 (remaining at start min/median/max 0 / 2,645 / 12,612). FIT
passes starting with the budget spent: 13 of 16. b2's `[p12fit]` lines: every Cyclone forecast FIT decision has `dpass=1`;
every T1 one reads `rem=0 gate=0` (after the calibration); d1 leaves 6-58, **R = 600-2,000 units per rollout leaf** (vs the
deck-agnostic 120 prior), d2 estimates 42K-6.1M units (never affordable). Cyclone's own T1 turn decisions (limit 90,000) run
1.18x, same C/F split.

## 1. FIX-QUEUE #27: where the overrun comes from

### 1.1 Mechanism: two passes of the FIT shape are exempt from the start gate by design; no work is uncharged

Unpredictable Cyclone ships the FIT play shape (`decks/Unpredictable Cyclone/Unpredictable Cyclone.value.json`:
`ladder "single", leaf "none", alpha "relaxed"`, d6 b20 = 18,000 units). A FIT decision (`TurnSolver.cpp`
`FullSearchLineHybrid`) is three stages, and the p16 trace splits every Cyclone forecast decision into them:

1. **P: the leafless probe ladder** (`FullSearchLine`, start gate at `TurnSolver.cpp:145478`, `estimate <= alpha x remaining`).
   It never overruns: 0 units past the limit in all 22 forecast decisions. It often spends the whole budget on its last
   pass (P2/P3 ending at exactly 18,000 used).
2. **C: the R calibration** (`CalibrateSingleR`, `TurnSolver.cpp` ~146232; called lazily at the first FIT decision of each
   GAME, `calibrate_single_R`, lazy call in the FIT block): a d1 leafless pass plus a **d1 rollout pass from the root**, fresh
   caches, charged to the decision, bounded only by its own proportional ceiling (25 x the budget, armed inside it). It has
   no start gate: it runs whatever is left (3 of 8 started with 0 remaining).
3. **F: the FIT rollout pass** (the `for (;;)` loop after the walk). The walk picks the deepest depth whose estimate
   `probe_cost[d] + R x probe_leaves[d]` fits `1.10 x Remaining()`, and when **none fits it falls to `dpass = 1`**
   unconditionally (`dpass = 1; for (d = dtop..1) if (fits) ...`); the pass is bounded only by a fresh 25x ceiling
   (`SetOverrunLimit(used_before + 25 x EffectiveLimit())`). 13 of 16 FIT passes started with the budget already spent.

So 100% of the overrun is C (38%) and F (62%); the probe contributes none. The budget IS consulted (the `binds=` counts of
`[budget-bind]` are the probe's and the in-search `Exhausted()` tests; they bind as designed) and the units are charged
(`[dw]` priced/unit is ~32-40K for every decision, Cyclone's and Enchanted Evening's alike, so there is no uncharged work
class showing up as CPU). It is not an enforcement defect in the "work runs between checks / goes uncharged" sense: the FIT
shape deliberately guarantees one ranked (rollout) pass per decision, because the leafless probe cannot rank no-win lines
(`line_constant`: a leafless line "is worth NOTHING"), and it measures R once per game to size that pass.

### 1.2 Two defects inside that design

* **The calibration defeats itself.** The walk reads `Remaining()` AFTER the calibration. In **8 of 8** first-FIT decisions
  of the Cyclone forecasts (b1; b2 the same: every `[p12fit] T1` line reads `rem=0 gate=0`) the calibration spent what was
  left, so no depth could fit whatever R it measured, and the walk fell to `dpass = 1`. Its R never informed the decision it
  was paid for (only the forecast game's later turns), and the FIT pass then searched **the d1 rollout pass the calibration
  had just finished** a second time: F1 after C in the same decision = 224,342 units = **21% of all of Cyclone's forecast
  units in that turn** (1,062,319).
* **Every forecast game recalibrates.** R is per GAME, and every development forecast game starts with
  `TurnSolver::ClearPerGameCaches()` (`DuelRunner.cpp` PlayForecast), so each of the up-to-89 forecast games an Enchanted
  Evening turn makes pays its own calibration (296,529 units over the 8 main games, 28% of their units; T1 decisions run
  4.40x their budget against 1.71x / 1.68x for T2 / T3, which reuse the game's R). Under `MTG_DUEL_CTR_RESUME` it is
  worse: the per-turn cache scope clears R at every forecast turn (section 2).

### 1.3 Why Cyclone overruns more than other decks

**Cyclone (measured, b1/b2):** its FIT d1 pass has few leaves (6-58) but each rollout costs R = 600-2,000 units: in these
forecast positions neither side wins inside the horizon (life 20/20 throughout, EE has no attackers on T1: `attacks=0`,
`x_creatures=[]`), so every rollout plays to the end, calling the opponent-combat hook each notional turn (54,849 hook calls
in the 162,564-unit decision). d1 pass = 7K-87K units = 0.4-4.8x the budget, run on credit every decision, plus the
per-forecast-game calibration that repeats it. EE (rollout ladder, 90K budget, no value sidecar) never binds in its own
forecasts (its T2-T4 forecast decisions 1.05-1.25x).

**Merfolk (FIT, same shape) and Stompy (no FIT): PENDING b2** (the parent fills this in).
* b2 is running: lane pid 1445809 (box_lane.sh), engine pid 1445826 (`mtg-int13k-a --batch b2/m.json`); output
  `build/scratch/s12fix-budget/b2/batch.err`; DONE marker `build/scratch/s12fix-budget/b2/DONE` (rc + time).
* Jobs in order: S10r__Cyclone__EE__00 (done, matches b1), S10r__Stompy__EE__01, S10r__Merfolk__EE__00, each round 1,
  additions off, `MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1`.
* Read: `python3 logs/duel/s12fix-budget/p16split.py build/scratch/s12fix-budget/b2/batch.err Merfolk 18000` (and `Stompy`,
  `Cyclone` for comparison) -- ratio, C/F share of the overrun; `grep '^\[p12fit\] T' b2/batch.err` after the Merfolk job
  starts -- R and d1 leaves (`est: d1=...(cX,lY)`). Expected reading: Merfolk shows the same two-pass structure with a smaller
  R (rollouts end sooner: it attacks), Stompy shows H/P passes only and ~1x.

### 1.4 What was done, and what was not

* **Fix A (#27, play change, DEFAULT OFF): `MTG_FIT_CAL_REUSE`.** When the lazy calibration ran in this decision, was not cut,
  returned a complete line, and the walk chose `dpass = 1`, the FIT pass takes the calibration's d1 rollout line instead of
  searching it again, and refines R from the calibration's rollout cost exactly as it would from its own pass (the same
  measurement). Saving on b1: the 224,342 units above (21% of the turn's Cyclone forecast units; every T1 forecast decision
  is such a case). Skipped under `fit_gate "ladder"` (its climb reads the pass's own line cache). It is **not an exact
  identity**: the second search runs on a transposition table / id-hint map warmed by the calibration and on a budget spent
  from its first unit (in-search enumerations stop at their `Exhausted()` tests), so its line can differ, and R differs by the
  refine. Hence OFF, with a verify arm: **`MTG_FIT_CAL_REUSE_VERIFY=1`** (diagnostic) searches as today, keeps that result
  (play byte-identical), and prints `[fit-cal-reuse] verify job= T= same=0/1 win=a/b units_fit= units_cal=` per case and
  `[fit-cal-reuse] total reused= verified= same= saved_units=` at exit. Code: `TurnSolver.cpp` `FitCalReuseOn` /
  `fitcalreuse::LineSig` (above `CalibrateSingleR`), `SingleRCalibration::line`, the `cal_reusable` flag at the lazy call,
  the reuse branch before the FIT loop and the verify after it. Inert at an unlimited budget: the FIT walk exists only at a
  finite budget (`single_mode >= 1 && !budget->Unlimited()`), so nothing becomes unfindable.
* **Not built: making the budget bind at ~1x.** The d1 rollout pass alone is 0.1x-4.8x the budget in these forecasts (F1 =
  2,507 .. 87K units), so "honour 18,000" means not running the only ranked pass, or reserving for it by cutting the probe:
  both re-price forecast search quality (the USER: "help the search out with prunes rather than just cutting it short"). The
  lossy shapes already exist, default OFF: FCOST R2 `MTG_FCAST_TURN_POOL` (a per-forecast-turn pool of 3x the model budget)
  and s12fix-cf's `MTG_DUEL_CF_ALLOW`. See question Q1.
* **Not built: removing the per-forecast-game calibration in the default forecast.** Sharing one R across a forecast's games
  would skip a charged pass and so change each game's budget state (the walk reads `Remaining()`), i.e. play. The resume
  route already removes whole replayed rounds (s12fix-cf Fix 1) and, with Fix B (section 2), no longer recalibrates per turn.

## 2. FIX-QUEUE #28: why `MTG_DUEL_CTR_RESUME` changes forecast outputs

**The resume itself is exact**: a game resumed from its snapshot equals the same game played from the start under the same
flag (int11 2.18: 10/10 `same=1`; s12fix-cf's unit test). What changes outputs is the **per-turn cache scope** the flag
turns on (`DuelRunner.cpp` PlayForecast turn loop, `if (k >= 1 && turn_scope) TurnSolver::ClearPerGameCaches()`): an
`FcSnap` holds the game state, engine copy, digest logger and unit meter but none of the scratch thread's per-game state, so
the flag makes every forecast game (resumed or not) forget that state at the start of each turn, and "the replay from the
snapshot" then equals "the replay from the start" only because both forgot it. Against the default forecast, which keeps it
warm across turns, that is a different game. It is an **incomplete snapshot made consistent by clearing**, not an RNG stream
or a loose cache key.

**What the clear forgets that moves play** (`TurnSolver::ClearPerGameCaches`, `TurnSolver.cpp` ~126883):
1. **The hybrid's learned cost model (the FIT R)** -- `HybridLearnedStateClear` empties the per-game key, so every FIT deck
   recalibrates R at the first FIT decision of EVERY forecast turn. Measured (s12fix-cf r1 vs r1s, the same game's budget-bind
   lines): Cyclone's turn-2 forecast decision **33,938 -> 70,011 units** (the extra ~36K = one calibration), 34,288 -> 78,490
   in the other worlds; the T2/T3 over-budget ratio 2.02x -> 3.63x and 2.09x -> 2.94x. That is the measured +28% units per
   forecast game. And a different R picks a different FIT depth whenever any depth is affordable (T2/T3 decisions with
   `rem > 0`, e.g. b2's `T2 rem=9912`, `T2 rem=7516`, `T3 rem=3508`), so it changes outputs too.
2. **The cross-decision id-order hints** (`IdHintGameClear`, `idhgame::t_prev`, up to `MTG_ID_HINT_CAP` = 262,144 entries):
   move ordering, hence alpha-beta cut order and units under a finite budget, hence the start gate.
3. **The breakpoint all-paths condemnation accumulator** (`BpAllPathsClear`; "an accumulator that decides what is condemned:
   PLAY determinism directly", its own comment) and the continuation-length memo (`BpLenMemo`, units only).
4. The plan memos (solve / m1 / enum / bp-enum caches) are priced hit-equals-miss (`MTG_CACHE_HIT_CHARGE` mode 1: a
   computation that charged units is never stored), so their warmth should not move units or play; the mana / refine memos are
   pure. Not verified individually here.

**Fix B (#28, DEFAULT ON, live only under `MTG_DUEL_CTR_RESUME`): `MTG_DUEL_FC_CARRY_LEARNED`.** The per-turn scope saves the
learned cost model before its clear and restores it after (`TurnSolver::SaveHybridLearnedState` / `RestoreHybridLearnedState`,
the `HybridLearnedState` value in `TurnSolver.h`), every `FcSnap` records it (`FcSnap::learned`, at both snapshot sites, the
loop top and the truncated set game's `final_at`), and a resumed game restores it right after its game-start clear. So a FIT
deck's forecast keeps the R its first turn calibrated, exactly as the default forecast does (channel 1 gone), the per-turn
recalibration disappears (expected: the +28% unit cost of the scope falls to roughly the cost of the remaining cold caches),
and the resume stays an identity (the snapshot carries what the carry keeps). It is a sound fold (it removes repeated work and
makes the scope's game closer to the default's), so ON; it does nothing while `MTG_DUEL_CTR_RESUME` is off, which remains the
USER's call (s12fix-cf Q1). Code: `DuelRunner.cpp` PlayForecast (`carry_learned`), `DuelChannel.h` / `DuelLandForecast.cpp`
`FcCarryLearnedOn`, `TurnSolver.cpp` after `HybridLearnedStateClear`.

**Is full identity with the default forecast possible? Yes, not impossible; it is a memory trade.** The snapshot would have to
carry copies of channels 2-3 as well (and, to be exact, every container `observeriso::Stash` swaps, plus the id-hint map and
the mana / route memos), restored on resume instead of cleared by the scope. The id-hint map alone can hold 262,144 entries
(~10 MB per snapshot at the cap), and a forecast keeps up to 64 stores x 1-2 snapshots (s12fix-cf), so worst case ~1 GB per
forecast; the plan memos also borrow bytes from the process-wide pool, so restoring them needs the observer scope's
re-admission bookkeeping. Not attempted without a build to measure what each channel actually moves; see Q2.

## 3. Unit tests (`test/unit/test_s12fix_budget.cpp`, registered in CMakeLists.txt; syntax-checked, not built)

1. `s12fix-budget: flag defaults` -- `FcCarryLearnedOn()` true, `TurnSolver::FitCalReuseOnForTest()` false.
2. `s12fix-budget: the hybrid's learned cost model saves, is forgotten by the per-game clear, and restores` -- Save/Restore
   round trip; `ClearPerGameCaches` empties both keys and the research R; a restore after it brings the value back.
3. `s12fix-budget: a FIT deck's forecast resumed from its turn snapshot equals the game from the start` -- Merfolk (FIT shape,
   its real profile + value sidecar attached as BatchRunner does), the per-turn scope forced on, `DuelAddResumeCheckForTest`
   (s12fix-cf's seam: parent recorded, child from the start vs resumed at turn 3): turns fingerprint and units equal. Without
   `learned` in the snapshot, the resumed game would recalibrate R at its first decision and its units would differ. Reports
   the FIT calibrations it saw (`TurnSolver::FitCalibrationCountForTest`; a WARN if the deal never reached a FIT decision).

## 4. Repros for the int13k-c(+this branch) build (manifests in `logs/duel/s12fix-budget/`; lane, one slot each)

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 <ENV> <binary> \
  --batch <manifest> --threads 1 --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir <dir> --game-trace-dir <dir>
```

| # | manifest | ENV | expected |
|---|---|---|---|
| A reuse identity rate | `cyc_ee00_r1.json` | `MTG_DUEL_FC_ADD_CF=0 MTG_FIT_CAL_REUSE_VERIFY=1 MTG_P16_TRACE=1` | output byte-identical to the default (verify keeps the searched pass); one `[fit-cal-reuse] verify` line per first-FIT forecast decision (8 in EE's T1 main forecasts); the `same=` count decides whether Fix A can be called an identity |
| B reuse saving | same | arm 1 default; arm 2 `MTG_FIT_CAL_REUSE=1` (both + `MTG_DUEL_FC_ADD_CF=0 MTG_P16_TRACE=1`) | arm 2: every T1 Cyclone forecast decision shows `F1:0/0/3/...` after its `C1`; Cyclone forecast units about -21% (`p16split.py ... Cyclone 18000`); compare EE's `[nc-k]` line and the forecast outputs (`[fc-trace] ... casts=`) per world |
| C carry | same (additions ON) | arm 1 `MTG_DUEL_CTR_RESUME=1 MTG_P16_TRACE=1`; arm 2 + `MTG_DUEL_FC_CARRY_LEARNED=0` | arm 2 reproduces s12fix-cf r1s (a `C1` in Cyclone's T2 and T3 forecast decisions, T2 ~70K units); arm 1 has `C1` only at T1 of each forecast game and T2 ~34K, as the default (no scope) run; compare both to the default forecast outputs (`tools/cmp_scope.py` of s12fix-cf): arm 1 should differ from the default in fewer worlds / addition games than s12fix-cf's 2/8 and 13/81 |
| D resume identity | same | `MTG_DUEL_CTR_RESUME=1 MTG_DUEL_CTR_RESUME_VERIFY=1 MTG_DUEL_FC_ADD_RESUME_VERIFY=1` | every `[ctr-resume] verify` and `[cf-resume] verify` line `same=1` (the carry keeps resumed = from start) |

## 5. Syntax check

`-fsyntax-only` through the lane (one slot), ctl-int13k's Release compile commands rewritten to this tree
(`build/scratch/s12fix-budget/tools/syntax.py`, run by `syntax_run.sh`): `src/ai/TurnSolver.cpp`, `src/duel/DuelRunner.cpp`,
`src/duel/DuelLandForecast.cpp`, `test/unit/test_s12fix_budget.cpp`: 4 OK, 0 errors, no warnings on the new code.

## 6. USER questions (defaults taken; nothing waits on them)

**Q1. The forecast's FIT decisions will keep running 2-5x their budget unless a forecast-only ceiling is adopted. Do you want
one?** Default taken: no new lever built. Numbers (b1): Cyclone's 22 main-forecast decisions used 1,062,319 units against a
396,000 limit (2.68x; T1 4.40x, T2 1.71x, T3 1.68x; max 9.0x), all of the excess in two passes the FIT shape runs on purpose
(the R calibration, 38%, and the one ranked d1 rollout pass, 62%). With Fix A on and `MTG_DUEL_CTR_RESUME` + Fix B, the
repeated calibration / repeated d1 pass go away (~21% of Cyclone's forecast units, plus the scope's per-turn recalibration);
what remains is one d1 rollout pass per forecast decision at 0.1-4.8x the budget, because Cyclone's rollouts against a board
neither side can kill within the horizon run to the end (R = 600-2,000 units per leaf, section 1.3). Bringing that to ~1x means
ranking the forecast's lines with fewer or shorter rollouts, which is the "cutting it short" you ruled against, so I recommend
NOT capping it; the existing default-OFF pool (`MTG_FCAST_TURN_POOL`, 3x per forecast turn) is the lever if a cap is wanted.

**Q2. Full `MTG_DUEL_CTR_RESUME` identity with the default forecast (snapshot the id hints and condemnation accumulator too)?**
Default taken: not built. Fix B removes the measured cost channel (+28% units) and the R channel of output change; the rest
needs larger snapshots (up to ~10 MB each at the id-hint cap). Worth doing only if repro C still shows output differences you
care about.

**Q3. Turn `MTG_FIT_CAL_REUSE` on?** Default taken: OFF. Decide after repro A: if `same=` equals `verified=`, it is an
identity on that sample and I would recommend ON (the rule for sound folds); otherwise it needs an A/B on the FIT decks
(Cyclone, Merfolk, Midrange Burn) in both seats.

## 1.3b Cross-deck result (b2, filled in by the parent 2027-01-01 ~21:45Z)
`p16split.py build/scratch/s12fix-budget/b2/batch.err <deck>`, round 1, mtg-int13k-a:

| deck | decisions | over limit | used / limit | max | overrun by pass |
|---|---|---|---|---|---|
| Cyclone | 75 | 43 | 1.02x | 9.0x | F 52%, C 32%, H 16% (29 calibrations; 23 of 69 FIT passes started with the budget already spent) |
| Stompy | 78 | 4 | 0.25x | 1.5x | none measurable (no FIT passes) |
| Merfolk | 57 | 4 | 0.21x | 1.1x | C 57%, F 36% (tiny: 14K units in total) |
| EE | 328 | 31 | 0.16x | 5.6x | all H (345K units over) |

The overrun is Cyclone-specific. Stompy, Merfolk and EE run well under budget on average; EE has a few heavy H decisions (max 5.6x).
So #29 (carry the learned R across forecast games) and Fix A matter mainly for the Cyclone model.
