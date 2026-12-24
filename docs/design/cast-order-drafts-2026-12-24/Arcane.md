# Arcane: drafted cast order (2026-12-24, awaiting the USER's review)

## Status

**(D) Generic tiers only. No deck provider exists, and no order has been reviewed.** This is an agent draft. Card
text comes from `cards.json` (Wild Growth, Utopia Sprawl, Sol Ring) and otherwise from
`logs/control-decks/scryfall-oracle.json` plus the drafts in `logs/control-decks/Arcane/`.

**Mechanism.** A new `ArcaneProvider::CastOrderRank` gives one rank per card, keyed on params (Arcane subtype,
splice, the cast watcher, the graveyard-count damage), with `CastOrderTotalByName() = true` behind
`MTG_ARCANE_CAST_ORDER`. The duel class inherits it, so one order serves both worlds. Three hooks matter more here
than in any other deck in this batch:

* **`OrderOpaqueCastsByRank() = true` is required.** Reach Through Mists, Peer Through Depths and any cast with
  Evermind spliced draw or dig. That makes almost every cast set **order-opaque** (`OrderingOpaque`), and those sets
  keep plan order. Without the opt-in this order would barely apply (the "order everything" doctrine, USER
  2026-08-18).
* **The splice rule (`CastOrderActionRank` / `ArrangeCastOrder`, the Dragonstorm spliced-Ritual precedent).** A host
  cast that carries splices goes **before** the standalone cast of any card spliced onto it. A spliced card has to
  be in hand when the host is cast, so this is legality, not preference. It outranks the slots below. P19 builds
  the splice pack, and this hook reads it.
* **A range for Pyromancer Ascension** (`CastOrderRankLatest`, the MTG_ORDER_RANGE ladder): ideal slot #4, walking
  to after the cantrips (#7) only when the ideal order cannot pay for the line.

**What the generic tiers would do.** Sol Ring, Utopia Sprawl and Wild Growth take tier 5 (rock and land-Aura ramp),
which is right. Everything else ties at 20 and falls to plan order. Ascension can then come after the spells it
should count. Ire of Kaminari can resolve before this turn's other Arcane spells reach the graveyard.

## Proposed order: the full list

| # | Card | MV | Main | Why (card text) |
|---:|---|---:|---|---|
| 0 | Land drop | -- | -- | No declared slot, so the default applies (first). Utopia Sprawl needs a Forest host, and a land-first drop provides one. |
| 1 | Sol Ring | 1 | m1 | "{T}: Add {C}{C}". Same-turn mana. |
| 2 | Utopia Sprawl | 1 | m1 | A land Aura that adds one mana of the chosen colour per Forest tap. Same-turn mana, onto an untapped Forest. |
| 3 | Wild Growth | 1 | m1 | The same shape on any land. After Sprawl, which is pickier about its host, so Sprawl gets first choice of the Forests. |
| 4 | Pyromancer Ascension | 2 | m1 | "Whenever you cast an instant or sorcery... same name as a card in your graveyard: quest counter; at 2+: copy it". Only casts after it count, so it goes before every instant and sorcery. Range up to after #7 (see Q1). |
| 5 | Reach Through Mists | 1 | m1 | Draw 1. The cheapest cantrip, and the cheapest Arcane splice host. Information first. |
| 6 | Peer Through Depths | 2 | m1 | Look at 5 and take an instant or sorcery. Information, after the cheaper draw. |
| 7 | Eerie Procession | 3 | m1 | Tutors any Arcane card, e.g. Ire. Sorcery speed. After the draws, so it does not fetch a card they just found. |
| 8 | Kodama's Reach | 3 | m1 | One basic onto the battlefield tapped (no mana this turn) and one into hand. After the information. It is also an Arcane host. |
| 9 | Psychic Puppetry | 2 | m1 | "Tap or untap target permanent". On our own land it is mana: up to 3 back from a land with both Sprawl and Wild Growth. So it goes before the spells that spend the mana. Spliced (cost {U}), it is mana-positive on any host. |
| 10 | Rend Flesh | 3 | m1 | Destroy a non-Spirit creature. In the duel it goes before combat. In goldfish only spawns are targets, so it is mainly an Arcane host. |
| 11 | Wear Away | 2 | m1 | Destroy an artifact or enchantment. No goldfish target. Duel targets: Merfolk's Vial, Stompy's Sol Ring, EE's enchantments. |
| 12 | Glacial Ray | 2 | both | 2 damage to any target. Cast standalone, it is one more Arcane card in the graveyard for Ire (#13). DirectDamage defaults to m2 (face). In the duel a creature kill goes in m1. |
| 13 | Ire of Kaminari | 4 | both | "Damage equal to the number of Arcane cards in your graveyard", counted on resolution, so it goes after every other Arcane cast. Spliced cards return to hand and do not count. The splice rule still puts Ire first when Glacial Ray is spliced onto it. |
| 14 | Evermind | -- | -- | **Never cast from hand** ("Nonexistent mana costs can't be paid", CR 118.6). It is splice-only ({1}{U}, draw 1). Listed so the list is total. |

Copies of one card keep plan order, and that is what Ascension wants: the first copy reaches the graveyard, and the
second then gets the counter.

## Duel reading

* **Most of this deck plays at instant speed in the duel:** Reach, Peer, Glacial Ray, Rend Flesh and Ire at the
  opponent's end step or in response. When to hold and when to deploy is the H0-H6 hold-vs-deploy work plus the
  `ArcaneOptions` end-step menu (plan W3), not cast order. The order covers only what the plan casts in our own
  main. Sorcery-speed cards (Ascension, Eerie Procession, Kodama's Reach, the mana Auras, Sol Ring) are always
  there.
* **Targets** (separate from the order): Glacial Ray and Rend Flesh on Merfolk lords and Stompy threats, Wear Away
  on Aether Vial. The searched target fan decides, and this draft proposes no target order.
* No goldfish/duel split is proposed. The m1/m2 column is the only place they differ (burn to face in m2 in
  goldfish, a creature kill in m1 in the duel), and it is advisory today.

## Not yet implemented (provisional positions)

**W0** (landed on `wip/control-w0`): Eerie Procession, Kodama's Reach, Reach Through Mists, Ketria Triome.
**W1-3:** Peer Through Depths, Rend Flesh, Ire of Kaminari. **P19** splice: Glacial Ray, Psychic Puppetry,
Evermind, Wear Away (plus P1). **P19 + P12:** Pyromancer Ascension (the copy half). The splice rule above cannot be
written until P19 exists. Until then every Arcane card is a plain spell.

## Questions for the USER (each has a default; the work does not wait on them)

1. **Pyromancer Ascension before the cantrips** (#4: the cantrips feed it, at the cost of casting it before
   seeing their cards), with a range back to after #7 when the line is otherwise unpayable? Or after the draws?
   Default: **before, with the range**.
2. **Psychic Puppetry early as a mana spell** (#9, before the removal and burn)? The alternative is late, as a
   tap-down. Default: **early**.
