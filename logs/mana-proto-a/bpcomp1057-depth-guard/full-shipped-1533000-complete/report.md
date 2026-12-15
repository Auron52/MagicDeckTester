# Composite breakpoint guard: fifth fresh shipped-settings population

Comparison-only candidate on 69 decks, fresh seeds 1533000–1533999,
1,000 paired seeds per deck. Every deck uses its shipped play
profile, including Jumbo Cactuar at 20 ms.
Both arms use the same budget, binary, source and shared flags.
Final engine exit 0; analyzer verified 13,800 jobs and 138,000 games.
Manifest SHA-256 `65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103`; binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`;
candidate source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`.

Deck means better/tie/worse: 3/64/2.
Games earlier/later/recovered/lost: 28/9/0/1.
A/original within-run CPU 1.07202.
14 forecast-divergence lines across 7 games: 0 original-only, 0 A-only, 7 in both arms.
0 split stderr divergence record(s) reconstructed with raw lines retained.
The concurrent depth-8 tails and matched CPU replay may contend;
this internal A/original ratio does not measure the causal
cost of the composite change.

## Candidate later or lost games

| Deck | Seed | Original turn | A turn |
|---|---:|---:|---:|
| AccomplishedAlchemist | 1533153 | 4 | 5 |
| AccomplishedAlchemist | 1533165 | 5 | 6 |
| AccomplishedAlchemist | 1533463 | 5 | 7 |
| AccomplishedAlchemist | 1533526 | 5 | 6 |
| AccomplishedAlchemist | 1533538 | 5 | 6 |
| AccomplishedAlchemist | 1533689 | 4 | 5 |
| AccomplishedAlchemist | 1533838 | 5 | 6 |
| EldraziDisplacerFlicker | 1533865 | 8 | -1 |
| EldraziDisplacerFlicker | 1533883 | 4 | 5 |
| JumboCactuar | 1533316 | 4 | 5 |

Each row requires an exact candidate depth-8/unlimited recovery replay.

No shared defaults, profile, ground truth or adoption state changed.
See `main69-table.md` for every deck. The archive includes all per-job
win and unit rows, engine streams, wall report and SHA-256 receipt.
