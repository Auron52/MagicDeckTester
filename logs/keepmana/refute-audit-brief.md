# Soundness audit for `MTG_BOTTOM_TRIAL_REFUTE` -- can it be a sound fold? (brief)

USER (2026-12-04), verbatim, still binding: *"We should optimize for performance to get down the cost of Keep Mana
rather than just accepting it."* CLAUDE.md: a SOUND dominance / identity fold collapses freely (default ON); anything
lossy is a USER decision.

## Background
Read `docs/design/bottom-trial-horizon-crossdeck.md` section 6 and `docs/design/proven-no-win-finish.md` in the
keepmana-perf worktree (below). `MTG_BOTTOM_TRIAL_REFUTE` (commit 6a79c1a0e, default OFF) ends a clipped bottom trial
at the first decision whose budgeted search covered every turn through the trial's stop S with no win, no truncation
and no budget bind -- the budgeted twin of the existing proven-no-win finish. Measured: cost fixed on 11/12 shapes, 0
slower games, 0 of 2,870 strict-test trials went on to win. It is "lossy in principle" only because some
budget-shaped code paths may prune without recording a truncation or bind. The previous agent found the list in
`proven-no-win-finish.md` stale, re-checked part of it (twin reuse = truncation; tranche bound = bind; m2-fix and
greedy-walk exits go through `Exhausted()`/`Overrun()`), and left UNCHECKED: the quiet spent-budget reads
(`BudgetSpentQuiet` behind the provisional no-win; the `Spent()` memo near `TurnSolver.cpp` ~119255) and ~39
`Remaining()`-scaled gates.

## Task
1. Enumerate every budget-dependent read in the search (`Remaining()`, `Spent()`, `BudgetSpentQuiet`, `Exhausted()`,
   `Overrun()`, any unit/ms-scaled width or gate) reachable from a trial's line search. For EACH: can it drop a line
   (a candidate, a frame, a continuation, a leaf) WITHOUT the search recording a truncation or bind that the refute
   test reads? Classify: records / harmless (only orders, or prices work that is re-done) / SILENT PRUNE.
2. For each SILENT PRUNE: the minimal fix that makes it record (so the refute test does not fire), with no change to
   play when the lever is OFF (lever-off byte identity is the invariant; check it on a few rows). If recording would
   change play with the lever off, report it instead of fixing it.
3. Update `proven-no-win-finish.md`'s list to the current code; update the lever's code comment.
4. Unit case(s) for any fix; build `mtg-test` and run it; `test/scenarios.sh`; re-run the refute arm of the pooled A/B
   (`/workspaces/MagicDeckTester2/build/wt/keepmana-perf/scratch/hzx2/ab.json`, only the v2-fixed rows plus the off rows
   for identity) if any fix touched a path the trials use.
5. Verdict: is the lever now a SOUND fold (complete at every budget relative to what the search itself could have
   found)? If yes, say so plainly -- the parent will put the default to the USER together with v2. Do not flip it.

## Setup
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/.claude/worktrees/keepmana-perf` (nested by
  accident; leave it), branch `keepmana-perf`, LOCAL; NEVER push. Build with `MTG_BUILD_JOBS=2 ./build.sh`.
  Scratch: `/workspaces/MagicDeckTester2/build/wt/keepmana-perf/scratch/refaudit/`.
- `src/ai/TurnSolver.cpp` is ~120K lines: grep + line ranges ONLY, never read it whole. Use an Explore subagent for
  wide greps if that saves your context.
- Read `CLAUDE.md` (NO GREEDY; COMPLETENESS AT LARGE BUDGET; NO UNBUDGETED-ONLY CHANGES) and
  `.claude/skills/coding-conventions.md`.

## CPU: USER cap 6 threads for the whole session
You have **cores 3 and 5** (`taskset -c 3,5`, `--threads 2`). A sibling agent holds 0,1,2,4. `setsid nohup ... &` +
a DONE marker; wait with a `run_in_background` waiter on the marker ONLY. Never `pkill -f`; no `timeout`; no `cd` in
compound commands; no `rm -rf`.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/refaudit-handoff.md` in the keepmana
worktree (commits, what remains, the USER quote above VERBATIM, running jobs + DONE markers, findings) and stop with a
short report naming it. 400K is the never-exceed limit.

## Report (short)
The classified list (counts + every SILENT PRUNE with file:line); fixes and their identity check; tests; verdict.
