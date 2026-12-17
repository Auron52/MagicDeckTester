# Original-arm unlimited search on the 34 fresh A-earlier games

**Completed 2026-12-17.** On the paired 1542000–1542999 block, A won earlier in
34 games. We replayed each *original-arm* game at exact depth 8, unlimited
budget, and the same seed, deck, profile and starting conditions as the fresh
block. Of those 34, the original at d8/b0 reaches A's play win turn in **6**;
it remains later in **28**. All 34 jobs completed with exit 0. The verifier
checks every manifest and raw win/unit row.

| Deck | A-earlier play games | Original d8 still later | Original d8 reaches A play |
|---|---:|---:|---:|
| Elves | 18 | 18 | 0 |
| Accomplished Alchemist | 6 | 4 | 2 |
| Eldrazi Displacer Flicker | 5 | 3 | 2 |
| Bruna | 2 | 1 | 1 |
| Beasts | 1 | 1 | 0 |
| Blood Sun | 1 | 0 | 1 |
| Niv-Mizzet Combo | 1 | 1 | 0 |
| **Total** | **34** | **28** | **6** |

For example, all 18 Elves games are original T4 at d8/b0 against A T3 at
play settings. This makes early A candidate access a mandatory control for
the narrower boundary; putting every A-added plan behind the full original
menu would risk losing a large, observed benefit. The six recovered outcomes
are finite-budget or search-order candidates. The 28 unrecovered outcomes
establish an exact search-result difference at d8/b0, **not yet** that each
one uses an A-only payment: changed enumeration can change composite coverage
and search order even with unlimited work. Payment attribution needs plan
traces and targeted ablations.

The [fresh paired block](../bp-wave-balanced-positive-fresh1542000-complete/report.md)
and its `result.json` define the 34 seeds and play outcomes. This replay used
the same PGO binary SHA `ebc9fe9587c6d6acd8831b7d6ef89b28e7ba209dc5ccf5e9051ce4ed59f79a0d`,
source tree `b686d64021ee8da4d445dd80f13f443af61205f5`, and fresh flags;
the original job flags still disable mana augmentation. `--ignore-play-profile`
pins d8/b0. The 28 non-Alchemist jobs ran with eight workers; the six
Alchemist jobs ran with two to bound simultaneous memory use. The Blood Sun
job was the long tail, taking roughly eleven minutes; the complete inventory
ran from 00:05:56 to 00:17:26 UTC.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` in this directory to
verify the receipts. `runner.py` is the exact launcher recorded by SHA in
`meta.json`; each group contains its manifest, process metadata, batch output,
and individual `.wins` and `.units` files. This is comparison evidence only;
no default, profile, reference, or ground truth changes follow from it.
