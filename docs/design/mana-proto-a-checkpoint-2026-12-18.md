# Mana prototype A: running-work checkpoint (December 18, 21:10 UTC)

Owner: the mana-redesign Claude session. Evidence worktree `.claude/worktrees/mana-proto-a` (branch `wip/mana-proto-a-20261210`).
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a` (`$L`). Evidence dir
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete` (`$E`). Results so far are in
`mana-proto-a-integration-rethink-2026-12-16.md` (sections "Pooled screen of the split-lists candidate" and "Inner-node pass").

## Running
USER ruling 18 Dec: split the rollouts (`MTG_AUG_SPLIT_PLAYOUT=1`); the candidate is inner3 with both split components on.
1. **Big slot: full-suite paired blocks (P off)** (chain `$L/inner3-paired-chain.sh`, pid `$L/inner3-paired-chain.pid`). Out
   `$L/inner3-paired-full`; check `$L/inner3-paired-full.check.txt`; DONE `$L/inner3-paired-full.DONE` (STOPPED on failure). Its d8/b0
   replay is cancelled (placeholder dir `$L/inner3-heldout-recover`, so the chain's last step refuses and writes a nonzero DONE).
   Next: archive into `$E/inner3_paired_full` (batch.out, meta, manifest, batch.err.gz, wins tarball), doc, push.
2. **Then big slot: rollouts-split screen (P on)** (chain `$L/psplit-chain.sh`, pid `$L/psplit-chain.pid`, waits for chain 1).
   `run-psplit-pooled.py` → `$L/psplit-p100-pooled`, DONE `$L/psplit-p100-pooled.DONE`. ~9 h. Next: write its checker (per-block
   nets against each block's original arm: 1541000 published, 1542000 same batch (also check = archived 1542000 old), 1543000 slim
   block, 1544000/1545000 `block<N>_allowance_p50`, 1550000/1551000 `inner3_paired_full`; 34 gains on 1542000; A-only fd; units;
   same-batch CPU on 1542000; compare with P off), archive, doc, push; d8/b0-recover its later games (≤6 workers, big slot).
3. **Lane: rest of the lsplit d8/b0 replay.** `recover-lsplit-later.py rest` (2 workers), pid `$L/lsplit-recover-rest.pid`, output
   `$L/lsplit-p100-pooled-recover-rest`. Queued behind the two block recoveries (the lane is full: each holds 2 slots for its last game). Seven games: Hinata 1541439/1545657, Gods 1544095/1545377/1545677, EDF 1545011, AA 1544185.
   The first replay (`$L/lsplit-p100-pooled-recover`, exit 137) recovered all 14 it finished.
4. **Lane: m2 block recoveries.** `$L/block1544000-recover.pid` (AA 1544185 pending; 9/10 recovered) and `$L/block1545000-recover.pid`
   (EDF 1545011 pending; AA 1545067 recovered at T5). Outputs `$L/allowance-p50-block<N>-recover`.

## Then
- Archive the recoveries into `$E`, regenerate `$E/SHA256SUMS` over `git ls-files`, update the doc, push (`git add -f`).
- Write the December 22 convergence recommendation. Current reading: fixing leaks by construction made the base budget honest
  (−0.35%) but moved the worse-deck set (Hinata +7, BloodSun +2, Snow +2, FiveColour +1 pooled), costs ~+10% units / ~+21% CPU at
  p100, and a 23-channel output frame caught nothing; that is the "moves a loss" rethink trigger unless the inner3 screen says otherwise.
- Question 1 answered (split rollouts). p100 vs p50: the USER's "rather cost CPU than quality" points to p100; drop it as a question if the same-batch CPU stays near single digits.
- Session close: `python3 scripts/check_references_safe.py`; CronDelete the session status timer.
