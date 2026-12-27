# Pinger: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** The deck has no provider of its
own. The routing scan sends it to `CreatureBurnProvider` (through `RedElementalsProvider`), which has no discard
hook, so it sheds by the generic rule (highest mana value first, never a land). That rule discards Niv-Mizzet first,
then Master of Cruelties, which are the deck's two finishers. Card text comes from `cards.json` (Curiosity, Goblin
Fireslinger, Niv-Mizzet, the Firemind, Vulshok Sorcerer, Lightning Greaves, Izzet Signet, Mind Stone) and otherwise
from `logs/control-decks/scryfall-oracle.json` and the drafts in `logs/control-decks/Pinger/`.

## The deck, from the card text

60: 23 lands (2 Izzet Boilerworks, 2 Rakdos Carnarium, 1 Dimir Aqueduct, 2 Crumbling Necropolis among them), Izzet
Signet, Mind Stone ({1}, {T}, sacrifice: draw). Pingers: 4 Goblin Fireslinger ({T}: 1 damage to target **player or
planeswalker**), 3 Vulshok Sorcerer (haste; {T}: 1 to any target), 4 Razorfin Hunter ({T}: 1 to any target), 4
Goblin Sharpshooter (doesn't untap normally; untaps whenever a creature dies; {T}: 1 to any target). 2 Niv-Mizzet,
the Firemind (**legendary**; whenever we draw, 1 damage to any target; {T}: draw). 4 Curiosity (whenever the
enchanted creature deals damage to an opponent, we may draw). 2 Chandra's Spitfire (flier; +3/+0 whenever an opponent
is dealt noncombat damage). 4 Master of Cruelties (first strike, deathtouch; attacks alone; unblocked, the player's
life becomes 1). Equipment: 4 Basilisk Collar (deathtouch, lifelink), 2 Gorgon's Head (deathtouch), 2 Lightning
Greaves (haste, shroud, equip {0}).

**The plan.** Curiosity on Niv-Mizzet is a loop: each draw pings the opponent, and each ping draws. Master of
Cruelties sets the opponent's life to 1 and any ping finishes. Pings before combat pump Spitfire.

**Goldfish versus duel.** Deathtouch has no reader against the passive opponent, and lifelink adds nothing to the
clock, so both Equipment are dead in goldfish. In the duel a deathtouch pinger kills any creature with one ping, and
Goblin Sharpshooter with deathtouch untaps on each death: a repeatable sweeper. Lifelink is a race tool against
Midrange Burn.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes, the only real site** | card flow from Curiosity, Niv's {T} draw and Mind Stone |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in the duel, against an opponent's forced discard | none in the small set |
| Activation discard costs, self-discard costs | no | |

Shape: a new `PingerProvider` (routed ahead of the `cburn` signature) with `CleanupDiscardCandidates` returning the
full order (via `CleanupDiscardRankingWithOrder`), `CleanupDiscardShedStable() = false`. It sits behind
`MTG_PINGER_BUCKET_DISCARD`, DEFAULT OFF until approved. Duel predicates (false in goldfish, answered by
`PingerDuel`):
* `CreaturesLive(s)`: the opponent has or is profiled with creatures (deathtouch matters).
* `LifelinkLive(s)`: the opponent is a burn or race deck (Midrange Burn).
* `RemovalThreat(s)`: the opponent profile holds targeted creature removal (Greaves' shroud and a second Niv
  matter).

## Keep buckets (quota first, counting the battlefield)

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | COMBO | Niv-Mizzet, the Firemind; Curiosity | Niv 1 (legendary). Curiosity 1 for the loop, plus 1 more as a draw engine on a pinger |
| 2 | MANA | lands, Izzet Signet, Mind Stone | 5 (Master of Cruelties). 6 while Niv is held and not yet cast |
| 3 | FINISHER | Master of Cruelties | 1 (it attacks alone, so a second is overflow) |
| 4 | PINGERS | Vulshok Sorcerer, Razorfin Hunter, Goblin Fireslinger, Goblin Sharpshooter | 3 |
| 5 | PUMP | Chandra's Spitfire | 1 |
| 6 | HASTE | Lightning Greaves | 1 |
| 7 | DEATHTOUCH | Basilisk Collar, Gorgon's Head | duel 1 while `CreaturesLive` (Collar preferred). Goldfish 0 |

## Shed order, most expendable first (one step per position)

### Goldfish

1. Gorgon's Head (no reader for deathtouch).
2. Basilisk Collar (no reader for deathtouch; lifelink adds nothing to the clock).
3. Niv-Mizzet beyond the first (legend).
4. Master of Cruelties beyond the first.
5. Lightning Greaves beyond the first.
6. Surplus mana beyond the quota: lands by the land rule below, then Izzet Signet, then Mind Stone (it cashes in
   for a card).
7. Pingers beyond the quota, in this order: Goblin Sharpshooter (here it pings once and stays tapped), Goblin
   Fireslinger, Razorfin Hunter, Vulshok Sorcerer.
8. Curiosity beyond two.
9. Chandra's Spitfire beyond the first.
10. Lightning Greaves (the one).
11. Chandra's Spitfire (the one).
12. Curiosity (the second).
13. Pingers within the quota, in the step-7 order.
14. Master of Cruelties.
15. MANA within the quota.
16. Curiosity (the first).
17. Niv-Mizzet.

### Duel

1. Gorgon's Head while `CreaturesLive` is false.
2. Basilisk Collar while `CreaturesLive` and `LifelinkLive` are both false.
3. Surplus mana beyond the quota (the goldfish step-6 order).
4. Master of Cruelties beyond the first.
5. Niv-Mizzet beyond the first. In the duel it is a backup against removal, so it is overflow, not first.
6. Deathtouch Equipment beyond the quota: Gorgon's Head before Basilisk Collar.
7. Lightning Greaves beyond the first.
8. Pingers beyond the quota, in this order: Goblin Fireslinger (it cannot hit a creature), Razorfin Hunter, Vulshok
   Sorcerer, Goblin Sharpshooter (with deathtouch it is the machine gun).
9. Curiosity beyond two.
10. Chandra's Spitfire beyond the first.
11. Chandra's Spitfire (the one: also a flying blocker).
12. Curiosity (the second).
13. Lightning Greaves (the one). It moves after the kept pingers while `RemovalThreat` (shroud protects Niv or a
    deathtouch pinger).
14. Master of Cruelties.
15. Pingers within the quota, in the step-8 order.
16. The kept deathtouch Equipment.
17. MANA within the quota.
18. Curiosity (the first).
19. Niv-Mizzet.

**The land rule for surplus lands:** first a land that supplies no colour still missing (blue and red for Niv,
black for Master), then by `ManaSourceRank`, least flexible first. A karoo is shed before a basic while only one
other land is ours (it would bounce that land).

## Deck-specific exceptions

* **Niv-Mizzet and Curiosity both held**: both are kept over everything (the loop wins on resolution). A Curiosity
  is never shed while Niv is ours on the battlefield without one, even if the PINGERS quota is short.
* **Lightning Greaves on Niv blocks Curiosity** (shroud binds our own targeting). With Niv ours and Curiosity in
  hand, Greaves sheds before every pinger.
* **Master of Cruelties with a ready pinger ours**: the turn it connects wins, so Master moves above the pingers in
  both worlds (it already is in goldfish, and in the duel it moves after step 15).

## Where the duel differs from goldfish

The Equipment go from the head of the order to the tail, gated on the opponent's creatures (and lifelink on a burn
opponent). Goblin Sharpshooter goes from the worst pinger to the best, and Goblin Fireslinger the reverse (it can
only hit a player or planeswalker). A second Niv-Mizzet becomes insurance against removal. Master of Cruelties is
blockable, so the opponent will chump it.

## Open USER questions (each has a default; nothing waits on them)

1. **Both Equipment are the first goldfish discards** (deathtouch inert, lifelink no clock)? Default: **yes**.
2. **A second Curiosity kept as a draw engine on a pinger**, above the extra pingers? Default: **yes, two Curiosity
   in total**.
3. **Duel pinger order**: shed Goblin Fireslinger, Razorfin Hunter, Vulshok Sorcerer, then Goblin Sharpshooter? The
   goldfish order is the reverse at both ends. Default: **as drafted**.
4. **Duel deathtouch quota of one** (Collar over Gorgon's Head), or two against creature-heavy opponents (Stompy,
   Merfolk)? Default: **one, two against a profile with 12+ creatures**.
