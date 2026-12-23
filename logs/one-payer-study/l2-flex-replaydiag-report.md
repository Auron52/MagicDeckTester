# Model-payable but unreplayed payment diagnosis (2026-12-23)

The three seed blocks' copied score tables contain first-breakpoint phases where `PRICED_FLEX` has a model-payable verdict but no independently replayed first payment. The default-off study receipt now records its script shape and replay rejection reason. `l2-flex-replaydiag-pinned.json` isolates all 16 such first-payment events in their original games, with the original seed, game index, deck profile, and budget. All **16/16** pinned `.wins` records exactly match their source 40-game cohort records.

| Cause | Events | Concrete receipt |
| --- | ---: | --- |
| Single payment event with a different cost label | 9 Niv | Recorded bill `{1}{U}{U}{R}{R}`, sole script event `what={U}{U}{R}{R}`; the first-event identity guard rejects it before an independent payment replay. |
| A preceding tap-ahead event | 5 Hinata | Script has three events and begins `what=tap-ahead`, so its first event is not the recorded `{X}{U}{U}` bill. |
| Independent payment replay refuses the script | 2 Jumbo | One `step 0` script event passes the identity guard, but `ReplayPaymentOption` returns false on boards with reserved Aura hosts #18 and #23. |

These are distinct from the resource model's explicit `Unmodeled` reasons, particularly Reality Spasm's untap ritual, and from the 64-plan copied continuation cap. The Niv case admits a narrow next test: for a *single* non-engine, non-failed script event, attempt the independent replay against the actual recorded bill even if its `what` label differs, and accept the candidate only if that replay pays legally. The Hinata tap-ahead sequence and Jumbo reserved-host refusals need their own model/replay treatment; this diagnostic changes no payer behavior.

The pinned manifest, batch summary, and compressed raw receipt are archived beside this report. Reproduce with `MTG_MANA_L2_STUDY=1 MTG_MANA_L2_STUDY_FULL_DRAWS=1 MTG_MANA_L2_STUDY_FRONTIER_MAX=16 MTG_MANA_L2_STUDY_CONT_CAP=64 MTG_MANA_L2_STUDY_STOP_AT_WIN=1 MTG_MANA_L2_STUDY_SOURCE_TAX=1 MTG_MANA_L2_STUDY_FLEX=1 MTG_MANA_L2_STUDY_FLEX_MAX=8`.
