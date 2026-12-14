# Cyclone 1523884 play-budget sensitivity

Frozen i137 Release binary `9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`,
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`. The ten matched
one-game jobs use the fresh1059 old/A manifests for seed 1523884, changing
only job identity, games=1, seed/game index and explicit budget. The profile
keeps depth 6. Both two-slot batches exited 0; all ten CLI banners and all
ten `.wins`/`.units` pairs are present. The 20 ms wins, digests and units
match fresh1059 exactly. No run emitted `[fd-diverge]`.

| Budget | Original win | A win | Original units | A units |
|---:|---:|---:|---:|---:|
| 20 ms | T5 | T6 | 116,522 | 146,592 |
| 40 ms | T5 | T6 | 175,925 | 224,040 |
| 80 ms | T5 | T6 | 319,919 | 333,992 |
| 160 ms | T5 | T6 | 578,216 | 619,406 |
| 320 ms | T5 | T5 | 730,964 | 879,016 |

The original play digest stays `b8f729e7b52785a7` across all budgets. A's
20/40 ms digest is `81f75dace3b8a877`, its 80/160 ms digest is
`79a870cbf80664a9`, and its T5 line at 320 ms has a distinct digest
`0664d07505a0fa3c`. Thus the A loss is budget sensitive, as the independent
depth-8/unlimited recovery already showed, but a 40 or 80 ms setting does
not repair this game. At 320 ms A spends about six times its own 20 ms
charged units. This focused seed does not justify a global budget change;
the strict pooled Cyclone deficit remains +1 at shipped settings.

`lo/` and `hi/` contain the exact manifests, metadata, batch streams and
per-game win/unit receipts. `run-lo.py` and `run-hi.py` reproduce the jobs.
