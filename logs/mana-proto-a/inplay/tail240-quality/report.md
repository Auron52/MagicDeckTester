# Prototype A in play: `tail240-quality`

1000 games per deck per arm, seeds/game indices from 955000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i52`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | off | 1000 | 1617.0 | -- | 21.55 | 158 | 1000 | 4.959 +- 0.017 | -- | -- | -- |
| Beasts | augideal | 1000 | 2825.4 | +74.7% | 21.91 | 165 | 1000 | 4.958 +- 0.017 | 35 | 0 / 1 | -0.001 +- 0.001 |
| Beasts | augnative | 1000 | 1869.4 | +15.6% | 21.69 | 158 | 1000 | 4.959 +- 0.017 | 22 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | off | 1000 | 542.0 | -- | 12.82 | 166 | 997 | 3.731 +- 0.027 | -- | -- | -- |
| Goblins | augideal | 1000 | 792.8 | +46.3% | 13.16 | 159 | 997 | 3.731 +- 0.027 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | augnative | 1000 | 818.7 | +51.0% | 13.13 | 165 | 997 | 3.731 +- 0.027 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 1000 | 1644.5 | -- | 26.94 | 1917 | 998 | 5.459 +- 0.022 | -- | -- | -- |
| Merfolk Turns | augideal | 1000 | 2135.7 | +29.9% | 26.97 | 1934 | 998 | 5.459 +- 0.022 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | augnative | 1000 | 1696.9 | +3.2% | 26.93 | 1916 | 998 | 5.459 +- 0.022 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Maze's End | off | 1000 | 2080.0 | -- | 31.82 | 937 | 990 | 5.331 +- 0.027 | -- | -- | -- |
| Maze's End | augideal | 1000 | 2449.4 | +17.8% | 32.51 | 972 | 990 | 5.333 +- 0.027 | 89 | 7 / 5 | +0.002 +- 0.003 |
| Maze's End | augnative | 1000 | 2262.5 | +8.8% | 32.25 | 938 | 990 | 5.331 +- 0.027 | 5 | 0 / 0 | +0.000 +- 0.000 |
| Mirrorwing Dragon | off | 1000 | 283.9 | -- | 4.05 | 12 | 1000 | 4.097 +- 0.025 | -- | -- | -- |
| Mirrorwing Dragon | augideal | 1000 | 377.7 | +33.0% | 4.07 | 13 | 1000 | 4.098 +- 0.025 | 9 | 1 / 0 | +0.001 +- 0.001 |
| Mirrorwing Dragon | augnative | 1000 | 351.6 | +23.9% | 4.05 | 12 | 1000 | 4.097 +- 0.025 | 4 | 0 / 0 | +0.000 +- 0.000 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augideal | 7391 | 15645 | 41.5 | 7.39 |
| Goblins | augnative | 5246 | 12281 | 37.1 | 5.25 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augideal | 19115084 | 88984 | 117298 | 17180.1 |
| Beasts | augnative | 4923285 | 141 | 355 | 57.2 |
| Goblins | augideal | 6179754 | 628 | 7238 | 475.6 |
| Goblins | augnative | 6175915 | 96 | 5785 | 378.9 |
| Merfolk Turns | augideal | 9986748 | 35893 | 49352 | 4663.4 |
| Merfolk Turns | augnative | 1485545 | 311 | 389 | 50.2 |
| Maze's End | augideal | 5003357 | 24734 | 38694 | 7747.7 |
| Maze's End | augnative | 1621444 | 959 | 1029 | 224.4 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Beasts | augideal | gate | 44575624 | 115130 | 31723697 | 12736797 | 3199930 | 358.6 | 12.7% |
| Beasts | augideal | consider | 42253417 | 1228312 | 34735980 | 6289125 | 14785930 | 421.0 | 14.9% |
| Beasts | augnative | gate | 16001366 | 14636 | 11063586 | 4923144 | 806774 | 120.3 | 6.4% |
| Beasts | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Goblins | augideal | gate | 12266662 | 25506 | 5691116 | 6550040 | 2882246 | 127.4 | 16.1% |
| Goblins | augideal | consider | 57993 | 2892 | 33333 | 21768 | 32295 | 0.9 | 0.1% |
| Goblins | augnative | gate | 11388782 | 11779 | 4956400 | 6420603 | 2490182 | 132.2 | 16.1% |
| Goblins | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0.0 | 0.0% |
| Merfolk Turns | augideal | gate | 10863531 | 1821 | 2241379 | 8620331 | 1114110 | 193.5 | 9.1% |
| Merfolk Turns | augideal | consider | 9970570 | 196924 | 6536844 | 3236802 | 6718793 | 113.0 | 5.3% |
| Merfolk Turns | augnative | gate | 2050847 | 275 | 401236 | 1649336 | 195938 | 36.9 | 2.2% |
| Merfolk Turns | augnative | consider | 21527 | 0 | 17445 | 4082 | 15595 | 0.1 | 0.0% |
| Maze's End | augideal | gate | 5891509 | 2078 | 950067 | 4939364 | 76169 | 124.2 | 5.1% |
| Maze's End | augideal | consider | 494571 | 148504 | 306805 | 39262 | 192032 | 36.0 | 1.5% |
| Maze's End | augnative | gate | 1804199 | 702 | 183170 | 1620327 | 17296 | 41.3 | 1.8% |
| Maze's End | augnative | consider | 3192 | 982 | 2052 | 158 | 1219 | 0.3 | 0.0% |
| Mirrorwing Dragon | augideal | gate | 926307 | 1038 | 668860 | 256409 | 455957 | 37.3 | 9.9% |
| Mirrorwing Dragon | augideal | consider | 89922 | 35087 | 20273 | 34562 | 65798 | 10.7 | 2.8% |
| Mirrorwing Dragon | augnative | gate | 836045 | 1002 | 623368 | 211675 | 406707 | 30.0 | 8.5% |
| Mirrorwing Dragon | augnative | consider | 41 | 6 | 35 | 0 | 16 | 0.0 | 0.0% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augideal | gate | 44575624 | 26922668 | 3199930 | 11175064 | 63811 | 0 | 0 | 3214003 | 0.00 |
| Beasts | augideal | consider | 42253417 | 15429161 | 14785930 | 9387118 | 349999 | 0 | 0 | 2301209 | 0.00 |
| Beasts | augnative | gate | 16001366 | 9803919 | 806774 | 4509560 | 7707 | 0 | 0 | 873406 | 0.00 |
| Beasts | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Goblins | augideal | gate | 12266662 | 2833797 | 2882246 | 5848692 | 12244 | 0 | 0 | 689683 | 0.00 |
| Goblins | augideal | consider | 57993 | 0 | 32295 | 14423 | 847 | 0 | 0 | 10428 | 0.00 |
| Goblins | augnative | gate | 11388782 | 2403029 | 2490182 | 5849590 | 6843 | 0 | 0 | 639138 | 0.00 |
| Goblins | augnative | consider | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.00 |
| Merfolk Turns | augideal | gate | 10863531 | 1772624 | 1114110 | 5843303 | 2612 | 0 | 0 | 2130882 | 0.00 |
| Merfolk Turns | augideal | consider | 9970570 | 540909 | 6718793 | 1745083 | 55045 | 0 | 0 | 910740 | 0.00 |
| Merfolk Turns | augnative | gate | 2050847 | 322163 | 195938 | 1185395 | 331 | 0 | 0 | 347020 | 0.00 |
| Merfolk Turns | augnative | consider | 21527 | 0 | 15595 | 5574 | 0 | 0 | 0 | 358 | 0.00 |
| Maze's End | augideal | gate | 5891509 | 833593 | 76169 | 3808280 | 2117 | 0 | 0 | 1171350 | 0.00 |
| Maze's End | augideal | consider | 494571 | 66307 | 192032 | 102257 | 94639 | 0 | 0 | 39336 | 0.00 |
| Maze's End | augnative | gate | 1804199 | 158299 | 17296 | 1281346 | 722 | 0 | 0 | 346536 | 0.00 |
| Maze's End | augnative | consider | 3192 | 821 | 1219 | 111 | 552 | 0 | 0 | 489 | 0.00 |
| Mirrorwing Dragon | augideal | gate | 926307 | 243161 | 455957 | 149290 | 74164 | 0 | 0 | 3735 | 0.00 |
| Mirrorwing Dragon | augideal | consider | 89922 | 1223 | 65798 | 4561 | 18254 | 0 | 0 | 86 | 0.00 |
| Mirrorwing Dragon | augnative | gate | 836045 | 224177 | 406707 | 139472 | 62680 | 0 | 0 | 3009 | 0.00 |
| Mirrorwing Dragon | augnative | consider | 41 | 0 | 16 | 20 | 5 | 0 | 0 | 0 | 0.00 |
