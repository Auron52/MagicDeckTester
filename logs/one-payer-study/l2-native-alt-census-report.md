# Complete native-payment alternative census (2026-12-23)

`MTG_MANA_L2_NATIVE_ALT_CENSUS=1` is default-off, observational work in the shared payment entry. On an exact named line with a later cast, it pays the current bill on an isolated copied board, then asks the existing ordered-line witness whether the remaining casts still pay. Only when that witness fails does it retry the current bill with each of up to four spent ordinary lands temporarily held out. It counts a repair only when that replay pays and the same ordered-line witness succeeds. These are native payer options; the independent mana oracle proposes none. The observer restores per-game caches and work counters before real play continues.

| Corpus, Release same-binary off/on | Outer calls | Eligible exact-line calls | Native paid, line witness passed / failed | Held-land trials / paid | Witnessed repairs | CPU ms off → on | Live win files and work units |
|---|---:|---:|---:|---:|---:|---:|---|
| Ten-game six-deck pilot | 808,411 | 23,968 | 23,273 / 461 | 236 / 198 | 72 | 10,928 → 10,771 | all 10 equal; 306,563 units each |
| 720-game six-deck corpus | 92,906,215 | 5,100,755 | 4,921,235 / 98,498 | 94,378 / 71,331 | 7,214 | 2,779,886 → 3,032,160 (+9.1%) | all 720 equal; 21,652,282 units each |

The pilot CPU difference is within timing noise; the larger batch resolves the observer's cost. The repair count includes repeated search visits to the same or similar boards. It is evidence that a bounded native alternative sometimes preserves a hard named continuation, **not** evidence of distinct games saved or an improvement in win turn. The census leaves the native payment unchanged. Its exact-line gate excludes lines that open an unseen breakpoint, armed damage payments, human play, and boards with more than 32 permanents. It tries only single held-land alternatives and stops after the first witnessed repair.

The next opt-in prototype may select a witnessed repair and replay the same held-land native payment on the real board. It must compare paired play outcomes and cost at shipped settings, audit real payments with the independent oracle, and remain shared between search and real apply. A later soft planned/hand/deck ranker needs a separate result: the census only measures hard-line rescue.

Raw receipts: `build/scratch/one-payer-study/l2-native-alt-census-{ten,720}-{off,on}/`. Both arms used `MTG_PGO=0`; the 720-game batch used 32 workers and the ten-game pilot two.
