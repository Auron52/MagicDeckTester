# One applier, step 3 handoff (after step 3c, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`, HEAD `af2f27525` (pushed).

## Done (hashes)
- `7e1b35aeb` won-stop + Whispers buyback draw line + t_gi global index; `ad01ade16` won-stop reverted (moved 11 EDF games).
- `2d50fb573` design notes for items 2 / 3: `logs/one-applier/step3-design-notes.md` (read this first).
- `af2f27525` report: `logs/one-applier/step3-report-2.md`. Lever OFF ALL PASS 311/311 byte-identical; lever ON searched 145
  moved, 0 slower, 1 faster, 0 unexplained; 0 applier-introduced payment findings in unmoved games.

## Remaining, in order
1. Item 2: recorded continuations as applier input (playback of `breakpoint_actions` keyed on `main_bp_ord` / the sink tree;
   design + miss rule + risk in the notes).
2. Item 3: resolver hook in `bp_searched_plan` with the executor's re-solve settings (fresh / tail / unverified / `cont`).
3. Step-1 log leftovers as their phases reach the lever. 4. d0 breakpoint phases.
5. NOT for the next agent unless asked: d0 second-pass replacement; Cyclone / Fluctuator / Treefolk cycling ports.

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings.

## Running jobs
None. (CI run 50827862974 for `2d50fb573` was still in progress at handoff; the newest push queues behind it. Check
`gh run list --branch wip/one-applier-20261221 --limit 3` once.)

## Validation recipe (unchanged)
Lever OFF: `MTG_PGO=0 MTG_RSS_CAP_GB=30 bash test/regression.sh --smoke`. Lever ON: add `MTG_ONE_APPLIER=1
MTG_POST_APPLY_ORACLE=1 MTG_POST_APPLY_ORACLE_OUT=<f> MTG_FD_ORACLE=1`, copy `test/logs/smoke/wins`, then
`step2_moves.py <wins> test/gt_logs build/scratch/one-applier/s3-off-census.jsonl --step3b` and
`pa_compare.py build/scratch/one-applier/s3-off-pa.jsonl <f>`. A change to the census copy apply needs a fresh lever-OFF census.
