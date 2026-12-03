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
| pass1 | 256,545 / 52,520 / 52,520 = 361,585 | 432,130 / 40,055 / 40,055 | 00:02 UTC | | | |
