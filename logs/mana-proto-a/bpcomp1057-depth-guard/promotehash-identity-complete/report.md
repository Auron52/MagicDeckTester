# Pending-composite hash variant: EDF identity screen (2026-12-15)

Isolated source branch `wip/mana-proto-a-promotehash-20261215` commit `b399ad4c3`, source tree `e4b0dd5d8126f931e8b0e9195e11cf4d8c439504`, Release binary SHA-256 `df02cab21f3b757df3362e213fd2cbecc04f73bd71aefd33b5015424529a50b9`. The measured candidate remains source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`, binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`.

`run-identity.py` replayed the candidate's archived EDF composite fixture manifests without changing jobs: seven play jobs and six depth-8/unlimited jobs, one worker, `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_FD_ORACLE=1`, `MTG_DUMP_UNITS=1`, 4 GiB RSS cap. All 13 variant win turns, digests and deterministic units exactly match the candidate's published per-job results. The play and depth-8 forecast-divergence lines also match exactly (one original-only line in each mode). Both runs exit 0. The archived manifests, per-game rows, engine streams and checker metadata are retained here with SHA-256 receipt.

This is a focused semantic-identity check of the indexed promotion path, not an all-deck quality sample or a matched CPU result. The variant is **not** adopted into the main prototype branch. The two original-binary Alchemist 1523401 depth-8 replays continue independently.
