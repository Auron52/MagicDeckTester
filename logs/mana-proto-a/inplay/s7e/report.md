# Prototype A in play: `s7e`

50 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s7/mtg-g11`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 50 | 37.1 | -- | 0.48 | 2 | 49 | 5.429 +- 0.082 | -- | -- | -- |
| Sea Creatures | augd | 50 | 40.1 | +8.1% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 50 | 5.5 | -- | 0.33 | 4 | 50 | 4.080 +- 0.094 | -- | -- | -- |
| Jumbo Cactuar | augd | 50 | 6.3 | +14.6% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 50 | 4.0 | -- | 0.07 | 0 | 50 | 4.160 +- 0.072 | -- | -- | -- |
| Elves | augd | 50 | 4.1 | +2.8% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 50 | 43.8 | -- | 0.76 | 971 | 50 | 4.260 +- 0.085 | -- | -- | -- |
| NivMizzetCombo | augd | 50 | 44.0 | +0.5% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 50 | 57.9 | -- | 0.36 | 7 | 50 | 3.920 +- 0.094 | -- | -- | -- |
| Eldrazi Displacer Flicker | augd | 50 | 64.3 | +11.1% | 0.37 | 7 | 50 | 3.920 +- 0.094 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 50 | 44.2 | -- | 0.66 | 28 | 50 | 4.820 +- 0.139 | -- | -- | -- |
| Accomplished Alchemist | augd | 50 | 52.7 | +19.2% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augd | gate | 1119266 | 6707 | 1112559 | 0 | 252783 | 2.7 | 6.6% |
| Sea Creatures | augd | consider | 629085 | 26015 | 603070 | 0 | 181616 | 3.6 | 8.9% |
| Jumbo Cactuar | augd | gate | 451146 | 154 | 450992 | 0 | 128264 | 0.5 | 8.1% |
| Jumbo Cactuar | augd | consider | 3194 | 207 | 2987 | 0 | 1160 | 0.0 | 0.4% |
| Elves | augd | gate | 18168 | 5 | 18163 | 0 | 2789 | 0.1 | 2.3% |
| Elves | augd | consider | 127 | 83 | 44 | 0 | 44 | 0.0 | 0.1% |
| NivMizzetCombo | augd | gate | 89554 | 845 | 88709 | 0 | 26612 | 1.0 | 2.3% |
| NivMizzetCombo | augd | consider | 19124 | 4540 | 14584 | 0 | 11270 | 0.4 | 1.0% |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 4368 | 1062477 | 181 | 376705 | 6.6 | 10.3% |
| Eldrazi Displacer Flicker | augd | consider | 68356 | 1728 | 66626 | 2 | 42654 | 0.5 | 0.8% |
| Accomplished Alchemist | augd | gate | 1315930 | 13917 | 1294356 | 7657 | 258279 | 6.5 | 12.4% |
| Accomplished Alchemist | augd | consider | 84992 | 3208 | 80742 | 1042 | 23832 | 0.6 | 1.1% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augd | gate | 1119266 | 746130 | 252783 | 83766 | 474 | 2365 | 0 | 33748 | 0.00 |
| Sea Creatures | augd | consider | 629085 | 336813 | 181616 | 81710 | 5086 | 3473 | 0 | 20387 | 0.00 |
| Jumbo Cactuar | augd | gate | 451146 | 309691 | 128264 | 9864 | 9 | 31 | 0 | 3287 | 0.00 |
| Jumbo Cactuar | augd | consider | 3194 | 1725 | 1160 | 117 | 51 | 32 | 0 | 109 | 0.00 |
| Elves | augd | gate | 18168 | 10557 | 2789 | 3399 | 0 | 5 | 0 | 1418 | 0.00 |
| Elves | augd | consider | 127 | 36 | 44 | 0 | 39 | 0 | 0 | 8 | 0.00 |
| NivMizzetCombo | augd | gate | 89554 | 55458 | 26612 | 2463 | 280 | 7 | 0 | 4734 | 0.00 |
| NivMizzetCombo | augd | consider | 19124 | 2982 | 11270 | 1202 | 1619 | 32 | 0 | 2019 | 0.00 |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 464179 | 376705 | 183065 | 729 | 1886 | 0 | 40462 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 68356 | 14335 | 42654 | 6561 | 290 | 139 | 0 | 4377 | 0.00 |
| Accomplished Alchemist | augd | gate | 1315930 | 779447 | 258279 | 161237 | 1121 | 10456 | 0 | 105390 | 0.00 |
| Accomplished Alchemist | augd | consider | 84992 | 58489 | 23832 | 1767 | 545 | 147 | 0 | 212 | 0.00 |
