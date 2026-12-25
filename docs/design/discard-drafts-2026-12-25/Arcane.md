# Arcane: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** No deck provider exists, so the
deck sheds by the generic rule (highest mana value first, never a land). In practice that discards Ire of Kaminari,
then Rend Flesh and Eerie Procession, and it holds Evermind forever (it has no mana cost, so mana value 0).
Evermind is a card this deck never casts. Card text comes from `cards.json` (Wild Growth, Utopia Sprawl, Sol Ring)
and otherwise from `logs/control-decks/scryfall-oracle.json` and the drafts in `logs/control-decks/Arcane/`. Splice
(P19) and the Ascension copy (P19 + P12) are not built. Until they are, every Arcane card is a plain spell, and the
splice-aware rules below are provisional.

## The deck, from the card text

60: 22 lands, 4 Utopia Sprawl, 2 Wild Growth, Sol Ring, Kodama's Reach (an Arcane ramp sorcery). Arcane spells: 4
Reach Through Mists ({U}, draw), 4 Peer Through Depths ({1}{U}, take an instant or sorcery from the top five), 3
Eerie Procession ({2}{U} sorcery, tutor an Arcane card), 4 Glacial Ray ({1}{R}, 2 damage; splice {1}{R}), 3 Psychic
Puppetry ({1}{U}, tap or untap a permanent; splice {U}), 3 Evermind (no mana cost, so it can never be cast; splice
{1}{U}: draw), 4 Rend Flesh ({2}{B}, destroy a non-Spirit creature), 1 Wear Away ({G}{G}, destroy an artifact or
enchantment; splice {3}{G}), 1 Ire of Kaminari ({3}{R}, damage equal to the **Arcane cards in our graveyard**). 3
Pyromancer Ascension (a quest counter when we cast an instant or sorcery **with the same name as a card in our
graveyard**; at two counters it copies every instant and sorcery).

**The plan.** Glacial Ray spliced onto cheap Arcane hosts is the clock: Reach Through Mists + Ray = a card and 2
damage for {U}{1}{R}, and **a spliced card stays in hand**, so one Ray in hand is 2 damage on every host, and two
Rays on one host are 4. Pyromancer Ascension doubles it. Ire of Kaminari is the finisher.

**Two discard-as-resource facts, both from the oracle text:**
* **Ascension counts names in the graveyard, however the card got there.** A discarded duplicate (Reach #2 while Reach
  #1 stays in hand) makes the next cast of that name a quest counter. A spell that is merely spliced never reaches
  the graveyard and never counts.
* **Ire of Kaminari counts Arcane cards in the graveyard, however they got there.** Every card here except the lands,
  the two land Auras, Sol Ring and Ascension is Arcane, so a spell discard adds 1 to Ire.

**Hand size is a real pressure here.** The deck draws a lot (Reach, Evermind, Peer), and its splice cards are kept on
purpose, so cleanup discards are common, more than in any other deck in this batch.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes, often** | the main site |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in the duel, against an opponent's forced discard | none in the small set |
| Activation discard costs, self-discard costs | no | Zagoth and Ketria Triome cycling discard the Triome itself |
| Splice (revealing a card) | **not a discard**, and the ranking must not be read there | spliced cards stay in hand |

Shape: `ArcaneProvider::CleanupDiscardCandidates` returns the full order (via `CleanupDiscardRankingWithOrder`),
`CleanupDiscardShedStable() = false` (the Ascension and Ire rules depend on the graveyard, which each shed changes).
It sits behind `MTG_ARCANE_BUCKET_DISCARD`, DEFAULT OFF until approved. Duel predicates (false in goldfish, answered
by `ArcaneDuel` from the board and the opponent profile): `CreatureRemovalLive(s)` (the opponent has or is profiled
with creatures: Rend Flesh) and `DisenchantLive(s)` (an opposing artifact or enchantment: Wear Away, and Wear Away as
a splice).

## Keep buckets (quota first, counting the battlefield)

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | RAY | Glacial Ray | 2. A third is only a hard cast or Ascension fodder |
| 2 | MANA | lands, Utopia Sprawl, Wild Growth, Sol Ring; Kodama's Reach while the quota is short | 5. 6 while two or more splice cards are held (every splice costs mana) |
| 3 | ENGINE | Pyromancer Ascension | 1. A second one also copies, so it is not dead, but it starts at zero counters |
| 4 | HOSTS | Reach Through Mists, Peer Through Depths, Eerie Procession | 2 hosts. Reach is preferred, then Peer, then Eerie |
| 5 | REMOVAL | Rend Flesh (duel), Wear Away (duel) | duel: Rend Flesh 2 while `CreatureRemovalLive`, Wear Away 1 while `DisenchantLive`. Goldfish 0 |
| 6 | DRAW | Evermind | 1 |
| 7 | MANA ENGINE | Psychic Puppetry | 1 while a source making 2+ mana is ours (a Forest with Sprawl and/or Wild Growth, Sol Ring) |
| 8 | FINISHER | Ire of Kaminari | 1 once our graveyard holds 4+ Arcane cards. Before that it is overflow |

## Shed order, most expendable first (one step per position)

### Goldfish

1. Rend Flesh (no target, so it can be neither cast nor spliced onto).
2. Wear Away (no target).
3. Psychic Puppetry while no 2+-mana source of ours exists (it nets nothing).
4. Pyromancer Ascension beyond the first.
5. Surplus mana beyond the quota, in this order: a land Aura with no legal host (Utopia Sprawl with no Forest), then
   lands by `ManaSourceRank` (least flexible first), then Wild Growth, then Sol Ring.
6. Glacial Ray beyond two.
7. Evermind beyond one.
8. Psychic Puppetry beyond one.
9. Kodama's Reach (once the MANA quota is met).
10. Eerie Procession beyond the HOSTS quota.
11. Peer Through Depths beyond the HOSTS quota.
12. Reach Through Mists beyond the HOSTS quota.
13. Ire of Kaminari while fewer than 4 Arcane cards are in our graveyard.
14. Psychic Puppetry (the one).
15. Eerie Procession (within the quota).
16. Evermind (the one).
17. Peer Through Depths (within the quota).
18. Ire of Kaminari (4+ Arcane cards in our graveyard).
19. Reach Through Mists (within the quota).
20. Pyromancer Ascension.
21. MANA within the quota.
22. Glacial Ray (the two kept).

### Duel

1. Wear Away while `DisenchantLive` is false.
2. Rend Flesh while `CreatureRemovalLive` is false.
3. Pyromancer Ascension beyond the first.
4. Surplus mana beyond the quota (the step-5 order above).
5. Glacial Ray beyond two.
6. Evermind beyond one.
7. Kodama's Reach (once the MANA quota is met).
8. Eerie Procession beyond the HOSTS quota.
9. Peer Through Depths beyond the HOSTS quota.
10. Reach Through Mists beyond the HOSTS quota.
11. Rend Flesh beyond two.
12. Psychic Puppetry beyond one.
13. Ire of Kaminari while fewer than 4 Arcane cards are in our graveyard.
14. Eerie Procession (within the quota).
15. Psychic Puppetry (the one: in the duel also a tempo tap on an attacker or a land).
16. Evermind (the one).
17. Peer Through Depths (within the quota).
18. Ire of Kaminari (4+ Arcane in graveyard; any target, so also removal).
19. Wear Away (the one, live).
20. Reach Through Mists (within the quota).
21. Pyromancer Ascension.
22. Rend Flesh (the two kept, live).
23. MANA within the quota.
24. Glacial Ray (the two kept).

## Deck-specific exceptions (applied before the order above)

* **ASCENSION FEED.** While an Ascension is ours (or in hand and castable next turn) with fewer than two counters,
  promote ONE card to the front of the shed order. It must be an instant or sorcery whose name is not yet in our
  graveyard while another copy of that name stays in hand. Among those, take the name we cast most cheaply: Reach
  Through Mists, Glacial Ray, Peer Through Depths, Psychic Puppetry, Rend Flesh, Eerie Procession, Kodama's Reach
  (a full list, one per position). Glacial Ray qualifies only while two other Rays stay in hand. Evermind never
  qualifies (it is never cast). This is the deck's real discard-as-resource line: the discard is worth a quest
  counter.
* **IRE FEED (a tie-break only).** When two candidates sit in the same step, shed the Arcane card before the
  non-Arcane one while Ire of Kaminari is ours in hand or still in the library, because each Arcane discard is +1 Ire.
* **Evermind is never shed for being "uncastable".** Its value is the splice. The generic rule's opposite reading
  (mana value 0, so kept forever) is also wrong, and that is why it sits mid-order.

## Where the duel differs from goldfish

Rend Flesh and Wear Away turn from dead to removal, so they move from the head of the order to near the end, gated
by the board and opponent predicates. Ire of Kaminari is also a removal spell. Psychic Puppetry becomes a tempo tool
(tap an attacker at their combat, a land in their draw step) beyond its mana use. The small set forces no discard, so
the off-turn site waits for a widened duel set.

## Open USER questions (each has a default; nothing waits on them)

1. **Glacial Ray kept last, after the mana within quota?** It is the clock and stays in hand when spliced. Default:
   **yes, two Rays last**. The alternative is mana last.
2. **ASCENSION FEED promotion** (discard a duplicate whose name is not yet in the graveyard, while Ascension needs
   counters)? Default: **on**.
3. **Two hosts kept, Reach preferred, then Peer, then Eerie Procession?** Default: **as drafted**.
4. **Ire of Kaminari kept only from 4 Arcane cards in the graveyard**, shed before the hosts below that? Default:
   **4**.
5. **Splice cards beyond the quota** (a third Ray, a second Evermind or Puppetry): shed before the extra hosts?
   Default: **yes**. The extra splice copies add damage only with spare mana each turn.
