# bs-oracle handoff 3

Branch `wip/bs-oracle`, worktree `.claude/worktrees/bs-oracle`. Scratch S = `/workspaces/MagicDeckTester/build/scratch/bs-oracle/`.

## Done (commits)
- 46bac5be5, 282153f33 (WIP): three oracle-side cuts + per-decision tallies + tests (details in the commit messages).
  - MTG_ORACLE_BP_RETAIN (ON): oracle-scope bp continuation cache keeps lists (cap 262144, 256 MB/thread quota, shadow
    cleared with it). Check MTG_ORACLE_BP_RETAIN_CHECK=1: 804,000 served lists re-derived, 0 mismatch (g5, g531, g51).
  - MTG_ORACLE_PARETO_FAST (ON): fast cover test + frontier admission grouped by screen (sum, mask), conditional erase.
    Check MTG_ORACLE_PARETO_FAST_CHECK=1: 715 M pairs, 0 mismatch (on the pre-grouping build).
  - MTG_ORACLE_BACKSTOP_UNITS (ON): backstop = priced + 10 us/frontier record + 5 ns/screen visit; no clock.
  - Unit: 4350 / 4351 passed on 46bac5be5; the failure was the first form of the retention test (no derivations through
    MenuVerdicts). Reworked in 282153f33 (direct applies inside the scope); its rerun is units4 (below).

## Measurements so far
- Task 1 (memo_dc vs lf_dc, `cmpdec_memo_lf.txt`): 96 decisions finish on both, 0 flag diffs; 8 capped on both; 1
  finishes only on fold (g170 T4 m1); 7/7 games still capped on both; 0 digest diffs.
- g5 T5 m1 (32 plans), single decision, CPU s (box loaded, read the counts first): lf-equivalent off arm 627 s (31.1 G
  screen visits, 933,526 frontiers, 199,829 derivations, 43.2 priced s); retain only 33,499 derivations, 26.2 priced s;
  compact scan (mtg.pf) 63.3 s / 702 G instructions; grouped (mtg.pg) 49.4 s / 471 G instructions, 2.73 G visits.
  Classes CAPPED=31 on every arm, digest d07f29a026fb4a3d on every arm.
- g51 T4 m1 (task 3): of 1.64 M payment tables in 60 priced s on mtg.lf only 24,768 are the oracle's frontier tables;
  the rest are the engine payer's line-keep tables inside derivations' trial applies. {G} tables hold 84% of probes
  (surplus one-more-tap supersets 1.05 M); 1.28 M {15} tables came from repeated derivations and vanish with
  retention (payprobes_g51_lf.txt vs payprobes_g51_dcen.txt). g51 is also Pareto-heavy (1.06 G visits at 71 K frontiers).
- After the cuts at 300 priced s (prices 0): g531 207 CPU s, g51 176 CPU s (priced already over CPU); g5 49.4 CPU s
  for 26.2 priced -> the fitted prices.

## Running jobs (all mine; DONE markers)
- `S/chain5.sh` (PID under 3404736): waits for S/stage4.DONE and S/units4.DONE, builds S/mtg.fin (282153f33), then
  fin_bs (mbs20), fin_other (mother), fin_dc_a (mdc7, 2 threads) in a 2-slot lane job, and fin_dc_b (mdc7, 1 thread)
  in a 1-slot lane job at the same time; writes logs/bs-oracle/cmp_bs20_fin.txt, cmp_other_fin.txt, cmpdec_lf_fin.txt,
  cmpdec_fin_ab.txt, priced_other_fin.txt; marker S/chain5.DONE.
- `S/stage4.sh` (lane): its check-mode runs s4_g5_chk / s4_g531_chk on mtg.pg (grep "check:" in S/s4_*chk.err).
- units4 (build lock + lane): rebuilds mtg-test and runs the two new cases -> S/unit4_new.log, S/units4.DONE.

## Remaining, in order
1. Read units4; if the retention case still fails, fix the test premise (no derivation reached) and rerun.
2. When chain5 is done: report Blood Sun 20-game CPU / flags / counters / digests vs lf_bs; Dragonstorm + Prevent
   Damage priced work and digests vs lf_other; how many mdc7 decisions finish (fin_dc_a) vs lf_dc; and
   cmpdec_fin_ab.txt: fin_dc_a vs fin_dc_b must agree decision for decision (the determinism claim).
3. Full unit run on the final tree (scripts/unit_par.sh, 2 cores, in the lane), then write report3.md, force-add,
   push wip/bs-oracle (never phase-1-2-deck-analyzer).

## USER rulings carried (verbatim from the brief)
- "cut CPU": suite headroom never justifies CPU. A sound collapse defaults ON; a lossy narrowing needs its A/B;
  everything findable at unlimited budget. USER-owned decisions are surfaced, never settled.
- NEVER push phase-1-2-deck-analyzer; no GT accept; no smoke/regression tiers; do NOT take claude_box.lock; every
  run through scripts/box_lane.sh --slots N <= 2.
