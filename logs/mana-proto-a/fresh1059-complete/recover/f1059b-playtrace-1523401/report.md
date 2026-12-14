# Accomplished Alchemist 1523401: first changed play action

This is a diagnostic replay of one of the six `fresh1059` later A games, on
the frozen i137 binary (`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`,
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`). It does not replace
the pending depth-8/unlimited recovery check.

Both one-game arms used the published seed and game index `1523401`, the
Accomplished Alchemist deck/profile, depth 5 and 20 ms play budget. The
`playtrace/{old,trial}/manifest.json` files preserve the exact flags. Each
completed with exit 0, no forecast-divergence lines, and the published
`fresh1059` win turn, digest and deterministic units:

| Arm | Win turn | Digest | Units |
| --- | ---: | --- | ---: |
| Original | 4 | `64989d459abd0062` | 67,546 |
| A | 5 | `5b5380db1a020cd1` | 85,611 |

The JSON traces have identical first 13 phase entries, including actions and
`boardAfter`, through turn 4 `DRAW`. On that shared turn-4 board, the original
arm searches Living Wish for Galvanic Alchemist, then uses `Combo Off` to win.
A instead casts the second Accomplished Alchemist and Brindle Boar, uses Living
Wish for Scholar of Athreos, and wins on turn 5 with `Combo Off`. The saved
traces in `playtrace/*/trace.json` show the full actions and board states.

A second exact-outcome replay set `MTG_AA_ROUTE_TRACE=1` and
`MTG_AA_ROUTE_STATS=1` in each arm; its manifests and stderr are in `route/`.
Both arms' route trace contains the same turn-4 winning six-link path:
Brindle Boar, sacrifice for life, Living Wish, Galvanic Alchemist, untap
loop, Stroke of Genius. Thus this replay does not show that A lost the route
from its move set. The winning route was found during a forecast: the original
arm's route statistics put all 11 walks at least two turns beyond the
decision frame. A's later turn-4 searches also log 34 nonwinning route trials.
The trace alone cannot distinguish finite-budget scheduling, cached plan
selection, or the board/context of those later trials. The six depth-8
unlimited checks remain the recovery verdict.

The `route/` replays also matched the published outcomes exactly. Their route
logging is diagnostic; the normal `playtrace/` pair independently matches
`fresh1059` without it. All receipts are from the frozen binary and private
prototype branch.
