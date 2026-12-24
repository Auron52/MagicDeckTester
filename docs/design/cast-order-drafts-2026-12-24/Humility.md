# Humility: cast-order draft (2026-12-24, for USER review)

**Status: (D) no order of its own, agent draft below.**

**ROUTING HAZARD (an integration finding, not a question).** On my reading of the routing scan, Sterling Grove
(`grants_other_enchantments_shroud`) and Enchantress's Presence (`draw_on_cast_types`) set the `enchanted_evening`
signature. That would route this deck to **`EnchantedEveningProvider`**, and with it:
* EE's user prunes;
* its duel `ee_cast` draft;
* its enchantment-tutor list.

`EnchantedEveningProvider::TutorCandidates` keeps only EE's own pieces: Enchanted Evening, Opalescence, Parallax Wave,
Wild Growth, Utopia Sprawl, Presence and Grove. `TutorNeedsCandidate` then withholds the tutor when nothing is kept. So
Idyllic Tutor could **never fetch a Curse, Humility or Living Plane**. The deck needs a `HumilityProvider` routed ahead
of `enchanted_evening` before any of its games mean anything.

Card facts: `src/cards/data/cards.json` for the existing cards. The six unimplemented cards come from
`logs/control-decks/Humility/*.json` and `scryfall-oracle.json`.

## Mechanism

* **Order.** `HumilityProvider::CastOrderRank`, distinct ranks keyed on params, plus `CastOrderTotalByName`. It sits
  behind `MTG_HUMILITY_ORDER`, default OFF until the USER approves. The same order serves goldfish and the duel's
  own-turn search.
* **Instant at their end step.** Enlightened Tutor at the opponent's end step is the duel's existing option (b)
  (`OwnActionOptions`), not part of this order.
* **No main 2.** `DeckUsesSecondMain` is false, so every cast is main 1 (README question). That matters here for Living
  Plane, below.

## Proposed order (one card per position)

| # | Card | main (if m2 existed) | Why |
|---:|---|---|---|
| 1 | Land drop | m1 | No cantrip spell; tutors find no lands. Murmuring Bosk enters tapped unless a Treefolk is revealed (none in the list). |
| 2 | Utopia Sprawl | m1 | Mana Auras first: the USER's EE ruling for the same cards, *"the land enchantments do need to be first"*. It goes ahead of Wild Growth because it needs a Forest host and locks a colour (W or B for the lock pieces). |
| 3 | Wild Growth | m1 | Any land. On an untapped host it pays for itself this turn. |
| 4 | Idyllic Tutor | m1 | Finds the turn's missing enchantment while it can still be cast. It **shuffles**, so it must precede every card that puts something on top (Enlightened Tutor). |
| 5 | Enchantress's Presence | m1 | Enabler before payoffs (principle 3): every enchantment cast after it draws a card. |
| 6 | Enlightened Tutor | m1 | After the shuffle. With Presence out, the next enchantment cast draws the tutored card this turn. Duel: end-step option (b). |
| 7 | Sterling Grove | m1 | Shroud for the later enchantments in any mid-turn duel window. It also makes our other enchantments illegal Oblivion Ring targets: a forced self-exile, when the opponent has no target, can then hit only a lone Grove itself (two Groves shroud each other). Its sac-tutor puts a card on top: an activation, after #4. |
| 8 | Oblivion Ring | m1 | Removal (duel). Goldfish: the ETB is mandatory. After #7 its own-target set shrinks to a lone Grove. |
| 9 | Curse of Death's Hold | m1 | The immediate effect goes first: opposing X/1s die now. With Living Plane, so do their lands; with Humility, so do all their creatures. |
| 10 | Curse of Misfortunes | m1 | Its value is the next upkeep's free Curse. Within this turn it only needs to be attached. |
| 11 | Overwhelming Splendor | m1 | A one-sided Humility plus an activation lock on the cursed player. It does not touch us, so it goes ahead of the two symmetric pieces. |
| 12 | Humility | m1 | Symmetric. **With Living Plane out it strips every land's mana ability, ours included** (a layer-6 loss over the layer-4 land-creatures). So it follows every other cast. |
| 13 | Living Plane | m1 (see note) | Last. Our lands become creatures, so a land that entered this turn is summoning-sick and cannot tap for mana (CR 302.6). With Humility out, no land taps at all. Nothing can be paid after it. *If a main 2 existed:* main 1 lets lands held since the start of the turn attack at once, but lands tapped for mana cannot attack, so leave it to the search (both). |

## Goldfish vs duel

The order is the same for both. The deck's real plan is duel-only (integration plan Q2 proposes it duel-only). Living
Plane + Curse of Death's Hold on the opponent is a one-sided Armageddon that keeps working. Humility + Death's Hold kills
every opposing creature. In goldfish, Humility only ever hurts us (with Plane), and O-Ring can only hit spawn bodies.
Both stay castable, and "do nothing" covers them. Any goldfish NeverCast is a prune that needs data and the USER's
agreement, and none is proposed here.

## Provisional positions

Not implemented: Curse of Misfortunes, Curse of Death's Hold, Humility, Living Plane, Overwhelming Splendor (W2:
P14/P15/P16), and Murmuring Bosk (land). Indatha Triome is data on `wip/ctl-w1`. Five of the twelve nonland cards, the
whole lock half, are provisional.

## Questions for the USER

1. **Presence ahead of the mana Auras, as a range** (Presence first when the set still pays, so every Aura draws;
   otherwise Auras first)? This departs from your EE wording for the same cards. Default: **Auras first, as you ruled
   for EE**.
2. **Humility with Living Plane:** do you ever want both out (a symmetric "no land makes mana" lock while your 1/1 lands
   attack)? Or is one of them always the wrong card while the other is out? Default: both offered, ordered last;
   whether to cast them stays with the search.
3. **Duel-only marker** (integration Q2). Default: as the plan proposes (duel-only). The goldfish order above is then
   advisory.
4. **A searched main 2 for this deck in the duel** (README-batch-D). Default: no change.
