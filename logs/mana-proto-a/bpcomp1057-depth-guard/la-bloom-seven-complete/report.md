# Dragonstorm alpha 1.26 + Bloom: matched seven-block PGO screen

2026-12-16. Comparison-only source `6385e446b`, tree
`db5b06c86ba40786de0cadf1bd2b15f2a6492774`; PGO+LTO binary SHA-256
`83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39`.
The source adds two default-off levers to the fixed combined candidate:
lookahead start-gate alpha and Dragonstorm turn-one Bloom provider ordering.
Both arms use the same source, shipped Dragonstorm profile and budget, and
the combined candidate's existing comparison flags. No shared default changed.

The batch runs alpha 1.10 and 1.26 on the **same binary** over six published
1,000-seed blocks plus one fresh 1,000-seed block, with original and A at
each alpha. That is 28,000 game rows. All 28 jobs completed, with zero
forecast divergences. Alpha 1.10 matches every win turn, digest and search
unit in the previous seven-block Bloom archive, which anchors the comparison.

| Alpha | Six published blocks: A earlier / later | A minus original summed turns | Fresh block | Seven-block A/original CPU | Seven-block A/original search units |
|---|---:|---:|---:|---:|---:|
| 1.10 | 1 / 2 | +2 | tie | +12.75% | +2.32% |
| 1.26 | 1 / 1 | **0** | tie | +17.05% | +2.47% |

At 1.26, A seed 1534904 improves from loss to T7, the original digest.
The only remaining A-later seed is 1525305 (original T4, A T5), offset by
the preserved A-earlier 1534607 (original T5, A T4). There is no other
win-turn change between alpha controls in either arm. Alpha changes 27 of
14,000 individual game rows: 12 original and 15 A; seven digests change,
and all 27 search-unit counts change. The other three digest changes per
arm keep the same win turn. The fresh block has no A/original win-turn
differences at either alpha.

An alpha-1.26/Bloom depth-8, budget-0, profile-ignored A replay of the
remaining later seed 1525305 reaches T4 with the archived exact-line digest
`d2144c6238ea38fb` and 7,793 units. Thus its shipped-budget lateness is
recoverable. The 1.26 source also passed the separate 210-known-changed-A
screen without losing a known gain, but that screen did not include Bloom.

This closes **Dragonstorm's published pooled net deficit in this combined
comparison source**. It does not establish all-deck closure: Goblins remains
+1 on the published pool, and the prior fresh 69-deck block had three
net-worse decks before these two levers. This screen only adds one fresh
Dragonstorm block and tests no other deck. It also does not establish CPU
improvement. The displayed CPU ratios are descriptive wall-clock CPU
measurements under different system load; deterministic units are stable
within each control and show a small increase. A fresh full 69-deck screen
and a measured cost path remain adoption gates.

`verify-archive.py` re-reads the raw game logs, recomputes the matched
outcomes and costs, checks the exact earlier Bloom baseline, and verifies
the depth-8 recovery. `SHA256SUMS` covers this archive, including the
focused four-seed Release replay in `focus/`.
