# Prototype A in play: `tail244-fresh`

1000 games per deck per arm, seeds/game indices from 975000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i52`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | off | 1000 | 1641.1 | -- | 23.24 | 154 | 999 | 4.965 +- 0.017 | -- | -- | -- |
| Beasts | augnative | 1000 | 1867.8 | +13.8% | 23.45 | 154 | 999 | 4.964 +- 0.017 | 15 | 0 / 1 | -0.001 +- 0.001 |
| Goblins | off | 1000 | 549.9 | -- | 15.47 | 96 | 999 | 3.771 +- 0.028 | -- | -- | -- |
| Goblins | augnative | 1000 | 707.7 | +28.7% | 16.05 | 100 | 999 | 3.771 +- 0.028 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 1000 | 1666.3 | -- | 28.91 | 2114 | 995 | 5.489 +- 0.023 | -- | -- | -- |
| Merfolk Turns | augnative | 1000 | 1721.2 | +3.3% | 28.94 | 2114 | 995 | 5.489 +- 0.023 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Maze's End | off | 1000 | 1929.9 | -- | 31.49 | 851 | 994 | 5.334 +- 0.028 | -- | -- | -- |
| Maze's End | augnative | 1000 | 2020.2 | +4.7% | 31.90 | 853 | 994 | 5.334 +- 0.028 | 12 | 0 / 0 | +0.000 +- 0.000 |
| Mirrorwing Dragon | off | 1000 | 265.2 | -- | 4.04 | 23 | 998 | 4.149 +- 0.029 | -- | -- | -- |
| Mirrorwing Dragon | augnative | 1000 | 328.1 | +23.7% | 4.04 | 23 | 998 | 4.149 +- 0.029 | 8 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augnative | 4135 | 9147 | 19.5 | 4.13 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augnative | 4478999 | 461 | 759 | 122.6 |
| Goblins | augnative | 1275536 | 4 | 741 | 46.0 |
| Merfolk Turns | augnative | 1956563 | 302 | 487 | 48.4 |
| Maze's End | augnative | 1344659 | 1009 | 1483 | 195.6 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Beasts | augnative | gate | 17281602 | 16186 | 12786878 | 4478538 | 919677 | 106.3 | 5.7% |
| Beasts | augnative | consider | 71275 | 7 | 71268 | 0 | 45469 | 0.2 | 0.0% |
| Goblins | augnative | gate | 8312634 | 26682 | 6686243 | 1599709 | 3412399 | 37.0 | 5.2% |
| Goblins | augnative | consider | 2500 | 0 | 2500 | 0 | 2405 | 0.0 | 0.0% |
| Merfolk Turns | augnative | gate | 2906814 | 225 | 624299 | 2282290 | 337902 | 46.8 | 2.7% |
| Merfolk Turns | augnative | consider | 71321 | 5 | 70873 | 443 | 66101 | 0.2 | 0.0% |
| Maze's End | augnative | gate | 1530646 | 936 | 186156 | 1343554 | 15522 | 32.3 | 1.6% |
| Maze's End | augnative | consider | 2392 | 677 | 1619 | 96 | 1357 | 0.1 | 0.0% |
| Mirrorwing Dragon | augnative | gate | 715820 | 766 | 555472 | 159582 | 310598 | 22.7 | 6.9% |
| Mirrorwing Dragon | augnative | consider | 2688 | 49 | 2553 | 86 | 1707 | 0.0 | 0.0% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augnative | gate | 17281602 | 11349993 | 919677 | 4160376 | 8890 | 0 | 0 | 842666 | 0.00 |
| Beasts | augnative | consider | 71275 | 18919 | 45469 | 6879 | 2 | 0 | 0 | 6 | 0.00 |
| Goblins | augnative | gate | 8312634 | 3167101 | 3412399 | 1414153 | 3303 | 0 | 0 | 315678 | 0.00 |
| Goblins | augnative | consider | 2500 | 0 | 2405 | 94 | 0 | 0 | 0 | 1 | 0.00 |
| Merfolk Turns | augnative | gate | 2906814 | 539696 | 337902 | 1436735 | 269 | 0 | 0 | 592212 | 0.00 |
| Merfolk Turns | augnative | consider | 71321 | 1777 | 66101 | 3357 | 1 | 0 | 0 | 85 | 0.00 |
| Maze's End | augnative | gate | 1530646 | 162336 | 15522 | 988257 | 1405 | 0 | 0 | 363126 | 0.00 |
| Maze's End | augnative | consider | 2392 | 237 | 1357 | 400 | 256 | 0 | 0 | 142 | 0.00 |
| Mirrorwing Dragon | augnative | gate | 715820 | 232920 | 310598 | 116078 | 53243 | 0 | 0 | 2981 | 0.00 |
| Mirrorwing Dragon | augnative | consider | 2688 | 849 | 1707 | 70 | 58 | 0 | 0 | 4 | 0.00 |
