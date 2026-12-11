# Prototype A in play: `tail257-tree`

1000 games per deck per arm, seeds/game indices from 975000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i54`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Treefolk | off | 1000 | 369.4 | -- | 11.75 | 13 | 999 | 5.231 +- 0.016 | -- | -- | -- |
| Treefolk | augideal | 1000 | 516.1 | +39.7% | 12.07 | 17 | 999 | 5.231 +- 0.016 | 27 | 3 / 3 | +0.000 +- 0.002 |
| Treefolk | augnative | 1000 | 412.0 | +11.5% | 11.75 | 13 | 999 | 5.231 +- 0.016 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: zero physical fallback executions across 2000 instrumented augmented games (memo hits add nothing).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Treefolk | augideal | gate | 61 | 0 | 61 | 0 | 49 | 0.0 | 0.0% |
| Treefolk | augideal | consider | 6147952 | 377053 | 5770899 | 0 | 5287715 | 40.9 | 7.9% |
| Treefolk | augnative | gate | 10 | 0 | 10 | 0 | 3 | 0.0 | 0.0% |
| Treefolk | augnative | consider | 3544 | 102 | 3442 | 0 | 3288 | 0.0 | 0.0% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Treefolk | augideal | gate | 61 | 0 | 49 | 5 | 0 | 0 | 0 | 7 | 0.00 |
| Treefolk | augideal | consider | 6147952 | 0 | 5287715 | 805035 | 34229 | 0 | 0 | 20973 | 0.00 |
| Treefolk | augnative | gate | 10 | 0 | 3 | 7 | 0 | 0 | 0 | 0 | 0.00 |
| Treefolk | augnative | consider | 3544 | 0 | 3288 | 249 | 4 | 0 | 0 | 3 | 0.00 |
