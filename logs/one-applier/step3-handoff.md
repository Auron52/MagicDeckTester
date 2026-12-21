# One applier, step 3 handoff (after step 3f, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Full write-up of this part:
`logs/one-applier/step3-report-3.md` (read it first); earlier: `step3-report-2.md`, `step3-design-notes.md`.

## Done (hashes)
- `c868c01b4` item 2 (recorded continuations -> `apply-rec`, recording-world apply). Validated.
- `a91fc9335` item 2 miss rule (`rec-miss`) + item 3 live re-solve hook. s3e smoke: OFF byte-identical; ON 5 slower
  / 1 unexplained, caused by the hook re-solving on COMMITTED lines and by `apply-cont`.
- `7aa079b59` **item 3 narrowed**: hook returns the applier canon when `fd_plan_committed` (trace `c`); `apply-cont`
  back to the executor (`cont`). `pa_compare.py --moved`, `speed_moves.py`.
- s3f smoke (`7aa079b59`): **OFF ALL PASS 311/311, 0 changed; ON searched 230 play-changed, 0 slower, 3 faster
  (niv gi 81, shades gi 42, th2hg gi 47), 0 unexplained; no applier-introduced payment finding in an unmoved config**
  (one pre-3c scenario END-FLOAT record, unattributable). Evidence: `step3f-moves-lever-on.txt`,
  `step3f-pa-compare.txt`, `step3f-recm.txt` (+ `step3e-*`, `step3d-pa-compare.txt`).

## Remaining, in order
1. `cont` phases (3,155 searched): port the executor's reactive self-return / dig / cycling policy so the applier
   reaches no site-10 occurrence the executor does not (breaching which-copy, extraturns Walk the Aeons / Horn of Greed,
   buyback Sprout Swarm recast), then re-gate `apply-cont`. See report 3.
2. Fresh item-3 classes (no slower game): `(defer)` land the executor leaves in hand after a fresh tutor / exile-draw
   (repro mirrorwing d5 gi 15 T7, hinata d5 gi 45 T6); Karoo + cantrip re-solve land (repro buyback d5 gi 6 T2).
3. Step-1 log leftovers (Niv draw loop, hoisted equips, typecycling) as their phases reach the lever (none in s3f).
4. d0 breakpoint phases (hook returns false at depth 0).
5. NOT unless asked: d0 second-pass replacement; Cyclone / Fluctuator / Treefolk cycling ports.

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings.

## Running jobs
None. `build/Release` (worktree build volume) holds the `7aa079b59` binary. CI: the `7aa079b59` push run was still
pending at handoff (`gh run list --branch wip/one-applier-20261221 --limit 3`).

## Validation recipe (unchanged)
Lever OFF: `MTG_PGO=0 MTG_RSS_CAP_GB=30 bash test/regression.sh --smoke` (with `MTG_ONE_APPLY_CENSUS=1
MTG_ONE_APPLY_CENSUS_OUT=<f> MTG_POST_APPLY_ORACLE=1 MTG_POST_APPLY_ORACLE_OUT=<f>` it is also the census run). Lever ON:
add `MTG_ONE_APPLIER=1 MTG_POST_APPLY_ORACLE=1 MTG_POST_APPLY_ORACLE_OUT=<f> MTG_FD_ORACLE=1`. The new census emits
step-3 verdicts natively, so `step2_moves.py` needs no `--step3b`.

Analysis after a chain run `<T>`: `speed_moves.py wins-<T>-on test/gt_logs`; `step2_moves.py wins-<T>-on test/gt_logs
<T>-off-census.jsonl`; `recm_summary.py <T>-off-census.jsonl`; `pa_compare.py <T>-off-pa.jsonl <T>-on-pa.jsonl
--examples 0 --moved wins-<T>-on test/gt_logs`.
