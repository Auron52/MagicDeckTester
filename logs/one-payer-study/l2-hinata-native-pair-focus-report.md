# Hinata game-17 native pair focus (2026-12-23)

The copied A-core study found a same-turn win-weight gain for Hinata seed `2573018`, game 17, turn 5, Soulfire Eruption's `{1}{R}{R}{R}` breakpoint payment by excluding Cascade Bluffs #2 and Ornithopter of Paradise #36. Its selected payment tapped Island #21, Mystic Monasteries #34/#32, and Mountain #31. This focus replay asked three separate questions on the native payer, on isolated copied boards only.

| Question | Finding |
|---|---|
| Can native pay while #2 and #36 are held? | **Yes.** It taps exactly #21, #34, #32, #31, matching the A-core selected payment. The ordinary bounded pair census omitted it because #36 is an unspent mana creature, not a baseline-spent land. |
| Does the existing one-cast expected-use proxy prefer it? | **No.** Baseline and forced pair tie on the planned bill (none), hand bills (none), top-four provider-ranked deck bills (4100), and all 16 remaining deck names with provider weights (6670). The all-name pass includes X=1 proxies. |
| Does native residual pure-color capacity prefer it? | Baseline `W2 U2 B1 R2 G1 C0`; forced #2/#36 `W1 U2 B1 R2 G1 C1`. Both sum to 8. This is a white-versus-colorless trade, not a higher total capacity. Holding only baseline-spent lands #21/#2 instead gives `W0 U2 B0 R2 G0 C1`, a poorer spectrum. |

The focus flag observed every eligible call for this one seed; the target bill appeared in 67 outer payments. The first twelve detailed receipts agreed on the baseline and forced-pair shape. All live `.wins` files and 9,921 work units matched the earlier one-game control. No oracle candidate was used. The temporary focus, all-deck, and capacity trace code was removed after the run; the WIP branch retains only the default-off sampled census.

This resolves the candidate-coverage question for the pinned case: native can produce A-core's payment if the exclusion set includes an unspent dork. It does **not** resolve which payment a non-clairvoyant payer should prefer. The measured one-cast demands tie, and the residual color spectrum trades flexibility between colors. A-core's copied win-weight gain came from one known downstream draw path; selecting that payment in viewer or 1v1 would require a justified expected-use rule, not the path's hidden outcome.

Raw focused receipts: `build/scratch/one-payer-study/l2-native-focus-hinata17{-alldeck,-capacity,-forced236}/`. Earlier A-core receipt: `logs/one-payer-study/l2-hinata-flex-pair/ranked/`.
