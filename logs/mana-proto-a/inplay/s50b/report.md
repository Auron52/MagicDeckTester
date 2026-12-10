# Prototype A in play: `s50b`

50 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s6/mtg-f6`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 50 | 44.2 | -- | 0.48 | 2 | 49 | 5.429 +- 0.082 | -- | -- | -- |
| Sea Creatures | on | 50 | 79.7 | +80.5% | 0.49 | 2 | 49 | 5.429 +- 0.082 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | aug | 50 | 56.2 | +27.3% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | augd | 50 | 54.7 | +23.9% | 0.48 | 2 | 49 | 5.429 +- 0.082 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 50 | 6.0 | -- | 0.33 | 4 | 50 | 4.080 +- 0.094 | -- | -- | -- |
| Jumbo Cactuar | on | 50 | 9.3 | +54.2% | 0.33 | 5 | 50 | 4.120 +- 0.093 | 9 | 2 / 0 | +0.040 +- 0.028 |
| Jumbo Cactuar | aug | 50 | 8.1 | +34.3% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augd | 50 | 8.3 | +37.5% | 0.33 | 4 | 50 | 4.080 +- 0.094 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 50 | 4.4 | -- | 0.07 | 0 | 50 | 4.160 +- 0.072 | -- | -- | -- |
| Elves | on | 50 | 4.7 | +7.0% | 0.06 | 0 | 50 | 4.180 +- 0.074 | 15 | 1 / 0 | +0.020 +- 0.020 |
| Elves | aug | 50 | 4.6 | +4.2% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Elves | augd | 50 | 4.4 | +0.6% | 0.07 | 0 | 50 | 4.160 +- 0.072 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 50 | 48.4 | -- | 0.76 | 971 | 50 | 4.260 +- 0.085 | -- | -- | -- |
| NivMizzetCombo | on | 50 | 63.5 | +31.1% | 0.77 | 902 | 50 | 4.260 +- 0.085 | 10 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | aug | 50 | 49.8 | +2.9% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | augd | 50 | 52.2 | +7.8% | 0.76 | 968 | 50 | 4.260 +- 0.085 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 50 | 65.8 | -- | 0.36 | 7 | 50 | 3.920 +- 0.094 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 50 | 109.1 | +65.8% | 0.32 | 17 | 50 | 3.920 +- 0.094 | 22 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | aug | 50 | 86.7 | +31.7% | 0.37 | 6 | 50 | 3.920 +- 0.094 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | augd | 50 | 76.6 | +16.4% | 0.37 | 7 | 50 | 3.920 +- 0.094 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 50 | 46.7 | -- | 0.66 | 28 | 50 | 4.820 +- 0.139 | -- | -- | -- |
| Accomplished Alchemist | on | 50 | 75.9 | +62.6% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | aug | 50 | 74.4 | +59.4% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | augd | 50 | 63.4 | +36.0% | 0.66 | 28 | 50 | 4.820 +- 0.139 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (arm - off).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 1683037 | 562282 | 1120755 | 0 | 1156618 | 13.9 | 17.4% |
| Sea Creatures | on | consider | 1616274 | 835986 | 780288 | 0 | 1087811 | 22.0 | 27.7% |
| Sea Creatures | aug | gate | 1118106 | 11925 | 1106181 | 0 | 264266 | 5.3 | 9.3% |
| Sea Creatures | aug | consider | 575219 | 23378 | 551841 | 0 | 128420 | 4.2 | 7.5% |
| Sea Creatures | augd | gate | 1119368 | 6723 | 1112645 | 0 | 264924 | 4.6 | 8.3% |
| Sea Creatures | augd | consider | 613116 | 19898 | 593218 | 0 | 139673 | 4.0 | 7.2% |
| Jumbo Cactuar | on | gate | 507266 | 75609 | 431657 | 0 | 461724 | 2.4 | 25.2% |
| Jumbo Cactuar | on | consider | 27562 | 20956 | 6606 | 0 | 22665 | 0.4 | 4.0% |
| Jumbo Cactuar | aug | gate | 450649 | 314 | 450335 | 0 | 154222 | 1.4 | 16.8% |
| Jumbo Cactuar | aug | consider | 2852 | 172 | 2680 | 0 | 573 | 0.0 | 0.3% |
| Jumbo Cactuar | augd | gate | 449522 | 154 | 449368 | 0 | 153493 | 1.3 | 15.6% |
| Jumbo Cactuar | augd | consider | 3422 | 103 | 3319 | 0 | 674 | 0.0 | 0.3% |
| Elves | on | gate | 75119 | 56722 | 18397 | 0 | 47546 | 0.7 | 14.8% |
| Elves | on | consider | 3908 | 3908 | 0 | 0 | 3388 | 0.0 | 0.7% |
| Elves | aug | gate | 18168 | 126 | 18042 | 0 | 3186 | 0.1 | 3.0% |
| Elves | aug | consider | 127 | 91 | 36 | 0 | 59 | 0.0 | 0.1% |
| Elves | augd | gate | 18168 | 0 | 18168 | 0 | 3187 | 0.1 | 2.6% |
| Elves | augd | consider | 127 | 83 | 44 | 0 | 59 | 0.0 | 0.1% |
| NivMizzetCombo | on | gate | 572019 | 442411 | 129608 | 0 | 445864 | 6.3 | 10.0% |
| NivMizzetCombo | on | consider | 364781 | 342323 | 22458 | 0 | 236050 | 7.7 | 12.1% |
| NivMizzetCombo | aug | gate | 89529 | 845 | 88684 | 0 | 72491 | 1.8 | 3.7% |
| NivMizzetCombo | aug | consider | 18937 | 4710 | 14227 | 0 | 13086 | 0.5 | 1.1% |
| NivMizzetCombo | augd | gate | 89554 | 845 | 88709 | 0 | 72505 | 1.9 | 3.6% |
| NivMizzetCombo | augd | consider | 19124 | 4540 | 14584 | 0 | 13246 | 0.5 | 1.0% |
| Eldrazi Displacer Flicker | on | gate | 1885152 | 715856 | 1168643 | 653 | 950068 | 57.8 | 53.0% |
| Eldrazi Displacer Flicker | on | consider | 257037 | 164146 | 92758 | 133 | 182451 | 4.3 | 4.0% |
| Eldrazi Displacer Flicker | aug | gate | 1150609 | 12832 | 1137593 | 184 | 606569 | 15.9 | 18.4% |
| Eldrazi Displacer Flicker | aug | consider | 56146 | 2598 | 53548 | 0 | 38079 | 0.7 | 0.8% |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 5486 | 1061359 | 181 | 544270 | 10.1 | 13.2% |
| Eldrazi Displacer Flicker | augd | consider | 63779 | 1562 | 62215 | 2 | 40186 | 0.6 | 0.8% |
| Accomplished Alchemist | on | gate | 1959610 | 552965 | 1378169 | 28476 | 1372775 | 25.9 | 34.1% |
| Accomplished Alchemist | on | consider | 605577 | 414890 | 160215 | 30472 | 559827 | 4.7 | 6.2% |
| Accomplished Alchemist | aug | gate | 1316244 | 22521 | 1291258 | 2465 | 363601 | 19.1 | 25.7% |
| Accomplished Alchemist | aug | consider | 83872 | 2622 | 80218 | 1032 | 73148 | 1.0 | 1.3% |
| Accomplished Alchemist | augd | gate | 1315322 | 14766 | 1298091 | 2465 | 362818 | 8.6 | 13.6% |
| Accomplished Alchemist | augd | consider | 85045 | 2503 | 81510 | 1032 | 73966 | 1.0 | 1.5% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | on | gate | 1683037 | 0 | 1156618 | 326571 | 138333 | 25951 | 0 | 35564 | 0.00 |
| Sea Creatures | on | consider | 1616274 | 0 | 1087811 | 256783 | 209508 | 31312 | 0 | 23980 | 0.00 |
| Sea Creatures | aug | gate | 1118106 | 729595 | 264266 | 87258 | 474 | 2393 | 2216 | 31904 | 0.66 |
| Sea Creatures | aug | consider | 575219 | 377027 | 128420 | 49163 | 2922 | 3061 | 1805 | 12821 | 0.42 |
| Sea Creatures | augd | gate | 1119368 | 730245 | 264924 | 87226 | 474 | 2380 | 0 | 34119 | 0.00 |
| Sea Creatures | augd | consider | 613116 | 394904 | 139673 | 52078 | 3109 | 3590 | 0 | 19762 | 0.00 |
| Jumbo Cactuar | on | gate | 507266 | 0 | 461724 | 25899 | 13967 | 1818 | 0 | 3858 | 0.00 |
| Jumbo Cactuar | on | consider | 27562 | 0 | 22665 | 716 | 3343 | 428 | 0 | 410 | 0.00 |
| Jumbo Cactuar | aug | gate | 450649 | 284053 | 154222 | 9145 | 9 | 31 | 81 | 3108 | 0.10 |
| Jumbo Cactuar | aug | consider | 2852 | 2083 | 573 | 60 | 13 | 30 | 35 | 58 | 0.00 |
| Jumbo Cactuar | augd | gate | 449522 | 283640 | 153493 | 9156 | 9 | 31 | 0 | 3193 | 0.00 |
| Jumbo Cactuar | augd | consider | 3422 | 2520 | 674 | 66 | 13 | 38 | 0 | 111 | 0.00 |
| Elves | on | gate | 75119 | 0 | 47546 | 10371 | 14238 | 794 | 0 | 2170 | 0.00 |
| Elves | on | consider | 3908 | 0 | 3388 | 0 | 490 | 0 | 0 | 0 | 0.00 |
| Elves | aug | gate | 18168 | 10103 | 3186 | 3539 | 0 | 0 | 67 | 1273 | 0.02 |
| Elves | aug | consider | 127 | 0 | 59 | 21 | 39 | 0 | 8 | 0 | 0.00 |
| Elves | augd | gate | 18168 | 10103 | 3187 | 3539 | 0 | 0 | 0 | 1339 | 0.00 |
| Elves | augd | consider | 127 | 0 | 59 | 21 | 39 | 0 | 0 | 8 | 0.00 |
| NivMizzetCombo | on | gate | 572019 | 0 | 445864 | 13347 | 99470 | 3498 | 0 | 9840 | 0.00 |
| NivMizzetCombo | on | consider | 364781 | 0 | 236050 | 3078 | 117438 | 2263 | 0 | 3404 | 0.00 |
| NivMizzetCombo | aug | gate | 89529 | 63 | 72491 | 11955 | 280 | 7 | 0 | 4733 | 0.06 |
| NivMizzetCombo | aug | consider | 18937 | 0 | 13086 | 2216 | 1615 | 32 | 32 | 1956 | 0.04 |
| NivMizzetCombo | augd | gate | 89554 | 63 | 72505 | 11978 | 280 | 7 | 0 | 4721 | 0.00 |
| NivMizzetCombo | augd | consider | 19124 | 0 | 13246 | 2212 | 1619 | 32 | 0 | 2015 | 0.00 |
| Eldrazi Displacer Flicker | on | gate | 1885152 | 0 | 950068 | 368357 | 504675 | 16813 | 0 | 45239 | 0.00 |
| Eldrazi Displacer Flicker | on | consider | 257037 | 0 | 182451 | 18331 | 45734 | 907 | 0 | 9614 | 0.00 |
| Eldrazi Displacer Flicker | aug | gate | 1150609 | 255537 | 606569 | 240056 | 707 | 1877 | 6083 | 39780 | 5.22 |
| Eldrazi Displacer Flicker | aug | consider | 56146 | 11516 | 38079 | 3641 | 226 | 115 | 312 | 2257 | 0.11 |
| Eldrazi Displacer Flicker | augd | gate | 1067026 | 255166 | 544270 | 224284 | 728 | 1886 | 0 | 40692 | 0.00 |
| Eldrazi Displacer Flicker | augd | consider | 63779 | 13282 | 40186 | 5728 | 228 | 145 | 0 | 4210 | 0.00 |
| Accomplished Alchemist | on | gate | 1959610 | 0 | 1372775 | 338799 | 118157 | 24918 | 0 | 104961 | 0.00 |
| Accomplished Alchemist | on | consider | 605577 | 0 | 559827 | 11326 | 27720 | 1247 | 0 | 4866 | 0.00 |
| Accomplished Alchemist | aug | gate | 1316244 | 672525 | 363601 | 170463 | 853 | 10219 | 7192 | 91391 | 10.48 |
| Accomplished Alchemist | aug | consider | 83872 | 6626 | 73148 | 3369 | 412 | 143 | 25 | 149 | 0.00 |
| Accomplished Alchemist | augd | gate | 1315322 | 672814 | 362818 | 170030 | 851 | 10219 | 0 | 98590 | 0.00 |
| Accomplished Alchemist | augd | consider | 85045 | 6850 | 73966 | 3472 | 415 | 145 | 0 | 197 | 0.00 |
