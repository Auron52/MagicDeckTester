# int13k-e integration record (wip/ctl-int13ke)

Base: `wip/ctl-int13kd` 8a6672e432 (int13k-d, including its DuelFcEotWindowForTest linkage fix). Scope: cherry-pick, flag
check, syntax check and link-risk check. **No build and no games.**

Source ranges (each branch's own commits only):
* wip/s12fix-tiefix 818bc1abae: `git log origin/wip/ctl-int13kc..origin/wip/s12fix-tiefix` (base int13k-c 72048bd8c3, which
  is an ancestor of int13k-d).
* wip/s12fix-fitr c972842508: `git log origin/wip/s12fix-budget..origin/wip/s12fix-fitr`. Its base wip/s12fix-budget
  12a1531cd7 is in int13k-d by patch: `git cherry origin/wip/ctl-int13kd origin/wip/s12fix-budget` lists all five cf/budget
  commits with `-` (already applied).
* wip/s12fix-calzero 4acd963f36: `git log origin/wip/s12fix-fitr..origin/wip/s12fix-calzero`.

## Picks (cherry-picked with `-x`, in this order)

| source | source commit | int13k-e commit | what |
|---|---|---|---|
| wip/s12fix-tiefix | 5510058de4 | e646aee885 | Stompy threat tiers ST1 (MTG_DUEL_STOMPY_THREAT ON; StompyDuel::ThreatTier), land-swap twin search moved unchanged from AIEngine.cpp into lifetwin::LandSwapTwins (LifeTwin.h; MTG_NCK_LAND_SWAP now read per call via lifetwin::LandSwapOn, default still ON), seq-31 fixture test_s12fix_tiefix.cpp, CMakeLists line |
| | 818bc1abae | 591b9930a8 | record logs/duel/s12fix-tiefix.md |
| wip/s12fix-fitr | 64465958b2 | be59c83ce9 | forecast games carry the FIT R across half-turns (MTG_DUEL_FC_R_CARRY OFF; MTG_DUEL_FC_R_CARRY_VERIFY OFF diagnostic); TurnSolver.{h,cpp} (FitRGet/FitRSeed/FitRPut), DuelChannel.h (FcFitR, FcRCarryOn, FcFitRHarvest), DuelLandForecast.cpp, DuelRunner.cpp, DuelSplit.inc, test_s12fix_fitr.cpp, CMakeLists line, logs/duel/s12fix-fitr/{carrysplit.py,cyc_ee00_r2.json} |
| | c972842508 | 3e05806722 | record logs/duel/s12fix-fitr.md |
| wip/s12fix-calzero | 629f7c4421 | 062163d740 | an exhausted FIT R calibration does not pay its rollout half twice (MTG_FIT_CAL_ZERO OFF); TurnSolver.{h,cpp}, test_s12fix_calzero.cpp, CMakeLists line |
| | 4acd963f36 | cb7863340c | record logs/duel/s12fix-calzero.md + logs/duel/s12fix-calzero/calzero.py |

All three records and their subdirectories are in the tree: logs/duel/s12fix-tiefix.md, logs/duel/s12fix-fitr.md +
logs/duel/s12fix-fitr/, logs/duel/s12fix-calzero.md + logs/duel/s12fix-calzero/.

## Conflicts and resolutions

Two, both in the unit-test list of `CMakeLists.txt`, both the same shape (two branches each appended a test after the same
anchor line). Resolved as the union, keeping every line:

1. **tiefix pick (5510058de4)**: int13k-d had added test_s12fix_cf.cpp + test_s12fix_budget.cpp; tiefix (based on int13k-c)
   added test_s12fix_tiefix.cpp at the same spot. Kept all three (cf, budget, tiefix).
2. **fitr pick (64465958b2)**: HEAD now had test_s12fix_tiefix.cpp; fitr added test_s12fix_fitr.cpp at the same spot.
   Kept both.

calzero then applied cleanly. Final order in CMakeLists.txt (lines 579-583): test_s12fix_cf, test_s12fix_budget,
test_s12fix_tiefix, test_s12fix_fitr, test_s12fix_calzero. No source file conflicted: tiefix touches AIEngine.cpp,
LifeTwin.h, StompyDuel.{h,cpp}; fitr and calzero touch TurnSolver.{h,cpp} and the duel files, and calzero was written on top
of fitr.

## Flag defaults (int13k-d 8a6672e432 vs int13k-e tip)

Whole-tree scan of every `EnvOn/EnvInt/EnvDouble("MTG_...", default)` read under src/ at both commits
(`build/scratch/int13ke/flags.py`): 2845 flags at int13k-d, 2849 at int13k-e. The only differences are four additions:

| flag | default | read at | from |
|---|---|---|---|
| MTG_DUEL_STOMPY_THREAT | **ON** (`EnvOn(..., true)`) | StompyDuel.cpp | tiefix |
| MTG_DUEL_FC_R_CARRY | OFF | DuelLandForecast.cpp FcRCarryOn | fitr |
| MTG_DUEL_FC_R_CARRY_VERIFY | OFF (diagnostic) | DuelLandForecast.cpp FcRCarryVerifyOn | fitr |
| MTG_FIT_CAL_ZERO | OFF | TurnSolver.cpp | calzero |

MTG_NCK_LAND_SWAP: unchanged default ON. The read moved from a function-local `static const bool s_land_swap =
EnvOn("MTG_NCK_LAND_SWAP", true)` in AIEngine.cpp to `lifetwin::LandSwapOn()` (LifeTwin.h), read per call so the unit
test can scope it. No int13k-d default changed (no flag's default set differs except the four additions above).
calzero also adds a trace line under the existing MTG_P12_FIT_TRACE (default OFF, unchanged).

## Syntax check

`g++ -std=c++20 -fsyntax-only` through the lane (`scripts/box_lane.sh --slots 1 --cap-gb 4`), using ctl-int13k's Release
compile_commands with src/test include paths rewritten to the ctl-int13ke tree (scripts `build/scratch/int13ke/syntax.py`,
`syntax_run.sh`, `syntax_list.txt`; per-file logs `build/scratch/int13ke/logs/syntax/`). **SYNTAX DONE bad=0**
(rc=0 2027-01-01T23:11:14Z). Every OK line names the ctl-int13ke tree, and each per-file log shows
`-I/workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src`:

```
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src/ai/AIEngine.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src/ai/TurnSolver.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src/ai/duel/StompyDuel.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src/ai/duel/DuelProviders.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src/duel/DuelLandForecast.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/src/duel/DuelRunner.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/test/unit/test_s12fix_tiefix.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/test/unit/test_s12fix_fitr.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13ke/test/unit/test_s12fix_calzero.cpp
OK  rc=0 errors=0 /workspaces/MagicDeckTester/build/scratch/int13ke/zz_int13ke_headers_tu.cpp
```

DuelProviders.cpp is unchanged but includes the changed StompyDuel.h (new `ThreatTier` override), so it was checked too.
DuelSplit.inc is covered through DuelRunner.cpp (its only includer). The temp TU includes LifeTwin.h, TurnSolver.h,
ai/duel/StompyDuel.h and duel/DuelChannel.h and lives in build/scratch (not in the tree). A syntax check does not catch link
errors; see the link-risk check below.

## Link-risk check

The new tests forward-declare two functions themselves:
* `void S12fixCalZeroRolloutHalfForTest(...)` (global namespace; test_s12fix_calzero.cpp) -> defined at
  src/ai/TurnSolver.cpp:146445, at file scope (no enclosing namespace, not `static`): external linkage. OK.
* `void duel::DuelPlayForecastFitRForTest(...)` (test_s12fix_fitr.cpp and test_s12fix_calzero.cpp) -> defined at
  src/duel/DuelRunner.cpp:5243, enclosed only by `namespace duel` (not anonymous, not `static`): external linkage. OK.

Also checked the new functions the tests reach through changed headers: `duel::FcRCarryOn`, `duel::FcRCarryVerifyOn`,
`duel::FcFitRHarvest` (DuelLandForecast.cpp:146-148, `namespace duel` only), and the TurnSolver statics
`SetFitCalZeroForTest/FitCalZeroOnForTest/FitCalZeroDeferredForTest` (TurnSolver.cpp:146453-146455) and
`FitRGet/FitRSeed/FitRPut/FitRCarrySkipsForTest` (TurnSolver.cpp:133471-133495), `StompyDuel::ThreatTier`
(StompyDuel.cpp:118): all at file scope, qualified members. `lifetwin::LandSwapOn/LandSwapTwins` are header `inline`.
**No fix needed; no extra commit.**

Method: `build/scratch/int13ke/nsat.py` walks the file tracking brace nesting (skipping comments, string/char/raw-string
literals) and prints the namespace stack at a line. Validated on last round's defect: at 8a6672e432^ it reports
DuelFcEotWindowForTest as `['ns:duel', 'ns:<ANON>']`, and at 8a6672e432 as `['ns:duel']`.

## CMakeLists.txt

test_s12fix_tiefix.cpp (581), test_s12fix_fitr.cpp (582), test_s12fix_calzero.cpp (583) are all listed. Not built.

## Repro union (from the three records)

**R1. tiefix #17 (no-change check for ST1)** -- s12fix-tiefix.md "#17 ... Repro"
* Job `S11__EE__Stompy__00` from `build/scratch/duel/set11/manifest.json`, `"stop_after_round": 2`. Manifest and run script
  `build/scratch/s12fix-tiefix/r17/{m.json,run.sh}` (set `BIN`). Env: defaults (ST1 ON).
* Expected: seq 23 unchanged: O-Ring on Llanowar (cand 1); cand 7 (Priest) reads `T13 nw nw T7 nw` and is bound-dropped, as
  in set 11. (The int13k-a replay took ~25 min on one thread with traces.)

**R2. tiefix #15 (land-swap twin)** -- unit test only: `mtg-test -tc="s12fix-tiefix*"` (3 cases). No game repro: the game
no longer reaches seq 31's board.

**R3. fitr #29 (FIT R carry)** -- s12fix-fitr.md section 7. S10r__Cyclone__EE__00 to `stop_after_round 2`, manifest
`logs/duel/s12fix-fitr/cyc_ee00_r2.json`, one lane slot per arm, all arms on the SAME binary:
```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 MTG_DUEL_FC_ADD_CF=0 \
  MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1 <ENV> <binary> --batch logs/duel/s12fix-fitr/cyc_ee00_r2.json --threads 1 \
  --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json --game-log-dir <dir> --game-trace-dir <dir>
python3 logs/duel/s12fix-fitr/carrysplit.py <batch.err> Cyclone 18000
```
| arm | ENV | expected |
|---|---|---|
| A control | (none) | b0 (int13k-a): r1 Cyclone forecasts 22 decisions / 1,062,319 units / 8 calibrations; r2 47 / 4,351,121 / 15. Moves on int13k-e; compare B and C to THIS arm on the same binary |
| B verify | `MTG_DUEL_FC_R_CARRY_VERIFY=1` | play + units byte-identical to A; no `[fitr-carry] verify` in r1; r2 ~13 lines `cut=0` with `dpass_cal == dpass_carry == 1`, ~2 `cut=1`; exit `verified=~15 same_dpass=~13 both_d1=~13 cal_cut=~2 cal_units=~1.56M` |
| C carry | `MTG_DUEL_FC_R_CARRY=1` | r1 identical to A (unless a Cyclone forecast game's end-step window fires; `MTG_DUEL_FC_EOT_TRACE=1` shows it); r2 **0 calibrations** in Cyclone forecast decisions (no `C1` in `[p16]`; exit `[fitr-carry] total seeded=N skipped=~15`), Cyclone forecast units ~2.8M-3.7M instead of 4.35M; compare `[duel-dev]` / `[fc-trace] casts=` per world and EE's r2 play with A |
| D resume identity | `MTG_DUEL_CTR_RESUME=1 MTG_DUEL_CTR_RESUME_VERIFY=1 MTG_DUEL_FC_ADD_RESUME_VERIFY=1 MTG_DUEL_FC_R_CARRY=1` | every `[ctr-resume] verify` / `[cf-resume] verify` line stays `same=1` with the seed in play |

**R4. calzero #30 (exhausted calibration)** -- s12fix-calzero.md section 4. Same game, manifest and command line as R3
(additions off, traced), read-out `python3 logs/duel/s12fix-calzero/calzero.py <batch.err> Cyclone 18000`:
| arm | ENV | expected |
|---|---|---|
| A control + identity count | `MTG_FIT_CAL_REUSE_VERIFY=1` | play = default. b0: zero-case calibrations r1 3 (143,445 units, 0 cut, repeat F 107,680), r2 7 (1,317,310, 2 cut at 450,002 / 450,665, repeat 339,803); `[fit-cal-reuse] verify ... zero=1` on each non-cut zero case (8 before divergence); exit `zero_verified=8 zero_same=?` (answers calzero Q1). Compare B with THIS arm |
| B flag | `MTG_FIT_CAL_ZERO=1` | exit `[fit-cal-zero] total deferred=10 as_fit=10 as_fit_cut=2 late=0 late_cut=0 unrun=0` on b0-equivalent play; decisions identical to A up to the first zero case; the two cut cases: `C1` tiny + `F1` ~450K status 1 with a `[p12fit]   CALZERO-CUT` line, decision `used=` identical to A (468,002 / 468,667); Cyclone forecast units r1 ~0.95M, r2 ~4.01M if lines agree |

Unit tests for all three: `mtg-test -tc="s12fix-tiefix*"`, `-tc="s12fix-fitr*"`, `-tc="s12fix-calzero*"`.

## Open USER questions carried from the records (defaults taken; nothing waits)

* tiefix Q1: ST1 (Stompy threat tiers) shipped ON with no A/B yet; keep ON, or hold OFF until an EE-vs-Stompy A/B? Default ON.
* fitr Q1: turn MTG_DUEL_FC_R_CARRY ON? Default OFF. b0: removes 15 calibrations = 1,562,400 of 4,351,121 Cyclone forecast
  units (35.9%) in EE's round-2 forecasts; recommendation ON once R3 arm B shows the depth picks agree and arm C's forecast
  outputs look no worse than A's.
* calzero Q1: turn MTG_FIT_CAL_ZERO ON? Default OFF. b0: saves 107,680 units (10.1%) r1 and 339,803 (7.8%) r2 of Cyclone
  forecast units; recommendation ON if `zero_same == zero_verified` on R4 arm A. Adds nothing where MTG_FIT_CAL_REUSE is on,
  and acts only in a duel's first half-turn (and real games) if MTG_DUEL_FC_R_CARRY is on.
