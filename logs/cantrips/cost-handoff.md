# Cantrips cost handoff (2026-12-26)

Worktree: `.claude/worktrees/cantrips-land-20261225`. Branch: `wip/cantrips-land-20261225` (push wip/* only; the
parent lands the shared branch via push_queue).

## Done (all pushed)
- de3f734d6: budget-0 backstop rows.
  - REGRESSION: `cantrips 3|5 30541 1 0`.
  - OVERNIGHT: `cantrips 3 30502 1 0 1` (seed 30501+1; the 6th column is game_index 1).
  - There is NO overnight d5 row: no other d5 game finished. Budget-0 play is near-degenerate: 165/168 screened games
    hit the 2M-unit ceiling. The admitted d5 game uses 1.15M units, so it is fragile.
- 90cf22149: ledger note. suite_gate --cost FAILED at 4.23x Hinata (limit 3x). Worst shape cantrips2hg d5 b20
  205,446 ms/game against Hinata 48,549. Bottoming is 80-85% of it.
  - GT (regression accept, overnight --deck=cantrips) was NOT run. Landing is halted on that gate.
  - Discard analysis is still owed (`--discard-analysis` on the final source).
- 395720e09: diagnostics, play-identical. SLOW-GAME lines end with `bottom_ms= bottom_units=`.
  MTG_UPKEEP_OFFER_STATS (default off).
- 6707d7da9: docs/design/cantrips-cost-tail-20261226.md. Full findings: tail split, census, perf, MULT probe.
- test/suite_cost.json: the gate run's cost-table update, committed with this handoff. It records the FAILING
  measurement; the parent can revert it if the gate flow should not record failures.

## Findings (summary; details in the design doc)
- Excluding bottoming, the excess is a TAIL. Per game: s2002 42.5 s, s3003 26.3 s, 2HG 28.4 s. The median game is
  13-14 s. The top 5 games of a row are 46-63% of its cost, and all of them kept 7.
- 2HG is not dearer per game than 1v1. Its 1.13x is because hinata2hg is cheap. Measured the gate's way (worst shape
  over worst shape), excluding bottoming is 0.71-0.73x.
- In 11 tail games, 95% of wall is in decisions running past 5x budget.
  - FS hybrid decisions at the 25x unit ceiling (450k units): 66% of wall.
  - No-win SWL fallbacks on a fresh budget, each 2.2-2.4M units, bounded by the priced backstop (X=100): 29% of wall.
  - Same-turn re-solves repeat these blow-ups.
- About 70% of units are main-preparation DFS children (unit site dead_cross). These are forced steps (1.02 children
  per node) and real applies, not waste. Upkeep fans are cheap (all singleton Pass).
- Perf profile is flat. Exception unwinding is about 5.5% of wall: about 16k NativeMainCompleted throws per 4.6 s game.
- MTG_OVERRUN_MULT probe on the 11 games:
  - 10: -14% wall, turn sum 55->57.
  - 5: -28% wall, turn sum 58.
  - Weak and lossy, so not proposed.
- Files under build/scratch/cantrips-land/ in the primary checkout: split/, replay/ (`cr_*` census/err, gi6.perf.data),
  mult/.

## Remaining, in order
1. BUILD lever (a), the coordinator's plan.
   - Name: `MTG_REPEAT_ABORT_SKIP` (generic, not deck-specific). Default OFF, with a heurarm slot so a manifest can
     flip it per job.
   - Rule: when a real decision's iterative-deepening pass k aborts at the overrun ceiling with NO anytime rescue,
     the next decision of the SAME turn and phase (the re-solve after a draw) does not start pass k or deeper.
   - It must be inert at an unlimited budget: no ceiling exists there, so no abort is recorded. State that in the
     code comment. It re-prices work; it never makes a line unfindable.
   - Where to hook it: FullSearchLineHybrid ladders (TurnSolver.cpp around 151400-151520).
     - The p18 heuristic ladder arms `SetOverrunLimit(r0 + kOverrunBudgetMult*limit)`, then checks
       `ab1/ab2 = budget->Overrun()`.
     - The `rescued` flag marks an anytime rescue.
     - Three arming sites: around 151400, 151445 and 151494. A common hook at pass admission is needed.
     - Record the abort per (turn, pre) in thread-local state for real-play roots only, never rollouts or bottoming
       trials (turncensus::t_probe).
   - Screen it on the 11 kept-7 tail games, ON vs OFF: wall, units and turn per game.
     - Manifests: build/scratch/cantrips-land/replay/cr_*.json. Runner pattern: mult/one.sh, all.sh.
   - If it saves real units: ONE pooled paired A/B in a single manifest, arms innermost.
     - Seeds held out: base 7262001+, seed = base+off, game_index = off.
     - Cantrips d5 b20 with the profile, 100 games per arm.
     - Run with MTG_RSS_CAP_GB set, under `flock build/claude-box.lock` with an owner note.
     - Report wins, avg turn, and units/CPU excluding bottoming (bottom_ms/bottom_units are now on SLOW-GAME lines;
       run with MTG_SLOW_GAME_MS=1).
   - Replay every slower game at d8 b0, or up the ladder (d6 b1000, d7 b8000, d8 b4000), to check it recovers.
2. NEXT INVESTIGATION: the "idwaste 17.3M units" in the no-win SWL fallback's nested iterative deepening.
   - Example: s2002 gi45 T3, census row root=1: 2.31M units, idwaste_passes 1122, idwaste_units 17.3M.
   - That is 29% of tail wall. Find whether any of it is SOUNDLY removable, e.g. by reusing a shallower iteration's
     results.
   - Nested SWL runs from PrepPlyMerge (TurnSolver.cpp around 130400) with prepplymemo keyed by depth.
3. Throw->flag refactor (sound, byte-identical, ceiling about 5% wall on owned-stack decks).
   - Replace `throw NativeMainCompleted{}` in the apply_one wrapper of ApplyPlanDirectBody (around TurnSolver.cpp
     93323/93359) with a completion flag that callers check and return on.
   - Many call sites, so it is risky. Prove it with digests and units on smoke.
4. Lever (b): a start-gate growth estimate from the decision's earlier passes, for owned-stack decks. Lossy
   re-price, default OFF.
5. Lever (c): the no-win-FS fallback gets the leftover FS budget, or a smaller priced X, instead of a fresh budget.
   Lossy, with quality risk, and user-owned.

## USER rulings (verbatim, as relayed)
- Cantrips cost bar: 0.65x Hinata excluding bottoming, MARKED MET at 0.656x (another cohort).
- "Squash is OK" for landing Cantrips as one unit.
- d8 recovery: increasing depth/budget ladder. "It doesn't 100% block landing, but the deck isn't finished until
  it's done."
- All cantrip prunes and the Q1/Q2 response prunes are in and default ON.
- Never change bottoming before the mulligan profile. No new mulligan-profile generation while Cantrips is open.
- Open question with the USER (raised by the parent): how bottoming counts in the 3x gate.

## Running jobs
None. The box lock is free.
