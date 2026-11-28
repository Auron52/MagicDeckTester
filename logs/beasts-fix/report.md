# Beasts mana fix: Urza's Incubator order rescue + Nykthos devotion (gate claude-queue-20261127a, triage #1/#2)

Written by the coordinator from the two fix agents' final reports (the subagent harness refused report files).
Commits: 58848fc2d + f146b5468 (fix), 40dcded41 (exact CPU cut). Scratch: build/scratch/beasts-fix/.

## Mechanisms and flags (all default ON, `=0` off)
- `MTG_REDUCER_ORDER_DOMAIN` (TurnSolver.cpp SpellReducerOrderDomain / Sel): the flat gate credits Urza's Incubator's
  discount as if it is cast first, but the apply casts in rank order (Incubator 20, the Beast 10), so the Beast pays
  full price and Incubator's {3} drops. A reducer ranked after a cast it would discount now joins the payable-order
  search (apply, menu, exec-feas rescue), only on such an inversion. Rank order kept whenever it pays; ranks unchanged.
- `MTG_DEVOTION_FED_OVERPAY`: when the scaled-land route proves the cheap payment strands the rest of the line and no
  single held-back land fixes it, pay through Nykthos's fed mode (s30000008 T3).
- `MTG_DEVOTION_ROUTE_OWN`: the permanent being paid for counts toward devotion when the route checks the rest of the
  line (s31000265 T4 {Gargaroth, Garruk}).
- `MTG_EF_CEIL_DEVOTION`: the exec-feas ceiling adds a devotion growth bound (an upper bound: prunes less, never more).
  After the cut it is the pre-paid bound `min(board_dev + knapsack(supply - feed), pips that colour can pay) - feed`,
  never above the old one, with fallbacks (two devotion lands, untapper, rock/ritual, reveal surcharge, pip credit,
  ETB-untap refund).

## Oracle events, 1,000 Beasts games (seeds 31000000+)
| run | APPLY-DROP-ORDER | APPLY-DROP | ENUM-GAP | ORACLE-GAP |
|---|---|---|---|---|
| base | 314 | 89 | 66 | 155 |
| fix | 32 | 46 | 43 | 96 |
| REDUCER_ORDER_DOMAIN=0 | 310 | 85 | 59 | 106 |
| DEVOTION_FED_OVERPAY=0 | 38 | 49 | 47 | 145 |
| DEVOTION_ROUTE_OWN=0 | 33 | 47 | 47 | 96 |
| EF_CEIL_DEVOTION=0 | 32 | 46 | 43 | 96 |

Remaining Nykthos ENUM-GAPs are mostly post-gate (s31000405/366/680: the gates offer the plan; a fold/prune/dedup or the
oracle comparison loses it). Nykthos APPLY-DROPs without Incubator are the Kaheera companion (triage #3). O2 stays.

## Held-out A/B at play settings (seeds 32000000+)
Beasts 2,000 games: avg win turn 5.0755 -> 5.0725; 1 slower (gi201 4 -> 5, wins T4 at --depth 8 --budget-ms 0), 7 faster.
Boars, Dragons, Dragonstorm, Giants, Goblins, Hydras, Kitty Equipment, Merfolk Turns, Zombies, Angels, 1 Drop Burn, Mill,
Sea Creatures, Selesnya Lifegain (the other Nykthos deck): byte-identical. The cut is play-identical to the fix on all
8,600 A/B games, every per-flag arm and Selesnya.

## CPU (instructions, Beasts 1,000 games, all arms concurrent, MTG_PGO=0)
| arm | before cut vs all ON | after cut vs all ON |
|---|---|---|
| REDUCER_ORDER_DOMAIN=0 | -1.56% | -1.52% |
| DEVOTION_FED_OVERPAY=0 | +1.93% | +1.98% |
| DEVOTION_ROUTE_OWN=0 | -0.13% | -0.11% |
| EF_CEIL_DEVOTION=0 | -2.75% | -1.84% |
| all OFF | -2.13% | -1.16% |
| base binary | -2.24% | -1.28% |

Beasts fix vs base: +2.29% -> +1.29%; on the 844 identical-play games +3.40% -> +2.27%. Other decks (6,600 games,
identical) +0.25%; Selesnya +0.05%. REDUCER_ORDER_DOMAIN's cost is the different search on the 141/1,000 games whose
play it changes (flat profile, no fix function above 0.05%). EF_CEIL_DEVOTION's ~+1.8% buys no measured game or oracle
change; it is kept ON because without it the ceiling is unsound on Nykthos boards (USER question raised 11-28).
