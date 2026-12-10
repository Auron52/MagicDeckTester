# Prototype A in play: `ip500draw29`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i4`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 500 | 482.5 | -- | 5.43 | 14 | 491 | 5.702 +- 0.039 | -- | -- | -- |
| Sea Creatures | augd | 500 | 588.6 | +22.0% | 5.43 | 14 | 491 | 5.700 +- 0.039 | 2 | 0 / 1 | -0.002 +- 0.002 |
| Sea Creatures | augpc | 500 | 621.2 | +28.7% | 5.43 | 14 | 491 | 5.700 +- 0.039 | 2 | 0 / 1 | -0.002 +- 0.002 |
| Jumbo Cactuar | off | 500 | 180.5 | -- | 4.18 | 32 | 500 | 4.054 +- 0.034 | -- | -- | -- |
| Jumbo Cactuar | augd | 500 | 211.2 | +17.0% | 4.35 | 32 | 500 | 4.054 +- 0.034 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augpc | 500 | 216.8 | +20.1% | 4.35 | 32 | 500 | 4.054 +- 0.034 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 500 | 46.8 | -- | 0.90 | 1 | 499 | 4.176 +- 0.026 | -- | -- | -- |
| Elves | augd | 500 | 50.7 | +8.3% | 0.93 | 0 | 499 | 4.176 +- 0.026 | 17 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augpc | 500 | 52.2 | +11.4% | 0.93 | 0 | 499 | 4.176 +- 0.026 | 17 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 500 | 1007.7 | -- | 13.74 | 1248 | 499 | 4.438 +- 0.034 | -- | -- | -- |
| NivMizzetCombo | augd | 500 | 1035.9 | +2.8% | 13.72 | 1223 | 499 | 4.434 +- 0.034 | 40 | 2 / 4 | -0.004 +- 0.005 |
| NivMizzetCombo | augpc | 500 | 1055.6 | +4.8% | 13.72 | 1230 | 499 | 4.434 +- 0.034 | 42 | 2 / 4 | -0.004 +- 0.005 |
| Eldrazi Displacer Flicker | off | 500 | 955.2 | -- | 5.49 | 18 | 498 | 4.006 +- 0.037 | -- | -- | -- |
| Eldrazi Displacer Flicker | augd | 500 | 1026.9 | +7.5% | 5.82 | 17 | 499 | 4.000 +- 0.037 | 43 | 0 / 3 | -0.006 +- 0.003 |
| Eldrazi Displacer Flicker | augpc | 500 | 1038.5 | +8.7% | 5.83 | 17 | 499 | 4.000 +- 0.037 | 42 | 0 / 3 | -0.006 +- 0.003 |
| Accomplished Alchemist | off | 500 | 692.1 | -- | 9.23 | 43 | 492 | 4.908 +- 0.049 | -- | -- | -- |
| Accomplished Alchemist | augd | 500 | 767.7 | +10.9% | 9.19 | 44 | 492 | 4.910 +- 0.049 | 9 | 1 / 0 | +0.002 +- 0.002 |
| Accomplished Alchemist | augpc | 500 | 818.3 | +18.2% | 9.19 | 44 | 492 | 4.910 +- 0.049 | 9 | 1 / 0 | +0.002 +- 0.002 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus off.

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augd | gate | 10624315 | 47230 | 10577085 | 0 | 2187924 | 38.4 | 6.5% |
| Sea Creatures | augd | consider | 4278789 | 223548 | 4055241 | 0 | 1241083 | 40.4 | 6.9% |
| Sea Creatures | augpc | gate | 10636424 | 47260 | 10589164 | 0 | 2231442 | 39.3 | 6.3% |
| Sea Creatures | augpc | consider | 4277770 | 224231 | 4053539 | 0 | 1260143 | 40.3 | 6.5% |
| Jumbo Cactuar | augd | gate | 10296751 | 10700 | 10286051 | 0 | 3304881 | 13.9 | 6.6% |
| Jumbo Cactuar | augd | consider | 155453 | 4513 | 150940 | 0 | 69094 | 1.2 | 0.6% |
| Jumbo Cactuar | augpc | gate | 10296960 | 10698 | 10286262 | 0 | 3328016 | 14.0 | 6.5% |
| Jumbo Cactuar | augpc | consider | 155453 | 4513 | 150940 | 0 | 72240 | 1.1 | 0.5% |
| Elves | augd | gate | 608405 | 20769 | 587636 | 0 | 186555 | 2.4 | 4.8% |
| Elves | augd | consider | 8163 | 3849 | 4314 | 0 | 7625 | 0.1 | 0.1% |
| Elves | augpc | gate | 608405 | 20769 | 587636 | 0 | 191376 | 2.6 | 4.9% |
| Elves | augpc | consider | 8163 | 3849 | 4314 | 0 | 7627 | 0.1 | 0.1% |
| NivMizzetCombo | augd | gate | 1891915 | 33764 | 1858151 | 0 | 480230 | 22.1 | 2.1% |
| NivMizzetCombo | augd | consider | 439209 | 84738 | 354471 | 0 | 285102 | 13.5 | 1.3% |
| NivMizzetCombo | augpc | gate | 1902981 | 33939 | 1869042 | 0 | 486094 | 22.5 | 2.1% |
| NivMizzetCombo | augpc | consider | 432780 | 84626 | 348154 | 0 | 286293 | 14.0 | 1.3% |
| Eldrazi Displacer Flicker | augd | gate | 16491531 | 55350 | 16430945 | 5236 | 6027707 | 110.5 | 10.8% |
| Eldrazi Displacer Flicker | augd | consider | 1969943 | 77963 | 1891868 | 112 | 1052469 | 17.8 | 1.7% |
| Eldrazi Displacer Flicker | augpc | gate | 16493660 | 55410 | 16433014 | 5236 | 6039665 | 107.8 | 10.4% |
| Eldrazi Displacer Flicker | augpc | consider | 1970989 | 78030 | 1892855 | 104 | 1053366 | 17.9 | 1.7% |
| Accomplished Alchemist | augd | gate | 17471032 | 115244 | 16899944 | 455844 | 3795243 | 83.6 | 10.9% |
| Accomplished Alchemist | augd | consider | 1171201 | 30703 | 1022256 | 118242 | 511947 | 9.4 | 1.2% |
| Accomplished Alchemist | augpc | gate | 17472312 | 115279 | 16901189 | 455844 | 3804737 | 91.9 | 11.2% |
| Accomplished Alchemist | augpc | consider | 1171982 | 30880 | 1022842 | 118260 | 513273 | 10.9 | 1.3% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augd | gate | 10624315 | 7424821 | 2187924 | 674772 | 3993 | 17482 | 0 | 315323 | 0.00 |
| Sea Creatures | augd | consider | 4278789 | 2288309 | 1241083 | 522790 | 41490 | 26379 | 0 | 158738 | 0.00 |
| Sea Creatures | augpc | gate | 10636424 | 7431788 | 2231442 | 647070 | 3772 | 16971 | 0 | 305381 | 0.00 |
| Sea Creatures | augpc | consider | 4277770 | 2284963 | 1260143 | 511277 | 40250 | 25905 | 0 | 155232 | 0.00 |
| Jumbo Cactuar | augd | gate | 10296751 | 6691813 | 3304881 | 216720 | 1555 | 1708 | 0 | 80074 | 0.00 |
| Jumbo Cactuar | augd | consider | 155453 | 64347 | 69094 | 8340 | 750 | 627 | 0 | 12295 | 0.00 |
| Jumbo Cactuar | augpc | gate | 10296960 | 6691829 | 3328016 | 200338 | 1463 | 1654 | 0 | 73660 | 0.00 |
| Jumbo Cactuar | augpc | consider | 155453 | 64347 | 72240 | 6849 | 678 | 587 | 0 | 10752 | 0.00 |
| Elves | augd | gate | 608405 | 327683 | 186555 | 64856 | 3852 | 2389 | 0 | 23070 | 0.00 |
| Elves | augd | consider | 8163 | 43 | 7625 | 15 | 410 | 38 | 0 | 32 | 0.00 |
| Elves | augpc | gate | 608405 | 327683 | 191376 | 61625 | 3529 | 2364 | 0 | 21828 | 0.00 |
| Elves | augpc | consider | 8163 | 43 | 7627 | 15 | 408 | 38 | 0 | 32 | 0.00 |
| NivMizzetCombo | augd | gate | 1891915 | 1273233 | 480230 | 49323 | 10744 | 274 | 0 | 78111 | 0.00 |
| NivMizzetCombo | augd | consider | 439209 | 64718 | 285102 | 22199 | 22346 | 528 | 0 | 44316 | 0.00 |
| NivMizzetCombo | augpc | gate | 1902981 | 1284569 | 486094 | 47819 | 10019 | 267 | 0 | 74213 | 0.00 |
| NivMizzetCombo | augpc | consider | 432780 | 61129 | 286293 | 21228 | 21473 | 526 | 0 | 42131 | 0.00 |
| Eldrazi Displacer Flicker | augd | gate | 16491531 | 7484085 | 6027707 | 2623877 | 10847 | 21870 | 0 | 323145 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 1969943 | 577697 | 1052469 | 250213 | 18721 | 3448 | 0 | 67395 | 0.00 |
| Eldrazi Displacer Flicker | augpc | gate | 16493660 | 7485587 | 6039665 | 2619382 | 10684 | 21698 | 0 | 316644 | 0.00 |
| Eldrazi Displacer Flicker | augpc | consider | 1970989 | 577660 | 1053366 | 248129 | 19051 | 3441 | 0 | 69342 | 0.00 |
| Accomplished Alchemist | augd | gate | 17471032 | 10787588 | 3795243 | 1818143 | 28325 | 49775 | 0 | 991958 | 0.00 |
| Accomplished Alchemist | augd | consider | 1171201 | 609187 | 511947 | 35706 | 4668 | 1570 | 0 | 8123 | 0.00 |
| Accomplished Alchemist | augpc | gate | 17472312 | 10787621 | 3804737 | 1815514 | 28342 | 49787 | 0 | 986311 | 0.00 |
| Accomplished Alchemist | augpc | consider | 1171982 | 609352 | 513273 | 35123 | 4554 | 1565 | 0 | 8115 | 0.00 |
