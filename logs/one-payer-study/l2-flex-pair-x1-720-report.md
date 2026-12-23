# X=1 soft demands with the gated pair candidate set (2026-12-23)

The copied payer study previously skipped every X-cost card when estimating future hand and deck payability. The two pinned Hinata phases each skipped 11 such cards. `MTG_MANA_L2_STUDY_X1_SCENARIOS=1` is a default-off probe that prices a printed X spell at its X=1 mana bill for **soft one-cast demands only**; it does not change the current hard bill, a planned cast, or live play. Two 720-game arms use the prior unseen-line, six-open-source pair gate: X=1 alone, and X=1 plus the default-off deck-colored-demand tie-break. Both are compared with `l2-flex-pair-gates-720-report.md`'s gated, X-skipping baseline.

Both X=1 arms have **18/18 byte-identical live `.wins` files** against the baseline. Across 1,560 flex observations they add 910 hand and 4,993 deck X-card occurrences to soft demands, try 787 source pairs, independently replay 669, and select a pair in 12 events. The independently scored tables have 8,059 rows versus 8,063 before X=1: at Hinata seed block 3573001 game 27 phase 9, the four bare priced arms now choose the same Mountain payment as flex, so the scorer deduplicates their formerly separate rows.

| Copied phase | X-skipping gated pair | X=1 gated pair | X=1 plus colored demand | Native |
|---|---:|---:|---:|---:|
| Held-out Hinata block 2573001 game 17 phase 10, flex | 0.020833 | 0.020833 | 0.020833 | 0.020833 |
| Fixed Hinata block 1569001 game 5 phase 10, flex | 0.085106 | 0.085106 | **0.170213** | 0.085106 |
| Held-out Hinata block 2573001 game 37 phase 10, bare priced arms | 0 | **0.212766** | **0.212766** | 0.212766 |
| Held-out Hinata block 2573001 game 31 phase 9, flex | 1 | 1 | 1 | 0 |

The fixed game 5 score is complete, nonoverflow, and equals the best offered independent-oracle option (0.170213). The combined arm selects a one-source variant tapping Ornithopter of Paradise #38 and Izzet Boilerworks #24; its hand and whole-card deck scores tie the earlier flex choice, while the deck-colored-demand tier favors it despite a lower unweighted capacity sum. X=1 alone shifts the four bare priced views on game 37 to the winning payment but does not change flex there. Across every common score key, those four gains and the game 5 flex gain are the only differences from the X-skipping baseline; there is no copied score loss. The two pinned cases show why candidate generation and ranking must be tested together: X=1 plus colored demand repairs game 17 when the source-price candidate is available, but the source-price sweep still loses game 31; the gated pair arm keeps both wins.

The result is promising **copied-payment evidence**, not a live payer A/B. X=1 is a coarse bill proxy: target-dependent reductions and the value of larger X are not represented. The combined arm remains default-off pending fresh-seed and live-path gates. Raw receipts, score tables, batch summaries, and win files are archived under `l2-flex-pair-{x1_only,x1_color}-720-*`; eight pinned price/pair receipts are under `l2-hinata-x1-pins/`. Release binary SHA-256: `d1fddefdcd8ed54570e96512a4881dbe90af91eca222b9c172453a62b4ada46c`.
