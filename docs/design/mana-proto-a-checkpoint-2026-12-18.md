# Mana prototype A: running-work checkpoint (December 18, 18:50 UTC)

Owner: the mana-redesign Claude session. Evidence worktree `.claude/worktrees/mana-proto-a` (branch `wip/mana-proto-a-20261210`).
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a` (`$L`). Evidence dir
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete` (`$E`). Results so far are in
`mana-proto-a-integration-rethink-2026-12-16.md` (sections "Pooled screen of the split-lists candidate" and "Inner-node pass").

## Running
1. **Big slot: full-suite paired blocks → d8/b0 replay** (chain `$L/inner3-paired-chain.sh`, pid `$L/inner3-paired-chain.pid`,
   started 18:45 UTC). `run-inner3-paired-full.py` (blocks 1550000–1551000 × 69 decks, both arms, inner3, p100; out
   `$L/inner3-paired-full`), then `check-inner3-paired.py $E/inner3_paired_full` (→ `$L/inner3-paired-full.check.txt`; DONE
   `$L/inner3-paired-full.DONE`, failure `$L/inner3-paired-full.STOPPED`), then `recover-inner3-later.py` over both inner3 held-out
   runs (out `$L/inner3-heldout-recover`, DONE `$L/inner3-heldout-recover.DONE`). ETA paired ~23:30 UTC.
   Next: archive (`batch.out`, meta, manifest, `batch.err.gz`, wins tarball into `$E/inner3_paired_full`), doc, push; record the replay.
   (Done: inner3 pooled screen = split-lists, `b1db36459`; worse-deck re-measure: fresh blocks all ≤ 0, CPU +6.6% same-batch.)
2. **Lane: rest of the lsplit d8/b0 replay.** `recover-lsplit-later.py rest` (2 workers), pid `$L/lsplit-recover-rest.pid`, output
   `$L/lsplit-p100-pooled-recover-rest`. Queued behind the two block recoveries (the lane is full: each holds 2 slots for its last game). Seven games: Hinata 1541439/1545657, Gods 1544095/1545377/1545677, EDF 1545011, AA 1544185.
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
