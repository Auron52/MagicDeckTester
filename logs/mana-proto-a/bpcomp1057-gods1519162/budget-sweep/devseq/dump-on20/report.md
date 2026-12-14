# Gods 1519162 composite after-apply dump, candidate on at 20 ms

The one-game original-arm replay used the candidate binary
`7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`
and source tree `52a5f8bed028212baecd3a60f60c2d49c474fca4`.
It enabled print-only `MTG_DEV_SEQ_DUMP=1000`, `MTG_DEV_SEQ_STATS=1`,
`MTG_P16_TRACE=1` and `MTG_P17_LEDGER=1`, alongside the candidate composite
lever and the existing unit/forecast diagnostics. The engine exited 0.
The win is still turn 8 with digest `52fbf903f45d52f8` and 79,930 units,
matching the earlier candidate-on 20 ms replay. No forecast divergence.

The 41 `[dev-seq-dump]` lines are all after-apply composite candidates:

| Turn / depth | Class 1 | Class 2 | Class 4 | Class 5 | Total |
|---|---:|---:|---:|---:|---:|
| T5 / d1 | 15 | 8 | 8 | 3 | 34 |
| T7 / d1 | 3 | 4 | 0 | 0 | 7 |

There are **no T3 H4 dump lines**. The dump site only runs after a compound
candidate is applied in the breakpoint wave and deduplicated. Thus it cannot
identify which work adds 12,761 units to the T3 H4 pass. The P17 ledger in
the parent report remains the precise cost attribution: breakpoint wave
+5,452, enumeration +3,493, main-phase search +3,770, breakpoint node +46.
The absence of a T3 dump line is not proof that composite coverage has no
indirect effect on that pass. No candidate was pruned or source changed.

`manifest.json`, `meta.json`, `batch.out`, `batch.err`, and `wins/` are the
exact replay receipts.
