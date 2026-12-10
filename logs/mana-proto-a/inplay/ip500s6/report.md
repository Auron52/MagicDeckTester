# Prototype A in play: `ip500s6`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s6/mtg-f7`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 500 | 468.3 | -- | 5.43 | 14 | 491 | 5.642 +- 0.034 | -- | -- | -- |
| Sea Creatures | on | 500 | 839.7 | +79.3% | 5.43 | 14 | 491 | 5.640 +- 0.034 | 9 | 0 / 1 | -0.002 +- 0.002 |
| Sea Creatures | aug | 500 | 613.1 | +30.9% | 5.43 | 14 | 491 | 5.642 +- 0.034 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | augd | 500 | 593.3 | +26.7% | 5.43 | 14 | 491 | 5.642 +- 0.034 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 500 | 176.5 | -- | 4.18 | 32 | 500 | 4.054 +- 0.034 | -- | -- | -- |
| Jumbo Cactuar | on | 500 | 251.6 | +42.5% | 4.08 | 43 | 500 | 4.070 +- 0.034 | 82 | 9 / 1 | +0.016 +- 0.006 |
| Jumbo Cactuar | aug | 500 | 233.6 | +32.4% | 4.19 | 32 | 500 | 4.054 +- 0.034 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augd | 500 | 220.4 | +24.9% | 4.19 | 32 | 500 | 4.054 +- 0.034 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 500 | 45.5 | -- | 0.90 | 1 | 499 | 4.166 +- 0.024 | -- | -- | -- |
| Elves | on | 500 | 51.8 | +14.0% | 0.82 | 0 | 499 | 4.200 +- 0.023 | 148 | 17 / 0 | +0.034 +- 0.008 |
| Elves | aug | 500 | 49.1 | +8.0% | 0.93 | 1 | 499 | 4.166 +- 0.024 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augd | 500 | 47.7 | +5.0% | 0.90 | 1 | 499 | 4.166 +- 0.024 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 500 | 972.6 | -- | 13.74 | 1248 | 499 | 4.429 +- 0.033 | -- | -- | -- |
| NivMizzetCombo | on | 500 | 1404.7 | +44.4% | 13.36 | 1210 | 499 | 4.435 +- 0.032 | 131 | 7 / 4 | +0.006 +- 0.007 |
| NivMizzetCombo | aug | 500 | 1031.7 | +6.1% | 13.75 | 1225 | 499 | 4.427 +- 0.033 | 41 | 3 / 4 | -0.002 +- 0.005 |
| NivMizzetCombo | augd | 500 | 1038.2 | +6.7% | 13.75 | 1224 | 499 | 4.427 +- 0.033 | 40 | 3 / 4 | -0.002 +- 0.005 |
| Eldrazi Displacer Flicker | off | 500 | 913.4 | -- | 5.49 | 18 | 498 | 3.986 +- 0.035 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 500 | 925.9 | +1.4% | 4.65 | 20 | 499 | 3.998 +- 0.035 | 225 | 8 / 7 | +0.004 +- 0.008 |
| Eldrazi Displacer Flicker | aug | 500 | 1103.5 | +20.8% | 5.83 | 17 | 499 | 3.988 +- 0.036 | 47 | 0 / 4 | -0.006 +- 0.003 |
| Eldrazi Displacer Flicker | augd | 500 | 1079.1 | +18.1% | 5.83 | 17 | 499 | 3.990 +- 0.036 | 42 | 0 / 3 | -0.004 +- 0.003 |
| Accomplished Alchemist | off | 500 | 659.6 | -- | 9.23 | 43 | 492 | 4.841 +- 0.044 | -- | -- | -- |
| Accomplished Alchemist | on | 500 | 962.7 | +46.0% | 9.10 | 44 | 492 | 4.843 +- 0.044 | 21 | 1 / 0 | +0.002 +- 0.002 |
| Accomplished Alchemist | aug | 500 | 894.7 | +35.6% | 9.13 | 44 | 492 | 4.841 +- 0.044 | 7 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | augd | 500 | 863.8 | +31.0% | 9.18 | 44 | 492 | 4.843 +- 0.044 | 6 | 1 / 0 | +0.002 +- 0.002 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 16192017 | 5557131 | 10634886 | 0 | 11457045 | 145.3 | 17.3% |
| Sea Creatures | on | consider | 14741249 | 8481439 | 6259810 | 0 | 10243918 | 211.2 | 25.2% |
| Sea Creatures | aug | gate | 10355541 | 102076 | 10253465 | 0 | 3006920 | 63.6 | 10.4% |
| Sea Creatures | aug | consider | 3719389 | 193993 | 3525396 | 0 | 964832 | 36.9 | 6.0% |
| Sea Creatures | augd | gate | 10355251 | 46653 | 10308598 | 0 | 3087972 | 53.2 | 9.0% |
| Sea Creatures | augd | consider | 4088159 | 159599 | 3928560 | 0 | 1142572 | 36.7 | 6.2% |
| Jumbo Cactuar | on | gate | 7974592 | 1905814 | 6068778 | 0 | 7265836 | 62.3 | 24.8% |
| Jumbo Cactuar | on | consider | 2855320 | 2488060 | 366427 | 833 | 2674591 | 37.8 | 15.0% |
| Jumbo Cactuar | aug | gate | 5849469 | 11938 | 5837531 | 0 | 3133330 | 33.5 | 14.3% |
| Jumbo Cactuar | aug | consider | 128862 | 5682 | 123180 | 0 | 50060 | 2.6 | 1.1% |
| Jumbo Cactuar | augd | gate | 5861304 | 3596 | 5857708 | 0 | 3139793 | 22.8 | 10.3% |
| Jumbo Cactuar | augd | consider | 156224 | 2682 | 153542 | 0 | 63965 | 1.6 | 0.7% |
| Elves | on | gate | 833668 | 537554 | 296114 | 0 | 534121 | 7.3 | 14.1% |
| Elves | on | consider | 68939 | 57661 | 11278 | 0 | 55217 | 0.8 | 1.5% |
| Elves | aug | gate | 211242 | 1031 | 210211 | 0 | 53990 | 1.6 | 3.2% |
| Elves | aug | consider | 10435 | 1188 | 9247 | 0 | 3098 | 0.1 | 0.1% |
| Elves | augd | gate | 206325 | 0 | 206325 | 0 | 51204 | 1.3 | 2.8% |
| Elves | augd | consider | 10435 | 1138 | 9297 | 0 | 3280 | 0.1 | 0.1% |
| NivMizzetCombo | on | gate | 10823466 | 8566684 | 2256782 | 0 | 8136354 | 140.4 | 10.0% |
| NivMizzetCombo | on | consider | 12270754 | 11702361 | 568393 | 0 | 8541621 | 267.6 | 19.1% |
| NivMizzetCombo | aug | gate | 1893331 | 34082 | 1859249 | 0 | 1570532 | 34.0 | 3.3% |
| NivMizzetCombo | aug | consider | 437293 | 86245 | 351048 | 0 | 332824 | 13.5 | 1.3% |
| NivMizzetCombo | augd | gate | 1893145 | 33764 | 1859381 | 0 | 1571928 | 33.1 | 3.2% |
| NivMizzetCombo | augd | consider | 439437 | 84789 | 354648 | 0 | 335341 | 12.7 | 1.2% |
| Eldrazi Displacer Flicker | on | gate | 20894044 | 3974843 | 16910064 | 9137 | 13436675 | 386.0 | 41.7% |
| Eldrazi Displacer Flicker | on | consider | 3662902 | 1430516 | 2225849 | 6537 | 2769864 | 48.5 | 5.2% |
| Eldrazi Displacer Flicker | aug | gate | 16535595 | 99826 | 16434828 | 941 | 9323537 | 169.4 | 15.3% |
| Eldrazi Displacer Flicker | aug | consider | 1729487 | 93754 | 1635676 | 57 | 967019 | 21.3 | 1.9% |
| Eldrazi Displacer Flicker | augd | gate | 16495379 | 68023 | 16426437 | 919 | 9325776 | 149.3 | 13.8% |
| Eldrazi Displacer Flicker | augd | consider | 1923448 | 75233 | 1848150 | 65 | 1084835 | 21.8 | 2.0% |
| Accomplished Alchemist | on | gate | 25884593 | 8140847 | 17390405 | 353341 | 19114072 | 237.1 | 24.6% |
| Accomplished Alchemist | on | consider | 8272718 | 5250136 | 1893531 | 1129051 | 7402496 | 79.0 | 8.2% |
| Accomplished Alchemist | aug | gate | 16924255 | 271326 | 16500227 | 152702 | 6637549 | 153.8 | 17.2% |
| Accomplished Alchemist | aug | consider | 1179124 | 23141 | 1091324 | 64659 | 1070417 | 9.8 | 1.1% |
| Accomplished Alchemist | augd | gate | 17001259 | 186356 | 16662583 | 152320 | 6654368 | 109.3 | 12.7% |
| Accomplished Alchemist | augd | consider | 1183028 | 21948 | 1097524 | 63556 | 1067309 | 10.4 | 1.2% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 16192017 | 0 | 11457045 | 2848602 | 1320250 | 236813 | 0 | 329307 | 0.00 |
| Sea Creatures | on | consider | 14741249 | 0 | 10243918 | 1985323 | 1948604 | 300694 | 0 | 183448 | 0.00 |
| Sea Creatures | aug | gate | 10355541 | 6353525 | 3006920 | 664527 | 3979 | 16807 | 24323 | 285460 | 8.08 |
| Sea Creatures | aug | consider | 3719389 | 2321071 | 964832 | 284801 | 21055 | 22344 | 15897 | 89389 | 3.18 |
| Sea Creatures | augd | gate | 10355251 | 6275679 | 3087972 | 665938 | 3901 | 16495 | 0 | 305266 | 0.00 |
| Sea Creatures | augd | consider | 4088159 | 2443250 | 1142572 | 305432 | 22579 | 26194 | 0 | 148132 | 0.00 |
| Jumbo Cactuar | on | gate | 7974592 | 0 | 7265836 | 362399 | 232587 | 33989 | 0 | 79781 | 0.00 |
| Jumbo Cactuar | on | consider | 2855320 | 0 | 2674591 | 31960 | 112830 | 14959 | 0 | 18462 | 0.00 |
| Jumbo Cactuar | aug | gate | 5849469 | 2487374 | 3133330 | 155800 | 332 | 902 | 2330 | 69401 | 12.11 |
| Jumbo Cactuar | aug | consider | 128862 | 64906 | 50060 | 5632 | 185 | 408 | 1234 | 6437 | 1.46 |
| Jumbo Cactuar | augd | gate | 5861304 | 2488234 | 3139793 | 158971 | 329 | 901 | 0 | 73076 | 0.00 |
| Jumbo Cactuar | augd | consider | 156224 | 73003 | 63965 | 6523 | 244 | 606 | 0 | 11883 | 0.00 |
| Elves | on | gate | 833668 | 0 | 534121 | 119142 | 149260 | 9268 | 0 | 21877 | 0.00 |
| Elves | on | consider | 68939 | 0 | 55217 | 865 | 11926 | 465 | 0 | 98 | 0.00 |
| Elves | aug | gate | 211242 | 108219 | 53990 | 35544 | 0 | 0 | 653 | 12836 | 0.24 |
| Elves | aug | consider | 10435 | 6913 | 3098 | 27 | 366 | 5 | 26 | 0 | 0.00 |
| Elves | augd | gate | 206325 | 106149 | 51204 | 35520 | 0 | 0 | 0 | 13452 | 0.00 |
| Elves | augd | consider | 10435 | 6731 | 3280 | 27 | 366 | 5 | 0 | 26 | 0.00 |
| NivMizzetCombo | on | gate | 10823466 | 0 | 8136354 | 276745 | 2164599 | 62520 | 0 | 183248 | 0.00 |
| NivMizzetCombo | on | consider | 12270754 | 0 | 8541621 | 57379 | 3439548 | 77665 | 0 | 99059 | 0.00 |
| NivMizzetCombo | aug | gate | 1893331 | 0 | 1570532 | 233841 | 10756 | 276 | 154 | 77772 | 0.78 |
| NivMizzetCombo | aug | consider | 437293 | 0 | 332824 | 37644 | 22327 | 537 | 401 | 43560 | 0.67 |
| NivMizzetCombo | augd | gate | 1893145 | 0 | 1571928 | 232614 | 10725 | 274 | 0 | 77604 | 0.00 |
| NivMizzetCombo | augd | consider | 439437 | 0 | 335341 | 37469 | 22177 | 520 | 0 | 43930 | 0.00 |
| Eldrazi Displacer Flicker | on | gate | 20894044 | 0 | 13436675 | 4857956 | 2065144 | 120520 | 0 | 413749 | 0.00 |
| Eldrazi Displacer Flicker | on | consider | 3662902 | 0 | 2769864 | 469046 | 338240 | 13462 | 0 | 71916 | 0.00 |
| Eldrazi Displacer Flicker | aug | gate | 16535595 | 3697317 | 9323537 | 3156473 | 10795 | 21828 | 18046 | 307599 | 18.08 |
| Eldrazi Displacer Flicker | aug | consider | 1729487 | 457510 | 967019 | 233291 | 16180 | 2872 | 5680 | 46935 | 1.57 |
| Eldrazi Displacer Flicker | augd | gate | 16495379 | 3708209 | 9325776 | 3104538 | 10804 | 21854 | 0 | 324198 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 1923448 | 502503 | 1084835 | 248468 | 17831 | 3616 | 0 | 66195 | 0.00 |
| Accomplished Alchemist | on | gate | 25884593 | 0 | 19114072 | 4497813 | 1434579 | 148294 | 0 | 689835 | 0.00 |
| Accomplished Alchemist | on | consider | 8272718 | 0 | 7402496 | 168733 | 531736 | 24196 | 0 | 133572 | 0.00 |
| Accomplished Alchemist | aug | gate | 16924255 | 7996252 | 6637549 | 1625347 | 15646 | 35516 | 40893 | 573052 | 47.72 |
| Accomplished Alchemist | aug | consider | 1179124 | 57789 | 1070417 | 40915 | 1991 | 1222 | 207 | 6583 | 0.02 |
| Accomplished Alchemist | augd | gate | 17001259 | 8041284 | 6654368 | 1638135 | 15743 | 36147 | 0 | 615582 | 0.00 |
| Accomplished Alchemist | augd | consider | 1183028 | 58524 | 1067309 | 46270 | 2002 | 1234 | 0 | 7689 | 0.00 |
