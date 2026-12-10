# Prototype A in play: `t1s6`

20 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s6/mtg-f7`, AUDIT on.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 20 | 17.7 | -- | 0.18 | 0 | 20 | 5.300 +- 0.105 | -- | -- | -- |
| Sea Creatures | on | 20 | 127.9 | +623.6% | 0.18 | 0 | 20 | 5.300 +- 0.105 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | aug | 20 | 51.4 | +191.0% | 0.18 | 0 | 20 | 5.300 +- 0.105 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 20 | 2.6 | -- | 0.16 | 6 | 20 | 4.000 +- 0.126 | -- | -- | -- |
| Jumbo Cactuar | on | 20 | 23.9 | +806.3% | 0.14 | 5 | 20 | 4.050 +- 0.135 | 3 | 1 / 0 | +0.050 +- 0.050 |
| Jumbo Cactuar | aug | 20 | 11.9 | +349.4% | 0.15 | 6 | 20 | 4.000 +- 0.126 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 20 | 1.2 | -- | 0.02 | 0 | 20 | 4.200 +- 0.156 | -- | -- | -- |
| Elves | on | 20 | 3.0 | +150.5% | 0.01 | 0 | 20 | 4.200 +- 0.156 | 8 | 0 / 0 | +0.000 +- 0.000 |
| Elves | aug | 20 | 1.6 | +30.3% | 0.02 | 0 | 20 | 4.200 +- 0.156 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 20 | 25.2 | -- | 0.37 | 1489 | 20 | 4.300 +- 0.147 | -- | -- | -- |
| NivMizzetCombo | on | 20 | 61.2 | +143.0% | 0.39 | 1218 | 20 | 4.300 +- 0.147 | 4 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | aug | 20 | 29.5 | +17.1% | 0.37 | 1492 | 20 | 4.300 +- 0.147 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 20 | 26.5 | -- | 0.16 | 6 | 20 | 3.900 +- 0.124 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 20 | 358.8 | +1253.1% | 0.10 | 2 | 20 | 3.900 +- 0.124 | 13 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | aug | 20 | 88.8 | +235.0% | 0.16 | 5 | 20 | 3.900 +- 0.124 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 20 | 29.2 | -- | 0.42 | 58 | 20 | 4.850 +- 0.244 | -- | -- | -- |
| Accomplished Alchemist | on | 20 | 144.4 | +394.8% | 0.42 | 59 | 20 | 4.850 +- 0.244 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | aug | 20 | 90.6 | +210.4% | 0.42 | 59 | 20 | 4.850 +- 0.244 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 651968 | 217001 | 434967 | 0 | 451146 | 6.3 | 4.9% | 956 | 956 | 3499 |
| Sea Creatures | on | consider | 657167 | 313098 | 344069 | 0 | 449902 | 9.1 | 7.1% | 2202 | 2202 | 846 |
| Sea Creatures | aug | gate | 436758 | 5537 | 431221 | 0 | 111820 | 2.8 | 5.3% | 616 | 616 | 481 |
| Sea Creatures | aug | consider | 288320 | 8225 | 280095 | 0 | 58762 | 2.1 | 4.1% | 370 | 370 | 372 |
| Jumbo Cactuar | on | gate | 253373 | 30364 | 223009 | 0 | 236647 | 1.6 | 6.6% | 195 | 10 | 3451 |
| Jumbo Cactuar | on | consider | 7709 | 5927 | 1782 | 0 | 6341 | 0.1 | 0.4% | 11 | 9 | 42 |
| Jumbo Cactuar | aug | gate | 225277 | 151 | 225126 | 0 | 80829 | 1.0 | 8.3% | 104 | 6 | 298 |
| Jumbo Cactuar | aug | consider | 1275 | 92 | 1183 | 0 | 290 | 0.0 | 0.1% | 0 | 0 | 12 |
| Elves | on | gate | 22649 | 11965 | 10684 | 0 | 10055 | 0.3 | 10.5% | 333 | 294 | 2319 |
| Elves | on | consider | 775 | 775 | 0 | 0 | 646 | 0.0 | 0.3% | 0 | 0 | 0 |
| Elves | aug | gate | 11670 | 28 | 11642 | 0 | 1415 | 0.1 | 5.1% | 28 | 28 | 122 |
| Elves | aug | consider | 127 | 91 | 36 | 0 | 59 | 0.0 | 0.2% | 0 | 0 | 5 |
| NivMizzetCombo | on | gate | 297927 | 226906 | 71021 | 0 | 236732 | 3.8 | 6.3% | 3603 | 2562 | 900 |
| NivMizzetCombo | on | consider | 166525 | 156085 | 10440 | 0 | 107813 | 4.1 | 6.7% | 2128 | 1850 | 79 |
| NivMizzetCombo | aug | gate | 49315 | 335 | 48980 | 0 | 40688 | 1.2 | 3.9% | 64 | 62 | 562 |
| NivMizzetCombo | aug | consider | 9627 | 2414 | 7213 | 0 | 6295 | 0.3 | 1.1% | 128 | 115 | 43 |
| Eldrazi Displacer Flicker | on | gate | 839480 | 433839 | 405294 | 347 | 289716 | 34.8 | 9.7% | 1618 | 1121 | 19775 |
| Eldrazi Displacer Flicker | on | consider | 18021 | 11463 | 6471 | 87 | 14946 | 0.3 | 0.1% | 216 | 146 | 584 |
| Eldrazi Displacer Flicker | aug | gate | 450142 | 2665 | 447316 | 161 | 227827 | 5.4 | 6.1% | 1282 | 1040 | 652 |
| Eldrazi Displacer Flicker | aug | consider | 20946 | 1163 | 19783 | 0 | 8703 | 0.2 | 0.3% | 98 | 76 | 192 |
| Accomplished Alchemist | on | gate | 1077470 | 315239 | 750069 | 12162 | 746698 | 17.5 | 12.1% | 2536 | 1265 | 47933 |
| Accomplished Alchemist | on | consider | 489611 | 319557 | 140565 | 29489 | 449142 | 4.6 | 3.2% | 4485 | 556 | 27143 |
| Accomplished Alchemist | aug | gate | 751219 | 6185 | 744030 | 1004 | 242587 | 14.3 | 15.8% | 518 | 452 | 35821 |
| Accomplished Alchemist | aug | consider | 67880 | 2105 | 64795 | 980 | 59069 | 1.1 | 1.2% | 180 | 115 | 5192 |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 651968 | 0 | 451146 | 127512 | 51715 | 8150 | 0 | 13445 | 0.00 |
| Sea Creatures | on | consider | 657167 | 0 | 449902 | 112283 | 77687 | 8105 | 0 | 6661 | 0.00 |
| Sea Creatures | aug | gate | 436758 | 276031 | 111820 | 34779 | 393 | 760 | 1089 | 11886 | 0.23 |
| Sea Creatures | aug | consider | 288320 | 202491 | 58762 | 20445 | 1229 | 898 | 681 | 3814 | 0.11 |
| Jumbo Cactuar | on | gate | 253373 | 0 | 236647 | 11002 | 3721 | 660 | 0 | 1343 | 0.00 |
| Jumbo Cactuar | on | consider | 7709 | 0 | 6341 | 196 | 938 | 151 | 0 | 83 | 0.00 |
| Jumbo Cactuar | aug | gate | 225277 | 139250 | 80829 | 3969 | 1 | 13 | 27 | 1188 | 0.03 |
| Jumbo Cactuar | aug | consider | 1275 | 854 | 290 | 55 | 5 | 18 | 18 | 35 | 0.00 |
| Elves | on | gate | 22649 | 0 | 10055 | 6859 | 4375 | 370 | 0 | 990 | 0.00 |
| Elves | on | consider | 775 | 0 | 646 | 0 | 128 | 0 | 0 | 0 | 0.00 |
| Elves | aug | gate | 11670 | 7952 | 1415 | 1657 | 0 | 0 | 25 | 621 | 0.02 |
| Elves | aug | consider | 127 | 0 | 59 | 21 | 39 | 0 | 8 | 0 | 0.00 |
| NivMizzetCombo | on | gate | 297927 | 0 | 236732 | 7384 | 47153 | 1917 | 0 | 4741 | 0.00 |
| NivMizzetCombo | on | consider | 166525 | 0 | 107813 | 2065 | 52682 | 1120 | 0 | 1286 | 0.00 |
| NivMizzetCombo | aug | gate | 49315 | 0 | 40688 | 6319 | 117 | 4 | 0 | 2187 | 0.02 |
| NivMizzetCombo | aug | consider | 9627 | 0 | 6295 | 1525 | 985 | 23 | 17 | 782 | 0.01 |
| Eldrazi Displacer Flicker | on | gate | 839480 | 0 | 289716 | 138420 | 391749 | 3890 | 0 | 15705 | 0.00 |
| Eldrazi Displacer Flicker | on | consider | 18021 | 0 | 14946 | 1226 | 1256 | 241 | 0 | 352 | 0.00 |
| Eldrazi Displacer Flicker | aug | gate | 450142 | 123431 | 227827 | 89444 | 227 | 201 | 307 | 8705 | 0.22 |
| Eldrazi Displacer Flicker | aug | consider | 20946 | 9917 | 8703 | 1656 | 179 | 85 | 48 | 358 | 0.01 |
| Accomplished Alchemist | on | gate | 1077470 | 0 | 746698 | 186231 | 64162 | 6823 | 0 | 73556 | 0.00 |
| Accomplished Alchemist | on | consider | 489611 | 0 | 449142 | 10155 | 24182 | 943 | 0 | 4606 | 0.00 |
| Accomplished Alchemist | aug | gate | 751219 | 340638 | 242587 | 96509 | 510 | 946 | 1815 | 68214 | 7.13 |
| Accomplished Alchemist | aug | consider | 67880 | 5411 | 59069 | 2835 | 312 | 101 | 21 | 131 | 0.00 |
