# One applier, step 3 handoff (after step 3i / report 6, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Read `logs/one-applier/step3-report-6.md`
first (3i), then `step3-report-5.md`, `step3-design-notes.md`.

## Done (hashes)
- `c868c01b4` item 2 (`apply-rec`); `a91fc9335` miss rule + live re-solve hook; `7aa079b59` item 3 narrowed;
  `0a30455ef` 3g `apply-cont` (report 4); `1ddeacb95` 3h (report 5).
- `3812b9b45` + the commit carrying this file (3i): phase-relative END-FLOAT audit (the 54 unmoved d0 findings were a
  per-TakeTurn audit window, not an applier defect); d0 held drop = deliberate defer (`land_decided`); new-land /
  held-drop second pass in the d0 branch; d0 `bp` inline mode built and PARKED (`MTG_ONE_APPLIER_D0_BP`, default OFF);
  the live hook's held-drop replay removed (it added unmoved payment findings). Smoke r6b: **OFF ALL PASS 311/311, no
  play change; ON searched 486 moved, 0 slower, 4 faster, 0 unexplained; 0 applier payment findings in unmoved games,
  searched AND d0**; d0 540 slower / 626 faster, net +20, w->l 175, l->w 295 (r5b 643 / 636 / +114); mazesend d0 +16
  (r5b +86). Fixture `breaching_protege_after_dragonstorm` T6.

## Remaining, in order (details in report 6, "What remains")
1. d0 `bp` (84,911 phases): with `MTG_ONE_APPLIER_D0_BP=1` d0 net +98 / w->l 417 vs +15 / 175. Trace per deck
   (mazesend, kittyv3 site-6 `note_draw_engine` second pass, melira, keepmana, snow, mirrorwing, alchemist, cyclone),
   probably together with the d0 second-pass replacement.
2. mazesend d0 residual +16: held drop before the second-pass re-solve (gi 1 T7), without moving payment.
3. Report 5 item 1 shared model defects (play changes with GT; outside this work).
4. NOT unless asked: the d0 second-pass replacement; the Cyclone / Fluctuator / Treefolk cycling ports.
5. Step 4 prerequisites: see report 6.

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings.

## Running jobs
None. `build/Release` holds the 3i binary (source = this commit).

## Validation recipe (unchanged)
Before a smoke run, run all scenarios lever ON first (`build/scratch/one-applier/scen_pa.sh <tag>`, ~15 s; grep the
`.out` files for FAIL), because the ON smoke aborts on a failing scenario. Then `build/scratch/one-applier/chain-r6.sh
<tag> 200` (it runs the scenario gate itself). Analysis: `speed_moves.py wins-<T>-on test/gt_logs [--all]`; `d0_summary.py wins-<T>-on test/gt_logs`;
`step2_moves.py wins-<T>-on test/gt_logs <T>-off-census.jsonl`; `pa_compare.py <T>-off-pa.jsonl <T>-on-pa.jsonl
--examples 0 --moved wins-<T>-on test/gt_logs`. Do not reuse a tag.
