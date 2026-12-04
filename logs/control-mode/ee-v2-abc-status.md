# Arms (a) (b) (c) v4 replay: status / checkpoint (2026-12-03)

**RUNNING.** The blocking arms of the v2 package on the v4 freeze, pooled into ONE batch per pass.

* (a) 200 EE games x 20 gauntlet seeds, bodies schedule, full + without, `--ctrl-block rule --ctrl-attack hold` (the
  headline: blocking + the hold-back CLOCK, 2 swings).
* (b) ee50 x 20, full only (`--no-without`), `--ctrl-block rule --ctrl-attack all` (attack-all upper bound).
* (c) ee50 x 20, full only, `--ctrl-block none` (bodies present, never block).
* All: `--cap none`, `--gauntlet-seeds 20`, body copy `evasion` (default), fold off, `--defer`.

## Freeze v4
* feature/control-mode `a1915d1c4`, src tree `1097c7d98be3dfcc6babde60f78e77e7ee62ad42` (= v3 + the hold-back clock
  rule, keyword audit, attack pin + pump census: 67313fcbf..9deb58da2).
* Binary `build/frozen/control-mode/1097c7d98be3/mtg` (PGO+LTO, sha256 `58b63760f39d`), cards.json `001f68b765ca`,
  heuristic_defaults.env `3892412d1722` (both identical to v3's). SRC_TREE == `git rev-parse HEAD:src`.
* `logs/control-mode/mapping-v4/freeze.json`; `mapping.current` -> `logs/control-mode/mapping-v4`.
* Launcher `build/scratch/control-mode/ee_replay/launch_pass_v4.sh` (copy of v3's, FROZEN / FREEZE edited).

## Re-record + baseline (done)
* `build/scratch/control-mode/v4prep/baseline40` (66 jobs, 2,800 games, EE job first, manifest byte-equal in jobs to
  v3's), 23:50:31 -> 23:59:33 UTC, 9.0 min.
* EE control games: `enchanted_evening__ctrl.wins` byte-identical to v3's (200 / 200 W and digests; W mean 6.610);
  `[ctrl-sched]` lines identical (2,534).
* `logs/control-mode/baseline40-v4`: **V10 2600 / 2600 per-game digests identical to baseline40-v3**. The hold-back
  clock is engaged only at `ctrl_block != 0`, so goldfish play does not move: nothing to explain.
* Schedules `logs/control-mode/schedule/v4/Enchanted_Evening.json` (no bodies) and `.bodies.json` (`--bodies
  --body-merge animating`): identical to v3's except the `source` field.

## Plan (MEASURED model from v1's passes 1-5, `--cost-from ee_replay/pass1..5`; plans `v4prep/plans/`)
| arm | cells needed | cap none | cap chain | none / chain | rule -> |
|---|---|---|---|---|---|
| (a) 200 x 20, full + without | 688,675 | 505.88 (21.1 h) | 344.83 | 1.47x | cap none |
| (b) ee50 x 20, full | 92,575 | 66.63 (2.8 h) | 43.97 | 1.52x | cap none |
| (c) ee50 x 20, full | 92,575 | 66.63 (2.8 h) | 43.97 | 1.52x | cap none |
| **total** | **873,825** | **639.1 (26.6 h at 24)** | 432.8 | | |

Cost range with the ctrl-block-fix calibration (`ctrl-block-fix-handoff2.md`: (a) 1.03x seed-reweighted .. 2.23x
equal-weight, (c) 0.83x .. 1.71x; defer cpu 0.991 (a) / 0.985 (c); (b) taken as a-like):
(a) ~516 .. ~1,118; (b) ~68 .. ~147; (c) ~55 .. ~112; **total ~639 .. ~1,377 core-hours (26.6 .. 57.4 h at 24)**.
Arm (d) for reference ran 1.20x its v1-model plan.

## Passes (R = build/scratch/control-mode/ee_replay_v4)
Driver: `$R/chain.sh <first pass>` (pid in `$R/chain.pid`, log `$R/chain.log`): per pass, `make --defer` per open arm
into `$R/<arm>_passN`, `pool.py pool` (job names prefixed `XA__` / `XB__` / `XC__`, since job names are per key and
collide across stamps) into `$R/passN`, `launch_pass_v4.sh $R/passN`, wait (`kill -0` on the batch pid, then DONE),
`pool.py split` (each arm dir gets its own un-prefixed .wins symlinks, batch.out, batch.err, DONE), `ingest` each arm
(`--consumers "Enchanted Evening"`). Ends with `$R/ALL_DONE` when every arm's make reports 0 cells; `$R/STOPPED` on a
failed pass / ingest. `touch $R/HOLD` pauses it between passes.

| pass | cells (a / b / c) | deferred (a / b / c) | launched | DONE | cpu core-h | wall |
|---|---|---|---|---|---|---|
| pass1 | 256,545 / 52,520 / 52,520 = 361,585 | 432,130 / 40,055 / 40,055 | 00:02 UTC | **13:36 UTC, DONE=137: ABORTED by the 36 GB RSS cap** (24/24 heartbeat until then) | 291.7 (finished jobs) | 13 h 34 min |
| pass2 | 232,479 / 43,407 / 43,273 = 319,159 (incl. pass 1's unrun cells) | | 13:40 UTC | **21:15 UTC, DONE=137: ABORTED by the RSS cap again** (24/24 until then) | ~182 delivered (finished jobs: see ingest) | 7 h 35 min |
| pass3 | 217,914 / 42,145 / 42,024 = 302,083 (incl. pass 2's unrun cells) | | 21:18 UTC, pid 577286, heartbeat 24/24 | **22:58 UTC, DONE=137: ABORTED by the RSS cap a third time** (7.2 GB at 22:55 -> 36.0 GB at 22:58) | ~40 box core-h; 6,577 cells ingested (a 5,686 / b 463 / c 428) | 1 h 40 min |
| pass4 | 213,951 / 41,718 / 41,632 = 297,301 (1 quarantined cell held out of (a)) | a 369,383 / b 34,500 / c 34,495 | 23:04 UTC, pid 599162 (chain pid 598565), 24/24 on all 21 heartbeats, RSS 4.6-11.8 GB | **Dec 4 02:48 UTC, DONE=137: RSS-cap abort #4** (9.7 GB at 02:42 -> 36.1 GB) | ~89 box core-h; 20,555 cells ingested (a 17,708 / b 1,428 / c 1,419), 22% of the pass's model cost done | 3 h 44 min |
| pass5 | (see chain.log; 2 quarantined cells held out of (a)) | | Dec 4 ~02:52 UTC, chain pid 653590 | | | |

**Pass 4 abort (Dec 4 02:48 UTC) -- a SECOND runaway game, same deck and gi.** RSS stayed 4.6-11.8 GB for 3.7 h,
then 9.7 GB (02:42) -> 27 GB -> 36.1 GB (02:48). In flight: merfolkturns **7ed2e34225 gi 16 at 913 -> 977 s** (the only
long game), 4 merfolkturns gi 0 (~0.7 GB each alone) and ~19 fivecolour games (1-42 s; all 37 in-flight fivecolour games of both snapshots replayed alone: <= 0.23 GB
each, `memtest/probe_pass4/summary.txt`). 7ed2e34225 gi 16 alone (cap 8 GB): swings 1.5 -> 4.5 GB in its first 200 s,
then at ~300 s jumps 4.5 -> 8.4 GB in 5 s and hits the 8 GB cap (`memtest/r_merfolkturns_7ed2e3_gi16_cap8/`): **runaway CONFIRMED**, the
5e0e63298d gi 16 pattern. Quarantined (`QUARANTINE.json` now 2 cells, both arm (a) merfolkturns gi 16).
`recover.sh 4 rsscap` at 02:48, chain relaunched at pass 5 at 02:51 (box idle ~3 min).
* The a3 waiter (pid 597557) did NOT exit this time: recover.sh renamed STOPPED 34 s after it appeared, inside the
  waiter's 60 s poll. A duplicate I started (653665) was killed; 597557 is the live waiter.
* **Risk going forward:** merfolkturns gi 16 is where both runaways live (same seed 8100017; the engine defect is the
  lazy-fan materialisation in SolveWithLookahead's IdlePassMissing branch, see below). Other keys' gi 16 games have
  finished normally (40-90 s), so the quarantine stays per cell. If another pass aborts with a merfolkturns gi 16 game
  in flight, quarantine it the same way: `python3 memtest/probe_abort.py <N> 4 8 [deck..]` replays every in-flight
  game alone and prints each one's peak (fast for short games), and `memtest/runaway.sh <tag> <cap>` traces one game's
  RSS.

**Pass 3 abort (22:58 UTC) -- ROOT CAUSE FOUND: ONE RUNAWAY GAME, not the heavy decks' normal games.** The batch RSS
was 6-7 GB all pass (`rss_watch.log`), then went 7.2 -> 27.5 GB in ~2 min and 27.5 -> 36.0 GB in 50 s. Re-playing every
game in flight at the abort ALONE (1 thread each, `memtest/`, frozen binary) gives peak RSS: snow gi 2 / 6 / 8 / 10
0.05-0.33 GB, merfolkturns gi 10 0.08 GB, gi 14 (b8fabbf959, 196 s) 0.17 GB, gi 0 (8aeecf6808, 6.5 min, stopped at
round 8) <= 0.66 GB -- and **merfolkturns 5e0e63298d gi 16 (arm a): 0.2 GB at 20 s -> 23.9 GB at 40 s, ~1.3 GB/s,
alone.** That game was in flight at ALL THREE aborts (pass 1 at 141 s, pass 2 at 160 s, pass 3 at 164 s; slower in the
pool than alone), so no scheduling fix could ever have saved those passes: the 4-per-seed cap and the interleave were
treating a symptom. (The earlier "~2 GB per merfolkturns gi 0 game" estimate was this one game's memory spread over
the in-flight list.)
* **Mechanism** (gdb backtrace + `MTG_PB_LAZY_MAT_TRACE=1`, print-only): `TurnSolver::SolveWithLookahead`'s
  IdlePassMissing branch (TurnSolver.cpp ~134613, "the pass is appended and SCORED like any candidate") calls
  `PbLazyMaterialize(candidates, pb_lazy)` to append the idle pass after every plan, and that materialises a lazy
  put-back / look-top / Ponder fan of **8,239,796 entries** (real 552) as full `Plan` objects -- called from
  `RolloutPreCombatSolve` in the horizon rollout (`FSLineWin -> SimulateToEnd`). An ENGINE defect on the v4 freeze; a
  fix (append the pass without materialising the lazy fan) needs a new binary, so it is NOT applied to this run.
* **Fix for this run (scheduling only, cannot recur for this game):** `$R/QUARANTINE.json` lists the cell
  (arm a, merfolkturns, key 5e0e63298d, gi 16); `pool.py` adds it to that job's `skip_games` (never enqueued), so the
  job's other 9 cells now finish and ingest; `chain.sh` accepts an ingest that is INCOMPLETE by exactly the arm's
  quarantined count (`passN/quarantined.json`), and when only quarantined cells remain it writes `$R/QUARANTINE_ONLY`
  (NOT ALL_DONE, so the a3 waiter does not fire) and exits. That cell cannot be played on this box at this freeze
  (alone it passes 24 GB in 40 s): at assembly it is reported as unplayed (1 of (a)'s 688,675 cells).
* Any FURTHER runaway game would abort a pass the same way; the recovery is now mechanical: replay the in-flight list
  alone with `memtest/runaway.sh <tag> <cap>` (single-game manifests from `memtest/mk.py`), add the culprit to
  QUARANTINE.json, `recover.sh <N> rsscap`, relaunch the chain.
* Kept: `same_seed_inflight 4` and the cost interleave (harmless). Built but OFF (`POOL_HEAVY_DRIP=0`): a deck-wide
  heavy cap through the condemnation drip (one shared "cell", `condemn` max_game_sec 1e9 so nothing can ever be
  condemned, never_condemn_depth -1); verified byte-identical .wins against a plain manifest (`memtest/plain` vs
  `memtest/cell`, 4 jobs incl. a snow one). Not needed now that the cause is known.
* Recovery at 22:59: `recover.sh 3 rsscap` (split + partial ingest, STOPPED -> STOPPED.pass3-rsscap), a3 waiter
  re-armed (pid 597557), chain relaunched at pass 4 23:03 (box idle 6 min).

**Pass 2 abort (21:15 UTC).** `rss=36.10G EXCEEDS the cap`: 16 merfolkturns games in flight (13 of them gi 0, running
45-919 s) + 8 snow. The cost-spaced interleave (pass 2's fix) evens the ARRIVAL of merfolkturns jobs but cannot bound
the pile-up of their long gi 0 games (real cost ~3.8x the model; slow-game mean gi 0 222 s, gi 16 118 s, gi 10 71 s).
Partial ingest: a 19,205 / b 1,557 / c 1,544 cells (pass 2's front was the expensive hinata / snow keys). Remaining
heavy games at that point: merfolkturns gi 0 257 (a) + 69 (b) + 69 (c), extraturns gi 10 387 (a) + 37 + 37.
**Fix, 24 workers kept:** every merfolkturns / extraturns job carries `same_seed_inflight: 4`, the batch runner's
per-(deck, seed) in-flight cap (BatchRunner.cpp `Job::same_seed_inflight`; built for "a hard seed holding gigabytes":
a parked game waits while the other workers take other work; scheduling only). All merfolkturns gi 0 games of every
key and arm share one (deck, seed), so at most 4 of them run at once (~8 GB); the gi 0 chain is ~395 x ~250 s / 4 ~ 7 h.
The heavy jobs are spread over the first half of the queue (`POOL_HEAVY_SPAN` 0.5), so that chain starts early rather
than forming the tail. Next fallback if this still aborts: fewer workers for the pass, recorded here. The coordinator's
a3 waiter exited on the STOPPED marker again and was re-armed per its instructions (pid 576743).

**Pass 1 abort (2026-12-03 13:36 UTC).** `[rss-cap] mtg: rss=36.14G EXCEEDS the cap 36.00G`, after 50 warning lines
(first at 27.2 GB): all 24 workers were on arm (a) Merfolk Turns cells (gi 0 games 1-11 min, ~1.5 GB each). Cause:
the batch takes jobs strictly in weight order, and arm (a)'s 1,140 merfolkturns jobs share three v1-model weights
(the model underrates them ~3.8x), so they reached the workers as one contiguous block. Not the OOM killer: the
engine's own guard, as designed. 10,599 / 75,294 jobs had finished; `.wins` are written per finished job, so the
finished cells are intact and were ingested (a 60,501 / b 12,465 / c 12,465 cells, `INGESTED_PARTIAL` in each arm
dir); the unfinished jobs' cells come back automatically in pass 2's `make --defer` (no cell dropped).
**Fix, concurrency kept at 24:** `pool.py` now spreads the jobs of the memory-heavy decks (merfolkturns, extraturns:
`POOL_HEAVY`) evenly through the queue by the CUMULATIVE model cost of the other jobs (a time proxy; spacing by job
count would bunch them in the cheap LPT tail), then renumbers the weights by position (order cannot change a
result; original weights in `passN/weights_orig.json`). If a pass aborts on memory again, the next fallback is fewer
workers for that pass, recorded here. `pool.py split` also now copies `launch.txt` / `batch.pid` into each arm dir
(ingest refuses a run without them; the chain would have stopped there).

**Re-plan after pass 1** (`v4prep/plans/*_p1.txt`, `--cost-from` each arm's partial pass-1 dir, which measures only
the 15-16 decks that ran): remainder (a) cap none 413.2 vs chain 348.8 (1.18x), (b) 34.2 vs 30.1, (c) 32.5 vs 28.9:
**cap none kept** for every arm. Better projection, per-deck actual / v1-model on pass 1's finished jobs: overall
**1.42x** (hinata 4.25, merfolkturns 3.79, extraturns 2.08, beasts 1.72, melira 1.51, snow 1.43, fivecolour 1.20,
cyclone 1.17, stuffy 1.11, pd 1.09, landfall 1.08, shadowborn 0.83, mazesend 0.64, edf 0.57, worldfire 0.44, gods
0.40). Pass 2 projects to 285-309 core-hours (11.9-12.9 h at 24; its v1 model is 190.3). **Package total projected
~639 x 1.42 = ~910 core-hours (~38 h at 24)**, inside the planned range ~639 .. ~1,377.

## Downstream waiter (coordinator's; carry into any handoff)
`build/scratch/control-mode/ee_replay_a3/waiter.sh` (pid in its `waiter.pid`) launches a swings=3 arm when
`ee_replay_v4/ALL_DONE` appears, and EXITS if `ee_replay_v4/STOPPED` appears. Pass 1's RSS-cap STOPPED made it exit at
13:37; the coordinator re-armed it (pid 504514). **After recovering from any future STOPPED** (rename the marker
aside, never rm): `mv` `ee_replay_a3/WAITER_EXIT` aside, then `setsid nohup bash
/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3/waiter.sh >
/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3/waiter.out 2>&1 < /dev/null &`, and write the
real pid to `waiter.pid`, taken from the `start (pid N)` line of its `waiter.log` (never `pgrep -f`).
