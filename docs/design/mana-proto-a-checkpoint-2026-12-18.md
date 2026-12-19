# Mana prototype A: running-work checkpoint (December 19, 01:45 UTC)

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
1. **Big slot: rollouts-split screen S on inner5** (`$L/big-chain-1219.sh`, pid `$L/big-chain-1219.pid`; launched 01:28 UTC, ~9 h):
   `run-psplit-pooled.py` → `$L/psplit-p100-pooled`, DONE `$L/psplit-p100-pooled.DONE`, chain marker `$L/big-chain-1219.DONE`.
   Check: `python3 check-psplit-pooled.py` from `$E` (writes `$E/psplit_p100_pooled/`; reference loading tested; the main path is
   untested until the run ends). The identity arm on inner5 already finished EXACT (69,000/69,000, units identical;
   `$E/identity_pct0_inner5`). R (reverse arm) stays DEFERRED (USER: "I would only run step 4 if 3 shows a problem"; "only averages
   should count here. Unrecoverable games are a problem that doesn't care about rollouts and a bug to fix"); if S's pooled per-deck
   averages show a problem: remove the placeholder `$L/pct0-reverse`, run `run-pct0-arm.py reverse` (inner5; PCT=0, P off; ~7 h).
1b. **Priced-allowance tests (my probes, ~4 cores)**: the lever `MTG_AUG_ALLOWANCE_PRICED_NS` (patch
   `$L/wallunits-repro/apply-augprice.py`, APPLIED UNCOMMITTED in the inner worktree's src; binary `$L/inner/mtg.augprice.dirty`).
   ON at 28300 on the three outliers (`$L/augprice-test/on_*.out`; compare win turn with the original and wall with A: Dragonstorm
   1550838 orig T8 12 s / A 909 s; EDF 1551110 orig T4 7 s / A 498 s; AA 1551042 orig T6 26 s / A 2,126 s) and an OFF identity
   check vs inner5 on three quick jobs (`$L/augprice-test/off_inner5.out` vs `off_augprice.out`, must be equal). Pids in
   `$L/augprice-test/pids`. Next: if OFF is identical and ON bounds the wall, commit the lever on the inner branch, and screen it
   (A arms of held-out blocks, both split components on, PRICED_NS on) against S once S is done.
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
  Dragonstorm context split: 34,472 delta walks, all billed, none refused; base SPS 60 K calls (19 Gcyc), A scopes 1.82 M (753 Gcyc).
- Dec 22 recommendation: doc + report, incl. the extra-search site list. Inputs: full-suite RS (no deck worse on fresh blocks; suite
  same-batch CPU +11.9%, units +7.65%; 2 A-only fd), S, the identity result, the wall/units defect and its fix.
- p100 vs p50: the USER's "rather cost CPU than quality" points to p100; the suite same-batch CPU is +11.9% (+9.7% without the seven
  wall/units outliers), so revisit after the wall/units fix.
- Session close: `python3 scripts/check_references_safe.py`; CronDelete the session status timer.
