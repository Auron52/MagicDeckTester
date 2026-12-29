# Kitty Equipment: current-list cast-order validation (2026-12-29)

The USER-approved `MTG_KE_ORDER` remains default ON. The current
`decks/Kitty Equipment/Kitty Equipment.cod` list uses the shared
`EquipmentProvider` order: land first; mana and draw enablers; hosts;
Equipment by mana value then name; Dwalin after Equipment; equip
activations last. Removal is not cast autonomously in this goldfish.
The October USER review (Q104-Q108) approved this order and the
within-cost deterministic name tie-break.

This check compares `MTG_KE_ORDER=0` and `=1` on the guarded PHANTOM
source (`1d37e0e50`, `build/scratch/phantom/mtg.ph4`). Each arm used
identical seeds and the current profile, depth 6, 14 ms budget. The
binary used 32 workers; the two arms ran sequentially.

| Mode | Pairs | Generic average | Reviewed average | Earlier | Later | Search units, reviewed / generic | CPU, reviewed / generic |
|---|---:|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 3.684 | 3.678 | 6 | 0 | 0.9867 | 1.0310 |
| 2HG, 30 life | 500 | 4.030 | 4.024 | 3 | 0 | 0.9846 | 1.0135 |

Each moved game won one turn earlier. Both arms finished all 1,500
games with status 0. The small CPU differences are not a speed claim;
the deterministic search work fell slightly. No slower game requires
replay. Manifests, per-game outcomes, and batch logs are under
`build/scratch/kitty-order-current/`. The current list's reviewed order
passes validation and stays default ON. This check does not validate
the older v1/v2 Kitty lists.
