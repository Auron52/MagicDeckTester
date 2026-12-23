# Copied payment replay after tap-ahead (2026-12-23)

The payment recorder snapshots the board inside `TapForCostShared`, after a cast's tap-ahead step. For a modeled Hinata untap-ritual line, the resource solver's certificate starts with `tap-ahead`, then lists the cast payment. Replaying the first event on that snapshot repeats an already completed step. The default-off, copy-only `MTG_MANA_L2_STUDY_AFTER_TAPAHEAD=1` arm instead tries certificate event 1 when event 0 is `tap-ahead`. The independent mana oracle must still replay event 1 against the **actual recorded bill** on the recorded prepayment board. The live payer is unchanged.

## Pinned and pooled checks

With `MTG_MANA_L2_STUDY_SINGLE_EVENT_REPLAY=1` also enabled, the 16 pinned games from `l2-flex-replaydiag-pinned.json` have byte-identical live `.wins` records to the previous single-event probe. All five pinned Hinata tap-ahead first-payment events change from `replay=0` to `replay=1`; each replayed postpayment board equals the native board. Four gain `PRICED_FLEX` copied score rows, each equal to the native row. The fifth has no scored first-breakpoint row. The nine Niv single-event cases and two Jumbo reserved-host refusals keep their prior outcomes.

The pooled `l2-flex-single-event-720.json` corpus has 18 jobs, 720 games. All 18 live `.wins` files are byte-identical to the previous study. Its 1,560 `l2-priced-flex` event keys are unchanged. Exactly eight Hinata events now replay: the five pinned first-payment events plus three later-breakpoint events. All eight replayed boards equal the native postpayment board. No other event changes replay verdict, taps, source hold, or soft ranking. The score table changes from 8,057 to 8,061 rows: four new Hinata `PRICED_FLEX` rows, zero removed rows, and **zero changes to existing rows**. Two new rows are complete and conclusive; two carry unknown weight. All four have the same known and win weight as native at their phase.

| Hinata seed block / game / phase | Native win weight | Flex win weight | Unknown weight |
|---|---:|---:|---:|
| 1569001 / 4 / 7 | 0.729167 | 0.729167 | 0 |
| 2573001 / 24 / 11 | 0.568182 | 0.568182 | 0.431818 |
| 3573001 / 22 / 7 | 0.375000 | 0.375000 | 0.583333 |
| 3573001 / 4 / 9 | 1.000000 | 1.000000 | 0 |

This closes a certificate-to-recorder alignment gap in the copied study. It does not establish a superior payer: the newly replayed options equal the native payment, and the Jumbo reserved-host events remain refused by independent replay. No shipped payment, default, ground truth, profile, or reference changed.

## Receipt

The pinned and pooled batch summaries, copied score tables, compressed raw receipts, and per-game win records are archived beside this report under `l2-flex-after-tapahead-*`. Reproduce from the respective manifests with `MTG_MANA_L2_STUDY=1 MTG_MANA_L2_STUDY_FULL_DRAWS=1 MTG_MANA_L2_STUDY_FRONTIER_MAX=16 MTG_MANA_L2_STUDY_CONT_CAP=64 MTG_MANA_L2_STUDY_STOP_AT_WIN=1 MTG_MANA_L2_STUDY_SOURCE_TAX=1 MTG_MANA_L2_STUDY_FLEX=1 MTG_MANA_L2_STUDY_FLEX_MAX=8 MTG_MANA_L2_STUDY_SINGLE_EVENT_REPLAY=1 MTG_MANA_L2_STUDY_AFTER_TAPAHEAD=1`. The Release binary SHA-256 was `7308a58bf98bbc5596f74d094031b1f1f59465b22e75809a2e27cd2f899cbc61`.
