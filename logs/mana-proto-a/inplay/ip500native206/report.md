# Prototype A in play: `ip500native206`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i46`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 500 | 489.9 | -- | 5.43 | 14 | 491 | 5.702 +- 0.039 | -- | -- | -- |
| Sea Creatures | augpc | 500 | 703.1 | +43.5% | 5.43 | 14 | 491 | 5.700 +- 0.039 | 1 | 0 / 1 | -0.002 +- 0.002 |
| Sea Creatures | augideal | 500 | 710.0 | +44.9% | 5.43 | 14 | 491 | 5.700 +- 0.039 | 1 | 0 / 1 | -0.002 +- 0.002 |
| Jumbo Cactuar | off | 500 | 192.2 | -- | 4.18 | 32 | 500 | 4.054 +- 0.034 | -- | -- | -- |
| Jumbo Cactuar | augpc | 500 | 230.4 | +19.9% | 4.79 | 33 | 500 | 4.054 +- 0.034 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | augideal | 500 | 233.2 | +21.4% | 4.79 | 33 | 500 | 4.054 +- 0.034 | 4 | 0 / 0 | +0.000 +- 0.000 |
| Elves | off | 500 | 52.4 | -- | 0.90 | 1 | 499 | 4.176 +- 0.026 | -- | -- | -- |
| Elves | augpc | 500 | 70.3 | +34.2% | 0.95 | 0 | 499 | 4.170 +- 0.026 | 22 | 0 / 3 | -0.006 +- 0.003 |
| Elves | augideal | 500 | 67.3 | +28.6% | 0.90 | 0 | 499 | 4.160 +- 0.027 | 60 | 0 / 8 | -0.016 +- 0.006 |
| NivMizzetCombo | off | 500 | 975.3 | -- | 13.74 | 1248 | 499 | 4.438 +- 0.034 | -- | -- | -- |
| NivMizzetCombo | augpc | 500 | 1382.7 | +41.8% | 13.83 | 1227 | 499 | 4.434 +- 0.034 | 43 | 2 / 4 | -0.004 +- 0.005 |
| NivMizzetCombo | augideal | 500 | 1466.7 | +50.4% | 13.83 | 1227 | 499 | 4.434 +- 0.034 | 43 | 2 / 4 | -0.004 +- 0.005 |
| Eldrazi Displacer Flicker | off | 500 | 939.9 | -- | 5.49 | 18 | 498 | 4.006 +- 0.037 | -- | -- | -- |
| Eldrazi Displacer Flicker | augpc | 500 | 1283.8 | +36.6% | 6.39 | 18 | 498 | 4.000 +- 0.037 | 59 | 1 / 4 | -0.006 +- 0.004 |
| Eldrazi Displacer Flicker | augideal | 500 | 1375.3 | +46.3% | 6.36 | 18 | 498 | 3.996 +- 0.037 | 46 | 0 / 5 | -0.010 +- 0.004 |
| Accomplished Alchemist | off | 500 | 688.4 | -- | 9.23 | 43 | 492 | 4.908 +- 0.049 | -- | -- | -- |
| Accomplished Alchemist | augpc | 500 | 977.8 | +42.0% | 9.39 | 44 | 492 | 4.906 +- 0.049 | 76 | 1 / 2 | -0.002 +- 0.003 |
| Accomplished Alchemist | augideal | 500 | 1011.4 | +46.9% | 9.39 | 44 | 492 | 4.908 +- 0.049 | 83 | 2 / 2 | +0.000 +- 0.004 |
| Mirrorwing Dragon | off | 500 | 133.7 | -- | 2.40 | 45 | 499 | 4.174 +- 0.039 | -- | -- | -- |
| Mirrorwing Dragon | augpc | 500 | 166.7 | +24.7% | 2.39 | 41 | 499 | 4.174 +- 0.039 | 6 | 0 / 0 | +0.000 +- 0.000 |
| Mirrorwing Dragon | augideal | 500 | 168.4 | +25.9% | 2.39 | 41 | 499 | 4.174 +- 0.039 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | off | 500 | 268.4 | -- | 8.03 | 127 | 500 | 3.740 +- 0.038 | -- | -- | -- |
| Goblins | augpc | 500 | 310.7 | +15.8% | 8.20 | 132 | 500 | 3.740 +- 0.038 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | augideal | 500 | 325.0 | +21.1% | 8.15 | 132 | 500 | 3.740 +- 0.038 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Fungus | off | 500 | 155.0 | -- | 3.10 | 13 | 500 | 4.554 +- 0.028 | -- | -- | -- |
| Fungus | augpc | 500 | 172.0 | +10.9% | 3.12 | 13 | 500 | 4.554 +- 0.028 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Fungus | augideal | 500 | 172.1 | +11.0% | 3.12 | 13 | 500 | 4.554 +- 0.028 | 3 | 0 / 0 | +0.000 +- 0.000 |
| Midrange Burn | off | 500 | 260.4 | -- | 6.16 | 344 | 496 | 4.358 +- 0.046 | -- | -- | -- |
| Midrange Burn | augpc | 500 | 327.2 | +25.6% | 6.17 | 339 | 496 | 4.358 +- 0.046 | 8 | 0 / 0 | +0.000 +- 0.000 |
| Midrange Burn | augideal | 500 | 330.1 | +26.8% | 6.17 | 339 | 496 | 4.358 +- 0.046 | 8 | 0 / 0 | +0.000 +- 0.000 |
| 1 Drop Burn | off | 500 | 62.1 | -- | 1.88 | 12 | 500 | 3.668 +- 0.033 | -- | -- | -- |
| 1 Drop Burn | augpc | 500 | 67.8 | +9.2% | 1.88 | 12 | 500 | 3.668 +- 0.033 | 0 | 0 / 0 | +0.000 +- 0.000 |
| 1 Drop Burn | augideal | 500 | 68.1 | +9.7% | 1.88 | 12 | 500 | 3.668 +- 0.033 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Modern RW Burn | off | 500 | 175.4 | -- | 4.28 | 225 | 500 | 3.784 +- 0.029 | -- | -- | -- |
| Modern RW Burn | augpc | 500 | 198.9 | +13.4% | 4.28 | 225 | 500 | 3.784 +- 0.029 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Modern RW Burn | augideal | 500 | 198.8 | +13.4% | 4.28 | 225 | 500 | 3.784 +- 0.029 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augpc | 2734 | 3848 | 1.7 | 5.47 |
| Goblins | augideal | 1264 | 1697 | 0.9 | 2.53 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augpc | gate | 18150396 | 47260 | 18103136 | 0 | 2321065 | 26.3 | 3.7% |
| Sea Creatures | augpc | consider | 4283821 | 224265 | 4059556 | 0 | 1238399 | 44.9 | 6.4% |
| Sea Creatures | augideal | gate | 18150246 | 55145 | 18095101 | 0 | 2305829 | 34.2 | 4.8% |
| Sea Creatures | augideal | consider | 4189689 | 231770 | 3957919 | 0 | 1200515 | 47.6 | 6.7% |
| Jumbo Cactuar | augpc | gate | 18884103 | 11070 | 18873033 | 0 | 5154561 | 13.5 | 5.9% |
| Jumbo Cactuar | augpc | consider | 166994 | 4703 | 162291 | 0 | 72091 | 1.2 | 0.5% |
| Jumbo Cactuar | augideal | gate | 18879299 | 11467 | 18867832 | 0 | 5155015 | 15.8 | 6.8% |
| Jumbo Cactuar | augideal | consider | 166053 | 5116 | 160937 | 0 | 71536 | 1.4 | 0.6% |
| Elves | augpc | gate | 3002323 | 22096 | 2980227 | 0 | 1866068 | 7.4 | 10.5% |
| Elves | augpc | consider | 8163 | 3849 | 4314 | 0 | 7625 | 0.1 | 0.1% |
| Elves | augideal | gate | 2896974 | 16937 | 2880037 | 0 | 1802376 | 8.7 | 13.0% |
| Elves | augideal | consider | 8303 | 3969 | 4334 | 0 | 7716 | 0.1 | 0.1% |
| NivMizzetCombo | augpc | gate | 15168924 | 35049 | 15133875 | 0 | 4625025 | 73.8 | 5.3% |
| NivMizzetCombo | augpc | consider | 437354 | 84721 | 352633 | 0 | 283217 | 12.4 | 0.9% |
| NivMizzetCombo | augideal | gate | 15168924 | 35049 | 15133875 | 0 | 4665545 | 85.8 | 5.8% |
| NivMizzetCombo | augideal | consider | 437354 | 84721 | 352633 | 0 | 281577 | 14.0 | 1.0% |
| Eldrazi Displacer Flicker | augpc | gate | 40630663 | 93100 | 40474917 | 62646 | 12414806 | 190.0 | 14.8% |
| Eldrazi Displacer Flicker | augpc | consider | 1951554 | 62452 | 1870982 | 18120 | 1060567 | 17.1 | 1.3% |
| Eldrazi Displacer Flicker | augideal | gate | 40673409 | 75430 | 40536515 | 61464 | 12415807 | 240.9 | 17.5% |
| Eldrazi Displacer Flicker | augideal | consider | 1934671 | 67426 | 1848680 | 18565 | 1038653 | 19.4 | 1.4% |
| Accomplished Alchemist | augpc | gate | 32928641 | 629639 | 30114472 | 2184530 | 9461426 | 111.0 | 11.4% |
| Accomplished Alchemist | augpc | consider | 1172669 | 30678 | 1023574 | 118417 | 526505 | 9.4 | 1.0% |
| Accomplished Alchemist | augideal | gate | 33321591 | 615558 | 30476003 | 2230030 | 9479981 | 130.5 | 12.9% |
| Accomplished Alchemist | augideal | consider | 1173867 | 30747 | 1024662 | 118458 | 524372 | 9.6 | 1.0% |
| Mirrorwing Dragon | augpc | gate | 417704 | 939 | 324746 | 92019 | 189715 | 11.3 | 6.7% |
| Mirrorwing Dragon | augpc | consider | 29791 | 10231 | 9042 | 10518 | 20342 | 2.7 | 1.6% |
| Mirrorwing Dragon | augideal | gate | 415569 | 925 | 323469 | 91175 | 188379 | 11.6 | 6.9% |
| Mirrorwing Dragon | augideal | consider | 28527 | 9969 | 8401 | 10157 | 19275 | 2.7 | 1.6% |
| Goblins | augpc | gate | 3570451 | 15621 | 3410524 | 144306 | 1871991 | 5.9 | 1.9% |
| Goblins | augpc | consider | 54925 | 1749 | 50310 | 2866 | 46522 | 0.4 | 0.1% |
| Goblins | augideal | gate | 3552062 | 15618 | 3392138 | 144306 | 1860340 | 6.9 | 2.1% |
| Goblins | augideal | consider | 54737 | 1717 | 50154 | 2866 | 46368 | 0.4 | 0.1% |
| Fungus | augpc | gate | 1578587 | 9425 | 1569162 | 0 | 524210 | 3.3 | 1.9% |
| Fungus | augpc | consider | 32240 | 9060 | 23180 | 0 | 19879 | 0.6 | 0.4% |
| Fungus | augideal | gate | 1578801 | 9820 | 1568981 | 0 | 522696 | 4.0 | 2.3% |
| Fungus | augideal | consider | 32155 | 9115 | 23040 | 0 | 19839 | 0.6 | 0.4% |
| Midrange Burn | augpc | gate | 16208225 | 6189 | 15823359 | 378677 | 36100 | 28.9 | 8.8% |
| Midrange Burn | augpc | consider | 1517879 | 63610 | 1348327 | 105942 | 112983 | 9.4 | 2.9% |
| Midrange Burn | augideal | gate | 16208225 | 6189 | 15823359 | 378677 | 36117 | 30.4 | 9.2% |
| Midrange Burn | augideal | consider | 1517879 | 63610 | 1348327 | 105942 | 112989 | 9.9 | 3.0% |
| 1 Drop Burn | augpc | gate | 218732 | 0 | 218732 | 0 | 0 | 0.0 | 0.0% |
| 1 Drop Burn | augpc | consider | 89075 | 7875 | 81200 | 0 | 12639 | 0.2 | 0.3% |
| 1 Drop Burn | augideal | gate | 218732 | 0 | 218732 | 0 | 0 | 0.0 | 0.1% |
| 1 Drop Burn | augideal | consider | 89075 | 7875 | 81200 | 0 | 12627 | 0.2 | 0.3% |
| Modern RW Burn | augpc | gate | 598940 | 0 | 598940 | 0 | 0 | 0.1 | 0.0% |
| Modern RW Burn | augpc | consider | 113085 | 17304 | 95781 | 0 | 31479 | 0.4 | 0.2% |
| Modern RW Burn | augideal | gate | 598940 | 0 | 598940 | 0 | 0 | 0.1 | 0.0% |
| Modern RW Burn | augideal | consider | 113085 | 17304 | 95781 | 0 | 31496 | 0.4 | 0.2% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | augpc | gate | 18150396 | 14761885 | 2321065 | 720276 | 3940 | 17452 | 0 | 325778 | 0.00 |
| Sea Creatures | augpc | consider | 4283821 | 2290689 | 1238399 | 527096 | 41454 | 26521 | 0 | 159662 | 0.00 |
| Sea Creatures | augideal | gate | 18150246 | 14761743 | 2305829 | 730061 | 25708 | 0 | 0 | 326905 | 0.00 |
| Sea Creatures | augideal | consider | 4189689 | 2259481 | 1200515 | 521199 | 70620 | 0 | 0 | 137874 | 0.00 |
| Jumbo Cactuar | augpc | gate | 18884103 | 13359258 | 5154561 | 286919 | 1607 | 1700 | 0 | 80058 | 0.00 |
| Jumbo Cactuar | augpc | consider | 166994 | 72252 | 72091 | 8638 | 783 | 640 | 0 | 12590 | 0.00 |
| Jumbo Cactuar | augideal | gate | 18879299 | 13354687 | 5155015 | 286097 | 3542 | 0 | 0 | 79958 | 0.00 |
| Jumbo Cactuar | augideal | consider | 166053 | 72213 | 71536 | 8634 | 1570 | 0 | 0 | 12100 | 0.00 |
| Elves | augpc | gate | 3002323 | 792635 | 1866068 | 307175 | 3975 | 2859 | 0 | 29611 | 0.00 |
| Elves | augpc | consider | 8163 | 43 | 7625 | 15 | 410 | 38 | 0 | 32 | 0.00 |
| Elves | augideal | gate | 2896974 | 742391 | 1802376 | 319790 | 5195 | 0 | 0 | 27222 | 0.00 |
| Elves | augideal | consider | 8303 | 43 | 7716 | 24 | 481 | 0 | 0 | 39 | 0.00 |
| NivMizzetCombo | augpc | gate | 15168924 | 8296051 | 4625025 | 133768 | 11289 | 319 | 0 | 2102472 | 0.00 |
| NivMizzetCombo | augpc | consider | 437354 | 63944 | 283217 | 22198 | 22364 | 525 | 0 | 45106 | 0.00 |
| NivMizzetCombo | augideal | gate | 15168924 | 8296051 | 4665545 | 132855 | 11633 | 0 | 0 | 2062840 | 0.00 |
| NivMizzetCombo | augideal | consider | 437354 | 63944 | 281577 | 22388 | 22976 | 0 | 0 | 46469 | 0.00 |
| Eldrazi Displacer Flicker | augpc | gate | 40630663 | 22475062 | 12414806 | 4397327 | 11125 | 42717 | 0 | 1289626 | 0.00 |
| Eldrazi Displacer Flicker | augpc | consider | 1951554 | 562592 | 1060567 | 218115 | 14076 | 3483 | 0 | 92721 | 0.00 |
| Eldrazi Displacer Flicker | augideal | gate | 40673409 | 22483540 | 12415807 | 4418619 | 38309 | 0 | 0 | 1317134 | 0.00 |
| Eldrazi Displacer Flicker | augideal | consider | 1934671 | 569062 | 1038653 | 219835 | 18923 | 0 | 0 | 88198 | 0.00 |
| Accomplished Alchemist | augpc | gate | 32928641 | 18605683 | 9461426 | 3272043 | 67957 | 58162 | 0 | 1463370 | 0.00 |
| Accomplished Alchemist | augpc | consider | 1172669 | 592516 | 526505 | 38887 | 4762 | 1621 | 0 | 8378 | 0.00 |
| Accomplished Alchemist | augideal | gate | 33321591 | 18915845 | 9479981 | 3310107 | 110239 | 0 | 0 | 1505419 | 0.00 |
| Accomplished Alchemist | augideal | consider | 1173867 | 592868 | 524372 | 40957 | 6522 | 0 | 0 | 9148 | 0.00 |
| Mirrorwing Dragon | augpc | gate | 417704 | 125752 | 189715 | 71494 | 19497 | 9290 | 0 | 1956 | 0.00 |
| Mirrorwing Dragon | augpc | consider | 29791 | 309 | 20342 | 2913 | 5009 | 1180 | 0 | 38 | 0.00 |
| Mirrorwing Dragon | augideal | gate | 415569 | 125520 | 188379 | 71210 | 28527 | 0 | 0 | 1933 | 0.00 |
| Mirrorwing Dragon | augideal | consider | 28527 | 309 | 19275 | 2787 | 6122 | 0 | 0 | 34 | 0.00 |
| Goblins | augpc | gate | 3570451 | 1507896 | 1871991 | 150341 | 1601 | 965 | 0 | 37657 | 0.00 |
| Goblins | augpc | consider | 54925 | 0 | 46522 | 6973 | 277 | 43 | 0 | 1110 | 0.00 |
| Goblins | augideal | gate | 3552062 | 1501039 | 1860340 | 150470 | 2567 | 0 | 0 | 37646 | 0.00 |
| Goblins | augideal | consider | 54737 | 0 | 46368 | 6942 | 304 | 0 | 0 | 1123 | 0.00 |
| Fungus | augpc | gate | 1578587 | 903475 | 524210 | 141992 | 1573 | 1417 | 0 | 5920 | 0.00 |
| Fungus | augpc | consider | 32240 | 6112 | 19879 | 3739 | 1761 | 432 | 0 | 317 | 0.00 |
| Fungus | augideal | gate | 1578801 | 903457 | 522696 | 143691 | 3160 | 0 | 0 | 5797 | 0.00 |
| Fungus | augideal | consider | 32155 | 6110 | 19839 | 3727 | 2215 | 0 | 0 | 264 | 0.00 |
| Midrange Burn | augpc | gate | 16208225 | 15783927 | 36100 | 3332 | 384866 | 0 | 0 | 0 | 0.00 |
| Midrange Burn | augpc | consider | 1517879 | 1253015 | 112983 | 34757 | 117124 | 0 | 0 | 0 | 0.00 |
| Midrange Burn | augideal | gate | 16208225 | 15783927 | 36117 | 3315 | 384866 | 0 | 0 | 0 | 0.00 |
| Midrange Burn | augideal | consider | 1517879 | 1253015 | 112989 | 34763 | 117112 | 0 | 0 | 0 | 0.00 |
| 1 Drop Burn | augpc | gate | 218732 | 218732 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| 1 Drop Burn | augpc | consider | 89075 | 73547 | 12639 | 1574 | 1315 | 0 | 0 | 0 | 0.00 |
| 1 Drop Burn | augideal | gate | 218732 | 218732 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| 1 Drop Burn | augideal | consider | 89075 | 73547 | 12627 | 1579 | 1322 | 0 | 0 | 0 | 0.00 |
| Modern RW Burn | augpc | gate | 598940 | 598940 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Modern RW Burn | augpc | consider | 113085 | 75877 | 31479 | 3341 | 2388 | 0 | 0 | 0 | 0.00 |
| Modern RW Burn | augideal | gate | 598940 | 598940 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Modern RW Burn | augideal | consider | 113085 | 75877 | 31496 | 3335 | 2377 | 0 | 0 | 0 | 0.00 |
