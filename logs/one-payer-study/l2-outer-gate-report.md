# Copied-payment replay at the outer bill (2026-12-22)

This is a default-off measurement repair on `wip/one-payer-study-20261222`. `MTG_MANA_L2_STUDY=1` still observes copied applications only. The live payer, one-applier path, ground truth, and shared branch are unchanged.

## Failure and repair

The independent oracle enumerates a payment from `postapply::PayRec::pre`, the board before `TapForCostSharedBody`. The old study replay armed `RealPayScope`, whose safe script was intercepted inside `TapForCostSharedCore`. That was sometimes a different board. On Niv game index 18, phase 7, its one alternative sets aside one red unit without a new tap. The old script saw one colorless float unit and failed. Moving only the copied study hook to `TapForCostShared` made the boundary exact, but the armed hook also suppressed `BatchPrepayMainCasts` before the bill. It still saw the wrong float.

The final study path sets `Hook::safe_outer` only for the two copied alternative replays in `AIEngine::TakeTurn`. The outer payment wrapper serves that script while retaining the payment recorder and Orchard trigger scope. `BatchPrepayMainCasts` temporarily pauses this study hook so the native pre-cast float reaches the bill; ritual and ETB tap-ahead also remain native before the bill. Every other `RealPayScope` caller keeps the existing core interception.

On the Niv repro the script now succeeds with three blue and two red float units, and the strict fields improve from `served=0, payment_equal=0` to `served=1, payment_equal=1, target=1`. `same_draw=0` remains: the alternative reaches that breakpoint with a different hand or library, so this study does not claim an immediate-win comparison for it. The before, outer-only, and final traces are `l2-gate-niv18-trace.log`, `l2-gate-niv18-outer.log`, and `l2-gate-niv18-batchpreserve.log`.

## Fixed six-deck result

The same 240-game manifest, card-name draw support, 16-result frontier, and 64-plan continuation cap were rerun. All six live digests, game averages, 391 scored phases, and 223 phases with alternatives match the prior study corpus. The old and new score tables are `l2-frontier-sixdeck-phase-scores.tsv` and `l2-outer-sixdeck-scores.tsv`.

| Deck | Complete old → new | Strict gate old → new | Capped zero old → new | Live digest |
| --- | ---: | ---: | ---: | --- |
| Alchemist | 2 → 7 | 15 → 10 | 0 → 0 | `70991475a443764f` |
| Elves | 1 → 2 | 2 → 1 | 1 → 1 | `a8780ed96e7c776f` |
| Gods | 54 → 55 | 2 → 1 | 0 → 0 | `195ca345f81e0905` |
| Hinata | 20 → 28 | 18 → 8 | 3 → 5 | `d43204b3323b4c7b` |
| Jumbo | 23 → 33 | 14 → 4 | 0 → 0 | `8d9fac1447827537` |
| Niv | 12 → 20 | 14 → 6 | 0 → 0 | `3cd51559743b492c` |
| **Total** | **112 → 145** | **65 → 30** | **4 → 6** | |

Exactly 33 old strict-gate phases become complete and two become capped-zero; no previously complete phase loses coverage, and none of its arm weights changes. The 37 frontier-limit phases, four missing-scenario phases, and one model-unknown phase stay in those categories. The sole confirmed draw-aware gap remains Hinata gi5 phase 10. Among the 42 phases where N, A0, and preliminary priced are all scored on the new 64-plan table, A0 is better in one and equal in 41; priced is better in one, equal in 40, worse in one. These are observed immediate-win phase comparisons, not game-win estimates. The earlier high-cap receipts are a separate source snapshot and are not silently overlaid onto this rerun.

## Checks and remaining limits

The Release `mtg` and `mtg-test` targets built. All 5,344 unit cases and 3,887,645 assertions passed. Niv gi18 with `MTG_MANA_L2_STUDY=0` has digest `6fe28ffcfcf8e51a`, equal to the traced study-on run. `l2-outer-sixdeck.tsv.gz` reproduces the saved score table exactly with `scripts/one_payer_frontier_score.py`; the saved summary reproduces with `scripts/one_payer_frontier_summarize.py`.

The 30 remaining strict-gate phases need separate treatment of script rejection, changed breakpoint, or changed draw. Six capped-zero phases need larger continuation caps to classify their zero arms. The 37 frontier-limit phases still have unenumerated legal payments. No payer selection or adoption decision follows from this coverage repair.
