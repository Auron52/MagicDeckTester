# Prototype A in play: `t1s7`

20 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s7/mtg-g11`, AUDIT on.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 20 | 16.4 | -- | 0.18 | 0 | 20 | 5.300 +- 0.105 | -- | -- | -- |
| Sea Creatures | on | 20 | 111.7 | +580.5% | 0.18 | 0 | 20 | 5.300 +- 0.105 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | augd | 20 | 51.3 | +212.8% | 0.18 | 0 | 20 | 5.300 +- 0.105 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 20 | 2.5 | -- | 0.16 | 6 | 20 | 4.000 +- 0.126 | -- | -- | -- |
| Jumbo Cactuar | on | 20 | 21.7 | +776.6% | 0.14 | 5 | 20 | 4.050 +- 0.135 | 3 | 1 / 0 | +0.050 +- 0.050 |
| Jumbo Cactuar | augd | 20 | 10.0 | +303.8% | 0.16 | 6 | 20 | 4.000 +- 0.126 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 20 | 1.2 | -- | 0.02 | 0 | 20 | 4.200 +- 0.156 | -- | -- | -- |
| Elves | on | 20 | 2.8 | +126.6% | 0.02 | 0 | 20 | 4.200 +- 0.156 | 6 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augd | 20 | 1.5 | +21.2% | 0.02 | 0 | 20 | 4.200 +- 0.156 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 20 | 22.7 | -- | 0.37 | 1489 | 20 | 4.300 +- 0.147 | -- | -- | -- |
| NivMizzetCombo | on | 20 | 57.4 | +152.8% | 0.39 | 1218 | 20 | 4.300 +- 0.147 | 4 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | augd | 20 | 26.2 | +15.2% | 0.37 | 1492 | 20 | 4.300 +- 0.147 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 20 | 24.4 | -- | 0.16 | 6 | 20 | 3.900 +- 0.124 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 20 | 331.8 | +1258.9% | 0.10 | 2 | 20 | 3.900 +- 0.124 | 13 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | augd | 20 | 73.3 | +200.4% | 0.16 | 5 | 20 | 3.900 +- 0.124 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 20 | 26.9 | -- | 0.42 | 58 | 20 | 4.850 +- 0.244 | -- | -- | -- |
| Accomplished Alchemist | on | 20 | 130.1 | +384.0% | 0.42 | 58 | 20 | 4.850 +- 0.244 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | augd | 20 | 66.6 | +147.9% | 0.42 | 59 | 20 | 4.850 +- 0.244 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 651968 | 217001 | 434967 | 0 | 445351 | 5.4 | 4.8% | 956 | 956 | 3499 |
| Sea Creatures | on | consider | 657167 | 313098 | 344069 | 0 | 446766 | 8.0 | 7.2% | 2202 | 2202 | 846 |
| Sea Creatures | augd | gate | 437510 | 2854 | 434656 | 0 | 108731 | 1.9 | 3.8% | 390 | 390 | 2948 |
| Sea Creatures | augd | consider | 316327 | 9374 | 306953 | 0 | 84417 | 2.4 | 4.6% | 317 | 317 | 5538 |
| Jumbo Cactuar | on | gate | 253373 | 30369 | 223004 | 0 | 234169 | 1.4 | 6.5% | 195 | 10 | 3446 |
| Jumbo Cactuar | on | consider | 7709 | 5927 | 1782 | 0 | 6315 | 0.1 | 0.4% | 11 | 9 | 42 |
| Jumbo Cactuar | augd | gate | 225688 | 47 | 225641 | 0 | 74898 | 0.6 | 6.3% | 24 | 6 | 322 |
| Jumbo Cactuar | augd | consider | 1256 | 120 | 1136 | 0 | 488 | 0.0 | 0.1% | 0 | 0 | 55 |
| Elves | on | gate | 21771 | 12016 | 9711 | 44 | 8361 | 0.3 | 10.9% | 321 | 287 | 1834 |
| Elves | on | consider | 775 | 775 | 0 | 0 | 643 | 0.0 | 0.3% | 0 | 0 | 0 |
| Elves | augd | gate | 11670 | 1 | 11669 | 0 | 1048 | 0.1 | 4.3% | 1 | 1 | 27 |
| Elves | augd | consider | 127 | 83 | 44 | 0 | 44 | 0.0 | 0.2% | 0 | 0 | 8 |
| NivMizzetCombo | on | gate | 297927 | 226906 | 71021 | 0 | 236738 | 3.5 | 6.2% | 3603 | 2562 | 900 |
| NivMizzetCombo | on | consider | 166525 | 156085 | 10440 | 0 | 107812 | 3.6 | 6.2% | 2128 | 1850 | 79 |
| NivMizzetCombo | augd | gate | 49340 | 335 | 49005 | 0 | 14364 | 0.7 | 2.5% | 64 | 62 | 233 |
| NivMizzetCombo | augd | consider | 9736 | 2351 | 7385 | 0 | 5086 | 0.3 | 1.0% | 126 | 113 | 124 |
| Eldrazi Displacer Flicker | on | gate | 839480 | 432007 | 407126 | 347 | 281760 | 26.1 | 7.9% | 1617 | 1121 | 21606 |
| Eldrazi Displacer Flicker | on | consider | 18021 | 11463 | 6471 | 87 | 14946 | 0.2 | 0.1% | 216 | 146 | 584 |
| Eldrazi Displacer Flicker | augd | gate | 445126 | 1408 | 443545 | 173 | 139660 | 3.7 | 5.0% | 499 | 442 | 992 |
| Eldrazi Displacer Flicker | augd | consider | 25878 | 1149 | 24727 | 2 | 11232 | 0.3 | 0.3% | 30 | 26 | 646 |
| Accomplished Alchemist | on | gate | 1080450 | 301115 | 754428 | 24907 | 685118 | 14.7 | 11.3% | 2180 | 1274 | 45236 |
| Accomplished Alchemist | on | consider | 485298 | 315397 | 140386 | 29515 | 442696 | 4.1 | 3.1% | 4205 | 557 | 27259 |
| Accomplished Alchemist | augd | gate | 750244 | 2984 | 743130 | 4130 | 169052 | 6.5 | 9.7% | 223 | 194 | 25475 |
| Accomplished Alchemist | augd | consider | 68953 | 2510 | 65465 | 978 | 19952 | 0.6 | 0.9% | 131 | 122 | 3157 |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 651968 | 0 | 445351 | 131546 | 53062 | 8220 | 0 | 13789 | 0.00 |
| Sea Creatures | on | consider | 657167 | 0 | 446766 | 113883 | 79248 | 8147 | 0 | 6594 | 0.00 |
| Sea Creatures | augd | gate | 437510 | 281031 | 108731 | 33665 | 393 | 758 | 0 | 12932 | 0.00 |
| Sea Creatures | augd | consider | 316327 | 186026 | 84417 | 35814 | 1985 | 1064 | 0 | 7021 | 0.00 |
| Jumbo Cactuar | on | gate | 253373 | 0 | 234169 | 13235 | 3859 | 677 | 0 | 1433 | 0.00 |
| Jumbo Cactuar | on | consider | 7709 | 0 | 6315 | 200 | 960 | 151 | 0 | 83 | 0.00 |
| Jumbo Cactuar | augd | gate | 225688 | 145053 | 74898 | 4474 | 1 | 13 | 0 | 1249 | 0.00 |
| Jumbo Cactuar | augd | consider | 1256 | 582 | 488 | 83 | 25 | 20 | 0 | 58 | 0.00 |
| Elves | on | gate | 21771 | 0 | 8361 | 6533 | 5418 | 439 | 0 | 1020 | 0.00 |
| Elves | on | consider | 775 | 0 | 643 | 0 | 131 | 0 | 0 | 0 | 0.00 |
| Elves | augd | gate | 11670 | 8454 | 1048 | 1487 | 0 | 1 | 0 | 680 | 0.00 |
| Elves | augd | consider | 127 | 36 | 44 | 0 | 39 | 0 | 0 | 8 | 0.00 |
| NivMizzetCombo | on | gate | 297927 | 0 | 236738 | 7383 | 47149 | 1917 | 0 | 4740 | 0.00 |
| NivMizzetCombo | on | consider | 166525 | 0 | 107812 | 2065 | 52683 | 1120 | 0 | 1286 | 0.00 |
| NivMizzetCombo | augd | gate | 49340 | 31483 | 14364 | 1187 | 117 | 4 | 0 | 2185 | 0.00 |
| NivMizzetCombo | augd | consider | 9736 | 1918 | 5086 | 903 | 986 | 23 | 0 | 820 | 0.00 |
| Eldrazi Displacer Flicker | on | gate | 839480 | 0 | 281760 | 141708 | 396409 | 3890 | 0 | 15713 | 0.00 |
| Eldrazi Displacer Flicker | on | consider | 18021 | 0 | 14946 | 1226 | 1256 | 241 | 0 | 352 | 0.00 |
| Eldrazi Displacer Flicker | augd | gate | 445126 | 225671 | 139660 | 70427 | 231 | 201 | 0 | 8936 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 25878 | 11575 | 11232 | 2262 | 227 | 103 | 0 | 479 | 0.00 |
| Accomplished Alchemist | on | gate | 1080450 | 0 | 685118 | 221633 | 75351 | 7865 | 0 | 90483 | 0.00 |
| Accomplished Alchemist | on | consider | 485298 | 0 | 442696 | 10845 | 25445 | 1058 | 0 | 4737 | 0.00 |
| Accomplished Alchemist | augd | gate | 750244 | 406226 | 169052 | 99309 | 758 | 1181 | 0 | 73718 | 0.00 |
| Accomplished Alchemist | augd | consider | 68953 | 46862 | 19952 | 1441 | 400 | 109 | 0 | 189 | 0.00 |
