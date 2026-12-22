# Residual quantity and source state in held-out Alchemist (2026-12-22)

The corrected held-out scorer leaves one full-weight Alchemist payer miss, gi29 phase9. A focused exact replay of gi9 and gi29 records one-pip support, the largest separately payable pure-color bills up to six, each float pool, tapped permanent IDs, and A's verdict for the next recorded cast. It is a default-off, copy-only diagnostic; the two live win files match the earlier exact replays byte-for-byte. The full Release unit suite passed **5,347 cases / 3,887,679 assertions** on this source.

| Game | Native and priced pure-color capacity | General float after payment (W,U,B,R,G,C,wild) | Tapped IDs after payment | Next recorded cast | Corrected copied score |
| --- | --- | --- | --- | --- | --- |
| gi9 | Both `W1,U1,B1,R1,G3,C0` | Both `0,0,0,0,2,0,0` | Both `20,21,22,200006` | Nourish `{G}{G}`, payable on both | Native = A0 = priced = segment = 1 |
| gi29 | Both `W1,U2,B1,R1,G4,C0` | Native `0,1,0,0,1,0,0`; priced `0,1,0,0,3,0,0` | Native `26,25,12`; priced `26,25,12,32,27` | Crab Umbra `{U}`, payable on both | Native 1; A0 = priced = segment 0 |

The gi9 alternative reaches the identical strict breakpoint board on every card-name scenario. The engine correctly skipped duplicate continuation scoring; the old Python summarizer's empty-alt-as-loss bug caused its apparent failure. The corrected score table removes it.

In gi29, IDs 32 and 27 are Forests. A0 and preliminary pricing spend both before the Living Wish breakpoint while native leaves them open; the priced board instead carries two extra green floating units. Every one-pip coordinate, every capped pure-color capacity coordinate, and the direct affordability of Crab Umbra tie. One independently replayed oracle option does retain the immediate win, so the payment frontier contains a better choice. The source-price receipt is empty, making this a base A ranking miss. The copied continuation's search sees a real source-layout difference, but this receipt alone does not establish which later activation or plan branch needs those Forests. A final soft rank must value reusable source state and the planned post-Wish line, with copied continuation and held-out checks before a live payer A/B.

Reproduce the exact score table with `python3 scripts/one_payer_frontier_score.py logs/one-payer-study/l2-capacity-alchemist-two.log.gz`. Run `python3 scripts/one_payer_one_pip_guard.py logs/one-payer-study/l2-capacity-alchemist-two.log.gz logs/one-payer-study/l2-capacity-alchemist-two-scores.tsv --capacity` to confirm that even a six-pip pure-color dominance guard chooses the losing priced option in gi29. The manifest, raw receipt, batch summary, full unit log, and earlier exact game traces are saved beside this report.
