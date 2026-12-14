# Comparison-only Jumbo 40 ms play budget

The guard-on composite candidate ran the exact matched 5,000 seeds per arm from the published
Jumbo 20 ms population, with only each job's budget changed to 40 ms. The depth remained
the deck's play depth 6. The binary, source tree and both shared comparison flags were pinned.
All 10,000 games completed: 1000 play banners, 0 forecast divergences.

Original mean 4.0514; A mean 4.0514; paired delta +0.0000.
0 A earlier, 0 A later, 5000 same-turn; 0 recovered, 0 lost.
A/original CPU 1.2150; units 1.0641.
Against candidate 20 ms: old changed {'wt': 10, 'digest': 30, 'units': 914}; A changed {'wt': 12, 'digest': 33, 'units': 1001}.

This is a comparison-only deck budget experiment. No shipped profile, source default, ground truth
or adoption state changed. It does not waive the existing 20 ms per-deck quality failure.

## Paired turn changes

| Seed | Original | A | Delta | At 20 ms original/A |
|---:|---:|---:|---:|---:|
