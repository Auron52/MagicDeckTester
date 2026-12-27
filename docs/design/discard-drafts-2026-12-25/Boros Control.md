# Boros Control: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. Card facts are from `cards.json`
on `wip/ctl-premerge`. The plan comes from `wip/castorder-a:docs/design/cast-order-drafts-2026-12-24/Boros Control.md`.

List (60): 4 Isochron Scepter, 1 Sol Ring; 4 Lightning Bolt, 4 Lightning Helix, 2 Magma Jet, 1 Boros Charm; 2 Orim's
Chant, 1 Everybody Lives!, 4 Unexpectedly Absent; 2 Pyroclasm, 1 Wrath of God, 1 Day of Judgment, 1 Farewell, 2
Jokulhaups; 2 Ajani Vengeant, 1 Elspeth, Sun's Champion, 3 Assemble the Legion. Lands (24): 2 Mountain, 4 Plains, 4
Clifftop Retreat, 4 Boros Garrison, 4 Rugged Prairie, 4 Sacred Foundry, 2 Arid Mesa.

## 1. The deck's plan, and why it discards

* **Control with three finishers:** Assemble the Legion (an enchantment that makes more hasty 1/1s every upkeep),
  Elspeth, and Ajani. Burn doubles as removal and reach.
* **Isochron Scepter** imprints an instant with mana value 2 or less (`etb_imprint_instant_max_mv 2`): Bolt, Helix,
  Magma Jet, Boros Charm, Orim's Chant, Everybody Lives!, or Unexpectedly Absent (X counts 0 in hand). In the duel,
  Scepter + Orim's Chant on the opponent's turn is a lock. In goldfish, Scepter + Helix or Bolt is a repeatable 3
  damage for {2}.
* **Jokulhaups** destroys all artifacts, creatures and lands. Planeswalkers and Assemble the Legion survive it, and
  Boros Charm's indestructible mode cast first makes it one-sided (both searched).
* **No discard outlet in the list.** The Scepter imprint is an exile, not a discard. The decision is the cleanup.
* **Goldfish:** the sweepers (Wrath, Day of Judgment, Farewell, Jokulhaups) are proposed goldfish NeverCast (plan Q10).
  Orim's Chant and Everybody Lives! do nothing against a passive opponent. Pyroclasm and Unexpectedly Absent only meet
  the passive opponent's tokens.

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring). |
| Scepter imprint | searched ETB variant (exile) | **Not this rule.** |

**Routing hazard.** The cast-order draft flags Arid Mesa (`fetch_land_types`) as a possible `anti` route. If the deck
routes to AntiLifegainProvider it inherits another deck's buckets. Check `--cast-order-report` first. The rule belongs
in the proposed `BorosControlProvider` (+ `BorosControlDuel`), behind `MTG_BOROS_CONTROL_BUCKET_DISCARD`, **default
OFF until the USER approves**.

## 3. Buckets, DUEL

Quotas count the battlefield as well as the hand. Keep priority, highest first:

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands, with one {R} and one {W} source among them | 4 |
| K2 | LOCK | one Isochron Scepter + one Orim's Chant | the pair, while no Scepter imprinted with Chant is ours |
| K3 | SWEEPER | by the sweeper order below | 1 while the opponent controls 2+ creatures or is a creature deck, else 0 |
| K4 | FINISHER | Assemble the Legion, Elspeth, Ajani Vengeant | 1 while none is ours |
| K5 | REMOVAL / BURN | Lightning Helix, Lightning Bolt, Unexpectedly Absent, Magma Jet, Boros Charm | 3, in this order |
| K6 | MANA-2 | lands | 6 while a 6-drop (Elspeth, Farewell, Jokulhaups) is kept, else 5 |
| K7 | SECOND ENGINE | a 2nd Scepter (imprint a burn spell), a 2nd finisher | 1 each |
| K8 | JOKULHAUPS | kept only while a planeswalker or Assemble is ours, or a Boros Charm is kept with it | 1 |
| K9 | OVERFLOW | extra sweepers, extra Chant, Everybody Lives!, extra burn, Sol Ring once 4+ lands are ours, lands beyond K6 | shed first |

**Sweeper order** (best first, one per position): 1 Wrath of God, 2 Day of Judgment, 3 Farewell, 4 Pyroclasm, 5
Jokulhaups. Stated exception: **Pyroclasm moves to first while every opposing creature has toughness 2 or less**, since
it is the cheapest. Every sweeper here also kills our own Soldier tokens, so that does not separate them.

**Shed order, most expendable first:** K9 (lands beyond K6; Everybody Lives!; a 2nd Orim's Chant; extra sweepers by the
sweeper order, worst first; extra burn by the K5 order, worst first; Sol Ring) -> K8 -> K7 -> K6 -> K5 -> K4 -> K3 -> K2
-> K1.

## 4. Buckets, GOLDFISH

Shed order, most expendable first, one bucket per position:
1. **DEAD:** Everybody Lives!, Orim's Chant, Wrath of God, Day of Judgment, Farewell, Jokulhaups (this order).
2. **NEAR-DEAD:** Pyroclasm, Unexpectedly Absent.
3. **SURPLUS LANDS** beyond 6 total (beyond 5 with no Elspeth kept).
4. **SURPLUS SCEPTERS** beyond the number of burn instants kept to imprint (each Scepter needs its own instant).
5. **SOL RING** once 4+ lands are ours.
6. **AJANI VENGEANT** (its -2 is 3 damage; +1 does little in goldfish).
7. **MAGMA JET.**
8. **ELSPETH, SUN'S CHAMPION.**
9. **BOROS CHARM** (4 to the face).
10. **LIGHTNING BOLT.**
11. **LIGHTNING HELIX.**
12. **ISOCHRON SCEPTER** (one, with an instant to imprint).
13. **LANDS** within 6.
14. **ASSEMBLE THE LEGION**: the best goldfish clock. Kept last.

## 5. Deck-specific exceptions

* **A Scepter needs an imprint.** A Scepter kept in hand keeps one instant with mana value 2 or less (duel: Orim's
  Chant, then Helix; goldfish: Helix, then Bolt) unless a Scepter already holds that imprint. The imprint order is the
  cast-order draft's separate question.
* **Colour floor:** never shed the last {R} source or the last {W} source (kept or on the battlefield) while a card
  needing that colour is kept. Rugged Prairie filters but makes no colour by itself; Boros Garrison makes both.
* **Jokulhaups is never kept to wipe our own board** when we have no walker, no Assemble and no Charm (K8). It is dead
  then.

## 6. Open USER questions (each with the default the draft takes)

1. **Duel lock first**: Scepter + Chant ahead of sweepers and finishers. **Default: yes.**
2. **Sweeper order** and the Pyroclasm exception. **Default: as listed.**
3. **Jokulhaups condition** (K8). **Default: as drafted.**
4. **Goldfish dead list** depends on plan Q10 (sweepers goldfish NeverCast). **Default: dead.**
5. **Assemble the Legion above Helix / Bolt in goldfish.** **Default: Assemble last.**
6. **One index or a searched bucket at the cleanup?** **Default: one index.**
