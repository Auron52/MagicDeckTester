# Prototype A in play: `ip500mirror-draw29`

500 games per deck per arm, seeds/game indices from 950000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i4`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Mirrorwing Dragon | off | 500 | 124.5 | -- | 2.40 | 45 | 499 | 4.174 +- 0.039 | -- | -- | -- |
| Mirrorwing Dragon | augd | 500 | 131.3 | +5.4% | 2.42 | 41 | 499 | 4.174 +- 0.039 | 17 | 0 / 0 | +0.000 +- 0.000 |
| Mirrorwing Dragon | augpc | 500 | 115.3 | -7.4% | 2.37 | 40 | 499 | 4.176 +- 0.039 | 17 | 1 / 0 | +0.002 +- 0.002 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from the off arm on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus off.

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Mirrorwing Dragon | augd | gate | 387654 | 69039 | 318615 | 0 | 174658 | 3.7 | 2.8% |
| Mirrorwing Dragon | augd | consider | 29113 | 20249 | 8864 | 0 | 19740 | 0.6 | 0.4% |
| Mirrorwing Dragon | augpc | gate | 378516 | 63652 | 314864 | 0 | 168844 | 3.6 | 3.1% |
| Mirrorwing Dragon | augpc | consider | 31702 | 22036 | 9666 | 0 | 22533 | 0.6 | 0.5% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Mirrorwing Dragon | augd | gate | 387654 | 124258 | 174658 | 65513 | 12807 | 8778 | 0 | 1640 | 0.00 |
| Mirrorwing Dragon | augd | consider | 29113 | 576 | 19740 | 2716 | 4934 | 1110 | 0 | 37 | 0.00 |
| Mirrorwing Dragon | augpc | gate | 378516 | 125335 | 168844 | 62303 | 11940 | 8483 | 0 | 1611 | 0.00 |
| Mirrorwing Dragon | augpc | consider | 31702 | 552 | 22533 | 2692 | 4763 | 1126 | 0 | 36 | 0.00 |
