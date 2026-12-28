# int12 handoff (wip/ctl-int12)

Written by the int12 integrator at ~250K context, 2026-12-28 ~17:25 UTC. The parent takes it from the build marker.

## Done
- Branch `wip/ctl-int12` in worktree `.claude/worktrees/ctl-int11`, off 4ed09bb76 (int12a). Tip **e16d3273f** (plus the
  docs commit that adds this file).
- Picks in order: s7fix-exec, s7fix-burn, s7fix-tera, s7fix-cyc, s7fix-vote (a31bd432e), duel-deathrank (6 commits),
  duel-ahprune (7 commits). Hashes and every conflict resolution: `logs/control-decks/int12-integration.md`.
- NC-K exact-tie order (`nck::Pick`): **DR death turn > land key > dropped cast > wasted life > candidate order**
  (fe130c9ba, corrected by e16d3273f).
- Defaults confirmed in the tree: `EnvOn("MTG_DUEL_DEATH_RANK", true)` (TurnSolver.cpp x2, AIEngine.cpp) and
  `EnvOn("MTG_DUEL_ATTACK_HOLD", true)` (DuelDefenderModel.cpp). No OFF read of either remains.
- Syntax: all changed .cpp/test files pass `-fsyntax-only`.

## Running
- Burst build **int12c** on e16d3273f, launched 17:20:53Z (burst4, mode=pause, jobs=4, full rebuild of ~670 steps).
  Marker: `build/scratch/duel/stage3_stack/burst_int12c.DONE` ("build=RC test=RC"). Log: `burst_int12c.log`,
  `.build.out`, `.test.out`.
- winprob_int12 mtg.kab (pid 3462446) was sent SIGCONT after the burst stopped it, and is running. dr_ab1 and set7 are
  left to the burst / softpause handling, as the parent asked.

## Remaining, in order
1. When the marker reads build=0 test=0: record the test count from `burst_int12c.test.out` in section 5 of
   int12-integration.md. The base had 6175/6175, and the new tests are test_s7fix_exec, test_s7fix_burn,
   test_duel_s7fix_tera, plus nck cases. On red: fix it and rebuild as int12d, never editing the tree while a burst
   runs.
2. `cp <wt>/build/Release/mtg /workspaces/MagicDeckTester/build/scratch/land1228/bin/mtg.int12`.
3. Fill the int12c row in int12-integration.md section 5, commit, and push `wip/ctl-int12`.

## Rulings received (verbatim, from the parent)
- "Resolve so all of them apply in this order: land key, DR death-turn, dropped-cast, wasted-life, then candidate
  order." Later superseded: "Use DR first; the deathrank test is right. A death turn is a valuation difference, not an
  order among equals, so the order is DR > land > drop > waste > index."
- "Confirm in the built tree that both defaults read ON: grep `EnvOn("MTG_DUEL_DEATH_RANK", true)` and the same for
  ATTACK_HOLD."
- "Keep winprob_int12 running" (SIGCONT it when burst4 stops it, if MemAvailable > 8 GB).
