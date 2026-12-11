# Prototype A in play: `scaled221`

1000 games per deck per arm, seeds/game indices from 955000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i49`, AUDIT on.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | off | 1000 | 1532.7 | -- | 21.55 | 158 | 1000 | 4.959 +- 0.017 | -- | -- | -- |
| Beasts | augpc | 1000 | 5747.0 | +275.0% | 21.94 | 167 | 1000 | 4.958 +- 0.017 | 36 | 0 / 1 | -0.001 +- 0.001 |
| Beasts | augideal | 1000 | 5881.9 | +283.8% | 21.91 | 165 | 1000 | 4.958 +- 0.017 | 35 | 0 / 1 | -0.001 +- 0.001 |
| Goblins | off | 1000 | 544.2 | -- | 12.82 | 166 | 997 | 3.731 +- 0.027 | -- | -- | -- |
| Goblins | augpc | 1000 | 907.1 | +66.7% | 13.15 | 158 | 997 | 3.731 +- 0.027 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | augideal | 1000 | 925.8 | +70.1% | 13.16 | 159 | 997 | 3.731 +- 0.027 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 1000 | 1538.2 | -- | 26.94 | 1917 | 998 | 5.459 +- 0.022 | -- | -- | -- |
| Merfolk Turns | augpc | 1000 | 2436.6 | +58.4% | 26.97 | 1933 | 998 | 5.459 +- 0.022 | 3 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | augideal | 1000 | 2407.4 | +56.5% | 26.97 | 1934 | 998 | 5.459 +- 0.022 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Maze's End | off | 1000 | 1972.4 | -- | 31.82 | 937 | 990 | 5.331 +- 0.027 | -- | -- | -- |
| Maze's End | augpc | 1000 | 2517.3 | +27.6% | 32.51 | 972 | 990 | 5.333 +- 0.027 | 89 | 7 / 5 | +0.002 +- 0.003 |
| Maze's End | augideal | 1000 | 2534.8 | +28.5% | 32.51 | 972 | 990 | 5.333 +- 0.027 | 89 | 7 / 5 | +0.002 +- 0.003 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augpc | 9819 | 21165 | 70.8 | 9.82 |
| Goblins | augideal | 4307 | 8707 | 25.9 | 4.31 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augpc | 19145740 | 88309 | 120461 | 15630.0 |
| Beasts | augideal | 19116101 | 88984 | 117298 | 15089.9 |
| Goblins | augpc | 6284179 | 1037 | 7797 | 478.0 |
| Goblins | augideal | 6541955 | 623 | 7298 | 438.4 |
| Merfolk Turns | augpc | 9984993 | 36323 | 49793 | 4232.8 |
| Merfolk Turns | augideal | 9986748 | 35893 | 49352 | 4208.8 |
| Maze's End | augpc | 5003359 | 24734 | 38694 | 7624.3 |
| Maze's End | augideal | 5003359 | 24734 | 38694 | 7380.5 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 44624154 | 112710 | 31755996 | 12755448 | 8671922 | 288.6 | 5.0% | 16586 | 11076 | 1459701 |
| Beasts | augpc | consider | 42264924 | 1227605 | 34735516 | 6301803 | 16145159 | 546.0 | 9.5% | 164709 | 5769 | 2212191 |
| Beasts | augideal | gate | 44594940 | 115130 | 31741996 | 12737814 | 8626767 | 334.5 | 5.7% | 17176 | 11591 | 1456738 |
| Beasts | augideal | consider | 42253417 | 1228312 | 34735980 | 6289125 | 16176965 | 603.5 | 10.3% | 164693 | 5775 | 2212087 |
| Goblins | augpc | gate | 12623223 | 25159 | 5937868 | 6660196 | 8009831 | 94.7 | 10.4% | 3076 | 2816 | 188083 |
| Goblins | augpc | consider | 57931 | 2831 | 33345 | 21755 | 43423 | 0.9 | 0.1% | 56 | 52 | 2137 |
| Goblins | augideal | gate | 12857011 | 25100 | 5911713 | 6920198 | 8288392 | 106.8 | 11.5% | 3035 | 2847 | 184620 |
| Goblins | augideal | consider | 57993 | 2892 | 33333 | 21768 | 43641 | 1.0 | 0.1% | 52 | 52 | 2013 |
| Merfolk Turns | augpc | gate | 10863184 | 1881 | 2241376 | 8619927 | 5700972 | 128.6 | 5.3% | 296 | 296 | 200 |
| Merfolk Turns | augpc | consider | 9969080 | 197296 | 6536844 | 3234940 | 7675013 | 143.4 | 5.9% | 160 | 160 | 275052 |
| Merfolk Turns | augideal | gate | 10863531 | 1821 | 2241379 | 8620331 | 5717213 | 144.3 | 6.0% | 290 | 290 | 200 |
| Merfolk Turns | augideal | consider | 9970570 | 196924 | 6536844 | 3236802 | 7674098 | 149.7 | 6.2% | 151 | 151 | 275052 |
| Maze's End | augpc | gate | 5891511 | 2078 | 950067 | 4939366 | 1988461 | 117.6 | 4.7% | 0 | 0 | 806 |
| Maze's End | augpc | consider | 494571 | 148504 | 306805 | 39262 | 199149 | 40.2 | 1.6% | 2352 | 69 | 71481 |
| Maze's End | augideal | gate | 5891511 | 2078 | 950067 | 4939366 | 1992537 | 132.6 | 5.2% | 0 | 0 | 806 |
| Maze's End | augideal | consider | 494571 | 148504 | 306805 | 39262 | 199252 | 41.0 | 1.6% | 2352 | 69 | 71481 |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 44624154 | 26943580 | 8671922 | 6879693 | 38954 | 21791 | 0 | 2068066 | 0.00 |
| Beasts | augpc | consider | 42264924 | 15428651 | 16145159 | 8529326 | 262329 | 68485 | 0 | 1830974 | 0.00 |
| Beasts | augideal | gate | 44594940 | 26935883 | 8626767 | 6896764 | 62543 | 0 | 0 | 2072835 | 0.00 |
| Beasts | augideal | consider | 42253417 | 15429161 | 16176965 | 8488910 | 329722 | 0 | 0 | 1828659 | 0.00 |
| Goblins | augpc | gate | 12623223 | 2952427 | 8009831 | 1418953 | 4855 | 3266 | 0 | 233891 | 0.00 |
| Goblins | augpc | consider | 57931 | 0 | 43423 | 9119 | 490 | 152 | 0 | 4747 | 0.00 |
| Goblins | augideal | gate | 12857011 | 2944502 | 8288392 | 1384046 | 7825 | 0 | 0 | 232246 | 0.00 |
| Goblins | augideal | consider | 57993 | 0 | 43641 | 8998 | 604 | 0 | 0 | 4750 | 0.00 |
| Merfolk Turns | augpc | gate | 10863184 | 1772621 | 5700972 | 2445278 | 755 | 444 | 0 | 943114 | 0.00 |
| Merfolk Turns | augpc | consider | 9969080 | 540909 | 7675013 | 1167577 | 34287 | 3650 | 0 | 547644 | 0.00 |
| Merfolk Turns | augideal | gate | 10863531 | 1772624 | 5717213 | 2436961 | 1147 | 0 | 0 | 935586 | 0.00 |
| Merfolk Turns | augideal | consider | 9970570 | 540909 | 7674098 | 1169962 | 37528 | 0 | 0 | 548073 | 0.00 |
| Maze's End | augpc | gate | 5891511 | 833593 | 1988461 | 2335282 | 1098 | 0 | 0 | 733077 | 0.00 |
| Maze's End | augpc | consider | 494571 | 66307 | 199149 | 102108 | 90487 | 0 | 0 | 36520 | 0.00 |
| Maze's End | augideal | gate | 5891511 | 833593 | 1992537 | 2333682 | 1073 | 0 | 0 | 730626 | 0.00 |
| Maze's End | augideal | consider | 494571 | 66307 | 199252 | 102082 | 90430 | 0 | 0 | 36500 | 0.00 |
