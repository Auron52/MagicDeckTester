# First complete native-payment selector (2026-12-23)

A temporary default-off `MTG_MANA_L2_NATIVE_ALT_SELECT=1` arm used the count-only census's first one-land holdout that both paid the current bill and passed the ordered-line witness. It replayed that held-land payment through the native payer on the live board, shared by search and real apply. It did not call the independent oracle for a candidate, branch search on sources, or change shared defaults. The selector source was removed after measurement; the default-off count-only census remains on the WIP branch.

| Matched play-setting corpus | Changed play files | Faster / slower | Real selections / replay failures | CPU ms off → on | Work units off → on |
|---|---:|---:|---:|---:|---:|
| Ten-game six-deck pilot | 0 / 10 | 0 / 0 | 0 / 0 | 10,670 → 11,036 | 306,563 → 306,557 |
| 720-game six-deck corpus | 3 / 720, all same turn | 0 / 0 | 6 / 0 | 2,785,043 → 3,054,367 (+9.7%) | 21,652,282 → 21,681,595 |
| Disjoint 480-game corpus | 1 / 480, same turn | 0 / 0 | 5 / 0 | 1,717,583 → 1,783,311 (+3.8%) | 13,219,996 → 13,219,988 |

Across the two full corpora the selector made 7,078 + 3,063 copied/search choices, most on repeated search states, but only eleven real payment choices. The changed games were Elves seed `1569025` gi24 T4, Hinata seed `1569012` gi11 T7, Niv seed `1569018` gi17 T5, and disjoint Niv seed `5573004` gi3 T4. None changed win turn. A focused independent post-apply audit reproduced all four selected-arm `.wins` records. Its only finding was an informational Hinata `END-FLOAT` on two payments; it reported no `UNPAYABLE`, `FOREIGN-TAP`, or `DOMINATED` payment. The held-out Niv audit emitted no finding. Replay failure stayed zero in every run.

**Decision:** remove this first hard-line selector. The witnessed alternatives are legal and sometimes change play, but this first-choice rule buys no measured win-turn improvement at shipped settings and costs 4–10% whole-batch CPU. A later complete-payment ranker should compare alternatives by planned, hand, and deck expected use after the hard line, and use a tighter gate so it does not copy millions of already-good payments.

Raw receipts: `build/scratch/one-payer-study/l2-native-alt-select-{ten,720,fresh480}-{off,on}/` and `l2-native-alt-select-{audit-three,heldout-audit}/`. The corpus A/B used Release with `MTG_PGO=0`, 32 workers for 720/480 and two for the pilot.
