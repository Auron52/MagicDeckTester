# EDF empty-pass mirror: fresh 1540000 paired screen

2026-12-15. **Exploratory EDF-only comparison, not an adoption population.** One pooled Release batch ran 300 jobs / 3,000 games: 1,000 unused seeds per arm (1540000–1540999), 32 workers, 30 GiB RSS cap. All jobs used EDF's shipped play profile and `max_turns=8`. The arms were original, A with `MTG_EDF_EMPTY_M2_MIRROR=0`, and A with it set to 1. Shared flags were `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_FD_ORACLE=1`, `MTG_DUMP_UNITS=1` and `MTG_MANA_SOLVER_PLAY_STATS=1`. The source was isolated private commit `0b8259f810d651790dadc1ec8c05a5baab4839bc` (source tree `11553d2f4f1c09c445d5637aed82efc909ada9bf`; Release binary SHA-256 `1e61656971d510ee1ded17c417d87e86aeae57243bcb4ff1a8290b13e91619d3`). The pinned composite candidate and shared defaults did not change.

The engine exited 0. The independent checker matched all 300 printed job rows and every per-game win, digest, unit and CPU record; it verified 1,000 identical seed indices per arm. One forecast-divergence seed, 1540199, occurs in **all three arms**; none is mirror-only.

| Arm vs original | Earlier | Later/lost | Net summed turns per 1,000 seeds | In-game thread CPU |
| --- | ---: | ---: | ---: | ---: |
| A, mirror off | 4 | 2 | **−2** | 2,447.54 s |
| A, mirror on | 4 | 2 | **−2** | 2,442.41 s |

Original-arm CPU is 1,829.59 s. Mirror on versus off changes **zero win turns**, 40 digests and 39 search-unit rows; its within-run CPU ratio is 0.99791. A single 0.21% difference is below a reliable cost conclusion without repeats. The mirror preserves this sample's quality while changing search paths, so it still needs broader checking before integration.

The two A-later seeds were replayed in one pinned depth-8/budget-0 six-job batch with all three arms. Every replay exited 0 and emitted no forecast divergence:

| Seed | Original play → A play | Original d8 | A-off d8 | A-on d8 |
| --- | --- | ---: | ---: | ---: |
| 1540088 | T5 → T6 | T5 | T5 | T5 |
| 1540528 | T7 → T8 | T7 | T7 | T7 |

Both A-on games recover by the original play turn. At 1540088 A-on's d8 digest differs from A-off/original despite the tied win turn; 1540528 has the same digest in all three arms. These are the only A-later games in this complete EDF screen.

`manifest.json`, `meta.json`, `result.json`, `batch.out`, compressed engine stderr, and `wins.tar.gz` preserve the full play batch; `d8/` preserves its exact recovery batch. The two runner/checker scripts and `SHA256SUMS` make the archive reproducible and auditable. The earlier [exact-seed mechanism probe](../edf1534977-empty-m2-mirror-complete/report.md) remains the one observed win-turn repair (A T4 → T3 at depth 8). No current population demonstrates a pooled quality gain from the mirror.
