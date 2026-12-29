# Modern Auras: complete current main-deck order proposal

**Status:** unreviewed draft; unimplemented and unvalidated. The current
60-card main deck has 13 distinct nonland cards. The sideboard is
unreachable in this goldfish list. This order is for Modern Auras, which
has no Light-Paws or Kor Spiritdancer; it does not inherit the separately
approved Auras deck order.

| Position | Action | Reason |
|---:|---|---|
| Land | Play a land | Default before precombat casts when its mana is needed. If the precombat line pays without it and Keen Sense can draw on combat damage, the searched main-2 branch may hold the drop for a better drawn land. Preserve the existing fetch hold/target and Horizon Canopy dig decisions. |
| 1 | Cast Slippery Bogle | One-mana Aura host. |
| 2 | Cast Gladecover Scout | Second one-mana host; the two are functionally similar in passive goldfish play, so this is a distinct tie-break. |
| 3 | Cast Silhana Ledgewalker | Two-mana host before any Aura that needs a creature. |
| 4 | Cast Rancor | One mana for +2 power; its graveyard return is inert unless an unusual same-turn line removes it. |
| 5 | Cast Hyena Umbra | One-mana +1 power Aura and a legal Daybreak Coronet enabler. |
| 6 | Cast Spider Umbra | One-mana +1 power Aura and a second distinct enabler. |
| 7 | Cast Keen Sense | Attach before combat so damage can draw; it is the deck's reason to search a postcombat main. |
| 8 | Cast Spirit Mantle | Two-mana +1 power Aura. Its protection is inert against the passive opponent. |
| 9 | Cast Unflinching Courage | Three-mana +2 power Aura with lifelink; no card in this main deck turns the life into damage or mana. |
| 10 | Cast Spirit Link | Damage-triggered life gain, with no power bonus or life payoff in this list. |
| 11 | Cast Ethereal Armor | Its bonus continuously counts all enchantments by combat; placing it here preserves every earlier Aura as a Coronet enabler. |
| 12 | Cast Daybreak Coronet | Requires another Aura already attached to the chosen host; after every unrestricted Aura by default. |
| 13 | Cast Path to Exile | Removal is usually inert against the passive opponent. A searched self-Path for a tapped basic should go before new Aura investment in that line; target legality and the payable-order fallback must preserve that exception. |

All creature and Aura casts chosen for an attack turn belong before
combat. A Keen Sense draw after combat opens main 2 for a newly drawn
card; the same relative positions apply within that main. The search
chooses the Aura host and the action set. The preferred list must never
force Coronet onto an unenchanted host, and a full line that cannot pay
uses the existing payable-order fallback. The Aura positions after the
hosts are a distinct cheap-first/role tie-break proposal, not a claim
that every state has the same best play.

Before USER review: implement the whole list behind a default-OFF
Modern Auras arm, including the self-Path placement exception. Check
host-before-Aura, Coronet attachment legality, Keen Sense main-2 draws
and the existing fetch hold. Measure paired standard and 2HG games at
the shipped play setting, replay all slower games at depth 8/unlimited
budget, and run the oracle census. Keep the arm off if the complete
proposal loses at the shipped setting.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Forest**, **Plains**, **Temple Garden**, **Horizon Canopy**, **Dryad Arbor**, **Wooded Foothills**, **Windswept Heath**, **Razorverge Thicket**. The land drop and each land activation remain separate actions under the existing deck rules.
