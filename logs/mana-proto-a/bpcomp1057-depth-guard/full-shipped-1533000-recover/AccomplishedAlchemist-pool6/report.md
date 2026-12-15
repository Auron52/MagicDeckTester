# Pooled Alchemist depth-8 recoveries: fifth population

Six exact-candidate A-later seeds ran as one single-worker batch
at depth 8 with unlimited budget. The seventh later seed, 1533165,
was already queued separately. Every pooled replay has a win/unit
row and trace, and the engine exited 0 with no forecast divergence.

| Seed | Original play | A play | A depth 8 | Recovered |
|---:|---:|---:|---:|---|
| 1533153 | 4 | 5 | 4 | True |
| 1533463 | 5 | 7 | 5 | True |
| 1533526 | 5 | 6 | 5 | True |
| 1533538 | 5 | 6 | 5 | True |
| 1533689 | 4 | 5 | 4 | True |
| 1533838 | 5 | 6 | 5 | True |

Every play row matches the full population source. The archive
retains the exact manifest, engine streams, six traces, and a
SHA-256 receipt. No adoption/default/profile changed.
