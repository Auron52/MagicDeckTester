# Same-payer residual-flexibility probe: four directional phases (2026-12-23)

`MTG_MANA_L2_STUDY_FLEX=1` enables a default-off, copy-only arm. It asks the resource solver for the recorded hard cast segment with each of up to eight currently open sources held untapped in turn. It ranks independently replayed legal options by visible hand bill payability, then deck-weighted bill payability, then the sum of six separate pure-color residual capacities (each capped at six). A chosen sideboard Wish target remains a known part of the hard segment; an unknown draw still ends it. The live payer, search, and mana oracle are unchanged. The oracle replays a model payment only to check the copy; it never proposes the option.

The four pinned games in `l2-source-tax-directional.json` used full card-name draws, a 16-option oracle frontier, a 64-plan copied-continuation cap with stop-at-win, and source tax 1. All four live digests exactly match `build/scratch/one-payer-study/l2-source-tax1-directional-batch.log`. The relevant phase scores are complete, nonoverflow copied win weights:

| Phase | Native | Priced segment | Known Wish | Flex |
| --- | ---: | ---: | ---: | ---: |
| Fixed Hinata gi5 phase10 | 0.085106 | 0 | — | 0.085106 |
| Fixed Niv gi32 phase7 | 0.020408 | 1 | — | 1 |
| Held-out Hinata gi37 phase10 | 0.212766 | 0 | — | 0.212766 |
| Held-out Alchemist gi29 phase9 | 1 | 0 | 1 | 1 |

For fixed Hinata, holding Ornithopter of Paradise #38 makes the solver choose the native postpayment board; for held-out Hinata, holding Cascade Bluffs #1 does the same. The Niv priced gain remains. The Alchemist arm holds the known Wish line and retains its win. All four effects are selected from the resource solver's own legal variants without comparing against the native board during selection. The broad fixed and held-out cohort is the next gate; these four selected phases alone do not justify a live payer change.

Reproduce with `l2-source-tax-directional.json` and `MTG_MANA_L2_STUDY=1 MTG_MANA_L2_STUDY_FULL_DRAWS=1 MTG_MANA_L2_STUDY_FRONTIER_MAX=16 MTG_MANA_L2_STUDY_CONT_CAP=64 MTG_MANA_L2_STUDY_STOP_AT_WIN=1 MTG_MANA_L2_STUDY_SOURCE_TAX=1 MTG_MANA_L2_STUDY_FLEX=1`. The batch summary, copied score table, and compressed raw receipt are archived beside this report.
