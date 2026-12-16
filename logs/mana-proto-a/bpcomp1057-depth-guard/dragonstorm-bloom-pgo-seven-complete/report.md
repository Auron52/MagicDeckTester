# Dragonstorm Bloom ordering: matched PGO replay and fresh block

2026-12-16. A clean, default-off provider ordering change on isolated source
`0a6b9372b2371c28c30c3f677edcad7a0ab05bbe` (tree
`ba2209e4d61790b4f4ca259781cbf50ca12ef0b5`) tries turn-one plans with
both Lotus Blooms first; it removes no plan. The full-suite-trained PGO+LTO
binary SHA-256 is
`6f43175d7af1f30a2ae1920722e9773d2eda8376106276df4a6efcfee26a1be6`.
Its source contains only the provider change over the fixed composite
candidate. This is a Dragonstorm-only source screen, not the EDF mirror or a
new 69-deck candidate.

The [14-job manifest](manifest.json) runs matching original and A arms with
the ordering enabled, each for 1,000 seeds in six published blocks and one
fresh block (`1535000`). Every job uses the archived shipped 20 ms Dragonstorm
profile, its published arm flags, `MTG_BP_DEV_SEQ_ALL=1`, and
`MTG_DVS_DEFER_DEPTH_GUARD=1`. The 32-thread batch completed 14,000 games
without a forecast divergence. The [verifier](verify-archive.py) reconciles
all raw win-turn and unit rows to the manifest, six archived published
populations, matched CPU totals, and two exact depth-8 recoveries.

| Comparison over six published 1,000-seed blocks | Earlier | Later/lost | Summed-turn difference* |
| --- | ---: | ---: | ---: |
| A with Bloom order versus original with Bloom order | 1 | 2 | **+2** |
| A with Bloom order versus published default A | 2 | 0 | −2 |
| Original with Bloom order versus published default original | 1 | 0 | −1 |

\* A loss is scored as turn 9, one past the eight-turn game cap. The matched
comparison is the first row because the ordering affects both arms.

Bloom ordering repairs A seed **1525413** (T5→T4) and moves **1526060**
one turn earlier in both arms (T7→T6). It retains A's earlier win at
**1534607** (original T5, A T4). The two remaining deficits are **1525305**
(original T4, A T5) and **1534904** (original T7, A loss). Both A results
recover to the original turn under the same source and flags at exact
`depth=8`, `budget_ms=0`; their raw receipts are in [d8b0](d8b0/).
The fresh 1,000-seed block has zero win-turn differences between the two
matching arms; 37 digests and 66 unit rows differ.

Matched six-block CPU is 1,160,336 ms original versus 1,310,292 ms A,
**+12.9%**. Across all seven blocks it is 1,386,396 versus 1,539,687 ms,
**+11.1%**. Search units rise 2.0% and 2.3% respectively. These are
Dragonstorm-only CPU costs under this source; they do not replace the
published 69-deck CPU measurement or prove an optimization. The ordering
reduces one known budget regression but does not close Dragonstorm's
net-worse deck result. Goblins and Jumbo remain unresolved as well. The
December 22 net-worse-deck checkpoint is therefore still open; this work
counts as one repaired seed, not a closed mechanism. The fixed composite
candidate, shared defaults, ground truth, references and **HOLD** adoption
verdict are unchanged.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to check
the archive.
