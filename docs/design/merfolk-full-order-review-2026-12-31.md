# Merfolk: complete current-list action order for user review

**Status:** draft, not approved or implemented as a full order. The
current default-on `MTG_MERFOLK_CAST_ORDER` only moves Silvergill Adept
first and Phantasmal Image last; the other creatures still tie at the
generic rank. This draft covers every distinct card in the current
60-card `decks/Merfolk/Merfolk.cod` list.

| Position | Preferred action | Reason / decision window |
|---:|---|---|
| Land | Play Island, Botanical Sanctum, Unclaimed Territory, Secluded Courtyard, or Waterlogged Grove; or the land face of Sink into Stupor | Land choice remains searched. A selected draw can reopen the plan before the land drop. |
| 1 | Cast Aether Vial | Start charge counters early; Vial put and charge choices are separate actions. |
| 2 | Cast Silvergill Adept | Preserve another Merfolk in hand to reveal; its draw reopens planning. |
| 3 | Cast Spreading Seas | Draw and make an opposing land an Island for islandwalk. Target choice remains searched. |
| 4 | Cast Cosi's Trickster | An early body can benefit from a later opponent shuffle. |
| 5 | Cast Kumena's Speaker | One-mana attacker. |
| 6 | Cast Tide Shaper | One-mana attacker; kicked Island-making target remains a separate choice. |
| 7 | Cast Vodalian Hexcatcher | Flash lord before combat; the sacrifice counter ability is a separate opponent-turn choice. |
| 8 | Cast Lord of Atlantis | Islandwalk and power boost before combat. |
| 9 | Cast Master of the Pearl Trident | Islandwalk and power boost before combat. |
| 10 | Cast Merfolk Mistbinder | Power boost before combat. |
| 11 | Cast Phantasmal Image | Copy choice sees the creatures already on the battlefield, including the lords. |
| 12 | Cast the spell face of Sink into Stupor | Bounce choice is separate; put it before combat if clearing a blocker. Its land face uses the land position. |
| Late draw | Sacrifice Waterlogged Grove to draw | Usually after other selected casts; a draw breakpoint can instead make this the next chosen action. |

An Aether Vial creature put follows that creature's preferred relative
position, subject to Vial's actual charge count. Its upkeep charge
choice happens at the legal upkeep window. Phantasmal Image's copy,
Silvergill's reveal, Tide Shaper's kicked land target, Seas's Aura
target, and Waterlogged Grove's draw remain explicit decisions. The
goldfish opponent does not cast spells, so Hexcatcher's counter ability
has no autonomous use there; it remains available in interactive play.

The fixed spell order asserts that no better legal permutation of the
same selected casts exists. If measurement finds one, identify and
review that specific exception before adopting the order. No blanket
spell-movement rule is included.
