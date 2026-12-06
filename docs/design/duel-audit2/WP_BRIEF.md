# Duel fix work package brief (parent session 9343bb0f, 2026-12-06)

You implement ONE work package (WP) from docs/design/duel-audit-round2.md section 5 (branch wip/duel-audit2,
commit decb5b704). Read in that doc: section 1 (USER rulings, verbatim -- they bind you), your WP row, the R2 rows it
covers (section 2), and the general fix it belongs to (section 4). Read .claude/skills/mtg-rules.md before touching
rules logic, and .claude/skills/coding-conventions.md before adding any MTG_* flag. Read CLAUDE.md's rules on
no-greedy-in-search-window, "do nothing" always an option, budget completeness, and box use.

Setup: create your own worktree from origin/wip/duel-audit2:
  git -C /workspaces/MagicDeckTester worktree add -b wip/duel-<wp> .claude/worktrees/duel-<wp> origin/wip/duel-audit2
(it is slow on this mount; run it in the background and wait on it). Never touch other worktrees.

Build: `scripts/box_lane.sh --slots 2 -- env -C <your worktree> ./build.sh release -- --target mtg` (and mtg-test for units).
Never more than 2 slots; never a full-core build outside BOX.lock.

Tests, in order:
1. Unit tests per card/mechanism (test/unit/test_duel.cpp or test/unit/test_duel_<topic>.cpp).
2. Goldfish byte-identity where goldfish play must not move. Copy the method from
   /workspaces/MagicDeckTester/build/scratch/duel/s14/ident.sh (agent 15's identity check: goldfish + control job
   set, old vs new binary, digests compared). If goldfish play DOES move on purpose, say so and why; do not accept GT.
3. A paired duel A/B on the affected matchups only (exp7 manifest shape: build/scratch/duel/exp7/manifest.json, TS
   arm; old binary = frozen build of wip/duel-audit2, new = yours; arms differ ONLY in the binary). Size it to the
   effect (e.g. 30-60 pairs per affected deck). Run it as ONE pooled batch under
   `MTG_RSS_CAP_GB=34 flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock` with --threads $(nproc),
   following build/scratch/duel/bud1_loop.sh (resume loop, DONE/STOPPED markers), scratch under
   build/scratch/duel/<wp>/. flock queues behind any other big run; that is expected. Wait on it with a
   run_in_background waiter on the DONE/STOPPED marker (never pgrep -f, never polling turns).
   Report per-deck EE win-rate paired deltas with se and sign counts.
   NOTE: the [duel] a_cpu_ms/b_cpu_ms fields may be cumulative per worker (being checked); do not use them for cost.

Commit on your branch with messages ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>", push
`git -C <worktree> push -u origin wip/duel-<wp>`. Never push any other branch; never the shared branch.
Update docs/design/duel-audit-round2.md: mark your R2 rows DONE with commit hash and the A/B result.

Process rules: keep tool output small; never `cd X && ...` (use absolute paths, git -C, env -C); no rm on variable
paths; no pgrep -f / pkill -f; no timeouts; never edit a running shell script. Never block on a question: surface it
in your report, take the documented default, keep going. If your context passes ~250K tokens: finish the step,
commit WIP, write logs/duel/duel-<wp>-handoff.md in your worktree (done with hashes; remaining in order; USER rulings
verbatim; running jobs with PIDs/markers; measurements), stop with a short report. Never exceed 400K.
Final report to the parent <= 15 lines: what changed, tests (units, identity, A/B per-deck deltas), commits, open
questions.
