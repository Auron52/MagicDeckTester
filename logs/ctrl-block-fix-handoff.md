# ctrl-block-fix handoff (2026-12-02 ~13:05 UTC; context limit reached)

Worktree `.claude/worktrees/ctrl-block-fix`, branch `wip/ctrl-block-fix` (from feature/control-mode ce6c585c7).
Scratch: `build/scratch/control-mode/blockfix/` (all paths below relative to it unless absolute).
NEVER push phase-1-2-deck-analyzer or feature/control-mode; the coordinator lands this branch.

## Done (commits)
* **e7ce54f6c** -- both launch blockers fixed.
  1. Segfault (angels s8100007 gi6; ALSO crashes on the tip 3997c6fb2, gdb: `tip_crash/gdb.out`). Root cause:
     `FbHoldBankedThisCombat -> FbProbeCombat -> ResolveCombatDamage` kills attackers/blockers on a copy, then
     `FbNextTurnLethal` swings the SAME (stale) attacker indices -> reads past the battlefield. Fix:
     `RefindAttackersAfterCombat` (Combat.cpp/.h) after the damage; index contract written on ResolveCombatDamage.
     Audit: executor (GameEngine::CombatPhase) and rollout (SimulateOneCombatAfterTitan) never reuse atk_idx after
     ResolveCombatDamage; inside it every positional hook after the block step re-finds by identity.
  2. Blow-up (creature_giving gi4 >18 min): the REAL game enumerated every declaration at every combat (old odometer
     walked non-canonical assignments too). Now enumerates only for a `block:R:i` round or a job with
     `"ctrl_block_enum": true` (control_block_sweep.py sets it; BatchRunner parses; `ctrlinject::SetBlockEnumerate`).
     Unpinned block lines log count=total=-1. RulePlan declarations unchanged (verbatim old rule kept as unit-test
     reference, 3000 random boards, equal), memoised per pair. EnumerateDeclarations rewritten: canonical generation,
     exact blocker AND attacker folds, fewest-blockers-first, count limit 1M + node limit 4M, `"capped"` on the line;
     `MatchDeclaration` matches the rule's plan through the folds. Pin indices refer to the folded list.
* **1bd045350** -- `CtrlDefenderBlocks(state)` (SpellEffects.h): the evasion change's "never blocks" prunes
  (Rogue's Passage / Merfolk Sovereign / Wolf Run fold) and GrantTempEvasion were gated on ctrl_block != 0, i.e. also
  on Policy::None (arm (c)), where the premise holds. Now gated on a blocking policy. Goldfish identical by construction.
* Design doc `docs/design/control-scoring-mode.md` 5.6.1: status bullet for the two fixes (does NOT yet mention
  1bd045350 or the cost findings -- add).

## Validation so far
* Units: 4403/4403 on 1bd045350 (`units4.out`).
* Smoke MTG_PGO=0 on **e7ce54f6c**: 255/255 PASS, configs changed 0, play-changed 0 (searched and d0), batch 14m33s
  (`smoke.out`); `check_gt_logs.py`: consistent 1483, stale 0.
* Repros (new binary): angels gi6 plays to the end (unwon, 4.7 s); creature_giving gi4 wins T6 in 9.7 s; with
  ctrl_block_enum on: identical digests (enumeration is pure), cg round 5 enumeration capped at 188,972 (node limit).

## Running jobs (yours to wait on; both are agent experiments, killable)
* **C rerun** (arm (c) cells re-measured on 1bd045350): pid of flock 152519, binary `newbin2/mtg`, dir `crun/`,
  DONE marker `crun/DONE`. 4597 jobs; was ~1221 done at 13:05.
* **smoke2** on 1bd045350 queued behind it on BOX.lock: `smoke2.sh`, output `smoke2.out`, marker `SMOKE2_DONE`.
  Needs: 0 play-changed, then `python3 test/check_gt_logs.py` in the worktree.
* `memguard.sh` was armed on 152519 (it would kill only the flock, harmless).

## Measurements (step 3) -- cost batch `costrun/` (e7ce54f6c binary `newbin/mtg`, 24 thr, 11:26-12:20 UTC)
10 random EE games (`cost/games.json`) x gauntlet seeds 2 (gi 0,1) x 65 decks, full + without, cap none:
arm (a) rule+hold 4597 cells vs the SAME cells with ctrl_block none (C, before 1bd045350). `cost_analysis.txt`.
* per-game wall: (a) mean 8.87 s, p50 0.75, p90 9.6, p99 180, max 1302 s (93 > 60 s, 45 > 180 s);
  none mean 7.51 s, p50 0.53, p90 8.5, p99 155, max 880 s. Paired wall (a)/none 1.18; cpu 10.11 vs 8.37 core-h.
  Kill round same 3983, later with blocking 591, earlier 23.
* The tail is deck-intrinsic seed gi0 (merfolkturns gi0 cells avg 353 s (a) / 235 s (c); hinata gi0 141 s both;
  snow gi1 ~70 s both); gi1 merfolkturns 7 s. Profile of a 79 s merfolkturns (a) game: blocking code ~1% of cpu;
  the cost is more search units (Passage/Sovereign activations live under blocking). Largest (a)/none per-deck wall
  ratios: pirates 9.2x, kithkin 4.9x, goblins 4.2x, soldiers 3.3x, elementals 3.2x (small absolute times).
* Memory: the pooled batch reached 30 GB RSS while 24 merfolkturns (a) gi0 games ran together.

## Step 4 (real v2 cost) -- partial; finish after the C rerun
* Defer simulation (`defer_sim.py`, replays the driver's enumerate_cells(defer=True) pass by pass on the measured
  cells, `cost/meas_a`): arm (a) full+without: pass 1 0.627 of cells / 0.810 of cpu, pass 2 0.242 / 0.179,
  pass 3 0.055 / 0.003; ALL 0.924 of cells, **0.992 of cpu** (implied cells are the cheap, early-kill ones).
  Full-only (a): 0.926 cells / 0.992 cpu. Arm (c) (old binary) 0.915 / 0.989. So --defer barely cuts CPU.
* Calibration vs the plan's v1-fitted model on the same cells (`calib.py`, `calib2.py`, `cost/plan_sub_*.txt`):
  (a) 3.10x equal-weight (gi0 outliers count half), 1.26x if each parity's lighter seed is typical (seed-reweighted);
  (c, pre-fix) 2.57x / 1.01x. The 10-seed v2-screen val batch (frozen pre-evasion binary, arm a) gave 0.78x.
* Provisional expected cost (plan x factor x 0.99 defer): (a) 200x20 full+without 505.9 -> **~632 core-h central
  (1.26x), up to ~1,556 (3.10x)**; (b) ee50x20 full 66.6 -> ~83 (up to ~216); (c) 66.6 -> ~66 (up to ~171, re-measure
  with crun); (d) 145.7 -> ~144 (no measurement; c-like factor, up to ~375). Package central ~925 core-h (~38.5 h at
  24 thr), upper ~2,320 (~97 h). Pass structure: pool the arms per pass; pass 1 = the plan's pass-1 cells
  (a: 256,545 cells, 229.9 model-core-h -> ~290 central), pass 2 ~310k cells, pass 3 ~70k, ~0 cpu after pass 2.
  The 2-seed sample cannot narrow the range; re-plan with `--cost-from a_pass1` after the real pass 1.

## Remaining, in order
1. Wait for `crun/DONE`; run `python3 analyse_cost.py` variant for C only (or adapt: compare crun C vs costrun A per
   game); ingest `crun` split into `cost/meas_c2` and rerun `defer_sim.py ... --block none` and `calib.py` for (c).
2. Wait for `SMOKE2_DONE` (expect 0 play-changed); `check_gt_logs.py`.
3. Update the design-doc status bullet (1bd045350; cost findings incl. the merfolkturns tail and memory), commit,
   `git -C <wt> push origin wip/ctrl-block-fix` (already pushed once at handoff time).
4. Final report to the coordinator with the step-4 numbers above (updated for (c)).

## Open questions / notes for the USER (none blocking)
* The tip's evasion change lifted Merfolk Turns' prunes under blocking: merfolkturns gi0 cells run 6-22 min each in
  arm (a); this is the main heavy tail and memory driver of a blocking pass. A sound narrower gate (prune when the
  defender controls no creature that could block this turn) would cut part of it; not built.
