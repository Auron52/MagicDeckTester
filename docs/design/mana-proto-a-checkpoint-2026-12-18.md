# Mana prototype A: running-work checkpoint (December 18, 10:50 UTC)

Owner: the mana-redesign Claude session. Evidence worktree `.claude/worktrees/mana-proto-a` (branch `wip/mana-proto-a-20261210`).
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a` (`$L`). Evidence dir
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete` (`$E`). Results so far are in
`mana-proto-a-integration-rethink-2026-12-16.md` (sections "Pooled screen of the split-lists candidate" and "Inner-node pass").

## Running
1. **Big slot: inner-node pooled screen.** `de29bf40c` (`HEAD:src` `ff1271701dd2`), binary `$L/inner/mtg.inner3`, p100, four cohorts,
   27,600 trial jobs. Chain pid `$L/inner3-chain.pid`; output `$L/inner3-p100-pooled`; DONE `$L/inner3-p100-pooled.DONE`; the chain runs
   `check-lsplit-pooled.py $L/inner3-p100-pooled` into `$L/inner3-p100-pooled.check.txt`. ETA about 14:00 UTC.
   Next: compare with `$E/lsplit_p100_pooled/pooled-table.md` (does closing the inner gap move the pooled losses?), archive
   (adapt `archive-lsplit-pooled.py`), doc, push; d8/b0-recover its new later games on the big slot with at most 4 workers (the
   8-worker lsplit replay was killed at its 30 GiB cap).
2. **Lane: rest of the lsplit d8/b0 replay.** `recover-lsplit-later.py rest` (2 workers), pid `$L/lsplit-recover-rest.pid`, output
   `$L/lsplit-p100-pooled-recover-rest`. Seven games: Hinata 1541439/1545657, Gods 1544095/1545377/1545677, EDF 1545011, AA 1544185.
   The first replay (`$L/lsplit-p100-pooled-recover`, exit 137) recovered all 14 it finished.
3. **Lane: m2 block recoveries.** `$L/block1544000-recover.pid` (AA 1544185 pending; 9/10 recovered) and `$L/block1545000-recover.pid`
   (EDF 1545011 pending; AA 1545067 recovered at T5). Outputs `$L/allowance-p50-block<N>-recover`.

## Then
- Archive the recoveries into `$E`, regenerate `$E/SHA256SUMS` over `git ls-files`, update the doc, push (`git add -f`).
- Write the December 22 convergence recommendation. Current reading: fixing leaks by construction made the base budget honest
  (−0.35%) but moved the worse-deck set (Hinata +7, BloodSun +2, Snow +2, FiveColour +1 pooled), costs ~+10% units / ~+21% CPU at
  p100, and a 23-channel output frame caught nothing; that is the "moves a loss" rethink trigger unless the inner3 screen says otherwise.
- Questions to surface (not blocking): keep A in base playouts (default yes); p100 vs p50 (default p100).
- Session close: `python3 scripts/check_references_safe.py`; CronDelete the session status timer.
