# EDF empty-pass mirror: six published held-out blocks

2026-12-15. **Exploratory EDF-only replay, not a new 69-deck population or an adoption candidate.** The isolated single-main mirror source at private commit `0b8259f810d651790dadc1ec8c05a5baab4839bc` (source tree `11553d2f4f1c09c445d5637aed82efc909ada9bf`; Release binary SHA-256 `1e61656971d510ee1ded17c417d87e86aeae57243bcb4ff1a8290b13e91619d3`) replayed all 6,000 EDF seeds from the six published full-population blocks. One 32-worker pooled batch ran 600 jobs with the original trial/A per-job flags plus `MTG_EDF_EMPTY_M2_MIRROR=1`. Shared flags were `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_FD_ORACLE=1`, `MTG_DUMP_UNITS=1` and `MTG_MANA_SOLVER_PLAY_STATS=1`. The original and A rows came from each block's archived `all-games.json.gz` with recorded SHA-256 hashes. The main prototype source, shared defaults, profiles, ground truth and reference games were unchanged.

The engine exited 0. The independent checker reconciled all 600 printed jobs, 6,000 raw win/digest/unit rows, 6,000 per-game CPU records, and forecast-divergence lines. Its `result.json` records the SHA-256 of every raw job file and each published source archive.

| Published EDF seed block | Mirror earlier vs original | Later/lost vs original | Net summed turns vs original | Mirror win-turn gain vs published A |
| --- | ---: | ---: | ---: | --- |
| 1524000–1524999 | 9 | 1 | −8 | none |
| 1525000–1525999 | 4 | 0 | −4 | none |
| 1526000–1526999 | 3 | 1 | −2 | 1526339 |
| 1532000–1532999 | 2 | 0 | −2 | none |
| 1533000–1533999 | 3 | 2 | −1 | none |
| 1534000–1534999 | 7 | 1 | −6 | 1534977 |
| **Pooled** | **28** | **5** | **−23** | **2 gains, 0 losses** |

The mirror repairs the known EDF 1534977 turn-4 A play to turn 3 and gains one turn at 1526339. It introduces no A-relative later game across these 6,000 replayed seeds. Seed 1534463 emits a forecast divergence in all three arms; there is no mirror-only divergence. The mirror changes some digests and search-unit counts without changing win turns. This replay runs only EDF, so it does not address the candidate's Dragonstorm, Goblins and Jumbo deficits. The fresh [1,000-seed three-arm EDF screen](../edf-mirror-fresh1540000-complete/report.md) found no mirror-on/off win-turn change and no reliable CPU saving from one run.

The five mirror-on later games versus original were replayed at exact depth 8 and budget 0 with the published A flags, mirror on, and the play profile ignored. The five-job engine exited 0 with no forecast divergence. All five win by the original play turn. The recovery result is recorded in `d8/meta.json` and independently checked against the published original play turns and archived raw files by `verify-archive.py`.

| Seed | Original play | Mirror play | Mirror depth 8/budget 0 |
| ---: | ---: | ---: | ---: |
| 1524845 | T3 | T4 | T3 |
| 1526635 | T3 | T4 | T3 |
| 1533865 | T8 | lost | T7 |
| 1533883 | T4 | T5 | T4 |
| 1534798 | T4 | T5 | T4 |

`manifest.json`, `meta.json`, `result.json`, the batch streams and `wins.tar.gz` preserve the full 6,000-game play replay. `d8/` preserves the five exact recoveries. The two runner/checker scripts, archive verifier and `SHA256SUMS` provide the reproducibility and integrity trail. The archive verifier passed all 6,000 play rows, five depth-8 rows, printed job totals, per-game CPU and forecast lines against the raw tar and published baselines. This is comparison evidence on the isolated source branch; the composite candidate remains **HOLD** under the literal per-deck gate and the unresolved older Alchemist depth-8 verdict.
