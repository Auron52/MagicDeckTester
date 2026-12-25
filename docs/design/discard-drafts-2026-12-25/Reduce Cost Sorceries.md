# Reduce Cost Sorceries: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** Routing hazard (from the
cast-order draft): the deck routes to `AntiLifegainProvider`, a misroute. **So today it sheds by Anti-Lifegain's
USER-authored buckets** (`MTG_AL_BUCKET_DISCARD`, default ON). Those buckets are keyed on that deck's cards (Tainted
Remedy, Plague Drone, Silence), and of this list they recognise only Enlightened Tutor (in their tutor bucket) and the
lands. So the current discard here is an accident. The buckets below assume a `ReduceCostSorceriesProvider`. Card
text comes from `cards.json` (Grim Tutor, Diabolic Revelation, Enlightened Tutor, Search for Tomorrow, Utopia Sprawl,
Toxic Deluge) and otherwise from `logs/control-decks/scryfall-oracle.json` and the drafts in
`logs/control-decks/Reduce Cost Sorceries/`.

## The deck, from the card text

60: 23 lands (2 Orzhov Basilica, 2 Reflecting Pool, Indatha Triome among them), 4 Utopia Sprawl, 2 Search for
Tomorrow. Engine: 4 Semblance Anvil ({3}; **imprint: exile a nonland card from hand**; spells sharing a type with it
cost {2} less). Win: 1 Approach of the Second Sun ({6}{W}; the second cast from hand wins; the first goes seventh
from the top and gains 7), 2 Debt to the Deathless ({X}{W}{W}{B}{B}; each opponent loses 2X), 1 Promise of Power
(draw five and lose 5, or an X/X flying Demon where X is our hand size; entwine {4}). Tutors: 4 Grim Tutor, 4
Increasing Ambition ({4}{B}; **flashback {7}{B}** for two cards), 2 Diabolic Revelation, 1 Enlightened Tutor.
Interaction: 4 Thoughtseize, 1 Mind Twist, 1 Syphon Mind, 4 Farewell, 1 Toxic Deluge, 1 Timely Reinforcements. Almost
every nonland card is a sorcery, so an Anvil imprinting a sorcery discounts nearly the whole deck.

**Discard-as-resource, from the card text:**
* **Increasing Ambition in the graveyard is still a tutor**: flashback {7}{B} for two cards ({5}{B} under one Anvil,
  {3}{B} under two). Late in the game the discard costs little.
* **The Anvil imprint is a hand-to-exile choice that competes with the discard.** The best imprint is a sorcery we do
  not otherwise need, which is the same card the discard order wants to shed first. So a held, uncast Anvil reserves
  one such card.

**Goldfish.** Against the passive opponent Toxic Deluge (`goldfish_inert`, USER 2026-10-27), Farewell, Mind Twist and
Thoughtseize add nothing to the clock. Thoughtseize also costs 2 life, and Farewell's graveyard mode would exile our
own Increasing Ambition. Timely Reinforcements is mostly "gain 6". Its tokens come only when the opponent has more
creatures, which spawn bodies can satisfy. The clock is Approach twice, Debt for a big X, or the Demon.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes** | the tutors and Promise's draw five fill the hand, and big spells stall it |
| Semblance Anvil imprint (searched: one cast variant per nonland name + decline; the provider may only ORDER) | **an optional second consumer** | the imprint menu could be ordered by this same ranking (most expendable sorcery first). That is move ordering only |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in a duel where an opponent's "each other player discards" reaches us (a mirror's Syphon Mind) | none in the small set |
| Our Thoughtseize / Mind Twist / Syphon Mind against the opponent | **not this ranking** | Thoughtseize's pick from their hand is a separate target choice; Mind Twist is random; Syphon Mind's victim chooses |
| Indatha Triome cycling | a self-discard | |

Shape: `ReduceCostSorceriesProvider::CleanupDiscardCandidates` returns the full order (via
`CleanupDiscardRankingWithOrder`), `CleanupDiscardShedStable() = false`. It sits behind `MTG_RCS_BUCKET_DISCARD`,
DEFAULT OFF until approved. The routing fix comes first, because the Anti-Lifegain rule is live on this deck today.
Duel predicates (false in goldfish, answered by `ReduceCostSorceriesDuel`):
* `DisruptionLive(s)`: it is our turn 4 or earlier, or the opponent holds 3+ cards (Thoughtseize, Mind Twist).
* `SweepLive(s)`: the opponent has or is profiled with creatures, artifacts or enchantments worth exiling (Farewell),
  or creatures (Toxic Deluge).
* `TimelyLive(s)`: we are below the opponent's life, or they have creatures (the tokens).

## Keep buckets (quota first, counting the battlefield)

**Tutors fill empty slots** (the USER's Enchanted Evening ruling, 2026-11-26). Slot order: WIN (Approach), ENGINE
(the first Anvil), FINISH (Debt). Which tutor fills a slot first: Grim Tutor, then Diabolic Revelation, then
Increasing Ambition (from hand, or from the graveyard via flashback), then Enlightened Tutor (the Anvil slot only).

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | WIN | Approach of the Second Sun (or a tutor standing in) | 1 |
| 2 | ENGINE | Semblance Anvil | 2 (two Anvils take {4} off each sorcery). A third adds only the generic floor |
| 3 | IMPRINT RESERVE | the most expendable sorcery in hand (steps 1-5 below) | one per Anvil in hand not yet cast |
| 4 | MANA | lands, Utopia Sprawl, Search for Tomorrow while short | 6. 7 while Approach is held and no Anvil is ours. **No cap while Debt to the Deathless is held** (each mana is 2 more drain) |
| 5 | FINISH | Debt to the Deathless | 1 |
| 6 | DIG | Promise of Power | 1 |
| 7 | INTERACTION | Thoughtseize, Farewell, Toxic Deluge, Mind Twist, Timely Reinforcements, Syphon Mind | goldfish 0 (each is imprint fodder at best). Duel: 1 Farewell while `SweepLive`, 1 Thoughtseize while `DisruptionLive`, 1 Timely while `TimelyLive` |

## Shed order, most expendable first (one step per position)

In both worlds, steps 1-5 **skip** the cards held as the IMPRINT RESERVE (taken from the head of that range), until
their Anvil is cast.

### Goldfish

1. Toxic Deluge.
2. Mind Twist.
3. Farewell.
4. Thoughtseize.
5. Timely Reinforcements.
6. Increasing Ambition, while its flashback is reachable within two turns (8 mana, or 6 with one Anvil holding a
   sorcery, or 4 with two).
7. Semblance Anvil beyond two.
8. Debt to the Deathless beyond the first.
9. Search for Tomorrow once the MANA quota is met.
10. Syphon Mind.
11. Tutors filling no slot, in this order: Enlightened Tutor, Increasing Ambition, Diabolic Revelation, Grim Tutor.
12. Surplus mana beyond the quota (skipped entirely while Debt is held), lands by the land rule below, then Utopia
    Sprawl.
13. Promise of Power.
14. Semblance Anvil (the second).
15. A tutor standing in for a slot (it sheds just before the real card would).
16. MANA within the quota.
17. Debt to the Deathless (the one).
18. Semblance Anvil (the first).
19. Approach of the Second Sun.

### Duel

1. Toxic Deluge while the opponent has or is profiled with no creatures.
2. Thoughtseize while `DisruptionLive` is false.
3. Mind Twist while `DisruptionLive` is false.
4. Farewell while `SweepLive` is false.
5. Timely Reinforcements while `TimelyLive` is false.
6. Increasing Ambition, while its flashback is reachable within two turns.
7. Semblance Anvil beyond two.
8. Debt to the Deathless beyond the first.
9. Search for Tomorrow once the MANA quota is met.
10. Farewell beyond the first.
11. Thoughtseize beyond the first.
12. Tutors filling no slot (the goldfish step-11 order).
13. Surplus mana beyond the quota (skipped while Debt is held).
14. Syphon Mind.
15. Toxic Deluge (live).
16. Mind Twist (live).
17. Promise of Power.
18. Semblance Anvil (the second).
19. Thoughtseize (the first, live).
20. Timely Reinforcements (live: against Burn it is the life buffer).
21. A tutor standing in for a slot.
22. Farewell (the one, live).
23. MANA within the quota.
24. Debt to the Deathless.
25. Semblance Anvil (the first).
26. Approach of the Second Sun.

**The land rule for surplus lands:** first a land that supplies no colour still missing (white and black, two of
each for Debt), then by `ManaSourceRank`, least flexible first. An Orzhov Basilica is shed before a basic while only
one other land is ours (it would bounce that land).

## Deck-specific exceptions

* **Approach after its first cast.** The cast is counted, so a copy back in hand is the win and is kept over
  everything. While it sits in the library the WIN slot is empty, and a tutor fills it.
* **Two Anvils ours**: Increasing Ambition's flashback costs {3}{B}, so every Ambition in hand sheds at step 6.
* **Farewell would exile our graveyard**: that is a cast-time mode choice, not a discard one. But while an Increasing
  Ambition is in our graveyard, a goldfish Farewell is worse than dead, which is why it sits at step 3.

## Where the duel differs from goldfish

The interaction goes from imprint fodder to real cards, each gated on a predicate: Thoughtseize and Mind Twist early,
Farewell and Toxic Deluge against boards, Timely against Burn and creature decks. One Farewell is kept just above the
mana. The WIN, ENGINE and FINISH tail is the same in both worlds.

## Open USER questions (each has a default; nothing waits on them)

1. **The imprint reserve**: protect one expendable sorcery per uncast Anvil in hand, so the Anvil has fodder?
   Default: **yes**.
2. **Increasing Ambition sheds early once its flashback is in reach** (it stays a two-card tutor from the
   graveyard)? Default: **yes, within two turns of reach**.
3. **No mana cap while Debt to the Deathless is held**? Default: **yes**.
4. **Use this ranking to ORDER the Anvil imprint menu** (move ordering only; the search still picks)? Default:
   **yes, once built**.
5. **Fix the routing first** (a `ReduceCostSorceriesProvider` ahead of the `anti` signature), since Anti-Lifegain's
   buckets are live on this deck today? Default: **yes**. This is the cast-order draft's finding too.
