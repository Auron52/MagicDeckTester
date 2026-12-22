# One-pip guard on unseen seeds (2026-12-22)

The fixed six-deck study's one-pip guard was screened on a separate 240-game block, seed 2,573,001 (40 games per deck). The source and payer stayed default-off and copy-only; all scored alternatives passed the same strict engine replay and card-name continuation procedure as the earlier block. The full Release unit gate already passed at 5,347 cases / 3,887,679 assertions on this source. The held-out run completed all six jobs and 2,173 score rows. Its 155 one-pip timings have 44 µs median, 84 µs p95, and 161 µs maximum.

There are 125 changed first-payment options with a one-pip receipt; one has an unknown coordinate. The guard chooses native in 21 of the remaining 124 and preliminary pricing in 103. For the **83 phases** with full known native, priced, and segment score weight and no frontier overflow or unmodeled flag:

| Choice | Immediate-win probability sum |
| --- | ---: |
| Native | 6.495375 |
| Preliminary pricing | 4.282609 |
| One-pip guard | 4.495375 |

The three directional complete-score cases are Hinata gi37 phase10, where native's color support dominates and the guard recovers a **0.212766** priced loss, and Alchemist gi9 and gi29 phase9, where the guard misses **1.0** losses apiece. In both Alchemist cases the first bill is Living Wish `{1}{G}` at turn five. Native's copied continuation wins for every card-name draw; the A0, preliminary priced, and segment alternatives find none. The exact live traces cast Living Wish and then Nourish (gi9) or Crab Umbra (gi29) before the combo win. The native and priced post-payment boards have the same one-pip support, `W1,U1,B1,R1,G1,C0`, and the printed-card potential estimate also ties (858/858 and 1064/1064). Gi29 has no positive source prices, and both priced cases match the A0 loss: this is not just a bad marginal source price.

The held-out result rejects the six-bit guard as a sufficient ranking rule. It cannot see how many units remain or whether the next held card and combo line can be funded. The next diagnostic should measure residual *quantity* and the actual post-Wish intent on those two exact games, then revisit a bounded soft-demand rank. There is no live A/B or adoption claim from this screen.

Reproduce the score table with `python3 scripts/one_payer_frontier_score.py logs/one-payer-study/l2-one-pip-heldout.log.gz`; it matches `l2-one-pip-heldout-scores.tsv` byte-for-byte. Reproduce the selector with `python3 scripts/one_payer_one_pip_guard.py logs/one-payer-study/l2-one-pip-heldout.log.gz logs/one-payer-study/l2-one-pip-heldout-scores.tsv`. The manifest, batch summary, focused two-game frontier trace, and exact game traces are archived beside this report.
