# Prepayment flex option probe (2026-12-23)

**Cost correction:** the 11.4% CPU delta below included chooser calls during copied
alternative replays. `l2-prepay-cost-report.md` measures the corrected observer on
real payments only. The option-parity and live-result findings below still hold.

`MTG_MANA_L2_STUDY_PREPAY_PROBE=1` is a default-off, copied observer. On each recorded real outer payment, it builds the same flex candidate from the board, bill, cast line, and paying context **before native pays**. The choice runs under `CopyApplyIsolation`; no candidate is served to live play. At the first bill of a recorded breakpoint, the existing postpayment study computes its option separately, and both options are independently replayed from the same prepayment board. The observer and recorder share the same outer-payment guard, so the prepayment callback covers every recorded first bill. The post board is not read by the prepayment chooser.

The focused unit compares prepayment and postpayment options with deliberately different native post boards. The rebuilt Release `mtg-test` target passed **18 one-payer study cases / 226 assertions**. A ten-game, six-deck pinned manifest first found 24 available options with equal replayed boards and six absent on both sides; 10/10 live win files and all 164 copied score rows matched its same-binary probe-off control.

The matched 720-game, 18-job Release corpus used `l2-flex-single-event-720.json` and the best copied-arm flags in `docs/design/one-payer-study-checkpoint-2026-12-23.md`. It produced **1,560** first-bill pairs: **1,408** had options on both sides, both legal on independent replay and with the same resulting board; **152** had no option on either side. There were zero availability or board mismatches. Probe on/off had identical **18/18 live win files**, **8,059/8,059 copied score rows**, and all 1,560 bill, segment, and flex receipt bodies apart from elapsed time. These are copied payments, not a live payer A/B.

The same-binary 720-game CPU sum was **3,402,055 ms off** and **3,789,375 ms on**, a **1.1138×** ratio (+11.4%) on this already instrumented study. The ten-game paired run was 11,567 vs 12,435 CPU ms (+7.5%). These whole-batch deltas include the callback, copied solver queries, replay and logging; they do not isolate cost per candidate or predict a shared rollout payer's cost. The flag remains default-off. The next cost gate is a prepayment-only timing distribution and a bounded candidate path before trying to serve an option through the safe payment hook.

The raw on/off 720-game receipts, score tables, batch summaries, and win files are archived as `l2-prepayment-720-{on,off}-*`; the ten-game manifest and on/off receipts are `l2-prepayment-ten*`, with `l2-prepayment-unit.log` beside this report. Release binary SHA-256: `c9227faeea0a7a7e1a274ca50ec3a45bb68ff18aa61ed356783761ee6bfb9930`. No shared defaults, ground truth, profiles, or references changed.
