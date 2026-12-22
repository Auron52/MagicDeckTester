# Residual color capacity after a priced payment (2026-12-22)

The default-off `PRICED_BILL` study now records a read-only residual vector after strict engine replay of a changed first-payment option. For each of W, U, B, R, G, and C, the vector asks A for the largest pure-color bill payable immediately from the copied post-payment board, capped at six mana. A `?` marks an `Unmodeled` or capped query before the next unit was established. These coordinates measure *separate* possibilities, not a simultaneously payable six-color bill. They are a diagnostic; the live payer and copied continuation scoring do not read them.

The concrete Hinata gi5 phase10 miss motivated the probe. After paying for Soulfire Eruption, native has `W1,U1,B1,R2,G1,C0` with one red floating; preliminary pricing has `W0,U1,B0,R1,G0,C0` with no red floating. The priced option taps Ornithopter of Paradise and Cascade Bluffs, leaving the Izzet Boilerworks that its source-price estimate values highly. Native preserves more immediate capacity in every coordinate. On complete copied card-name scenarios, native and A0 each find an immediate win on 4/47 draws; `PRICED_BILL` finds 0/47. The fixed best oracle option finds 8/47. The live exact-game trace still wins, so this is a payment-choice witness, not a 240-game win-rate effect.

## Fixed-corpus screen

The Release unit suite passed **5,347 cases / 3,887,679 assertions**. The same 240-game six-deck study corpus ran with full draws, frontier limit 16, and continuation cap 64. All six live win files are byte-identical to the previous `PRICED_SEGMENT` run, and all **2,415** score rows reproduced byte-for-byte. The added diagnostic produces 174 rows, of which 145 are at the first payment of a phase (`bp=0`):

| First-payment vector relation | Phases |
| --- | ---: |
| Equal within the cap | 72 |
| Native weakly dominates, with at least one larger coordinate | 51 |
| Priced weakly dominates, with at least one larger coordinate | 4 |
| Mixed advantages | 17 |
| Unknown coordinate | 1 |

The two nonzero, nonoverflow, fully scored native-versus-priced differences with a first-payment vector show the direction clearly. Hinata gi5 phase10: native dominates and pricing loses **0.085106** immediate-win weight. Niv gi32 phase7: priced `W0,U1,B0,R0,G0,C0` dominates native's all-zero vector; pricing gains **0.979592**. Other observed fully scored comparisons tie. Hinata gi11 phase14 also favors native on scored outcomes, but its frontier overflow makes that result incomplete. The earlier Niv gi6 apparent loss was a score-table artifact: native and priced reach the same breakpoint board, so the skipped duplicate continuation must inherit native's score.

This supports studying a dominance guard before a priced alternative is selected. It does not prove a live ranking rule: the coordinates are independently maximized, capped at six, and expensive to compute; unknowns and later replan decisions remain. A same-hand printed-cost potential estimate is equal (430) for native and priced in Hinata gi5 despite the residual difference. The next candidate should measure residual flexibility cheaply and preserve the Niv gi32 gain while avoiding the Hinata regression, then pass the copied continuation and live A/B gates.

Reproduce the score table with `python3 scripts/one_payer_frontier_score.py logs/one-payer-study/l2-residual-sixdeck.log.gz`; it matches `l2-segment-sixdeck-scores.tsv`. The compressed full receipt, six-deck batch summary, focused Hinata replay, and unit log are saved beside this report.
