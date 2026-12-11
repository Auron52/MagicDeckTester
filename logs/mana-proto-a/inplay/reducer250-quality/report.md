# Prototype A in play: `reducer250-quality`

1000 games per deck per arm, seeds/game indices from 975000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i53`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Merfolk Turns | off | 1000 | 1500.1 | -- | 28.91 | 2114 | 995 | 5.489 +- 0.023 | -- | -- | -- |
| Merfolk Turns | augideal | 1000 | 2135.4 | +42.4% | 28.70 | 2076 | 995 | 5.487 +- 0.023 | 7 | 0 / 2 | -0.002 +- 0.001 |
| Merfolk Turns | augnative | 1000 | 1734.2 | +15.6% | 28.94 | 2114 | 995 | 5.489 +- 0.023 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Treefolk | off | 1000 | 405.7 | -- | 11.75 | 13 | 999 | 5.231 +- 0.016 | -- | -- | -- |
| Treefolk | augideal | 1000 | 507.0 | +25.0% | 12.07 | 17 | 999 | 5.231 +- 0.016 | 27 | 3 / 3 | +0.000 +- 0.002 |
| Treefolk | augnative | 1000 | 511.0 | +25.9% | 12.07 | 17 | 999 | 5.231 +- 0.016 | 27 | 3 / 3 | +0.000 +- 0.002 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: zero physical fallback executions across 4000 instrumented augmented games (memo hits add nothing).

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Merfolk Turns | augideal | 11465998 | 66314 | 84907 | 8489.7 |
| Merfolk Turns | augnative | 1957612 | 516 | 974 | 101.7 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Merfolk Turns | augideal | gate | 13719066 | 5602 | 3135637 | 10577827 | 1784249 | 223.5 | 10.5% |
| Merfolk Turns | augideal | consider | 11133993 | 637512 | 7313337 | 3183144 | 7923051 | 120.1 | 5.6% |
| Merfolk Turns | augnative | gate | 2907758 | 439 | 624295 | 2283024 | 341173 | 47.3 | 2.7% |
| Merfolk Turns | augnative | consider | 69005 | 118 | 68587 | 300 | 63834 | 0.2 | 0.0% |
| Treefolk | augideal | gate | 61 | 0 | 61 | 0 | 49 | 0.0 | 0.0% |
| Treefolk | augideal | consider | 6147952 | 377053 | 5770899 | 0 | 5287625 | 37.8 | 7.5% |
| Treefolk | augnative | gate | 61 | 0 | 61 | 0 | 49 | 0.0 | 0.0% |
| Treefolk | augnative | consider | 6147952 | 377053 | 5770899 | 0 | 5335141 | 38.2 | 7.5% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Merfolk Turns | augideal | gate | 13719066 | 2624625 | 1784249 | 5710907 | 11803 | 0 | 0 | 3587482 | 0.00 |
| Merfolk Turns | augideal | consider | 11133993 | 339347 | 7923051 | 1294828 | 105006 | 0 | 0 | 1471761 | 0.00 |
| Merfolk Turns | augnative | gate | 2907758 | 539705 | 341173 | 1370500 | 676 | 0 | 0 | 655704 | 0.00 |
| Merfolk Turns | augnative | consider | 69005 | 1777 | 63834 | 3310 | 2 | 0 | 0 | 82 | 0.00 |
| Treefolk | augideal | gate | 61 | 0 | 49 | 5 | 0 | 0 | 0 | 7 | 0.00 |
| Treefolk | augideal | consider | 6147952 | 0 | 5287625 | 805057 | 34299 | 0 | 0 | 20971 | 0.00 |
| Treefolk | augnative | gate | 61 | 0 | 49 | 5 | 0 | 0 | 0 | 7 | 0.00 |
| Treefolk | augnative | consider | 6147952 | 0 | 5335141 | 763495 | 30957 | 0 | 0 | 18359 | 0.00 |
