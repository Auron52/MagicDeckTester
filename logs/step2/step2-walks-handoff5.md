# Step 2.0 (MTG_LINEPAYS_WALKS) -- handoff 5 (2026-12-28)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/step2-walks`, branch `wip/step2-walks-20261227` (push only this
branch, `--force-with-lease`; never the shared branch; subagents never push phase-1-2-deck-analyzer). Report:
`logs/step2/step2-walks-report.md`, section "Handoff 5". Scratch: `S=/workspaces/MagicDeckTester/build/scratch/step2-walks`.

## Done (commits on the wip branch, pushed through 22b22452d)

* cdd1e1c0a  THE NONDETERMINISM FIX. Root cause: in batch a `RevealLogPause` nested under the trial's drop sink took the
  fast path (it only checks human hooks), so sub-searches inside the trial's apply recorded their own drops in the
  trial's sink and fail-fast threw `TrialAbort` out of them, unwinding non-exception-safe search code; the leftovers
  outlived the game (history-dependent play). Fix: the trial's sink is its own apply's (nested pauses null it) and
  fail-fast throws only at the trial's apply depth (`nested_drop=` counter, 0 everywhere measured). Also: per-job
  value-carrying `MTG_LINEPAYS_WALKS` (manifest `"flags": {"MTG_LINEPAYS_WALKS": 4}`), `MTG_DUMP_WINS_DETAIL`
  (per-game digest/units/worker/ordinal).
* e8379211d  `RevealLogPause` fast path requires a null cast sink UNCONDITIONALLY (the handoff-4 batch/viewer
  divergence; MTG_PAUSE_SINK_STRICT A/B: 0 of 2,040 games moved, CPU -0.0%; lever deleted). A play change in
  principle: the landing needs smoke + regression GT.
* 45bb336ce, 22b22452d  report sections.

## Measurements

* Reproducer (v18): AA200 CONFIRM 2 threads twice: 10/200 games differ (off 0/200). 1-thread, history fixed with
  `skip_games` (`$S/hb/`): gi 127 alone 3,772 units, after run B's history 3,478. A/B shape (3 x 10-thread procs,
  `$S/ab15/r_*`): the two CONFIRM processes differ on 1,180 / 8,000 games.
* v19 (= cdd1e1c0a): AA200 CONFIRM 2 threads twice + 1 thread: 0/200 differ, and gi 127 etc. equal the clean values;
  off v19 == off v18 (0/200). AA + Maze gi 0-99 at 2 threads (`$S/v19/inv2`) == the 32-thread pooled big run, all
  three arms (0/200 each). `$S/v19/inv1` (1 thread) was still running at handoff: check `python3 $S/nd/wcmp.py
  $S/ab19/big.<arm>.err $S/v19/inv1.<arm>.err` after `python3 $S/armsplit.py $S/v19/inv1`.
* v19 pooled A/B (`$S/ab19/big.*`, seed 8960001, 8,000 games/arm): CONFIRM +1.5% CPU, play 0 faster / 1 slower
  (+1 turn); FULL +8.8%, 1 / 3 (+2). Over +25%: CONFIRM EDF +25.4; FULL EDF +48.9, Beasts +42.4, Sea +37.6, Jumbo +35.1.
* d8 b0 (`$S/ab19/d8.*`): Cyclone gi 219 / 239 (FULL) recover. **Treasure Hunt gi 123 does NOT recover**: off T4,
  CONFIRM T5, FULL T5 at d8 b0.

## Running / queued jobs (all mine; lane jobs via scripts/box_lane.sh)

* `$S/v19/val.sh` in the lane: inv1 (last run) -> `$S/v19/DONE`.
* `$S/th/run.sh` (lane, 1 slot): TH gi 123 at d8 b0 with MTG_NC_SEARCH=0/1, all three arms, game logs in
  `$S/th/logs_nc{0,1}/` -> `$S/th/DONE`. Clairvoyance test for the one non-recovering game.
* `$S/perf/run.sh` (lane, 1 slot): flat perf, EDF + Beasts 30 games, FULL vs off -> `$S/perf/*.top.txt`, `$S/perf/DONE`.
* v20 build (= e8379211d) in the lane -> `$S/mtg.v20`, `$S/nd/B20.DONE` (rc in `$S/nd/build20.log`).
* `$S/hb/` lane: v19 hB/alone (expect 3,772 for gi 127) and v18 h126 / h124_6 (which predecessor poisons gi 127).

## Next, in order

1. inv1 == big run (all arms) -> thread invariance at 1 / 2 / 32 threads complete. If any differ, the fix is incomplete.
2. Treasure Hunt gi 123: if MTG_NC_SEARCH=1 makes off T5 too, it is clairvoyance (excepted). Otherwise root-cause
   with `MTG_LINEPAYS_WALKS_TRACE=4` (or the turn it diverges) on the d8 b0 game: which subset the trial vetoed that
   the off arm's native walk admitted, and whether off's realised line really paid it.
3. v20: identity vs v19 on `$S/v19/inv.json` (all arms) and AA200; build and run the unit target in the lane
   (`./build.sh release -- --target mtg-test`, modes 0 / 4 / 1; expected failures listed in handoff 4) -- the
   GameLogger change touches every test that runs a search-time sink.
4. FULL CPU outliers (EDF, Beasts, Sea, Jumbo): read `$S/perf/*.top.txt`; cut where trial time goes. Kill line +25%.
5. Census (c15 m4 / m1, light 24 threads / heavy 16 threads, RSS cap 22) was deferred; rerun on v20 if still wanted.
6. Report the USER-owned call (below) and keep the default OFF.

## USER-owned decision to surface (with default)

Neither mode clears the adoption bar now that the nondeterminism is gone: CONFIRM is play-neutral (0 / 1) at +1.5% CPU
(EDF +25.4%, just over the per-deck line); FULL buys nothing (1 / 3) at +8.8% with four decks over +25%. Default stays
OFF (recommended). Whether step 2.0 lands default-off for step 2.1 (MTG_EF_ADMIT_ANY on the trial) or is parked is the
USER's call.

## USER rulings (verbatim, from the brief)

"The mana system NEVER adds branches." "best way to pay turn with plan X is not something that should add branches."
"the search informs the mana system." NC: "We need to make the tricky payment decision before we reveal the new cards."
"Importantly we cannot look at our actual future first." "Even if we are looking at possible futures ahead to do so."
"Most cases we want to be solved without any extra search."
Adoption bar: many decks gain at play settings; every slower game recovers at d8 b0 (clear clairvoyance excepted, check
with MTG_NC_SEARCH=1). CPU kill line +25% per deck; minimise CPU, never justify it by headroom. Default stays OFF.
Parent decision (handoff 4): keep MTG_LINEPAYS_ACT_DROP_OK default ON under the trial.
Box: one big run at a time under `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`; small jobs
via `bash scripts/box_lane.sh --slots 2 --` (max 2 slots per job); `free -g` first; ./build.sh only, MTG_PGO=0; no
timeout, no pkill -f / pgrep -f, no rm -rf with variables, never touch references/. Wait ~200 s after edits before
building (9p lag). Context: hand off past ~250K, never exceed 400K.
