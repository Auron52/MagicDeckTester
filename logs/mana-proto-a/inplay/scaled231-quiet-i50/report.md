# Prototype A in play: `scaled231-quiet-i50`

250 games per deck per arm, seeds/game indices from 955000, play settings, binary `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i50`.

| deck | arm | games | CPU s | CPU vs off | search units (M) | budget binds / game | won | avg turns +- se | play changed | slower / faster (win turn) | paired d(turn) +- se |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | off | 250 | 346.0 | -- | 5.01 | 141 | 250 | 4.936 +- 0.037 | -- | -- | -- |
| Beasts | augpc | 250 | 620.4 | +79.3% | 5.35 | 178 | 250 | 4.936 +- 0.037 | 11 | 0 / 0 | +0.000 +- 0.000 |
| Beasts | augideal | 250 | 674.9 | +95.0% | 5.35 | 178 | 250 | 4.936 +- 0.037 | 10 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | off | 250 | 160.9 | -- | 3.39 | 73 | 248 | 3.772 +- 0.061 | -- | -- | -- |
| Goblins | augpc | 250 | 208.9 | +29.9% | 3.51 | 73 | 248 | 3.772 +- 0.061 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Goblins | augideal | 250 | 215.7 | +34.1% | 3.51 | 74 | 248 | 3.772 +- 0.061 | 0 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | off | 250 | 359.1 | -- | 5.75 | 1636 | 249 | 5.424 +- 0.042 | -- | -- | -- |
| Merfolk Turns | augpc | 250 | 429.7 | +19.7% | 5.73 | 1633 | 249 | 5.424 +- 0.042 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Merfolk Turns | augideal | 250 | 412.1 | +14.8% | 5.73 | 1633 | 249 | 5.424 +- 0.042 | 1 | 0 / 0 | +0.000 +- 0.000 |
| Maze's End | off | 250 | 481.8 | -- | 7.69 | 1115 | 249 | 5.292 +- 0.050 | -- | -- | -- |
| Maze's End | augpc | 250 | 570.4 | +18.4% | 7.81 | 1140 | 249 | 5.288 +- 0.050 | 18 | 0 / 1 | -0.004 +- 0.004 |
| Maze's End | augideal | 250 | 575.8 | +19.5% | 7.81 | 1140 | 249 | 5.288 +- 0.050 | 18 | 0 / 1 | -0.004 +- 0.004 |

CPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), per game. play changed = final-state fingerprint or win turn differs from `off` on the same game. slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.

Outlet retirement extra search: physical executions only (memo hits add nothing), including certificate verification; time is steady-clock elapsed, not isolated thread CPU. Counters are available in augment mode; unlisted augmented arms used no fallback.

| deck | arm | fires | candidate attempts | elapsed ms | fires/game |
|---|---|---:|---:|---:|---:|
| Goblins | augpc | 3583 | 9723 | 47.0 | 14.33 |
| Goblins | augideal | 1341 | 3946 | 20.1 | 5.36 |

Scaled-source witness validation: repeated queries, accepted witnesses and additional complete engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the additional proofs, not isolated game CPU; these are not distinct lines or live success rates.

| deck | arm | queries | accepted | additional proofs | proof elapsed ms |
|---|---|---:|---:|---:|---:|
| Beasts | augpc | 5726036 | 31229 | 40782 | 5038.0 |
| Beasts | augideal | 5721939 | 31243 | 40274 | 5182.8 |
| Goblins | augpc | 3558841 | 336 | 3612 | 223.5 |
| Goblins | augideal | 3453375 | 272 | 3479 | 232.0 |
| Merfolk Turns | augpc | 2556526 | 10134 | 10854 | 1065.7 |
| Merfolk Turns | augideal | 2556496 | 10094 | 10788 | 1054.0 |
| Maze's End | augpc | 1222827 | 7506 | 10294 | 1965.1 |
| Maze's End | augideal | 1222827 | 7506 | 10294 | 1945.6 |

| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU |
|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 12482788 | 29217 | 8415999 | 4037572 | 3260614 | 62.4 | 10.1% |
| Beasts | augpc | consider | 11068938 | 302046 | 9109827 | 1657065 | 4693990 | 78.0 | 12.6% |
| Beasts | augideal | gate | 12466708 | 29532 | 8402674 | 4034502 | 3124736 | 77.4 | 11.5% |
| Beasts | augideal | consider | 11068711 | 302087 | 9110600 | 1656024 | 4630613 | 91.3 | 13.5% |
| Goblins | augpc | gate | 5163908 | 4351 | 1485257 | 3674300 | 3848684 | 33.0 | 15.8% |
| Goblins | augpc | consider | 20761 | 888 | 9947 | 9926 | 15385 | 0.2 | 0.1% |
| Goblins | augideal | gate | 5060984 | 4323 | 1487795 | 3568866 | 3746546 | 36.4 | 16.9% |
| Goblins | augideal | consider | 20407 | 825 | 9645 | 9937 | 15166 | 0.2 | 0.1% |
| Merfolk Turns | augpc | gate | 2781892 | 536 | 487515 | 2293841 | 1981207 | 21.9 | 5.1% |
| Merfolk Turns | augpc | consider | 2264934 | 40543 | 1440283 | 784108 | 1803835 | 15.8 | 3.7% |
| Merfolk Turns | augideal | gate | 2781888 | 520 | 487515 | 2293853 | 1985418 | 23.7 | 5.7% |
| Merfolk Turns | augideal | consider | 2264946 | 40519 | 1440283 | 784144 | 1804191 | 16.9 | 4.1% |
| Maze's End | augpc | gate | 1434030 | 787 | 226712 | 1206531 | 640811 | 19.7 | 3.5% |
| Maze's End | augpc | consider | 109204 | 39708 | 60704 | 8792 | 49466 | 8.2 | 1.4% |
| Maze's End | augideal | gate | 1434030 | 787 | 226712 | 1206531 | 637293 | 23.1 | 4.0% |
| Maze's End | augideal | consider | 109204 | 39708 | 60704 | 8792 | 49554 | 7.9 | 1.4% |

Routes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS (augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):

| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Beasts | augpc | gate | 12482788 | 7151952 | 3260614 | 1470248 | 10384 | 5482 | 0 | 583960 | 0.00 |
| Beasts | augpc | consider | 11068938 | 4216490 | 4693990 | 1700568 | 55522 | 13819 | 0 | 388549 | 0.00 |
| Beasts | augideal | gate | 12466708 | 7142330 | 3124736 | 1570109 | 16274 | 0 | 0 | 613111 | 0.00 |
| Beasts | augideal | consider | 11068711 | 4216832 | 4630613 | 1764245 | 70227 | 0 | 0 | 386794 | 0.00 |
| Goblins | augpc | gate | 5163908 | 724830 | 3848684 | 503254 | 1520 | 977 | 0 | 84643 | 0.00 |
| Goblins | augpc | consider | 20761 | 0 | 15385 | 3721 | 212 | 68 | 0 | 1375 | 0.00 |
| Goblins | augideal | gate | 5060984 | 726145 | 3746546 | 501157 | 2454 | 0 | 0 | 84682 | 0.00 |
| Goblins | augideal | consider | 20407 | 0 | 15166 | 3611 | 249 | 0 | 0 | 1381 | 0.00 |
| Merfolk Turns | augpc | gate | 2781892 | 405066 | 1981207 | 275605 | 161 | 78 | 0 | 119775 | 0.00 |
| Merfolk Turns | augpc | consider | 2264934 | 248127 | 1803835 | 149193 | 5092 | 423 | 0 | 58264 | 0.00 |
| Merfolk Turns | augideal | gate | 2781888 | 405066 | 1985418 | 272041 | 226 | 0 | 0 | 119137 | 0.00 |
| Merfolk Turns | augideal | consider | 2264946 | 248127 | 1804191 | 149054 | 5476 | 0 | 0 | 58098 | 0.00 |
| Maze's End | augpc | gate | 1434030 | 204216 | 640811 | 453078 | 314 | 0 | 0 | 135611 | 0.00 |
| Maze's End | augpc | consider | 109204 | 9175 | 49466 | 22866 | 21112 | 0 | 0 | 6585 | 0.00 |
| Maze's End | augideal | gate | 1434030 | 204216 | 637293 | 457546 | 315 | 0 | 0 | 134660 | 0.00 |
| Maze's End | augideal | consider | 109204 | 9175 | 49554 | 22842 | 21055 | 0 | 0 | 6578 | 0.00 |
