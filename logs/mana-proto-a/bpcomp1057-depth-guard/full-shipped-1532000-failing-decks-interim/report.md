# Fourth-population failing-deck interim receipt (2026-12-15)

The fourth 69-deck candidate population is still running. Dragonstorm and
Goblins have each completed all 100 ten-game chunks in both arms: 1,000
paired fresh seeds per deck, 1532000–1532999, with their shipped profiles.
`archive-complete-failing-decks-1532000.py` checked every seed and win/unit
pair against the pinned manifest, reconciled all 400 job summaries and
archived the 800 per-job row files in `game_rows.tar.gz`. The tar has 800
unique files and ten rows per file. The binary, source tree, full manifest
and archive hashes are in `receipt.json`.

| Deck | Original / A turn sum | Win-turn changes | Digest changes | Original / A thread CPU ms | A/original CPU |
|---|---:|---:|---:|---:|---:|
| Dragonstorm | 4317 / 4317 | 0 | 26 | 373,264 / 405,069 | 1.0852 |
| Goblins | 3727 / 3727 | 0 | 0 | 665,309 / 716,741 | 1.0773 |

These two decks are net tied in this fresh block and need no depth-8
later-game replay from it. Across the three earlier complete 1,000-seed
populations, the separate 5,000-seed focused remeasure, and this fourth
population's two complete deck rows, each has **9,000 non-overlapping paired
seeds**. Dragonstorm remains **+2** summed turns under A and Goblins remains
**+1**. Both fail the user's net-≤0 rule. The fourth all-deck result and any
other later-game recoveries remain pending; this archive is an interim
per-deck receipt, not an all-deck result.
