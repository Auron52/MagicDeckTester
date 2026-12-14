# Composite breakpoint guard: fresh budget-24 population

Comparison-only candidate on 69 decks, fresh seeds 1525000–1525999,
1,000 paired seeds per deck. Jumbo Cactuar uses a comparison-only 24 ms
play budget. All other deck jobs retain their prior play budgets.
Both arms use the same budget, binary, source and shared flags.
Final engine exit 0; analyzer verified 13,800 jobs and 138,000 games.
Manifest SHA-256 `b02b63dc7dcb9ac20076032ec33404722ddbebb03e8a5fc82aadf8a63d99e8ef`; binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`;
candidate source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`.

Deck means better/tie/worse: 4/64/1.
Games earlier/later/recovered/lost: 37/10/0/0.
A/original within-run CPU 1.07084.
12 forecast-divergence lines across 6 games: 0 original-only, 0 A-only, 6 in both arms.
1 split stderr divergence record(s) reconstructed with raw lines retained.
This CPU ratio does not measure the causal
cost of changing Jumbo from 20 to 24 ms.

## Candidate later or lost games

| Deck | Seed | Original turn | A turn |
|---|---:|---:|---:|
| AccomplishedAlchemist | 1525006 | 4 | 5 |
| AccomplishedAlchemist | 1525162 | 6 | 7 |
| AccomplishedAlchemist | 1525190 | 7 | 8 |
| AccomplishedAlchemist | 1525208 | 5 | 6 |
| AccomplishedAlchemist | 1525219 | 4 | 5 |
| AccomplishedAlchemist | 1525464 | 5 | 6 |
| Dragonstorm | 1525305 | 4 | 5 |
| Dragonstorm | 1525413 | 4 | 5 |
| NivMizzetCombo | 1525603 | 5 | 6 |
| UnpredictableCyclone | 1525752 | 4 | 5 |

Each row requires an exact candidate depth-8/unlimited recovery replay.

No shared defaults, profile, ground truth or adoption state changed.
See `main69-table.md` for every deck. The archive includes all per-job
win and unit rows, engine streams, wall report and SHA-256 receipt.
