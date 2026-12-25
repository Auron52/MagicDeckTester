# Blue Lifegain: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. Card facts are from `cards.json`
on `wip/ctl-premerge`. The plan comes from `wip/castorder-b:docs/design/cast-order-drafts-2026-12-24/Blue Lifegain.md`.

List (60): 4 Ivory Tower, 2 Venser's Journal, 1 Well of Lost Dreams, 1 Alhammarret's Archive, 1 Aetherflux Reservoir, 4
The One Ring, 1 Scroll Rack, 2 Copy Artifact; 4 Paradox Haze, 4 Land Tax, 2 Porphyry Nodes; 4 Fabricate, 2 Trinket
Mage, 3 Foil. Lands (25): 4 Reliquary Tower, 5 Island, 6 Plains, 2 Hallowed Fountain, 3 Dimir Aqueduct, 4 Azorius
Chancery, 1 Academy Ruins. Side zone: 2 Ancestral Vision (not reachable).

## 1. The deck's plan, and why it discards

* **The hand is the life engine.** Ivory Tower: at our upkeep gain (cards in hand - 4). Venser's Journal: gain one per
  card in hand. Paradox Haze gives us an extra upkeep step (every upkeep trigger runs again). Alhammarret's Archive
  doubles lifegain and draws. Well of Lost Dreams turns lifegain into draws. Aetherflux Reservoir gains per spell, and
  at 51+ life its 50 damage is the win. The One Ring draws (and later bleeds burden life).
* **So a cleanup discard is a real cost:** every card shed is a point of life per Ivory Tower and per Journal, per
  upkeep step, for as long as the hand stays big.
* **The fix is to stop discarding at all.** Reliquary Tower (a land) and Venser's Journal each give *"no maximum hand
  size"*. **While either is ours there is no cleanup discard.**
* **Land Tax** puts three basics into hand at our upkeep while the opponent controls more lands. Those basics are the
  natural cleanup fodder.
* **Foil** can be cast by discarding an Island CARD and another card (`pitch_alt_cost_discard`; the Island land subtype:
  Island and Hallowed Fountain count, Dimir Aqueduct and Azorius Chancery do not).
* **Goldfish:** Foil is a dead counter (only the self-target rider). Porphyry Nodes kills the least-power creature each
  upkeep, which in goldfish is our own Trinket Mage, and it is sacrificed when no creature is left. **Scroll Rack's
  activation is DEFERRED (P17): today it is a {2} artifact with no effect** (it still counts as an artifact spell for the
  Reservoir).
* **Legends:** The One Ring and Alhammarret's Archive are legendary. A spare One Ring is still worth something: casting
  it again resets the burden counters and gives protection again (the legend rule keeps the new one).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7), **only while no Reliquary Tower and no Venser's Journal is ours** | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Foil's alternative cost (duel) | the duel driver's pitch SETS (`PitchSets`: every legal pair, identity-folded, in hand order) | **Not reached today.** The pair is fully searched, with no provider ordering. If a provider ORDER hook is added, it should read this shed order (Q5). |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring), and it applies even with a Reliquary Tower out. |

Provider: none names the deck. The generic max-MV shed would throw away Alhammarret's Archive, Venser's Journal and the
Reservoir first: the engine pieces. The rule belongs in the proposed `BlueLifegainProvider` (+ `BlueLifegainDuel`),
behind `MTG_BLUE_LIFEGAIN_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Buckets (goldfish; the duel changes are in section 4)

Quotas count the battlefield as well as the hand. Keep priority, highest first:

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | NO-MAX-HAND FIX | Reliquary Tower (then Venser's Journal, which is also K3) | 1, while neither is ours |
| K2 | MANA | lands, with at least one {U} and one {W} source among them | 5 (Journal and Archive cost 5) |
| K3 | ENGINE | Aetherflux Reservoir, The One Ring, Paradox Haze, Ivory Tower, Venser's Journal, Well of Lost Dreams, Alhammarret's Archive | 1 of each name, net of the battlefield |
| K4 | TUTORS | Fabricate, Trinket Mage: each fills an EMPTY engine slot (the EE precedent); Trinket Mage only while an Ivory Tower is left in the library | 1 per empty slot |
| K5 | LAND TAX | Land Tax | 1, while none is ours |
| K6 | COPY ARTIFACT | Copy Artifact while a Reservoir, One Ring, Journal or Archive is ours to copy | 1 |
| K7 | MORE TOWERS | Ivory Tower beyond the first (each copy stacks its gain) | no cap |
| K8 | OVERFLOW | a 2nd Paradox Haze, a 2nd Land Tax, a spare One Ring, a 2nd Journal, tutors filling no slot, lands beyond K2 | shed first |
| K9 | DEAD | Scroll Rack, Porphyry Nodes, Foil | shed before everything |

**Shed order, most expendable first:**
1. K9 DEAD: Scroll Rack, Porphyry Nodes, Foil (this order).
2. K8, lands first, in this order (one name per position):
   1. Reliquary Tower, but only while a Reliquary Tower or a Venser's Journal is already ours (it is then a colourless
      land; while it is the K1 fix it is never shed);
   2. Plains (a surplus basic: Land Tax refills them);
   3. Island;
   4. Dimir Aqueduct (its {B} is unused);
   5. Azorius Chancery;
   6. Hallowed Fountain;
   7. Academy Ruins.

   The colour floor (one {U} and one {W} source, counting the battlefield) overrides this order. Then tutors filling no
   slot (Trinket Mage, then Fabricate), a 2nd Land Tax, a 2nd Paradox Haze, a 2nd Venser's Journal, a spare One Ring.
3. K7, K6, K5, K4 (a tutor sheds with the slot it fills, just before the real card would).
4. K3, in this order (first shed first): Well of Lost Dreams, Alhammarret's Archive, Venser's Journal, Ivory Tower,
   Paradox Haze, The One Ring, Aetherflux Reservoir.
5. K2, then K1.

## 4. Duel changes

* **Foil is live.** It moves out of DEAD into a PROTECTION bucket between K3 and K4: 1 Foil, plus **one Island card
  kept for its pitch** (Island or Hallowed Fountain; Aqueduct and Chancery do not count).
* **Porphyry Nodes is live against creature decks** (Stompy, Merfolk): it kills their smallest creature every upkeep,
  twice with a Paradox Haze. It joins the PROTECTION bucket while the opponent controls a creature and we control none,
  and stays DEAD otherwise.
* **The One Ring's protection** ("protection from everything until your next turn" when cast) makes a spare One Ring
  worth more in the duel. It moves from OVERFLOW to just above K7.
* **Land Tax** needs the opponent to control more lands. Against the small set it triggers less often than in goldfish,
  but the order does not change.

## 5. Deck-specific exceptions

* **Never discard a Reliquary Tower while neither a Reliquary Tower nor a Venser's Journal is ours.** It ends every
  future cleanup discard, and it is also a land drop.
* **Duel: never discard the last Island card while a Foil is kept.**
* **Discarding at all is the cost to avoid.** With a Reliquary Tower in hand and a land drop open, the search should
  play it before the cleanup. A Tower still in hand at the cleanup is one the search chose to hold (for example, under
  Land Tax, where holding lands keeps the opponent ahead in lands).

## 6. Open USER questions (each with the default the draft takes)

1. **Engine shed order** (K3, step 4): Well first, then Archive, Journal, Ivory Tower, Haze, One Ring, with the
   Reservoir kept last. **Default: as listed.**
2. **Surplus basics as the first non-dead discard** (they are Land Tax's output). **Default: yes.**
3. **Porphyry Nodes in the duel** (live only while the opponent has a creature and we have none). **Default: as
   drafted.**
4. **Scroll Rack is dead until its activation is built** (P17 deferral). **Default: dead.**
5. **Foil's pitch pair**: today every legal pair is searched in hand order, with no provider order. Should a later
   provider ORDER hook for pitch costs read this shed order? **Default: yes, when such a hook is built (an order only,
   nothing removed).**
6. **One index or a searched bucket at the cleanup?** **Default: one index.**
