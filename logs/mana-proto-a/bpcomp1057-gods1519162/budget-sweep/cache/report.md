# Gods 1519162 cache-toggle diagnostic on the composite candidate

Six original-arm one-game jobs used frozen candidate bpc1
`7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`
at the shipped 20 ms play budget. Each cache setting has a matched
`MTG_BP_DEV_SEQ_ALL=0/1` pair. The only changes from the published Gods
control are `MTG_GAME_LINE_CACHE` and/or `MTG_INWIN_CACHE`, with print-only
P16/P17, unit, dev-seq and forecast diagnostics. All six engines exited 0;
each has a CLI banner, win/unit receipt and no forecast divergence.

| Cache setting | Composite | Win | Units | T3 H4 units | T3 committed depth |
|---|---|---:|---:|---:|---:|
| Both default on | Off | T7 | 57,019 | 3,281 | 4 |
| Both default on | On | T8 | 79,930 | 16,042 | 3 |
| Game line off | Off | T7 | 51,080 | 3,678 | 5 |
| Game line off | On | T7 | 73,342 | 12,243 | 4 |
| In-window off | Off | T7 | 58,009 | 4,165 | 4 |
| In-window off | On | T8 | 80,611 | 16,042 | 3 |
| Both off | Off | T7 | 66,142 | 16,042 | 4 |
| Both off | On | T7 | 76,585 | 16,042 | 4 |

The first two rows are the prior matched controls, not new jobs; their
receipts are in the parent budget sweep. Disabling the game line cache
restores the candidate's T7 outcome and commits depth 4 in this seed.
Disabling the in-window cache alone does not. With both off, H4 costs the
same 16,042 units in both modes and both still win T7. Thus the candidate's
play outcome depends on cache-driven finite-budget scheduling, but these
toggles do not prove a cache bug or a safe fix. The cache modes change how
much other work fits inside the 20 ms virtual budget; no cache default was
changed. The composite candidate remains unsuitable to cherry-pick.

`run.py` pins the source/binary and creates the six manifests. Each setting's
`off/` and `on/` subdirectory holds exact metadata, batch streams and
per-game receipts.
