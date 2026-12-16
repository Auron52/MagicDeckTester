# Exact recovery of all nine fresh A-later games

2026-12-16. The [fresh 69-deck population](../bp-wave-balanced-positive-fresh1542000-complete/report.md)
has nine A-later games. Each was replayed on the **same** suite-trained
PGO+LTO binary SHA-256
`ebc9fe9587c6d6acd8831b7d6ef89b28e7ba209dc5ccf5e9051ce4ed59f79a0d`
and private source `adeeac97f` (tree
`b686d64021ee8da4d445dd80f13f443af61205f5`), at exact depth 8,
unlimited budget, ignoring the shipped play profile's search cap. All
fresh-run flags remained pinned. Two workers limited simultaneous
unlimited-depth games within the 30 GiB process cap. The engine completed
all nine jobs from 23:31:20 to 23:42:48 UTC with no forecast divergence.

| Deck | Seed | Original play | A play | A depth 8/unlimited |
|---|---:|---:|---:|---:|
| Accomplished Alchemist | 1542056 | T5 | T6 | **T5** |
| Accomplished Alchemist | 1542070 | T6 | T7 | **T5** |
| Accomplished Alchemist | 1542268 | T5 | T6 | **T5** |
| Accomplished Alchemist | 1542291 | T7 | T8 | **T7** |
| Accomplished Alchemist | 1542699 | T5 | T6 | **T5** |
| Accomplished Alchemist | 1542778 | T5 | T6 | **T5** |
| Eldrazi Displacer Flicker | 1542828 | T4 | T5 | **T4** |
| Storage Lands | 1542271 | T6 | T7 | **T6** |
| Storage Lands | 1542473 | T6 | T7 | **T6** |

Eight replay win turns equal the original; Alchemist 1542070 improves
from original T6 to A T5. Thus **all nine meet the unlimited-depth
recovery rule**. The nine finite-budget A-later outcomes still count
against shipped-setting quality, including Storage Lands net +2.
The [reserve-off ablation](../bp-wave-balanced-positive-storage-ablation-complete/report.md)
proves the guard causes both Storage Lands regressions. This is a
finite-budget scheduling problem, not an unlimited-depth completeness
failure in these nine cases.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here to verify the
fresh manifest link, all exact job flags and raw win/unit rows. Adoption
remains **HOLD**.
