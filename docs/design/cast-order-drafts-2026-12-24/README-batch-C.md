# Cast-order drafts, batch C (2026-12-24): Artifact Destruction, Red Land Destruction, Arcane, Grandeur

These are agent drafts for the USER's review. Cast order is USER-owned, and nothing here is adopted. None of the
four decks has a provider today, so all four play on the generic tiers. Each draft proposes a per-deck
`CastOrderRank` (one rank per card, `CastOrderTotalByName`, a default-ON flag after approval). The `<Deck>Duel`
class inherits that rank, so goldfish and duel share one order, and target orders are kept separate from it.

* **[Red Land Destruction](Red%20Land%20Destruction.md)**: the Shrine of Burning Rage goes first, because it counts
  every later red spell, and the generic tiers would put Deus ahead of it. Within the LD, Molten Rain comes before
  Ruination (its nonbasic +2), and Roiling Terrain comes last (it counts the lands this turn's other LD put in the
  graveyard). LD has no duel value until LD-F.
* **[Artifact Destruction](Artifact%20Destruction.md)**: in goldfish the removal never has a target, so the order
  that matters there is Torque, Coating, Gorilla Shaman, Copy Artifact, Karn. Copy Artifact goes ahead of the
  removal so it can copy an opposing artifact before that artifact is destroyed. Karn's wish cards (positions 7-14)
  exist only if the side zone is his toolbox (plan Q4).
* **[Arcane](Arcane.md)**: the order only applies with `OrderOpaqueCastsByRank`, because the cantrips make almost
  every cast set opaque. It also needs a splice rule: a host cast goes before the standalone cast of any card spliced
  onto it. Pyromancer Ascension goes before the instants it counts, and Ire of Kaminari goes last.
* **[Grandeur](Grandeur.md)**: the graveyard fillers (Intuition, Gifts, Buried Alive) go before every reanimation
  spell. The reanimation goes before Pack Hunt (which needs its target creature on the battlefield) and before
  Creeping Renaissance (which empties the graveyard). The generic tiers can put Reanimate ahead of Buried Alive.
  Oriss's grandeur lock is the key duel line, and it is an activation, not a cast.
