# Prototype A in play: `ip500s7`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s7/mtg-g11`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 500 | 462.1 | -- | 5.43 | 14 | 491 | 5.642 +- 0.034 | -- | -- | -- |
| Sea Creatures | on | 500 | 822.9 | +78.1% | 5.43 | 14 | 491 | 5.640 +- 0.034 | 9 | 0 / 1 | -0.002 +- 0.002 |
| Sea Creatures | augd | 500 | 553.0 | +19.7% | 5.43 | 14 | 491 | 5.640 +- 0.034 | 2 | 0 / 1 | -0.002 +- 0.002 |
| Jumbo Cactuar | off | 500 | 174.1 | -- | 4.18 | 32 | 500 | 4.054 +- 0.034 | -- | -- | -- |
| Jumbo Cactuar | on | 500 | 223.1 | +28.1% | 4.05 | 43 | 500 | 4.068 +- 0.034 | 71 | 8 / 1 | +0.014 +- 0.006 |
| Jumbo Cactuar | augd | 500 | 190.5 | +9.4% | 4.19 | 32 | 500 | 4.054 +- 0.034 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 500 | 44.8 | -- | 0.90 | 1 | 499 | 4.166 +- 0.024 | -- | -- | -- |
| Elves | on | 500 | 51.7 | +15.5% | 0.83 | 0 | 499 | 4.170 +- 0.024 | 86 | 2 / 0 | +0.004 +- 0.003 |
| Elves | augd | 500 | 47.3 | +5.6% | 0.90 | 1 | 499 | 4.166 +- 0.024 | 2 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 500 | 962.8 | -- | 13.74 | 1248 | 499 | 4.429 +- 0.033 | -- | -- | -- |
| NivMizzetCombo | on | 500 | 1337.2 | +38.9% | 13.36 | 1210 | 499 | 4.435 +- 0.032 | 131 | 7 / 4 | +0.006 +- 0.007 |
| NivMizzetCombo | augd | 500 | 986.8 | +2.5% | 13.72 | 1223 | 499 | 4.425 +- 0.033 | 40 | 2 / 4 | -0.004 +- 0.005 |
| Eldrazi Displacer Flicker | off | 500 | 908.6 | -- | 5.49 | 18 | 498 | 3.986 +- 0.035 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 500 | 854.8 | -5.9% | 4.69 | 20 | 499 | 4.004 +- 0.035 | 230 | 11 / 7 | +0.010 +- 0.008 |
| Eldrazi Displacer Flicker | augd | 500 | 983.5 | +8.2% | 5.82 | 17 | 499 | 3.990 +- 0.036 | 43 | 0 / 3 | -0.004 +- 0.003 |
| Accomplished Alchemist | off | 500 | 651.0 | -- | 9.23 | 43 | 492 | 4.841 +- 0.044 | -- | -- | -- |
| Accomplished Alchemist | on | 500 | 976.1 | +49.9% | 9.03 | 43 | 493 | 4.846 +- 0.044 | 35 | 1 / 3 | -0.002 +- 0.004 |
| Accomplished Alchemist | augd | 500 | 764.9 | +17.5% | 9.19 | 44 | 492 | 4.843 +- 0.044 | 9 | 1 / 0 | +0.002 +- 0.002 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 16192017 | 5557131 | 10634886 | 0 | 11476298 | 136.9 | 16.6% |
| Sea Creatures | on | consider | 14741249 | 8481439 | 6259810 | 0 | 10285022 | 199.0 | 24.2% |
| Sea Creatures | augd | gate | 10624315 | 47230 | 10577085 | 0 | 2199619 | 35.2 | 6.4% |
| Sea Creatures | augd | consider | 4278789 | 223548 | 4055241 | 0 | 1240425 | 38.7 | 7.0% |
| Jumbo Cactuar | on | gate | 7944926 | 1891805 | 6053121 | 0 | 7167538 | 46.9 | 21.0% |
| Jumbo Cactuar | on | consider | 2840826 | 2477179 | 362814 | 833 | 2659182 | 29.2 | 13.1% |
| Jumbo Cactuar | augd | gate | 5862138 | 4101 | 5858037 | 0 | 1922482 | 9.8 | 5.1% |
| Jumbo Cactuar | augd | consider | 152266 | 4185 | 148081 | 0 | 68174 | 1.2 | 0.6% |
| Elves | on | gate | 818934 | 548514 | 265888 | 4532 | 499620 | 7.2 | 13.9% |
| Elves | on | consider | 67477 | 61552 | 5861 | 64 | 52331 | 0.7 | 1.4% |
| Elves | augd | gate | 206211 | 307 | 205904 | 0 | 36408 | 1.2 | 2.5% |
| Elves | augd | consider | 8163 | 3849 | 4314 | 0 | 7618 | 0.1 | 0.1% |
| NivMizzetCombo | on | gate | 10823466 | 8566684 | 2256782 | 0 | 8154719 | 127.6 | 9.5% |
| NivMizzetCombo | on | consider | 12270754 | 11702361 | 568393 | 0 | 8596081 | 230.4 | 17.2% |
| NivMizzetCombo | augd | gate | 1891915 | 33764 | 1858151 | 0 | 480774 | 20.2 | 2.0% |
| NivMizzetCombo | augd | consider | 439209 | 84738 | 354471 | 0 | 285507 | 10.9 | 1.1% |
| Eldrazi Displacer Flicker | on | gate | 20181148 | 4017580 | 16153713 | 9855 | 12170444 | 313.4 | 36.7% |
| Eldrazi Displacer Flicker | on | consider | 3762356 | 1453451 | 2302113 | 6792 | 2860679 | 47.2 | 5.5% |
| Eldrazi Displacer Flicker | augd | gate | 16491531 | 55350 | 16430945 | 5236 | 5917115 | 94.3 | 9.6% |
| Eldrazi Displacer Flicker | augd | consider | 1969943 | 77963 | 1891868 | 112 | 1039930 | 19.6 | 2.0% |
| Accomplished Alchemist | on | gate | 26144100 | 7596847 | 17578741 | 968512 | 17142311 | 246.2 | 25.2% |
| Accomplished Alchemist | on | consider | 8174864 | 5148378 | 1876713 | 1149773 | 7214249 | 76.5 | 7.8% |
| Accomplished Alchemist | augd | gate | 17471032 | 115244 | 16899944 | 455844 | 3795415 | 71.8 | 9.4% |
| Accomplished Alchemist | augd | consider | 1171201 | 30703 | 1022256 | 118242 | 511687 | 9.1 | 1.2% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 16192017 | 0 | 11476298 | 2852494 | 1303603 | 234404 | 0 | 325218 | 0.00 |
| Sea Creatures | on | consider | 14741249 | 0 | 10285022 | 1969154 | 1931134 | 298304 | 0 | 178373 | 0.00 |
| Sea Creatures | augd | gate | 10624315 | 7424821 | 2199619 | 663993 | 3925 | 17396 | 0 | 314561 | 0.00 |
| Sea Creatures | augd | consider | 4278789 | 2288309 | 1240425 | 523897 | 41025 | 26135 | 0 | 158998 | 0.00 |
| Jumbo Cactuar | on | gate | 7944926 | 0 | 7167538 | 416088 | 240340 | 34889 | 0 | 86071 | 0.00 |
| Jumbo Cactuar | on | consider | 2840826 | 0 | 2659182 | 29493 | 113897 | 14840 | 0 | 20896 | 0.00 |
| Jumbo Cactuar | augd | gate | 5862138 | 3685089 | 1922482 | 175117 | 324 | 953 | 0 | 78173 | 0.00 |
| Jumbo Cactuar | augd | consider | 152266 | 62648 | 68174 | 8200 | 732 | 596 | 0 | 11916 | 0.00 |
| Elves | on | gate | 818934 | 0 | 499620 | 109844 | 173153 | 11458 | 0 | 24859 | 0.00 |
| Elves | on | consider | 67477 | 0 | 52331 | 673 | 13473 | 540 | 0 | 99 | 0.00 |
| Elves | augd | gate | 206211 | 119118 | 36408 | 34679 | 63 | 94 | 0 | 15849 | 0.00 |
| Elves | augd | consider | 8163 | 43 | 7618 | 15 | 417 | 38 | 0 | 32 | 0.00 |
| NivMizzetCombo | on | gate | 10823466 | 0 | 8154719 | 279348 | 2145270 | 61430 | 0 | 182699 | 0.00 |
| NivMizzetCombo | on | consider | 12270754 | 0 | 8596081 | 57583 | 3386447 | 76455 | 0 | 98706 | 0.00 |
| NivMizzetCombo | augd | gate | 1891915 | 1273233 | 480774 | 49292 | 10748 | 274 | 0 | 77594 | 0.00 |
| NivMizzetCombo | augd | consider | 439209 | 64718 | 285507 | 22195 | 22206 | 526 | 0 | 44057 | 0.00 |
| Eldrazi Displacer Flicker | on | gate | 20181148 | 0 | 12170444 | 5242742 | 2240626 | 116339 | 0 | 410997 | 0.00 |
| Eldrazi Displacer Flicker | on | consider | 3762356 | 0 | 2860679 | 477400 | 339036 | 13971 | 0 | 70901 | 0.00 |
| Eldrazi Displacer Flicker | augd | gate | 16491531 | 7484085 | 5917115 | 2734916 | 10864 | 21913 | 0 | 322638 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 1969943 | 577697 | 1039930 | 259372 | 18837 | 3554 | 0 | 70553 | 0.00 |
| Accomplished Alchemist | on | gate | 26144100 | 0 | 17142311 | 5675326 | 1819841 | 167776 | 0 | 1338846 | 0.00 |
| Accomplished Alchemist | on | consider | 8174864 | 0 | 7214249 | 191199 | 579587 | 25827 | 0 | 152057 | 0.00 |
| Accomplished Alchemist | augd | gate | 17471032 | 10787677 | 3795415 | 1817325 | 28395 | 49795 | 0 | 992425 | 0.00 |
| Accomplished Alchemist | augd | consider | 1171201 | 609285 | 511687 | 35695 | 4636 | 1546 | 0 | 8352 | 0.00 |
