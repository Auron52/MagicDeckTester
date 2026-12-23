# Native source-tier ranker study (2026-12-23)

The native payer already has a default-off `MTG_NEEDS_TAP_ORDER` that computes one combined hand and deck demand, then ranks ordinary direct sources by the marginal unmet demand their tap creates. This study temporarily split that scan into named-line, hand/board, and expected-deck tiers. The payer still made one source choice per pip; the ranker neither enumerated payments nor called the independent oracle. The experiment was default off and never changed shared defaults, ground truth, profiles, or references. Its temporary source and `MTG_MANA_L2_NATIVE_*` flags were removed after the negative result.

## Matched play-setting screens

Release, same binary per comparison, `MTG_PGO=0`, 32 batch workers, shipped deck play settings. The original 720-game six-deck corpus and disjoint 480-game corpus were paired by seed and game index. The full tiered arm compared line, then hand/board, then deck harm for ordinary direct sources; it also inherited the older combined-demand harm as a tie-break. All other native payment rungs remained in force.

| Corpus | Native → full tiered win files | Faster / slower / same-turn changed | CPU ms native → tiered | Work units native → tiered |
|---|---:|---:|---:|---:|
| 720 games | 2 changed / 720 | 1 / 0 / 1 | 2,884,045 → 3,054,494 (+5.9%) | 21,652,282 → 21,680,359 |
| Disjoint 480 games | 1 changed / 480 | 0 / 1 / 0 | 1,732,480 → 1,757,484 (+1.4%) | 13,219,996 → 13,078,474 |

The first corpus's NivMizzetCombo seed `3573007`, game index 6, moved T5 → T4. Its trace shows the ranker choosing turn-1 Saprazzan Skerry, then a turn-2 Signet and Generator Servant; native chose turn-1 Island and Brainstorm and developed those pieces later. Hinata seed `2573038`, game index 37, changed its turn-3 line but still won T5. The disjoint corpus's Niv seed `5573019`, game index 18, moved T4 → T5. Across 1,200 games the two turn changes cancel. Both Niv seeds, re-run at d8 with no budget, win T4 with identical off/on play digests; these are play-budget ordering effects, not newly reachable wins.

The older combined-demand flag alone changes only the Hinata same-turn file in the first corpus and has the same Niv T4 → T5 slowdown on the disjoint focused seed. The tier separation creates the Niv faster result, but no net play-setting gain. With combined harm on, all masks that include the line tier preserve the faster and slower Niv pair; hand or deck alone do not create the faster result. With combined harm off, line alone or deck alone avoids the slower seed but loses the faster seed; line+hand and all three retain both changes. None of the seven tier masks gives the focused pair a clean gain.

The rebuilt Release full unit suite passed **5,351 cases / 3,887,729 assertions**. The independent post-apply oracle on the two changed first-corpus games kept both per-game win files identical to the unaudited arm; its only record was an informational `END-FLOAT` on three Niv payments, with no `UNPAYABLE`, `FOREIGN-TAP`, or `DOMINATED` finding. The focused game traces also preserved the per-game win files. Batch aggregate digests and per-game play digests are different quantities; comparisons above use the `.wins` records.

**Decision:** do not keep this local source-tier ranker. The current-line tier needs an actual continuation-payability witness for a complete payment, and the soft tiers need a stronger expected-use estimate than summed pips. The next native-upgrade experiment should compare a bounded set of complete native payments on copied boards, then replay the selected legal payment through the shared payer. It must remain search/real shared and keep the independent oracle only as a checker.

Raw receipts are under `build/scratch/one-payer-study/l2-native-ranker-*`, `l2-native-tier-pair-*`, and `l2-native-no-old-harm-pair-*`. The source was restored after this report; no ranker flag remains in the branch.
