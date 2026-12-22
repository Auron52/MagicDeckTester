# Cost of exact scenario-ranked payment (2026-12-22)

The final fixed-corpus study has 154 phases with complete legal-payment frontiers and conclusive immediate-win statuses for every offered option and library card name. On those **same phases**, `scripts/one_payer_scenario_cost.py` overlays the final receipts and sums the native plus oracle continuation-scoring calls needed to rank every payment by expected immediate-win weight. It compares that measured work with the A0 and preliminary priced first-bill solve times.

| Work per phase | Median | P95 | Maximum | Sum over 154 phases |
| --- | ---: | ---: | ---: | ---: |
| A0 solve | 59 µs | 87 µs | 159 µs | 9 ms |
| Preliminary priced solve | 198 µs | 441 µs | 1.063 ms | 35 ms |
| Exact scenario continuation scores | 2.939 ms | 362.782 ms | 507.090 s | 528.781 s |

The exact row is a **lower bound on the work of an exact scenario selector**. It omits oracle frontier enumeration, copying/replaying each payment to the breakpoint, and A0/priced candidates. A positive stop-at-win score exits early, so those targeted rows measure the cheaper binary objective. The 154-phase set excludes 69 incomplete alternative phases, which may be harder. The heavy tail is Hinata gi6 phase 12 (507.090 s of summed scoring calls); Hinata gi37 phase 12 takes 15.432 s. The median is already about 15 times the preliminary priced solve on this complete-phase set. Direct exact scenario ranking is therefore an offline bound and diagnosis, not a practical per-decision live payer at the measured cost.

This cost does not invalidate the expected-use ranking: it identifies what a bounded approximation must capture. The current one-card marginal source prices miss Hinata gi5's best fixed payment, while A0 loses three all-card Hinata phases. The next candidate should preserve hard current-line demand and use visible hand/intent plus deck-weighted scenarios to price **the actual postpayment flexibility** at a bounded cost; the independent oracle remains the legality checker. The user-owned one-applier adoption decision is separate.

Reproduce the table with:

```sh
python3 scripts/one_payer_scenario_cost.py \
  logs/one-payer-study/l2-final-resolved-scores.tsv \
  logs/one-payer-study/l2-outer-sixdeck.tsv.gz \
  logs/one-payer-study/l2-library-align-11.tsv.gz \
  logs/one-payer-study/l2-outer-cap.tsv.gz \
  logs/one-payer-study/l2-outer-niv19-cap.tsv.gz \
  logs/one-payer-study/l2-library-niv7-cap.tsv.gz
```

The exact machine-readable output is `l2-scenario-cost-summary.tsv`. Each time is elapsed microseconds measured around the study call; the exact row is the sum of those calls per phase, and a parallel implementation could reduce wall time at additional cores.
