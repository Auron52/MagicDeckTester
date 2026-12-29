# Dragons: current-source cast-order validation (2026-12-29)

The complete default-ON `MTG_DRAGONS_ORDER` is USER-approved in
`docs/design/cast-order-review-2026-10-14.md` (Q92-Q95). The current
14-card mainboard has 14 distinct order ranks. This check compares that
reviewed order with `MTG_DRAGONS_ORDER=0` on the guarded PHANTOM source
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
`build/scratch/dragons-order-current/`. The reviewed order passes this
current-source validation and remains default ON.
