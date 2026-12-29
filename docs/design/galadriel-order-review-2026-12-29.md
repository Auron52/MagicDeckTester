# Galadriel full turn-order review (2026-12-29)

**Status:** current-list proposal for USER review. The existing engine
already applies most of this order; the complete table has not been
reviewed and validated as one deck order.

The current deck has three distinct nonland cards: one Sol Ring, four
Galadriel of Lothlórien and two Crackle with Power. Lands include scry
lands, The Grey Havens, Rumble Arena and Saprazzan Skerry. Copies of
Galadriel and Crackle share their positions.

| Preferred position | Action | Current mechanism |
|---:|---|---|
| 1 | Cast Sol Ring | Generic mana-rock rank 5, so its mana can help pay the rest of the turn. This position is inferred, pending explicit USER review. |
| 2 | Cast Galadriel of Lothlórien | Generic creature rank 10; establishes the land-entry scry watcher. |
| 3 | Play the land | `MTG_GALADRIEL_SPOTS` prefers the first payable slot after Galadriel. The search retains land-first when Galadriel needs the drop's mana. |
| 4 | Cast Crackle with Power | Generic noncreature rank 20; use the mana and land-reveal chain first. |

The USER directed on 2026-10-17 that the typical order have Galadriel
before lands and Crackle after. The provider's land-entry spot rule ships
ON and implements that preference. The table makes Sol Ring's placement
explicit and covers every nonland card in the current main deck. There
are no other non-mana main-phase activations to rank. Scry and Galadriel's
reveal chain are separate searched/provider decisions, unchanged here.

This is a preferred payable sequence: if Galadriel needs the land drop
first, the searched land-first plan remains legal. The current generic
rank and spot rule implement the table inside the searched turn, but the
2026-10-17 analysis ledger records a gap: the beyond-horizon/depth-zero
runner still plays the land first. That gap needs a measured, deck-scoped
repair after the complete table is reviewed. Validate searched payable
and fallback hands, the deck's oracle census, and held-out standard/2HG
games before asking for USER approval of the complete table and any
depth-zero implementation.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Crystal Grotto**, **Temple of Abandon**, **Temple of Deceit**, **Temple of Enlightenment**, **Temple of Epiphany**, **Temple of Malady**, **Temple of Malice**, **Temple of Mystery**, **Temple of Plenty**, **Temple of Triumph**, **The Grey Havens**, **Zhalfirin Void**, **Rumble Arena**, and **Saprazzan Skerry**. The land drop and each land activation remain separate actions under the existing deck rules.
