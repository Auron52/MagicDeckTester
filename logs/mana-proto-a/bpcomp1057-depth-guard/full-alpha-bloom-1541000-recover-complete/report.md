# Fresh alpha/Bloom population: five exact recoveries

2026-12-16. All five A-later games in the [fresh 69-deck population](../full-alpha-bloom-1541000-complete/report.md)
were replayed on the same PGO+LTO source at `depth=8`, `budget_ms=0`,
`ignore_play_profile=true`. Each replay exited 0, emitted a win and unit
row, had no forecast divergence, and recovered the original play win
turn. The verifier checks each job's deck, profile, arm flags and seed
against the complete population manifest and its raw game row.

| Deck | Seed | Original play | A play | Exact A depth 8 | Exact units |
|---|---:|---:|---:|---:|---:|
| Accomplished Alchemist | 1541077 | T4 | T5 | **T4** | 27,718 |
| Accomplished Alchemist | 1541749 | T4 | T5 | **T4** | 28,570 |
| Eldrazi Displacer Flicker | 1541798 | T5 | T6 | **T5** | 2,967 |
| Elves | 1541515 | T3 | T4 | **T3** | 2,371 |
| Hydras | 1541284 | T6 | T7 | **T6** | 48,977 |

The same-binary alpha-1.10 control of Hydras 1541284 gives exactly the
same original and A win turns, digests and search-unit counts as the
alpha-1.26 population. The new start-gate setting did not cause this
seed's finite-budget slowdown. It remains a +1 deck-level failure in
the fresh block at shipped settings, even though the line is reachable
without a budget.

`verify-archive.py` verifies all five raw replays and the two-arm Hydras
control. `SHA256SUMS` covers the retained files. Adoption remains **HOLD**.
