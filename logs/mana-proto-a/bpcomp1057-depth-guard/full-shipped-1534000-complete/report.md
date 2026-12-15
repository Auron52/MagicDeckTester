# Composite breakpoint guard: sixth fresh shipped-settings population

Comparison-only candidate on 69 decks, fresh seeds 1534000–1534999,
1,000 paired seeds per deck. Every deck uses its shipped play
profile, including Jumbo Cactuar at 20 ms.
Both arms use the same budget, binary, source and shared flags.
Final engine exit 0; analyzer verified 13,800 jobs and 138,000 games.
Manifest SHA-256 `801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048`; binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`;
candidate source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`.

Deck means better/tie/worse: 6/62/1.
Games earlier/later/recovered/lost: 28/4/0/1.
A/original within-run CPU 1.06491.
16 forecast-divergence lines across 8 games: 0 original-only, 0 A-only, 8 in both arms.
0 split stderr divergence record(s) reconstructed with raw lines retained.
The concurrent depth-8 tails and matched CPU replay may contend;
this internal A/original ratio does not measure the causal
cost of the composite change.

## Candidate later or lost games

| Deck | Seed | Original turn | A turn |
|---|---:|---:|---:|
| AccomplishedAlchemist | 1534061 | 4 | 5 |
| AccomplishedAlchemist | 1534487 | 4 | 5 |
| Dragonstorm | 1534904 | 7 | -1 |
| EldraziDisplacerFlicker | 1534798 | 4 | 5 |
| EldraziDisplacerFlicker | 1534977 | 3 | 4 |

Each row requires an exact candidate depth-8/unlimited recovery replay.

No shared defaults, profile, ground truth or adoption state changed.
See `main69-table.md` for every deck. The archive includes all per-job
win and unit rows, engine streams, wall report and SHA-256 receipt.
