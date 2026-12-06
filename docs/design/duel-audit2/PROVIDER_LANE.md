# Provider-lane overrides to WP_BRIEF.md (parent session 9343bb0f, 2026-12-06)

- Base your worktree on origin/wip/duel-wp11 (WP11 landed: DuelBase + per-deck duel classes in src/ai/duel/, opponent
  profile flags has_sweepers / exile_removal / small_creatures / relies_on_art_ench from the decklist (Q1 default (a));
  tip 4e826eb8f), NOT origin/wip/duel-audit2:
    git -C /workspaces/MagicDeckTester worktree add -b wip/duel-<name> .claude/worktrees/duel-<name> origin/wip/duel-wp11
  (slow on this mount: run_in_background and wait).
- Read the plan from that branch's docs/design/duel-audit-round2.md (section 1 rulings, your WP rows, the R2 rows, section 6
  questions with defaults) and logs/duel/audit2/RULINGS.md. Work proceeds on the section-6 DEFAULTS; say which you used.
- Build: prefer a full-core build under BOX.lock when it is free
  (`flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock env -C <worktree> ./build.sh release -- --target mtg mtg-test`);
  a fresh-worktree lane build on 2 slots takes ~3 h. Several agents share the box; flock queues you, that is expected.
- Goldfish/control byte-identity: model on build/scratch/duel/wp1/ident_box.sh. Duel-class (provider) changes must leave
  goldfish byte-identical (the goldfish providers are untouched).
- A/B OLD arm: wip/duel-wp11 plays duels byte-identically to base8, so REUSE base8's results as the old arm:
  build/scratch/duel/base8/ (manifest.json, cards.json, per-job game logs). Build a NEW-arm manifest with only the jobs of
  your affected opponents (same job names / seeds as base8; e.g. all 90-150 base8 pairs of each affected deck), run only the
  new binary under BOX.lock with the resume-loop pattern (model: build/scratch/duel/wp1/ab_loop.sh), scratch
  build/scratch/duel/<name>/. Pair with build/scratch/duel/wp1/pair_se.py (adapt paths). The [duel] cpu fields are per-duel.
- Other agents work in parallel (WP2 duel-wp2, WP3 duel-wp3, FoV duel-fov, and the other provider-lane agents). Touch only
  your own deck files under src/ai/duel/ plus what your WP rows list. If you must touch a shared file (DuelBase.h,
  DuelProviders.cpp, TurnSolver.cpp), keep the change minimal and name it in the report (rebase coordination).
- Push only your wip/duel-<name> branch. Never the shared branch.
