# Dragonstorm lookahead start-gate alpha: four changed seeds

2026-12-16. Isolated default-off source `5c27fd44b` adds
`MTG_LA_START_ALPHA_PCT` to `SolveWithLookahead`'s deterministic start
gate. Its default `110` retains the candidate's 1.10 multiplier;
`126` and `130` allow a deeper complete pass when its estimated cost
fits 1.26 or 1.30 times the remaining budget. The pass's candidate
list and scoring are unchanged. This is a comparison-only search
schedule experiment, not a proposed default.

The optimized Release binary SHA-256 is
`456ff4d1470f493d67e7e06439408c1b817b56cb594a1e5fdc570976a101e5f6`.
All six controls use the exact four published changed Dragonstorm
seed/job templates and the current combined source flags. The 24
one-game runs exited 0 with zero forecast divergences. At `110`, all
original and A win turns, digests and units reproduce the published
rows. At `126` and `130`, all original rows and three of four A rows
remain exact; A seed 1534904 changes from loss to the original T7
digest, with 50,556 units rather than the original's 46,753.

| Seed | Original | A at 110 | A at 126 or 130 |
|---:|---:|---:|---:|
| 1525305 | T4 | T5 | T5 |
| 1525413 | T4 | T5 | T5 |
| 1534607 | T5 | **T4** | **T4** |
| 1534904 | T7 | loss | **T7** |

This repairs one known Dragonstorm loss while preserving the one known
A gain on these seeds. It does not establish deck-level convergence:
unchanged seeds, other decks' known gains, and CPU cost remain to be
screened. The next gate is a same-binary PGO comparison on all 210
previously changed A games, followed by a pooled Dragonstorm screen
only if gain preservation holds. The current combined candidate and
adoption **HOLD** are unchanged.

The archive retains the six manifests, raw streams, per-game rows,
runner, source patch and checksums. Run `python3 verify-archive.py` and
`sha256sum -c SHA256SUMS` here.
