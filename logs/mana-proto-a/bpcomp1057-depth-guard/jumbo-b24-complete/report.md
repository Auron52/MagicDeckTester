# Comparison-only Jumbo 24 ms play budget

The guard-on composite candidate ran the exact matched 5,000 seeds per arm from the published
Jumbo 20 ms population, with only each job's budget changed to 24 ms. The depth remained
the deck's play depth 6. The binary, source tree and both shared comparison flags were pinned.
All 10,000 games completed: 1000 play banners, 0 forecast divergences.

Original mean 4.0528; A mean 4.0528; paired delta +0.0000.
0 A earlier, 0 A later, 5000 same-turn; 0 recovered, 0 lost.
A/original CPU 1.2429; units 1.0709.
Against candidate 20 ms: old changed {'wt': 3, 'digest': 8, 'units': 734}; A changed {'wt': 5, 'digest': 10, 'units': 796}.

The five win-turn changes caused by the budget increase are:

| Seed | Original 20→24 ms | A 20→24 ms | Effect |
|---:|---:|---:|---|
| 1519021 | 4→4 | 5→4 | A catches up |
| 1520125 | 3→3 | 4→3 | A catches up |
| 1520531 | 4→3 | 4→3 | Both improve |
| 1522758 | 8→7 | 8→7 | Both improve |
| 1522949 | 4→5 | 4→5 | Both worsen |

The shared turn-5 regression at 1522949 is a budget-induced absolute quality
cost even though it does not change the A-versus-original paired result.
Across all 5,000 seeds, the mean improves from 4.0530 to 4.0528 for the
original and from 4.0534 to 4.0528 for A.

This is a comparison-only deck budget experiment. No shipped profile, source default, ground truth
or adoption state changed. It does not waive the existing 20 ms per-deck quality failure.

## Paired turn changes

None.
