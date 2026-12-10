# Prototype A in play: `ip500`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/mtg-e3`.

| deck | arm | games | CPU s | CPU vs off | wall s (job ms) | won | avg win turn +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | off | 500 | 463.3 | -- | 498.5 | 491 | 5.642 +- 0.034 | -- | -- | -- |
| Sea Creatures | on | 500 | 1094.9 | +136.3% | 1173.9 | 491 | 5.640 +- 0.034 | 5 | 0 / 1 | -0.002 +- 0.002 |
| Jumbo Cactuar | off | 500 | 175.6 | -- | 189.6 | 500 | 4.054 +- 0.034 | -- | -- | -- |
| Jumbo Cactuar | on | 500 | 284.9 | +62.2% | 312.7 | 500 | 4.110 +- 0.033 | 184 | 29 / 1 | +0.056 +- 0.011 |
| Elves | off | 500 | 48.1 | -- | 58.8 | 499 | 4.166 +- 0.024 | -- | -- | -- |
| Elves | on | 500 | 59.6 | +23.9% | 64.0 | 499 | 4.200 +- 0.023 | 148 | 17 / 0 | +0.034 +- 0.008 |
| NivMizzetCombo | off | 500 | 954.8 | -- | 1027.2 | 499 | 4.429 +- 0.033 | -- | -- | -- |
| NivMizzetCombo | on | 500 | 1412.6 | +47.9% | 1520.3 | 499 | 4.435 +- 0.032 | 131 | 7 / 4 | +0.006 +- 0.007 |
| Eldrazi Displacer Flicker | off | 500 | 870.3 | -- | 936.4 | 498 | 3.986 +- 0.035 | -- | -- | -- |
| Eldrazi Displacer Flicker | on | 500 | 4908.6 | +464.0% | 5265.7 | 499 | 3.998 +- 0.035 | 217 | 8 / 7 | +0.004 +- 0.008 |
| Accomplished Alchemist | off | 500 | 674.8 | -- | 737.2 | 492 | 4.841 +- 0.044 | -- | -- | -- |
| Accomplished Alchemist | on | 500 | 2765.5 | +309.8% | 2992.7 | 492 | 4.886 +- 0.043 | 125 | 23 / 1 | +0.045 +- 0.010 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns); wall = the batch's per-job ms (pooled, so only indicative). play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms won (on - off).

| deck | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of on-arm CPU |
|---|---|---|---|---|---|---|---|---|
| Sea Creatures | gate | 16137770 | 5625962 | 10511808 | 0 | 11352505 | 303.8 | 27.7% |
| Sea Creatures | consider | 14666137 | 8484535 | 6181602 | 0 | 10228997 | 331.7 | 30.3% |
| Jumbo Cactuar | gate | 8574116 | 1873181 | 6700935 | 0 | 7796677 | 78.7 | 27.6% |
| Jumbo Cactuar | consider | 2900035 | 2416711 | 482357 | 967 | 2703953 | 50.5 | 17.7% |
| Elves | gate | 833668 | 537554 | 296114 | 0 | 532687 | 15.3 | 25.7% |
| Elves | consider | 68939 | 57661 | 11278 | 0 | 55220 | 0.8 | 1.4% |
| NivMizzetCombo | gate | 10823466 | 8566684 | 2256782 | 0 | 8138493 | 155.2 | 11.0% |
| NivMizzetCombo | consider | 12270754 | 11702361 | 568393 | 0 | 8582736 | 275.9 | 19.5% |
| Eldrazi Displacer Flicker | gate | 20932300 | 4208315 | 16707452 | 16533 | 13306577 | 4343.4 | 88.5% |
| Eldrazi Displacer Flicker | consider | 3658542 | 1466856 | 2184982 | 6704 | 2808230 | 88.5 | 1.8% |
| Accomplished Alchemist | gate | 27632303 | 8390120 | 18944795 | 297388 | 20386783 | 1998.8 | 72.3% |
| Accomplished Alchemist | consider | 8473892 | 5445323 | 1963884 | 1064685 | 7548070 | 87.9 | 3.2% |
