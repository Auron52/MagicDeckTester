# Prototype A in play: `ip500composite34`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i6`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 500 | 505.7 | -- | 5.43 | 14 | 491 | 5.702 +- 0.039 | -- | -- | -- |
| Sea Creatures | augd | 500 | 621.5 | +22.9% | 5.43 | 14 | 491 | 5.700 +- 0.039 | 2 | 0 / 1 | -0.002 +- 0.002 |
| Sea Creatures | augpc | 500 | 643.3 | +27.2% | 5.43 | 14 | 491 | 5.700 +- 0.039 | 2 | 0 / 1 | -0.002 +- 0.002 |
| Jumbo Cactuar | off | 500 | 176.6 | -- | 4.18 | 32 | 500 | 4.054 +- 0.034 | -- | -- | -- |
| Jumbo Cactuar | augd | 500 | 201.1 | +13.9% | 4.35 | 32 | 500 | 4.054 +- 0.034 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augpc | 500 | 205.6 | +16.4% | 4.35 | 32 | 500 | 4.054 +- 0.034 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 500 | 45.7 | -- | 0.90 | 1 | 499 | 4.176 +- 0.026 | -- | -- | -- |
| Elves | augd | 500 | 49.9 | +9.2% | 0.93 | 0 | 499 | 4.176 +- 0.026 | 17 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augpc | 500 | 50.8 | +11.2% | 0.93 | 0 | 499 | 4.176 +- 0.026 | 17 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 500 | 1055.5 | -- | 13.74 | 1248 | 499 | 4.438 +- 0.034 | -- | -- | -- |
| NivMizzetCombo | augd | 500 | 1075.2 | +1.9% | 13.72 | 1223 | 499 | 4.434 +- 0.034 | 40 | 2 / 4 | -0.004 +- 0.005 |
| NivMizzetCombo | augpc | 500 | 1077.3 | +2.1% | 13.72 | 1230 | 499 | 4.434 +- 0.034 | 42 | 2 / 4 | -0.004 +- 0.005 |
| Eldrazi Displacer Flicker | off | 500 | 978.1 | -- | 5.49 | 18 | 498 | 4.006 +- 0.037 | -- | -- | -- |
| Eldrazi Displacer Flicker | augd | 500 | 1063.4 | +8.7% | 5.83 | 17 | 499 | 4.000 +- 0.037 | 43 | 0 / 3 | -0.006 +- 0.003 |
| Eldrazi Displacer Flicker | augpc | 500 | 1070.4 | +9.4% | 5.83 | 17 | 499 | 4.000 +- 0.037 | 42 | 0 / 3 | -0.006 +- 0.003 |
| Accomplished Alchemist | off | 500 | 692.5 | -- | 9.23 | 43 | 492 | 4.908 +- 0.049 | -- | -- | -- |
| Accomplished Alchemist | augd | 500 | 797.8 | +15.2% | 9.19 | 44 | 492 | 4.910 +- 0.049 | 9 | 1 / 0 | +0.002 +- 0.002 |
| Accomplished Alchemist | augpc | 500 | 851.6 | +23.0% | 9.19 | 44 | 492 | 4.910 +- 0.049 | 9 | 1 / 0 | +0.002 +- 0.002 |
| Mirrorwing Dragon | off | 500 | 128.6 | -- | 2.40 | 45 | 499 | 4.174 +- 0.039 | -- | -- | -- |
| Mirrorwing Dragon | augd | 500 | 136.0 | +5.8% | 2.42 | 41 | 499 | 4.174 +- 0.039 | 17 | 0 / 0 | +0.000 +- 0.000 |
| Mirrorwing Dragon | augpc | 500 | 136.6 | +6.2% | 2.37 | 40 | 499 | 4.176 +- 0.039 | 17 | 1 / 0 | +0.002 +- 0.002 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus off.

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augd | gate | 10624315 | 47230 | 10577085 | 0 | 2197926 | 41.3 | 6.6% |
| Sea Creatures | augd | consider | 4278789 | 223548 | 4055241 | 0 | 1245747 | 42.4 | 6.8% |
| Sea Creatures | augpc | gate | 10636424 | 47260 | 10589164 | 0 | 2186928 | 42.3 | 6.6% |
| Sea Creatures | augpc | consider | 4277770 | 224231 | 4053539 | 0 | 1252260 | 42.6 | 6.6% |
| Jumbo Cactuar | augd | gate | 10296751 | 10700 | 10286051 | 0 | 3304619 | 13.1 | 6.5% |
| Jumbo Cactuar | augd | consider | 155453 | 4513 | 150940 | 0 | 69083 | 1.1 | 0.6% |
| Jumbo Cactuar | augpc | gate | 10296960 | 10698 | 10286262 | 0 | 3324051 | 13.2 | 6.4% |
| Jumbo Cactuar | augpc | consider | 155453 | 4513 | 150940 | 0 | 70034 | 1.2 | 0.6% |
| Elves | augd | gate | 608405 | 20769 | 587636 | 0 | 186576 | 2.4 | 4.8% |
| Elves | augd | consider | 8163 | 3849 | 4314 | 0 | 7625 | 0.1 | 0.1% |
| Elves | augpc | gate | 608405 | 20769 | 587636 | 0 | 191948 | 2.4 | 4.7% |
| Elves | augpc | consider | 8163 | 3849 | 4314 | 0 | 7635 | 0.1 | 0.1% |
| NivMizzetCombo | augd | gate | 1891915 | 33764 | 1858151 | 0 | 480065 | 22.9 | 2.1% |
| NivMizzetCombo | augd | consider | 439209 | 84738 | 354471 | 0 | 284981 | 13.9 | 1.3% |
| NivMizzetCombo | augpc | gate | 1902981 | 33939 | 1869042 | 0 | 484426 | 22.7 | 2.1% |
| NivMizzetCombo | augpc | consider | 432780 | 84626 | 348154 | 0 | 284828 | 13.5 | 1.3% |
| Eldrazi Displacer Flicker | augd | gate | 16505187 | 54639 | 16439184 | 11364 | 6034368 | 112.7 | 10.6% |
| Eldrazi Displacer Flicker | augd | consider | 1972008 | 63958 | 1893052 | 14998 | 1055842 | 17.5 | 1.7% |
| Eldrazi Displacer Flicker | augpc | gate | 16507379 | 54697 | 16441307 | 11375 | 6021245 | 108.6 | 10.1% |
| Eldrazi Displacer Flicker | augpc | consider | 1973052 | 63986 | 1894041 | 15025 | 1064801 | 17.1 | 1.6% |
| Accomplished Alchemist | augd | gate | 17471032 | 115244 | 16899944 | 455844 | 3827934 | 83.0 | 10.4% |
| Accomplished Alchemist | augd | consider | 1171201 | 30703 | 1022256 | 118242 | 511062 | 9.1 | 1.1% |
| Accomplished Alchemist | augpc | gate | 17472312 | 115279 | 16901189 | 455844 | 3797454 | 86.3 | 10.1% |
| Accomplished Alchemist | augpc | consider | 1172278 | 30766 | 1023252 | 118260 | 512486 | 10.0 | 1.2% |
| Mirrorwing Dragon | augd | gate | 387654 | 69039 | 318615 | 0 | 174860 | 4.0 | 2.9% |
| Mirrorwing Dragon | augd | consider | 29113 | 20249 | 8864 | 0 | 19745 | 0.6 | 0.4% |
| Mirrorwing Dragon | augpc | gate | 378516 | 63652 | 314864 | 0 | 169558 | 3.9 | 2.8% |
| Mirrorwing Dragon | augpc | consider | 31702 | 22036 | 9666 | 0 | 22531 | 0.6 | 0.5% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augd | gate | 10624315 | 7424821 | 2197926 | 664235 | 3933 | 17622 | 0 | 315778 | 0.00 |
| Sea Creatures | augd | consider | 4278789 | 2288309 | 1245747 | 519795 | 40998 | 26216 | 0 | 157724 | 0.00 |
| Sea Creatures | augpc | gate | 10636424 | 7431788 | 2186928 | 675348 | 4045 | 17414 | 0 | 320901 | 0.00 |
| Sea Creatures | augpc | consider | 4277770 | 2284963 | 1252260 | 515320 | 40723 | 26110 | 0 | 158394 | 0.00 |
| Jumbo Cactuar | augd | gate | 10296751 | 6691813 | 3304619 | 216917 | 1549 | 1705 | 0 | 80148 | 0.00 |
| Jumbo Cactuar | augd | consider | 155453 | 64347 | 69083 | 8343 | 745 | 628 | 0 | 12307 | 0.00 |
| Jumbo Cactuar | augpc | gate | 10296960 | 6691829 | 3324051 | 203659 | 1254 | 1368 | 0 | 74799 | 0.00 |
| Jumbo Cactuar | augpc | consider | 155453 | 64347 | 70034 | 7821 | 671 | 593 | 0 | 11987 | 0.00 |
| Elves | augd | gate | 608405 | 327683 | 186576 | 64830 | 3866 | 2391 | 0 | 23059 | 0.00 |
| Elves | augd | consider | 8163 | 43 | 7625 | 15 | 410 | 38 | 0 | 32 | 0.00 |
| Elves | augpc | gate | 608405 | 327683 | 191948 | 61107 | 3498 | 2317 | 0 | 21852 | 0.00 |
| Elves | augpc | consider | 8163 | 43 | 7635 | 15 | 400 | 38 | 0 | 32 | 0.00 |
| NivMizzetCombo | augd | gate | 1891915 | 1273233 | 480065 | 49350 | 10753 | 274 | 0 | 78240 | 0.00 |
| NivMizzetCombo | augd | consider | 439209 | 64718 | 284981 | 22236 | 22373 | 528 | 0 | 44373 | 0.00 |
| NivMizzetCombo | augpc | gate | 1902981 | 1284569 | 484426 | 48206 | 10661 | 269 | 0 | 74850 | 0.00 |
| NivMizzetCombo | augpc | consider | 432780 | 61129 | 284828 | 21635 | 21802 | 514 | 0 | 42872 | 0.00 |
| Eldrazi Displacer Flicker | augd | gate | 16505187 | 7487790 | 6034368 | 2624001 | 10663 | 21826 | 0 | 326539 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 1972008 | 574000 | 1055842 | 251235 | 14820 | 3459 | 0 | 72652 | 0.00 |
| Eldrazi Displacer Flicker | augpc | gate | 16507379 | 7489330 | 6021245 | 2650123 | 10559 | 21736 | 0 | 314386 | 0.00 |
| Eldrazi Displacer Flicker | augpc | consider | 1973052 | 573963 | 1064801 | 247543 | 14713 | 3301 | 0 | 68731 | 0.00 |
| Accomplished Alchemist | augd | gate | 17471032 | 10787588 | 3827934 | 1785533 | 28459 | 49795 | 0 | 991723 | 0.00 |
| Accomplished Alchemist | augd | consider | 1171201 | 609187 | 511062 | 36349 | 4833 | 1625 | 0 | 8145 | 0.00 |
| Accomplished Alchemist | augpc | gate | 17472312 | 10787621 | 3797454 | 1843716 | 28217 | 47811 | 0 | 967493 | 0.00 |
| Accomplished Alchemist | augpc | consider | 1172278 | 609364 | 512486 | 36150 | 4536 | 1592 | 0 | 8150 | 0.00 |
| Mirrorwing Dragon | augd | gate | 387654 | 124258 | 174860 | 65321 | 12809 | 8776 | 0 | 1630 | 0.00 |
| Mirrorwing Dragon | augd | consider | 29113 | 576 | 19745 | 2716 | 4929 | 1110 | 0 | 37 | 0.00 |
| Mirrorwing Dragon | augpc | gate | 378516 | 125335 | 169558 | 61778 | 11976 | 8302 | 0 | 1567 | 0.00 |
| Mirrorwing Dragon | augpc | consider | 31702 | 552 | 22531 | 2682 | 4778 | 1123 | 0 | 36 | 0.00 |
