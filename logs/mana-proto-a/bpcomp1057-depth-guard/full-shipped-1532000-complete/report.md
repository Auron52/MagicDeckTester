# Composite breakpoint guard: fourth fresh shipped-settings population

Comparison-only candidate on 69 decks, fresh seeds 1532000–1532999,
1,000 paired seeds per deck. Every deck uses its shipped play
profile, including Jumbo Cactuar at 20 ms.
Both arms use the same budget, binary, source and shared flags.
Final engine exit 0; analyzer verified 13,800 jobs and 138,000 games.
Manifest SHA-256 `837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9`; binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`;
candidate source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`.

Deck means better/tie/worse: 6/63/0.
Games earlier/later/recovered/lost: 27/2/1/0.
A/original within-run CPU 1.07053.
26 forecast-divergence lines across 13 games: 0 original-only, 0 A-only, 13 in both arms.
0 split stderr divergence record(s) reconstructed with raw lines retained.
The three concurrent depth-8 tails and unit build may contend for CPU;
this internal A/original ratio does not measure the causal
cost of the composite change.

## Candidate later or lost games

| Deck | Seed | Original turn | A turn |
|---|---:|---:|---:|
| AccomplishedAlchemist | 1532750 | 5 | 6 |
| AccomplishedAlchemist | 1532759 | 4 | 5 |

Each row requires an exact candidate depth-8/unlimited recovery replay.

No shared defaults, profile, ground truth or adoption state changed.
See `main69-table.md` for every deck. The archive includes all per-job
win and unit rows, engine streams, wall report and SHA-256 receipt.
