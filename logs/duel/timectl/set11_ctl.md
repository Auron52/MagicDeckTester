- set11: 2975 half-turns, 236 finished games, 0 [duel-dcost] lines

## Per-move CPU distribution (seconds; CPU of one game thread, batch = serial)

| group | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| turn | 846 | 191.0 | 489.6 | 1242.5 | 2370.3 | 24110 | 82% | 69% | 147.3 |
| decision | 1396 | 68.4 | 284.3 | 812.8 | 1414.0 | 20736 | 71% | 51% | 147.3 |
| response | 245 | 0.4 | 60.8 | 185.8 | 359.1 | 1528 | 43% | 26% | 5.1 |
| mulligan | 144 | 0.0 | 0.0 | 0.0 | 0.5 | 1 | 0% | 0% | 0.0 |

Batch wall estimate (turn CPU x the game's batch.out ms/cpu):
| group | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| turn (bwall) | 383 | 275.4 | 865.4 | 2276.2 | 4850.3 | 25013 | 83% | 73% | 116.5 |

batch wall/CPU per game: p10 1.13  p50 1.23  p90 1.81 (box contention)

### turn moves by deck

| deck | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| EE | 217 | 344.6 | 1305.8 | 3458.0 | 5677.7 | 24110 | 88% | 80% | 88.4 |
| Cyclone | 160 | 334.8 | 666.3 | 1108.2 | 1314.3 | 4891 | 88% | 81% | 22.2 |
| Merfolk | 161 | 124.2 | 364.2 | 827.2 | 1464.0 | 11356 | 81% | 64% | 18.6 |
| MBurn | 141 | 98.8 | 220.8 | 394.1 | 781.4 | 1665 | 77% | 59% | 7.0 |
| Stompy | 167 | 85.0 | 281.0 | 559.0 | 957.4 | 3452 | 77% | 58% | 11.1 |

### decision moves by deck

| deck | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| EE | 288 | 268.3 | 1029.9 | 2531.2 | 4323.1 | 20736 | 83% | 75% | 88.4 |
| Cyclone | 261 | 200.0 | 386.2 | 744.9 | 966.3 | 3006 | 86% | 74% | 22.2 |
| Merfolk | 196 | 99.0 | 335.0 | 817.1 | 1427.4 | 7246 | 73% | 58% | 18.6 |
| Stompy | 201 | 68.3 | 227.5 | 542.7 | 824.4 | 2970 | 71% | 53% | 11.1 |
| MBurn | 450 | 10.4 | 21.6 | 183.5 | 273.4 | 1152 | 52% | 19% | 7.0 |

### response moves by deck

| deck | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| Merfolk | 49 | 18.9 | 86.5 | 324.7 | 862.5 | 1240 | 55% | 35% | 1.8 |
| MBurn | 52 | 15.4 | 40.2 | 114.9 | 197.6 | 360 | 52% | 21% | 0.6 |
| Cyclone | 56 | 1.3 | 112.8 | 299.4 | 404.4 | 545 | 48% | 30% | 1.3 |
| EE | 49 | 0.0 | 26.1 | 67.7 | 98.1 | 165 | 31% | 18% | 0.3 |
| Stompy | 39 | 0.0 | 2.2 | 167.5 | 720.7 | 1528 | 23% | 23% | 1.1 |

### turn moves by pairing

| pairing | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| Cyclone-EE | 142 | 676.7 | 1734.2 | 4342.2 | 8693.6 | 21989 | 89% | 82% | 68.2 |
| EE-Merfolk | 97 | 412.7 | 747.3 | 2004.4 | 3525.6 | 15422 | 87% | 80% | 26.1 |
| EE-Stompy | 126 | 257.7 | 697.4 | 1381.6 | 1908.1 | 24110 | 86% | 77% | 25.3 |
| Cyclone-MBurn | 51 | 219.2 | 335.1 | 557.4 | 873.0 | 1665 | 88% | 80% | 4.1 |
| Cyclone-Merfolk | 32 | 209.1 | 388.8 | 487.8 | 620.5 | 1238 | 84% | 75% | 2.3 |
| Cyclone-Stompy | 88 | 194.7 | 438.4 | 727.1 | 854.8 | 3150 | 86% | 77% | 7.8 |
| EE-MBurn | 78 | 137.0 | 278.4 | 465.6 | 674.9 | 961 | 82% | 71% | 4.3 |
| MBurn-Merfolk | 107 | 58.5 | 168.0 | 252.5 | 345.5 | 1049 | 76% | 50% | 3.5 |
| Merfolk-Stompy | 79 | 43.9 | 290.8 | 787.2 | 890.0 | 1519 | 72% | 47% | 4.9 |
| MBurn-Stompy | 46 | 23.6 | 97.6 | 167.5 | 206.1 | 487 | 61% | 35% | 0.8 |

### decision moves by pairing

| pairing | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| Cyclone-EE | 205 | 402.8 | 1062.3 | 2969.4 | 4686.6 | 16369 | 88% | 81% | 68.2 |
| EE-Merfolk | 124 | 322.9 | 732.4 | 1618.9 | 3099.5 | 15422 | 80% | 74% | 26.1 |
| EE-Stompy | 166 | 217.6 | 560.4 | 1192.5 | 1574.6 | 20736 | 81% | 70% | 25.3 |
| Cyclone-Merfolk | 49 | 122.5 | 228.1 | 325.9 | 392.9 | 1238 | 78% | 65% | 2.3 |
| Cyclone-Stompy | 125 | 121.0 | 275.3 | 501.4 | 765.6 | 1786 | 85% | 70% | 7.8 |
| MBurn-Stompy | 51 | 22.5 | 92.9 | 162.7 | 199.5 | 487 | 59% | 31% | 0.8 |
| Cyclone-MBurn | 195 | 21.6 | 72.1 | 245.8 | 313.6 | 1152 | 64% | 27% | 4.1 |
| Merfolk-Stompy | 98 | 20.7 | 241.9 | 624.0 | 879.7 | 1519 | 58% | 37% | 4.9 |
| EE-MBurn | 205 | 10.4 | 78.8 | 269.1 | 383.7 | 961 | 63% | 28% | 4.3 |
| MBurn-Merfolk | 178 | 7.9 | 96.7 | 203.7 | 253.1 | 1049 | 49% | 31% | 3.5 |

### response moves by pairing

| pairing | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s | CPU-h |
|---|---|---|---|---|---|---|---|---|---|
| MBurn-Merfolk | 42 | 34.7 | 71.0 | 130.8 | 212.1 | 1131 | 71% | 31% | 0.9 |
| Merfolk-Stompy | 7 | 30.3 | 329.8 | 738.9 | 989.3 | 1240 | 71% | 43% | 0.5 |
| MBurn-Stompy | 11 | 12.3 | 74.0 | 138.2 | 160.5 | 183 | 55% | 36% | 0.1 |
| EE-Merfolk | 36 | 8.8 | 66.3 | 177.9 | 343.5 | 1224 | 47% | 33% | 0.9 |
| EE-MBurn | 19 | 0.0 | 1.8 | 26.2 | 71.4 | 360 | 21% | 5% | 0.1 |
| Cyclone-EE | 53 | 0.0 | 35.3 | 271.7 | 375.6 | 445 | 38% | 21% | 0.9 |
| EE-Stompy | 24 | 0.0 | 41.0 | 132.1 | 603.7 | 1046 | 29% | 25% | 0.6 |
| Cyclone-Merfolk | 10 | 0.0 | 17.3 | 43.9 | 59.7 | 75 | 30% | 10% | 0.0 |
| Cyclone-Stompy | 30 | 0.0 | 58.4 | 258.7 | 428.2 | 1528 | 27% | 27% | 0.9 |
| Cyclone-MBurn | 13 | 0.0 | 73.1 | 99.4 | 113.8 | 134 | 38% | 31% | 0.1 |

### turn moves over 60 s: 586 (146.2 CPU-h)

dominant cause: cf 240, stage2 181, worlds 84, fc_main 81
CPU share: worlds 9%, stage2 14%, fc_main 6%, cf 71%
flags: K>8 0, completeness rounds 274, re-scored cells 187

### turn moves over 10 s: 697 (147.2 CPU-h)

dominant cause: cf 265, stage2 200, worlds 116, fc_main 116
CPU share: worlds 9%, stage2 14%, fc_main 6%, cf 71%
flags: K>8 0, completeness rounds 300, re-scored cells 196

### decision moves over 60 s: 714 (145.0 CPU-h)

dominant cause: cf 309, stage2 209, worlds 110, fc_main 86
CPU share: worlds 9%, stage2 14%, fc_main 6%, cf 72%
flags: K>8 0, completeness rounds 293, re-scored cells 201

### decision moves over 10 s: 985 (146.9 CPU-h)

dominant cause: cf 406, stage2 233, worlds 224, fc_main 122
CPU share: worlds 9%, stage2 14%, fc_main 6%, cf 71%
flags: K>8 0, completeness rounds 324, re-scored cells 213

### response moves over 10 s: 105; with searched windows 97, leaves per window p50 24; over 60 s: 63

### shadow ceiling per AI turn (CPU-s; a cap C = 60 s wall x lanes x parallel efficiency)

| cap s | deck | turns over | CPU above cap | fc_main alone > cap | own + fc_main > cap |
|---|---|---|---|---|---|
| 24.0 | all | 654/846 (77%) | 97% | 279 | 625 |
| 24.0 | Cyclone | 135/160 (84%) | 96% | 33 | 135 |
| 24.0 | EE | 182/217 (84%) | 99% | 56 | 173 |
| 24.0 | MBurn | 99/141 (70%) | 90% | 55 | 95 |
| 24.0 | Merfolk | 124/161 (77%) | 95% | 46 | 114 |
| 24.0 | Stompy | 114/167 (68%) | 92% | 89 | 108 |
| 48.0 | all | 611/846 (72%) | 94% | 214 | 554 |
| 48.0 | Cyclone | 130/160 (81%) | 92% | 17 | 126 |
| 48.0 | EE | 177/217 (82%) | 97% | 48 | 154 |
| 48.0 | MBurn | 89/141 (63%) | 81% | 43 | 83 |
| 48.0 | Merfolk | 113/161 (70%) | 91% | 36 | 98 |
| 48.0 | Stompy | 102/167 (61%) | 86% | 70 | 93 |
| 130.0 | all | 483/846 (57%) | 86% | 65 | 368 |
| 130.0 | Cyclone | 122/160 (76%) | 79% | 2 | 105 |
| 130.0 | EE | 156/217 (72%) | 93% | 10 | 105 |
| 130.0 | MBurn | 64/141 (45%) | 56% | 18 | 56 |
| 130.0 | Merfolk | 76/161 (47%) | 80% | 13 | 56 |
| 130.0 | Stompy | 65/167 (39%) | 69% | 22 | 46 |
| 290.0 | all | 317/846 (37%) | 73% | 10 | 173 |
| 290.0 | Cyclone | 88/160 (55%) | 58% | 0 | 65 |
| 290.0 | EE | 115/217 (53%) | 86% | 0 | 44 |
| 290.0 | MBurn | 22/141 (16%) | 31% | 1 | 12 |
| 290.0 | Merfolk | 53/161 (33%) | 64% | 0 | 29 |
| 290.0 | Stompy | 39/167 (23%) | 47% | 9 | 23 |

### top 15 turn moves

| job | rnd | side | deck | CPU s | worlds | stage2 | fc_main | cf | dec | K | rounds | cands | cause |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S10r__Stompy__EE__01 | 6 | B | EE | 24110 | 0 | 530 | 0 | 23581 | 3 | 8 | 2 | 11 | cf |
| S10r__EE__Cyclone__01 | 3 | A | EE | 21989 | 9 | 221 | 111 | 21648 | 2 | 8 | 2 | 18 | cf |
| S10r__Merfolk__EE__00 | 6 | B | EE | 15422 | 0 | 87 | 11 | 15323 | 2 | 8 | 1 | 9 | cf |
| S10r__Cyclone__EE__00 | 3 | B | EE | 14233 | 54 | 158 | 139 | 13882 | 1 | 8 | 2 | 18 | cf |
| S10r__Cyclone__EE__00 | 2 | B | EE | 14201 | 35 | 95 | 255 | 13817 | 1 | 8 | 2 | 19 | cf |
| AB__ctl__Cyclone__EE__00 | 4 | B | EE | 13641 | 40 | 104 | 170 | 13326 | 1 | 8 | 5 | 29 | cf |
| S10r__Merfolk__EE__00 | 5 | A | Merfolk | 11356 | 472 | 245 | 5 | 10635 | 2 | 8 | 1 | 4 | cf |
| S10r__Cyclone__EE__01 | 2 | B | EE | 10370 | 153 | 109 | 108 | 10000 | 2 | 8 | 1 | 10 | cf |
| AB__ctl__EE__Cyclone__00 | 3 | A | EE | 9159 | 11 | 243 | 86 | 8818 | 2 | 8 | 2 | 5 | cf |
| S10r__EE__Cyclone__01 | 2 | A | EE | 8765 | 169 | 211 | 84 | 8301 | 2 | 8 | 2 | 24 | cf |
| S10r__Cyclone__EE__01 | 3 | B | EE | 8717 | 20 | 47 | 85 | 8566 | 1 | 8 | 0 | 4 | cf |
| S10r__Cyclone__EE__00 | 4 | B | EE | 8240 | 2 | 0 | 142 | 8096 | 2 | 8 | 0 | 1 | cf |
| S10r__Merfolk__EE__00 | 6 | A | Merfolk | 7065 | 443 | 814 | 1 | 5807 | 2 | 8 | 0 | 5 | cf |
| S10r__Cyclone__EE__00 | 5 | B | EE | 5037 | 3 | 0 | 16 | 5018 | 1 | 8 | 0 | 1 | cf |
| S11__Cyclone__EE__01 | 4 | A | Cyclone | 4891 | 205 | 367 | 170 | 4149 | 3 | 8 | 1 | 7 | cf |

### top 15 response moves

| job | rnd | responder | CPU s | windows | leaves |
|---|---|---|---|---|---|
| AB__ctl__Stompy__Cyclone__01 | 3 | Stompy | 1528 | 1 | 56 |
| AB__ctl__Stompy__Merfolk__01 | 3 | Merfolk | 1240 | 1 | 80 |
| S11__EE__Merfolk__01 | 5 | Merfolk | 1224 | 1 | 216 |
| AB__ctl__Merfolk__MBurn__01 | 3 | Merfolk | 1131 | 2 | 48 |
| S10r__Stompy__EE__01 | 2 | Stompy | 1046 | 1 | 48 |
| S10r__EE__Stompy__01 | 3 | Stompy | 685 | 1 | 56 |
| AB__ctl__Stompy__Cyclone__01 | 8 | Cyclone | 545 | 3 | 48 |
| S11__EE__Merfolk__00 | 3 | Merfolk | 460 | 2 | 296 |
| S11__EE__Cyclone__01 | 4 | Cyclone | 445 | 1 | 48 |
| S11__Cyclone__EE__01 | 5 | Cyclone | 407 | 1 | 24 |
| AB__ctl__Stompy__Merfolk__01 | 4 | Merfolk | 405 | 2 | 104 |
| S11__EE__Cyclone__00 | 3 | Cyclone | 403 | 1 | 24 |
| S11__MBurn__EE__01 | 1 | MBurn | 360 | 1 | 16 |
| S11__Cyclone__EE__00 | 2 | Cyclone | 357 | 1 | 24 |
| S11__EE__Cyclone__00 | 1 | Cyclone | 306 | 1 | 24 |
