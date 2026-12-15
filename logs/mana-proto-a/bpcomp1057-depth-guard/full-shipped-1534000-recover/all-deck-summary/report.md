# Sixth heldout population: depth-8 recovery gate

Validated all 69 decks × 1,000 paired seeds and all 5 A-later/lost
games against the complete population and SHA-256 replay receipts.
4 recover; 1 does not. The recovery gate fails.
Every replay exited 0 with no forecast divergence.

| Deck | Seed | Original play | A play | A depth 8 | Recovered |
|---|---:|---:|---:|---:|:---:|
| AccomplishedAlchemist | 1534061 | 4 | 5 | 4 | Yes |
| AccomplishedAlchemist | 1534487 | 4 | 5 | 4 | Yes |
| Dragonstorm | 1534904 | 7 | -1 | 7 | Yes |
| EldraziDisplacerFlicker | 1534798 | 4 | 5 | 4 | Yes |
| EldraziDisplacerFlicker | 1534977 | 3 | 4 | 4 | **No** |

The pinned original-arm depth-8 control for EDF 1534977
retains its turn-3 win and play digest on the same candidate binary;
A remains at turn 4. This is an A-specific recovery failure.
The separate per-deck quality gate also fails.
