# Fluctuator: current-source validation of the reviewed cast order

The USER approved the complete Fluctuator order on 2026-10-14,
explicitly placing cycling last. The current `--cast-order-report` shows
all six nonland main-deck names in distinct positions. A second
Fluctuator moves later when a copy is already on the battlefield or
earlier in the cast set; cycling remains structurally last. The order
ships default ON through `MTG_FLUCT_ORDER`. The original review and
large adoption check are in
`docs/design/fluctuator-cast-order-2026-10-14.md`.

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. The
arms differ only in `MTG_FLUCT_ORDER`; its funded-set amendment and all
other current defaults are the same. Standard has 1,000 pairs from seed
9920001. 2HG has 500 pairs from seed 9930001, 30 starting life and two
opponent heads. Each pair shares seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 0 | 0 | 67 | 1.00037 | 0.99426 |
| 2HG | 500 | 0 | 0 | 37 | 1.00016 | 1.01371 |

There is no slower game to replay at depth 8. The manifest, summary and
per-game `.wins` files are in
`build/scratch/fluctuator-order-current/`.

**Verdict:** the complete USER-reviewed cast order remains enabled and
passes current-source validation. No amendment is proposed.
