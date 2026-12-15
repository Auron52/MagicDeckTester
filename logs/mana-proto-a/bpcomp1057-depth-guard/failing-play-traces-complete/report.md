# Paired play traces for the three failing seeds

The six exact-candidate play-setting replays exited 0. Every win turn,
digest and unit row matches its complete published population; all six
game traces agree with those win turns. No forecast divergence was emitted.

| Deck | Seed | Original | A | First action difference |
|---|---:|---:|---:|---|
| Dragonstorm | 1525305 | 4 | 5 | turn 3, MAIN_1 |
| Dragonstorm | 1525413 | 4 | 5 | turn 4, MAIN_1 |
| Goblins | 1526322 | 3 | 4 | turn 2, MAIN_2 |

The detailed first-difference actions are in `comparisons.json`.
A first action difference locates divergence; it does not by itself
prove which search or payment decision caused it.
The raw engine streams, manifests, win/unit rows and complete traces
are retained here with SHA-256 receipt. No default changed.
