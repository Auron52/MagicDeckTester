# One applier, step 3 handoff (after step 3g, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Read `logs/one-applier/step3-report-4.md`
first (3g), then `step3-report-3.md`, `step3-design-notes.md`.

## Done (hashes)
- `c868c01b4` item 2 (`apply-rec`); `a91fc9335` miss rule + live re-solve hook; `7aa079b59` item 3 narrowed (committed
  lines keep the applier canon). All validated (report 3).
- **3g (the commit carrying this file): `apply-cont` re-gated onto the applier** (committed + fresh searched plans whose
  apply reaches a dig / self-return / cycling step). Smoke s4a: **OFF ALL PASS 311/311, no play change; ON searched 450
  moved, 0 slower, 4 faster (buyback gi 16, niv gi 81, shades gi 42, th2hg gi 47)**; 1 unexplained move (breaching d5
  gi 118, win turn unchanged); 0 payment findings in unmoved configs (only the old scenario END-FLOAT record).
  Why the executor stopped there, and the two fresh-plan repro verdicts (mirrorwing gi 15: executor loses the T7 land
  drop, applier right; buyback gi 6: applier keeps the scored Karoo), are in report 4.

## Remaining, in order
1. Root-cause breaching d5 gi 118 T3 (repro: `build/scratch/one-applier/replog.sh <tag> breaching_smoke_d5_s1001 118
   [MTG_ONE_APPLIER=1]`; game logs printed by `acts.py <json> <lo> <hi>`).
2. Name the END-FLOAT scenario: run `build/scratch/one-applier/scen_pa.sh <tag>` (lever ON, one PA file per scenario,
   ~15 s at 32 cores) and grep `"pays":180`. Trace where the executor loses the Karoo reservation in buyback d5 gi 6 T2
   (needs a temporary trace; the re-solve-land branch has the karoo guard).
3. Step-1 log leftovers (Niv draw loop, hoisted equips, typecycling) as their phases reach the lever.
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
None. `build/Release` holds the 3g binary (source = this commit). CI on the branch: earlier runs were pending /
in progress at handoff; check `gh run list --branch wip/one-applier-20261221 --limit 3` once, `gh run view <id>
--log-failed` if red.

## Validation recipe (unchanged)
`build/scratch/one-applier/chain-s3d.sh <tag> "" 200` (build after the 9p wait, OFF census smoke, ON smoke). Analysis:
`speed_moves.py wins-<T>-on test/gt_logs`; `step2_moves.py wins-<T>-on test/gt_logs <T>-off-census.jsonl`;
`recm_summary.py <T>-off-census.jsonl`; `pa_compare.py <T>-off-pa.jsonl <T>-on-pa.jsonl --examples 0 --moved
wins-<T>-on test/gt_logs`. Do not reuse a tag (build-<tag>.log is overwritten).
