# Single-payer study checkpoint (2026-12-23)

The one-applier source and independent oracle correction are ready for the **separate user adoption decision** on `wip/one-applier-20261221`; see `logs/one-applier/step5-adoption-report.md` there. No shared branch, default, ground truth, profile, or reference changed during this payer study. The payer work below is on `wip/one-payer-study-20261222` and changes copied observations only.

## What the study has established

- A's ordered resource model can pay many recorded current-line sequences, but its coverage is incomplete. The six-deck screen initially found 25 later-cast refusals despite a payable current bill. Releasing the temporarily reserved Aura host between casts resolved 17, including Jumbo game 1's `Overgrowth → Surrak and Goreclaw → Green Sun's Zenith`; the old diagnosis in `l2-sequence-sixdeck-report.md` is superseded by `l2-reserved-host-report.md`. The separate first-payment Aura-host timing bug has also been fixed and independently replayed (`l2-jumbo-hostfix-report.md`). Of the eight remaining ordered refusals, seven recorded continuations differ from execution. Jumbo game 6's `Green Sun's Zenith X=1 → Finale of Devastation X=1` is the remaining realized line: the tutor fetches Arbor Elf, which is equipped with Lightning Greaves before the later bill. The static model omits that fetched source (`l2-remaining-sequence-audit.md`).
- The base source-price estimate can lose complete copied Hinata wins. One-source exclusions restore two earlier directional losses, but miss held-out game 17 because every candidate leaves Mountain #31 open. Two-source exclusion finds a legal Mountain-tapping payment; a pair gate on unseen lines with at least six open sources retains the observed gain without a copied-score loss in 720 games (`l2-flex-pair-gates-720-report.md`).
- Source-price perturbation also generates the game 17 payment, but its normal ranker misses that gain and loses a copied win on game 31. The price sweep is not a viable ranked arm (`l2-flex-price-720-report.md`).
- The model originally skipped X-cost cards in future hand/deck demands. Adding X=1 everywhere improved some bare priced Hinata payments in 720 games but lost two bare priced wins on disjoint fresh seeds. Separating X=1 ranking from the base source-price ledger removes those losses (`l2-flex-x1-fresh-480-report.md`, `l2-x1-rankonly-corpora-report.md`).
- A fixed sequence that crosses a battlefield tutor cannot be proved payable or unpayable without the fetched creature and its enter effects. The resource model now reports `Unmodeled` there, and the segment study cuts at the tutor even when the payer's `line_opens_unseen` flag is false. In 720 games, 22 Jumbo fixed-sequence verdicts became unknown, all 18 live win files and every flex score row stayed equal, and four zero-win fixed-sequence score rows disappeared (`l2-tutor-boundary-report.md`).

## Current best copied arm

Flags: `MTG_MANA_L2_STUDY=1`, `FULL_DRAWS=1`, `FRONTIER_MAX=16`, `CONT_CAP=64`, `STOP_AT_WIN=1`, `SOURCE_TAX=1`, `FLEX=1`, `FLEX_MAX=8`, `SINGLE_EVENT_REPLAY=1`, `AFTER_TAPAHEAD=1`, `PLANNED_HOLD=1`, `FLEX_PAIRS=1`, `FLEX_PAIRS_UNSEEN_ONLY=1`, `FLEX_PAIR_MIN_SOURCES=6`, `X1_SCENARIOS=1`, `X1_RANK_ONLY=1`, `FLEX_COLOR_DEMAND=1` (all prefixed `MTG_MANA_L2_STUDY_`). It asks the resource solver for legal source variants, checks each first payment with an independent engine replay, and ranks planned one-cast, hand one-cast, deck one-cast, partial deck-colored demand, then residual capacity. The independent oracle proposes no candidate.

The 720-game original corpus has one flex copied-score improvement, fixed Hinata game 5 `0.085106 → 0.170213`, matching its best offered oracle option, and no other score change. The disjoint 480-game corpus has no score changes. All 30 live win files match their controls. Every non-flex priced payment receipt matches baseline across both corpora. These are **copied immediate-win scores**, not a live payer A/B or a game win-rate improvement.

## Next gates

1. Build a prepayment option interface and a default-off live-path prototype. The current scorer chooses from a postpayment receipt; the live candidate must be computed before native pays and served by the existing safe hook. Keep the tutor replan boundary and the independent oracle. Compare with native at shipped play settings, including viewer and non-clairvoyant behavior.
2. Model a known fetched creature's mana effect only if a hard line across the tutor becomes necessary. The current static fixed-sequence model honestly reports `Unmodeled`; its segment policy replans after the tutor.
3. Measure cost on matched workloads and keep the soft demand ranking bounded. Exact scenario continuation ranking is an offline bound, with a heavy tail (`l2-scenario-cost-report.md`).

The one-applier adoption review and the choice of native-upgraded versus A-core as the single payer remain distinct decisions.
