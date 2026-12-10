# Prototype A in play: `ip500mirror-pre29`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i3`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Mirrorwing Dragon | off | 500 | 127.3 | -- | 2.40 | 45 | 499 | 4.174 +- 0.039 | -- | -- | -- |
| Mirrorwing Dragon | augd | 500 | 123.4 | -3.1% | 2.42 | 41 | 499 | 4.174 +- 0.039 | 17 | 0 / 0 | +0.000 +- 0.000 |
| Mirrorwing Dragon | augpc | 500 | 113.0 | -11.3% | 2.39 | 41 | 499 | 4.174 +- 0.039 | 17 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus off.

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Mirrorwing Dragon | augd | gate | 387654 | 69039 | 318615 | 0 | 174696 | 3.6 | 2.9% |
| Mirrorwing Dragon | augd | consider | 29113 | 20249 | 8864 | 0 | 19744 | 0.5 | 0.4% |
| Mirrorwing Dragon | augpc | gate | 382676 | 66095 | 316581 | 0 | 174159 | 3.5 | 3.1% |
| Mirrorwing Dragon | augpc | consider | 30178 | 21160 | 9018 | 0 | 21695 | 0.5 | 0.4% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Mirrorwing Dragon | augd | gate | 387654 | 124258 | 174696 | 65473 | 12799 | 8788 | 0 | 1640 | 0.00 |
| Mirrorwing Dragon | augd | consider | 29113 | 576 | 19744 | 2712 | 4933 | 1111 | 0 | 37 | 0.00 |
| Mirrorwing Dragon | augpc | gate | 382676 | 124788 | 174159 | 62013 | 12091 | 7996 | 0 | 1629 | 0.00 |
| Mirrorwing Dragon | augpc | consider | 30178 | 536 | 21695 | 2462 | 4493 | 954 | 0 | 38 | 0.00 |
