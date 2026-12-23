# Same-payer flex probe on a third seed block (2026-12-23)

The six-deck, 240-game cohort in `l2-flex-third-240.json` uses a new seed block starting at 3,573,001, disjoint from the fixed and held-out blocks. The study-on run used the same full card-name draws, frontier 16, copied-continuation cap 64, stop-at-win, source tax 1, and default-off `PRICED_FLEX` arm as `l2-flex-480-report.md`. A separate study-disabled replay on the same Release binary has **6/6 identical job digests and 6/6 byte-identical 40-game `.wins` files**. No live payer changed.

The copied score table has 382 first-breakpoint phases. The flex arm is present on 352; 335 have complete strict native/flex scores. All 335 tie native, with a win-weight sum of 15.674320 on each arm. The 83 phases with a nonoverflow, modeled oracle frontier and complete native, priced segment, and flex scores also tie at 3.000000 each.

Across all 110 phases with complete strict native, segment, and flex scores, native and flex each sum to **8.938776**, versus **8.244898** for segment. Flex is better than segment on two phases and equal on 108, with no worse phase:

| Phase | Native | Segment | Flex | Copy-only source held by flex |
| --- | ---: | ---: | ---: | --- |
| Hinata gi29 phase7 | 0.163265 | 0.081633 | 0.163265 | source #10 |
| Niv gi39 phase7 | 0.775510 | 0.163265 | 0.775510 | source #11 |

Both phases have complete strict copied scores but overflow the 16-option independent oracle frontier, so they are evidence of the payer arm's local continuation result without a complete oracle upper bound. The 17 native/flex paired phases with incomplete copied weight and 30 phases without a flex row are outside the 335-phase comparison. This is still an offline immediate-win probe, not a live game-win comparison. The ranking only models one later bill at a time plus separate color capacities; multi-cast demand remains an open design question.

Together with `l2-flex-480-report.md`, the three seed blocks contain 327 complete strict segment/flex phase pairs. Flex improves five and worsens none of those pairs. The fresh block adds two rescued overflowed-frontier phases; it does not remove the previously reported held-out Hinata gi17 loss that flex shares with segment. The one-applier adoption decision remains separate.

The batch summaries, score table, compressed raw receipt, and both sets of `.wins` files are archived beside this report. Reproduce the study-on run with `l2-flex-third-240.json` and `MTG_MANA_L2_STUDY=1 MTG_MANA_L2_STUDY_FULL_DRAWS=1 MTG_MANA_L2_STUDY_FRONTIER_MAX=16 MTG_MANA_L2_STUDY_CONT_CAP=64 MTG_MANA_L2_STUDY_STOP_AT_WIN=1 MTG_MANA_L2_STUDY_SOURCE_TAX=1 MTG_MANA_L2_STUDY_FLEX=1`, and score with `python3 scripts/one_payer_frontier_score.py`. Reproduce the control with `MTG_MANA_L2_STUDY=0 MTG_MANA_L2_STUDY_FLEX=0`.
