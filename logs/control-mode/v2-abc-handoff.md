# v2 blocking arms (a) (b) (c) on the v4 freeze: handoff (2026-12-03 ~21:45 UTC; context ~250K)

Worktree `.claude/worktrees/control-mode`, branch `feature/control-mode` (ours: commit + push after `git pull --rebase`
if origin moved, never merge; NEVER push phase-1-2-deck-analyzer). Live run log / checkpoint:
`logs/control-mode/ee-v2-abc-status.md` (read it first; it has every number below in more detail).

## UPDATE 2026-12-04 ~02:55 UTC (successor agent #1, handing off at ~250K; READ THIS FIRST)
* **Root cause of every RSS-cap abort: runaway single games, not the heavy decks' normal load.** Arm (a) merfolkturns
  gi 16, keys 5e0e63298d (alone: 0.2 -> 23.9 GB in 20 s; in flight at the aborts of passes 1, 2, 3) and 7ed2e34225 (in
  flight at pass 4's abort, 977 s; alone 1.5-4.5 GB for 300 s, then 4.5 -> 8.4 GB in 5 s: runaway CONFIRMED; every other in-flight
  game replayed alone peaks <= 0.7 GB). Engine mechanism (5e0e63298d, gdb + MTG_PB_LAZY_MAT_TRACE=1):
  `TurnSolver::SolveWithLookahead`'s IdlePassMissing branch (TurnSolver.cpp ~134613) calls `PbLazyMaterialize` to append
  the idle pass and materialises an **8,239,796-entry** lazy put-back/look-top/Ponder fan, inside
  `RolloutPreCombatSolve` (horizon rollout). Needs an engine fix + new freeze; NOT applied to this run. Report to USER.
* **The fix for this run:** `$R/QUARANTINE.json` (2 cells, both arm a merfolkturns gi 16); `pool.py` puts them in
  `skip_games`; `chain.sh` accepts an ingest INCOMPLETE by exactly the arm's quarantined count
  (`passN/quarantined.json`) and, when only quarantined cells remain, writes **`$R/QUARANTINE_ONLY`** (not ALL_DONE) and
  exits. At that point: nothing more to run for them on this freeze (they cannot be played under the cap); either
  report them as unplayed cells at assembly, or decide with the parent/USER (e.g. a run with a raised cap alone on the
  box if one of them turns out to fit; 5e0e63298d does not: > 24 GB in 40 s). Then the chain must still produce
  ALL_DONE for the a3 waiter: simplest is `echo <N> > $R/ALL_DONE` by hand once QUARANTINE_ONLY is reached (state in
  the status file that the quarantined cells are excluded), or launch (a3) by hand per its waiter.
* Scripts committed under `logs/control-mode/ee_replay_v4_scripts/` (+ `ee-v2-abc-pool.py` / `ee-v2-abc-chain.sh` =
  the live pool.py / chain.sh). Built but OFF: `POOL_HEAVY_DRIP` (deck-wide in-flight cap via the condemnation drip,
  verified byte-identical .wins).
* **On another abort:** `python3 $R/memtest/probe_abort.py <N> 4 8 [deck ..]` (replays every in-flight game alone, 8 at
  a time, cap 4 GB each, prints peaks) -> add the culprit to QUARANTINE.json -> `bash $R/recover.sh <N> rsscap` (split
  + partial ingest + STOPPED aside) -> `setsid nohup bash $R/chain.sh <N+1> > $R/chain<N+1>.out 2>&1 < /dev/null &`, real
  pid from the `chain start at pass` line of `$R/chain.log` into `$R/chain.pid` -> check the a3 waiter: if
  `ee_replay_a3/WAITER_EXIT` exists, move it aside and re-arm it (procedure below); if the old waiter is still alive
  (recover.sh can rename STOPPED inside its 60 s poll), do NOT start a second one.
* **Running now:** chain **pid 653590** (pass 5, launched 02:52:36 UTC Dec 4, batch pid 654317: 63,912 jobs; a 204,488 / b 40,646 / c 40,546 cells); a3
  waiter **pid 597557**. `$R/wait_any.sh 110 <markers..>` is a waiter that also logs batch RSS every 5 min to
  `$R/rss_watch.log`.
* **Costs:** pass 3 ~40 box core-h (6,577 cells), pass 4 ~89 box core-h (20,555 cells; 22% of its model cost in 3.7 h).
  Total spent ~633 box core-h, ~135k of ~874k cells in the cache. **Projection (rough):** pass 5 ~13-16 h (ends ~Dec 4
  16:00-19:00 UTC), then the deferred passes (a ~369k, b/c ~34.5k each) ~15-25 h: ALL_DONE ~Dec 5 midday to Dec 6;
  total ~1,400-2,200 box core-h (2.2-3.4x the 639 plan); the coordinator's earlier 3.5-4x / Dec 6-7 is the outer bound.
  Refine from pass 5's heartbeat-era progress (model-cost fraction of finished jobs in `passN/weights_orig.json`).
* The open USER question (keep / trim (a) to ee50 / cap chain) is unchanged; default KEEP.
* Probes finished: 7ed2e34225 gi 16 alone CONFIRMED runaway (8.4 GB at ~305 s, cap hit); all 37 pass-4 in-flight
  fivecolour games <= 0.23 GB alone (`memtest/probe_pass4/summary.txt`).

## Done (commits on feature/control-mode, all pushed)
* `3ecd4fb5d` v4 freeze + launch checkpoint; `88c2aa996` pass 1 abort + interleave fix + re-plan; `85bdae594` pass 2
  abort + `same_seed_inflight` fix + `ee-v2-abc-compare.py`.
* **Freeze v4:** src tree `1097c7d98be3dfcc6babde60f78e77e7ee62ad42` (= HEAD:src at a1915d1c4), binary
  `build/frozen/control-mode/1097c7d98be3/mtg` (PGO+LTO, sha256 `58b63760f39d`), cards.json `001f68b765ca`,
  heuristic_defaults.env `3892412d1722`. `logs/control-mode/mapping-v4/freeze.json`, `mapping.current` -> mapping-v4.
  Launcher `build/scratch/control-mode/ee_replay/launch_pass_v4.sh` (copy of v3's; committed copy
  `logs/control-mode/launch_pass_v4.sh`).
* **Baseline check (V10 PASS):** re-recorded 200 EE games + baseline40 in one pooled batch (`v4prep/baseline40`, 9.0 min):
  EE `.wins` byte-identical to v3 (W mean 6.610), `[ctrl-sched]` lines identical; `logs/control-mode/baseline40-v4`
  2600 / 2600 digests identical to baseline40-v3. Schedules `logs/control-mode/schedule/v4/Enchanted_Evening{,.bodies}.json`
  identical to v3's except `source`.
* **Plan** (`v4prep/plans/`, MEASURED v1 model): (a) 200x20 full+without 688,675 cells, cap none 505.9 vs chain 344.8
  (1.47x); (b) / (c) ee50x20 full 92,575 cells each, 66.6 vs 44.0 (1.52x): **cap none for every arm**. Package 639.1
  core-hours (26.6 h); handoff-factor range ~639 .. ~1,377.

## Running NOW (do not kill; it is this work's own run, but restarting loses in-flight jobs)
* Chain `build/scratch/control-mode/ee_replay_v4/chain.sh 3`, **pid 576934** (`$R/chain.pid`), log `$R/chain.log`
  (R = `build/scratch/control-mode/ee_replay_v4`). Per pass: make --defer per open arm -> `pool.py pool` -> launch ->
  wait -> `pool.py split` -> ingest each arm. Markers: `$R/ALL_DONE` (every arm's make = 0 cells), `$R/STOPPED` (failed
  pass / ingest), `$R/HOLD` pauses between passes. `$R/LAST_PASS` = last fully ingested pass.
* **Pass 3**: launched 21:18:02 UTC, batch **pid 577286**, dir `$R/pass3`, DONE marker `$R/pass3/DONE`; cells a 217,914 /
  b 42,145 / c 42,024 (includes pass 2's unrun cells); first heartbeat 24/24, RSS 4.2 GB.
* Wait with a `run_in_background` waiter: `while [ ! -f $R/pass3/DONE ] && [ ! -f $R/STOPPED ]; do sleep 60; done`
  (or `kill -0 577286`), never `pgrep -f`. Check the heartbeat / `rss-cap` lines in `$R/passN/batch.err`.

## The two RSS-cap aborts (what each cost)
* **Pass 1** (00:02 -> 13:36 UTC, DONE=137): `rss=36.14G EXCEEDS the cap 36.00G` with all 24 workers on arm (a)
  merfolkturns cells (1,140 jobs at three identical model weights, real cost ~3.8x the model, so they arrived as one
  block). ~324 box core-hours vs 291.7 in completed jobs; 10,599 / 75,294 jobs finished; ingested a 60,501 / b 12,465 /
  c 12,465 cells. Fix: `pool.py` spreads merfolkturns + extraturns jobs by cumulative model cost.
* **Pass 2** (13:40 -> 21:15 UTC, DONE=137): `rss=36.10G`; 16 merfolkturns games in flight (13 gi 0, 45-919 s, ~2 GB
  each) + 8 snow. ~180 box core-hours vs ~125 in completed jobs; 2,720 jobs; ~22k cells ingested (a 19,205 / b 1,557 /
  c 1,544). Fix: `same_seed_inflight: 4` on every merfolkturns / extraturns job (runner's per-(deck, seed) in-flight
  cap; all merfolkturns gi 0 games of every key and arm share one key) + heavy jobs spread over the first half of the
  queue (`POOL_HEAVY_SPAN` 0.5). 24 workers kept.
* In both, the in-flight jobs are lost (`.wins` are written per FINISHED job) and re-run at the front of the next pass;
  nothing is dropped: the next `make --defer` re-collects every unrun cell. **Next fallback if pass 3 aborts:** fewer
  workers for that pass only (record why and the count), e.g. relaunch with a manual `--threads` launcher copy, or
  `POOL_HEAVY_SEED_INFLIGHT=2`.
* Recovery from a STOPPED (what I did twice): `python3 $R/pool.py split $R N a b c`; ingest each `$R/<arm>_passN`
  (`--mapping-dir logs/control-mode/mapping-v4 --consumers "Enchanted Evening"`; "INCOMPLETE run" is expected) and write
  its last line to `<arm>_passN/INGESTED_PARTIAL`; `mv $R/STOPPED $R/STOPPED.passN-<why>` (never rm); re-arm the a3 waiter
  (below); `setsid nohup bash $R/chain.sh <N+1> > $R/chainN+1.out 2>&1 < /dev/null &` and write its pid to `$R/chain.pid`.

## The coordinator's a3 waiter (re-arm after every STOPPED)
`build/scratch/control-mode/ee_replay_a3/waiter.sh` launches a swings=3 arm when `ee_replay_v4/ALL_DONE` appears and
EXITS if `ee_replay_v4/STOPPED` appears. Current pid **576743** (`ee_replay_a3/waiter.pid`). After recovering from a
STOPPED: `mv ee_replay_a3/WAITER_EXIT` aside (e.g. `WAITER_EXIT.<hhmm>`), then `setsid nohup bash
/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3/waiter.sh >
/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3/waiter.out 2>&1 < /dev/null &`, and write the real
pid to `waiter.pid` from the `start (pid N)` line of `ee_replay_a3/waiter.log` (never `pgrep -f`).

## Costs so far
| pass | cells made (a / b / c) | box core-h | completed-job core-h | wall | outcome |
|---|---|---|---|---|---|
| 1 | 256,545 / 52,520 / 52,520 | ~324 | 291.7 | 13 h 34 min | RSS-cap abort; 85,431 cells ingested |
| 2 | 232,479 / 43,407 / 43,273 | ~180 | ~125 | 7 h 35 min | RSS-cap abort; ~22.3k cells ingested |
| 3 | 217,914 / 42,145 / 42,024 | running | | from 21:18 UTC | |
* Finished cells cost **1.42x** the v1 model in pass 1 (hinata 4.25, merfolkturns 3.79, extraturns 2.08, beasts 1.72,
  melira 1.51, snow 1.43 ... gods 0.40), 1.63x over passes 1-2. 107.7k of the ~874k planned cells are in the cache.
* **Coordinator's projection: total ~3.5-4x the plan, finishing ~Dec 6-7.**

## OPEN QUESTION for the USER (surface it; default = KEEP, nothing waits on it)
Total projected ~3.5-4x the 639 core-hour plan (finish ~Dec 6-7). Options: **keep** (default, the full package as
briefed); **trim (a)'s remaining passes to ee50** (a 50-game headline: se ~1.9x, but (a)-(b)-(c) stay paired on ee50);
**cap chain** (not recommended: none/chain was 1.18-1.52x, below the 2x switch rule, and switching mid-run mixes caps).

## Remaining, in order
1. Wait for pass 3 (DONE); the chain then runs passes 4, 5, ... until ALL_DONE. Heartbeat check within 10 min of each
   pass (near 24/24), `free -g` before each (the chain logs it). After each pass add its row to the status file.
2. On any STOPPED: recover as above (fallback: fewer workers), re-arm the a3 waiter.
3. At ALL_DONE, per arm X in a, b, c: `python3 scripts/control_replay.py assemble --schedule
   logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json --baseline-dir logs/control-mode/baseline40-v4
   --mapping-dir logs/control-mode/mapping-v4 --cap none --gauntlet-seeds 20 <arm args> --out
   logs/control-mode/ee-v2-X-results.json` (arm args: a `--ctrl-block rule --ctrl-attack hold`; b `--games-subset
   logs/control-mode/subsets/ee50.json --no-without --ctrl-block rule --ctrl-attack all`; c same subset `--no-without
   --ctrl-block none`), then `report <results> --out ee-v2-X-report.txt --json ee-v2-X-report.json`, and `se-cost` on (a).
4. Comparisons with `logs/control-mode/ee-v2-abc-compare.py <new> <old> --labels N O --out .. --json ..` (verified: it
   reproduces 14.10's d-vs-v1 numbers): (a) vs (d) `logs/control-mode/ee-v2-d-results.json` (v3, 5.822); (a) vs v1 at 20
   seeds `build/scratch/control-mode/v3prep/v1-20seeds-results.json` (5.997); (b) vs (a) and (a) vs (c) (pairs only the
   ee50 games automatically).
5. Report: COST (per pass and per arm: cells, core-hours, wall vs plan; blocking per-cell factor vs v1's model; memory
   peaks and the two aborts); QUALITY (E and per-deck E_d with se for (a) vs (d) 5.822 and v1@20 5.997; the without rows,
   -blocker especially; (b)-(a), (a)-(c) on ee50; decks blocking moves most; Wave policy choice); V-checks that apply
   (V6 screened cells as `ee-v2-d-v6.py` did, V10 done, V12). Dated section **14.11** in
   `docs/design/control-mode-stage2-report.md`; commit + push feature/control-mode.

## USER rulings 2026-12-02 (verbatim, from the brief)
- On the v2 scope: "For now 1 is fine. This is the work the computer is primarily dedicated to and I would like to get some real data out of it."
- On gauntlet-given creatures blocking for us: "Yes, it should be this way."
- On pumps before blocks: "This one is trickier. The "correct" way to handle it for real games is pumps happening after blocking as long as they are instant speed, but given that we have clairvoyance going on we might be able to let this slide."
- On the hold-back rule: "... We don't want to be attacking like this for more than 2 turns usually." It is now built as a clock with 2 swings. An open USER question is whether to allow 3; keep 2.
- "Right, it makes sense then to prioritize both blocking and re-ranking, because Wave is the best control card we have in this mode."
- Also (from the brief): "This is the work the computer is primarily dedicated to and I would like to get some real data out of it. i.e. How expensive is this, how well does it work etc."

## Notes
* No `CronCreate` tool was available to this agent, so no 2-hourly status timer was set for the 12:30-20:00 UTC
  window; ~110-minute `run_in_background` waiters were the watch. The parent should own that timer.
* Hard rules: one big process under BOX.lock (the launcher takes it); no `timeout`; no `cd X && ...`; no `rm` on
  variable paths; scratch under `build/scratch/control-mode/ee_replay_v4/`; summaries under `logs/control-mode/`.
