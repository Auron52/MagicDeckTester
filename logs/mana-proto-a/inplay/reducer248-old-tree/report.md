# Prototype A in play: `reducer248-old-tree`

1000 games per deck per arm, seeds/game indices from 975000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i52`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Treefolk | off | 1000 | 403.4 | -- | 11.75 | 13 | 999 | 5.231 +- 0.016 | -- | -- | -- |
| Treefolk | augideal | 1000 | 499.0 | +23.7% | 11.75 | 13 | 999 | 5.231 +- 0.016 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Treefolk | augnative | 1000 | 497.5 | +23.3% | 11.75 | 13 | 999 | 5.231 +- 0.016 | 0 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: zero physical fallback executions across 2000 instrumented augmented games (memo hits add nothing).

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Treefolk | augideal | gate | 38 | 0 | 38 | 0 | 35 | 0.0 | 0.0% |
| Treefolk | augideal | consider | 8578053 | 0 | 8386934 | 191119 | 7399485 | 55.4 | 11.1% |
| Treefolk | augnative | gate | 38 | 0 | 38 | 0 | 35 | 0.0 | 0.0% |
| Treefolk | augnative | consider | 8578053 | 0 | 8386934 | 191119 | 7461323 | 53.1 | 10.7% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Treefolk | augideal | gate | 38 | 0 | 35 | 3 | 0 | 0 | 0 | 0 | 0.00 |
| Treefolk | augideal | consider | 8578053 | 0 | 7399485 | 1161630 | 0 | 0 | 0 | 16938 | 0.00 |
| Treefolk | augnative | gate | 38 | 0 | 35 | 3 | 0 | 0 | 0 | 0 | 0.00 |
| Treefolk | augnative | consider | 8578053 | 0 | 7461323 | 1101461 | 0 | 0 | 0 | 15269 | 0.00 |
