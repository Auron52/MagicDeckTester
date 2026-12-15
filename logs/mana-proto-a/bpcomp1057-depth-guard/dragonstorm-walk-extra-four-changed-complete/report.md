# Dragonstorm: walk widening across all four changed held-out seeds

2026-12-15. The six published 69-deck held-out populations have exactly four Dragonstorm games whose win turn changes between original and the fixed composite A candidate: three A-later/lost seeds and one A-earlier seed. This comparison uses isolated `MTG_AUGMENT_WALK_EXTRA=0` source commit `0b90c0aa9a53759331a3e8353aace18bfd28284d`, binary SHA-256 `2200ea14c2d10568b8df51dde80e4c818e4c9c8879c95a06ed79ebb536d41d09`, and the shipped Dragonstorm 20 ms profile. The [two-deficit runner](../run-dragonstorm-walk-extra-other-deficits.py) and [earlier-seed runner](../run-dragonstorm1534607-walk-extra.py) retain exact per-job flags. The fourth seed's raw controls are in the earlier [causal ablation archive](../dragonstorm1534904-walk-extra-ablation-complete/report.md).

| Seed | Published original | Published A | A with walk widening off |
| ---: | ---: | ---: | ---: |
| 1525305 | T4 | T5 | **T4, original digest and units** |
| 1525413 | T4 | T5 | **T4, original digest and units** |
| 1534607 | T5 | **T4** | **T5, original digest and units** |
| 1534904 | T7 | loss | **T7, original digest and units** |

The new three-seed controls and the earlier 1534904 controls all exit 0, emit no forecast divergence, and reproduce the published original and A rows exactly. For each seed, disabling the scalar widening makes A byte-identical to original on the complete game row. This repairs every *known* Dragonstorm later/lost seed but also removes the known earlier win. It therefore **cannot be proposed as a blanket Dragonstorm fix**, and these four changed seeds do not prove the full 6,000-seed result for an off arm: equal-turn games may change in either direction. A narrower bound or a different exact saving must preserve 1534607's T4 line while removing wasted work on the deficit seeds.

The independent verifier checks each raw win/digest/unit row against the published population, the original/A paired identity, flag masks and forecast streams; it also rechecks the sibling 1534904 controls. `SHA256SUMS` protects the files here, while the sibling archive has its own receipt. No fixed candidate, shipped profile, shared default, ground truth, reference game or adoption status changed.
