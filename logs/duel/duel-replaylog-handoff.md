# Handoff: fix agent B (duel replay / trace log gaps), 2026-12-26 ~23:40 UTC

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-replaylog`, branch `wip/duel-replaylog` (off
`origin/wip/ctl-int9` 5ee326efe). Brief: the parent's agent-B brief. Binding rules are in
`logs/duel/set6-review/FIX-COMMON.md` and CLAUDE.md. Never push a shared branch (wip/* is fine). Do not start or
restart a viewer.

## Done (commits on wip/duel-replaylog)
- `c74e253ec`: all seven items plus the NC-K labels, unit tests (`test/unit/test_duel_replaylog.cpp`, registered in
  CMakeLists), checker rules 7 and 8 plus a self-test (`test/duel_replay_check_test.py`, passes), and viewer changes
  (suspended exile ring, old-trace "[fd] chose no cast" rewrite).
- `d1946c5fb`: coordinator item 2. Boards' `pt` is the current P/T (`CombatPowerOf`/`LethalToughness`), with
  `ptPrinted` when it differs; the viewer tints a modified P/T.
- The findings doc `logs/duel/duel-replaylog.md` (uncommitted until the next commit; logs/* is gitignored, so use
  `git add -f`) has every mechanism. Its "Re-run" section still holds RERUN_PLACEHOLDER.
- Coordinator item 1 (burnbugs: "dmg3 x6 ... rest13"): CONFIRMED to be the same mechanism as item 4. Duel burn
  resolves through `ResolveFixedBurnPin`, which calls `DealPermanentAbilityDamage`, which marked twice. That is fixed.
  `DuelSplit.inc:539` is not a source (it is a prefix-delta transport). Play changes only for decks with Purity,
  Tamanoa or Elderscale Wurm reading the events (`ReplayLife` in DuelChannel.cpp is the only reader); the re-run
  confirms set6.
- Item 2b (does the opponent see a suspended card?): YES, no play bug. Evidence is in the doc (probe_ctlint5
  forecasts `burn=6` and `burn=9`).

## Running jobs
1. **My build:** `burst4.sh <wt> replaylog1 test`, queued on burst4.lock behind ~6 other bursts. Marker:
   `/workspaces/MagicDeckTester/build/scratch/duel/stage3_stack/burst_replaylog1.DONE` ("build=RC test=RC"); outputs
   `.build.out` and `.test.out` beside it. It includes `d1946c5fb` (edited before the build took the lock). No
   compile has run yet, so compile errors are possible: fix them, commit, and launch `replaylog2`.
2. **Baseline arm:** `box_lane.sh --slots 2 -- run_arm.sh base <ctl-int9 Release mtg, built 21:39 at 5ee326efe>`.
   Marker: `/workspaces/MagicDeckTester/build/scratch/duel-replaylog/rerun/base/DONE`, with outputs `base/batch.out`
   (per-job digest lines), `base/batch.err` and `base/trace/`. Manifest: `rerun/manifest.json` (CEN__EE__Merfolk__01,
   CEN__Stompy__Merfolk__01, CEN__Cyclone__MBurn__00, from probe_ctlint5).

## Remaining, in order
1. Wait for `burst_replaylog1.DONE` (background waiter, 110-minute cap, re-arm). Check that build=0 test=0 and that
   the 6 "Replay log" tests pass (grep `.test.out`).
2. Run the "mine" arm: `nohup setsid bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash
   build/scratch/duel-replaylog/rerun/run_arm.sh mine <worktree build/Release/mtg> <worktree> ...` (absolute paths).
   The binary sits at `<primary>/build/wt/duel-replaylog/Release/mtg`; verify.
3. Compare base and mine: the `batch.out` digest/avg per job, plus the `[duel]`/`[duel-turn]`/`[nc-k]` lines in
   `batch.err` (strip timing fields). Expect them identical. A difference means root-causing it (the damage-event
   dedupe is the only intended change, and it should be neutral for these decks).
4. `python3 test/duel_replay_check.py build/scratch/duel-replaylog/rerun/mine/trace`. It should be clean, notes aside,
   while base should flag the old gaps. Use `build/scratch/duel-replaylog/steps.py <duel.json> ...` to eyeball:
   UPKEEP steps (Grove / Worldly Tutor / Rift Bolt free cast), RESPONSE draws, suspended exile entries with time
   counters, the NC-K vote note in Why, `pt` with lords. If convenient, also run node against a copied set.
5. Fill the doc's Re-run section; commit (`git add -f logs/duel/duel-replaylog.md`); `git push origin
   wip/duel-replaylog`.
6. Final report to the parent: branch + tip; fixes (mechanism + test); re-run verdicts; what remains (listed at the
   end of the doc); the 2b answer (no play bug); and the burnbugs item 1 answer (confirmed, fixed, play-neutral for set6
   pending the re-run).

## USER rulings in force (from CLAUDE.md / brief)
No greedy pick in the search window. Duel objective = win% (do not change scoring). USER-owned decisions are never an
agent's. Never block on a question. No `timeout`. One big job at a time; small work through box_lane (at most 2 slots).

## Open questions (default taken)
None blocking. Default taken: the replay-detail records are duel-replay only, and goldfish traces are unchanged.
