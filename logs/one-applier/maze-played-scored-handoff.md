# Maze's End played != scored (one-applier) -- handoff, 2026-12-23 17:15 UTC

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`. Nothing pushed.

## Done
- **Commit 6e1a056ac** (on 7028ecf5d): `src/ai/ManaPayment.cpp`, TapForCostSharedCore (~L14747-14785).
  Root cause for gi 1364 (seed 1601365, d5 b20): the provider hold-up rung (Maze's End PaymentHoldUp)
  decides a payment by one of two ROUTES, chosen by whether `RevealLogPause` is a no-op: pay-first
  (`phu_pay_first`, quiet = search/rollouts/probe copies) or the scratch trial `ProviderHoldUpHold`
  (real game: logger bound). The line-keep rung (MTG_LINE_REDUCER_KEEP, `LineReducerKeepHold`) was
  gated on `!phu_pay_first`, so in the REAL game, when the hold-up held nothing (afr_held 0), the line
  keep ran on payments the search never ran it on. Measured with a temp diag: the real Sylvan Scrying
  {1}{G} payment took `lrk=1` and re-paid through Baldur's Gate's fed mode (floating 8); the probe/
  recording took `phu_first=1`, paid Orzhov+Citadel plainly, and Guild Summit was unpayable. So the
  canon continuation [Scrying, Summit] cast Summit only in the real game, tapping the Sea Gate the
  scored T5 win kept up. (The "fl=6 / site 3 after Summit" in the earlier brief is a consequence.)
  Fix: new `phu_engaged` (hold-up had targets, either route); lrk gated on `!phu_engaged`.
  Search/rollout payments are byte-identical (quiet: phu_engaged == phu_pay_first); only real play moves.
- Binary with the fix (no diag): `build/scratch/one-applier/mtg-fix1` (also `build/wt/one-applier/Release/mtg`).

## 23 slower games (turn won; 99 = no win), old r8b / new a29e / fix1
Recovered to old (8): 1364 5/6/5, 1449 5/6/5, 1749 5/6/5, 2679 6/99/6, 5453 6/7/6, 6143 6/7/6,
8723 5/6/5, 9143 5/6/5. Still +1 (15): 187, 1452, 1890, 3603, 3690, 4388, 4470, 4631, 4755, 5074,
5150, 6263, 7261, 7908, 9640. Totals 122 / 237 / 137.
Files: `build/scratch/one-applier/rp/maze-fresh-slow/` -- `fix1/traces`, `firstdiff-fix1.txt`
(old vs fix1 first divergences), `cmp.py old new fix1`, `runfix.sh <arm> <bin>`, `one.sh <gi> <tag> <bin> [ENV=..]`
(single game, FD trace; manifests one-<gi>.json exist for 1364 4470 7261 5074 1890).

## Remaining, in order
1. Classify the 15. Two shapes seen so far (not root-caused):
   a. **Record ord1 never reached in playback** (gi 4470 T5, gi 1890 T4): committed plan carries
      records `ord0=[land, cast/act]`, `ord1=[land]` with `bp_choice=k@1`. Real apply is in PLAYBACK
      mode (probe tree differed); `[live-pb-occ]` shows site 9 counted at seen=0, site 10 ord0 at seen=1
      (ch applied there), `[live-pb] used=1 max_played=0 max_rec=1` -- the ord1 occurrence (the
      Exploration extra-drop re-arm, TurnSolver.cpp "THE EXTRA-DROP RE-ARM AFTER A CONTINUATION",
      `LandDropNewlyOpen`) never fires in the real apply, so 4470 never plays Citadel Gate.
      Check (a) whether site 9 is counted in the recording apply too (numbering shift), (b) why the
      drop re-arm does not fire after a playback segment (LivePlaybackPlan sets land_decided /
      searched_order; drops_at_section reset).
   b. **Trailing Maze's End activation order** (gi 1890 T4, also 3603/4388/6263/9640 look alike):
      real plays ME land, Gond Gate, THEN the recorded k30 ME activation (pending_cont_acts run after
      the main trailing pass); the scored line (fd-pred: post-T4 hand [Gond Gate#31, ME#45, ...], T5
      draw Heap Gate) activated before / without playing Gond Gate, so the fetch+shuffle differ and the
      T5 draw differs. Old executor skipped the activation entirely and won T5.
   Ready-made diag: `build/scratch/one-applier/mps/diag2.patch` (`[cst]` per main-level occurrence:
   site/ord/seen/elig/ch/live/pb/res/canon/acts/hand; `[cst-rearm]` drop re-arm test), env
   `MTG_CANON_SITE_TRACE=<turn>`; plus `MTG_LIVE_PB_TRACE=1`, `MTG_BP5_TRACE=1`. Apply, build, run
   `one.sh 4470 x <bin> MTG_CANON_SITE_TRACE=5 MTG_LIVE_PB_TRACE=1` and `one.sh 1890 x <bin> MTG_CANON_SITE_TRACE=4 ...`.
   Revert the patch before committing.
2. Unit tests: build `MTG_PGO=0 ./build.sh release -- --target mtg-test` (box_lane, 2 slots) and run
   `build/Release/mtg-test` -- NOT yet run on 6e1a056ac.
3. Scenarios runner (if tier-free) -- not yet run.

## Build notes
- `build/scratch/one-applier/mps/build.sh <delay> <src paths...>` = wait for 9p skew, delete objects,
  box_lane 2-slot build of `mtg`. The lane needs ~14 GB free (default 7 GB/slot); with the census
  process at ~25 GB RSS it can wait a long time. A diag2 build was queued and CANCELLED (no job running).
- TurnSolver.cpp.o was deleted after reverting the diag; the next build recompiles it at HEAD.

## Running jobs
None started by this agent.
