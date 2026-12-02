# ctrl-block-fix handoff 2 (2026-12-02 ~14:40 UTC; coordinator asked for handoff at ~250K)

Worktree `.claude/worktrees/ctrl-block-fix`, branch `wip/ctrl-block-fix`. Scratch `build/scratch/control-mode/blockfix/`
(paths below relative to it unless absolute).

## Done (commits; LANDED: feature/control-mode fast-forwarded ce6c585c7 -> 20f38eec3, also on wip/ctrl-block-fix)
* e7ce54f6c, 1bd045350: launch blockers + Policy::None keeps the never-blocks prunes (handoff 1).
* **8c8587650**: the no-possible-blocker fold. `CtrlBlockerPossible` (SpellEffects.h) = blocking policy AND
  `ctrlblock::BlockerPossibleThisTurn` (Blocking.cpp): false only when the defender controls nothing but goldfish spawns and
  lands, no exiled card is linked to return to it (exile-until-leaves owned by defender, or any linked exile), and
  `GameState::deck_may_gift_creature` is clear (StampDeckTraits, main + sideboard, Garth holds open, default true:
  taps_spawn_opp_token, etb_opp_creates_tokens, cumulative_upkeep_opp_token, ltb_exiled_owner_illusion_token,
  pharika_exile_cost). Used at all four sites the evasion commit tied to ctrl_block: Rogue's Passage prune (battlefield +
  same-plan), Merfolk Sovereign same-plan fold, Wolf Run fold (`WolfRunPowerUnread`), `GrantTempEvasion`. ON, no lever.
  Injected bodies enter only at round start (ctrlinject::OnRoundStart); at=combat effects only remove goldfisher perms.
* **20f38eec3**: design doc 5.6.1 bullets 3 (1bd045350), 4 (the fold), and the measured blocking-pass cost.

## Validation
* Units 4404/4404 (`units5.out`, on 8c8587650's build). Smoke MTG_PGO=0 on 1bd045350 (`smoke2.out`) and on 8c8587650
  (`smoke3.out`): 255/255 PASS, configs changed 0, play-changed 0 (searched and d0). `check_gt_logs.py`: consistent 1483,
  stale 0 (both times). No rebase was needed (origin/feature/control-mode was still ce6c585c7).
* **CI: run 46904361598** (feature/control-mode, 20f38eec3), queued at 14:35 UTC. Background follower:
  `ci_follow.sh 20f38eec3... feature/control-mode` (output was to `ci_20f38eec.log`, file not yet created when I stopped;
  check `gh run view 46904361598`). Not waited on.

## Measurements (all on the cost batch's cells: 10 random EE games x gauntlet seeds 2 (gi 0,1) x 65 decks, full + without,
cap none; 4,597 cells per arm; 24 threads; analysis files `prune/analysis.txt`, `cost_analysis.txt`, `cost_analysis_c2.txt`)
* **Arm (a) (rule + hold-back), prune binary, box alone (`prune/newa`): 7.27 core-h cpu** (8.12 core-h of per-game wall),
  batch wall 24:59, peak RSS 27.0 GB. Per game mean 6.36 s, p50 0.76, p90 8.1, max 811 s. Before (e7ce54f6c, pooled with C,
  contention inflates it): 10.11 core-h cpu. Digests identical 4,575 / 4,597 jobs (every non-Merfolk deck identical).
* Merfolk Turns (a) cells alone, old (newbin2) vs new (prunebin) binary: cpu 2.49 -> 1.64 core-h; gi0 mean 225 -> 148 s/cell,
  gi1 6.2 -> 5.6 s; batch wall 11:27 -> 10:06; peak RSS 25.1 -> 24.4 GB.
* Kill rounds (a) old -> new: 4,592 / 4,597 same; 5 differ, all merfolkturns gi0 (5aa0ff9555, 72fc71b872, dd48399415: 5 -> 7;
  eecc189908, eff12a2a38: 9 -> 8). ROOT CAUSE = budget: at budget 80 and 320 both binaries play byte-identical games
  (5aa0ff9555 kill 5, digest e5c450933df743b5; eff12a2a38 kill 8, digest aa9755a03053e891; `prune/rc_old`, `prune/rc_new`).
* **Arm (c) (ctrl_block none), 1bd045350 (`crun`): 5.56 core-h cpu** (was 8.37 before 1bd045350). 4 merfolk gi0 cells kill
  9 -> 8 (the wasted budget). Prune does not affect (c) (CtrlBlockerPossible is false under Policy::None either way).
* Calibration vs the plan's v1-fitted model on the same cells (`calib_a2.py`, `calib2_a2.py`, `calib_c2.py`, `calib2_c2.py`):
  **(a) after prune: 2.23x equal-weight, 1.03x seed-reweighted** (was 3.10 / 1.26); **(c): 1.71x / 0.83x** (was 2.57 / 1.01).
  Merfolk Turns alone is still 35x its model in (a) (bodies keep "can't be blocked" live from their round on, correctly).
* Defer factor (`defer_sim.py`): (a) all passes 0.924 of cells, 0.991 of cpu; (c) 0.915 / 0.985. --defer barely cuts cpu.
* cpu jsons for re-use: `cost/cpu_a2.json` (prune binary, arm a), `cost/cpu_c2.json` (arm c); ingest dirs `prune/newa/split_a`
  (meta + un-prefixed wins/batch.out, usable as `plan --cost-from`), `crun/split_c` (ingested into `cost/meas_c2`).
* Provisional, NOT the re-plan (plan x factor x defer): (a) 200x20 full+without 505.9 -> ~516 central (1.03x), ~1,117 upper
  (2.23x); (c) ee50x20 66.6 -> ~54 / ~112; (b) attack-all unmeasured (a-like); (d) unmeasured (c-like: 145.7 -> ~119 / ~245).

## Remaining, in order (for the fresh agent)
1. Check CI run 46904361598 (Windows/Linux); on red, fix first.
2. Task 5: re-plan the v2 package with the measured per-cell cost above using `scripts/control_replay.py plan` (optionally
   `--cost-from build/scratch/control-mode/blockfix/prune/newa/split_a` for arm (a)) and `se-cost`; base = v2-prep.md 5.5 /
   v2-screen.md 6 four-arm package (784.8 planned, ~925 central before the prune). Write a dated update at the top of
   `logs/control-mode/v2-prep.md`. Do NOT launch the v2 replay (parent does it). Note the v2 binary must be re-frozen
   (src changed: 20f38eec3).

## USER rulings (verbatim)
- "Right, it makes sense then to prioritize both blocking and re-ranking, because Wave is the best control card we have in this mode."
- "Why is blocking so expensive? We should be able to help it with heuristics I assume."
- "At least as long as you don't think you will run out of work to do." (continue autonomously overnight)

## Running jobs
* CI follower only (background, harmless). No batches running; BOX.lock free.

## Open questions (none blocking)
* None new. Prior defaults stand (design 5.6.1 "Defaults taken").
