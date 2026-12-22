# Offline one-pip dominance guard (2026-12-22)

The full residual spectrum can be reduced to a six-bit question on each post-payment board: can A pay one W, U, B, R, G, or C immediately? The offline selector uses the already engine-replayed `PRICED_BILL` option unless native supports every color the priced board supports and at least one more. An unknown coordinate excludes the comparison. This is a counterfactual choice over saved copied-continuation scores; it has not changed the engine or live play.

On the fixed 240-game six-deck corpus, 145 changed first-payment options have a residual receipt. One receipt has unknown coordinates. The six-bit selector chooses native in 39 of the remaining 144 and pricing in 105. Of these, **84 phases** have full known native, `PRICED_BILL`, and `PRICED_SEGMENT` score weight with no frontier overflow or unmodeled flag. The immediate-win probability sums across those same 84 phases are:

| Choice | Sum |
| --- | ---: |
| Native | 5.012761 |
| Preliminary pricing | 5.907246 |
| One-pip guard | 5.992353 |

The guard chooses native for 19 of the 84 scored phases. It avoids the observed Hinata gi5 phase10 priced loss (4/47 draws) and retains the Niv gi32 phase7 priced gain (48/49 draws). No other phase in this fully known, nonoverflow set has a nonzero native-versus-priced difference. The earlier Niv gi6 apparent loss was an identical-board scoring artifact. Hinata gi11 phase14 still loses with pricing, but its frontier overflows, so it remains outside this sum.

This is an in-sample diagnostic, with only two directional nonoverflow score witnesses. The one-pip vector ignores the quantity beyond one, simultaneous multi-color demand, card intent, and future source changes. It asks twelve A queries per changed option. It is not evidence to adopt a new payer or to change the one-applier decision.

## Timed copy-only probe

The study branch now runs exactly those twelve one-pip queries after replaying a changed `PRICED_BILL` option. The full Release unit suite passed **5,347 cases / 3,887,679 assertions**. On the same 240-game corpus, all six live win files and all **2,415** copied-score rows are byte-identical to the previous segment run. The 174 timed receipts have **45 µs median**, **85 µs p95**, and **776 µs maximum** for both post-payment boards together. First-payment receipts alone have **44 µs median** and **78 µs p95**. This is the direct diagnostic span, not a measured live payer cost. The one-pip vectors reproduce the offline selector's counts and score sums above.

Reproduce the counts and score sums with `python3 scripts/one_payer_one_pip_guard.py logs/one-payer-study/l2-residual-sixdeck.log.gz logs/one-payer-study/l2-segment-sixdeck-scores.tsv`.

The timed one-pip receipt is `l2-one-pip-sixdeck.log.gz`; running the same command with that receipt gives the same answer. `python3 scripts/one_payer_frontier_score.py logs/one-payer-study/l2-one-pip-sixdeck.log.gz` reproduces `l2-segment-sixdeck-scores.tsv` byte-for-byte. The batch summary, focused Hinata replay, and full unit log are archived beside this report.
