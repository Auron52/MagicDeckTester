# Donate K17 mulligan generation: PAUSED 2026-12-22 01:00 UTC (resume later)

Paused at the USER's request ("Let's stop the Donate generation for now and set it aside for resuming
later") so the box is free for a new deck in a Codex agent. Nothing was lost: the generation journals every
committed cell, so re-running the identical command resumes it.

## State at the pause

- Worktree: `.claude/worktrees/donate-k17-20261219-claude`, branch `wip/donate-k17-20261219-claude`
  (pushed as `wip/donate-k17-paused-20261222`), HEAD `e19a4bfae` = shared `c38d98e1f` + the Donate
  commits. `HEAD:src` = `0538c761155cd03f74441ed5135b96b969dc4383`, identical to the landed shared src.
  **Do not prune or rebase this worktree** while the journal is pending (a src change makes it
  unresumable: the play digest is checked in-engine).
- Recipe `fast` (R=30, K=17, depth 1, budget 1 ms, max_mull 6), started 2026-12-20T19:02:35Z, ran ~30 h.
- Progress: discovery done; the size-7 floor done; the 140,660 fused sub-table batches done;
  the adaptive sub-refine converged after 11 waves (84,385 / 80,584 / 69,424 / 63,064 / 5,835 / 939 / 217 / 53 / 10 / 2 / 1);
  final size-7 refine at **81.3% frozen (232,419 / 285,702 cells)**, freezing ~5-8k cells/h.
  Estimated remaining: ~7-14 h of refine, then ~1-2 h of validation (keep A/B, confounded bottoming A/B,
  visibility regression).
- Journal (gitignored, host drive): `decks/Donate/Donate.keepmodel.exhaustive.raw.json.journal` (77 MB,
  K=17 R=30 commit e19a4bfae), rolling `.bak1`/`.bak2` beside it. Extra copy on the build volume:
  `build/scratch/claude-donate-k17/journal-aside-paused-20261222/`.

## Resume

1. `head -c 1200` the journal and confirm R=30 / K=17 / depth 1 / budget_ms 1 (recipe `fast`), and that
   `git rev-parse HEAD:src` is still `0538c761...`. Copy the journal aside again.
2. Run alone on the box, from the worktree:
   ```
   flock /workspaces/MagicDeckTester/build/heavy.lock env MTG_RSS_CAP_GB=17 \
     MTG_HEURISTIC_DEFAULTS_FILE=$PWD/src/ai/data/heuristic_defaults.env \
     bash scripts/mullgen.sh run decks/Donate fast
   ```
   (`build/scratch/claude-donate-k17/run.sh` wraps exactly this and writes a DONE marker.) Arm a `kill -0`
   waiter and the 2-hourly status timer.
3. On VALIDATION PASSED: land the keep table (`Donate.keepmodel.exhaustive.profile.json.gz` +
   `.raw.json.gz`) from a SEPARATE landing worktree via the push queue, expanding Donate's overnight rows
   first (regression-testing skill, "Sizing a deck's overnight rows").

## Queued behind it (USER rulings)

- **Value leaf, automatically after the mulligan profile is adopted** (USER 2026-12-21: "we should probably
  queue it automatically after the adoption of the mulligan profile since usage is getting tight a few
  hours before the reset"). The chain that did this was `build/scratch/claude-donate-vl/chain.sh`
  (waits for mullgen DONE, requires VALIDATION PASSED + keep table, then
  `flock heavy.lock valueleaf.sh run decks/Donate` in the same frozen worktree). It was stopped with the pause;
  relaunch it alongside the resume.
- **`MTG_ENUM_CHARGE` budget sweep** (USER 2026-12-21: "those numbers are too costly, I would test it using
  more budget if it is that much faster"). Ready to run, never started: `build/scratch/claude-enumcharge/run.sh`
  (Triple Triad d5, 128 games, seed 2216001; arms off@b20, on@b20, on@b50, on@b80; landed engine copy
  `build/scratch/claude-enumcharge/mtg`). ~1.5 h, needs the box alone (wall clock is the measurement);
  run it under `flock build/heavy.lock`. Report avg win turn + wall per arm to the USER. The earlier
  64-game A/B at b20: on 5.3750 / 299 s vs off 5.2344 / 793 s.
