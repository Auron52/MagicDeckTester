# Prototype A in play: `scaled227-quiet-i48`

250 games per deck per arm, seeds/game indices from 955000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i48`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | off | 250 | 354.3 | -- | 5.01 | 141 | 250 | 4.936 +- 0.037 | -- | -- | -- |
| Beasts | augpc | 250 | 626.1 | +76.7% | 5.35 | 178 | 250 | 4.936 +- 0.037 | 11 | 0 / 0 | +0.000 +- 0.000 |
| Beasts | augideal | 250 | 681.1 | +92.2% | 5.35 | 178 | 250 | 4.936 +- 0.037 | 10 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | off | 250 | 159.2 | -- | 3.39 | 73 | 248 | 3.772 +- 0.061 | -- | -- | -- |
| Goblins | augpc | 250 | 217.7 | +36.7% | 3.51 | 73 | 248 | 3.772 +- 0.061 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | augideal | 250 | 237.8 | +49.3% | 3.51 | 74 | 248 | 3.772 +- 0.061 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 250 | 347.2 | -- | 5.75 | 1636 | 249 | 5.424 +- 0.042 | -- | -- | -- |
| Merfolk Turns | augpc | 250 | 432.2 | +24.5% | 5.73 | 1633 | 249 | 5.424 +- 0.042 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | augideal | 250 | 434.2 | +25.1% | 5.73 | 1633 | 249 | 5.424 +- 0.042 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Maze's End | off | 250 | 489.2 | -- | 7.69 | 1115 | 249 | 5.292 +- 0.050 | -- | -- | -- |
| Maze's End | augpc | 250 | 572.1 | +16.9% | 7.81 | 1140 | 249 | 5.288 +- 0.050 | 18 | 0 / 1 | -0.004 +- 0.004 |
| Maze's End | augideal | 250 | 568.8 | +16.3% | 7.81 | 1140 | 249 | 5.288 +- 0.050 | 18 | 0 / 1 | -0.004 +- 0.004 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augpc | 6948 | 18164 | 79.5 | 27.79 |
| Goblins | augideal | 2644 | 7441 | 31.6 | 10.58 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augpc | 5721845 | 31229 | 40776 | 4921.3 |
| Beasts | augideal | 5719288 | 31243 | 40268 | 5209.2 |
| Goblins | augpc | 3453878 | 336 | 3626 | 248.5 |
| Goblins | augideal | 3369187 | 269 | 3470 | 222.6 |
| Merfolk Turns | augpc | 2556526 | 10134 | 10854 | 1137.2 |
| Merfolk Turns | augideal | 2556496 | 10094 | 10788 | 1187.6 |
| Maze's End | augpc | 1235552 | 7506 | 10294 | 2028.3 |
| Maze's End | augideal | 1222827 | 7506 | 10294 | 2066.7 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 12481738 | 29217 | 8418934 | 4033587 | 837601 | 75.3 | 12.0% |
| Beasts | augpc | consider | 11068732 | 302046 | 9109827 | 1656859 | 3724355 | 85.6 | 13.7% |
| Beasts | augideal | gate | 12464311 | 29532 | 8402722 | 4032057 | 834892 | 102.1 | 15.0% |
| Beasts | augideal | consider | 11068505 | 302087 | 9110600 | 1655818 | 3710054 | 103.6 | 15.2% |
| Goblins | augpc | gate | 5057917 | 4351 | 1484229 | 3569337 | 791418 | 41.1 | 18.9% |
| Goblins | augpc | consider | 20761 | 888 | 9947 | 9926 | 8311 | 0.3 | 0.1% |
| Goblins | augideal | gate | 4974924 | 4320 | 1485653 | 3484951 | 792450 | 57.1 | 24.0% |
| Goblins | augideal | consider | 20407 | 825 | 9645 | 9937 | 8088 | 0.3 | 0.1% |
| Merfolk Turns | augpc | gate | 2781892 | 536 | 487515 | 2293841 | 230078 | 37.7 | 8.7% |
| Merfolk Turns | augpc | consider | 2264934 | 40543 | 1440283 | 784108 | 1455230 | 20.6 | 4.8% |
| Merfolk Turns | augideal | gate | 2781888 | 520 | 487515 | 2293853 | 230078 | 49.4 | 11.4% |
| Merfolk Turns | augideal | consider | 2264946 | 40519 | 1440283 | 784144 | 1454614 | 24.9 | 5.7% |
| Maze's End | augpc | gate | 1447306 | 787 | 227263 | 1219256 | 14522 | 24.6 | 4.3% |
| Maze's End | augpc | consider | 109204 | 39708 | 60704 | 8792 | 43172 | 8.2 | 1.4% |
| Maze's End | augideal | gate | 1434030 | 787 | 226712 | 1206531 | 14509 | 30.7 | 5.4% |
| Maze's End | augideal | consider | 109204 | 39708 | 60704 | 8792 | 43166 | 8.5 | 1.5% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 12481738 | 7154778 | 837601 | 3303236 | 10492 | 5514 | 0 | 1169969 | 0.00 |
| Beasts | augpc | consider | 11068732 | 4216490 | 3724355 | 2212395 | 75582 | 19536 | 0 | 820374 | 0.00 |
| Beasts | augideal | gate | 12464311 | 7142378 | 834892 | 3302258 | 16261 | 0 | 0 | 1168374 | 0.00 |
| Beasts | augideal | consider | 11068505 | 4216832 | 3710054 | 2225136 | 94986 | 0 | 0 | 821497 | 0.00 |
| Goblins | augpc | gate | 5057917 | 724396 | 791418 | 3168047 | 2555 | 2114 | 0 | 369387 | 0.00 |
| Goblins | augpc | consider | 20761 | 0 | 8311 | 8044 | 330 | 78 | 0 | 3998 | 0.00 |
| Goblins | augideal | gate | 4974924 | 725026 | 792450 | 3083545 | 4553 | 0 | 0 | 369350 | 0.00 |
| Goblins | augideal | consider | 20407 | 0 | 8088 | 7935 | 368 | 0 | 0 | 4016 | 0.00 |
| Merfolk Turns | augpc | gate | 2781892 | 405066 | 230078 | 1632247 | 387 | 333 | 0 | 513781 | 0.00 |
| Merfolk Turns | augpc | consider | 2264934 | 248127 | 1455230 | 363343 | 12228 | 1134 | 0 | 184872 | 0.00 |
| Merfolk Turns | augideal | gate | 2781888 | 405066 | 230078 | 1632254 | 704 | 0 | 0 | 513786 | 0.00 |
| Merfolk Turns | augideal | consider | 2264946 | 248127 | 1454614 | 363927 | 13352 | 0 | 0 | 184926 | 0.00 |
| Maze's End | augpc | gate | 1447306 | 204755 | 14522 | 944093 | 815 | 0 | 0 | 283121 | 0.00 |
| Maze's End | augpc | consider | 109204 | 9175 | 43172 | 23023 | 24866 | 0 | 0 | 8968 | 0.00 |
| Maze's End | augideal | gate | 1434030 | 204216 | 14509 | 933814 | 815 | 0 | 0 | 280676 | 0.00 |
| Maze's End | augideal | consider | 109204 | 9175 | 43166 | 23031 | 24863 | 0 | 0 | 8969 | 0.00 |
