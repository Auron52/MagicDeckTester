# Humility: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** Routing hazard (from the cast-order
draft): Sterling Grove and Enchantress's Presence set the `enchanted_evening` signature, so the deck routes to
`EnchantedEveningProvider` today. That provider has no discard hook (EE's own buckets are designed, not built), so
the deck sheds by the generic rule (highest mana value first, never a land). That discards Overwhelming Splendor,
then the Curses, Humility and Living Plane, and holds every land. The buckets below assume the `HumilityProvider`
the cast-order draft already asks for. Card text comes from `cards.json` (Utopia Sprawl, Wild Growth, Oblivion Ring,
Sterling Grove, Enchantress's Presence, Idyllic Tutor, Enlightened Tutor) and otherwise from
`logs/control-decks/scryfall-oracle.json` and the drafts in `logs/control-decks/Humility/`. Integration plan Q2
proposes the deck as duel-only.

## The deck, from the card text

60: 24 lands (4 Reflecting Pool, 4 Temple Garden, 3 Forest, 2 Plains, 1 Swamp, 3 Overgrown Tomb, 3 Murmuring Bosk, 4
Indatha Triome), 4 Utopia Sprawl, 4 Wild Growth. Curses: 4 Curse of Misfortunes ({4}{B}; at our upkeep, put onto the
enchanted player a Curse whose name differs from every Curse already on them), 3 Curse of Death's Hold ({3}{B}{B};
their creatures get -1/-1), 2 Overwhelming Splendor ({6}{W}{W}; their creatures lose all abilities and are base 1/1;
they can't activate non-mana, non-loyalty abilities). 2 Humility (all creatures lose all abilities and are base 1/1),
2 Living Plane (**World** enchantment: all lands are 1/1 creatures). 3 Oblivion Ring, 4 Sterling Grove, 4
Enchantress's Presence, 3 Idyllic Tutor, 1 Enlightened Tutor. The list has **no creature cards**.

**The two lock routes, from the layer rules:**
* **Route A, Humility + Curse of Death's Hold:** every opposing creature is base 1/1, then -1/-1, so it dies on entry.
  Our side has no creatures, so this is one-sided.
* **Route B, Living Plane + Curse of Death's Hold:** every opposing land is a 1/1 creature, then -1/-1, so their lands
  die (a one-sided Armageddon that repeats each land drop). Our lands become 1/1 attackers.
* **The two routes conflict.** Under Living Plane our lands are creatures, so Humility strips their mana abilities
  and nobody has mana. So whichever partner is ours, the other is dead in hand.
* Curse of Misfortunes is a Curse engine: Death's Hold arrives at the next upkeep and Splendor at the one after, both
  free.

**Goldfish.** The passive opponent never blocks or casts, so the Curses, Humility, Splendor and Oblivion Ring change
nothing on the clock. The goldfish clock is **Living Plane: each of our lands attacks as a 1/1.** Under the Plane our
lands are threats, not just mana, so they have no surplus.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes, the only real site** | Enchantress's Presence draws on nearly every cast |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in the duel, against an opponent's forced discard | none in the small set |
| Activation discard costs | no | |
| Self-discard costs (Indatha Triome's cycling {3}) | not a victim choice | the Triome discards itself. Whether to cycle is searched |

Shape: `HumilityProvider::CleanupDiscardCandidates` returns the full order (via `CleanupDiscardRankingWithOrder`),
`CleanupDiscardShedStable() = false`. It sits behind `MTG_HUMILITY_BUCKET_DISCARD`, DEFAULT OFF until approved. Duel
predicate (answered by `HumilityDuel` from the opponent profile): `CreatureRoute(s)`, true when the opponent has or
is profiled with a creature-led plan (Stompy, Merfolk, Midrange Burn), which picks route A. Otherwise route B.
Goldfish always uses the Plane (route B without the Curse).

**Tutors fill empty slots** (the USER's Enchanted Evening ruling, 2026-11-26: *"Tutors should fill in spaces
(especially for lock pieces) that are empty rather than having their own buckets."*). Slot order: the route partner,
then Curse of Death's Hold, then Curse of Misfortunes. Which tutor fills a slot first: a Sterling Grove on the
battlefield, then Idyllic Tutor, then Enlightened Tutor, then a Grove in hand. A tutor that fills no slot is
overflow.

## Keep buckets (quota first, counting the battlefield)

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | PARTNER | Living Plane (route B, and always in goldfish), Humility (route A) | 1, the route's partner |
| 2 | CURSE | Curse of Death's Hold, Curse of Misfortunes | duel: 1 Death's Hold + 1 Misfortunes (Misfortunes then fetches Splendor). A Curse already attached fills its slot. Goldfish: 0 |
| 3 | MANA | lands, Utopia Sprawl, Wild Growth | 5, with two black sources for Death's Hold and two white for Humility, or two green for the Plane. **With Living Plane ours or castable next turn: every land** (each one is an attacker) |
| 4 | DRAW | Enchantress's Presence | 1 |
| 5 | ANSWER | Oblivion Ring | duel 1. Goldfish 0 |
| 6 | TOP CURSE | Overwhelming Splendor | 1 once 7+ mana sources are ours and no Misfortunes is ours. Otherwise 0 (Misfortunes fetches it free) |

## Shed order, most expendable first (one step per position)

### Goldfish

1. Humility (inert here, and with the Plane it shuts off our mana).
2. Overwhelming Splendor.
3. Curse of Death's Hold.
4. Curse of Misfortunes.
5. Oblivion Ring (it must exile something, at best an inert spawn).
6. Living Plane beyond the first (the world rule kills the older one).
7. Enlightened Tutor filling no slot.
8. Idyllic Tutor filling no slot.
9. Enchantress's Presence beyond the first.
10. Surplus mana beyond the quota, only while no Living Plane is ours or castable next turn: lands by the land rule
    below, then Wild Growth, then Utopia Sprawl.
11. Sterling Grove filling no slot (still an enchantment cast for Presence).
12. Enchantress's Presence (the one).
13. MANA within the quota (every land while the Plane is ours).
14. Living Plane (or the tutor standing in for it).

### Duel

1. The off-route partner while the route's partner is ours: Humility while Living Plane is ours, or Living Plane
   while Humility is ours.
2. Living Plane beyond the first (world rule).
3. Humility beyond the first.
4. Overwhelming Splendor while a Misfortunes is ours, or while we have fewer than 7 mana sources.
5. Curse of Death's Hold beyond its slot (one is attached, or one more is in hand).
6. Curse of Misfortunes beyond its slot.
7. Tutors filling no slot, in this order: Enlightened Tutor, Idyllic Tutor, Sterling Grove.
8. Surplus mana beyond the quota: lands by the land rule, then Wild Growth, then Utopia Sprawl.
9. Enchantress's Presence beyond the first.
10. The off-route partner (Humility on route B, Living Plane on route A), when neither partner is ours yet.
11. Oblivion Ring beyond the first.
12. Overwhelming Splendor (castable soon).
13. Oblivion Ring (the one).
14. Enchantress's Presence (the one).
15. Curse of Misfortunes.
16. MANA within the quota.
17. The route's partner.
18. Curse of Death's Hold.

**The land rule for surplus lands:** first a land that supplies no colour still missing (black for the Curses,
white for Humility and Splendor, green for the Plane and the land Auras), then by `ManaSourceRank`, least flexible
first. A Forest-typed land (Forest, Temple Garden, Overgrown Tomb, Murmuring Bosk, Indatha Triome) is shed after
the others while a Utopia Sprawl is held (Sprawl needs a Forest host).

## Deck-specific exceptions

* **Under our Living Plane a new land is summoning-sick** (it is a creature): no mana and no attack the turn it
  enters. That does not change the order, but it is why every land, not just the next drop, is kept in goldfish.
* **Sterling Grove on the battlefield gives our other enchantments shroud**: our own Oblivion Ring can then not exile
  one of ours, and our land Auras cannot enchant a land once it is an enchantment. Nothing here changes for that,
  but a second Grove in hand is overflow (step 7).
* **Misfortunes attached and Death's Hold already fetched**: Splendor arrives next upkeep for free, so a Splendor in
  hand is dead (step 4).

## Where the duel differs from goldfish

In the duel the Curses and the route partner are the lock, so they move from the head of the goldfish order to its
tail. Oblivion Ring becomes an answer. Which partner the deck keeps depends on the opponent (`CreatureRoute`). In
goldfish only the Plane matters, and every land is an attacker under it.

## Open USER questions (each has a default; nothing waits on them)

1. **Route choice**: Humility + Death's Hold against creature-led opponents (Stompy, Merfolk, Midrange Burn), and
   Living Plane + Death's Hold otherwise? Default: **as drafted**. The alternative is the Plane route always, since
   killing every land answers every deck.
2. **Duel Curse quota**: one Death's Hold and one Misfortunes, with Death's Hold kept last (it acts at once)?
   Default: **yes**.
3. **Goldfish: with Living Plane ours or coming, no land is surplus** (each is a 1/1 attacker)? Default: **yes**.
4. **Should goldfish exist for this deck at all** (plan Q2 proposes duel-only)? The goldfish order costs nothing to
   keep. Default: **keep it**.
