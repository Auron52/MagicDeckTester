# Paired play traces for the later Dragonstorm and Jumbo losses

2026-12-15. Four single-game jobs replayed the remaining full-population deficit examples at their exact shipped play settings: Dragonstorm 1534904 from the sixth block and Jumbo Cactuar 1533316 from the fifth. The pinned composite candidate Release binary is `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4` (source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`). Both arms used their archived per-job flags, with shared `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_DUMP_UNITS=1` and `MTG_FD_ORACLE=1`.

The engine exited 0. All four win turns, digests and search-unit rows match their published 69-deck population exactly. The trace results agree with the raw game rows; opening hands are equal within each pair. There is no forecast divergence. The archive verifier independently recomputes the first action differences from the raw traces.

| Deck / seed | Original play | A play | First action difference |
| --- | --- | --- | --- |
| Dragonstorm 1534904 | T7 | loss | Turn 2 first main: original plays Unclaimed Territory; A plays Mountain, then Rite of Flame and Ruby Medallion. |
| Jumbo Cactuar 1533316 | T4 | T5 | Turn 1 first main: original plays Forest and Utopia Sprawl; A plays Forest only. |

These are the earliest realized play differences, not a diagnosis of why the finite-budget search chose them. Both A games have previously archived exact depth-8/budget-0 recoveries. The traces identify the search decisions to inspect next; they do not support changing a deck profile or weakening the adoption gate.

The manifest, metadata, batch streams, raw win/unit files and four complete game traces are archived with `SHA256SUMS`. `run-failing-play-traces-next.py` reproduces the batch and `verify-archive.py` checks the published rows and trace comparisons. The composite candidate and shared defaults remain unchanged.
