# mana proto A: A's priced work kept off the base's priced meter (2026-12-19)

Fix commit: d0fa9cb20 (`HEAD:src` 59f53dff3056fa5e5df73821336bce9a50441239), on top of 45148547d.
Binary: `build/scratch/mana-proto-a/pricedfix/mtg.pricedfix`
(sha256 043d80b25e455cfd74782ac946d490a276f0f90d4dec69fc2d326113771c10d9). Runs: `build/scratch/mana-proto-a/pricedfix/{on,off,on_pricedns}`
(S env `s-later-inner9/env.sh`, MTG_RSS_CAP_GB=12, 2 threads, through box_lane at 2 slots; A-on and A-off in separate batches).

## Bug (losses/report.md)
A's delta walk and A subtrees charge their units to the allowance, but their work still counted into `workctr::t_priced`.
That is the meter of the per-decision priced ceiling (MTG_DECISION_PRICED_X=100). The ceiling tripped mid rollout pass,
the pass rolled back, and a worse line was committed.

## Fix (namespace `augmeter`, TurnSolver.cpp)
- The thread's outermost A-side region snapshots `workctr::t_n`, `t_replayed` and `t_priced`, and restores them on close,
  as ObserverIsolationScope does. The regions are a live AugAllowanceScope, the split enumeration's delta walk (also when
  no budget bills it), and the compound-sidecar probe (MTG_MANA_COMPOUND_SIDECAR, A-only, units already refunded).
- The priced delta moves to `augprice::t_aug`, which is part of `augprice::Meter()`. The meter is continuous across the
  move, so MTG_AUG_ALLOWANCE_PRICED_NS bills the moved work to A's allowance through the same Take path.
- `~AugAllowanceScope` restores the meter BEFORE its exemption reads `PricedExceededQuiet()`. The exemption therefore
  fires only if the base's own work tripped the ceiling. A trip caused by A inside the scope cut only A's subtree, and
  the base's search counters are restored. In the delta walk the meter scope is declared after the allowance scope, so
  the allowance scope's close is the outermost one.
- The meter is restored, not shifted via `decisionwork::t_pr_start`, so P18PricedCap's save/restore is untouched.
- pricedbudget's watermark (MTG_PRICED_BUDGET, default off) is clamped to the restored meter. It would otherwise read
  as a game reset.
- The sidecar region also sets the priced allowance's watermark (`augprice::Open`). Its nested scopes are not
  outermost, so without this they would bill base work since the last scope (lever-off: no effect).
- `[aug-allow]` gains `moved_ms` (priced work moved off the base meter) and `priced_bill` (units the priced lever
  billed). Both are print-only.
- Only reached in a budgeted split game with A on (`augview::Split`, `augallow::Live`). Nothing changes with A off or
  at an unlimited budget. No line is removed: inside a region the meter still counts A's work, so A stays bounded by the
  decision's priced headroom plus its allowance, and both grow with the budget.

## Checks
| check | game | expected | result | digest |
|---|---|---|---|---|
| 1 A-on | Hinata 1543458 | T5 | T5 | 68e4ac21d4832dd1 = A-off |
| 1 A-on | Hinata 1544019 | T8 | T8 | f296213cc0ca4580 = A-off |
| 1 A-on | Blood Sun 1545533 | T5 | T5 | 33f994caca37f67f = A-off |
| 2 A-on | AA 1544185 | T7 | T7 | f9c6c0a64a950376 (= payfix b_fix2_on) |
| 2 A-on | Niv 1541369 | T4 | T4 | 67ddb718cb935202 (= payfix b_fix2_on) |
| 3 A-off | Hinata 1543458, 1544019, Blood Sun 1545533, AA 1544185-1544190, Niv 1541369 (10 games) | = inner9 | all 10 byte-identical | |
| 4 PRICED_NS=28300 | 3 games | runs, bills | T5/T8/T5, A-off digests | see below |

The units are equal to A-off in every one of the three games (198,864 / 183,740 / 1,667,132).

### `[aug-allow]` lines
A on:
```
L1543000__Hinata__1543458 units=198864 allow=0 base=198864 scopes=38395 refused=0 moved_ms=62346 priced_bill=0
L1544000__Hinata__1544019 units=183740 allow=0 base=183740 scopes=15127 refused=0 moved_ms=99117 priced_bill=0
L1545000__BloodSun__1545533 units=1667132 allow=0 base=1667132 scopes=322374 refused=0 moved_ms=20218 priced_bill=0
aa1544185_on units=110612 allow=33015 base=77597 scopes=13833 refused=0 moved_ms=1397 priced_bill=0
niv1541369_on units=52428 allow=16206 base=36222 scopes=4859 refused=0 moved_ms=454 priced_bill=0
```
A on with MTG_AUG_ALLOWANCE_PRICED_NS=28300:
```
L1543000__Hinata__1543458 units=198864 allow=0 base=198864 scopes=8047 refused=30348 moved_ms=3246 priced_bill=110654
L1544000__Hinata__1544019 units=183740 allow=0 base=183740 scopes=1093 refused=14034 moved_ms=4647 priced_bill=163625
L1545000__BloodSun__1545533 units=1667132 allow=0 base=1667132 scopes=248712 refused=73662 moved_ms=8610 priced_bill=171433
```
The lever bills the moved work: 110k-171k units, where the plain A-on run billed 0. That spends the allowance, and later
delta walks are refused (`refused` > 0).

## Cost (wall ms / units; 2-thread batches on a shared box, so wall is approximate)
| game | A-off | A-on before (inner9, s-later batch) | A-on after | A-on after, PRICED_NS |
|---|---|---|---|---|
| Hinata 1543458 | 141,423 / 198,864 | 268,527 / 220,205 (unwon) | 237,908 / 198,864 | 144,188 / 198,864 |
| Hinata 1544019 | 276,531 / 183,740 | 239,749 / 92,855 (unwon) | 506,235 / 183,740 | 278,879 / 183,740 |
| Blood Sun 1545533 | 173,707 / 1,667,132 | 212,095 / 1,761,417 (unwon) | 199,054 / 1,667,132 | 178,416 / 1,667,132 |

After the fix, A-on costs 1.68x, 1.83x and 1.15x the A-off wall at identical units. That is the A work the priced
ceiling used to cut, now done with the base's search intact. The figures match the diagnosing agent's
MTG_DECISION_PRICED_X=0 A-on runs (235 s / 493 s / 198 s). The plain A-on wall per decision is therefore up versus the
broken baseline on the two Hinata games.

## Caveats
- With the fix, nothing but A's unit allowance and the decision's priced headroom (counted afresh in each region)
  bounds A's priced work. With MTG_AUG_ALLOWANCE_PRICED_NS off, the 37-82x wall-per-unit cases (Dragonstorm, AA,
  EDF; integration-rethink doc) may grow further. MTG_AUG_ALLOWANCE_PRICED_NS bounds that. On these three games it
  brings A-on wall back to A-off's, but only because it refuses most of A's later delta walks, so its quality cost has
  to be measured separately.
- Census and diagnostic readers of `t_priced` / `t_n` (TurnCensus, w_* columns, MTG_PRICED_TRACE_UNITS) no longer see
  A's work. `moved_ms` reports it.
- Only these 10 games (5 A-on, 10 A-off) have been verified. No broad A-on sample was run.
