# Landfall Elementals: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has twelve distinct nonland names and
ten land names. `LandfallElementalsProvider` already applies the USER's
colour-aware fetch and Flamekin Harbinger target rules; those choices
remain searched or pruned as currently approved. This draft orders
cast, land, fetch, Vial, and Soulstoke actions together.

| Position | Action | Reason and condition |
|---:|---|---|
| 1 | Cast Aether Vial | It needs future upkeep counters before it can put an Elemental; its tap-and-put action is separate. |
| 2 | Cast Flamekin Harbinger | Tutor an Elemental to the top before a later Risen Reef trigger can draw or put it. The USER's conditional target menu remains. Move the tutor after Reef when that yields a better searched top-card sequence. |
| 3 | Cast Smokebraider | Its restricted two-mana tap ability funds later Elemental spells and abilities on a later turn. |
| 4 | Cast Metallic Mimic | Choose Elemental so later Elementals enter with an extra counter; its as-enters type choice remains separate. |
| 5 | Cast Risen Reef | Put the Elemental-entry watcher in play before later Elementals. Each trigger's top-card land-put or draw opens a new decision. |
| 6 | Cast Incandescent Soulstoke | Lord and tap-put enabler. Its `{1}{R},{T}` put of an Elemental from hand is a separate searched action; the body gains haste and is sacrificed at the next end step. |
| 7 | Cast Akoum Hellhound | Landfall attacker before a land entry; a freshly cast copy needs haste from another effect to attack this turn. |
| 8 | Cast Brushfire Elemental | Haste landfall attacker; prefer before a land or fetch entry that gives it +2/+2. |
| 9 | Cast Mossborn Hydra | Each land entry doubles its counters, so put it before as many later land entries as the payable line permits. |
| Land | Play the chosen land | Prefer after payable landfall attackers, Mimic, and Reef. Move earlier to fund a cast or preserve a needed colour. Terramorphic Expanse and Myriad Landscape have separate later fetch entries; a Gruul Turf bounce and replay can create another entry. The search may decline the drop. |
| 10 | Cast Foundation Breaker | Removal body or cheaper evoke cast; its opponent-artifact/enchantment target is usually absent in a passive goldfish. An evoke body still enters for Reef and Mimic triggers before sacrifice. |
| 11 | Cast Fulminator Mage | Opponent nonbasic-land removal body; its sacrifice activation is separate and normally does not advance the passive goldfish clock. |
| 12 | Cast Fury | Double-strike body. Its creature/planeswalker damage on entry and red-card evoke cost are separate options; a Soulstoke put can give it haste for an immediate attack. |

The land row covers Island, Mountain, Forest, Secluded Courtyard,
Myriad Landscape, Terramorphic Expanse, Unclaimed Territory, Gruul
Turf, Fiery Islet, and Waterlogged Grove. The USER's fetch rule still
selects red, green, blue, second red, second green, then red as needed;
Myriad skips blue. A held Terramorphic activation should follow the
chosen landfall bodies when possible. Myriad's `{2},{T},sac` activation
also follows them when two tapped basics create useful triggers, but
may move earlier for future mana. Islet and Grove draw activations
remain separate late dig decisions. Vial's upkeep charge and later put,
Soulstoke's put and end-step sacrifice, and any Harbinger/Reef top-card
sequence remain searched rather than forced by a cast rank.

**Review points.** Check Harbinger relative to Reef, Soulstoke relative
to the landfall bodies, and whether Fury should move ahead of the
usually inert removal bodies. After review, implement a deck-only
default-OFF order and measure paired standard and 2HG games, pinning
Harbinger→Reef, attacker→fetch, Vial, and Soulstoke lines.
