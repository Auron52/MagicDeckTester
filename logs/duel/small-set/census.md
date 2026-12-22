# Frozen five-deck duel census (2026-12-22)

The 280-job manifest completed with `batch.DONE: rc=0 isolated=0` and
`scripts/verify_duel_small_set_census.py` passed: 200 default CEN jobs across
all twenty ordered deck pairings and 80 Cyclone CNR-arm jobs. The source was
the frozen `build/scratch/duel/int/bin/mtg.int`, not the later integrated
candidate. This report records measured outcomes and performance only. It does
not establish stage 3: the inference audit, same-agent external-play sweep,
integrated tests and replay checks, performance review, user-owned lever
decisions, and primary viewer still remain.

Reproduction identities (SHA-256): manifest
`cf52a54c572731dcce49845ee5cc08b9a5251065f1b995d7324811055a30c049`;
binary `3d6a7ffc64ee451c112bc4176999adec7efa519a144893042af6e36f774b0fa4`.

The generated report follows verbatim.

200/200 CEN jobs + 80/80 CNR jobs reported

## Per ordered pair (A = first-named seat in the manifest)
| A | B | n | A wins | B wins | other | A on play | mean win round (A / B) | CPU s/game mean | max | max job |
|---|---|---|---|---|---|---|---|---|---|---|
| EE | Stompy | 10 | 2 | 8 | 0 | 5 | 7.5 / 4.0 | 1099 | 4628 | CEN__EE__Stompy__09 |
| EE | Merfolk | 10 | 3 | 7 | 0 | 5 | 8.3 / 5.4 | 1966 | 4667 | CEN__EE__Merfolk__09 |
| EE | Cyclone | 10 | 7 | 3 | 0 | 5 | 6.7 / 5.0 | 1983 | 4172 | CEN__EE__Cyclone__04 |
| EE | MBurn | 10 | 1 | 9 | 0 | 5 | 7.0 / 3.9 | 424 | 720 | CEN__EE__MBurn__01 |
| Stompy | EE | 10 | 8 | 2 | 0 | 5 | 4.2 / 9.5 | 1134 | 2893 | CEN__Stompy__EE__09 |
| Stompy | Merfolk | 10 | 4 | 6 | 0 | 5 | 4.5 / 5.3 | 288 | 1099 | CEN__Stompy__Merfolk__01 |
| Stompy | Cyclone | 10 | 10 | 0 | 0 | 5 | 4.6 / - | 280 | 717 | CEN__Stompy__Cyclone__08 |
| Stompy | MBurn | 10 | 7 | 3 | 0 | 5 | 4.3 / 3.3 | 299 | 1226 | CEN__Stompy__MBurn__06 |
| Merfolk | EE | 10 | 8 | 2 | 0 | 5 | 4.8 / 8.0 | 1199 | 3739 | CEN__Merfolk__EE__09 |
| Merfolk | Stompy | 10 | 6 | 4 | 0 | 5 | 5.0 / 4.2 | 260 | 602 | CEN__Merfolk__Stompy__01 |
| Merfolk | Cyclone | 10 | 8 | 2 | 0 | 5 | 4.2 / 3.5 | 394 | 873 | CEN__Merfolk__Cyclone__00 |
| Merfolk | MBurn | 10 | 7 | 3 | 0 | 5 | 4.7 / 5.7 | 349 | 629 | CEN__Merfolk__MBurn__05 |
| Cyclone | EE | 10 | 3 | 7 | 0 | 5 | 5.0 / 6.4 | 1792 | 3914 | CEN__Cyclone__EE__08 |
| Cyclone | Stompy | 10 | 0 | 10 | 0 | 5 | - / 4.0 | 334 | 494 | CEN__Cyclone__Stompy__09 |
| Cyclone | Merfolk | 10 | 2 | 8 | 0 | 5 | 4.5 / 4.1 | 555 | 891 | CEN__Cyclone__Merfolk__06 |
| Cyclone | MBurn | 10 | 1 | 9 | 0 | 5 | 6.0 / 3.6 | 469 | 1125 | CEN__Cyclone__MBurn__04 |
| MBurn | EE | 10 | 10 | 0 | 0 | 5 | 4.2 / - | 440 | 665 | CEN__MBurn__EE__09 |
| MBurn | Stompy | 10 | 3 | 7 | 0 | 5 | 4.7 / 4.6 | 339 | 737 | CEN__MBurn__Stompy__06 |
| MBurn | Merfolk | 10 | 2 | 8 | 0 | 5 | 4.5 / 5.1 | 330 | 651 | CEN__MBurn__Merfolk__00 |
| MBurn | Cyclone | 10 | 9 | 1 | 0 | 5 | 3.7 / 7.0 | 394 | 827 | CEN__MBurn__Cyclone__04 |

## Per pairing, seat-independent (X wins of n, Wilson 95% CI); seat split = X wins as A / as B
| X | Y | n | X wins | X win % [CI] | X as A | X as B | on-play side wins | CPU s/game |
|---|---|---|---|---|---|---|---|---|
| EE | Stompy | 20 | 4 | 20% [8,42] | 2/10 | 2/10 | 8/20 | 1117 |
| EE | Merfolk | 20 | 5 | 25% [11,47] | 3/10 | 2/10 | 13/20 | 1582 |
| EE | Cyclone | 20 | 14 | 70% [48,85] | 7/10 | 7/10 | 10/20 | 1887 |
| EE | MBurn | 20 | 1 | 5% [1,24] | 1/10 | 0/10 | 11/20 | 432 |
| Stompy | Merfolk | 20 | 8 | 40% [22,61] | 4/10 | 4/10 | 14/20 | 274 |
| Stompy | Cyclone | 20 | 20 | 100% [84,100] | 10/10 | 10/10 | 10/20 | 307 |
| Stompy | MBurn | 20 | 14 | 70% [48,85] | 7/10 | 7/10 | 10/20 | 319 |
| Merfolk | Cyclone | 20 | 16 | 80% [58,92] | 8/10 | 8/10 | 10/20 | 475 |
| Merfolk | MBurn | 20 | 15 | 75% [53,89] | 7/10 | 8/10 | 11/20 | 339 |
| Cyclone | MBurn | 20 | 2 | 10% [3,30] | 1/10 | 1/10 | 10/20 | 432 |

## Per deck (all opponents, both seats)
- EE: 24/80 wins (30%), own-side CPU mean 569 s/game, max 4129
- Stompy: 58/80 wins (72%), own-side CPU mean 221 s/game, max 3600
- Merfolk: 58/80 wins (72%), own-side CPU mean 258 s/game, max 1549
- Cyclone: 12/80 wins (15%), own-side CPU mean 585 s/game, max 3091
- MBurn: 48/80 wins (60%), own-side CPU mean 157 s/game, max 544

Total CPU 39.8 core-h over 200 games; mean 716 s, median 424 s

## SLOW-GAME lines
  [goldfish] SLOW-GAME 113776ms  job=CEN__Stompy__Merfolk__04 gi=7044 wt=4 units=0  repro: --seed 9500045 --game-index 7044 --games 1
  [goldfish] SLOW-GAME 139372ms  job=CEN__Stompy__Merfolk__02 gi=7042 wt=-1 units=0  repro: --seed 9500043 --game-index 7042 --games 1
  [goldfish] SLOW-GAME 163669ms  job=CEN__Stompy__Merfolk__00 gi=7040 wt=-1 units=0  repro: --seed 9500041 --game-index 7040 --games 1
  [goldfish] SLOW-GAME 217078ms  job=CEN__Stompy__Merfolk__07 gi=7047 wt=-1 units=0  repro: --seed 9500048 --game-index 7047 --games 1
  [goldfish] SLOW-GAME 227528ms  job=CEN__Stompy__Merfolk__09 gi=7049 wt=4 units=0  repro: --seed 9500050 --game-index 7049 --games 1
  [goldfish] SLOW-GAME 309992ms  job=CEN__Stompy__Cyclone__02 gi=7052 wt=5 units=0  repro: --seed 9500053 --game-index 7052 --games 1
  [goldfish] SLOW-GAME 116818ms  job=CEN__Stompy__Cyclone__07 gi=7057 wt=4 units=0  repro: --seed 9500058 --game-index 7057 --games 1
  [goldfish] SLOW-GAME 357703ms  job=CEN__Stompy__Merfolk__08 gi=7048 wt=-1 units=0  repro: --seed 9500049 --game-index 7048 --games 1
  [goldfish] SLOW-GAME 394208ms  job=CEN__Stompy__Cyclone__03 gi=7053 wt=4 units=0  repro: --seed 9500054 --game-index 7053 --games 1
  [goldfish] SLOW-GAME 426141ms  job=CEN__Stompy__Cyclone__01 gi=7051 wt=5 units=0  repro: --seed 9500052 --game-index 7051 --games 1
  [goldfish] SLOW-GAME 312835ms  job=CEN__Stompy__Cyclone__04 gi=7054 wt=4 units=0  repro: --seed 9500055 --game-index 7054 --games 1
  [goldfish] SLOW-GAME 103504ms  job=CEN__Stompy__MBurn__01 gi=7061 wt=-1 units=0  repro: --seed 9500062 --game-index 7061 --games 1
  [goldfish] SLOW-GAME 322792ms  job=CEN__Stompy__Cyclone__05 gi=7055 wt=5 units=0  repro: --seed 9500056 --game-index 7055 --games 1
  [goldfish] SLOW-GAME 151254ms  job=CEN__Stompy__MBurn__00 gi=7060 wt=-1 units=0  repro: --seed 9500061 --game-index 7060 --games 1
  [goldfish] SLOW-GAME 531902ms  job=CEN__Stompy__Merfolk__06 gi=7046 wt=-1 units=0  repro: --seed 9500047 --game-index 7046 --games 1
  [goldfish] SLOW-GAME 550526ms  job=CEN__Stompy__Merfolk__05 gi=7045 wt=5 units=0  repro: --seed 9500046 --game-index 7045 --games 1
  [goldfish] SLOW-GAME 142800ms  job=CEN__Stompy__MBurn__04 gi=7064 wt=4 units=0  repro: --seed 9500065 --game-index 7064 --games 1
  [goldfish] SLOW-GAME 583089ms  job=CEN__Stompy__Cyclone__00 gi=7050 wt=4 units=0  repro: --seed 9500051 --game-index 7050 --games 1
  [goldfish] SLOW-GAME 200515ms  job=CEN__Stompy__MBurn__02 gi=7062 wt=4 units=0  repro: --seed 9500063 --game-index 7062 --games 1
  [goldfish] SLOW-GAME 466099ms  job=CEN__Stompy__Cyclone__06 gi=7056 wt=5 units=0  repro: --seed 9500057 --game-index 7056 --games 1
  [goldfish] SLOW-GAME 673136ms  job=CEN__Stompy__EE__08 gi=7008 wt=3 units=0  repro: --seed 9510009 --game-index 7008 --games 1
  [goldfish] SLOW-GAME 692370ms  job=CEN__Stompy__EE__00 gi=7000 wt=4 units=0  repro: --seed 9510001 --game-index 7000 --games 1
  [goldfish] SLOW-GAME 265509ms  job=CEN__Stompy__MBurn__05 gi=7065 wt=-1 units=0  repro: --seed 9500066 --game-index 7065 --games 1
  [goldfish] SLOW-GAME 730283ms  job=CEN__Stompy__Merfolk__03 gi=7043 wt=5 units=0  repro: --seed 9500044 --game-index 7043 --games 1
  [goldfish] SLOW-GAME 188055ms  job=CEN__Stompy__MBurn__09 gi=7069 wt=3 units=0  repro: --seed 9500070 --game-index 7069 --games 1
  [goldfish] SLOW-GAME 131673ms  job=CNR__Stompy__Cyclone__04 gi=7054 wt=4 units=0  repro: --seed 9500055 --game-index 7054 --games 1
  [goldfish] SLOW-GAME 210303ms  job=CNR__Stompy__Cyclone__02 gi=7052 wt=5 units=0  repro: --seed 9500053 --game-index 7052 --games 1
  [goldfish] SLOW-GAME 396779ms  job=CEN__Stompy__MBurn__03 gi=7063 wt=5 units=0  repro: --seed 9500064 --game-index 7063 --games 1
  [goldfish] SLOW-GAME 134794ms  job=CNR__Stompy__Cyclone__05 gi=7055 wt=5 units=0  repro: --seed 9500056 --game-index 7055 --games 1
  [goldfish] SLOW-GAME 102146ms  job=CNR__Stompy__Cyclone__07 gi=7057 wt=4 units=0  repro: --seed 9500058 --game-index 7057 --games 1
  [goldfish] SLOW-GAME 577642ms  job=CEN__Stompy__Cyclone__09 gi=7059 wt=5 units=0  repro: --seed 9500060 --game-index 7059 --games 1
  [goldfish] SLOW-GAME 392150ms  job=CEN__Stompy__MBurn__08 gi=7068 wt=7 units=0  repro: --seed 9500069 --game-index 7068 --games 1
  [goldfish] SLOW-GAME 320106ms  job=CNR__Stompy__Cyclone__03 gi=7053 wt=4 units=0  repro: --seed 9500054 --game-index 7053 --games 1
  [goldfish] SLOW-GAME 393966ms  job=CNR__Stompy__Cyclone__00 gi=7050 wt=4 units=0  repro: --seed 9500051 --game-index 7050 --games 1
  [goldfish] SLOW-GAME 241714ms  job=CNR__Stompy__Cyclone__06 gi=7056 wt=5 units=0  repro: --seed 9500057 --game-index 7056 --games 1
  [goldfish] SLOW-GAME 392267ms  job=CNR__Stompy__Cyclone__01 gi=7051 wt=5 units=0  repro: --seed 9500052 --game-index 7051 --games 1
  [goldfish] SLOW-GAME 992206ms  job=CEN__Stompy__EE__06 gi=7006 wt=4 units=0  repro: --seed 9510007 --game-index 7006 --games 1
  [goldfish] SLOW-GAME 1023302ms  job=CEN__Stompy__EE__03 gi=7003 wt=6 units=0  repro: --seed 9510004 --game-index 7003 --games 1
  [goldfish] SLOW-GAME 316354ms  job=CNR__Stompy__Cyclone__09 gi=7059 wt=5 units=0  repro: --seed 9500060 --game-index 7059 --games 1
  [goldfish] SLOW-GAME 740252ms  job=CEN__Stompy__MBurn__07 gi=7067 wt=3 units=0  repro: --seed 9500068 --game-index 7067 --games 1
  [goldfish] SLOW-GAME 1265706ms  job=CEN__Stompy__EE__01 gi=7001 wt=4 units=0  repro: --seed 9510002 --game-index 7001 --games 1
  [goldfish] SLOW-GAME 1055552ms  job=CEN__Stompy__Cyclone__08 gi=7058 wt=5 units=0  repro: --seed 9500059 --game-index 7058 --games 1
  [goldfish] SLOW-GAME 351083ms  job=CEN__Cyclone__Stompy__00 gi=7050 wt=-1 units=0  repro: --seed 9510051 --game-index 7050 --games 1
  [goldfish] SLOW-GAME 113319ms  job=CEN__Cyclone__Stompy__04 gi=7054 wt=-1 units=0  repro: --seed 9510055 --game-index 7054 --games 1
  [goldfish] SLOW-GAME 1420325ms  job=CEN__Stompy__EE__07 gi=7007 wt=4 units=0  repro: --seed 9510008 --game-index 7007 --games 1
  [goldfish] SLOW-GAME 506743ms  job=CEN__Cyclone__Stompy__01 gi=7051 wt=-1 units=0  repro: --seed 9510052 --game-index 7051 --games 1
  [goldfish] SLOW-GAME 1532573ms  job=CEN__Stompy__EE__04 gi=7004 wt=5 units=0  repro: --seed 9510005 --game-index 7004 --games 1
  [goldfish] SLOW-GAME 812006ms  job=CNR__Stompy__Cyclone__08 gi=7058 wt=5 units=0  repro: --seed 9500059 --game-index 7058 --games 1
  [goldfish] SLOW-GAME 455408ms  job=CEN__Cyclone__Stompy__02 gi=7052 wt=-1 units=0  repro: --seed 9510053 --game-index 7052 --games 1
  [goldfish] SLOW-GAME 1599364ms  job=CEN__Stompy__Merfolk__01 gi=7041 wt=-1 units=0  repro: --seed 9500042 --game-index 7041 --games 1
  [goldfish] SLOW-GAME 383100ms  job=CEN__Cyclone__Stompy__05 gi=7055 wt=-1 units=0  repro: --seed 9510056 --game-index 7055 --games 1
  [goldfish] SLOW-GAME 425735ms  job=CEN__Cyclone__Stompy__06 gi=7056 wt=-1 units=0  repro: --seed 9510057 --game-index 7056 --games 1
  [goldfish] SLOW-GAME 583090ms  job=CEN__Cyclone__Stompy__03 gi=7053 wt=-1 units=0  repro: --seed 9510054 --game-index 7053 --games 1
  [goldfish] SLOW-GAME 458200ms  job=CEN__Cyclone__Stompy__07 gi=7057 wt=-1 units=0  repro: --seed 9510058 --game-index 7057 --games 1
  [goldfish] SLOW-GAME 366650ms  job=CEN__Cyclone__Merfolk__02 gi=7072 wt=4 units=0  repro: --seed 9510073 --game-index 7072 --games 1
  [goldfish] SLOW-GAME 281987ms  job=CEN__Cyclone__Merfolk__04 gi=7074 wt=-1 units=0  repro: --seed 9510075 --game-index 7074 --games 1
  [goldfish] SLOW-GAME 535779ms  job=CEN__Cyclone__Stompy__08 gi=7058 wt=-1 units=0  repro: --seed 9510059 --game-index 7058 --games 1
  [goldfish] SLOW-GAME 641013ms  job=CEN__Cyclone__Stompy__09 gi=7059 wt=-1 units=0  repro: --seed 9510060 --game-index 7059 --games 1
  [goldfish] SLOW-GAME 1727555ms  job=CEN__Stompy__MBurn__06 gi=7066 wt=4 units=0  repro: --seed 9500067 --game-index 7066 --games 1
  [goldfish] SLOW-GAME 1410091ms  job=CEN__Cyclone__EE__00 gi=7020 wt=-1 units=0  repro: --seed 9510021 --game-index 7020 --games 1
  [goldfish] SLOW-GAME 400513ms  job=CEN__Cyclone__Merfolk__07 gi=7077 wt=-1 units=0  repro: --seed 9510078 --game-index 7077 --games 1
  [goldfish] SLOW-GAME 705378ms  job=CEN__Cyclone__Merfolk__03 gi=7073 wt=-1 units=0  repro: --seed 9510074 --game-index 7073 --games 1
  [goldfish] SLOW-GAME 2350161ms  job=CEN__Stompy__EE__02 gi=7002 wt=4 units=0  repro: --seed 9510003 --game-index 7002 --games 1
  [goldfish] SLOW-GAME 842167ms  job=CEN__Cyclone__Merfolk__00 gi=7070 wt=-1 units=0  repro: --seed 9510071 --game-index 7070 --games 1
  [goldfish] SLOW-GAME 434391ms  job=CEN__Cyclone__MBurn__00 gi=7090 wt=-1 units=0  repro: --seed 9500091 --game-index 7090 --games 1
  [goldfish] SLOW-GAME 1472184ms  job=CEN__Cyclone__EE__05 gi=7025 wt=-1 units=0  repro: --seed 9510026 --game-index 7025 --games 1
  [goldfish] SLOW-GAME 279092ms  job=CEN__Cyclone__MBurn__01 gi=7091 wt=-1 units=0  repro: --seed 9500092 --game-index 7091 --games 1
  [goldfish] SLOW-GAME 516561ms  job=CEN__Cyclone__Merfolk__08 gi=7078 wt=-1 units=0  repro: --seed 9510079 --game-index 7078 --games 1
  [goldfish] SLOW-GAME 285667ms  job=CEN__Cyclone__MBurn__02 gi=7092 wt=-1 units=0  repro: --seed 9500093 --game-index 7092 --games 1
  [goldfish] SLOW-GAME 205140ms  job=CEN__Cyclone__MBurn__05 gi=7095 wt=-1 units=0  repro: --seed 9500096 --game-index 7095 --games 1
  [goldfish] SLOW-GAME 1687869ms  job=CEN__Cyclone__EE__03 gi=7023 wt=-1 units=0  repro: --seed 9510024 --game-index 7023 --games 1
  [goldfish] SLOW-GAME 2579741ms  job=CEN__Stompy__EE__05 gi=7005 wt=-1 units=0  repro: --seed 9510006 --game-index 7005 --games 1
  [goldfish] SLOW-GAME 238322ms  job=CEN__Cyclone__MBurn__08 gi=7098 wt=-1 units=0  repro: --seed 9500099 --game-index 7098 --games 1
  [goldfish] SLOW-GAME 1121748ms  job=CEN__Cyclone__Merfolk__01 gi=7071 wt=-1 units=0  repro: --seed 9510072 --game-index 7071 --games 1
  [goldfish] SLOW-GAME 755580ms  job=CEN__Cyclone__Merfolk__09 gi=7079 wt=-1 units=0  repro: --seed 9510080 --game-index 7079 --games 1
  [goldfish] SLOW-GAME 1899128ms  job=CEN__Cyclone__EE__02 gi=7022 wt=-1 units=0  repro: --seed 9510023 --game-index 7022 --games 1
  [goldfish] SLOW-GAME 433599ms  job=CEN__Cyclone__MBurn__06 gi=7096 wt=-1 units=0  repro: --seed 9500097 --game-index 7096 --games 1
  [goldfish] SLOW-GAME 1014832ms  job=CEN__Cyclone__Merfolk__05 gi=7075 wt=-1 units=0  repro: --seed 9510076 --game-index 7075 --games 1
  [goldfish] SLOW-GAME 1845077ms  job=CEN__Cyclone__EE__07 gi=7027 wt=5 units=0  repro: --seed 9510028 --game-index 7027 --games 1
  [goldfish] SLOW-GAME 1134186ms  job=CEN__Cyclone__Merfolk__06 gi=7076 wt=5 units=0  repro: --seed 9510077 --game-index 7076 --games 1
  [goldfish] SLOW-GAME 253350ms  job=CNR__Cyclone__Stompy__02 gi=7052 wt=-1 units=0  repro: --seed 9510053 --game-index 7052 --games 1
  [goldfish] SLOW-GAME 2116443ms  job=CEN__Cyclone__EE__06 gi=7026 wt=5 units=0  repro: --seed 9510027 --game-index 7026 --games 1
  [goldfish] SLOW-GAME 308883ms  job=CNR__Cyclone__Stompy__00 gi=7050 wt=-1 units=0  repro: --seed 9510051 --game-index 7050 --games 1
  [goldfish] SLOW-GAME 879445ms  job=CEN__Cyclone__MBurn__03 gi=7093 wt=-1 units=0  repro: --seed 9500094 --game-index 7093 --games 1
  [goldfish] SLOW-GAME 93479ms  job=CNR__Cyclone__Stompy__04 gi=7054 wt=-1 units=0  repro: --seed 9510055 --game-index 7054 --games 1
  [goldfish] SLOW-GAME 462325ms  job=CNR__Cyclone__Stompy__01 gi=7051 wt=-1 units=0  repro: --seed 9510052 --game-index 7051 --games 1
  [goldfish] SLOW-GAME 182408ms  job=CNR__Cyclone__Stompy__06 gi=7056 wt=-1 units=0  repro: --seed 9510057 --game-index 7056 --games 1
  [goldfish] SLOW-GAME 2321277ms  job=CEN__Cyclone__EE__09 gi=7029 wt=-1 units=0  repro: --seed 9510030 --game-index 7029 --games 1
  [goldfish] SLOW-GAME 934473ms  job=CEN__Cyclone__MBurn__07 gi=7097 wt=-1 units=0  repro: --seed 9500098 --game-index 7097 --games 1
  [goldfish] SLOW-GAME 264370ms  job=CNR__Cyclone__Stompy__05 gi=7055 wt=-1 units=0  repro: --seed 9510056 --game-index 7055 --games 1
  [goldfish] SLOW-GAME 938619ms  job=CEN__Cyclone__MBurn__09 gi=7099 wt=-1 units=0  repro: --seed 9500100 --game-index 7099 --games 1
  [goldfish] SLOW-GAME 697018ms  job=CNR__Cyclone__Stompy__03 gi=7053 wt=-1 units=0  repro: --seed 9510054 --game-index 7053 --games 1
  [goldfish] SLOW-GAME 355197ms  job=CNR__Cyclone__Merfolk__02 gi=7072 wt=4 units=0  repro: --seed 9510073 --game-index 7072 --games 1
  [goldfish] SLOW-GAME 664671ms  job=CNR__Cyclone__Stompy__07 gi=7057 wt=11 units=0  repro: --seed 9510058 --game-index 7057 --games 1
  [goldfish] SLOW-GAME 445931ms  job=CNR__Cyclone__Merfolk__04 gi=7074 wt=-1 units=0  repro: --seed 9510075 --game-index 7074 --games 1
  [goldfish] SLOW-GAME 1584734ms  job=CEN__Cyclone__MBurn__04 gi=7094 wt=6 units=0  repro: --seed 9500095 --game-index 7094 --games 1
  [goldfish] SLOW-GAME 2988708ms  job=CEN__Cyclone__EE__04 gi=7024 wt=5 units=0  repro: --seed 9510025 --game-index 7024 --games 1
  [goldfish] SLOW-GAME 722829ms  job=CNR__Cyclone__Stompy__08 gi=7058 wt=-1 units=0  repro: --seed 9510059 --game-index 7058 --games 1
  [goldfish] SLOW-GAME 3074689ms  job=CEN__Cyclone__EE__01 gi=7021 wt=-1 units=0  repro: --seed 9510022 --game-index 7021 --games 1
  [goldfish] SLOW-GAME 697515ms  job=CNR__Cyclone__Stompy__09 gi=7059 wt=-1 units=0  repro: --seed 9510060 --game-index 7059 --games 1
  [goldfish] SLOW-GAME 1517235ms  job=CNR__Cyclone__EE__00 gi=7020 wt=-1 units=0  repro: --seed 9510021 --game-index 7020 --games 1
  [goldfish] SLOW-GAME 176710ms  job=CNR__Cyclone__MBurn__01 gi=7091 wt=-1 units=0  repro: --seed 9500092 --game-index 7091 --games 1
  [goldfish] SLOW-GAME 796653ms  job=CNR__Cyclone__Merfolk__00 gi=7070 wt=-1 units=0  repro: --seed 9510071 --game-index 7070 --games 1
  [goldfish] SLOW-GAME 744763ms  job=CNR__Cyclone__Merfolk__03 gi=7073 wt=-1 units=0  repro: --seed 9510074 --game-index 7073 --games 1
  [goldfish] SLOW-GAME 4099819ms  job=CEN__Stompy__EE__09 gi=7009 wt=-1 units=0  repro: --seed 9510010 --game-index 7009 --games 1
  [goldfish] SLOW-GAME 362098ms  job=CNR__Cyclone__Merfolk__08 gi=7078 wt=-1 units=0  repro: --seed 9510079 --game-index 7078 --games 1
  [goldfish] SLOW-GAME 252354ms  job=CNR__Cyclone__MBurn__02 gi=7092 wt=-1 units=0  repro: --seed 9500093 --game-index 7092 --games 1
  [goldfish] SLOW-GAME 1594019ms  job=CNR__Cyclone__EE__05 gi=7025 wt=-1 units=0  repro: --seed 9510026 --game-index 7025 --games 1
  [goldfish] SLOW-GAME 422807ms  job=CNR__Cyclone__Merfolk__07 gi=7077 wt=-1 units=0  repro: --seed 9510078 --game-index 7077 --games 1
  [goldfish] SLOW-GAME 149880ms  job=CNR__Cyclone__MBurn__05 gi=7095 wt=-1 units=0  repro: --seed 9500096 --game-index 7095 --games 1
  [goldfish] SLOW-GAME 435849ms  job=CNR__Cyclone__MBurn__00 gi=7090 wt=-1 units=0  repro: --seed 9500091 --game-index 7090 --games 1
  [goldfish] SLOW-GAME 1640722ms  job=CNR__Cyclone__EE__07 gi=7027 wt=5 units=0  repro: --seed 9510028 --game-index 7027 --games 1
  [goldfish] SLOW-GAME 236199ms  job=CNR__Cyclone__MBurn__08 gi=7098 wt=-1 units=0  repro: --seed 9500099 --game-index 7098 --games 1
  [goldfish] SLOW-GAME 314615ms  job=CNR__Cyclone__MBurn__06 gi=7096 wt=-1 units=0  repro: --seed 9500097 --game-index 7096 --games 1
  [goldfish] SLOW-GAME 1887938ms  job=CNR__Cyclone__EE__03 gi=7023 wt=-1 units=0  repro: --seed 9510024 --game-index 7023 --games 1
  [goldfish] SLOW-GAME 1841371ms  job=CNR__Cyclone__EE__06 gi=7026 wt=5 units=0  repro: --seed 9510027 --game-index 7026 --games 1
  [goldfish] SLOW-GAME 1994831ms  job=CNR__Cyclone__EE__02 gi=7022 wt=-1 units=0  repro: --seed 9510023 --game-index 7022 --games 1
  [goldfish] SLOW-GAME 887571ms  job=CNR__Cyclone__Merfolk__05 gi=7075 wt=-1 units=0  repro: --seed 9510076 --game-index 7075 --games 1
  [goldfish] SLOW-GAME 1231417ms  job=CNR__Cyclone__Merfolk__01 gi=7071 wt=-1 units=0  repro: --seed 9510072 --game-index 7071 --games 1
  [goldfish] SLOW-GAME 726623ms  job=CNR__Cyclone__Merfolk__09 gi=7079 wt=-1 units=0  repro: --seed 9510080 --game-index 7079 --games 1
  [goldfish] SLOW-GAME 412399ms  job=CEN__EE__Stompy__02 gi=7002 wt=-1 units=0  repro: --seed 9500003 --game-index 7002 --games 1
  [goldfish] SLOW-GAME 691675ms  job=CNR__Cyclone__MBurn__03 gi=7093 wt=-1 units=0  repro: --seed 9500094 --game-index 7093 --games 1
  [goldfish] SLOW-GAME 591251ms  job=CEN__EE__Stompy__00 gi=7000 wt=-1 units=0  repro: --seed 9500001 --game-index 7000 --games 1
  [goldfish] SLOW-GAME 2040262ms  job=CNR__Cyclone__EE__09 gi=7029 wt=-1 units=0  repro: --seed 9510030 --game-index 7029 --games 1
  [goldfish] SLOW-GAME 593380ms  job=CEN__EE__Stompy__03 gi=7003 wt=-1 units=0  repro: --seed 9500004 --game-index 7003 --games 1
  [goldfish] SLOW-GAME 1177059ms  job=CNR__Cyclone__Merfolk__06 gi=7076 wt=5 units=0  repro: --seed 9510077 --game-index 7076 --games 1
  [goldfish] SLOW-GAME 267860ms  job=CEN__EE__Merfolk__06 gi=7016 wt=-1 units=0  repro: --seed 9500017 --game-index 7016 --games 1
  [goldfish] SLOW-GAME 630264ms  job=CEN__EE__Stompy__08 gi=7008 wt=-1 units=0  repro: --seed 9500009 --game-index 7008 --games 1
  [goldfish] SLOW-GAME 959225ms  job=CNR__Cyclone__MBurn__07 gi=7097 wt=-1 units=0  repro: --seed 9500098 --game-index 7097 --games 1
  [goldfish] SLOW-GAME 930684ms  job=CNR__Cyclone__MBurn__09 gi=7099 wt=-1 units=0  repro: --seed 9500100 --game-index 7099 --games 1
  [goldfish] SLOW-GAME 745137ms  job=CEN__EE__Stompy__06 gi=7006 wt=-1 units=0  repro: --seed 9500007 --game-index 7006 --games 1
  [goldfish] SLOW-GAME 586135ms  job=CEN__EE__Merfolk__02 gi=7012 wt=-1 units=0  repro: --seed 9500013 --game-index 7012 --games 1
  [goldfish] SLOW-GAME 802535ms  job=CEN__EE__Merfolk__00 gi=7010 wt=-1 units=0  repro: --seed 9500011 --game-index 7010 --games 1
  [goldfish] SLOW-GAME 2755841ms  job=CNR__Cyclone__EE__04 gi=7024 wt=5 units=0  repro: --seed 9510025 --game-index 7024 --games 1
  [goldfish] SLOW-GAME 1171245ms  job=CEN__EE__Stompy__01 gi=7001 wt=-1 units=0  repro: --seed 9500002 --game-index 7001 --games 1
  [goldfish] SLOW-GAME 962152ms  job=CEN__EE__Stompy__07 gi=7007 wt=-1 units=0  repro: --seed 9500008 --game-index 7007 --games 1
  [goldfish] SLOW-GAME 2956098ms  job=CNR__Cyclone__EE__01 gi=7021 wt=-1 units=0  repro: --seed 9510022 --game-index 7021 --games 1
  [goldfish] SLOW-GAME 1491129ms  job=CNR__Cyclone__MBurn__04 gi=7094 wt=6 units=0  repro: --seed 9500095 --game-index 7094 --games 1
  [goldfish] SLOW-GAME 1159147ms  job=CEN__EE__Merfolk__04 gi=7014 wt=-1 units=0  repro: --seed 9500015 --game-index 7014 --games 1
  [goldfish] SLOW-GAME 1492734ms  job=CEN__EE__Stompy__05 gi=7005 wt=-1 units=0  repro: --seed 9500006 --game-index 7005 --games 1
  [goldfish] SLOW-GAME 1554219ms  job=CEN__EE__Stompy__04 gi=7004 wt=6 units=0  repro: --seed 9500005 --game-index 7004 --games 1
  [goldfish] SLOW-GAME 451165ms  job=CEN__EE__MBurn__00 gi=7030 wt=-1 units=0  repro: --seed 9500031 --game-index 7030 --games 1
  [goldfish] SLOW-GAME 1059487ms  job=CEN__EE__Cyclone__05 gi=7025 wt=-1 units=0  repro: --seed 9500026 --game-index 7025 --games 1
  [goldfish] SLOW-GAME 423033ms  job=CEN__EE__MBurn__05 gi=7035 wt=-1 units=0  repro: --seed 9500036 --game-index 7035 --games 1
  [goldfish] SLOW-GAME 5364172ms  job=CEN__Cyclone__EE__08 gi=7028 wt=-1 units=0  repro: --seed 9510029 --game-index 7028 --games 1
  [goldfish] SLOW-GAME 584309ms  job=CEN__EE__MBurn__02 gi=7032 wt=-1 units=0  repro: --seed 9500033 --game-index 7032 --games 1
  [goldfish] SLOW-GAME 1555089ms  job=CEN__EE__Merfolk__08 gi=7018 wt=-1 units=0  repro: --seed 9500019 --game-index 7018 --games 1
  [goldfish] SLOW-GAME 664027ms  job=CEN__EE__MBurn__03 gi=7033 wt=-1 units=0  repro: --seed 9500034 --game-index 7033 --games 1
  [goldfish] SLOW-GAME 1119005ms  job=CEN__EE__MBurn__01 gi=7031 wt=-1 units=0  repro: --seed 9500032 --game-index 7031 --games 1
  [goldfish] SLOW-GAME 750198ms  job=CEN__EE__MBurn__04 gi=7034 wt=-1 units=0  repro: --seed 9500035 --game-index 7034 --games 1
  [goldfish] SLOW-GAME 377310ms  job=CEN__EE__MBurn__08 gi=7038 wt=-1 units=0  repro: --seed 9500039 --game-index 7038 --games 1
  [goldfish] SLOW-GAME 549783ms  job=CEN__EE__MBurn__06 gi=7036 wt=-1 units=0  repro: --seed 9500037 --game-index 7036 --games 1
  [goldfish] SLOW-GAME 512417ms  job=CEN__EE__MBurn__07 gi=7037 wt=-1 units=0  repro: --seed 9500038 --game-index 7037 --games 1
  [goldfish] SLOW-GAME 2254968ms  job=CEN__EE__Merfolk__03 gi=7013 wt=-1 units=0  repro: --seed 9500014 --game-index 7013 --games 1
  [goldfish] SLOW-GAME 1688823ms  job=CEN__EE__Cyclone__09 gi=7029 wt=7 units=0  repro: --seed 9500030 --game-index 7029 --games 1
  [goldfish] SLOW-GAME 1881079ms  job=CEN__EE__Cyclone__06 gi=7026 wt=6 units=0  repro: --seed 9500027 --game-index 7026 --games 1
  [goldfish] SLOW-GAME 927040ms  job=CEN__EE__MBurn__09 gi=7039 wt=7 units=0  repro: --seed 9500040 --game-index 7039 --games 1
  [goldfish] SLOW-GAME 2513502ms  job=CEN__EE__Merfolk__07 gi=7017 wt=-1 units=0  repro: --seed 9500018 --game-index 7017 --games 1
  [goldfish] SLOW-GAME 2326719ms  job=CEN__EE__Cyclone__00 gi=7020 wt=6 units=0  repro: --seed 9500021 --game-index 7020 --games 1
  [goldfish] SLOW-GAME 2527778ms  job=CEN__EE__Cyclone__03 gi=7023 wt=7 units=0  repro: --seed 9500024 --game-index 7023 --games 1
  [goldfish] SLOW-GAME 936833ms  job=CNR__EE__Cyclone__05 gi=7025 wt=-1 units=0  repro: --seed 9500026 --game-index 7025 --games 1
  [goldfish] SLOW-GAME 2777586ms  job=CEN__EE__Cyclone__01 gi=7021 wt=6 units=0  repro: --seed 9500022 --game-index 7021 --games 1
  [goldfish] SLOW-GAME 2788424ms  job=CEN__EE__Cyclone__02 gi=7022 wt=6 units=0  repro: --seed 9500023 --game-index 7022 --games 1
  [goldfish] SLOW-GAME 574110ms  job=CEN__Merfolk__EE__01 gi=7011 wt=4 units=0  repro: --seed 9510012 --game-index 7011 --games 1
  [goldfish] SLOW-GAME 505833ms  job=CEN__Merfolk__EE__03 gi=7013 wt=4 units=0  repro: --seed 9510014 --game-index 7013 --games 1
  [goldfish] SLOW-GAME 876553ms  job=CEN__Merfolk__EE__00 gi=7010 wt=5 units=0  repro: --seed 9510011 --game-index 7010 --games 1
  [goldfish] SLOW-GAME 5465635ms  job=CNR__Cyclone__EE__08 gi=7028 wt=-1 units=0  repro: --seed 9510029 --game-index 7028 --games 1
  [goldfish] SLOW-GAME 1421551ms  job=CNR__EE__Cyclone__06 gi=7026 wt=6 units=0  repro: --seed 9500027 --game-index 7026 --games 1
  [goldfish] SLOW-GAME 1907091ms  job=CNR__EE__Cyclone__01 gi=7021 wt=6 units=0  repro: --seed 9500022 --game-index 7021 --games 1
  [goldfish] SLOW-GAME 132047ms  job=CEN__Merfolk__Stompy__02 gi=7042 wt=-1 units=0  repro: --seed 9510043 --game-index 7042 --games 1
  [goldfish] SLOW-GAME 669751ms  job=CEN__Merfolk__EE__07 gi=7017 wt=5 units=0  repro: --seed 9510018 --game-index 7017 --games 1
  [goldfish] SLOW-GAME 763844ms  job=CEN__Merfolk__EE__05 gi=7015 wt=4 units=0  repro: --seed 9510016 --game-index 7015 --games 1
  [goldfish] SLOW-GAME 1255757ms  job=CEN__Merfolk__EE__02 gi=7012 wt=4 units=0  repro: --seed 9510013 --game-index 7012 --games 1
  [goldfish] SLOW-GAME 90216ms  job=CEN__Merfolk__Stompy__04 gi=7044 wt=-1 units=0  repro: --seed 9510045 --game-index 7044 --games 1
  [goldfish] SLOW-GAME 117208ms  job=CEN__Merfolk__Stompy__03 gi=7043 wt=5 units=0  repro: --seed 9510044 --game-index 7043 --games 1
  [goldfish] SLOW-GAME 3353496ms  job=CEN__EE__Cyclone__07 gi=7027 wt=9 units=0  repro: --seed 9500028 --game-index 7027 --games 1
  [goldfish] SLOW-GAME 1519704ms  job=CNR__EE__Cyclone__09 gi=7029 wt=7 units=0  repro: --seed 9500030 --game-index 7029 --games 1
  [goldfish] SLOW-GAME 67417ms  job=CEN__Merfolk__Stompy__07 gi=7047 wt=5 units=0  repro: --seed 9510048 --game-index 7047 --games 1
  [goldfish] SLOW-GAME 54193ms  job=CEN__Merfolk__Stompy__09 gi=7049 wt=-1 units=0  repro: --seed 9510050 --game-index 7049 --games 1
  [goldfish] SLOW-GAME 2338166ms  job=CNR__EE__Cyclone__00 gi=7020 wt=6 units=0  repro: --seed 9500021 --game-index 7020 --games 1
  [goldfish] SLOW-GAME 538949ms  job=CEN__Merfolk__Stompy__00 gi=7040 wt=6 units=0  repro: --seed 9510041 --game-index 7040 --games 1
  [goldfish] SLOW-GAME 3386376ms  job=CEN__EE__Cyclone__08 gi=7028 wt=-1 units=0  repro: --seed 9500029 --game-index 7028 --games 1
  [goldfish] SLOW-GAME 322590ms  job=CEN__Merfolk__Stompy__05 gi=7045 wt=4 units=0  repro: --seed 9510046 --game-index 7045 --games 1
  [goldfish] SLOW-GAME 254284ms  job=CEN__Merfolk__Cyclone__01 gi=7071 wt=4 units=0  repro: --seed 9500072 --game-index 7071 --games 1
  [goldfish] SLOW-GAME 2363375ms  job=CNR__EE__Cyclone__03 gi=7023 wt=7 units=0  repro: --seed 9500024 --game-index 7023 --games 1
  [goldfish] SLOW-GAME 756481ms  job=CEN__Merfolk__Stompy__01 gi=7041 wt=5 units=0  repro: --seed 9510042 --game-index 7041 --games 1
  [goldfish] SLOW-GAME 313233ms  job=CEN__Merfolk__Cyclone__03 gi=7073 wt=4 units=0  repro: --seed 9500074 --game-index 7073 --games 1
  [goldfish] SLOW-GAME 441363ms  job=CEN__Merfolk__Stompy__08 gi=7048 wt=-1 units=0  repro: --seed 9510049 --game-index 7048 --games 1
  [goldfish] SLOW-GAME 470359ms  job=CEN__Merfolk__Cyclone__02 gi=7072 wt=-1 units=0  repro: --seed 9500073 --game-index 7072 --games 1
  [goldfish] SLOW-GAME 106320ms  job=CEN__Merfolk__MBurn__01 gi=7081 wt=5 units=0  repro: --seed 9500082 --game-index 7081 --games 1
  [goldfish] SLOW-GAME 305615ms  job=CEN__Merfolk__Cyclone__06 gi=7076 wt=-1 units=0  repro: --seed 9500077 --game-index 7076 --games 1
  [goldfish] SLOW-GAME 1109398ms  job=CEN__Merfolk__EE__08 gi=7018 wt=5 units=0  repro: --seed 9510019 --game-index 7018 --games 1
  [goldfish] SLOW-GAME 251300ms  job=CEN__Merfolk__Cyclone__09 gi=7079 wt=4 units=0  repro: --seed 9500080 --game-index 7079 --games 1
  [goldfish] SLOW-GAME 750904ms  job=CEN__Merfolk__Stompy__06 gi=7046 wt=5 units=0  repro: --seed 9510047 --game-index 7046 --games 1
  [goldfish] SLOW-GAME 622498ms  job=CEN__Merfolk__Cyclone__05 gi=7075 wt=4 units=0  repro: --seed 9500076 --game-index 7075 --games 1
  [goldfish] SLOW-GAME 381073ms  job=CEN__Merfolk__MBurn__00 gi=7080 wt=5 units=0  repro: --seed 9500081 --game-index 7080 --games 1
  [goldfish] SLOW-GAME 681656ms  job=CEN__Merfolk__Cyclone__04 gi=7074 wt=5 units=0  repro: --seed 9500075 --game-index 7074 --games 1
  [goldfish] SLOW-GAME 2862615ms  job=CNR__EE__Cyclone__02 gi=7022 wt=6 units=0  repro: --seed 9500023 --game-index 7022 --games 1
  [goldfish] SLOW-GAME 520831ms  job=CEN__Merfolk__Cyclone__07 gi=7077 wt=4 units=0  repro: --seed 9500078 --game-index 7077 --games 1
  [goldfish] SLOW-GAME 502737ms  job=CEN__Merfolk__Cyclone__08 gi=7078 wt=4 units=0  repro: --seed 9500079 --game-index 7078 --games 1
  [goldfish] SLOW-GAME 135589ms  job=CEN__Merfolk__MBurn__08 gi=7088 wt=-1 units=0  repro: --seed 9500089 --game-index 7088 --games 1
  [goldfish] SLOW-GAME 388939ms  job=CEN__Merfolk__MBurn__04 gi=7084 wt=5 units=0  repro: --seed 9500085 --game-index 7084 --games 1
  [goldfish] SLOW-GAME 417913ms  job=CEN__Merfolk__MBurn__06 gi=7086 wt=4 units=0  repro: --seed 9500087 --game-index 7086 --games 1
  [goldfish] SLOW-GAME 519915ms  job=CEN__Merfolk__MBurn__02 gi=7082 wt=-1 units=0  repro: --seed 9500083 --game-index 7082 --games 1
  [goldfish] SLOW-GAME 249700ms  job=CNR__Merfolk__Cyclone__01 gi=7071 wt=4 units=0  repro: --seed 9500072 --game-index 7071 --games 1
  [goldfish] SLOW-GAME 337319ms  job=CEN__Merfolk__MBurn__09 gi=7089 wt=-1 units=0  repro: --seed 9500090 --game-index 7089 --games 1
  [goldfish] SLOW-GAME 292145ms  job=CNR__Merfolk__Cyclone__03 gi=7073 wt=4 units=0  repro: --seed 9500074 --game-index 7073 --games 1
  [goldfish] SLOW-GAME 67771ms  job=CNR__Merfolk__Cyclone__09 gi=7079 wt=4 units=0  repro: --seed 9500080 --game-index 7079 --games 1
  [goldfish] SLOW-GAME 638788ms  job=CEN__Merfolk__MBurn__03 gi=7083 wt=4 units=0  repro: --seed 9500084 --game-index 7083 --games 1
  [goldfish] SLOW-GAME 1141402ms  job=CEN__Merfolk__Cyclone__00 gi=7070 wt=5 units=0  repro: --seed 9500071 --game-index 7070 --games 1
  [goldfish] SLOW-GAME 364978ms  job=CNR__Merfolk__Cyclone__02 gi=7072 wt=-1 units=0  repro: --seed 9500073 --game-index 7072 --games 1
  [goldfish] SLOW-GAME 260630ms  job=CNR__Merfolk__Cyclone__06 gi=7076 wt=-1 units=0  repro: --seed 9500077 --game-index 7076 --games 1
  [goldfish] SLOW-GAME 587127ms  job=CEN__Merfolk__MBurn__07 gi=7087 wt=4 units=0  repro: --seed 9500088 --game-index 7087 --games 1
  [goldfish] SLOW-GAME 763848ms  job=CEN__Merfolk__MBurn__05 gi=7085 wt=6 units=0  repro: --seed 9500086 --game-index 7085 --games 1
  [goldfish] SLOW-GAME 2221519ms  job=CEN__Merfolk__EE__06 gi=7016 wt=-1 units=0  repro: --seed 9510017 --game-index 7016 --games 1
  [goldfish] SLOW-GAME 325837ms  job=CEN__MBurn__EE__00 gi=7030 wt=3 units=0  repro: --seed 9510031 --game-index 7030 --games 1
  [goldfish] SLOW-GAME 467150ms  job=CNR__Merfolk__Cyclone__07 gi=7077 wt=4 units=0  repro: --seed 9500078 --game-index 7077 --games 1
  [goldfish] SLOW-GAME 5629484ms  job=CEN__EE__Merfolk__01 gi=7011 wt=7 units=0  repro: --seed 9500012 --game-index 7011 --games 1
  [goldfish] SLOW-GAME 577762ms  job=CNR__Merfolk__Cyclone__05 gi=7075 wt=4 units=0  repro: --seed 9500076 --game-index 7075 --games 1
  [goldfish] SLOW-GAME 678343ms  job=CNR__Merfolk__Cyclone__04 gi=7074 wt=5 units=0  repro: --seed 9500075 --game-index 7074 --games 1
  [goldfish] SLOW-GAME 53370ms  job=CEN__MBurn__Stompy__01 gi=7061 wt=-1 units=0  repro: --seed 9510062 --game-index 7061 --games 1
  [goldfish] SLOW-GAME 3187070ms  job=CNR__EE__Cyclone__08 gi=7028 wt=-1 units=0  repro: --seed 9500029 --game-index 7028 --games 1
  [goldfish] SLOW-GAME 535991ms  job=CNR__Merfolk__Cyclone__08 gi=7078 wt=4 units=0  repro: --seed 9500079 --game-index 7078 --games 1
  [goldfish] SLOW-GAME 5628783ms  job=CEN__EE__Merfolk__05 gi=7015 wt=10 units=0  repro: --seed 9500016 --game-index 7015 --games 1
  [goldfish] SLOW-GAME 892311ms  job=CNR__Merfolk__Cyclone__00 gi=7070 wt=5 units=0  repro: --seed 9500071 --game-index 7070 --games 1
  [goldfish] SLOW-GAME 440365ms  job=CEN__MBurn__EE__05 gi=7035 wt=4 units=0  repro: --seed 9510036 --game-index 7035 --games 1
  [goldfish] SLOW-GAME 546531ms  job=CEN__MBurn__EE__04 gi=7034 wt=4 units=0  repro: --seed 9510035 --game-index 7034 --games 1
  [goldfish] SLOW-GAME 445008ms  job=CEN__MBurn__EE__06 gi=7036 wt=4 units=0  repro: --seed 9510037 --game-index 7036 --games 1
  [goldfish] SLOW-GAME 351777ms  job=CEN__MBurn__EE__08 gi=7038 wt=3 units=0  repro: --seed 9510039 --game-index 7038 --games 1
  [goldfish] SLOW-GAME 615973ms  job=CEN__MBurn__EE__01 gi=7031 wt=4 units=0  repro: --seed 9510032 --game-index 7031 --games 1
  [goldfish] SLOW-GAME 185834ms  job=CEN__MBurn__Stompy__05 gi=7065 wt=-1 units=0  repro: --seed 9510066 --game-index 7065 --games 1
  [goldfish] SLOW-GAME 95821ms  job=CEN__MBurn__Stompy__09 gi=7069 wt=4 units=0  repro: --seed 9510070 --game-index 7069 --games 1
  [goldfish] SLOW-GAME 2806969ms  job=CEN__Merfolk__EE__04 gi=7014 wt=7 units=0  repro: --seed 9510015 --game-index 7014 --games 1
  [goldfish] SLOW-GAME 109513ms  job=CEN__MBurn__Merfolk__01 gi=7081 wt=-1 units=0  repro: --seed 9510082 --game-index 7081 --games 1
  [goldfish] SLOW-GAME 329472ms  job=CEN__MBurn__Stompy__02 gi=7062 wt=-1 units=0  repro: --seed 9510063 --game-index 7062 --games 1
  [goldfish] SLOW-GAME 524471ms  job=CEN__MBurn__EE__07 gi=7037 wt=4 units=0  repro: --seed 9510038 --game-index 7037 --games 1
  [goldfish] SLOW-GAME 713375ms  job=CEN__MBurn__EE__02 gi=7032 wt=4 units=0  repro: --seed 9510033 --game-index 7032 --games 1
  [goldfish] SLOW-GAME 5455417ms  job=CEN__EE__Cyclone__04 gi=7024 wt=-1 units=0  repro: --seed 9500025 --game-index 7024 --games 1
  [goldfish] SLOW-GAME 143445ms  job=CEN__MBurn__Merfolk__02 gi=7082 wt=-1 units=0  repro: --seed 9510083 --game-index 7082 --games 1
  [goldfish] SLOW-GAME 761115ms  job=CEN__MBurn__EE__03 gi=7033 wt=6 units=0  repro: --seed 9510034 --game-index 7033 --games 1
  [goldfish] SLOW-GAME 437750ms  job=CEN__MBurn__Stompy__03 gi=7063 wt=4 units=0  repro: --seed 9510064 --game-index 7063 --games 1
  [goldfish] SLOW-GAME 410064ms  job=CEN__MBurn__Stompy__04 gi=7064 wt=-1 units=0  repro: --seed 9510065 --game-index 7064 --games 1
  [goldfish] SLOW-GAME 185784ms  job=CEN__MBurn__Merfolk__08 gi=7088 wt=4 units=0  repro: --seed 9510089 --game-index 7088 --games 1
  [goldfish] SLOW-GAME 287967ms  job=CEN__MBurn__Merfolk__04 gi=7084 wt=-1 units=0  repro: --seed 9510085 --game-index 7084 --games 1
  [goldfish] SLOW-GAME 6234647ms  job=CEN__EE__Stompy__09 gi=7009 wt=9 units=0  repro: --seed 9500010 --game-index 7009 --games 1
  [goldfish] SLOW-GAME 576119ms  job=CEN__MBurn__Stompy__00 gi=7060 wt=-1 units=0  repro: --seed 9510061 --game-index 7060 --games 1
  [goldfish] SLOW-GAME 334992ms  job=CEN__MBurn__Merfolk__03 gi=7083 wt=5 units=0  repro: --seed 9510084 --game-index 7083 --games 1
  [goldfish] SLOW-GAME 298585ms  job=CEN__MBurn__Merfolk__06 gi=7086 wt=-1 units=0  repro: --seed 9510087 --game-index 7086 --games 1
  [goldfish] SLOW-GAME 247976ms  job=CEN__MBurn__Cyclone__01 gi=7091 wt=3 units=0  repro: --seed 9510092 --game-index 7091 --games 1
  [goldfish] SLOW-GAME 235958ms  job=CEN__MBurn__Cyclone__05 gi=7095 wt=4 units=0  repro: --seed 9510096 --game-index 7095 --games 1
  [goldfish] SLOW-GAME 319999ms  job=CEN__MBurn__Cyclone__02 gi=7092 wt=4 units=0  repro: --seed 9510093 --game-index 7092 --games 1
  [goldfish] SLOW-GAME 610507ms  job=CEN__MBurn__Stompy__07 gi=7067 wt=-1 units=0  repro: --seed 9510068 --game-index 7067 --games 1
  [goldfish] SLOW-GAME 609950ms  job=CEN__MBurn__Stompy__08 gi=7068 wt=-1 units=0  repro: --seed 9510069 --game-index 7068 --games 1
  [goldfish] SLOW-GAME 164412ms  job=CNR__MBurn__Cyclone__01 gi=7091 wt=3 units=0  repro: --seed 9510092 --game-index 7091 --games 1
  [goldfish] SLOW-GAME 843612ms  job=CEN__MBurn__EE__09 gi=7039 wt=6 units=0  repro: --seed 9510040 --game-index 7039 --games 1
  [goldfish] SLOW-GAME 6114030ms  job=CEN__EE__Merfolk__09 gi=7019 wt=8 units=0  repro: --seed 9500020 --game-index 7019 --games 1
  [goldfish] SLOW-GAME 127628ms  job=CNR__MBurn__Cyclone__05 gi=7095 wt=4 units=0  repro: --seed 9510096 --game-index 7095 --games 1
  [goldfish] SLOW-GAME 534372ms  job=CEN__MBurn__Merfolk__09 gi=7089 wt=-1 units=0  repro: --seed 9510090 --game-index 7089 --games 1
  [goldfish] SLOW-GAME 518057ms  job=CEN__MBurn__Cyclone__00 gi=7090 wt=4 units=0  repro: --seed 9510091 --game-index 7090 --games 1
  [goldfish] SLOW-GAME 348322ms  job=CEN__MBurn__Cyclone__09 gi=7099 wt=3 units=0  repro: --seed 9510100 --game-index 7099 --games 1
  [goldfish] SLOW-GAME 295432ms  job=CNR__MBurn__Cyclone__02 gi=7092 wt=4 units=0  repro: --seed 9510093 --game-index 7092 --games 1
  [goldfish] SLOW-GAME 380070ms  job=CEN__MBurn__Cyclone__08 gi=7098 wt=3 units=0  repro: --seed 9510099 --game-index 7098 --games 1
  [goldfish] SLOW-GAME 645388ms  job=CEN__MBurn__Merfolk__07 gi=7087 wt=-1 units=0  repro: --seed 9510088 --game-index 7087 --games 1
  [goldfish] SLOW-GAME 912283ms  job=CEN__MBurn__Stompy__06 gi=7066 wt=6 units=0  repro: --seed 9510067 --game-index 7066 --games 1
  [goldfish] SLOW-GAME 799507ms  job=CEN__MBurn__Merfolk__00 gi=7080 wt=-1 units=0  repro: --seed 9510081 --game-index 7080 --games 1
  [goldfish] SLOW-GAME 326357ms  job=CNR__MBurn__Cyclone__03 gi=7093 wt=5 units=0  repro: --seed 9510094 --game-index 7093 --games 1
  [goldfish] SLOW-GAME 739912ms  job=CEN__MBurn__Merfolk__05 gi=7085 wt=-1 units=0  repro: --seed 9510086 --game-index 7085 --games 1
  [goldfish] SLOW-GAME 611703ms  job=CEN__MBurn__Cyclone__03 gi=7093 wt=5 units=0  repro: --seed 9510094 --game-index 7093 --games 1
  [goldfish] SLOW-GAME 254163ms  job=CNR__MBurn__Cyclone__08 gi=7098 wt=3 units=0  repro: --seed 9510099 --game-index 7098 --games 1
  [goldfish] SLOW-GAME 472869ms  job=CNR__MBurn__Cyclone__00 gi=7090 wt=4 units=0  repro: --seed 9510091 --game-index 7090 --games 1
  [goldfish] SLOW-GAME 276918ms  job=CNR__MBurn__Cyclone__09 gi=7099 wt=3 units=0  repro: --seed 9510100 --game-index 7099 --games 1
  [goldfish] SLOW-GAME 577130ms  job=CEN__MBurn__Cyclone__07 gi=7097 wt=4 units=0  repro: --seed 9510098 --game-index 7097 --games 1
  [goldfish] SLOW-GAME 596564ms  job=CEN__MBurn__Cyclone__06 gi=7096 wt=3 units=0  repro: --seed 9510097 --game-index 7096 --games 1
  [goldfish] SLOW-GAME 397629ms  job=CNR__MBurn__Cyclone__06 gi=7096 wt=3 units=0  repro: --seed 9510097 --game-index 7096 --games 1
  [goldfish] SLOW-GAME 374572ms  job=CNR__MBurn__Cyclone__07 gi=7097 wt=4 units=0  repro: --seed 9510098 --game-index 7097 --games 1
  [goldfish] SLOW-GAME 4802852ms  job=CNR__EE__Cyclone__04 gi=7024 wt=-1 units=0  repro: --seed 9500025 --game-index 7024 --games 1
  [goldfish] SLOW-GAME 918741ms  job=CEN__MBurn__Cyclone__04 gi=7094 wt=-1 units=0  repro: --seed 9510095 --game-index 7094 --games 1
  [goldfish] SLOW-GAME 775363ms  job=CNR__MBurn__Cyclone__04 gi=7094 wt=-1 units=0  repro: --seed 9510095 --game-index 7094 --games 1
  [goldfish] SLOW-GAME 4917808ms  job=CNR__EE__Cyclone__07 gi=7027 wt=11 units=0  repro: --seed 9500028 --game-index 7027 --games 1
  [goldfish] SLOW-GAME 4367073ms  job=CEN__Merfolk__EE__09 gi=7019 wt=-1 units=0  repro: --seed 9510020 --game-index 7019 --games 1

## Non-[duel] error-ish lines in batch.err (abort / FAILED / gaps / RSS / ctrlblock / unsupported)
  [batch] mem: total=48171MB budget=24085MB workers=24 -> tt_cap=4115338/table fsl_pool=7234MB fsl_cap=2000000 plan_cache=2400MB rss_cap=20.00G (MTG_MEM_BUDGET_MB / MTG_RSS_CAP_GB; each pool's own env var overrides)
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 0.17h CEN__Stompy__EE__04  [RUNNING] gi=7004  rss=4.2G fsl=0M/0M(of 7234M) plan=312M/1196M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 0.33h CEN__Stompy__EE__01  [RUNNING] gi=7001  rss=7.1G fsl=0M/0M(of 7234M) plan=1763M/2399M(of 2400M) t2=45.6MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 0.50h CEN__Stompy__EE__02  [RUNNING] gi=7002  rss=7.0G fsl=0M/0M(of 7234M) plan=670M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 0.67h CEN__Stompy__EE__05  [RUNNING] gi=7005  rss=8.9G fsl=0M/0M(of 7234M) plan=1553M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 0.83h CEN__Stompy__EE__09  [RUNNING] gi=7009  rss=8.9G fsl=0M/0M(of 7234M) plan=699M/2399M(of 2400M) t2=45.6MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.00h CEN__Stompy__EE__09  [RUNNING] gi=7009  rss=7.8G fsl=0M/0M(of 7234M) plan=325M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.14h CEN__Stompy__EE__09 gi=7009  rss=9.2G fsl=0M/0M(of 7234M) plan=1172M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.14h CEN__Stompy__EE__09 gi=7009  rss=9.2G fsl=0M/0M(of 7234M) plan=434M/2399M(of 2400M) t2=45.5MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.23h CEN__Cyclone__EE__08  [RUNNING] gi=7028  rss=10.6G fsl=0M/0M(of 7234M) plan=617M/2399M(of 2400M) t2=23.4MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.40h CEN__Cyclone__EE__08  [RUNNING] gi=7028  rss=11.0G fsl=0M/0M(of 7234M) plan=806M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.49h CEN__Cyclone__EE__08 gi=7028  rss=13.2G fsl=0M/0M(of 7234M) plan=2263M/2399M(of 2400M) t2=0.3MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.49h CEN__Cyclone__EE__08 gi=7028  rss=12.8G fsl=0M/0M(of 7234M) plan=926M/2399M(of 2400M) t2=23.8MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.49h CEN__Cyclone__EE__08 gi=7028  rss=11.4G fsl=0M/0M(of 7234M) plan=573M/2399M(of 2400M) t2=43.7MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.52h CNR__Cyclone__EE__08 gi=7028  rss=12.1G fsl=0M/0M(of 7234M) plan=908M/2399M(of 2400M) t2=0.1MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.52h CNR__Cyclone__EE__08 gi=7028  rss=11.8G fsl=0M/0M(of 7234M) plan=823M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.52h CNR__Cyclone__EE__08 gi=7028  rss=12.6G fsl=0M/0M(of 7234M) plan=1769M/2399M(of 2400M) t2=38.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.59h CEN__EE__Stompy__09  [RUNNING] gi=7009  rss=12.4G fsl=0M/0M(of 7234M) plan=1314M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 24/24 workers busy (100%)  slowest 1.73h CEN__EE__Stompy__09 gi=7009  rss=10.9G fsl=0M/0M(of 7234M) plan=703M/2399M(of 2400M) t2=0.6MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 5/24 workers busy (21%)  slowest 1.73h CEN__EE__Stompy__09 gi=7009  rss=9.2G fsl=0M/0M(of 7234M) plan=449M/2399M(of 2400M) t2=0.2MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 1/24 workers busy (4%)  slowest 1.73h CEN__EE__Stompy__09 gi=7009  rss=7.7G fsl=0M/0M(of 7234M) plan=1M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt
  [batch] heartbeat: 0/24 workers busy (0%)  slowest 1.73h CEN__EE__Stompy__09 gi=7009  rss=7.5G fsl=0M/0M(of 7234M) plan=0M/2399M(of 2400M) t2=0.0MB/768.0MB  -> logs/batch/heartbeat.txt

## unsupported: notes in logs/ and trace/ (count, note)
  jobs with an unsupported note: none

## CNR arm: MTG_DUEL_CYCLE_NEEDS_REPLACER on (both sides) vs default, same deal (Cyclone-side view)
| opponent | seat of Cyclone | pairs | Cyclone wins def | Cyclone wins CNR | flips to Cyclone / to opp | identical | CPU CNR/def |
|---|---|---|---|---|---|---|---|
| EE | A | 10 | 3 | 3 | 0 / 0 | 10 | 0.969x |
| EE | B | 10 | 3 | 3 | 0 / 0 | 8 | 1.030x |
| Stompy | A | 10 | 0 | 1 | 1 / 0 | 8 | 0.895x |
| Stompy | B | 10 | 0 | 0 | 0 / 0 | 9 | 0.771x |
| Merfolk | A | 10 | 2 | 2 | 0 / 0 | 9 | 0.899x |
| Merfolk | B | 10 | 2 | 2 | 0 / 0 | 9 | 0.880x |
| MBurn | A | 10 | 1 | 1 | 0 / 0 | 8 | 0.944x |
| MBurn | B | 10 | 1 | 1 | 0 / 0 | 10 | 0.768x |

All: 80 pairs, Cyclone wins 12 default vs 13 CNR, flips 1/0, identical 71
  flip to Cyclone: CEN__Cyclone__Stompy__07  default winner=B r4  CNR winner=A r11  (first differing round: diff the traces)
