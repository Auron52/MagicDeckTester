# Spirits: current-source validation of the reviewed cast order

The USER approved the complete Spirits order on 2026-11-14, requesting
distinct positions for its six- and seven-mana cards. The fourteen
current nonland main-deck names each have a unique rank in
`--cast-order-report`. The reviewed order in `SpiritsProvider` ships
default ON through `MTG_SPIRITS_CAST_ORDER`. Its original review and
adoption record is in `docs/design/analysis-Spirits.md` under
"USER rulings 2026-11-14".

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. The
arms differ only in `MTG_SPIRITS_CAST_ORDER`; all other current defaults
are the same. Standard has 1,000 pairs from seed 9800001. 2HG has 500
pairs from seed 9810001, 30 starting life and two opponent heads. Each
pair shares seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 2 | 0 | 440 | 0.99436 | 0.99674 |
| 2HG | 500 | 2 | 0 | 261 | 1.00240 | 0.99622 |

Every faster game gains one turn. There is no slower game to replay at
depth 8. The manifest, summary and per-game `.wins` files are in
`build/scratch/spirits-order-current/`.

**Verdict:** the complete USER-reviewed cast order remains enabled and
passes current-source validation. No amendment is proposed.
