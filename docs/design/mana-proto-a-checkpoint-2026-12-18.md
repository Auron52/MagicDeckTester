# Mana prototype A: running-work checkpoint (December 19, 00:40 UTC)

Owner: the mana-redesign Claude session. Evidence worktree `.claude/worktrees/mana-proto-a` (branch `wip/mana-proto-a-20261210`).
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a` (`$L`). Evidence dir
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete` (`$E`). Results so far are in
`mana-proto-a-integration-rethink-2026-12-16.md` (sections from "Pooled screen of the split-lists candidate" on, incl. the USER
rulings of 18 Dec on the rollout split and the two-way design, the full-suite paired blocks, the identity leak and its fix, and
the wall/units root cause).

Source: inner worktree `.claude/worktrees/mana-proto-a-allowance-inner` (branch `wip/mana-proto-a-allowance-inner-20261218`) at
`623e2715c` (`HEAD:src 59c871ca4d2e`) = inner4 (`a06ccf523`, PCT=0 allowed) + the native-tail key fix. Binary `$L/inner/mtg.inner5`
(sha `ed9946de…`, `mtg.inner5.SRC_TREE`). Its `build/Release` holds that binary; `$L/inner/mtg.spsctx` is a print-only diagnostic
build (`MTG_AUG_SPS_CTX`, patch `$L/wallunits-repro/spsctx.patch`), never for measurement.

## Running
USER ruling 18 Dec: split the rollouts (`MTG_AUG_SPLIT_PLAYOUT=1`); the candidate is both split components on, p100.
1. **Big slot: `$L/big-chain-1219.sh`** (pid `$L/big-chain-1219.pid`; final marker `$L/big-chain-1219.DONE`):
   a. identity arm on inner5: `PCT0_TAG=-inner5 run-pct0-arm.py identity` → `$L/pct0-identity-inner5`, DONE
      `$L/pct0-identity-inner5.DONE` (~1 h from 00:32). Check: `CHECK_OUT=$L/pct0-identity-inner5 python3 check-pct0-identity.py
      identity_pct0_inner5` (run from `$E`). Must be 69,000/69,000 identical; the inner4 run (`identity_pct0/`) had 6 AA differences,
      all traced to the native-tail key fold and fixed.
   b. rollouts-split screen S: `run-psplit-pooled.py` (inner5) → `$L/psplit-p100-pooled`, DONE `$L/psplit-p100-pooled.DONE`, ~9 h.
      Check: `python3 check-psplit-pooled.py` (writes `$E/psplit_p100_pooled/`). The aborted inner4 launch is
      `$L/psplit-p100-pooled.inner4-aborted`.
   c. reverse arm R: DEFERRED, not in the chain (USER: "I would only run step 4 if 3 shows a problem"; "only averages should count
      here. Unrecoverable games are a problem that doesn't care about rollouts and a bug to fix"). If S's pooled per-deck averages show
      a problem: remove the placeholder `$L/pct0-reverse`, run `PCT0_TAG= run-pct0-arm.py reverse` (inner5; PCT=0, P off; 6 blocks; ~7 h).
2. **Lane: rest of the lsplit d8/b0 replay.** `recover-lsplit-later.py rest` (2 workers), pid `$L/lsplit-recover-rest.pid`, output
   `$L/lsplit-p100-pooled-recover-rest`; binary = the `-leak` worktree's `build/Release/mtg` (sha `a898670a…`, intact). Queued behind
   the two block recoveries. Seven games: Hinata 1541439/1545657, Gods 1544095/1545377/1545677, EDF 1545011, AA 1544185.
3. **Lane: m2 block recoveries.** `$L/block1544000-recover.pid` (AA 1544185 pending; 9/10 recovered) and `$L/block1545000-recover.pid`
   (EDF 1545011 pending). Outputs `$L/allowance-p50-block<N>-recover`.

## Then
- After S: archive, doc, push; d8/b0-recover S's later games not already replayed (≤6 workers; d8/b0 runs no rollouts and the
  allowance is inert at unlimited budget, so it does not depend on P or PCT), plus the 16 P-off later games of 1550000/1551000.
- Two A-only forecast divergences from the full-suite blocks to diagnose: EldraziDisplacerFlicker 1550546, Snow 1551632.
- **Wall/units defect (A's real cost unbounded by the budget):** A's allowance subtrees re-enumerate at every node and enumeration
  charges no units (EDF 1551110: 2,558 units, 248 s; Dragonstorm 1550838 909 s vs 12 s; AA 1551042 2,126 s vs 26 s; same outcomes).
  Fix shape to build and measure: bill enumeration work inside A scopes to the allowance (a re-pricing, inert at unlimited budget).
  The Dragonstorm context split (`$L/wallunits-repro/ctx_trial_Dragonstorm_1550838.err`) was still running at 00:40.
- Dec 22 recommendation: doc + report, incl. the extra-search site list. Inputs: full-suite RS (no deck worse on fresh blocks; suite
  same-batch CPU +11.9%, units +7.65%; 2 A-only fd), S, the identity result, the wall/units defect and its fix.
- p100 vs p50: the USER's "rather cost CPU than quality" points to p100; the suite same-batch CPU is +11.9% (+9.7% without the seven
  wall/units outliers), so revisit after the wall/units fix.
- Session close: `python3 scripts/check_references_safe.py`; CronDelete the session status timer.
