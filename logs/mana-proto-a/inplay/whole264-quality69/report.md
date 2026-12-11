# Prototype A in play: `whole264-quality69`

1000 games per deck per arm, seeds/game indices from 995000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i54`.

Resumed measurement: only finished jobs contribute; every arm of an incomplete deck was rerun together, preserving per-deck CPU comparisons.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 Drop Burn | off | 1000 | 147.2 | -- | 3.27 | 4 | 999 | 3.641 +- 0.025 | -- | -- | -- |
| 1 Drop Burn | augnative | 1000 | 158.1 | +7.4% | 3.27 | 4 | 999 | 3.640 +- 0.025 | 1 | 0 / 1 | -0.001 +- 0.001 |
| Accomplished Alchemist | off | 1000 | 1951.4 | -- | 21.41 | 64 | 983 | 4.862 +- 0.034 | -- | -- | -- |
| Accomplished Alchemist | augnative | 1000 | 2843.1 | +45.7% | 22.20 | 62 | 982 | 4.876 +- 0.034 | 153 | 12 / 5 | +0.014 +- 0.007 |
| Angels | off | 1000 | 62.3 | -- | 1.14 | 2 | 998 | 4.604 +- 0.020 | -- | -- | -- |
| Angels | augnative | 1000 | 69.6 | +11.6% | 1.14 | 2 | 998 | 4.604 +- 0.020 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Anti-Lifegain | off | 1000 | 202.1 | -- | 3.84 | 123 | 998 | 4.220 +- 0.028 | -- | -- | -- |
| Anti-Lifegain | augnative | 1000 | 226.7 | +12.2% | 3.84 | 123 | 998 | 4.220 +- 0.028 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Auras | off | 1000 | 147.2 | -- | 3.18 | 9 | 999 | 4.103 +- 0.017 | -- | -- | -- |
| Auras | augnative | 1000 | 162.4 | +10.4% | 3.19 | 9 | 999 | 4.103 +- 0.017 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Beasts | off | 1000 | 1576.8 | -- | 22.75 | 176 | 1000 | 4.980 +- 0.016 | -- | -- | -- |
| Beasts | augnative | 1000 | 1733.3 | +9.9% | 22.95 | 176 | 1000 | 4.980 +- 0.016 | 9 | 0 / 0 | +0.000 +- 0.000 |
| Black Drain | off | 1000 | 179.1 | -- | 3.85 | 55 | 986 | 5.478 +- 0.031 | -- | -- | -- |
| Black Drain | augnative | 1000 | 202.5 | +13.0% | 3.84 | 54 | 986 | 5.478 +- 0.031 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Blood Sun | off | 1000 | 17280.5 | -- | 471.60 | 7411 | 906 | 5.280 +- 0.055 | -- | -- | -- |
| Blood Sun | augnative | 1000 | 19802.5 | +14.6% | 471.55 | 7537 | 907 | 5.281 +- 0.055 | 73 | 12 / 14 | +0.001 +- 0.006 |
| Boars | off | 1000 | 443.4 | -- | 8.77 | 29 | 1000 | 4.735 +- 0.019 | -- | -- | -- |
| Boars | augnative | 1000 | 511.0 | +15.2% | 9.56 | 34 | 1000 | 4.735 +- 0.019 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Breaching Dragonstorm | off | 1000 | 2.0 | -- | 0.06 | 0 | 999 | 3.102 +- 0.014 | -- | -- | -- |
| Breaching Dragonstorm | augnative | 1000 | 2.7 | +34.0% | 0.06 | 0 | 999 | 3.102 +- 0.014 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Bruna | off | 1000 | 925.8 | -- | 14.50 | 199 | 989 | 4.790 +- 0.033 | -- | -- | -- |
| Bruna | augnative | 1000 | 1254.9 | +35.6% | 14.87 | 201 | 989 | 4.789 +- 0.033 | 13 | 1 / 2 | -0.001 +- 0.002 |
| Burn | off | 1000 | 94.0 | -- | 2.12 | 10 | 997 | 4.348 +- 0.027 | -- | -- | -- |
| Burn | augnative | 1000 | 102.1 | +8.6% | 2.12 | 10 | 997 | 4.348 +- 0.027 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Clerics | off | 1000 | 268.6 | -- | 4.44 | 58 | 998 | 5.082 +- 0.026 | -- | -- | -- |
| Clerics | augnative | 1000 | 297.2 | +10.6% | 4.44 | 58 | 998 | 5.082 +- 0.026 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Colossus Hammer | off | 1000 | 47.3 | -- | 1.62 | 9 | 1000 | 3.355 +- 0.030 | -- | -- | -- |
| Colossus Hammer | augnative | 1000 | 52.6 | +11.2% | 1.61 | 9 | 1000 | 3.355 +- 0.030 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Creature Burn | off | 1000 | 212.0 | -- | 10.10 | 94 | 996 | 4.734 +- 0.025 | -- | -- | -- |
| Creature Burn | augnative | 1000 | 284.0 | +34.0% | 10.10 | 94 | 996 | 4.734 +- 0.025 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Creature Giving | off | 1000 | 863.3 | -- | 13.70 | 11 | 999 | 4.600 +- 0.020 | -- | -- | -- |
| Creature Giving | augnative | 1000 | 982.8 | +13.8% | 13.66 | 10 | 999 | 4.600 +- 0.020 | 3 | 0 / 0 | +0.000 +- 0.000 |
| Critter Lifegain | off | 1000 | 47.4 | -- | 0.82 | 0 | 1000 | 4.267 +- 0.015 | -- | -- | -- |
| Critter Lifegain | augnative | 1000 | 49.7 | +4.9% | 0.82 | 0 | 1000 | 4.267 +- 0.015 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Dragons | off | 1000 | 99.7 | -- | 1.98 | 12 | 988 | 5.570 +- 0.027 | -- | -- | -- |
| Dragons | augnative | 1000 | 107.3 | +7.7% | 1.89 | 4 | 988 | 5.570 +- 0.027 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Dragonstorm | off | 1000 | 197.4 | -- | 1.80 | 10 | 990 | 4.379 +- 0.038 | -- | -- | -- |
| Dragonstorm | augnative | 1000 | 218.3 | +10.6% | 1.85 | 10 | 990 | 4.378 +- 0.038 | 30 | 0 / 1 | -0.001 +- 0.001 |
| Eldrazi Displacer Flicker | off | 1000 | 1540.1 | -- | 11.35 | 32 | 1000 | 4.027 +- 0.027 | -- | -- | -- |
| Eldrazi Displacer Flicker | augnative | 1000 | 2212.6 | +43.7% | 11.93 | 32 | 1000 | 4.032 +- 0.027 | 110 | 8 / 3 | +0.005 +- 0.003 |
| Elves | off | 1000 | 98.1 | -- | 1.56 | 0 | 999 | 4.220 +- 0.018 | -- | -- | -- |
| Elves | augnative | 1000 | 125.0 | +27.4% | 1.53 | 0 | 999 | 4.208 +- 0.018 | 105 | 3 / 15 | -0.012 +- 0.004 |
| Five Colour | off | 1000 | 2329.3 | -- | 28.75 | 3055 | 999 | 4.774 +- 0.021 | -- | -- | -- |
| Five Colour | augnative | 1000 | 2955.8 | +26.9% | 29.14 | 3062 | 999 | 4.775 +- 0.021 | 5 | 1 / 0 | +0.001 +- 0.001 |
| Fluctuator | off | 1000 | 160.6 | -- | 3.46 | 6 | 999 | 3.529 +- 0.025 | -- | -- | -- |
| Fluctuator | augnative | 1000 | 175.1 | +9.0% | 3.46 | 6 | 999 | 3.529 +- 0.025 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Fungus | off | 1000 | 175.0 | -- | 5.79 | 10 | 1000 | 4.523 +- 0.019 | -- | -- | -- |
| Fungus | augnative | 1000 | 210.8 | +20.4% | 5.82 | 10 | 1000 | 4.522 +- 0.019 | 3 | 0 / 1 | -0.001 +- 0.001 |
| Galadriel | off | 1000 | 114.2 | -- | 5.02 | 8 | 979 | 4.927 +- 0.033 | -- | -- | -- |
| Galadriel | augnative | 1000 | 133.4 | +16.9% | 5.05 | 9 | 979 | 4.928 +- 0.034 | 1 | 1 / 0 | +0.001 +- 0.001 |
| Giants | off | 1000 | 185.1 | -- | 4.51 | 194 | 977 | 5.641 +- 0.033 | -- | -- | -- |
| Giants | augnative | 1000 | 209.7 | +13.3% | 4.51 | 195 | 977 | 5.641 +- 0.033 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | off | 1000 | 462.6 | -- | 14.02 | 99 | 998 | 3.660 +- 0.026 | -- | -- | -- |
| Goblins | augnative | 1000 | 561.3 | +21.3% | 14.44 | 105 | 998 | 3.661 +- 0.026 | 1 | 1 / 0 | +0.001 +- 0.001 |
| Gods | off | 1000 | 10543.2 | -- | 49.23 | 1411 | 982 | 5.529 +- 0.035 | -- | -- | -- |
| Gods | augnative | 1000 | 7879.1 | -25.3% | 57.86 | 1042 | 978 | 5.569 +- 0.037 | 202 | 57 / 19 | +0.040 +- 0.013 |
| Hinata | off | 1000 | 5994.5 | -- | 61.55 | 2315 | 991 | 5.452 +- 0.029 | -- | -- | -- |
| Hinata | augnative | 1000 | 7927.1 | +32.2% | 61.45 | 2310 | 991 | 5.453 +- 0.029 | 19 | 2 / 1 | +0.001 +- 0.002 |
| Hydras | off | 1000 | 787.7 | -- | 16.41 | 500 | 999 | 5.417 +- 0.019 | -- | -- | -- |
| Hydras | augnative | 1000 | 2680.2 | +240.2% | 16.62 | 494 | 999 | 5.416 +- 0.019 | 3 | 0 / 1 | -0.001 +- 0.001 |
| Jumbo Cactuar | off | 1000 | 387.5 | -- | 8.14 | 47 | 994 | 4.070 +- 0.027 | -- | -- | -- |
| Jumbo Cactuar | augnative | 1000 | 478.1 | +23.4% | 9.10 | 47 | 994 | 4.070 +- 0.027 | 6 | 0 / 0 | +0.000 +- 0.000 |
| Kithkin | off | 1000 | 89.1 | -- | 2.15 | 0 | 1000 | 4.476 +- 0.017 | -- | -- | -- |
| Kithkin | augnative | 1000 | 106.5 | +19.6% | 2.15 | 0 | 1000 | 4.476 +- 0.017 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Kitty Equipment | off | 1000 | 701.9 | -- | 6.69 | 216 | 982 | 3.833 +- 0.037 | -- | -- | -- |
| Kitty Equipment | augnative | 1000 | 831.8 | +18.5% | 6.69 | 216 | 982 | 3.833 +- 0.037 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Knights | off | 1000 | 34.6 | -- | 1.05 | 1 | 1000 | 4.320 +- 0.016 | -- | -- | -- |
| Knights | augnative | 1000 | 43.6 | +26.0% | 1.05 | 1 | 1000 | 4.320 +- 0.016 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Landfall | off | 1000 | 1817.6 | -- | 41.24 | 182 | 999 | 5.698 +- 0.019 | -- | -- | -- |
| Landfall | augnative | 1000 | 2093.5 | +15.2% | 40.98 | 180 | 999 | 5.696 +- 0.019 | 9 | 1 / 3 | -0.002 +- 0.002 |
| Landfall Elementals | off | 1000 | 1551.6 | -- | 22.68 | 115 | 999 | 4.321 +- 0.017 | -- | -- | -- |
| Landfall Elementals | augnative | 1000 | 1769.1 | +14.0% | 22.99 | 114 | 999 | 4.319 +- 0.017 | 16 | 0 / 2 | -0.002 +- 0.001 |
| Lifegain Heliod Combo | off | 1000 | 121.4 | -- | 2.25 | 3 | 1000 | 4.597 +- 0.022 | -- | -- | -- |
| Lifegain Heliod Combo | augnative | 1000 | 131.4 | +8.3% | 2.25 | 3 | 1000 | 4.597 +- 0.022 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Martyr Lifegain | off | 1000 | 680.6 | -- | 20.66 | 174 | 1000 | 5.108 +- 0.022 | -- | -- | -- |
| Martyr Lifegain | augnative | 1000 | 750.4 | +10.3% | 20.75 | 173 | 1000 | 5.109 +- 0.022 | 2 | 1 / 0 | +0.001 +- 0.001 |
| Maze's End | off | 1000 | 1195.0 | -- | 31.02 | 769 | 996 | 5.345 +- 0.028 | -- | -- | -- |
| Maze's End | augnative | 1000 | 1239.8 | +3.7% | 31.45 | 774 | 996 | 5.345 +- 0.028 | 8 | 0 / 0 | +0.000 +- 0.000 |
| Melira Pod | off | 1000 | 3857.4 | -- | 97.25 | 2722 | 998 | 4.591 +- 0.025 | -- | -- | -- |
| Melira Pod | augnative | 1000 | 4407.3 | +14.3% | 97.28 | 2724 | 998 | 4.591 +- 0.025 | 31 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk | off | 1000 | 128.7 | -- | 3.83 | 8 | 1000 | 4.210 +- 0.015 | -- | -- | -- |
| Merfolk | augnative | 1000 | 176.7 | +37.3% | 4.00 | 8 | 1000 | 4.210 +- 0.015 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 1000 | 986.7 | -- | 27.26 | 1448 | 999 | 5.409 +- 0.022 | -- | -- | -- |
| Merfolk Turns | augnative | 1000 | 1052.3 | +6.6% | 27.26 | 1448 | 999 | 5.408 +- 0.022 | 3 | 0 / 1 | -0.001 +- 0.001 |
| Midrange Burn | off | 1000 | 295.7 | -- | 11.78 | 239 | 997 | 4.298 +- 0.030 | -- | -- | -- |
| Midrange Burn | augnative | 1000 | 389.6 | +31.7% | 11.81 | 241 | 997 | 4.298 +- 0.030 | 22 | 0 / 0 | +0.000 +- 0.000 |
| Mill | off | 1000 | 590.2 | -- | 30.43 | 43 | 990 | 4.984 +- 0.031 | -- | -- | -- |
| Mill | augnative | 1000 | 654.5 | +10.9% | 30.66 | 44 | 990 | 4.985 +- 0.031 | 20 | 4 / 3 | +0.001 +- 0.003 |
| Minotaur | off | 1000 | 140.4 | -- | 4.14 | 6 | 1000 | 4.867 +- 0.018 | -- | -- | -- |
| Minotaur | augnative | 1000 | 172.1 | +22.5% | 4.57 | 7 | 1000 | 4.868 +- 0.018 | 1 | 1 / 0 | +0.001 +- 0.001 |
| Mirrorwing Dragon | off | 1000 | 267.7 | -- | 3.98 | 30 | 998 | 4.103 +- 0.026 | -- | -- | -- |
| Mirrorwing Dragon | augnative | 1000 | 328.0 | +22.5% | 3.98 | 30 | 998 | 4.103 +- 0.026 | 6 | 0 / 0 | +0.000 +- 0.000 |
| Modern RW Burn | off | 1000 | 233.2 | -- | 8.55 | 232 | 1000 | 3.761 +- 0.020 | -- | -- | -- |
| Modern RW Burn | augnative | 1000 | 259.1 | +11.1% | 8.55 | 232 | 1000 | 3.761 +- 0.020 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Morph | off | 1000 | 146.7 | -- | 4.55 | 189 | 1000 | 4.001 +- 0.023 | -- | -- | -- |
| Morph | augnative | 1000 | 198.4 | +35.3% | 4.55 | 189 | 1000 | 4.001 +- 0.023 | 0 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 1000 | 1320.9 | -- | 28.62 | 1230 | 999 | 4.485 +- 0.025 | -- | -- | -- |
| NivMizzetCombo | augnative | 1000 | 1847.4 | +39.9% | 28.54 | 1190 | 999 | 4.484 +- 0.025 | 81 | 8 / 9 | -0.001 +- 0.004 |
| Pirates | off | 1000 | 148.8 | -- | 4.16 | 5 | 1000 | 4.342 +- 0.016 | -- | -- | -- |
| Pirates | augnative | 1000 | 193.0 | +29.8% | 4.20 | 5 | 1000 | 4.342 +- 0.016 | 4 | 0 / 0 | +0.000 +- 0.000 |
| Prevent Damage | off | 1000 | 1768.4 | -- | 34.44 | 249 | 988 | 5.454 +- 0.026 | -- | -- | -- |
| Prevent Damage | augnative | 1000 | 2041.8 | +15.5% | 34.50 | 244 | 988 | 5.452 +- 0.026 | 15 | 0 / 2 | -0.002 +- 0.001 |
| Red Elementals | off | 1000 | 149.4 | -- | 3.32 | 3 | 999 | 4.303 +- 0.017 | -- | -- | -- |
| Red Elementals | augnative | 1000 | 174.0 | +16.4% | 3.32 | 3 | 999 | 4.303 +- 0.017 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Sea Creatures | off | 1000 | 679.6 | -- | 11.78 | 22 | 981 | 5.737 +- 0.028 | -- | -- | -- |
| Sea Creatures | augnative | 1000 | 975.4 | +43.5% | 11.76 | 21 | 981 | 5.737 +- 0.028 | 4 | 0 / 0 | +0.000 +- 0.000 |
| Selesnya Lifegain | off | 1000 | 249.0 | -- | 3.46 | 15 | 999 | 4.570 +- 0.023 | -- | -- | -- |
| Selesnya Lifegain | augnative | 1000 | 283.3 | +13.8% | 3.50 | 16 | 999 | 4.571 +- 0.023 | 3 | 1 / 0 | +0.001 +- 0.001 |
| Shadowborn Apostle | off | 1000 | 1184.8 | -- | 28.13 | 262 | 999 | 4.739 +- 0.029 | -- | -- | -- |
| Shadowborn Apostle | augnative | 1000 | 1253.8 | +5.8% | 28.13 | 259 | 999 | 4.740 +- 0.029 | 3 | 1 / 0 | +0.001 +- 0.001 |
| Slivers | off | 1000 | 37.8 | -- | 1.44 | 1 | 999 | 4.206 +- 0.015 | -- | -- | -- |
| Slivers | augnative | 1000 | 49.7 | +31.6% | 1.44 | 1 | 999 | 4.206 +- 0.015 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Snow | off | 1000 | 2804.1 | -- | 54.81 | 4789 | 996 | 5.650 +- 0.023 | -- | -- | -- |
| Snow | augnative | 1000 | 3551.7 | +26.7% | 54.58 | 4716 | 996 | 5.651 +- 0.024 | 25 | 1 / 0 | +0.001 +- 0.001 |
| Soldiers | off | 1000 | 117.5 | -- | 2.11 | 1 | 1000 | 4.212 +- 0.014 | -- | -- | -- |
| Soldiers | augnative | 1000 | 128.7 | +9.6% | 2.09 | 1 | 1000 | 4.211 +- 0.014 | 1 | 0 / 1 | -0.001 +- 0.001 |
| Spirits | off | 1000 | 230.7 | -- | 8.17 | 137 | 1000 | 4.540 +- 0.019 | -- | -- | -- |
| Spirits | augnative | 1000 | 304.0 | +31.8% | 9.19 | 157 | 1000 | 4.541 +- 0.019 | 3 | 2 / 1 | +0.001 +- 0.002 |
| Stompy Surprise | off | 1000 | 212.1 | -- | 3.57 | 2 | 1000 | 4.035 +- 0.017 | -- | -- | -- |
| Stompy Surprise | augnative | 1000 | 234.7 | +10.7% | 3.57 | 2 | 1000 | 4.035 +- 0.017 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Storage Lands | off | 1000 | 474.9 | -- | 22.37 | 28 | 945 | 6.288 +- 0.035 | -- | -- | -- |
| Storage Lands | augnative | 1000 | 583.9 | +22.9% | 22.32 | 27 | 945 | 6.287 +- 0.035 | 10 | 1 / 2 | -0.001 +- 0.002 |
| Stuffy Doll | off | 1000 | 480.7 | -- | 9.78 | 379 | 994 | 4.513 +- 0.034 | -- | -- | -- |
| Stuffy Doll | augnative | 1000 | 544.3 | +13.2% | 9.75 | 376 | 994 | 4.513 +- 0.034 | 4 | 0 / 0 | +0.000 +- 0.000 |
| Treasure Hunt | off | 1000 | 311.1 | -- | 8.74 | 29 | 992 | 4.066 +- 0.032 | -- | -- | -- |
| Treasure Hunt | augnative | 1000 | 353.4 | +13.6% | 8.75 | 29 | 992 | 4.066 +- 0.032 | 38 | 0 / 0 | +0.000 +- 0.000 |
| Treefolk | off | 1000 | 254.0 | -- | 11.74 | 21 | 999 | 5.206 +- 0.015 | -- | -- | -- |
| Treefolk | augnative | 1000 | 261.3 | +2.9% | 11.74 | 21 | 999 | 5.206 +- 0.015 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Unpredictable Cyclone | off | 1000 | 3535.6 | -- | 62.58 | 142 | 998 | 4.706 +- 0.029 | -- | -- | -- |
| Unpredictable Cyclone | augnative | 1000 | 4511.0 | +27.6% | 61.81 | 143 | 998 | 4.705 +- 0.029 | 245 | 45 / 47 | -0.001 +- 0.010 |
| Vampires | off | 1000 | 196.3 | -- | 6.85 | 70 | 1000 | 4.241 +- 0.015 | -- | -- | -- |
| Vampires | augnative | 1000 | 253.6 | +29.2% | 6.96 | 70 | 1000 | 4.241 +- 0.015 | 0 | 0 / 0 | +0.000 +- 0.000 |
| White Knights | off | 1000 | 20.2 | -- | 0.40 | 0 | 1000 | 4.136 +- 0.012 | -- | -- | -- |
| White Knights | augnative | 1000 | 18.4 | -9.1% | 0.40 | 0 | 1000 | 4.136 +- 0.012 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Worldfire | off | 1000 | 1405.6 | -- | 23.23 | 62 | 998 | 4.227 +- 0.024 | -- | -- | -- |
| Worldfire | augnative | 1000 | 1601.2 | +13.9% | 22.93 | 49 | 998 | 4.230 +- 0.024 | 57 | 12 / 9 | +0.003 +- 0.005 |
| Zombies | off | 1000 | 74.5 | -- | 1.27 | 1 | 1000 | 4.248 +- 0.019 | -- | -- | -- |
| Zombies | augnative | 1000 | 78.0 | +4.6% | 1.27 | 1 | 1000 | 4.248 +- 0.019 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augnative | 727 | 1092 | 0.6 | 0.73 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augnative | 4031641 | 135 | 322 | 57.9 |
| Goblins | augnative | 707837 | 0 | 7 | 0.5 |
| Maze's End | augnative | 1720230 | 455 | 485 | 70.5 |
| Merfolk Turns | augnative | 1668326 | 500 | 1077 | 66.8 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| 1 Drop Burn | augnative | gate | 337257 | 0 | 337257 | 0 | 0 | 0.1 | 0.0% |
| 1 Drop Burn | augnative | consider | 148702 | 16107 | 132595 | 0 | 27558 | 0.6 | 0.4% |
| Accomplished Alchemist | augnative | gate | 94190013 | 2708012 | 80012410 | 11469591 | 30386763 | 369.7 | 13.0% |
| Accomplished Alchemist | augnative | consider | 2711294 | 87561 | 2318865 | 304868 | 1505068 | 25.5 | 0.9% |
| Angels | augnative | gate | 366534 | 0 | 366534 | 0 | 243756 | 1.5 | 2.2% |
| Angels | augnative | consider | 3966 | 1970 | 1996 | 0 | 3373 | 0.1 | 0.2% |
| Anti-Lifegain | augnative | gate | 76736 | 0 | 76736 | 0 | 0 | 0.0 | 0.0% |
| Anti-Lifegain | augnative | consider | 1595 | 545 | 1050 | 0 | 397 | 0.1 | 0.0% |
| Auras | augnative | gate | 207872 | 0 | 207872 | 0 | 0 | 0.1 | 0.0% |
| Auras | augnative | consider | 17824 | 12648 | 5176 | 0 | 10849 | 0.5 | 0.3% |
| Beasts | augnative | gate | 14026843 | 14309 | 9981032 | 4031502 | 818956 | 92.8 | 5.4% |
| Beasts | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Black Drain | augnative | gate | 352965 | 0 | 352965 | 0 | 37053 | 0.4 | 0.2% |
| Black Drain | augnative | consider | 26356 | 12076 | 14280 | 0 | 15893 | 0.4 | 0.2% |
| Blood Sun | augnative | gate | 31770559 | 944 | 31769615 | 0 | 7493784 | 16.4 | 0.1% |
| Blood Sun | augnative | consider | 18579127 | 5112775 | 13466352 | 0 | 15147626 | 234.0 | 1.2% |
| Boars | augnative | gate | 2798399 | 2483 | 2795916 | 0 | 1435805 | 6.1 | 1.2% |
| Boars | augnative | consider | 5837105 | 67859 | 5769246 | 0 | 203598 | 11.0 | 2.2% |
| Breaching Dragonstorm | augnative | gate | 16962 | 0 | 16962 | 0 | 4572 | 0.1 | 2.9% |
| Breaching Dragonstorm | augnative | consider | 13 | 0 | 13 | 0 | 13 | 0.0 | 0.0% |
| Bruna | augnative | gate | 19358475 | 28489 | 19329986 | 0 | 7617241 | 61.4 | 4.9% |
| Bruna | augnative | consider | 1318491 | 128829 | 1189662 | 0 | 800375 | 22.8 | 1.8% |
| Burn | augnative | gate | 204489 | 0 | 204489 | 0 | 0 | 0.0 | 0.0% |
| Burn | augnative | consider | 15 | 4 | 11 | 0 | 0 | 0.0 | 0.0% |
| Clerics | augnative | gate | 496150 | 0 | 496150 | 0 | 0 | 0.2 | 0.1% |
| Clerics | augnative | consider | 43293 | 27500 | 15793 | 0 | 38818 | 0.8 | 0.3% |
| Colossus Hammer | augnative | gate | 273571 | 0 | 273571 | 0 | 0 | 0.0 | 0.1% |
| Colossus Hammer | augnative | consider | 15561 | 4297 | 11264 | 0 | 6691 | 0.1 | 0.3% |
| Creature Burn | augnative | gate | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Creature Burn | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Creature Giving | augnative | gate | 193859 | 0 | 193859 | 0 | 7 | 0.1 | 0.0% |
| Creature Giving | augnative | consider | 12117 | 7376 | 4741 | 0 | 6219 | 0.5 | 0.1% |
| Critter Lifegain | augnative | gate | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Critter Lifegain | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Dragons | augnative | gate | 351871 | 0 | 351871 | 0 | 102042 | 3.0 | 2.8% |
| Dragons | augnative | consider | 266309 | 7489 | 258820 | 0 | 125010 | 1.3 | 1.2% |
| Dragonstorm | augnative | gate | 1616090 | 0 | 1616090 | 0 | 1112622 | 5.2 | 2.4% |
| Dragonstorm | augnative | consider | 119365 | 1000 | 118365 | 0 | 103939 | 1.0 | 0.4% |
| Eldrazi Displacer Flicker | augnative | gate | 71126827 | 268018 | 70347452 | 511357 | 21055077 | 412.3 | 18.6% |
| Eldrazi Displacer Flicker | augnative | consider | 3628362 | 178015 | 3398651 | 51696 | 2082629 | 29.8 | 1.3% |
| Elves | augnative | gate | 4106251 | 30953 | 4075298 | 0 | 2443379 | 13.4 | 10.7% |
| Elves | augnative | consider | 2110 | 866 | 1244 | 0 | 1707 | 0.1 | 0.0% |
| Five Colour | augnative | gate | 9117265 | 212744 | 8810288 | 94233 | 6135846 | 39.2 | 1.3% |
| Five Colour | augnative | consider | 53220 | 11161 | 42059 | 0 | 30320 | 1.7 | 0.1% |
| Fluctuator | augnative | gate | 1790532 | 0 | 1790532 | 0 | 7715 | 7.1 | 4.0% |
| Fluctuator | augnative | consider | 19000 | 239 | 18761 | 0 | 6511 | 0.4 | 0.2% |
| Fungus | augnative | gate | 2773968 | 12580 | 2761388 | 0 | 900826 | 5.2 | 2.5% |
| Fungus | augnative | consider | 55116 | 16482 | 38634 | 0 | 33685 | 0.9 | 0.4% |
| Galadriel | augnative | gate | 153570 | 0 | 153570 | 0 | 26673 | 0.4 | 0.3% |
| Galadriel | augnative | consider | 20520 | 3129 | 17391 | 0 | 10260 | 0.7 | 0.6% |
| Giants | augnative | gate | 357230 | 0 | 357230 | 0 | 280220 | 3.0 | 1.4% |
| Giants | augnative | consider | 699167 | 22471 | 676696 | 0 | 602559 | 3.6 | 1.7% |
| Goblins | augnative | gate | 14092316 | 6586 | 12982239 | 1103491 | 6378954 | 29.7 | 5.3% |
| Goblins | augnative | consider | 5664 | 0 | 5664 | 0 | 4668 | 0.0 | 0.0% |
| Gods | augnative | gate | 537285381 | 1 | 66084140 | 471201240 | 461003191 | 640.7 | 8.1% |
| Gods | augnative | consider | 306125 | 94147 | 63239 | 148739 | 192464 | 12.3 | 0.2% |
| Hinata | augnative | gate | 138501881 | 2939 | 138498942 | 0 | 113330126 | 322.5 | 4.1% |
| Hinata | augnative | consider | 29188971 | 604366 | 28584605 | 0 | 18581364 | 253.7 | 3.2% |
| Hydras | augnative | gate | 175664045 | 0 | 531157 | 175132888 | 52677425 | 1404.2 | 52.4% |
| Hydras | augnative | consider | 9818772 | 37546 | 5075707 | 4705519 | 5551691 | 56.1 | 2.1% |
| Jumbo Cactuar | augnative | gate | 36527182 | 27833 | 36499349 | 0 | 10791085 | 33.0 | 6.9% |
| Jumbo Cactuar | augnative | consider | 285396 | 11472 | 273924 | 0 | 117500 | 2.2 | 0.4% |
| Kithkin | augnative | gate | 3369480 | 1674 | 1779591 | 1588215 | 1299404 | 6.9 | 6.4% |
| Kithkin | augnative | consider | 17348 | 7256 | 4571 | 5521 | 11999 | 0.2 | 0.2% |
| Kitty Equipment | augnative | gate | 127694 | 0 | 127694 | 0 | 0 | 0.0 | 0.0% |
| Kitty Equipment | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Knights | augnative | gate | 1653287 | 0 | 881770 | 771517 | 577210 | 2.7 | 6.2% |
| Knights | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Landfall | augnative | gate | 2254824 | 0 | 2254824 | 0 | 0 | 0.6 | 0.0% |
| Landfall | augnative | consider | 1081133 | 383574 | 697559 | 0 | 531472 | 24.8 | 1.2% |
| Landfall Elementals | augnative | gate | 21023101 | 0 | 16702832 | 4320269 | 13192113 | 47.2 | 2.7% |
| Landfall Elementals | augnative | consider | 443033 | 123284 | 214287 | 105462 | 292334 | 8.7 | 0.5% |
| Lifegain Heliod Combo | augnative | gate | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Lifegain Heliod Combo | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Martyr Lifegain | augnative | gate | 569331 | 0 | 297286 | 272045 | 245079 | 0.6 | 0.1% |
| Martyr Lifegain | augnative | consider | 188206 | 138511 | 42155 | 7540 | 145484 | 3.5 | 0.5% |
| Maze's End | augnative | gate | 1913755 | 437 | 193578 | 1719740 | 15440 | 25.1 | 2.0% |
| Maze's End | augnative | consider | 1776 | 742 | 999 | 35 | 891 | 0.1 | 0.0% |
| Melira Pod | augnative | gate | 3035066 | 0 | 3035066 | 0 | 0 | 1.1 | 0.0% |
| Melira Pod | augnative | consider | 1230346 | 293489 | 936857 | 0 | 641464 | 18.5 | 0.4% |
| Merfolk | augnative | gate | 15133299 | 2 | 8791997 | 6341300 | 4387451 | 24.7 | 14.0% |
| Merfolk | augnative | consider | 5492 | 2697 | 415 | 2380 | 4500 | 0.1 | 0.0% |
| Merfolk Turns | augnative | gate | 2285934 | 424 | 447477 | 1838033 | 205812 | 25.3 | 2.4% |
| Merfolk Turns | augnative | consider | 413 | 57 | 30 | 326 | 59 | 0.0 | 0.0% |
| Midrange Burn | augnative | gate | 12413206 | 9738 | 11761276 | 642192 | 53527 | 32.7 | 8.4% |
| Midrange Burn | augnative | consider | 1458930 | 159747 | 1085187 | 213996 | 288818 | 12.5 | 3.2% |
| Mill | augnative | gate | 362590 | 0 | 362590 | 0 | 0 | 0.1 | 0.0% |
| Mill | augnative | consider | 273545 | 108267 | 165278 | 0 | 138159 | 4.8 | 0.7% |
| Minotaur | augnative | gate | 7543967 | 0 | 5914095 | 1629872 | 1297183 | 11.5 | 6.7% |
| Minotaur | augnative | consider | 1313919 | 53951 | 893397 | 366571 | 438862 | 4.2 | 2.4% |
| Mirrorwing Dragon | augnative | gate | 746482 | 1497 | 585310 | 159675 | 343043 | 22.8 | 7.0% |
| Mirrorwing Dragon | augnative | consider | 928 | 117 | 686 | 125 | 591 | 0.0 | 0.0% |
| Modern RW Burn | augnative | gate | 1218373 | 0 | 1218373 | 0 | 0 | 0.1 | 0.1% |
| Modern RW Burn | augnative | consider | 108668 | 18249 | 90419 | 0 | 30306 | 0.4 | 0.1% |
| Morph | augnative | gate | 179760 | 198 | 179562 | 0 | 86449 | 0.8 | 0.4% |
| Morph | augnative | consider | 17962 | 4471 | 13491 | 0 | 5703 | 0.3 | 0.1% |
| NivMizzetCombo | augnative | gate | 30795589 | 192788 | 30602801 | 0 | 9935293 | 93.8 | 5.1% |
| NivMizzetCombo | augnative | consider | 1195422 | 169611 | 1025811 | 0 | 878076 | 18.6 | 1.0% |
| Pirates | augnative | gate | 5979125 | 3261 | 3193282 | 2782582 | 2044292 | 11.0 | 5.7% |
| Pirates | augnative | consider | 39562 | 18932 | 7236 | 13394 | 33103 | 0.6 | 0.3% |
| Prevent Damage | augnative | gate | 4354707 | 0 | 4354707 | 0 | 0 | 1.7 | 0.1% |
| Prevent Damage | augnative | consider | 742829 | 266880 | 475949 | 0 | 413084 | 16.4 | 0.8% |
| Red Elementals | augnative | gate | 1385 | 1385 | 0 | 0 | 1019 | 0.0 | 0.0% |
| Red Elementals | augnative | consider | 100 | 100 | 0 | 0 | 75 | 0.0 | 0.0% |
| Sea Creatures | augnative | gate | 38684843 | 121679 | 38563164 | 0 | 4939174 | 48.5 | 5.0% |
| Sea Creatures | augnative | consider | 9099295 | 487928 | 8611367 | 0 | 2738735 | 68.6 | 7.0% |
| Selesnya Lifegain | augnative | gate | 567279 | 0 | 567279 | 0 | 89205 | 2.4 | 0.8% |
| Selesnya Lifegain | augnative | consider | 36014 | 16667 | 19347 | 0 | 20614 | 1.5 | 0.5% |
| Shadowborn Apostle | augnative | gate | 1233415 | 0 | 1233415 | 0 | 193191 | 1.1 | 0.1% |
| Shadowborn Apostle | augnative | consider | 1398852 | 5629 | 1393223 | 0 | 377770 | 11.4 | 0.9% |
| Slivers | augnative | gate | 4005274 | 0 | 2090428 | 1914846 | 1475676 | 6.2 | 12.6% |
| Slivers | augnative | consider | 12067 | 4175 | 3764 | 4128 | 7790 | 0.1 | 0.2% |
| Snow | augnative | gate | 27425560 | 0 | 27425560 | 0 | 14757365 | 92.7 | 2.6% |
| Snow | augnative | consider | 5192202 | 1487822 | 3704380 | 0 | 3817266 | 99.1 | 2.8% |
| Soldiers | augnative | gate | 2099874 | 0 | 1105033 | 994841 | 743187 | 5.2 | 4.0% |
| Soldiers | augnative | consider | 816 | 540 | 52 | 224 | 768 | 0.0 | 0.0% |
| Spirits | augnative | gate | 13925963 | 0 | 7330813 | 6595150 | 5602907 | 19.7 | 6.5% |
| Spirits | augnative | consider | 5410039 | 151924 | 2451379 | 2806736 | 2806710 | 13.2 | 4.3% |
| Stompy Surprise | augnative | gate | 250458 | 0 | 250458 | 0 | 32023 | 0.5 | 0.2% |
| Stompy Surprise | augnative | consider | 6412 | 2515 | 3897 | 0 | 2649 | 0.2 | 0.1% |
| Storage Lands | augnative | gate | 7428311 | 1841 | 7426470 | 0 | 6519493 | 16.4 | 2.8% |
| Storage Lands | augnative | consider | 1805561 | 83056 | 1722505 | 0 | 1568597 | 20.7 | 3.5% |
| Stuffy Doll | augnative | gate | 4318754 | 0 | 4318754 | 0 | 12216 | 8.9 | 1.6% |
| Stuffy Doll | augnative | consider | 279559 | 13111 | 266448 | 0 | 15873 | 1.9 | 0.4% |
| Treasure Hunt | augnative | gate | 405185 | 161 | 238944 | 166080 | 133650 | 2.6 | 0.7% |
| Treasure Hunt | augnative | consider | 3787 | 2466 | 1262 | 59 | 2355 | 0.2 | 0.1% |
| Treefolk | augnative | gate | 40 | 0 | 40 | 0 | 23 | 0.0 | 0.0% |
| Treefolk | augnative | consider | 1053 | 12 | 1041 | 0 | 681 | 0.0 | 0.0% |
| Unpredictable Cyclone | augnative | gate | 153524072 | 10111 | 122104356 | 31409605 | 27142041 | 194.4 | 4.3% |
| Unpredictable Cyclone | augnative | consider | 1982597 | 524780 | 1457817 | 0 | 1421459 | 61.0 | 1.4% |
| Vampires | augnative | gate | 9602736 | 0 | 5530051 | 4072685 | 3152341 | 13.6 | 5.4% |
| Vampires | augnative | consider | 113625 | 58892 | 32853 | 21880 | 75080 | 1.3 | 0.5% |
| White Knights | augnative | gate | 129209 | 0 | 79346 | 49863 | 34791 | 0.2 | 1.3% |
| White Knights | augnative | consider | 678 | 230 | 284 | 164 | 610 | 0.0 | 0.1% |
| Worldfire | augnative | gate | 13014621 | 0 | 13014621 | 0 | 4503741 | 17.6 | 1.1% |
| Worldfire | augnative | consider | 3195128 | 341976 | 2853152 | 0 | 2132558 | 36.5 | 2.3% |
| Zombies | augnative | gate | 110766 | 0 | 62177 | 48589 | 46335 | 0.4 | 0.5% |
| Zombies | augnative | consider | 20256 | 2957 | 16531 | 768 | 18217 | 0.1 | 0.2% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 Drop Burn | augnative | gate | 337257 | 337257 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| 1 Drop Burn | augnative | consider | 148702 | 115923 | 27558 | 2805 | 2416 | 0 | 0 | 0 | 0.00 |
| Accomplished Alchemist | augnative | gate | 94190013 | 51319274 | 30386763 | 8812899 | 442952 | 0 | 0 | 3228125 | 0.00 |
| Accomplished Alchemist | augnative | consider | 2711294 | 1044086 | 1505068 | 119772 | 17226 | 0 | 0 | 25142 | 0.00 |
| Angels | augnative | gate | 366534 | 58068 | 243756 | 64710 | 0 | 0 | 0 | 0 | 0.00 |
| Angels | augnative | consider | 3966 | 28 | 3373 | 299 | 266 | 0 | 0 | 0 | 0.00 |
| Anti-Lifegain | augnative | gate | 76736 | 76736 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Anti-Lifegain | augnative | consider | 1595 | 899 | 397 | 61 | 238 | 0 | 0 | 0 | 0.00 |
| Auras | augnative | gate | 207872 | 207872 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Auras | augnative | consider | 17824 | 2918 | 10849 | 832 | 3225 | 0 | 0 | 0 | 0.00 |
| Beasts | augnative | gate | 14026843 | 8668401 | 818956 | 3763005 | 7705 | 0 | 0 | 768724 | 0.00 |
| Beasts | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Black Drain | augnative | gate | 352965 | 310965 | 37053 | 2336 | 0 | 0 | 0 | 2611 | 0.00 |
| Black Drain | augnative | consider | 26356 | 8768 | 15893 | 453 | 1198 | 0 | 0 | 44 | 0.00 |
| Blood Sun | augnative | gate | 31770559 | 23974549 | 7493784 | 0 | 59 | 0 | 0 | 302167 | 0.00 |
| Blood Sun | augnative | consider | 18579127 | 1598518 | 15147626 | 1015931 | 735597 | 0 | 0 | 81455 | 0.00 |
| Boars | augnative | gate | 2798399 | 1108536 | 1435805 | 252672 | 584 | 0 | 0 | 802 | 0.00 |
| Boars | augnative | consider | 5837105 | 5572201 | 203598 | 43788 | 16904 | 0 | 0 | 614 | 0.00 |
| Breaching Dragonstorm | augnative | gate | 16962 | 5057 | 4572 | 4755 | 0 | 0 | 0 | 2578 | 0.00 |
| Breaching Dragonstorm | augnative | consider | 13 | 0 | 13 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Bruna | augnative | gate | 19358475 | 8586021 | 7617241 | 3067243 | 9266 | 0 | 0 | 78704 | 0.00 |
| Bruna | augnative | consider | 1318491 | 161039 | 800375 | 302644 | 43911 | 0 | 0 | 10522 | 0.00 |
| Burn | augnative | gate | 204489 | 204489 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Burn | augnative | consider | 15 | 10 | 0 | 1 | 4 | 0 | 0 | 0 | 0.00 |
| Clerics | augnative | gate | 496150 | 496150 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Clerics | augnative | consider | 43293 | 2426 | 38818 | 789 | 1260 | 0 | 0 | 0 | 0.00 |
| Colossus Hammer | augnative | gate | 273571 | 273571 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Colossus Hammer | augnative | consider | 15561 | 8344 | 6691 | 172 | 354 | 0 | 0 | 0 | 0.00 |
| Creature Burn | augnative | gate | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Creature Burn | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Creature Giving | augnative | gate | 193859 | 193851 | 7 | 1 | 0 | 0 | 0 | 0 | 0.00 |
| Creature Giving | augnative | consider | 12117 | 2225 | 6219 | 908 | 2765 | 0 | 0 | 0 | 0.00 |
| Critter Lifegain | augnative | gate | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Critter Lifegain | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Dragons | augnative | gate | 351871 | 227200 | 102042 | 22449 | 0 | 0 | 0 | 180 | 0.00 |
| Dragons | augnative | consider | 266309 | 123649 | 125010 | 16354 | 1295 | 0 | 0 | 1 | 0.00 |
| Dragonstorm | augnative | gate | 1616090 | 366921 | 1112622 | 133321 | 0 | 0 | 0 | 3226 | 0.00 |
| Dragonstorm | augnative | consider | 119365 | 1499 | 103939 | 13307 | 318 | 0 | 0 | 302 | 0.00 |
| Eldrazi Displacer Flicker | augnative | gate | 71126827 | 36780239 | 21055077 | 8791178 | 186319 | 0 | 0 | 4314014 | 0.00 |
| Eldrazi Displacer Flicker | augnative | consider | 3628362 | 945258 | 2082629 | 383130 | 42740 | 0 | 0 | 174605 | 0.00 |
| Elves | augnative | gate | 4106251 | 1169761 | 2443379 | 434739 | 10099 | 0 | 0 | 48273 | 0.00 |
| Elves | augnative | consider | 2110 | 79 | 1707 | 6 | 279 | 0 | 0 | 39 | 0.00 |
| Five Colour | augnative | gate | 9117265 | 1469737 | 6135846 | 1471297 | 12444 | 0 | 0 | 27941 | 0.00 |
| Five Colour | augnative | consider | 53220 | 12877 | 30320 | 7201 | 2822 | 0 | 0 | 0 | 0.00 |
| Fluctuator | augnative | gate | 1790532 | 1776630 | 7715 | 0 | 0 | 0 | 0 | 6187 | 0.00 |
| Fluctuator | augnative | consider | 19000 | 9558 | 6511 | 2656 | 91 | 0 | 0 | 184 | 0.00 |
| Fungus | augnative | gate | 2773968 | 1589863 | 900826 | 269703 | 4037 | 0 | 0 | 9539 | 0.00 |
| Fungus | augnative | consider | 55116 | 9875 | 33685 | 6809 | 4069 | 0 | 0 | 678 | 0.00 |
| Galadriel | augnative | gate | 153570 | 108076 | 26673 | 8614 | 0 | 0 | 0 | 10207 | 0.00 |
| Galadriel | augnative | consider | 20520 | 69 | 10260 | 8082 | 1447 | 0 | 0 | 662 | 0.00 |
| Giants | augnative | gate | 357230 | 35034 | 280220 | 41976 | 0 | 0 | 0 | 0 | 0.00 |
| Giants | augnative | consider | 699167 | 879 | 602559 | 93217 | 2512 | 0 | 0 | 0 | 0.00 |
| Goblins | augnative | gate | 14092316 | 6461926 | 6378954 | 1072557 | 1022 | 0 | 0 | 177857 | 0.00 |
| Goblins | augnative | consider | 5664 | 0 | 4668 | 992 | 0 | 0 | 0 | 4 | 0.00 |
| Gods | augnative | gate | 537285381 | 66084140 | 461003191 | 0 | 1 | 0 | 0 | 10198049 | 0.00 |
| Gods | augnative | consider | 306125 | 30412 | 192464 | 8003 | 30938 | 0 | 0 | 44308 | 0.00 |
| Hinata | augnative | gate | 138501881 | 18377341 | 113330126 | 6613054 | 634 | 0 | 0 | 180726 | 0.00 |
| Hinata | augnative | consider | 29188971 | 4574434 | 18581364 | 5932884 | 76170 | 0 | 0 | 24119 | 0.00 |
| Hydras | augnative | gate | 175664045 | 336558 | 52677425 | 33869 | 0 | 0 | 0 | 122616193 | 0.00 |
| Hydras | augnative | consider | 9818772 | 314051 | 5551691 | 1451497 | 9250 | 0 | 0 | 2492283 | 0.00 |
| Jumbo Cactuar | augnative | gate | 36527182 | 25112990 | 10791085 | 504709 | 6359 | 0 | 0 | 112039 | 0.00 |
| Jumbo Cactuar | augnative | consider | 285396 | 140909 | 117500 | 12269 | 3148 | 0 | 0 | 11570 | 0.00 |
| Kithkin | augnative | gate | 3369480 | 1779591 | 1299404 | 0 | 213 | 0 | 0 | 290272 | 0.00 |
| Kithkin | augnative | consider | 17348 | 4469 | 11999 | 15 | 337 | 0 | 0 | 528 | 0.00 |
| Kitty Equipment | augnative | gate | 127694 | 127694 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Kitty Equipment | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Knights | augnative | gate | 1653287 | 881770 | 577210 | 0 | 0 | 0 | 0 | 194307 | 0.00 |
| Knights | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Landfall | augnative | gate | 2254824 | 2254824 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Landfall | augnative | consider | 1081133 | 182716 | 531472 | 211595 | 155350 | 0 | 0 | 0 | 0.00 |
| Landfall Elementals | augnative | gate | 21023101 | 6322857 | 13192113 | 843287 | 0 | 0 | 0 | 664844 | 0.00 |
| Landfall Elementals | augnative | consider | 443033 | 71666 | 292334 | 29741 | 23436 | 0 | 0 | 25856 | 0.00 |
| Lifegain Heliod Combo | augnative | gate | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Lifegain Heliod Combo | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Martyr Lifegain | augnative | gate | 569331 | 297286 | 245079 | 0 | 0 | 0 | 0 | 26966 | 0.00 |
| Martyr Lifegain | augnative | consider | 188206 | 31083 | 145484 | 849 | 10264 | 0 | 0 | 526 | 0.00 |
| Maze's End | augnative | gate | 1913755 | 170907 | 15440 | 1339551 | 451 | 0 | 0 | 387406 | 0.00 |
| Maze's End | augnative | consider | 1776 | 248 | 891 | 151 | 291 | 0 | 0 | 195 | 0.00 |
| Melira Pod | augnative | gate | 3035066 | 3035066 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Melira Pod | augnative | consider | 1230346 | 508836 | 641464 | 46597 | 33449 | 0 | 0 | 0 | 0.00 |
| Merfolk | augnative | gate | 15133299 | 8791997 | 4387451 | 0 | 1 | 0 | 0 | 1953850 | 0.00 |
| Merfolk | augnative | consider | 5492 | 365 | 4500 | 11 | 192 | 0 | 0 | 424 | 0.00 |
| Merfolk Turns | augnative | gate | 2285934 | 351911 | 205812 | 1263374 | 643 | 0 | 0 | 464194 | 0.00 |
| Merfolk Turns | augnative | consider | 413 | 0 | 59 | 156 | 20 | 0 | 0 | 178 | 0.00 |
| Midrange Burn | augnative | gate | 12413206 | 11702690 | 53527 | 5059 | 651930 | 0 | 0 | 0 | 0.00 |
| Midrange Burn | augnative | consider | 1458930 | 879186 | 288818 | 55827 | 235099 | 0 | 0 | 0 | 0.00 |
| Mill | augnative | gate | 362590 | 362590 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Mill | augnative | consider | 273545 | 100489 | 138159 | 12649 | 22248 | 0 | 0 | 0 | 0.00 |
| Minotaur | augnative | gate | 7543967 | 5914095 | 1297183 | 0 | 0 | 0 | 0 | 332689 | 0.00 |
| Minotaur | augnative | consider | 1313919 | 776935 | 438862 | 14980 | 7349 | 0 | 0 | 75793 | 0.00 |
| Mirrorwing Dragon | augnative | gate | 746482 | 203300 | 343043 | 143546 | 53887 | 0 | 0 | 2706 | 0.00 |
| Mirrorwing Dragon | augnative | consider | 928 | 114 | 591 | 70 | 149 | 0 | 0 | 4 | 0.00 |
| Modern RW Burn | augnative | gate | 1218373 | 1218373 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Modern RW Burn | augnative | consider | 108668 | 72401 | 30306 | 3299 | 2662 | 0 | 0 | 0 | 0.00 |
| Morph | augnative | gate | 179760 | 60680 | 86449 | 0 | 108 | 0 | 0 | 32523 | 0.00 |
| Morph | augnative | consider | 17962 | 9661 | 5703 | 1097 | 1482 | 0 | 0 | 19 | 0.00 |
| NivMizzetCombo | augnative | gate | 30795589 | 17015975 | 9935293 | 283486 | 41010 | 0 | 0 | 3519825 | 0.00 |
| NivMizzetCombo | augnative | consider | 1195422 | 135352 | 878076 | 45906 | 47690 | 0 | 0 | 88398 | 0.00 |
| Pirates | augnative | gate | 5979125 | 3191761 | 2044292 | 0 | 988 | 0 | 0 | 742084 | 0.00 |
| Pirates | augnative | consider | 39562 | 3352 | 33103 | 274 | 1130 | 0 | 0 | 1703 | 0.00 |
| Prevent Damage | augnative | gate | 4354707 | 4354707 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Prevent Damage | augnative | consider | 742829 | 232438 | 413084 | 48725 | 48582 | 0 | 0 | 0 | 0.00 |
| Red Elementals | augnative | gate | 1385 | 0 | 1019 | 0 | 366 | 0 | 0 | 0 | 0.00 |
| Red Elementals | augnative | consider | 100 | 0 | 75 | 0 | 25 | 0 | 0 | 0 | 0.00 |
| Sea Creatures | augnative | gate | 38684843 | 31370011 | 4939174 | 1575623 | 53824 | 0 | 0 | 746211 | 0.00 |
| Sea Creatures | augnative | consider | 9099295 | 4655450 | 2738735 | 1230811 | 146979 | 0 | 0 | 327320 | 0.00 |
| Selesnya Lifegain | augnative | gate | 567279 | 395042 | 89205 | 81025 | 0 | 0 | 0 | 2007 | 0.00 |
| Selesnya Lifegain | augnative | consider | 36014 | 4031 | 20614 | 5055 | 5996 | 0 | 0 | 318 | 0.00 |
| Shadowborn Apostle | augnative | gate | 1233415 | 1017272 | 193191 | 8874 | 0 | 0 | 0 | 14078 | 0.00 |
| Shadowborn Apostle | augnative | consider | 1398852 | 976722 | 377770 | 38520 | 2895 | 0 | 0 | 2945 | 0.00 |
| Slivers | augnative | gate | 4005274 | 2087739 | 1475676 | 182 | 0 | 0 | 0 | 441677 | 0.00 |
| Slivers | augnative | consider | 12067 | 3358 | 7790 | 39 | 300 | 0 | 0 | 580 | 0.00 |
| Snow | augnative | gate | 27425560 | 9182745 | 14757365 | 0 | 0 | 0 | 0 | 3485450 | 0.00 |
| Snow | augnative | consider | 5192202 | 709698 | 3817266 | 156942 | 229153 | 0 | 0 | 279143 | 0.00 |
| Soldiers | augnative | gate | 2099874 | 1105033 | 743187 | 0 | 0 | 0 | 0 | 251654 | 0.00 |
| Soldiers | augnative | consider | 816 | 0 | 768 | 1 | 22 | 0 | 0 | 25 | 0.00 |
| Spirits | augnative | gate | 13925963 | 7330813 | 5602907 | 0 | 0 | 0 | 0 | 992243 | 0.00 |
| Spirits | augnative | consider | 5410039 | 2280881 | 2806710 | 14629 | 11463 | 0 | 0 | 296356 | 0.00 |
| Stompy Surprise | augnative | gate | 250458 | 204055 | 32023 | 11842 | 0 | 0 | 0 | 2538 | 0.00 |
| Stompy Surprise | augnative | consider | 6412 | 2111 | 2649 | 404 | 1041 | 0 | 0 | 207 | 0.00 |
| Storage Lands | augnative | gate | 7428311 | 33870 | 6519493 | 873656 | 151 | 0 | 0 | 1141 | 0.00 |
| Storage Lands | augnative | consider | 1805561 | 48211 | 1568597 | 173775 | 9171 | 0 | 0 | 5807 | 0.00 |
| Stuffy Doll | augnative | gate | 4318754 | 4304962 | 12216 | 878 | 0 | 0 | 0 | 698 | 0.00 |
| Stuffy Doll | augnative | consider | 279559 | 259883 | 15873 | 1315 | 2473 | 0 | 0 | 15 | 0.00 |
| Treasure Hunt | augnative | gate | 405185 | 138246 | 133650 | 0 | 95 | 0 | 0 | 133194 | 0.00 |
| Treasure Hunt | augnative | consider | 3787 | 6 | 2355 | 439 | 875 | 0 | 0 | 112 | 0.00 |
| Treefolk | augnative | gate | 40 | 0 | 23 | 14 | 0 | 0 | 0 | 3 | 0.00 |
| Treefolk | augnative | consider | 1053 | 0 | 681 | 365 | 6 | 0 | 0 | 1 | 0.00 |
| Unpredictable Cyclone | augnative | gate | 153524072 | 119864677 | 27142041 | 141829 | 2121 | 0 | 0 | 6373404 | 0.00 |
| Unpredictable Cyclone | augnative | consider | 1982597 | 190391 | 1421459 | 259706 | 98722 | 0 | 0 | 12319 | 0.00 |
| Vampires | augnative | gate | 9602736 | 5530051 | 3152341 | 0 | 0 | 0 | 0 | 920344 | 0.00 |
| Vampires | augnative | consider | 113625 | 28325 | 75080 | 621 | 5850 | 0 | 0 | 3749 | 0.00 |
| White Knights | augnative | gate | 129209 | 77519 | 34791 | 294 | 0 | 0 | 0 | 16605 | 0.00 |
| White Knights | augnative | consider | 678 | 0 | 610 | 15 | 20 | 0 | 0 | 33 | 0.00 |
| Worldfire | augnative | gate | 13014621 | 8100430 | 4503741 | 327891 | 0 | 0 | 0 | 82559 | 0.00 |
| Worldfire | augnative | consider | 3195128 | 549526 | 2132558 | 326493 | 54423 | 0 | 0 | 132128 | 0.00 |
| Zombies | augnative | gate | 110766 | 55259 | 46335 | 0 | 0 | 0 | 0 | 9172 | 0.00 |
| Zombies | augnative | consider | 20256 | 0 | 18217 | 1418 | 333 | 0 | 0 | 288 | 0.00 |
