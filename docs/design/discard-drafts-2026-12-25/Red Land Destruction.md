# Red Land Destruction: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** No deck provider exists, so the
deck sheds by the generic rule (highest mana value first, never a land). That rule discards Deus of Calamity first,
then Chandra and Jaya, and it holds every surplus Mountain. Card text comes from `cards.json` (Lightning Bolt,
Pyroclasm, Chandra, Torch of Defiance) and otherwise from `logs/control-decks/scryfall-oracle.json` and the drafts in
`logs/control-decks/Red Land Destruction/`.

## The deck, from the card text

60: 23 Mountain + Strip Mine (24 lands). Land destruction (17): 4 Molten Rain ({1}{R}{R}; 2 damage if the land was
nonbasic), 4 Roiling Terrain ({2}{R}{R}; damage equal to the land cards in **that player's** graveyard), 4 Pillage
({1}{R}{R}; artifact or land), 3 Ruination ({3}{R}; all nonbasic lands), 2 Stone Rain ({2}{R}). Burn: 4 Lightning
Bolt, 3 Pyroclasm (2 to each creature). 4 Shrine of Burning Rage (a counter each upkeep and per red spell we cast;
{3}, {T}, sacrifice: that much damage). Walkers: 4 Chandra, Torch of Defiance and 2 Jaya, Fiery Negotiator, both
**legendary**. 2 Deus of Calamity (a 6/6 trampler for five hybrid R/G pips, so {R}{R}{R}{R}{R} here; it destroys a
land when it deals 6+ to an opponent).

**Goldfish.** Since USER 2026-11-17 the passive opponent plays real lands, one a turn. Destroying them adds nothing to
the clock. What an LD spell is still worth: one Shrine counter (every spell here is red), Molten Rain's 2 against a
nonbasic, and Roiling Terrain's damage, which grows with the cracked fetches and destroyed lands in their graveyard.
The clock is Chandra (+1: 2 damage or a cast), Jaya's Monks, Deus, Bolt and the Shrines. Pyroclasm is dead (the
opponent's spawns never block) and it kills our own Monks.

**Duel.** LD is the plan. Three or four LD spells on turns 2-4 can strand an opponent on one or two lands, and late
LD against a six-land board is weak. Known gap: the duel forecast leaves lands out of its per-removal counterfactual,
so LD has no search value in the duel until LD-F lands (`control-decks-checkpoint.md`). These buckets state the
intended plan and are not tuned to that gap.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes, the only real site** | Little card flow (Chandra +1, Jaya -1), but one 3-4-mana spell a turn backs the hand up mid-game |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in the duel, if an opponent's forced discard reaches us | none in the small set |
| Activation discard costs, self-discard costs | no | none in the list |

Shape: `RedLandDestructionProvider::CleanupDiscardCandidates` returns the full order (via
`CleanupDiscardRankingWithOrder`), `CleanupDiscardShedStable() = false`, behind `MTG_RLD_BUCKET_DISCARD`, DEFAULT OFF
until approved. Virtual predicates answer `false` in goldfish, and `RedLandDestructionDuel` answers them:
* `LdWindow(s)`: the opponent controls at most 4 lands, or is short of a colour it needs (the LD-pays line).
* `SweeperLive(s)`: the Giants precedent. The opponent has or is profiled with X/1 and X/2 creatures (Stompy,
  Merfolk, Midrange Burn, Enchanted Evening's Opalescence-animated two-drops).
* `OppNonbasics(s)`: the opponent's nonbasic lands on the battlefield.

## Keep buckets (quota first, counting the battlefield)

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | MANA | Mountain, Strip Mine | 4 until a 5-drop is held (Deus), then 5. Strip Mine fills a MANA slot first: it is mana and an LD spell |
| 2 | WALKER | Chandra, Torch of Defiance; Jaya, Fiery Negotiator | 1 of each name. A second copy of a walker that is already ours is not dead (the legend rule lets the new one replace a spent one, at full loyalty), but it ranks with the overflow |
| 3 | LD | Molten Rain, Pillage, Roiling Terrain, Stone Rain, Ruination | duel inside `LdWindow`: 3. Outside it: 1 (a damage LD: Roiling Terrain or Molten Rain). Goldfish: 0 (each is only a Shrine counter) |
| 4 | THREAT | Deus of Calamity, Shrine of Burning Rage | Deus 1. Shrine 1 (a second Shrine counts the same spells, so it is not redundant, only slower) |
| 5 | BURN | Lightning Bolt | 2 |
| 6 | SWEEPER | Pyroclasm | 1 while `SweeperLive`, else 0 |

## Shed order, most expendable first (one step per position)

### Goldfish

1. Pyroclasm (dead, and it kills our Monks).
2. Ruination (no damage, no target that matters).
3. Stone Rain.
4. Pillage.
5. Surplus Mountain beyond the MANA quota (a Mountain before the Strip Mine).
6. Molten Rain (2 face damage only against a nonbasic).
7. A second Jaya while one is ours.
8. Roiling Terrain (its damage grows over the game).
9. A second Chandra while one is ours.
10. Shrine of Burning Rage beyond the first.
11. Lightning Bolt beyond two.
12. Deus of Calamity beyond the first.
13. Lightning Bolt (the two kept).
14. Shrine of Burning Rage.
15. Jaya.
16. Deus of Calamity.
17. MANA within the quota.
18. Chandra.

### Duel

1. Ruination while `OppNonbasics` < 2 (dead against Stompy).
2. Pyroclasm while `SweeperLive` is false.
3. Surplus Mountain beyond the quota.
4. LD beyond the LD quota, in this order: Stone Rain, Pillage, Ruination, Roiling Terrain, Molten Rain. Pillage
   moves after Molten Rain while the opponent has an artifact (Merfolk's Vial, Stompy's Sol Ring), and Ruination
   moves last while `OppNonbasics` >= 3 (it takes several lands for one card).
5. A second Jaya while one is ours.
6. A second Chandra while one is ours.
7. Pyroclasm beyond the first.
8. Shrine of Burning Rage beyond the first.
9. Lightning Bolt beyond two.
10. Deus of Calamity beyond the first.
11. Shrine of Burning Rage.
12. Pyroclasm (the one, `SweeperLive`).
13. Lightning Bolt (the two kept).
14. Jaya.
15. LD within the quota, in the step-4 order.
16. Deus of Calamity.
17. MANA within the quota.
18. Chandra.

Inside `LdWindow` the kept LD (step 15) ranks above Jaya, Bolt and the Shrine on purpose: early land destruction is
the deck's plan. Outside the window the quota drops to one, so the surplus LD sheds at step 4 anyway.

## Deck-specific exceptions

* **Strip Mine is never a surplus land while another Mountain is.** It is the only land that is also an LD spell.
* **Mana screw** (fewer than 3 lands on the battlefield): the MANA quota rises by one and every LD with a mana value
  above our land count plus one sheds before any land. A held Roiling Terrain does nothing on two lands.
* **Roiling Terrain late** (4 or more land cards in the opponent's graveyard): it counts as BURN and keeps a slot
  even outside `LdWindow`, ahead of the Bolts.

## Where the duel differs from goldfish

LD goes from Shrine fuel to the plan, but only early, hence `LdWindow`. Pyroclasm goes from dead to a real sweeper
against Stompy and Merfolk. Ruination depends on the opponent's nonbasics: it is dead against Stompy and a near
one-sided Armageddon against Merfolk (14 of 19 lands nonbasic). The walkers are over-valued in the duel on
`feature/control-mode` today (walkers cannot be attacked and loyalty is not projected). That changes their search
value, not this order.

## Open USER questions (each has a default; nothing waits on them)

1. **LD window and quota**: keep 3 LD while the opponent has 4 or fewer lands (or is short of a colour), then 1?
   Default: **yes**. The alternative is a fixed quota of 2.
2. **Order within the LD bucket**: shed Stone Rain, Pillage, Ruination, Roiling Terrain, then Molten Rain, with the
   Pillage and Ruination exceptions? Default: **as drafted**.
3. **Goldfish: are the LD spells shed before the surplus lands?** The draft keeps Molten Rain and Roiling Terrain
   above the surplus Mountains (damage) and sheds Ruination, Stone Rain and Pillage before them. Default: **as
   drafted**. The alternative is to keep every LD as Shrine fuel above the surplus lands.
4. **A second walker of a name that is ours**: overflow, not dead? Default: **overflow (refresh value)**.
