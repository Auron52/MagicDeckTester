# Bruna: complete cast-order review (current goldfish list, 2026-12-31)

**Status:** draft for user review. The current `MTG_BRUNA_ORDER` flag is an
older, default-off proposal and does not implement this complete order. The
October reasoning and probes are in [Bruna.md](Bruna.md). This table covers
every distinct nonland name in `decks/Bruna/Bruna.cod` and the sideboard
cards that Glittering Wish can put into hand.

| Position | Preferred action | Specific timing |
|---:|---|---|
| 1 | Play an ordinary land | Azorius Chancery instead follows any casts that need the land it would return. The land choice remains searched. |
| 2 | Wild Growth | Put on an untapped host when possible, before its tap; host choice remains searched. |
| 3 | Sol Ring | Its colorless output pays later generic costs. |
| 4 | Glittering Wish; Open the Armory | Search choice is separate. Wished Auroral Procession or Reborn Hope follows here when cast. |
| 5 | Lightning Greaves | Casting precedes creatures; attachment is a later separate action. |
| 6 | Birds of Paradise | An available haste equip may make the new Bird usable immediately. |
| 7 | Avacyn's Pilgrim | After Bird for its narrower output. |
| 8 | Somberwald Sage | Creature-only mana pays a later creature. |
| 9 | Troyan, Gutsy Explorer, if wished | Mana for the expensive follow-up creature. |
| 10 | Mother of Runes; Bruna, Light of Alabaster; Linvala, Shield of Sea Gate; Vexing Shusher, if wished | Bodies and Aura hosts after the mana creatures. These four have no fixed order among themselves. |
| 11 | Arcanum Wings | Attach before combat if its swap is part of the line. |
| 12 | Prodigious Growth; Mythic Proportions; Eldrazi Conscription; Indrik Umbra; Almost Perfect; Unflinching Courage; Steel of the Godhead; Detention Sphere, if wished | Payload Auras and the wished removal spell. These have no fixed order among themselves. Bruna's attack may put an Aura from hand on her instead of casting it. |
| 13 | Colossification | A hand-cast copy goes after the other spells, in main 2 when it would tap a would-be attacker. Its Bruna attack put or Arcanum Wings swap is a separate combat action. |

Greaves equip or re-equip, mana-creature tap, Mother protection, Arcanum
Wings swap, Bruna attack gather, tutor targets, Boseiju channel, Remote
Farm sacrifice, and Azorius Chancery return are separate decisions at
their legal windows. No general permission to move a cast for
affordability is part of this draft. The cast order asserts that no
better legal permutation of the same selected casts exists; a concrete
counterexample should be reviewed as a named exception.

The October draft proposed enabling Bruna's main-phase classifier. This
review does not approve that independently; it needs an explicit paired
test of its actual effect. The listed main-2 Colossification preference
can be implemented only after that classifier is checked.
