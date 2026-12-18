# Mana prototype A: running-work checkpoint (December 18, 21:25 UTC)

Owner: the mana-redesign Claude session. Evidence worktree `.claude/worktrees/mana-proto-a` (branch `wip/mana-proto-a-20261210`).
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a` (`$L`). Evidence dir
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete` (`$E`). Results so far are in
`mana-proto-a-integration-rethink-2026-12-16.md` (sections from "Pooled screen of the split-lists candidate" on, incl. the USER
rulings of 18 Dec on the rollout split and the two-way design).

## Running
USER ruling 18 Dec: split the rollouts (`MTG_AUG_SPLIT_PLAYOUT=1`); the candidate is inner3 with both split components on.
1. **Big slot: full-suite paired blocks (P off)**, 15,812/27,600 jobs at 21:20 UTC, heavy decks first (chain `$L/inner3-paired-chain.sh`, pid `$L/inner3-paired-chain.pid`). Out
   `$L/inner3-paired-full`; check `$L/inner3-paired-full.check.txt`; DONE `$L/inner3-paired-full.DONE` (STOPPED on failure). Its d8/b0
   replay is cancelled (placeholder dir `$L/inner3-heldout-recover`, so the chain's last step refuses and writes a nonzero DONE).
   Next: archive into `$E/inner3_paired_full` (batch.out, meta, manifest, batch.err.gz, wins tarball), doc, push.
2. **Then big slot: `$L/big-chain-1218.sh`** (pid `$L/big-chain-1218.pid`; waits for chain 1; final marker `$L/big-chain-1218.DONE`):
   a. build inner4 = `a06ccf523` (PCT=0 allowed) in `.claude/worktrees/mana-proto-a-allowance-inner` → `$L/inner/mtg.inner4`
      (`inner4-build.DONE` / `.STOPPED`, log `inner4-build.log`);
   b. identity arm `run-pct0-arm.py identity` (PCT=0, P on, block 1542000; must equal the original digest for digest) → `$L/pct0-identity`,
      DONE `$L/pct0-identity.DONE`;
   c. rollouts-split screen S `run-psplit-pooled.py` (inner3, p100, P on; 7 blocks + 1542000 original arm) → `$L/psplit-p100-pooled`,
      DONE `$L/psplit-p100-pooled.DONE`, ~9 h;
   d. reverse arm R: DEFERRED (USER: "I would only run step 4 if 3 shows a problem"; "only averages should count here. Unrecoverable
      games are a problem that doesn't care about rollouts and a bug to fix" -> trigger = pooled per-deck averages only). The placeholder `$L/pct0-reverse/DEFERRED.txt`
      makes the chain's step refuse (nonzero `pct0-reverse.DONE`). If S shows a problem: remove the placeholder, run
      `run-pct0-arm.py reverse` (PCT=0, P off; 6 blocks; ~7 h).
   Next for each: write the checkers (identity: digest equality vs `../bp-wave-balanced-positive-fresh1542000-complete` old and S's old arm;
   S and R: per-block nets vs each block's original arm; 2x2: S−O vs RS−R per deck), archive, doc, push; d8/b0-recover S's later games.
3. **Lane: rest of the lsplit d8/b0 replay.** `recover-lsplit-later.py rest` (2 workers), pid `$L/lsplit-recover-rest.pid`, output
   `$L/lsplit-p100-pooled-recover-rest`. Queued behind the two block recoveries (the lane is full: each holds 2 slots for its last game). Seven games: Hinata 1541439/1545657, Gods 1544095/1545377/1545677, EDF 1545011, AA 1544185.
   The first replay (`$L/lsplit-p100-pooled-recover`, exit 137) recovered all 14 it finished.
4. **Lane: m2 block recoveries.** `$L/block1544000-recover.pid` (AA 1544185 pending; 9/10 recovered) and `$L/block1545000-recover.pid`
   (EDF 1545011 pending; AA 1545067 recovered at T5). Outputs `$L/allowance-p50-block<N>-recover`.

## Then
- Archive the recoveries into `$E`, regenerate `$E/SHA256SUMS` over `git ls-files`, update the doc, push (`git add -f`).
- d8/b0 runs no rollouts (depth 8 spans the 8-turn game) and the allowance is inert at unlimited budget, so a d8/b0 replay does not
  depend on P or PCT: a game's d8/b0 result on inner3/inner4 holds for every arm. Replay only S's later games not already replayed.
- Current reading (to update with S): the inner3 pooled screen equals the split-lists screen (0 win-turn changes), so the inner-node
  gap was not the cause of the pooled losses. On four FRESH blocks the six previously worse decks are all <= 0 (Hinata −1, BloodSun
  −12, Snow 0, FiveColour 0, Gods −28, JumboCactuar −4); pooled over 8 blocks Hinata +6, Snow +2, FiveColour +1 remain. Same-batch
  cost on those decks: units +4.5%, CPU +6.6% (the cross-batch +21% was wrong). The "moves a loss" reading is weaker than it looked;
  the Dec 22 recommendation waits on the P-off full-suite blocks (suite-wide same-batch CPU, unbiased nets) and on S.
- Dec 22 recommendation: doc + report; include the extra-search site list of the recommended option.
- p100 vs p50: the USER's "rather cost CPU than quality" points to p100; drop it as a question if the suite same-batch CPU stays near
  single digits.
- Session close: `python3 scripts/check_references_safe.py`; CronDelete the session status timer.
