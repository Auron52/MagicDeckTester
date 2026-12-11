# Prototype A in play: `scaled217`

1000 games per deck per arm, seeds/game indices from 955000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i48`, AUDIT on.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | off | 1000 | 1534.5 | -- | 21.55 | 158 | 1000 | 4.959 +- 0.017 | -- | -- | -- |
| Beasts | augpc | 1000 | 5579.4 | +263.6% | 21.94 | 167 | 1000 | 4.958 +- 0.017 | 36 | 0 / 1 | -0.001 +- 0.001 |
| Beasts | augideal | 1000 | 5756.4 | +275.1% | 21.91 | 165 | 1000 | 4.958 +- 0.017 | 35 | 0 / 1 | -0.001 +- 0.001 |
| Goblins | off | 1000 | 544.8 | -- | 12.82 | 166 | 997 | 3.731 +- 0.027 | -- | -- | -- |
| Goblins | augpc | 1000 | 895.8 | +64.4% | 13.15 | 158 | 997 | 3.731 +- 0.027 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | augideal | 1000 | 963.7 | +76.9% | 13.16 | 159 | 997 | 3.731 +- 0.027 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 1000 | 1551.8 | -- | 26.94 | 1917 | 998 | 5.459 +- 0.022 | -- | -- | -- |
| Merfolk Turns | augpc | 1000 | 2416.7 | +55.7% | 26.97 | 1933 | 998 | 5.459 +- 0.022 | 3 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | augideal | 1000 | 2436.3 | +57.0% | 26.97 | 1934 | 998 | 5.459 +- 0.022 | 2 | 0 / 0 | +0.000 +- 0.000 |
| Maze's End | off | 1000 | 1942.4 | -- | 31.82 | 937 | 990 | 5.331 +- 0.027 | -- | -- | -- |
| Maze's End | augpc | 1000 | 2295.7 | +18.2% | 32.51 | 972 | 990 | 5.333 +- 0.027 | 89 | 7 / 5 | +0.002 +- 0.003 |
| Maze's End | augideal | 1000 | 2405.6 | +23.8% | 32.51 | 972 | 990 | 5.333 +- 0.027 | 89 | 7 / 5 | +0.002 +- 0.003 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augpc | 19555 | 42069 | 98.8 | 19.55 |
| Goblins | augideal | 7415 | 15700 | 40.8 | 7.42 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augpc | 19145740 | 88310 | 120461 | 14688.6 |
| Beasts | augideal | 19116101 | 88984 | 117298 | 14387.1 |
| Goblins | augpc | 6604488 | 1039 | 7800 | 495.1 |
| Goblins | augideal | 6284392 | 624 | 7235 | 458.6 |
| Merfolk Turns | augpc | 9984993 | 36323 | 49793 | 4294.1 |
| Merfolk Turns | augideal | 9986748 | 35893 | 49352 | 4486.7 |
| Maze's End | augpc | 5003359 | 24734 | 38694 | 6940.7 |
| Maze's End | augideal | 5003359 | 24734 | 38694 | 7156.9 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 44624154 | 112710 | 31755996 | 12755448 | 3215299 | 284.5 | 5.1% | 16586 | 11076 | 1459701 |
| Beasts | augpc | consider | 42264924 | 1227606 | 34735516 | 6301802 | 14808243 | 505.9 | 9.1% | 164709 | 5769 | 2212191 |
| Beasts | augideal | gate | 44594940 | 115130 | 31741996 | 12737814 | 3205187 | 355.9 | 6.2% | 17176 | 11591 | 1456738 |
| Beasts | augideal | consider | 42253409 | 1228300 | 34735984 | 6289125 | 14803294 | 567.6 | 9.9% | 164688 | 5775 | 2212087 |
| Goblins | augpc | gate | 12906851 | 25213 | 5894805 | 6986833 | 2996191 | 106.0 | 11.8% | 3081 | 2821 | 183908 |
| Goblins | augpc | consider | 57931 | 2831 | 33345 | 21755 | 32075 | 1.0 | 0.1% | 56 | 52 | 2137 |
| Goblins | augideal | gate | 12488924 | 25402 | 5801539 | 6661983 | 2944035 | 148.6 | 15.4% | 3095 | 2907 | 187059 |
| Goblins | augideal | consider | 57993 | 2892 | 33333 | 21768 | 32302 | 1.2 | 0.1% | 52 | 52 | 2013 |
| Merfolk Turns | augpc | gate | 10863184 | 1881 | 2241376 | 8619927 | 1113223 | 142.7 | 5.9% | 296 | 296 | 200 |
| Merfolk Turns | augpc | consider | 9969080 | 197296 | 6536844 | 3234940 | 6716875 | 142.3 | 5.9% | 160 | 160 | 275052 |
| Merfolk Turns | augideal | gate | 10863531 | 1821 | 2241379 | 8620331 | 1114315 | 191.1 | 7.8% | 290 | 290 | 200 |
| Merfolk Turns | augideal | consider | 9970570 | 196924 | 6536844 | 3236802 | 6720252 | 155.8 | 6.4% | 151 | 151 | 275052 |
| Maze's End | augpc | gate | 5891511 | 2078 | 950067 | 4939366 | 76157 | 90.3 | 3.9% | 0 | 0 | 806 |
| Maze's End | augpc | consider | 494571 | 148504 | 306805 | 39262 | 192029 | 35.7 | 1.6% | 2352 | 69 | 71481 |
| Maze's End | augideal | gate | 5891511 | 2078 | 950067 | 4939366 | 76108 | 119.7 | 5.0% | 0 | 0 | 806 |
| Maze's End | augideal | consider | 494571 | 148504 | 306805 | 39262 | 192038 | 38.4 | 1.6% | 2352 | 69 | 71481 |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 44624154 | 26943580 | 3215299 | 11182000 | 39376 | 22375 | 0 | 3221376 | 0.00 |
| Beasts | augpc | consider | 42264924 | 15428651 | 14808243 | 9374962 | 275909 | 75265 | 0 | 2301894 | 0.00 |
| Beasts | augideal | gate | 44594940 | 26935883 | 3205187 | 11176146 | 63752 | 0 | 0 | 3213824 | 0.00 |
| Beasts | augideal | consider | 42253409 | 15429161 | 14803294 | 9368272 | 351093 | 0 | 0 | 2301589 | 0.00 |
| Goblins | augpc | gate | 12906851 | 2935711 | 2996191 | 6267587 | 6682 | 5752 | 0 | 694928 | 0.00 |
| Goblins | augpc | consider | 57931 | 0 | 32075 | 14547 | 671 | 225 | 0 | 10413 | 0.00 |
| Goblins | augideal | gate | 12488924 | 2889566 | 2944035 | 5953543 | 12222 | 0 | 0 | 689558 | 0.00 |
| Goblins | augideal | consider | 57993 | 0 | 32302 | 14419 | 846 | 0 | 0 | 10426 | 0.00 |
| Merfolk Turns | augpc | gate | 10863184 | 1772621 | 1113223 | 5843239 | 1510 | 1183 | 0 | 2131408 | 0.00 |
| Merfolk Turns | augpc | consider | 9969080 | 540909 | 6716875 | 1746176 | 50407 | 4962 | 0 | 909751 | 0.00 |
| Merfolk Turns | augideal | gate | 10863531 | 1772624 | 1114315 | 5843221 | 2612 | 0 | 0 | 2130759 | 0.00 |
| Merfolk Turns | augideal | consider | 9970570 | 540909 | 6720252 | 1743901 | 54976 | 0 | 0 | 910532 | 0.00 |
| Maze's End | augpc | gate | 5891511 | 833593 | 76157 | 3808282 | 2117 | 0 | 0 | 1171362 | 0.00 |
| Maze's End | augpc | consider | 494571 | 66307 | 192029 | 102281 | 94619 | 0 | 0 | 39335 | 0.00 |
| Maze's End | augideal | gate | 5891511 | 833593 | 76108 | 3808282 | 2117 | 0 | 0 | 1171411 | 0.00 |
| Maze's End | augideal | consider | 494571 | 66307 | 192038 | 102269 | 94615 | 0 | 0 | 39342 | 0.00 |
