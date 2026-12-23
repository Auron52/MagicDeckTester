# Pair candidate gates and matched pairs-off control (2026-12-23)

The broad pair arm in `l2-flex-pair-720-report.md` repairs one Hinata copied-score loss and creates one Gods strict-gated unknown. This default-off follow-up restricts pair generation to payments whose recorded line opens unseen information (`MTG_MANA_L2_STUDY_FLEX_PAIRS_UNSEEN_ONLY=1`), then to such payments with at least six open sources (`MTG_MANA_L2_STUDY_FLEX_PAIR_MIN_SOURCES=6`). Both gates preserve the one-source ranking elsewhere. A pairs-off run uses the same Release binary, 32 threads, manifest, and study flags as the two gated arms.

| arm | pairs tried | pairs replayed | events selecting a pair | copied score differences from pairs off | CPU ms |
|---|---:|---:|---:|---|---:|
| pairs off | 0 | 0 | 0 | control | 3,428,478 |
| unseen only | 2,746 | 1,542 | 26 | Hinata game 17 phase 10 win weight `0 → 0.020833333` | 3,436,598 |
| unseen, at least six sources | 787 | 669 | 12 | the same Hinata improvement | 3,466,132 |

Each arm has 1,560 flex observations and the same 8,063 copied-score keys. Both gated arms have **18/18 byte-identical live `.wins` files** against pairs off. No known/unknown or strict-gate score changes remain; the Gods case has no unseen line and therefore uses the earlier payment. The pairs-off scores also exactly match the preceding one-source study. The CPU totals differ by at most 1.1% between these sequential runs; at this load, they do not resolve the incremental cost of pair generation. The initial 2.13× cross-run comparison in the broad report was confounded, as corrected there.

These results support using an unseen-line gate for candidate quality in this corpus, and show that a six-source bound keeps the one observed gain with fewer candidates. They do not establish a general bound for other boards, nor a live payer improvement. Pair generation and both gates stay study-only and default-off. The batch summaries, compressed raw receipts, score tables, and win files are archived under `l2-flex-pair-{off,unseen,unseen_min6}-720-*`. Release binary SHA-256: `4950d4ecae7e1ad4e3d233a289ccfedb9c4a27e35e2c13e6705849563971c511`.
