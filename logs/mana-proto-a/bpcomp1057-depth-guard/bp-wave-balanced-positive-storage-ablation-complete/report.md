# Fresh Storage Lands loss is caused by the wave reserve

2026-12-16. On the exact suite-trained PGO+LTO binary for private source
`adeeac97f` (source tree `b686d64021ee8da4d445dd80f13f443af61205f5`),
the [new fresh population](../bp-wave-balanced-positive-fresh1542000-complete/report.md)
has Storage Lands net +2. Seeds 1542271 and 1542473 are each original
T6 versus A T7. This same-binary A-only ablation changed only
`MTG_BP_WAVE_RESERVE_PCT` between `0` and `10`; all other fresh-run flags,
the shipped profile and job inputs were exact.
`control-flags.json` records both full process flag sets, binary/source
identity and the two manifest hashes.

| Seed | Reserve 0 A | Reserve 10 A | Reserve 0 vs fresh original |
|---|---:|---:|---|
| 1542271 | T6 | T7 | exact digest `699575d473fd57ca` and 53,978 units |
| 1542473 | T6 | T7 | exact digest `cbf48f3bec04f8a2` and 32,090 units |

Reserve 10 also reproduces both fresh A T7 digests and unit counts
exactly. Neither run logs a forecast divergence. Thus the guard itself
causes both new finite-budget losses; they are not an inherited deficit
of the underlying alpha/Bloom candidate. The first unbounded reserve
failed seven decks, the bounded version failed Blood Sun on a focused
control, and the positive-remaining version repairs known Hydras but
moves harm to Storage Lands on new seeds. This is direct evidence of
shared scheduling repair churn.

This rejects the reserve as a general source repair and starts the
[narrower integration review](../../../../docs/design/mana-proto-a-integration-rethink-2026-12-16.md)
now. The guard remains comparison-only; adoption is **HOLD**. Run
`python3 verify.py` and `sha256sum -c SHA256SUMS` here to verify the raw
same-binary controls.
