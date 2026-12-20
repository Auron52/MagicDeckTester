# Triple Triad tail cost, round 1 (2026-12-20, Claude)

Branch `wip/triple-tail-20261220` (from `wip/triple-gi191-batch2` + ab8f2c716). Scratch:
`build/scratch/claude-triple-tail/` (per-game `.err`/`.pstat`, census files, `tools/`).

Goal: Triple must enter the regression suite before its mulligan profile / value leaf, and the 3x rule
admits it only at <= 3x Hinata (Hinata d5 b30 = 6.22 s/game in the same run, so ~18.7 s/game). The gate
run of 2026-12-19 (`build/scratch/claude-triple-suite/gate/`) measured `triple_d5_b20` 51.8 s/game
(119/120 games) and `triple2hg_d5_b20` 217.7 s/game (6/30 games; the run was stopped). suite_gate takes the
LARGEST shape, so the 2HG row is the binding one.

## Exact fixes landed on the branch (play byte-identical)

Every one was checked on the 64-game identity set (seed 2215001, gi 0..63, d5 b20 T8, 32 threads):
IDENTICAL `[win]` lines and 0 per-game unit/win-turn mismatches vs the gi191-fixed base.

| commit | change | where it showed |
|---|---|---|
| 4fdc39881 | `LegendAnyEntryRouteParams` no longer copies the whole `CardParams` per call; land-plan sort via `StableSortPlans`; `CollectActions`' equipment block skipped with no Equipment in play or hand (lazy spare-mana read) | s2002 gi24: 35% of CPU was the CardParams copy |
| d4df47dea | `HumanPreTapOfferFor` returns `ManaTapOfferFor` directly (the catalog re-spelling was an identity; `MTG_PRETAP_CATALOG_VERIFY=1` re-checks and aborts); the native-bank test computes the offer once, hands it back, and builds the land catalog only when the offer can bank | 2HG s2008 gi6: 22% in `DescribeNativePreparationBank` |
| a863386a5 | `RunUpkeepResponses`' provider loop and the depth-0 declaration loop apply the DRAWN response (`ApplyDrawnUpkeepResponse`) instead of re-collecting the menu to re-validate it (`MTG_UPKEEP_DRAWN_VERIFY=1` re-checks) | 2HG gi6 instructions 4.52e12 -> 4.15e12 |

64-game set, user CPU (contended box, indicative): base 4062 s, after d4df47dea 3505 s (-13.7%), after
a863386a5 3149 s (-22.5%). Sum of per-game wall 4343 s -> 3384 s.

## Before/after on the 15 slowest gate games (+ s2002 gi35)

Single game, one thread, d5 b20 T8, `MTG_RSS_CAP_GB` 7-14 via `scripts/box_lane.sh`. The box was shared
(another session's smoke at 28 threads, my own 32-thread identity runs), so wall is noisy;
`instructions:u` (perf stat) is the contention-free cost figure, and the ratio column is the result.

| game | gate wall | before user+sys | after user+sys | before instr | after instr | instr ratio | units (b / a) | wt (b / a) | peak RSS b / a |
|---|---|---|---|---|---|---|---|---|---|
| h6 2HG s2008 gi6 | 518 s | 442 s | 348 s | 6.639e+12 | 4.153e+12 | 0.626 | 12873982 / 12873982 | 6 / 6 | 918688 / 924716 |
| h4 2HG s2006 gi4 | 447 s | 958 s | 352 s | 6.835e+12 | 4.919e+12 | 0.720 | 3329058 / 3329058 | 7 / 7 | 797852 / 820632 |
| a6 s2008 gi6 | 440 s | 397 s | 360 s | 4.492e+12 | 2.801e+12 | 0.624 | 6095053 / 6095053 | 6 / 6 | 1016688 / 1001020 |
| a8 s2010 gi8 | 370 s | 383 s | 265 s | 4.127e+12 | 3.000e+12 | 0.727 | 4495111 / 4495111 | 6 / 6 | 566936 / 569852 |
| b4 s3007 gi4 | 361 s | 396 s | 252 s | 4.652e+12 | 3.170e+12 | 0.681 | 7127515 / 7127515 | 8 / 8 | 476872 / 476424 |
| b35 s3038 gi35 | 348 s | 297 s | 200 s | 4.400e+12 | 2.780e+12 | 0.632 | 13331473 / 13331473 | 7 / 7 | 153428 / 156692 |
| a7 s2009 gi7 | 291 s | 384 s | 306 s | 4.757e+12 | 3.734e+12 | 0.785 | 882679 / 882679 | -1 / -1 | 452588 / 454044 |
| b9 s3012 gi9 | 254 s | 268 s | 366 s | 3.487e+12 | 2.426e+12 | 0.696 | 3888958 / 3888958 | 5 / 5 | 320964 / 305172 |
| b17 s3020 gi17 | 243 s | 300 s | 287 s | 2.375e+12 | 1.538e+12 | 0.648 | 845130 / 845130 | 6 / 6 | 1688576 / 1641992 |
| a9 s2011 gi9 | 238 s | 232 s | 256 s | 2.473e+12 | 1.717e+12 | 0.694 | 3606660 / 3606660 | 4 / 4 | 1590964 / 1571348 |
| b32 s3035 gi32 | 232 s | 263 s | 302 s | 2.989e+12 | 2.381e+12 | 0.797 | 4391832 / 4391832 | 4 / 4 | 346908 / 347260 |
| h1 2HG s2003 gi1 | 195 s | 201 s | 232 s | 2.574e+12 | 1.941e+12 | 0.754 | 1925533 / 1925533 | 5 / 5 | 3530008 / 3644508 |
| b59 s3062 gi59 | 188 s | 137 s | 147 s | 1.511e+12 | 1.051e+12 | 0.695 | 1512953 / 1512953 | 5 / 5 | 1342996 / 1342976 |
| b13 s3016 gi13 | 182 s | 130 s | 134 s | 1.928e+12 | 1.202e+12 | 0.623 | 9423244 / 9423244 | 5 / 5 | 117940 / 115212 |
| b30 s3033 gi30 | 181 s | 186 s | 217 s | 2.090e+12 | 1.710e+12 | 0.818 | 1150486 / 1150486 | 4 / 4 | 790600 / 775088 |
| a35 s2037 gi35 | >=30 min (unfinished) | 11706 s | 13596 s | 1.234e+14 | 1.076e+14 | 0.872 | 636171026 / 636171026 | 8 / 8 | 2847572 / 2846116 |

pooled instructions ratio 0.818 over games with both

"before" = the gi191-fixed base (`wip/triple-gi191-batch2` + ab8f2c716); "after" = a863386a5. Units and win turn are
identical on every game (the fixes are exact). user+sys is wall-clock CPU on a box with 2-6 other single-game
jobs and other sessions, so read the instructions column.

## Where the time goes (census, `MTG_TURN_CENSUS`, f3 binary)

```
game          dec     units  wall_s | probe% probeU% | ovr25% prc45% other% n25/n45 | top unit sites   real-game wall
cf3-h6        139  12572486   338.6 |  99.7%  99.8% |  62.6%   6.9%  30.6%  21/3   | dead_cross=95% la_cand=2% rollout_step=1%   1.0 s
cf3-h4        128   2730954   341.5 |  98.8%  95.4% |  89.8%   0.0%  10.2%   3/0   | dead_cross=88% rollout_step=5% greedy_fallback=4%   4.2 s
cf3-a6         95   6094946   347.4 |  99.9%  99.9% |  16.8%  32.8%  50.5%   4/5   | dead_cross=91% la_cand=5% rollout_step=2%   0.5 s
cf3-a8        112   4458642   413.2 |  97.5%  89.0% |   9.1%  66.7%  24.2%   4/17  | dead_cross=87% la_cand=5% rollout_step=3%   10.5 s
cf3-b4        132   7127263   277.0 |  95.8%  95.5% |  42.6%   0.0%  57.4%   8/0   | dead_cross=74% la_cand=12% rollout_step=7%   11.6 s
cf3-b35        88  13331473   235.0 |  99.6%  99.8% |  75.2%   0.0%  24.8%  21/0   | dead_cross=98% rollout_step=1% greedy_fallback=1%   0.9 s
cf3-a7         42    882619   265.4 |  66.9%  77.6% |   0.0%  72.0%  28.0%   0/11  | dead_cross=65% la_bp_wave=16% la_cand=9%   87.7 s
cf3-b9         90   3888358   214.0 |  98.9%  99.3% |   0.0%  66.9%  33.1%   0/8   | dead_cross=82% la_cand=10% rollout_step=4%   2.3 s
cf3-b17        43    844856   330.7 |  99.5%  97.6% |   0.0%  84.0%  16.0%   0/7   | dead_cross=67% la_bp_wave=11% rollout_step=7%   1.6 s
cf3-a9         45   3527329   172.7 |  85.1%  78.7% |  39.9%  18.0%  42.1%   4/3   | dead_cross=84% la_cand=9% rollout_step=4%   25.8 s
cf3-b32        84   4390264   189.8 |  98.0%  97.8% |  24.5%  14.3%  61.2%   4/2   | dead_cross=60% la_cand=32% rollout_step=3%   3.8 s
cf3-h1         53   1726724   150.2 |  93.9%  87.6% |   0.0%   1.0%  99.0%   0/2   | dead_cross=79% la_cand=15% rollout_step=2%   9.1 s
cf3-b59        81   1512366   194.0 |  99.2%  98.6% |   0.0%  43.5%  56.5%   0/3   | dead_cross=63% la_bp_wave=13% la_cand=10%   1.5 s
cf3-b13        53   9351004   231.2 |  80.6%  80.0% |  64.1%   0.0%  35.9%  17/0   | dead_cross=99% rollout_step=0% greedy_fallback=0%   44.7 s
cf3-b30        32   1150074   255.2 |  51.9%  57.7% |   0.0%  31.6%  68.4%   0/2   | dead_cross=95% rollout_step=2% greedy_fallback=2%   122.7 s
```

s2002 gi35 (a35, 636M units) has a DIFFERENT shape. A 120 s perf sample of the running game (f3) puts the time in
the main-preparation ply: `MainPreparationPlans` 43%, `ApplyMainPreparation` 17%, `PrepPlyMerge` 14%,
`EnumeratePlansWithLand` 48% inclusive, `CollectUpkeepResponses` 21%. Its units are charged (636M over ~1,137
solves), so this is charged search overrunning the budget, not uncharged work, in the preparation-ply machinery the
other Triple branches own. The exact fixes here cut it only 0.872x.

**a35 census (f3): NOT bottoming (probe 0%).** 14 real-game decisions; ONE of them, turn 8, charged
**627,500,942 units (~35,000x the 18K budget) and 12,676 s**: `dead_cross` 593.9M + `fs_pre` 33.6M. Turn 7 charged
8.39M (466x). Neither the 25x overrun guard (450K) nor the 45 s priced ceiling stopped them. **This is a DEFECT,
the largest single item in the d5 row: an UNBOUNDED pass.** Likely mechanism, from the profile, not yet traced
line by line: a main-preparation / prep-ply pass runs with no overrun limit armed. Its upkeep-response and fan
crossings charge `ConsumeAt(kDeadCross)` units, but `workctr::kDeadCross` is incremented only in
`BillDeadCrossing`, so the priced ceiling never sees them, and `incomplete()`
(`Exhausted() || Overrun() || decisionwork::...`) never fires with the soft limit suspended. Fix shape (a budget
re-price, so a play change with a held-out A/B): arm the same 25x pass ceiling on that pass, and/or count those
crossings as priced work. Owner: the preparation-ply branch (`MTG_PREP_PLY`, docs/design/triple-preparation-branching-20261218-claude.md).
If it were bounded at 25x (450K units, ~1-2 min), the d5 row would be ~36 s/game, not ~110.

(Instrumented decision wall under a contended box; the per-game split is what matters.)

Categories (per game, share of instrumented decision wall):
* **probe%**: decisions inside mulligan BOTTOMING trial games (`probe=1`: each legal bottom subset is played
  out as a full game at play settings because Triple has no keep table yet). **96-99.9% of every tail game.**
  The real game is 0.5-12 s (e.g. 2HG s2008 gi6: 1.0 s real, 338 s of trials).
* **ovr25%**: decisions that ran to the 25x pass overrun ceiling (450K units at b20). Pass 0 runs with the soft
  limit suspended, so only `kOverrunBudgetMult` stops it. These are boundary-fan crossings (`dead_cross` is 74-95%
  of all units): e.g. 2HG s2006 gi4 T5/T6 trial decisions, 450K units each (census `fan_cross` ~878K), 7.6M pay
  calls, 157 s and 133 s wall: ~350 us per unit against the deck's ~68 us/unit median, because every unit here is a
  whole end-step-to-upkeep crossing with its priority menus.
* **prc45%**: decisions stopped by the PRICED ceiling (`MTG_DECISION_PRICED_X=100` -> 45 s of priced work):
  2.5K-14K units each but 2-4.7M payment calls / up to 2.6M emitted plans: the unit budget never sees the
  enumeration + payability work (`EnumeratePlansCoreOnBoard` -> `SubsetPayableWithFilters` / `TapForCost*`,
  `OwnedUntapHost*Mask` ~24% of s2002 gi7).
* **other**: the rest (searched decisions inside budget).

Which search drives the crossings (profiles of 2HG gi6 / gi4 after the fixes):
`SimulateOneCombatAfterDeclaration` -> `ChooseDeclaredAttackResponses` (the declaration-priority search) ->
`ScoreAfterCurrentCombat` -> `BoundaryFan::Cross` -> `SimulateEndAndStartNextTurn` -> `RunUpkeepResponses`.
In gi4, 55% of the game is `CollectUpkeepResponses` called from `RunUpkeepResponses`: every crossing replays its
upkeep script from the root and re-collects the full menu to validate each scripted choice
(`UpkeepSpellOptions` 18%, native-bank catalog 11%, `UpkeepResponseChoice` copies 11%,
`OrderedTutorTopPackages` 6%). That is O(k^2) menu builds per fan path of length k.

## What is left, and the proposals (none adopted)

**Projection (d5 rows, scaling the gate's per-game cost by the pooled instruction ratio 0.70; no new tier run):**

| shape | gate (base) | after the exact fixes | vs 18.7 s/game |
|---|---|---|---|
| `triple_d5_b20`, the 119 games that finished | 51.8 s/game | ~36 s/game | 1.9x over |
| `triple_d5_b20` with s2002 gi35 included (11,706 s at base, single-thread) | ~149 s/game | ~104 s/game | ~5.6x over |
| `triple2hg_d5_b20` (6 of 30 games finished) | 217.7 s/game | ~150 s/game | ~8x over |

suite_gate takes the largest shape, so the 2HG row binds. With a35 at 0.872x (not 0.70) the d5 row with a35 is
~110 s/game. s2002 gi35 alone is a 3 h single-thread game
(636M units, win T8, 2.8 GB): in a pooled tier it is a 3 h tail by itself.

**What is left is almost all bottoming trial games.** Across the 15 tail games, the real game is 0.5-123 s of
instrumented wall (median ~4 s) and the trial games are the rest (52-99.9%, 13 of 15 above 80%). Inside the
trials, the cost is decisions bounded only by the 25x pass-0 overrun (boundary-fan / declaration-priority crossings)
or by the 45 s priced ceiling (enumeration plus payability). The re-price levers below cut 0.35-0.96x per game.
Even combined they would not bring the 2HG row under ~3x Hinata while trials remain. The keep table is what removes
the trials, and that is the USER's call (item 5).

1. **EXACT, next round: carry the post-prefix board forward in the upkeep fan** instead of replaying each prefix
   from the root and re-validating every scripted choice (the declaration-priority search already stores
   `Node{state, script}` and applies drawn choices; the boundary fan's `Next/Stamp/Cross` loop does not). Exact by
   construction; costs memory per pending node, so it needs the RSS check (gi24 peaked at 14.5 GB already).
   Further exact per-crossing cuts: the native-bank land catalog (`LandManaModeRecipesFor`, 6-9%), the
   `OwnedUntapHostUnionMask` per-land battlefield scans (shroud / islandize / subtype, ~24% of payment-bound games).
COST PROBE of the re-price levers (f4 binary, one game each, NOT an adoption measurement: six tail games say
nothing about quality). instructions:u as a fraction of f4, and the game's win turn (f4 / arm):

| game | `MTG_OVERRUN_MULT=5` | `MTG_DECISION_PRICED_X=25` | `MTG_DEAD_CROSS_UNIT_W=1` |
|---|---|---|---|
| 2HG s2008 gi6 | 0.55 (6/6) | 0.91 (6/6) | 1.00 (inert) |
| 2HG s2006 gi4 | 0.39 (7/7) | 0.50 (7/7) | 1.00 |
| s2008 gi6 | 0.68 (6/6) | 0.64 (6/6) | 1.00 |
| s2010 gi8 | 0.88 (6/6) | 0.44 (6/6) | 1.00 |
| s2009 gi7 | 0.96 (-1/-1) | 0.35 (-1/**6**) | 1.00 |
| s3007 gi4 | 0.50 (8/8) | 0.80 (8/8) | 1.00 |

The dead-crossing unit weight is inert here: Triple's fans are upkeep-live and already bill one unit per crossing
(`DeadCrossMeter`, `fan.UpkeepLive()` -> w = 1), so the overrun decisions are 450K units of crossings that each cost
~180-350 us. Not a lever for Triple.

2. **PLAY CHANGE (re-price; held-out A/B): a lower pass-0 overrun multiplier** (`kOverrunBudgetMult` 25,
   `MTG_OVERRUN_MULT`). It is a budget re-price (inert at budget 0), so it is legal under the completeness rule,
   but it truncates pass 0 earlier and touches every deck. A/B plan: arms 25 vs 10 vs 5, every suite deck that has
   any 25x decision in its regression census, 600 held-out games per deck at its suite shape (seeds outside every
   tier), adoption bar net <= 0 per deck and every slower game recovered at d8 b0.
3. **PLAY CHANGE (re-price; held-out A/B): a lower priced ceiling or charging enumeration/payability work to
   units** (`w_pay` / `w_enum` / `w_plan_emit`). `MTG_DECISION_PRICED_X=100` is a USER-adopted default
   (2026-11-03), so changing it is the USER's call. Same A/B shape. (In the probe X=25 turned s2002 gi7 from a
   no-win into a T6 win: those priced-bound decisions are 45 s of enumeration that found nothing better.)
4. The two together on the probe games: not measured; the two cut different decisions (25x vs priced-bound), so they
   should compound.
5. **USER-OWNED: bottoming.** The trial games are the cost. USER 2026-12-09: never change bottoming before the
   mulligan profile, and the 3x gate includes default bottoming. So the gate, the suite-first rule and the bottoming
   rule together put Triple in a loop: the profile is what removes the trial games, and it cannot be generated until
   the deck is in the suite. Only the USER can break it (`MTG_ALLOW_UNTESTED_DECK=1`, or a ruling on the gate for a
   pre-profile deck). Nothing here changes bottoming.

Memory hazard for the tier: s2002 gi24 (seed 2026) peaks at 14.5 GB single-threaded (user 131 s, sys 91 s);
the 64-game identity batch peaks at 15.7-16.0 GB. Another agent owns the Ulamog fan-plan copy representation.
