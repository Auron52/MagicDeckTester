# Colossus Hammer: current-source validation of the reviewed order

The USER approved the full cast-and-equip order on 2026-10-18, recorded in
`docs/design/colossus-hammer-cast-order.md`. It ships through
`MTG_COLOSSUS_ORDER`, default ON. The current `--cast-order-report` shows
15 distinct nonland ranks: the 14 castable names each have their own
position, and Path to Exile has a unique final rank but is never cast in
this goldfish deck. The equip abilities retain their reviewed trailing
order. The original draft A/B's slower searched games all recovered under
the required higher-budget or depth-8 check.

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. The
arms differ only in `MTG_COLOSSUS_ORDER`; both retain every other current
default. Standard has 1,000 pairs from seed 9820001. 2HG has 500 pairs
from seed 9830001, 30 starting life and two opponent heads. Each pair
shares its seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 62 | 0 | 323 | 0.97053 | 0.98436 |
| 2HG | 500 | 30 | 0 | 207 | 0.87164 | 0.92157 |

Every gain is one turn. No slower game needs depth-8 recovery. The paired
manifest, logs and per-game `.wins` files are in
`build/scratch/colossus-order-current/`.

**Verdict:** the complete USER-reviewed order remains enabled and is
validated on the current guarded source. No amendment is proposed.
