# Maze's End played != scored (one-applier) -- handoff, 2026-12-23 (second agent, DONE)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Nothing pushed.

## Done
- **6e1a056ac** (first agent): line-keep payment rung gated on the hold-up rung deciding (`phu_engaged`),
  `src/ai/ManaPayment.cpp` TapForCostSharedCore. Recovered 8 of 23.
- **23e5cdf10** (this agent, Fix A): `src/ai/TurnSolver.cpp`, main section's site-9 block in
  ApplyPlanDirectBody (`s9_targeted` / `s9_win_*`). Root cause of the remaining 15: a BASE plan never calls
  `bp_searched_plan(9)` (it only counts the occurrence in `bp_seen_shadow`), so its section window still holds the
  hand entry and the deferred site 10 arms; the node children (bp_at = shadow) are scored by resuming that capture.
  A from-scratch apply of the same child (real game's copy check, fd-pred replay) calls it untargeted, and
  bp_searched_plan's section-window reset erased the hand entry, so the targeted site 10 never opened. The copy
  apply's record tree then differed, the real game went to record PLAYBACK, and playback misattributed (Fix B).
  Fix: an untargeted occurrence that applied nothing restores the window (hand, seq, top, spell top, drops, gy
  equipment). Targeted / live-resolved occurrences keep the reset.
- **1f51f3f67** (Fix B): the live record playback in bp_searched_plan. A sinkless occurrence (main site 9, pod chain,
  snow look) took ordinal `main_bp_ord + 1`, i.e. the NEXT sink-pushing occurrence's segment (4470 T5 played
  [Selesnya, Exploration] at site 9; site 10's drop snapshot was then taken after that land, the extra-drop re-arm
  never fired, the Citadel Gate segment was never reached). Now only the occurrence that pushed the top-level sink
  plays a segment back.
- Shapes "a" (ord1 never reached) and "b" (trailing Maze's End activation order) were the same root cause.

## Results (turn won; 99 = no win). Binaries: build/scratch/one-applier/mtg-{r8b,oa-a29e,fix1,fix2}
Slow 23 (old r8b / a29e / fix1 / final 1f51f3f67): ALL 23 back to old, totals 122 / 237 / 137 / 122.
17 of 23 are action-identical to old; 187 1890 4388 4470 6263 9640 differ in order but win the same turn, and the
real line equals the committed line (4470/1890 checked: no playback, copy apply re-makes the records).
Faster 12 (old / a29e / fix1 / final): 908 5/4/4/4, 1220 6/5/5/5, 1264 6/5/5/5, 3029 6/5/5/5, 4233 6/5/5/5,
4502 7/6/6/6, 5955 5/4/4/4, 6132 6/5/5/5, 6742 6/5/5/5, 6814 8/7/7/7, 8482 5/4/4/4, 9402 5/4/5/5.
9402's a29e T4 was played != scored (given back by 6e1a056ac, not this change): the committed T4 bp is one
Sylvan Scrying and the search predicted a T5 win; a29e's real game cast a SECOND Scrying with mana the line keep
freed and won T4. Final realises the committed line and wins T5 as scored.
Over all 35 games the final binary used record playback once (T4, all records played).
Files: build/scratch/one-applier/rp/maze-fresh-slow/ (`tab.py c-old c-new c-fix1 c-fix2 c-final`, all35.json,
run35.sh, g4470-fin / g1890-fin single-game traces).

## Validation
- Unit: `build/Release/mtg-test` on 1f51f3f67: 5327 / 5327 test cases, 3,887,266 assertions, 0 failed.
- Scenarios (`test/scenarios.sh`, MTG_BIN, SCEN_JOBS=2): final 796 / 796 passed; baseline 6e1a056ac 796 / 796.
  Logs: build/scratch/one-applier/mps/scen-fix2.log, scen-fix1.log.

## Remaining
- Parent: the 10,000-game Maze re-measure, and other decks (Fix A changes the search's from-scratch applies of
  bp_choice plans at an untargeted site 9 with a pending hand entry / drop / top change; Fix B changes only real
  play under record playback).

## Running jobs
None.
