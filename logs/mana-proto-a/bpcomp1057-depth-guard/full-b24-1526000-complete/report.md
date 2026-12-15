# Composite breakpoint guard: fresh budget-24 population

Comparison-only candidate on 69 decks, fresh seeds 1526000–1526999,
1,000 paired seeds per deck. Jumbo Cactuar uses a comparison-only 24 ms
play budget. All other deck jobs retain their prior play budgets.
Both arms use the same budget, binary, source and shared flags.
Final engine exit 0; analyzer verified 13,800 jobs and 138,000 games.
Manifest SHA-256 `b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1`; binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`;
candidate source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`.

Deck means better/tie/worse: 3/65/1.
Games earlier/later/recovered/lost: 15/5/0/0.
A/original within-run CPU 1.06925.
31 forecast-divergence lines across 16 games: 1 original-only, 0 A-only, 15 in both arms.
0 split stderr divergence record(s) reconstructed with raw lines retained.
This CPU ratio does not measure the causal
cost of changing Jumbo from 20 to 24 ms.

## Candidate later or lost games

| Deck | Seed | Original turn | A turn |
|---|---:|---:|---:|
| AccomplishedAlchemist | 1526678 | 5 | 6 |
| AccomplishedAlchemist | 1526728 | 4 | 5 |
| AccomplishedAlchemist | 1526772 | 5 | 6 |
| EldraziDisplacerFlicker | 1526635 | 3 | 4 |
| Goblins | 1526322 | 3 | 4 |

Each row requires an exact candidate depth-8/unlimited recovery replay.

No shared defaults, profile, ground truth or adoption state changed.
See `main69-table.md` for every deck. The archive includes all per-job
win and unit rows, engine streams, wall report and SHA-256 receipt.
