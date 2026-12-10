# Prototype A in play: `s50a`

50 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s6/mtg-f2`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 50 | 41.7 | -- | 0.48 | 2 | 49 | 5.429 +- 0.082 | -- | -- | -- |
| Sea Creatures | aug | 50 | 59.5 | +42.8% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | augd | 50 | 55.5 | +33.1% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 50 | 6.4 | -- | 0.33 | 4 | 50 | 4.080 +- 0.094 | -- | -- | -- |
| Jumbo Cactuar | aug | 50 | 9.4 | +46.6% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augd | 50 | 9.5 | +49.3% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 50 | 4.4 | -- | 0.07 | 0 | 50 | 4.160 +- 0.072 | -- | -- | -- |
| Elves | aug | 50 | 4.6 | +5.6% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augd | 50 | 4.8 | +9.8% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 50 | 48.2 | -- | 0.76 | 971 | 50 | 4.260 +- 0.085 | -- | -- | -- |
| NivMizzetCombo | aug | 50 | 48.1 | -0.0% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | augd | 50 | 47.7 | -0.9% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 50 | 64.7 | -- | 0.36 | 7 | 50 | 3.920 +- 0.094 | -- | -- | -- |
| Eldrazi Displacer Flicker | aug | 50 | 89.7 | +38.6% | 0.40 | 16 | 50 | 3.920 +- 0.094 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | augd | 50 | 78.8 | +21.7% | 0.37 | 7 | 50 | 3.920 +- 0.094 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 50 | 46.6 | -- | 0.66 | 28 | 50 | 4.820 +- 0.139 | -- | -- | -- |
| Accomplished Alchemist | aug | 50 | 78.5 | +68.4% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | augd | 50 | 66.9 | +43.5% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | aug | gate | 1118004 | 11909 | 1106095 | 0 | 769036 | 9.3 | 15.7% |
| Sea Creatures | aug | consider | 591497 | 29129 | 562368 | 0 | 377846 | 7.4 | 12.4% |
| Sea Creatures | augd | gate | 1119266 | 6707 | 1112559 | 0 | 770126 | 8.0 | 14.4% |
| Sea Creatures | augd | consider | 629085 | 26015 | 603070 | 0 | 398551 | 6.6 | 11.9% |
| Jumbo Cactuar | aug | gate | 448703 | 314 | 448389 | 0 | 423395 | 2.2 | 23.2% |
| Jumbo Cactuar | aug | consider | 2766 | 254 | 2512 | 0 | 2443 | 0.0 | 0.3% |
| Jumbo Cactuar | augd | gate | 451146 | 154 | 450992 | 0 | 425798 | 2.1 | 22.4% |
| Jumbo Cactuar | augd | consider | 3194 | 207 | 2987 | 0 | 2831 | 0.0 | 0.3% |
| Elves | aug | gate | 18168 | 126 | 18042 | 0 | 7413 | 0.2 | 4.8% |
| Elves | aug | consider | 127 | 91 | 36 | 0 | 59 | 0.0 | 0.0% |
| Elves | augd | gate | 18168 | 0 | 18168 | 0 | 7426 | 0.2 | 4.1% |
| Elves | augd | consider | 127 | 83 | 44 | 0 | 59 | 0.0 | 0.0% |
| NivMizzetCombo | aug | gate | 89529 | 845 | 88684 | 0 | 72559 | 1.2 | 2.4% |
| NivMizzetCombo | aug | consider | 18937 | 4710 | 14227 | 0 | 13091 | 0.4 | 0.9% |
| NivMizzetCombo | augd | gate | 89554 | 845 | 88709 | 0 | 72567 | 1.1 | 2.3% |
| NivMizzetCombo | augd | consider | 19124 | 4540 | 14584 | 0 | 13255 | 0.4 | 0.8% |
| Eldrazi Displacer Flicker | aug | gate | 1115214 | 13039 | 1101955 | 220 | 752009 | 17.5 | 19.5% |
| Eldrazi Displacer Flicker | aug | consider | 80825 | 4500 | 76325 | 0 | 61513 | 1.5 | 1.7% |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 5495 | 1061350 | 181 | 708085 | 12.0 | 15.3% |
| Eldrazi Displacer Flicker | augd | consider | 68356 | 1728 | 66626 | 2 | 54421 | 0.8 | 1.0% |
| Accomplished Alchemist | aug | gate | 1316311 | 22512 | 1292009 | 1790 | 867475 | 25.2 | 32.0% |
| Accomplished Alchemist | aug | consider | 83819 | 3325 | 79414 | 1080 | 79077 | 0.8 | 1.1% |
| Accomplished Alchemist | augd | gate | 1315389 | 14757 | 1298842 | 1790 | 866885 | 12.7 | 19.0% |
| Accomplished Alchemist | augd | consider | 84992 | 3208 | 80704 | 1080 | 80101 | 0.8 | 1.3% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | aug | gate | 1118004 | 769036 | 312286 | 474 | 2378 | 2216 | 31614 | 0.85 |
| Sea Creatures | aug | consider | 591497 | 377846 | 190635 | 4853 | 2941 | 1747 | 13475 | 0.61 |
| Sea Creatures | augd | gate | 1119266 | 770126 | 312531 | 474 | 2365 | 0 | 33770 | 0.00 |
| Sea Creatures | augd | consider | 629085 | 398551 | 201557 | 5086 | 3473 | 0 | 20418 | 0.00 |
| Jumbo Cactuar | aug | gate | 448703 | 423395 | 22074 | 9 | 31 | 81 | 3113 | 0.14 |
| Jumbo Cactuar | aug | consider | 2766 | 2443 | 156 | 47 | 27 | 33 | 60 | 0.01 |
| Jumbo Cactuar | augd | gate | 451146 | 425798 | 22113 | 9 | 31 | 0 | 3195 | 0.00 |
| Jumbo Cactuar | augd | consider | 3194 | 2831 | 177 | 51 | 32 | 0 | 103 | 0.00 |
| Elves | aug | gate | 18168 | 7413 | 9415 | 0 | 0 | 67 | 1273 | 0.03 |
| Elves | aug | consider | 127 | 59 | 21 | 39 | 0 | 8 | 0 | 0.00 |
| Elves | augd | gate | 18168 | 7426 | 9405 | 0 | 0 | 0 | 1337 | 0.00 |
| Elves | augd | consider | 127 | 59 | 21 | 39 | 0 | 0 | 8 | 0.00 |
| NivMizzetCombo | aug | gate | 89529 | 72559 | 11959 | 280 | 7 | 0 | 4724 | 0.06 |
| NivMizzetCombo | aug | consider | 18937 | 13091 | 2214 | 1614 | 32 | 32 | 1954 | 0.04 |
| NivMizzetCombo | augd | gate | 89554 | 72567 | 11974 | 280 | 7 | 0 | 4726 | 0.00 |
| NivMizzetCombo | augd | consider | 19124 | 13255 | 2211 | 1618 | 32 | 0 | 2008 | 0.00 |
| Eldrazi Displacer Flicker | aug | gate | 1115214 | 752009 | 319351 | 744 | 1890 | 6065 | 35155 | 5.47 |
| Eldrazi Displacer Flicker | aug | consider | 80825 | 61513 | 12401 | 349 | 112 | 728 | 5722 | 0.44 |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 708085 | 315627 | 728 | 1886 | 0 | 40700 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 68356 | 54421 | 9139 | 290 | 139 | 0 | 4367 | 0.00 |
| Accomplished Alchemist | aug | gate | 1316311 | 867475 | 339316 | 843 | 10219 | 7192 | 91266 | 12.94 |
| Accomplished Alchemist | aug | consider | 83819 | 79077 | 3882 | 541 | 145 | 25 | 149 | 0.00 |
| Accomplished Alchemist | augd | gate | 1315389 | 866885 | 338994 | 841 | 10219 | 0 | 98450 | 0.00 |
| Accomplished Alchemist | augd | consider | 84992 | 80101 | 4001 | 546 | 147 | 0 | 197 | 0.00 |
