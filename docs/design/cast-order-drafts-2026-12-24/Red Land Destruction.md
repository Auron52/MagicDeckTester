# Red Land Destruction: drafted cast order (2026-12-24, awaiting the USER's review)

## Status

**(D) Generic tiers only. No deck provider exists, and no order has been reviewed.** This is an agent draft. Cast
order is USER-owned (USER 2026-08-17, 2026-10-14), so nothing here gets adopted until the USER answers. Card text
comes from `src/cards/data/cards.json` (Pyroclasm, Lightning Bolt, Chandra) and, for the cards not yet in it, from
`logs/control-decks/scryfall-oracle.json` and the research drafts in `logs/control-decks/Red Land Destruction/`.

**Mechanism.** A new `RedLandDestructionProvider::CastOrderRank` gives each card its own rank, keyed on params, with
`CastOrderTotalByName() = true`. Adoption would sit behind `MTG_RLD_CAST_ORDER`, default ON once the USER approves
(the Boars precedent). The duel class `RedLandDestructionDuel : DuelBase<RedLandDestructionProvider>` inherits the
rank, so goldfish and duel play use **one** order, and the draft below proposes no duel variant. If the USER wants
one later, the route is a `CastOrderRank` override in `ai/duel/RedLandDestructionDuel.h`, or a duelhook arm for an
A/B (the EE A6 precedent, `duelhook::t_ee_cast_draft`). The order sequences the casts a plan has **already
chosen** within one main phase. Whether to cast a card, and its target, stay with the search.

**What the generic tiers would do today.** Deus of Calamity sits at creature 10. Everything else sits at 20:
Shrine (it has no mana ability, so it is not a rock), both walkers, Pyroclasm, all LD and Bolt. So Deus is cast
**before** Shrine and adds no counter, and the 20-tier ties fall to plan (hand) order. A Roiling Terrain cast
ahead of this turn's other LD then counts fewer lands, and a Ruination cast ahead of Molten Rain takes away
Molten Rain's nonbasic target.

## Proposed order: the full list

Main column: advisory. No provider opts into `ClassifiesMainPhases`, so the column has no effect on play today.

| # | Card | MV | Main | Why (card text) |
|---:|---|---:|---|---|
| 0 | Land drop (Strip Mine is a land; its sacrifice is an activation, see note N2) | -- | -- | No declared slot, so the engine default applies (first). Nothing in the list draws before the drop. |
| 1 | Shrine of Burning Rage | 2 | m1 | "Whenever you cast a red spell, put a charge counter." The Shrine is colourless, and every other card in the list is red, so each later cast adds a counter. |
| 2 | Chandra, Torch of Defiance | 4 | m1 | Her +1 "Add {R}{R}" pays for the casts that follow her, so it works like a ritual and goes before them. Her other +1 (exile the top card, may cast it) gives information first. As a red spell it also charges the Shrine. |
| 3 | Pyroclasm | 2 | m1 | It deals 2 to each creature, on both sides. Cast before Jaya, so a Monk token from her +1 this turn survives. In the duel it clears blockers before combat. In goldfish it kills spawns, which can complete the free-turn lock ("no opposing creature"). Deus (6/6) survives it, so the Deus order is free. |
| 4 | Jaya, Fiery Negotiator | 4 | m1 | -1 (exile two, play one this turn) gives information before the LD commits. -2 ("whenever you attack this turn") must come before combat. +1 Monk after Pyroclasm (#3). |
| 5 | Deus of Calamity | 5 | m1 | Cast after the Shrine (+1 counter). Its LD trigger is a combat trigger, so its cast order relative to the LD spells does not matter. It goes ahead of them so a short line keeps the body. |
| 6 | Molten Rain | 3 | m1 | "If that land was nonbasic, 2 damage". It must hit a nonbasic before Ruination (#9) removes every nonbasic. |
| 7 | Pillage | 3 | m1 | "Target artifact or land; can't be regenerated". It is the flexible one, so it goes after Molten Rain has taken the best nonbasic target. Its artifact half is live against Stompy's Sol Ring and Merfolk's Aether Vial. |
| 8 | Stone Rain | 3 | m1 | A plain LD with no rider. Any slot before #9/#10 works. Name and position make the order total. |
| 9 | Ruination | 4 | m1 | Destroys all nonbasic lands. It goes after #6 (so Molten Rain's +2 is not lost) and before #10 (so its lands are in the graveyard when Terrain counts). It also hits our own Strip Mine, so activate the Mine first (N2). |
| 10 | Roiling Terrain | 4 | m1 | "Damage equal to the number of land cards in that player's graveyard". Every earlier LD this main, plus Ruination and Strip Mine, raises it, so it is the last LD. |
| 11 | Lightning Bolt | 1 | both | An instant. The classifier puts DirectDamage in m2 (face, goldfish). In the duel it is mostly a response-window card, and an own-main Bolt on a creature belongs in m1. Last, so every sorcery-speed red spell before it has charged the Shrine (Bolt charges it too, and a later Shrine sacrifice can use that). |

## Duel reading, and the TARGET question (kept separate)

* **The order is the same in both worlds.** In the duel, LD has **zero search value** until LD-F (W3:
  `ForecastAlt` skips lands, and DefenderLeaf prices only creatures and life). Until then the search will rarely
  choose an LD cast, so most of the order reads as Shrine, walkers, Pyroclasm, Deus, Bolt. Against Stompy (13
  Forest, 0 nonbasic) Ruination is dead, Molten Rain is a plain Stone Rain, and Pillage hits only Sol Ring.
* **LD target order (USER-owned ORDER, nothing removed; integration plan section 8 has the Crucible twin).** Which
  land to hit is a search choice. A target ORDER only matters when budgets cut the fan short. Proposed: **(1)** the
  opponent's only source of a colour it has shown (EE's white: 6 Forest + 2 Plains, so Temple Garden or Sunpetal
  Grove), **(2)** for Molten Rain, any nonbasic (+2), **(3)** an untapped land over a tapped one on their turn
  (instant-speed sources only: Strip Mine, Shrine), **(4)** an uncracked fetch last (a real opponent cracks it in
  response, a gap the engine has).
* **Goldfish LD has value.** The passive opponent plays a pool list's land each turn. The USER put single-target LD
  in the lock trait on 2026-11-22, so free turns credit the denial. The order above does not depend on it.

## Not yet implemented (provisional positions)

Molten Rain, Roiling Terrain, Pillage, Stone Rain, Deus of Calamity and Strip Mine come with **P1** (typed destroy).
Ruination comes with **P2**, Shrine of Burning Rage with **W1-4**, and Jaya with **P12** (only her -8; the rest is
loyalty work). Implemented today: Pyroclasm, Lightning Bolt, Chandra. Duel LD value waits for **LD-F**.

## Notes

* **N1. Activations are not casts.** Walker loyalty abilities, the Shrine sacrifice and Strip Mine fit around these
  casts wherever the search puts them. If the engine places all loyalty activations after the casts, #3 before #4
  only protects a Monk made on a later turn. Check this when Jaya's +1 lands.
* **N2. Strip Mine before Ruination.** Ruination destroys our own Strip Mine, which is our only nonbasic. Using its
  sacrifice first loses nothing. That is a search choice and needs no rank.
* **N3. Sound shortcut.** Shrine has no ETB effect and only watches later casts, so ranking it first can never cost
  a counter.

## Questions for the USER (each has a default; the work does not wait on them)

1. **Shrine first, even ahead of Chandra?** It is 2 colourless, and Chandra's own cast then charges it. Default:
   **yes**.
2. **Pyroclasm before Jaya** (protects a +1 Monk) **or Jaya first** (her -1 look comes before the sweep)? Default:
   **Pyroclasm first**.
3. **The LD target order above** (only colour source > nonbasic for Molten Rain > untapped > fetch last), as a
   provider ORDER that removes nothing? Default: **as written**, applied once LD-F lands.
