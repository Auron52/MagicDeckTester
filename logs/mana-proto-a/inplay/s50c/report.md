# Prototype A in play: `s50c`

50 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s6/mtg-f7`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 50 | 40.7 | -- | 0.48 | 2 | 49 | 5.429 +- 0.082 | -- | -- | -- |
| Sea Creatures | aug | 50 | 55.8 | +37.0% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | augd | 50 | 49.5 | +21.5% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 50 | 6.1 | -- | 0.33 | 4 | 50 | 4.080 +- 0.094 | -- | -- | -- |
| Jumbo Cactuar | aug | 50 | 7.9 | +30.0% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augd | 50 | 8.0 | +32.2% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 50 | 4.2 | -- | 0.07 | 0 | 50 | 4.160 +- 0.072 | -- | -- | -- |
| Elves | aug | 50 | 4.4 | +5.1% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augd | 50 | 4.4 | +5.1% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 50 | 50.5 | -- | 0.76 | 971 | 50 | 4.260 +- 0.085 | -- | -- | -- |
| NivMizzetCombo | aug | 50 | 53.7 | +6.3% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | augd | 50 | 50.0 | -1.1% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 50 | 65.1 | -- | 0.36 | 7 | 50 | 3.920 +- 0.094 | -- | -- | -- |
| Eldrazi Displacer Flicker | aug | 50 | 84.3 | +29.5% | 0.37 | 6 | 50 | 3.920 +- 0.094 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | augd | 50 | 77.8 | +19.6% | 0.37 | 7 | 50 | 3.920 +- 0.094 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 50 | 47.6 | -- | 0.66 | 28 | 50 | 4.820 +- 0.139 | -- | -- | -- |
| Accomplished Alchemist | aug | 50 | 73.1 | +53.5% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | augd | 50 | 64.2 | +34.7% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | aug | gate | 1118106 | 11925 | 1106181 | 0 | 329673 | 6.0 | 10.8% |
| Sea Creatures | aug | consider | 575283 | 23370 | 551913 | 0 | 134091 | 4.7 | 8.4% |
| Sea Creatures | augd | gate | 1119368 | 6744 | 1112624 | 0 | 341050 | 4.8 | 9.7% |
| Sea Creatures | augd | consider | 611727 | 19991 | 591736 | 0 | 149395 | 3.9 | 8.0% |
| Jumbo Cactuar | aug | gate | 450649 | 534 | 450115 | 0 | 275052 | 1.2 | 15.7% |
| Jumbo Cactuar | aug | consider | 2852 | 172 | 2680 | 0 | 592 | 0.0 | 0.4% |
| Jumbo Cactuar | augd | gate | 449522 | 238 | 449284 | 0 | 275045 | 1.2 | 14.9% |
| Jumbo Cactuar | augd | consider | 3422 | 103 | 3319 | 0 | 693 | 0.0 | 0.4% |
| Elves | aug | gate | 18168 | 126 | 18042 | 0 | 3634 | 0.1 | 3.0% |
| Elves | aug | consider | 127 | 91 | 36 | 0 | 59 | 0.0 | 0.1% |
| Elves | augd | gate | 18168 | 1 | 18167 | 0 | 3790 | 0.1 | 2.5% |
| Elves | augd | consider | 127 | 83 | 44 | 0 | 59 | 0.0 | 0.1% |
| NivMizzetCombo | aug | gate | 89529 | 845 | 88684 | 0 | 72591 | 2.0 | 3.7% |
| NivMizzetCombo | aug | consider | 18934 | 4714 | 14220 | 0 | 13101 | 0.6 | 1.1% |
| NivMizzetCombo | augd | gate | 89554 | 845 | 88709 | 0 | 72606 | 1.8 | 3.7% |
| NivMizzetCombo | augd | consider | 19122 | 4544 | 14578 | 0 | 13275 | 0.5 | 1.1% |
| Eldrazi Displacer Flicker | aug | gate | 1150609 | 12833 | 1137606 | 170 | 638690 | 16.2 | 19.2% |
| Eldrazi Displacer Flicker | aug | consider | 56153 | 2625 | 53528 | 0 | 38295 | 0.6 | 0.7% |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 5487 | 1061374 | 165 | 580072 | 10.9 | 14.0% |
| Eldrazi Displacer Flicker | augd | consider | 63777 | 1564 | 62211 | 2 | 40568 | 0.6 | 0.8% |
| Accomplished Alchemist | aug | gate | 1316241 | 22518 | 1291434 | 2289 | 453583 | 19.1 | 26.1% |
| Accomplished Alchemist | aug | consider | 83755 | 2694 | 80510 | 551 | 75751 | 0.8 | 1.1% |
| Accomplished Alchemist | augd | gate | 1315319 | 14757 | 1298287 | 2275 | 438441 | 9.6 | 15.0% |
| Accomplished Alchemist | augd | consider | 84950 | 2555 | 81862 | 533 | 76702 | 0.8 | 1.3% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | aug | gate | 1118106 | 664235 | 329673 | 87223 | 474 | 2393 | 2216 | 31892 | 0.61 |
| Sea Creatures | aug | consider | 575283 | 371436 | 134091 | 49163 | 2917 | 3053 | 1803 | 12820 | 0.40 |
| Sea Creatures | augd | gate | 1119368 | 655236 | 341050 | 86446 | 474 | 2361 | 0 | 33801 | 0.00 |
| Sea Creatures | augd | consider | 611727 | 384698 | 149395 | 51643 | 3096 | 3575 | 0 | 19320 | 0.00 |
| Jumbo Cactuar | aug | gate | 450649 | 163222 | 275052 | 9139 | 10 | 31 | 82 | 3113 | 0.09 |
| Jumbo Cactuar | aug | consider | 2852 | 2064 | 592 | 60 | 13 | 30 | 35 | 58 | 0.00 |
| Jumbo Cactuar | augd | gate | 449522 | 162080 | 275045 | 9158 | 10 | 31 | 0 | 3198 | 0.00 |
| Jumbo Cactuar | augd | consider | 3422 | 2501 | 693 | 66 | 13 | 38 | 0 | 111 | 0.00 |
| Elves | aug | gate | 18168 | 9663 | 3634 | 3534 | 0 | 0 | 67 | 1270 | 0.02 |
| Elves | aug | consider | 127 | 0 | 59 | 21 | 39 | 0 | 8 | 0 | 0.00 |
| Elves | augd | gate | 18168 | 9640 | 3790 | 3452 | 0 | 0 | 0 | 1286 | 0.00 |
| Elves | augd | consider | 127 | 0 | 59 | 21 | 39 | 0 | 0 | 8 | 0.00 |
| NivMizzetCombo | aug | gate | 89529 | 0 | 72591 | 11958 | 280 | 7 | 0 | 4693 | 0.06 |
| NivMizzetCombo | aug | consider | 18934 | 0 | 13101 | 2211 | 1613 | 32 | 32 | 1945 | 0.04 |
| NivMizzetCombo | augd | gate | 89554 | 0 | 72606 | 11947 | 280 | 7 | 0 | 4714 | 0.00 |
| NivMizzetCombo | augd | consider | 19122 | 0 | 13275 | 2207 | 1610 | 32 | 0 | 1998 | 0.00 |
| Eldrazi Displacer Flicker | aug | gate | 1150609 | 223774 | 638690 | 239692 | 707 | 1877 | 6083 | 39786 | 4.99 |
| Eldrazi Displacer Flicker | aug | consider | 56153 | 11433 | 38295 | 3583 | 226 | 115 | 307 | 2194 | 0.08 |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 220726 | 580072 | 223114 | 728 | 1886 | 0 | 40500 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 63777 | 13127 | 40568 | 5672 | 228 | 145 | 0 | 4037 | 0.00 |
| Accomplished Alchemist | aug | gate | 1316241 | 588151 | 453583 | 164977 | 833 | 10214 | 7192 | 91291 | 9.87 |
| Accomplished Alchemist | aug | consider | 83755 | 4691 | 75751 | 2754 | 280 | 116 | 23 | 140 | 0.00 |
| Accomplished Alchemist | augd | gate | 1315319 | 601823 | 438441 | 165530 | 831 | 10214 | 0 | 98480 | 0.00 |
| Accomplished Alchemist | augd | consider | 84950 | 4802 | 76702 | 2869 | 279 | 117 | 0 | 181 | 0.00 |
