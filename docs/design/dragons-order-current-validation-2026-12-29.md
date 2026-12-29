# Dragons: current-source cast-order validation (2026-12-29)

The default-ON `MTG_DRAGONS_ORDER` implements the complete order the USER
approved on 2026-12-29: land, rocks, Tempest, reducers, Lathliss, Scourge,
the remaining Dragons, Greaves, Bolt. The current mainboard has 14
distinct nonland ranks. This check compares the implemented order with
`MTG_DRAGONS_ORDER=0` on the guarded PHANTOM source
(`1d37e0e50`, `build/scratch/phantom/mtg.ph4`). Each arm used the same
seed, profile, depth 6 and 20 ms budget for each game. The binary ran
with 32 workers, and the two arms ran sequentially.

| Mode | Pairs | Generic average | Reviewed average | Earlier | Later | Search units, reviewed / generic | CPU, reviewed / generic |
|---|---:|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 5.464 | 5.427 | 37 | 0 | 0.9762 | 0.9985 |
| 2HG, 30 life | 500 | 5.852 | 5.822 | 15 | 0 | 0.9592 | 0.9755 |

Every moved game was one turn earlier. Both arms completed all 1,500
games with status 0; no slower case requires a replay. Manifests,
per-game outcomes, engine logs and batch summaries are under
`build/scratch/dragons-order-current/`. The implemented order passes this
current-source performance validation, is fully USER reviewed, and remains
default ON.
