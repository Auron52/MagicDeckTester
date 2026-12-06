# Keep Mana -- suite admission (Stage 5j) + full-size 5c2 (2026-12-06, admission agent)

Worktree `.claude/worktrees/keepmana`, branch `keepmana-analysis` (LOCAL, not pushed). src tree 272f35dd3 throughout,
Release binary, cores 0-5 / 6 threads, MTG_PGO=0. Host shared with the other container (load ~30).

## 1. Rows (commit 2e7d82d27)
`logs/keepmana/rows.patch` applied as drafted (all three tiers, P5 ENTRY shape, `keepmana2hg` smoke/regression
canary). Comments re-dated to the 2026-12-06 admission (drafted 2026-12-03; admitted at 1.99x Hinata). "No keep
table / value leaf yet" is still true and was kept.

## 2. Unbudgeted backstop rows (commit 4e7e6ca18)
Screen: 28 blocks (30001..30541 step 20) x 3 games x {d3, d5}, budget 0, abandon_units 2,000,000,
MTG_SLOW_GAME_MS=5000, 6 workers (`logs/keepmana/admission/bs.{out,err}`). Budget-0 play is DEGENERATE on this deck:
118 of 168 games over 5 s, 6 d5 games hit the 2M-unit cap (111-172 s). Blocks whose first game is under 5 s at both
depths: 30181, 30201, 30221, 30241, 30441; only 30221 has its first TWO games under 5 s.
- REGRESSION: `keepmana 3|5 30221 2 0`. OVERNIGHT: `keepmana 3|5 30201 1 0` and `keepmana 3|5 30181 1 0`.
- In the tier run they took 1.4-2.8 s per row, none abandoned.

## 3. suite_cost.json (commit 1cb9d3325)
Recorded from the same-run gate `build/scratch/kmint/gate/gate.out` (Keep Mana + Hinata, regression shapes, one
pooled run), through `suite_gate.measure()` on that log: keepmana 18,570.6 ms/game (worst keepmana2hg_regression_d5_b20;
std d5 pooled 14,203; d3 6,873), total 2,364.6 core-s over 4 jobs (the gate run had no d0 row). Hinata in the same run:
9,311.5 ms/game -> **1.99x**. Hinata's cached entry (7,006.6, from an earlier full measure-all) left untouched, as the
Clerics admission did; against that cached figure `--cost --no-run` would read 2.65x, also a pass.

## 4. Tiers + GT (commit 79c75b732)
ONE pooled run: `THREADS=6 MTG_PGO=0 taskset -c 0-5 bash test/regression.sh --smoke --regression --overnight
--deck=keepmana,keepmana2hg` (`logs/keepmana/admission/tiers.out`). Batch makespan 54m37s, tier wall 57m29s.
ALL PASS: smoke 4 new, regression 7 new, overnight 13 new, 0 changed. Scenarios 698/698; viewer protocol 1043 refs
(433 ok, 609 repaired, 1 beaten, 0 drift of any kind); require-beat 2/2. The regression d3/d5/2HG digests equal the
cost-gate run's (deterministic across the two runs).

| key | avg / digest |
|---|---|
| keepmana_smoke_d0_s1001 | 7.4890 |
| keepmana_smoke_d3_s1001 | 5.8000 |
| keepmana_smoke_d5_s1001 | 5.9500 |
| keepmana2hg_smoke_d5_s1001 | 6.2500 |
| keepmana_regression_d0_s2002 | 7.4230 |
| keepmana_regression_d3_s2002 | 6.0000 |
| keepmana_regression_d5_s2002 / s3003 | 6.0667 / 6.0167 |
| keepmana2hg_regression_d5_s2002 | 6.4667 |
| keepmana_overnight_d0 s4004/6006/8008/10010 | 7.4425 / 7.4500 / 7.4695 / 7.3990 |
| keepmana_overnight_d3_s4004 | 5.7600 |
| keepmana_overnight_d5 s4004/5005/6006/7007 | 5.9633 / 5.9500 / 6.0500 / 6.0533 |
| backstops (regression 30221 d3/d5; overnight 30201, 30181 d3/d5) | 6.0000 each |

Accepted with `--smoke --regression --overnight --accept --deck=keepmana,keepmana2hg`. The GT diff is exactly the 24
keepmana keys plus the header line; the five known pre-existing movers (gods d0/d3/d5 s1001, gods2hg d5 s1001,
cyclone d5 s1001) were not in the filtered run and are untouched. `python3 test/check_gt_logs.py`: 1598 consistent,
0 stale, 0 missing. `scripts/suite_gate.py --require "decks/Keep Mana"`: ok (rc 0).

## 5. Full-size 5c2
PENDING
