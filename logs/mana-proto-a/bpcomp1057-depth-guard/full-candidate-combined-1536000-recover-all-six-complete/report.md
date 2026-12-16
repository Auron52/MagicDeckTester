# Fresh combined-source population: all six exact recoveries

2026-12-16. All six A-later games in the fresh 1536000–1536999
69-deck population now have exact combined-source `depth=8`,
`budget_ms=0`, `ignore_play_profile=true` A-arm replays. The archive
combines the five previously completed jobs with the final Alchemist
1536753 replay. All six engines exited 0, emitted a win row and no
forecast divergence, and did not hit their process RSS caps. The
[archive verifier](verify-archive.py) checks each replay's seed, deck,
profile and arm flags against the published manifest; checks its raw
win/unit row; and checks that its win turn equals the original play arm.

| Deck | Seed | Original play | A play | Exact A depth 8 |
|---|---:|---:|---:|---:|
| Accomplished Alchemist | 1536734 | T4 | T5 | **T4** |
| Accomplished Alchemist | 1536753 | T5 | T6 | **T5** |
| Accomplished Alchemist | 1536866 | T7 | T8 | **T7** |
| Accomplished Alchemist | 1536988 | T5 | T6 | **T5** |
| Hinata | 1536506 | T6 | T7 | **T6** |
| Mazes End | 1536040 | T4 | T5 | **T4** |

The final Alchemist job used the exact combined-source PGO binary
(`c02173b86`, source tree `8b8debb6`, SHA256
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`),
with both repairs and the composite guard enabled. It completed after
4,176.9 wall seconds and 3,846.8 thread CPU seconds, using 60,405,053
deterministic search units, under its 8 GiB process RSS cap. Its earlier
T6 play result is thus a finite-budget search failure, not an observed
depth-8 coverage miss. That does not repair the deck's +1 summed-turn
result at shipped settings.

The older Alchemist 1523401 unlimited replay remains inconclusive after
earlier cap exits and is not included in this fresh-population claim.
Published Dragonstorm and Goblins deck deficits, fresh Hinata/Maze/Alchemist
deficits, CPU cost and useful-gap disposition still block adoption. No
source, shared default, profile, ground truth or reference changed.

`replays.tar.gz` contains all six exact manifests, batch streams and raw
win/unit rows. Run `python3 verify-archive.py` to check the complete set.
