# Wizards: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** `WizardsProvider` (branch
`wip/ctl-w1`) overrides only the legend-rule keep (USER 2026-12-24: keep the card over its Archmage token). So
discard falls to the generic rule (highest mana value first, never a land), which discards Archmage of Echoes,
Azami and Step Through first and never sheds a surplus Island. Card text comes from `cards.json` (Stonybrook
Banneret, Aether Vial) and otherwise from `logs/control-decks/scryfall-oracle.json` and the drafts in
`logs/control-decks/Wizards/`.

## The deck, from the card text

60: 20 Island + Cavern of Souls, 4 Aether Vial. Every creature is a Wizard: 3 Azami, Lady of Scrolls (legendary; tap
an untapped Wizard: draw), 4 Patron Wizard ({U}{U}{U}; tap an untapped Wizard: counter target spell unless its
controller pays {1}), 4 Stonybrook Banneret (Merfolk and Wizard spells cost {1} less), 2 Naban, Dean of Iteration
(legendary; Wizard ETB triggers fire twice), 1 Archmage of Echoes (copies each Faerie or Wizard permanent spell), 4
Faerie Seer (flier, scry 2), 1 Sage of Epityr (order the top four), 2 Sea Gate Oracle, 2 Serum Visionary, 4 Aether
Channeler (Bird, bounce or draw), 1 Harbinger of the Seas (nonbasic lands are Islands), 1 Thassa's Oracle, 1
Triskaidekaphile (**no maximum hand size**; win at upkeep with exactly 13 cards; {3}{U}: draw), 1 Vedalken
AEthermage (flash 1/2; wizardcycling {3}). 4 Step Through (bounce two creatures; wizardcycling {2}).

**The plan.** Azami turns every Wizard into a draw per turn. Triskaidekaphile banks those draws for its 13-card win,
and Thassa's Oracle is the other alt-win. Fliers and islandwalk are the fallback clock.

**Hand size is central here.** Azami overfills the hand, so cleanup discards are frequent **until Triskaidekaphile is
on the battlefield. From then on the cleanup never discards** ("You have no maximum hand size"), and the buckets have
nothing to do.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes, often**, except while Triskaidekaphile is ours | the main site |
| Wizardcycling (Step Through, Vedalken AEthermage) | a self-discard, not a victim choice | the tutor's target is searched |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in the duel, against an opponent's forced discard | none in the small set |
| Activation discard costs | no | |

Shape: `WizardsProvider::CleanupDiscardCandidates` returns the full order (via `CleanupDiscardRankingWithOrder`),
`CleanupDiscardShedStable() = false`. It sits behind `MTG_WIZARDS_BUCKET_DISCARD`, DEFAULT OFF until approved. Duel
predicates (false in goldfish, answered by `WizardsDuel`):
* `CounterLive(s)`: the opponent casts spells worth taxing. Every small-set deck does, so this is true in the duel.
* `HarbingerLive(s)`: the opponent controls or is profiled with 2+ nonbasic lands (Merfolk, Enchanted Evening,
  Cyclone; not Stompy).
* `BounceLive(s)`: the opponent has creatures or Auras worth bouncing (Step Through's cast, Channeler's bounce mode).
* `OppCounters(s)`: the opponent profile holds counterspells (Cyclone's Remand). Cavern of Souls then matters.

## Keep buckets (quota first, counting the battlefield)

**Tutors fill empty slots** (the USER's Enchanted Evening ruling, 2026-11-26: *"Tutors should fill in spaces
(especially for lock pieces) that are empty rather than having their own buckets."*). Step Through (wizardcycling
{2}) and then Vedalken AEthermage ({3}) stand in for an ENGINE or WIN card that is neither in hand nor ours on the
battlefield, in this order: Azami, Triskaidekaphile, Thassa's Oracle. A cycler that fills no slot is a body or a spell
in its own right.

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | AZAMI | Azami, Lady of Scrolls (or a cycler standing in) | 1. She is legendary |
| 2 | MANA | Island, Cavern of Souls | 4. 5 while a 5-drop is held and no Banneret is ours (Archmage, Step Through's cast, Azami at full cost) |
| 3 | WIN | Triskaidekaphile, Thassa's Oracle | 1 each |
| 4 | DISCOUNT | Stonybrook Banneret | 2 (the discounts stack) |
| 5 | ENGINE | Aether Vial, Naban, Archmage of Echoes | 1 each (Naban is legendary) |
| 6 | COUNTER | Patron Wizard | duel: 2 while `CounterLive`. Goldfish: a body only |
| 7 | BODIES | every other Wizard | all of them while Azami is ours (each is a draw a turn). Otherwise 3 |

## Shed order, most expendable first (one step per position)

### Goldfish

1. Azami beyond the first.
2. Naban beyond the first.
3. Aether Vial beyond the first.
4. Stonybrook Banneret beyond two.
5. Surplus land beyond the MANA quota: Cavern of Souls first (here it taps {C} for anything but a creature spell),
   then Island.
6. Patron Wizard ({U}{U}{U}, never discounted, and its counter is inert here: a 2/2 body).
7. Harbinger of the Seas (a 2/2 here).
8. Sage of Epityr.
9. Step Through filling no slot.
10. Vedalken AEthermage filling no slot.
11. Faerie Seer.
12. Aether Channeler.
13. Sea Gate Oracle.
14. Serum Visionary.
15. Archmage of Echoes.
16. Naban.
17. Aether Vial.
18. Thassa's Oracle.
19. Stonybrook Banneret (the two kept).
20. Triskaidekaphile.
21. MANA within the quota.
22. Azami (or the cycler standing in for her).

### Duel

1. Azami beyond the first.
2. Naban beyond the first.
3. Aether Vial beyond the first.
4. Stonybrook Banneret beyond two.
5. Surplus land beyond the quota: Island first, then Cavern of Souls while `OppCounters` (it makes our Wizards
   uncounterable). Without `OppCounters`, Cavern first.
6. Harbinger of the Seas while `HarbingerLive` is false.
7. Sage of Epityr.
8. Faerie Seer.
9. Vedalken AEthermage filling no slot.
10. Step Through filling no slot, while `BounceLive` is false.
11. Sea Gate Oracle.
12. Serum Visionary.
13. Step Through filling no slot, while `BounceLive` (two opposing creatures to hand).
14. Aether Channeler (its bounce mode is tempo removal).
15. Harbinger of the Seas (`HarbingerLive`: a Blood Moon on their nonbasics).
16. Archmage of Echoes.
17. Naban.
18. Aether Vial.
19. Thassa's Oracle.
20. Stonybrook Banneret (the two kept).
21. Triskaidekaphile.
22. Patron Wizard beyond the first.
23. MANA within the quota.
24. Patron Wizard (the first).
25. Azami (or the cycler standing in).

## Deck-specific exceptions

* **Triskaidekaphile on the battlefield**: no cleanup discard happens at all, so nothing here runs. The draft adds no
  rule about the 13-card count. A hand above 13 is fixed by casting, not by discarding.
* **Triskaidekaphile in hand, castable next turn**: kept above MANA (the generic rule's MV ordering would already
  keep it; the buckets must too).
* **Azami on the battlefield**: the BODIES quota lifts to all, so a castable Wizard always outranks a surplus land.
  With an Archmage of Echoes also ours, each cast Wizard is two bodies, so cheap Wizards (Faerie Seer, Sage of
  Epityr) move up three steps.
* **The legend rule** (Azami, Naban): the USER's 2026-12-24 ruling keeps the card over its Archmage token. A
  duplicate in hand is dead while the first is ours (steps 1-2).

## Where the duel differs from goldfish

Patron Wizard goes from the weakest body to the second-last card kept, because each untapped Wizard becomes a
counter tax. Harbinger depends on the opponent's nonbasics. Step Through's cast and Channeler's bounce become
removal. Cavern of Souls matters only against counterspells. Bodies also block in the duel, and Azami draws tap
them, which is a search question, not a discard one.

## Open USER questions (each has a default; nothing waits on them)

1. **Wizardcycling cards stand in for a missing Azami, then Triskaidekaphile, then Thassa's Oracle** (the EE
   tutor-fill doctrine)? Default: **yes, Step Through before AEthermage**.
2. **Goldfish Patron Wizard as the first body shed** (its counter is inert, {U}{U}{U}, never discounted)? Default:
   **yes**.
3. **With Azami ours, every castable Wizard outranks a surplus land**? Default: **yes**.
4. **Duel Patron Wizard kept second-last** (just under Azami, above the mana)? Default: **yes, at least the first
   copy**.
