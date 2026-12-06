# Keep Mana -- rebase onto the shared branch, prepare the push (brief, parent 2026-12-06 ~06:00 UTC)

The USER: *"For now let's finish everything else and then get things pushed. I will probably wait on the mulligan
profile and value-leaf for now. (possibly passing it off to another machine)"*. Your job: get the Keep Mana work
rebased onto `origin/phase-1-2-deck-analyzer` and validated, ready for the parent to land through the push queue.
**Subagents never push and never touch the push queue (`scripts/push_queue.py`) -- the parent lands it.**

Read first: `CLAUDE.md` (the NEVER-merge / rebase rules, GT-after-rebase caveats, push-queue section),
`.claude/skills/regression-testing.md` (accept flow, `test/check_gt_logs.py`; grep, do not read it whole). Large source
files: grep + narrow line ranges ONLY.

## Where
- Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana-push`, LOCAL branch `keepmana-push`, created at
  `keepmana-analysis` 968abff69 (111 commits over merge base 2b29d8339; origin is 298 commits ahead).
- Do NOT touch the `keepmana` worktree (`.claude/worktrees/keepmana`): a 15-hour 5c2 run is executing from its binary
  and scripts. Do not build there, do not check anything out there.

## Phase 1 -- rebase (no CPU needed; do it now)
1. `git fetch origin` then `git rebase origin/phase-1-2-deck-analyzer` in keepmana-push (never merge).
2. Files changed on both sides: CMakeLists.txt, scripts/audit_viewer_decisions.py, src/ai/{AIEngine.cpp, Combat.cpp,
   DecisionProvider.h, DecisionProviders.cpp/.h, Dominance.h, HeuristicArm.h, ManaPayment.cpp/.h, TurnSolver.cpp/.h},
   src/cards/{CardDatabase.cpp/.h, data/cards.json, data/scryfall_reference.json}, src/core/{EffectHandler.cpp,
   GameEngine.cpp, GameState.h, SpellEffects.h}, src/runner/GoldFishRunner.cpp, test/{job_cost.tsv,
   regression_cases.sh, regression_gt.txt, suite_cost.json, unit/test_pirates_provider.cpp}.
   Code conflicts: keep both sides' intent (lever/enum lists are a union -- see how HeuristicArm.h was resolved
   before: enum + names list in matching order). cards.json: union of card entries; if both sides edited the same
   card, stop and describe it in your report rather than guess.
3. GT is a MEASUREMENT, not text: for `test/regression_gt.txt` and `test/gt_logs/*`, take ORIGIN's version for every
   non-keepmana key and keep our 24 keepmana/keepmana2hg keys (they will be re-accepted on the rebased binary in phase
   2). `test/suite_cost.json` / `test/job_cost.tsv`: origin's entries plus our keepmana entries.
4. Verify by DIFF-OF-DIFFS: for each of our commits, compare its patch before and after the rebase
   (`git range-diff 2b29d8339..keepmana-analysis origin/phase-1-2-deck-analyzer..keepmana-push`), and explain every
   non-trivial difference. Also confirm nothing from origin was dropped (`git diff origin/phase-1-2-deck-analyzer
   keepmana-push --stat` should only show our files).
5. Commit nothing extra unless a conflict fix needs it. Report phase 1 to the parent (short) and STOP -- wait for the
   parent's go before phase 2 (the CPU is taken).

## Phase 2 -- build + validate (ONLY after the parent says the 5c2 run is done)
Cores 0-5 only: `taskset -c 0-5`, `THREADS=6`, `MTG_BUILD_JOBS=4`, `MTG_PGO=0`. NO `nice`. ONE big process at a time.
Detached runs: `setsid nohup ... &` + a DONE marker; wait with a `run_in_background` waiter on the marker ONLY. Never
`pkill -f`; no `timeout`; no `cd` in compound commands; no `rm -rf`. Scratch `/workspaces/MagicDeckTester2/build/scratch/kmpush/`.
1. `./build.sh` (Release) and `./build.sh release -- --target mtg-test`; run mtg-test; `test/scenarios.sh`.
2. ONE pooled tier run: `THREADS=6 MTG_PGO=0 taskset -c 0-5 bash test/regression.sh --smoke --regression` over ALL
   decks (that is what the parent's landing smoke will see), plus the keepmana overnight rows if the harness can pool
   them into the same run (`--overnight --deck=keepmana,keepmana2hg` -- check whether `--deck` can be combined so the
   smoke/regression stay full; if not, run the keepmana overnight rows as a second run afterwards).
3. Movers: for each non-keepmana mover, decide whether it is (a) already moving on origin's own tip (a pre-existing
   mover: verify by checking origin's GT against a run of origin's binary ONLY if cheap -- otherwise compare with the
   known list: gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001) or (b) moved by OUR engine changes. List
   every (b) with a single-game repro of one moved game and the cause. Do NOT accept non-keepmana keys; report them.
4. Keep Mana keys that moved under the rebased engine: accept them filtered (`--accept --deck=keepmana,keepmana2hg`,
   for each tier you ran), then `python3 test/check_gt_logs.py` and `scripts/suite_gate.py --require "decks/Keep Mana"`.
   Record the Keep Mana and Hinata per-game cost from the same run (`suite_gate.py` measure on that log) and say
   whether Keep Mana is still <= 3x Hinata.
5. Commit (test/ files, GT, gt_logs). Write `logs/keepmana/push-report.md` (git add -f) in keepmana-push: the rebase,
   conflict resolutions, range-diff findings, validation numbers, movers. Short final report.

## Context rule
At ~250K context: finish the step, commit, write `logs/keepmana/push-handoff.md` (what is done with hashes, what
remains in order, running jobs + markers, measurements, every USER quote here VERBATIM) and stop with a short report
naming it. 400K is the never-exceed limit.

## USER rulings that bind here (verbatim)
- *"we should keep the CPU usage low for now (say no more than 6 threads) to allow for work in the other container."*
- *"For now let's finish everything else and then get things pushed."*
- Linear history only: never a merge commit (CLAUDE.md).
