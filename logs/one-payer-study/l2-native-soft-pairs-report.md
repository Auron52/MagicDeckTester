# Bounded two-land native payment census (2026-12-23)

`MTG_MANA_L2_NATIVE_SOFT_PAIRS=1` is a default-off addition to the sampled, count-only soft observer. It runs only where the line opens an information breakpoint and at least six owned, untapped mana sources are present. From the first four ordinary lands spent by the baseline native payment, it tries at most six two-land exclusions. A pair counts as better only if its complete native payment improves the lexicographic planned-cast, visible-hand, deck-frequency score over the **best** baseline or single-land option on that sampled call. The independent oracle supplies no candidate. This is an upper bound: the unseen pre-breakpoint segment is not yet given an exact hard witness.

| Same-binary Release pair, soft census on in both arms | Pair sites | Pair trials / paid | Better pairs / sites with one | CPU ms pair-off → pair-on | Play files and work units |
|---|---:|---:|---:|---:|---|
| Ten-game pilot | 203 | 392 / 277 | 0 / 0 | 10,902 → 10,871 | all 10 equal; 306,563 units each |
| 720-game six-deck corpus | 5,143 | 11,541 / 8,475 | 6 / 4 | 2,917,099 → 2,998,168 (+2.8%) | all 720 equal; 21,652,282 units each |

The six gains are repeated search visits, not distinct games or demonstrated play improvements. The pair-on and pair-off aggregate hand/deck/planned counts differ slightly because sampling is per worker and scheduling differs; each pair's comparison is against the best single option **within its own sampled call**. This candidate width appears too sparse to enable broadly. The next diagnostic checks the rare improvements against a conservative full-line witness and records their seeds and payment context. No live selector uses these pairs.

Raw receipts: `build/scratch/one-payer-study/l2-native-pairs-{ten,720}-{off,on}/`.
