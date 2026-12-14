# Play-budget sensitivity of the two worse pooled decks

2026-12-14. Frozen i137 Release binary, SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`,
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`. Four known later-A
seeds were replayed in both original and A arms, with their original manifest
flags, one game per job, and explicit 20/40/80 ms play budgets. The depths
remain the deck settings: JumboCactuar depth 6, NivMizzetCombo depth 5.
`batch.out` ends with `=== BATCH done (24 jobs, 24 games) ===`, the engine exited
0, and all 24 `.wins` and `.units` pairs are present. Every 20 ms result,
play digest and unit count matches its published fresh-population receipt.
No `[fd-diverge]` occurred.

| Deck and seed | 20 ms original/A | 40 ms original/A | 80 ms original/A |
|---|---:|---:|---:|
| JumboCactuar 1519021 | 4 / 5 | 4 / 4 | 4 / 4 |
| JumboCactuar 1520125 | 3 / 4 | 3 / 3 | 3 / 3 |
| NivMizzetCombo 1521226 | 6 / 7 | 7 / 6 | 6 / 6 |
| NivMizzetCombo 1521310 | 4 / 5 | 4 / 4 | 4 / 4 |

At 40 ms, all four A games reach the earlier turn seen in the original 20 ms
arm. Both Jumbo seeds and Niv 1521310 also match the original arm's exact
play digest at 40 ms. Niv 1521226 is nonmonotone in the original arm: T6 at
20 ms, T7 at 40 ms, T6 at 80 ms. At 80 ms both arms win T6 with the same
digest. The 40 ms Niv arms differ in both turn and digest.

This is diagnostic evidence that the four A losses are sensitive to finite
search budget. It does not authorize a play-budget default change: the 40 ms
Niv original-arm loss is itself a quality regression, and the larger budgets
spend more work. The strict pooled per-deck bar remains unmet at the shipped
20 ms settings. Preserve useful A search lines when changing their scheduling
or cost; remeasure on held-out seeds afterward.
