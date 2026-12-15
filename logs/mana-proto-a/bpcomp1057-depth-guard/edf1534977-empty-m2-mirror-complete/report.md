# EDF 1534977: isolated single-main empty-pass mirror

2026-12-15. Experimental source commit `1f5a40e80ff47e36d94c5fac339b310cc9e28e4e` on private branch `wip/mana-proto-a-edf-m2-mirror-20261215` (source tree `34dc438acab5e53a3cc4a609c60ffbb8b06b71da`, Release binary SHA-256 `908c5d54c882e1b4101cbb3abaac60c9d9545a5ca4baac2d0e926d78145b9cf8`). `source.patch` is the complete 12-line change. It is guarded by `MTG_EDF_EMPTY_M2_MIRROR`, default OFF, and is absent from the pinned composite candidate. It makes the single-main `FSLineTail` apply the same EDF automatic go-off that real play applies in its empty post-combat pass, then records an empty second-main phase if it fires. It does not enumerate another main.

All four runs used the original and A exact depth-8/budget-0 manifests for seed/game index 1534977, shared `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_FD_ORACLE=1`, `MTG_DUMP_UNITS=1`, `MTG_MANA_SOLVER_PLAY_STATS=1`, plus print-only `MTG_FD_TRACE=1` and `MTG_P16_TRACE=1`. Every engine exited 0 with no `[fd-diverge]`. The two flag-OFF runs exactly reproduce the pinned candidate controls.

| Arm | Mirror | Real win turn | Digest | Search units | Search's first verified win |
| --- | --- | ---: | --- | ---: | ---: |
| Original | OFF | 3 | `69b7d8d4406565e5` | 2,232 | T4 at pass 4 |
| A | OFF | 4 | `8a3ac248fdf21b83` | 4,751 | T4 at pass 4 |
| A | ON | **3** | `69b7d8d4406565e5` | **145** | **T3 at pass 3** |
| Original | ON | 3 | `69b7d8d4406565e5` | 131 | T3 at pass 3 |

The A-on committed line plays the original Adarkar Wastes → Cloud → Emiel turn 2 and Kitchen → Wild Growth → blink x1 turn 3, followed by the empty post-combat go-off. Its realized digest equals the original control. The reduced search units are a one-seed effect of finding the earlier verified win; they are not a pooled CPU estimate. The flag remains an isolated experiment until broader EDF quality and cost checks are run. The current composite candidate's recovery failure and adoption hold remain unchanged.

`meta.json` contains the source/binary pins, flags, rows, pass traces and forecast counts. Each run's raw manifest, stderr/stdout and win/unit rows is preserved. `SHA256SUMS` covers all files except itself.
