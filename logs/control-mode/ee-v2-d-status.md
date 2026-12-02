# Arm (d) v3 replay: status / checkpoint (2026-12-02)

**DONE 2026-12-02 23:45 UTC.** Results: design doc `control-mode-stage2-report.md` section 14.10; E 5.822 +- 0.096 vs
v1 at 20 seeds 5.997 +- 0.099 (paired -0.175 +- 0.041). V6 390 / 390 PASS.

Arm (d) = the clean v1 bridge: 200 EE games x 20 gauntlet seeds, the NO-BODIES schedule, full only (`--no-without`), no
`--ctrl-block`, `--cap none`. Compare with v1 cut to 20 seeds (chain E 5.997 +- 0.099 re-assembled here; se-cost 5.998).

## Freeze v3
* feature/control-mode `20f38eec3`, src tree `a732552e364138c79ffe54de21b6c0f2cc9f3f3c`.
* Binary `build/frozen/control-mode/a732552e3641/mtg` (PGO+LTO byte copy of build/PGO, sha256 `d797606ce9b3`).
* cards.json `001f68b765ca` (differs from v2's `c395111e420f`: the evasion card data, 3997c6fb2);
  heuristic_defaults.env `3892412d1722` (same as v1 / v2).
* `logs/control-mode/mapping-v3/freeze.json`; `mapping.current` -> `logs/control-mode/mapping-v3`.
* Launcher `build/scratch/control-mode/ee_replay/launch_pass_v3.sh` (copy of v2's: FROZEN / FREEZE, and
  `MTG_RSS_CAP_GB` default 36 exported).

## Re-record + baseline (done)
* `build/scratch/control-mode/v3prep/baseline40` (66 jobs, 2,800 games, EE job first), 15:13:48 -> 15:24:07 UTC, 10.3 min.
* EE control games: 200 / 200 digests and W identical to v2 (W mean 6.610).
* `logs/control-mode/baseline40-v3`: V10 2600 / 2600 per-game digests identical to baseline40-v2.
* Schedules `logs/control-mode/schedule/v3/Enchanted_Evening.json` (no bodies) and `.bodies.json` (`--bodies
  --body-merge animating`): effects identical to v2's.

## Plan (arm d, 200 x 20, full only; MEASURED model from v1's passes 1-5)
* cap none 145.74 core-hours (6.07 h at 24); cap chain 102.88 (4.29 h): 1.42x < 2x -> **cap none** for every pass.
* Range with the ctrl-block-fix arm-(c) calibration (0.83x seed-reweighted .. 1.71x equal-weight) and defer cpu ~0.985:
  ~119 .. ~245 core-hours.
* Plans: `build/scratch/control-mode/v3prep/plans/d20_{none,chain}.txt`.

## Passes (R = build/scratch/control-mode/ee_replay_v3)
| pass | cells | launched | DONE | cpu core-h | wall |
|---|---|---|---|---|---|
| d_pass1 (--defer) | 74,127 (122,863 deferred) | 15:25 UTC | 19:45 UTC, DONE=0, 24/24 heartbeat throughout | 90.15 | 4 h 20 min |
| d_pass2 (--defer) | 48,035 (47,408 deferred) | 19:47 UTC | 22:11 UTC, DONE=0, 24/24 | 56.76 | 2 h 24 min |
| d_pass3 (--defer) | 29,888 (11,994 deferred) | 22:12 UTC (waited on BOX.lock to 22:32) | 23:21 UTC, DONE=0, 24/24 | 19.13 | 49 min batch |
| d_pass4 (--defer) | 7,927 (3,786 deferred) | 23:21 UTC | 23:33 UTC, DONE=0 | 4.46 | 12 min |
| d_pass5 (--defer) | 1,975 (1,811 deferred) | 23:34 UTC | 23:39 UTC, DONE=0 | 2.12 | 5.5 min |
| d_pass6 | 1,811 | 23:39 UTC | 23:44 UTC, DONE=0 | 1.97 | 5 min |
| **total** | **163,763** | | make d_pass7 = 0 cells: COMPLETE | **174.6** | 7 h 56 min of batches |

After pass 1: the v1 model projected 84.5 core-hours for pass 1's cells (actual 1.07x). Re-plan `--cost-from d_pass1`
(`v3prep/plans/d20_{none,chain}_p1.txt`): remainder cap none 90.34 vs chain 70.06 (1.29x) -> cap none kept.

Loop: `make $R/d_passN --schedule logs/control-mode/schedule/v3/Enchanted_Evening.json --baseline-dir
logs/control-mode/baseline40-v3 --mapping-dir logs/control-mode/mapping-v3 --cap none --gauntlet-seeds 20 --no-without
--defer` -> `launch_pass_v3.sh $R/d_passN` -> `ingest $R/d_passN --mapping-dir logs/control-mode/mapping-v3 --consumers
"Enchanted Evening"`, until make reports 0 cells. Then assemble / report into `logs/control-mode/ee-v2-d-*`.
