# Bottom-trial horizon v2 -- make it cost-neutral on every deck (option 4) (brief)

USER (2026-12-04), verbatim, still binding: *"We should optimize for performance to get down the cost of Keep Mana
rather than just accepting it."* Earlier: *"We shouldn't really be expecting things to get slower under the prune. That
probably implies something is off."* (said of a prune that cost more -- the same instinct applies here: a horizon clip
that makes some decks MORE expensive implies something is off.)

## Where things stand
Read `docs/design/keepmana-perf.md` "Step 2" and `docs/design/bottom-trial-horizon-crossdeck.md` (worktree below;
the cross-deck agent's write-up, commit b415a5f1d). Summary: `MTG_BOTTOM_TRIAL_HORIZON` v2 (HeuristicArm, default OFF)
never made a game slower (0 slower over ~1,360 paired games, Keep Mana + Walls + Clerics + Storage Lands), cuts Keep
Mana's units 23-36% and Clerics' 4-19%, but RAISES units on Walls (d5 +6.6%, 2HG +14.1%) and Storage Lands (d5
+4.5%). The cost sits in the bottom trials: a clipped LOSING trial's early turns cost far more at horizon S than at
horizon 8 (Walls d5 gi15 T1: 35,615 units at horizon 4 vs 5,127 at horizon 8). Untested hypothesis: with no win
reachable inside S, the search never gets a win-turn cutoff and spends its whole budget on every decision.

## Task
1. **Root-cause** the extra early-turn cost (instrument one or two trials: per-decision units, where the budget
   stops, whether the win-turn cutoff / any early stop fires at horizon 8 but not at S). Confirm or refute the
   hypothesis with numbers.
2. **Fix it in the right shape**, if one exists: a change that stays COMPLETE at unlimited budget (CLAUDE.md:
   COMPLETENESS AT LARGE BUDGET; a budget may re-price work, never make a line unfindable), applies at every budget
   (NO UNBUDGETED-ONLY CHANGES), and adds no greedy pick (NO GREEDY). A sound early stop is collapse-freely; anything
   lossy is a USER decision -- build it behind its own lever, default OFF, measure, report. Do not add complexity whose
   only purpose is dodging a depth (CLAUDE.md COLLAPSE WASTED SEARCH).
3. **Measure** in ONE pooled batch, held-out seeds (reuse the cross-deck agent's 20020/21021/22022 manifests in
   `logs/keepmana/hzx/` so the numbers pair): v2-old vs v2-fixed vs off on Walls, Storage Lands, Clerics and Keep Mana
   (standard d3/d5 + 2HG). Units per shape (wall is noisy on this host), paired win turns, every slower game to
   `--depth 8 --budget-ms 0`. The goal: v2 cheaper-or-equal on every shape of every touched deck with 0 slower.
4. Unit cases for any new code; `mtg-test` (build its target first) and `test/scenarios.sh`. Commit on keepmana-perf.

## Setup
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/.claude/worktrees/keepmana-perf` (nested by
  accident; leave it), branch `keepmana-perf`, LOCAL; NEVER push. A sibling branch (`keepmana-prov`) is rebased on
  this one by the parent; keep src changes confined to the horizon code path and say exactly what you touched.
  Build with `MTG_BUILD_JOBS=N ./build.sh` there (build dir on the volume: `/workspaces/MagicDeckTester2/build/wt/
  keepmana-perf`). Scratch: `/workspaces/MagicDeckTester2/build/wt/keepmana-perf/scratch/hzx2/`.
- Write-up: append a section to `docs/design/bottom-trial-horizon-crossdeck.md`. Do not edit the Keep Mana ledger.
- Read first: `CLAUDE.md`, `.claude/skills/coding-conventions.md` (flags via `EnvOn`, HeuristicArm per-job levers),
  the two docs above, `src/ai/AIEngine.cpp` ~2250-2290 and ~2520-2990 (BottomCards, trial stop, `m_real_horizon_cap`).
  Read large files with grep + line ranges only.

## CPU: USER cap 6 threads for the whole session
You have **cores 3 and 5** (`taskset -c 3,5`, `--threads 2`, `MTG_BUILD_JOBS=2`). The parent may message you with
more. Pool arms into ONE `mtg --batch`; `setsid nohup ... &` + a DONE marker; wait with a `run_in_background` waiter
on the marker ONLY (no heartbeat watches -- each event resumes you). Never `pkill -f`; no `timeout`; no `cd` in
compound commands; no `rm -rf`.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/hzx2-handoff.md` (commits, what
remains in order, every USER quote above VERBATIM, running jobs + DONE markers, measurements) and stop with a short
report naming it. 400K is the never-exceed limit.

## Report (short)
Root cause (with numbers); the fix and why it is complete at unlimited budget; the per-deck/per-shape units table
(off / v2-old / v2-fixed) and slower games; anything needing a USER decision.
