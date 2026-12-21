# One applier, step 3 handoff (after step 3h / report 5, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Read `logs/one-applier/step3-report-5.md`
first (3h), then `step3-report-4.md`, `step3-design-notes.md`.

## Done (hashes)
- `c868c01b4` item 2 (`apply-rec`); `a91fc9335` miss rule + live re-solve hook; `7aa079b59` item 3 narrowed;
  `0a30455ef` 3g `apply-cont` (report 4).
- **3h (the commit carrying this file)**: post-win EMPTY in the live apply (TurnSolver.cpp); the miss rule exempts a
  winning copy apply; d0 `cont` / `combo` phases go to the applier, with the d0 greedy `Solve` in the live hook; an
  open held drop after a d0 apply asks for the second pass. Smoke r5b: **OFF ALL PASS 311/311, no play change; ON
  searched 486 moved, 0 slower, 4 faster, 0 unexplained; 0 applier payment findings in unmoved SEARCHED games**;
  d0 643 slower / 636 faster, net +114 (3g: 390 / 57 / +251).
- Verdicts: item 1 (breaching gi 118) = shared model defects plus sweep timing, not an applier defect. Item 2 =
  scenario `aa_staff_in_hand_umbra_loop_seed12345681_t3`, a post-win float, now fixed. Item 3 = the executor's
  flood-keep greedy `TryPlayLand` has no `karoo_deferred` guard. Item 4 = no mirror needed (hoisted equips are an
  executor duplicate line).

## Remaining, in order (details in report 5, "What remains")
1. jumbo d0: 48 END-FLOAT records in unmoved games (`apply-d0-cont`, site-10 d0 hook). Seeds 1002 T4, 1142 T3,
   1549 T4.
2. mazesend d0: +86 net, 119 slower (gi 1, 7, 22, 31, 32; census "BUG" gi 176 / 246). Replicate the executor's
   end-of-main held-drop replay (`TryPlayLandKeeping(GreedyLandDropsHeld)` / `TryPlayLand`) in the d0 branch of
   `one_apply("d0")` before requesting the second pass.
3. d0 `bp` phases (held back): truncate-and-re-solve at the first top-level cast-armed occurrence at d0. The fixture
   `breaching_protege_after_dragonstorm` must stay at T6.
4. NOT unless asked: the d0 second-pass replacement; the Cyclone / Fluctuator / Treefolk cycling ports.

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings.

## Running jobs
None. `build/Release` holds the 3h binary (source = this commit).

## Validation recipe (unchanged)
Before a smoke run, run all scenarios lever ON first (`build/scratch/one-applier/scen_pa.sh <tag>`, ~15 s; grep the
`.out` files for FAIL), because the ON smoke aborts on a failing scenario. Then `build/scratch/one-applier/chain-s3d.sh
<tag> "" 200`. Analysis: `speed_moves.py wins-<T>-on test/gt_logs [--all]`; `d0_summary.py wins-<T>-on test/gt_logs`;
`step2_moves.py wins-<T>-on test/gt_logs <T>-off-census.jsonl`; `pa_compare.py <T>-off-pa.jsonl <T>-on-pa.jsonl
--examples 0 --moved wins-<T>-on test/gt_logs`. Do not reuse a tag.
