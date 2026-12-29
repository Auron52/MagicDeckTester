# Stuffy Doll: current-source validation of the reviewed cast order

The USER requested a full, tie-free Stuffy Doll order on 2026-11-18,
with Loran's Escape before the main-2 sweepers and Mind Stone's
sacrifice draw at the end of main 1. Its twelve current nonland
main-deck names have unique ranks in `--cast-order-report`. The order
ships default ON through `MTG_STUFFY_CAST_ORDER`, conditional on the
default-ON `MTG_STUFFY_MAIN_SPLIT`. The original order and split are
recorded in `docs/design/damage-reflection-pipeline.md`, step 11.

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. Both
arms pin `MTG_STUFFY_MAIN_SPLIT=true` and differ only in
`MTG_STUFFY_CAST_ORDER`. Standard has 1,000 pairs from seed 9900001.
2HG has 500 pairs from seed 9910001, 30 starting life and two opponent
heads. Each pair shares seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 2 | 0 | 249 | 0.95697 | 0.98863 |
| 2HG | 500 | 0 | 0 | 140 | 0.95044 | 0.95393 |

Both faster standard games gain one turn. There is no slower game to
replay at depth 8. The manifest, summary and per-game `.wins` files are
in `build/scratch/stuffy-order-current/`.

**Verdict:** the complete USER-reviewed cast order remains enabled and
passes current-source validation with the reviewed main split. No
amendment is proposed.
