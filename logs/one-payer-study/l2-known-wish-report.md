# Known-Wish line segment (2026-12-23)

This study adds `PRICED_KNOWN`, a copy-only arm that models the chosen current-line cast sequence through a sideboard Wish. Ordinary draw breakpoints still truncate the sequence as in `PRICED_SEGMENT`. The arm is only emitted when the recorded line contains such a Wish. It runs with the default-off source tax of 1 from `l2-source-tax-directional-report.md`; neither feature changes the live payer.

The clean pooled Release run used 12 jobs, six decks, two 40-game seed cohorts, full card-name draws, a 16-option payment frontier, and a 64-plan copied-continuation cap. All 12 live digests matched `l2-source-state-480-batch.log`. It emitted 14 Wish-phase candidate rows, all in Accomplished Alchemist. Twelve had complete, nonoverflow scores for both `PRICED_KNOWN` and `PRICED_SEGMENT`; one overflowed and one had no segment option. The only directional difference was held-out gi29 phase9: segment 0, known-Wish 1. The new arm models both Living Wish `{1}{G}` and the already planned Crab Umbra `{U}`; the existing segment stops after Wish and drops the later bill. The copied known-Wish continuation wins on every card-name draw in that phase.

On the archived conclusive first-phase set, 83 of 84 fixed and 82 of 83 held-out phases have a complete new join. The two missing Niv phases have native score 0 and no new priced option. Sums on the joined phases are:

| Cohort | Native | Priced segment, tax 1 | Priced known-Wish, tax 1 |
| --- | ---: | ---: | ---: |
| Fixed, 83 phases | 5.012761 | 5.907246 | 5.907246 |
| Held-out, 82 phases | 6.495375 | 5.282609 | 6.282609 |

The fixed Niv gi32 gain (+0.979592 over native) remains; fixed Hinata gi5 loses 0.085106. Held-out Alchemist gi29 is rescued, while held-out Hinata gi37 still loses 0.212766. A known tutor boundary plus a small source preference resolves the Alchemist case, but the priced payer remains below native on the scored held-out set. These are sums over selected copied breakpoint phases, not game-win rates or a live A/B. No payer adoption or shared setting change follows from this study.

Reproduce from `l2-known-wish-480.json` with `MTG_MANA_L2_STUDY=1 MTG_MANA_L2_STUDY_FULL_DRAWS=1 MTG_MANA_L2_STUDY_FRONTIER_MAX=16 MTG_MANA_L2_STUDY_CONT_CAP=64 MTG_MANA_L2_STUDY_STOP_AT_WIN=1 MTG_MANA_L2_STUDY_SOURCE_TAX=1`; score the raw receipt with `python3 scripts/one_payer_frontier_score.py l2-known-wish-480-study.log.gz`. The manifest, receipt, score table, batch summary, and build log are archived beside this report. The next payer candidate needs a general residual-flexibility objective that prevents the Hinata capacity losses without discarding Niv's gain; the exact source-preservation guard remains offline evidence only.
