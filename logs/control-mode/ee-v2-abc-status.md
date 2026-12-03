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
| pass3 | 217,914 / 42,145 / 42,024 = 302,083 (incl. pass 2's unrun cells) | | 21:18 UTC, pid 577286, heartbeat 24/24 | | | |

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
