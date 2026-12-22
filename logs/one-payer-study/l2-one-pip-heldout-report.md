# One-pip guard on unseen seeds (2026-12-22)

The fixed six-deck study's one-pip guard was screened on a separate 240-game block, seed 2,573,001 (40 games per deck). The source and payer stayed default-off and copy-only; all scored alternatives passed the same strict engine replay and card-name continuation procedure as the earlier block. The full Release unit gate already passed at 5,347 cases / 3,887,679 assertions on this source. The held-out run completed all six jobs and 2,173 score rows. Its 155 one-pip timings have 44 µs median, 84 µs p95, and 161 µs maximum.

There are 125 changed first-payment options with a one-pip receipt; one has an unknown coordinate. The guard chooses native in 21 of the remaining 124 and preliminary pricing in 103. For the **83 phases** with full known native, priced, and segment score weight and no frontier overflow or unmodeled flag:

| Choice | Immediate-win probability sum |
| --- | ---: |
| Native | 6.495375 |
| Preliminary pricing | 5.282609 |
| One-pip guard | 5.495375 |

The two directional nonoverflow score cases are Hinata gi37 phase10, where native's color support dominates and the guard recovers a **0.212766** priced loss, and Alchemist gi29 phase9, where the guard misses a **1.0** loss. In Alchemist gi29 the first bill is Living Wish `{1}{G}` at turn five; native's copied continuation wins for every card-name draw, while A0, preliminary pricing, and segment find none. The exact live trace casts Living Wish and then Crab Umbra before the combo win. Native and priced have the same one-pip support, `W1,U1,B1,R1,G1,C0`, and the printed-card potential estimate ties (1064/1064). Gi29 has no positive source prices, so this is a base A choice rather than a bad marginal price.

Alchemist gi9 initially appeared to be another full-weight loss. Its alternative reaches the *identical* breakpoint board as native. The engine skips rescoring that duplicate, and the old Python scorer read its empty score fields as a loss. With the corrected scorer, native, A0, pricing, and segment all win on every card-name draw in gi9. Its exact game casts Nourish after Living Wish, but it is not a payer-quality counterexample.

The held-out result rejects the six-bit guard as a sufficient ranking rule. A focused follow-up finds that the full six-pip pure-color capacity also ties in Alchemist gi29; the priced board floats more green but has two additional Forests tapped. Both boards can directly pay the recorded next Crab Umbra cast, so a simple one-card affordability check also misses the continuation loss. The next rank needs source state and the combo intent beyond that one cast. There is no live A/B or adoption claim from this screen.

Reproduce the score table with `python3 scripts/one_payer_frontier_score.py logs/one-payer-study/l2-one-pip-heldout.log.gz`; it matches `l2-one-pip-heldout-scores.tsv` byte-for-byte. Reproduce the selector with `python3 scripts/one_payer_one_pip_guard.py logs/one-payer-study/l2-one-pip-heldout.log.gz logs/one-payer-study/l2-one-pip-heldout-scores.tsv`. The manifest, batch summary, focused two-game frontier trace, and exact game traces are archived beside this report.
