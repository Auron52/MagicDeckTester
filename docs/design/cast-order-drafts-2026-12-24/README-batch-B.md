# Cast-order drafts, batch B (2026-12-24): Swamps, Isochron, Madness, Blue Lifegain

These are agent drafts awaiting the USER's review. Each is a full list, one card per position (USER 2026-12-20). None
of the four decks has a provider yet, so each would get a new `<Deck>Provider::CastOrderRank`
(+ `CastOrderTotalByName`, `MainPhaseOverride`) behind a `MTG_<DECK>_CAST_ORDER` lever whose default the USER sets.
The duel side inherits it through `<Deck>Duel : DuelBase<<Deck>Provider>`. Holding instants on the opponent's turn
is the hold-vs-deploy search's job, not the order's. Most positions are provisional until the cards' waves land.

* **[Swamps](Swamps.md).** Discard goes first, random before chosen: Hymn, Mind Twist, Inquisition, Thoughtseize. Then
  the sweepers come before our own creatures. One card question: Worldfire ({6}{R}{R}{R}) can never be cast from a
  mono-black mana base.
* **[Isochron](Isochron.md).** The key item is the separate **imprint order**: Helix first in goldfish; Orim's Chant,
  then Helix, in the duel, with a second Scepter taking a name not already imprinted. In the cast order, the Scepter
  must precede every hand-cast instant, and Chant goes first in the duel.
* **[Madness](Madness.md).** Monument and Rings come before every discard. Imperial Recruiter's shuffle comes before
  Magma Jet's scry. Hard-cast madness burn goes last, so it stays fodder.
* **[Blue Lifegain](Blue%20Lifegain.md).** Aetherflux Reservoir is the first cast (each later spell gains N). Copy
  Artifact, Archive and Well follow it. Porphyry Nodes must follow Trinket Mage or it is sacrificed on an empty board.
  Ancestral Vision is in the side zone.
