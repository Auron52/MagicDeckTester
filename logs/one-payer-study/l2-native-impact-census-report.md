# Provider-ranked native deck-demand census (2026-12-23)

`MTG_MANA_L2_NATIVE_SOFT_IMPACT=1` is a default-off arm of the sampled, count-only soft observer. It weights each remaining-library card name by its copy count times `DecisionProvider::SituationalCardRank` on the **prepayment** state, then probes the four largest weights as future mana bills. It admits X spells with a minimum X=1 bill proxy. The six-deck screen's rank paths use hand, board, and card identity, not hidden library order: Hinata has an explicit combo-piece and duplicate ranking; Niv has a hand/board role census; the remaining tested decks use the generic card/land keep rule. The observer still selects no live payment.

| Same-binary Release, soft and pair observers on in both arms | Pair candidates better than best baseline or single | Sites with one | CPU ms impact-off → impact-on | Play files and work units |
|---|---:|---:|---:|---|
| Ten-game pilot | 0 → 0 | 0 → 0 | 10,840 → 10,944 | all 10 equal; 306,563 units each |
| 720-game six-deck corpus | 14 → 8 | 6 → 5 | 2,911,895 → 3,004,262 (+3.2%) | all 720 equal; 21,652,282 units each |

The pair-hit columns are **not a paired quality comparison**: one-in-64 sampling is per worker, and the two arms visited different sampled calls under concurrent scheduling. Within the impact arm, the eight hits were on Faithless Looting or Soulfire Eruption, affected the visible-hand or deck proxy, and none improved the plan's post-breakpoint bill. All eight passed the full and pre-breakpoint segment witnesses; every segment was the paid opener alone. The weighted deck score can reach thousands of rank points, but that number is an ordering key, not a calibrated win probability.

A pinned Hinata game-17 run produced equal play files and work units. Its sampled observer saw one pair site and no pair gain in either impact arm. It did not establish whether the turn-5 Soulfire Eruption payment that improved A-core's copied win weight was among those sampled calls. The X=1 bill and four-name cap are coarse; card-specific targets, larger X and actual post-draw legality remain unmodeled. Provider rank is a useful existing signal, but these receipts do not justify a live native selector or show that copy-weighted rank predicts a play improvement.

Raw receipts: `build/scratch/one-payer-study/l2-native-impact-{ten,720,hinata17}-{off,on}/`.
