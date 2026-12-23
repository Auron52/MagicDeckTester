# One applier, step 4 handoff (2026-12-22 ~00:45 UTC)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Previous: `step3-report-8.md`, `step3-handoff.md`.
Scratch: `/workspaces/MagicDeckTester/build/scratch/one-applier/` (below: `$S`).

## Done (hashes)
- `c7be777e5` (4a): TurnSolver `g_live_d0_pass2_handoff`: in the live d0 inline apply (apply-d0-bp), a deferred occurrence
  NOT armed by `live_d0_inline_arm` (plain cantrip site 3, trick 5, equip draw 6) resolves EMPTY and counts into
  `g_live_d0_inline_fired`, so TakeTurn asks for the d0 second pass (whose land block plays a drawn land) -- the d0
  executor's shape. `MTG_ONE_APPLIER_D0_BP` default ON under the lever. Also under the lever: every remaining non-apply
  verdict maps to the applier ("apply-x": entry2, observed, pinned, combo, bp/cont outside commit/fresh/tail/d0, threw;
  "scope" and d0-runner "bp" with D0_BP=0 stay on the executor); and (WRONG, fixed in 4b) an empty-plan apply for
  `!play_this_phase`.
- `177dd78d2` (4b): `!play_this_phase` under the lever -> `return false` (do nothing). 4a's empty-plan apply ran
  ApplyPlanDirect's dig loop in a non-searched main 2 (fluctuator d3 gi 8 T2 Canyon Slough chain, T3 -> T4): smoke s4ref
  (4a, lever ON) vs r8b ON had 14 searched digest moves, 12 slower (extraturns d5 gi 17/67, extraturns2hg gi 17,
  fluctuator d3 gi 8, d5 gi 8/87/133/138(loss)/167, fluctuator2hg gi 8, th d3/d5 gi 29). NOT YET VERIFIED (chain below).
- Local branch `s4-del-wip` = `660000692` (on top of 4a, NOT 4b): the deletion itself (pushed as
  `wip/one-applier-s4-del-20261222`). AIEngine.cpp 14,665 -> 8,763 lines; total `8 files, +105 / -6,484`
  (OneApplyCensus.h 94 and OneApplyStateDiff.inc 347 deleted; GameEngine census scope removed; TurnSolver
  ApplyReachesContinuation + g_apply_stop_depth + 3 ApplyStopAtContinuation calls removed; comments updated).
  New TakeTurn: `apply_playback(src)` (committed line with records: isolated copy apply, playback on a record miss),
  `apply_d0_inline(src)` (d0 runner, no records/bp_choice/combo, PlanOpensBreakpointForTest), `apply_plan(src)` (old
  one_apply body); tail / searched / d0 branches call apply_plan and return; everything after the d0 block (the executor
  twin incl. replay_recorded / replay_segment / resolve_draw_breakpoint) is gone; onecensus -> `oneapply` namespace
  (Pool, Esc, CopyApplyIsolation, RecTreeKey only). Built and linked (`$S/mtg-s4delA`). **d0 identity check: all 78,100
  d0 screen games byte-identical to the s4ref (4a lever-ON) smoke** (`$S/rp/s4delA-d0`).
  Its tail still has the 4a empty-plan apply (`apply_plan("empty")`); must become `return false` (4b).

## D0_BP result and decision (DONE)
d0 screen, 78 d0 configs, 78,100 games vs GT, binary `$S/mtg-s4a1` (TurnSolver fix only), lever ON + ENTRY2 default ON:
| arm | slower | faster | net | w->l | l->w | net wins |
|---|---:|---:|---:|---:|---:|---:|
| G: D0_BP off (= r8b-B, ENTRY2 only) | 226 | 562 | -248 | 35 | 238 | +203 |
| D: D0_BP on (with the fix) | 541 | 1,081 | -405 | 110 | 365 | +255 |
Old arm D (report 8): -263 / 239 / 471. Rule (net turns and net wins both no worse than OFF) holds -> **D0_BP ON**.
Cyclone and worldfire no longer differ from G; remaining worse decks in D: snow +28 (w->l 20, the site-8 truncate shape,
not iterated), melira +33, burn +17, alchemist +16. Per-deck: `step4-d0-screen-{G,D}.txt`. No follow-up attempt made.

## Running jobs (started 00:41 UTC)
`$S/chain-s4b.sh` (PID 4039391): sleep 200, then `chain-s4.sh s4ref2 "MTG_ONE_APPLIER=1"` (build 177dd78d2 ->
`$S/mtg-s4ref2`, scenarios with PA -> `$S/scenpa-s4ref2`, `$S/chain-s4ref2.scen`, lever-ON smoke with PA + trial PA ->
`$S/smoke-s4ref2.log`, `$S/s4ref2-pa.jsonl`, `$S/wins-s4ref2`, DONE marker `$S/chain-s4ref2.done`), and in parallel a d0
screen with `MTG_ONE_APPLIER_D0_BP=0` -> `$S/rp/s4ref2-B/wins`, marker `$S/s4ref2-d0.done`.
Do NOT touch src until `$S/build-s4ref2.log` shows BUILDRC (the build compiles the worktree).

## Remaining, in order
1. When s4ref2 finishes: (a) `rp/s4ref2-B` d0 must equal r8b-B (`$S/rp/r8b-B/wins`) on every digest (checks the 4b skip
   at d0); (b) `wins-s4ref2` searched configs must equal `wins-r8b-on` on every digest (0 searched moves; 4a's other
   verdict routes); d0 configs = D0_BP effect only. If (b) moves searched games, root-cause before going on.
2. Rebase the deletion onto 4b: `git cherry-pick s4-del-wip` (conflict at the end of TakeTurn: replace the 4b block +
   executor tail with a comment + `return false;` for a phase with no plan). Wait 200 s, `./build.sh`, then
   `chain-s4.sh s4final ""` (no lever env). **Byte identity**: every line of `wins-s4final/*.wins` == `wins-s4ref2`
   (311 configs), scenario outputs `scenpa-s4final/*.out` vs `scenpa-s4ref2` (and `.rc`).
3. Unit target once: `./build.sh release -- --target mtg-test` (box free), run it. Expected breakage: tests of the
   deleted executor, e.g. `test_dragonstorm_ritual_order.cpp` ~line 329 (MtgTestSeam::BpResolves, m_bp_resolves no
   longer incremented), `test_one_applier_log.cpp` (step-1 golden: executor vs applier log stream), possibly tests that
   assert executor-only d0 behaviour. Delete/update census/executor-only tests; one-applier/applier tests must pass.
   Leftover executor helpers with NO production caller (used by unit tests only): `AIEngine::UseSurplusLandAbilities`,
   `PerformDig`, `PerformDigFull`, `LandDrawCensusAfterDig` (+ `m_bp_resolves`); left in place to avoid churn -- list as
   follow-up (or delete with their tests: test_cyclone_phase1/3/stage5/remand_chain, test_sacdraw_refind).
4. Payment audit on the final binary: `pa_compare.py $S/r8b-off-pa.jsonl $S/s4final-pa.jsonl --examples 0 --moved
   $S/wins-s4final test/gt_logs` (bar: 0 applier-introduced findings in unmoved games; trial records `"rollout":1`).
5. Write `logs/one-applier/step4-report.md` (commits; D0_BP table above; 4b finding; deletion line counts; byte
   identity; unit tests; payment audit; step 5 needs: GT acceptance of smoke/regression with the one applier, held-out
   A/B at play settings, d8 b0 repros of slower searched games, regression/overnight coverage of observed-native
   (Coin Flip d>0; 0 observed verdicts in smoke) and MTG_NC_SEARCH plans, which now go through the applier). Commit with
   `git add -f`, push `wip/one-applier-20261221`. Check Windows CI once (`gh run list --branch wip/one-applier-20261221
   --limit 4`).
Not in scope: Gemstone Mine entered-this-turn, 0-counter land timing. Do NOT accept GT.

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings ("only averages should count").
- Repo hard rule: NO GREEDY PICK INSIDE THE SEARCH WINDOW (CLAUDE.md). The d0 runner is a permitted greedy site; do not add
  greedy choices at nodes with search depth remaining.

## Recipes
- `$S/chain-s4.sh <tag> "<envs>" [sleep]`: build, copy `$S/mtg-<tag>`, scenarios with PA, smoke with PA (+ trial PA).
- d0 screen: `BIN=<bin> bash $S/d0arm.sh <tag> "$(tr ' ' ',' < $S/d0jobs.txt)" [ENV=..]`; summary
  `python3 logs/one-applier/d0_summary.py $S/rp/<tag>/wins test/gt_logs`.
- Single game: `BIN=<bin> bash $S/replogb.sh <tag> <job> <gi> [ENV=..]`; `python3 $S/difflog.py <tagA> <tagB>` (run in `$S`).
- Wait on markers with a run_in_background until-loop; the kill -0 waiter on the nohup wrapper PID did not work.

## Update 00:50 UTC (after the handoff commit)
- `build-s4ref2.log`: BUILDRC=0 (`$S/mtg-s4ref2` = 177dd78d2); scenarios + lever-ON smoke still running (`chain-s4ref2.done`).
- Step 1(a) result: d0 screen with D0_BP=0 (`rp/s4ref2-B`) vs r8b-B: **56 of 78,100 d0 games differ**: dragonstorm 31,
  edf 16 (e.g. gi 807 T4 -> T6, 927 T5 -> T6, 961 T4 -> T5), keepmana 9; dragonstorm mixed (gi 31 T7 -> T5, gi 846 T8 ->
  loss). So either 4a's other routes (d0 post-combat tails with verdict cont/bp now on the applier: KeepMana is the
  main-2 tail deck) or the 4b skip (the executor ran end-of-main work on an EMPTY main 2: EdfAutoGoOffAfterCasts, the
  trailing activations / Grove drip, ReturnStagedFromHand) is not neutral at d0. Root-cause with `replogb.sh`
  (BIN=mtg-r8b vs BIN=mtg-s4ref2, both MTG_ONE_APPLIER=1 MTG_ONE_APPLIER_D0_BP=0) on edf_smoke_d0_s1001 gi 807 and
  keepmana; check the searched smoke (step 1(b)) the same way before rebasing the deletion.
