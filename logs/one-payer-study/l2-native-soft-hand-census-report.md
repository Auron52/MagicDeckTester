# Sampled native hand-demand census (2026-12-23)

`MTG_MANA_L2_NATIVE_SOFT_CENSUS=1` is a default-off, count-only observer in the shared payment entry. It samples one in 64 eligible payment calls on named lines and information-breakpoint lines with at most 16 permanents. It copies the board, pays the current bill with the native payer, and tries up to four native replays while holding one baseline-spent ordinary land. A candidate on an exact named line must pass the same ordered-line witness as the baseline. For each surviving complete payment, the observer tests up to four distinct cards already visible in hand as separate future mana bills. It counts a bill as payable, without claiming the spell could legally or profitably be cast at that window. The observer restores work counters and caches; it never chooses the live payment.

| Same-binary Release arm | Sampled calls | Baseline paid / hard-ok | Legal trials / hard-ok | Hand-bill count better / worse / equal | CPU ms off → on | Play files and units |
|---|---:|---:|---:|---:|---:|---|
| Ten-game pilot | 4,247 | 3,212 / 3,206 | 2,320 / 2,315 | 24 / 41 / 2,250 | 10,611 → 10,753 | all 10 equal; 306,563 units each |
| 720-game six-deck corpus | 304,651 | 245,468 / 243,983 | 271,447 / 271,171 | 2,127 / 8,699 / 260,345 | 2,820,920 → 2,991,668 (+6.1%) | all 720 equal; 21,652,282 units each |

The counts include repeated search visits, not distinct opportunities or games improved. The hand score is deliberately narrow: four distinct printed non-X spells, current spell excluded, mana-payable on a copied post-payment board. It does not model the search's planned hold, legal targets, card impact, or deck draws. The split is enough to show that some complete legal payments preserve more visible hand options, but it does not justify a selector. The next study measures deck-weighted demand only from the remaining library composition, independent of its hidden order. Any later selector must preserve the hard current line and be shared by search, real apply, viewer, and non-clairvoyant play.

The full Release unit suite passed (5,351/5,351). Raw receipts: `build/scratch/one-payer-study/l2-native-soft-{ten,720}-{off,on}/`.
