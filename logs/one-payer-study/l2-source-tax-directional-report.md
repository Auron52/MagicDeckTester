# Source tax with the recorded line (2026-12-23)

`MTG_MANA_L2_STUDY_SOURCE_TAX` is a default-off, copy-only probe. It adds a small soft price to consuming every currently untapped owned land or creature in A's resource solver. It never changes the live payer. Four pinned games contain the two directional fixed phases and two directional held-out phases from the corrected score tables. Full card-name draws, a 16-option payment frontier, and a 30,000-plan continuation cap were used. The four live digests are identical at tax 0, 1, 20, and 100.

| Phase | Native win weight | Priced bill at tax 0 / 1 / 20 / 100 | Priced full line at tax 0 / 1 / 20 / 100 | Priced segment at tax 0 / 1 / 20 / 100 |
| --- | ---: | --- | --- | --- |
| Fixed Hinata gi5 phase10 | 0.085106 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Fixed Niv gi32 phase7 | 0.020408 | 1 / 1 / 1 / 1 | 1 / 1 / 1 / 1 | 1 / 1 / 1 / 1 |
| Held-out Hinata gi37 phase10 | 0.212766 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Held-out Alchemist gi29 phase9 | 1 | 0 / 0 / 0 / 0 | 0 / 1 / 1 / 1 | 0 / 0 / 0 / 0 |

The Alchemist line after Living Wish already contains Crab Umbra's `{U}` bill (`line_owed={1}{U}{G}` including Wish's `{1}{G}`). With tax 1, the full-line query holds `{U}` and recovers the copied immediate win; the ordered full-sequence query does too. A bare bill has no hard line hold, and its priced board loses a blue unit of residual capacity despite preserving the two Forests. The segment query truncates at the Wish breakpoint (`modeled_actions=1`, `line_held=0`) and also loses. Thus a flat source preference alone does not solve this case: the *known* planned demand must precede the soft preference. Larger uniform taxes do not improve any of the four directional outcomes.

The result supports refining the segment boundary for a known tutor, then measuring that refinement on complete fixed and held-out cohorts. It does not support shipping a uniform source tax or the untruncated full-line arm. The hard line can cross a genuinely unknown draw, which is inappropriate for nonclairvoyant play.

Reproduce with `l2-source-tax-directional.json` and `MTG_MANA_L2_STUDY=1 MTG_MANA_L2_STUDY_FULL_DRAWS=1 MTG_MANA_L2_STUDY_FRONTIER_MAX=16 MTG_MANA_L2_STUDY_CONT_CAP=30000 MTG_MANA_L2_STUDY_SOURCE_TAX=<0|1|20|100>`. Score each receipt with `scripts/one_payer_frontier_score.py`. The manifests, receipts, score tables, and live batch summaries are archived beside this report.
