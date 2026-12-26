# Cantrips cost handoff 2 (2026-12-26)

Worktree `.claude/worktrees/cantrips-land-20261225`, branch `wip/cantrips-land-20261225` (wip only; the parent lands
the shared branch). Write-up: docs/design/cantrips-cost-tail-20261226.md (the sections "Lever (a) built" and
"The idwaste in the no-win SWL fallback").

## Done
- 92d4d2625 MTG_REPEAT_ABORT_SKIP (default OFF, heurarm slot REPEAT_ABORT_SKIP).
  - Logic: src/ai/RepeatAbortMemory.h.
  - Hooks in TurnSolver.cpp: FS ordinary ladder, p18 b1/b2/b3 bootstrap sites, SWL root. Per-game clear in
    ClearPerGameCaches.
  - Unit tests: test/unit/test_repeat_abort.cpp, in mtg-test and in mtg-cantrips-test. mtg-cantrips-test: 102/102 pass.
  - Screen, 11 tail games: identical digests, -18.6% units, -17% wall.
  - Held-out paired A/B, d5 b20, seeds 7262001+, 100 per arm, one batch: 100/100 identical digests, avg turn 5.18
    both, units/game excluding bottoming 597,723 -> 539,794 (-9.7%), CPU 24.56 -> 22.17 s/game (-9.7%). No slower
    game, so no ladder replay was needed. Bottoming units identical on both arms.
  - Data: primary build/scratch/cantrips-land/ras/ (screen.*, ab.*, abstat.py).
- b996a1330 + 90532d597: MTG_NESTED_LA_STATS (print-only diagnostic) and the doc.
- Task 2 verdict: the SWL-fallback idwaste is NOT soundly removable. "17.3M" is a nested-bail double count. The root
  never leaves pass 0. All of the 2.31M sits in one depth-1 PrepPlyMerge endpoint search that the priced backstop
  cuts. No expensive repeated nested solve exists. Full reasoning is in the doc.

## Remaining, in order
1. (Suggested) Measure the real gate rows with the lever ON before asking the USER: cantrips d5 s2002/s3003 and
   cantrips2hg d5 s2002, excluding bottoming, against Hinata. The estimate from the screen is ~0.65-0.66x
   (was 0.71-0.73x), at the 0.65x bar.
2. USER decision: adopt MTG_REPEAT_ABORT_SKIP (default ON) or not. It is play-identical on 111 games but not proven
   in general. It is lossy in principle and inert at unlimited budget. If adopted, accept GT through the normal flow.
3. Task 3, not started (no context left): replace `throw NativeMainCompleted{}` in the apply_one wrapper
   (TurnSolver.cpp, ~93324 and ~93360 at HEAD) with a completion flag.
   - The catch is ApplyPlanDirect's function-try-block (~85893).
   - About 21 apply_one call sites in ApplyPlanDirectBody, plus the continuation lambdas
     (apply_continuation_plan / apply_plan_actions), would each need a check-and-return. So would every loop and
     the trailing code that the exception now skips.
   - Ceiling ~5% wall. Prove with smoke digests + units.
4. Lever (b), start-gate growth, and lever (c), the no-win fallback budget. Both lossy and USER-owned. (c) is the
   one that reaches the repeated ~2.3M SWL fallbacks (gi45 T3), which lever (a) cannot touch: pass 0 always runs.

## USER rulings (verbatim, as relayed)
- Cantrips cost bar: 0.65x Hinata excluding bottoming, per searched shape.
- "Squash is OK" for landing Cantrips as one unit.
- d8 recovery: increasing depth/budget ladder. "It doesn't 100% block landing, but the deck isn't finished until it's
  done."
- Never change bottoming before the mulligan profile; no new mulligan-profile generation while Cantrips is open.
- All cantrip prunes and the Q1/Q2 response prunes are in and default ON.

## Running jobs
None. claude-box.lock is free (owner note updated).
