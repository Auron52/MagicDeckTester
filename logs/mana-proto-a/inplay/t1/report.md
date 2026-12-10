# Prototype A in play: `t1`

20 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/mtg-e1`, AUDIT on.

| deck | arm | games | CPU s | CPU vs off | wall s (job ms) | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 20 | 15.2 | -- | 16.4 | 20 | 5.300 +- 0.105 | -- | -- | -- |
| Sea Creatures | on | 20 | 108.8 | +618.1% | 116.2 | 20 | 5.300 +- 0.105 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Jumbo Cactuar | off | 20 | 2.4 | -- | 2.7 | 20 | 4.000 +- 0.126 | -- | -- | -- |
| Jumbo Cactuar | on | 20 | 21.5 | +784.1% | 23.0 | 20 | 4.050 +- 0.135 | 6 | 1 / 0 | +0.050 +- 0.050 |
| Elves | off | 20 | 1.0 | -- | 1.6 | 20 | 4.200 +- 0.156 | -- | -- | -- |
| Elves | on | 20 | 3.4 | +244.0% | 4.4 | 20 | 4.200 +- 0.156 | 8 | 0 / 0 | +0.000 +- 0.000 |
| NivMizzetCombo | off | 20 | 21.5 | -- | 23.2 | 20 | 4.300 +- 0.147 | -- | -- | -- |
| NivMizzetCombo | on | 20 | 50.5 | +134.5% | 54.0 | 20 | 4.300 +- 0.147 | 4 | 0 / 0 | +0.000 +- 0.000 |
| Eldrazi Displacer Flicker | off | 20 | 23.7 | -- | 25.6 | 20 | 3.900 +- 0.124 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 20 | 586.9 | +2376.4% | 625.1 | 20 | 3.900 +- 0.124 | 13 | 0 / 0 | +0.000 +- 0.000 |
| Accomplished Alchemist | off | 20 | 26.4 | -- | 28.3 | 20 | 4.850 +- 0.244 | -- | -- | -- |
| Accomplished Alchemist | on | 20 | 272.3 | +929.9% | 290.3 | 20 | 4.900 +- 0.228 | 6 | 1 / 0 | +0.050 +- 0.050 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns); wall = the batch's per-job ms (pooled, so only indicative). play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (on - off).

| deck | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of on-arm CPU | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | gate | 651508 | 220648 | 430860 | 0 | 457819 | 7.8 | 7.2% | 1098 | 1098 | 0 |
| Sea Creatures | consider | 655073 | 313936 | 341137 | 0 | 458594 | 10.8 | 9.9% | 2651 | 2651 | 0 |
| Jumbo Cactuar | gate | 255114 | 29946 | 225168 | 0 | 238384 | 1.5 | 6.9% | 197 | 1 | 4633 |
| Jumbo Cactuar | consider | 7647 | 5757 | 1890 | 0 | 6289 | 0.1 | 0.4% | 6 | 3 | 144 |
| Elves | gate | 22649 | 11965 | 10684 | 0 | 10055 | 0.9 | 26.0% | 333 | 294 | 2319 |
| Elves | consider | 775 | 775 | 0 | 0 | 646 | 0.0 | 0.3% | 0 | 0 | 0 |
| NivMizzetCombo | gate | 297927 | 226906 | 71021 | 0 | 236764 | 3.1 | 6.2% | 3603 | 2562 | 900 |
| NivMizzetCombo | consider | 166525 | 156085 | 10440 | 0 | 107811 | 3.5 | 7.0% | 2128 | 1850 | 79 |
| Eldrazi Displacer Flicker | gate | 844418 | 440411 | 401886 | 2121 | 292599 | 304.0 | 51.8% | 2104 | 1276 | 14077 |
| Eldrazi Displacer Flicker | consider | 21569 | 14511 | 6970 | 88 | 18147 | 0.3 | 0.1% | 314 | 162 | 256 |
| Accomplished Alchemist | gate | 1079698 | 314663 | 760812 | 4223 | 747854 | 174.3 | 64.0% | 2610 | 1366 | 53372 |
| Accomplished Alchemist | consider | 463893 | 308381 | 138381 | 17131 | 424838 | 3.2 | 1.2% | 2706 | 212 | 26655 |
