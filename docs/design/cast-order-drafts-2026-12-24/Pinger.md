# Pinger: cast-order draft (2026-12-24, for USER review)

**Status: (D) generic tiers only, agent draft below.** The deck has no provider of its own yet. On my reading of the
routing scan, Razorfin / Vulshok / Fireslinger's `tap_ping_damage` routes it to **`CreatureBurnProvider`** (the `cburn`
signature is tested before `niv`, which Niv-Mizzet and Curiosity would set), and that provider inherits the generic
order: rocks 5, creatures 10, others 20. Pinger needs its own `PingerProvider` routed ahead of `cburn`. Its duel
behaviour differs from Creature Burn's: Creature Burn folds pings to the face at our end step, while Pinger holds pingers
up (PG3) and targets creatures (PG2/PG4).

Card facts: `src/cards/data/cards.json`, plus `wip/ctl-w1` for Razorfin, Crumbling Necropolis and Dimir Aqueduct. The
five unimplemented cards come from `logs/control-decks/Pinger/*.json` and `scryfall-oracle.json`.

## Mechanism

* **Order.** `PingerProvider::CastOrderRank`, distinct rank per card, keyed on params, plus `CastOrderTotalByName`. It
  sits behind `MTG_PINGER_ORDER`, default OFF until the USER approves. The same order serves goldfish and the duel's
  own-turn search.
* **Equips.** Equip activations follow the casts (the KittyEquipment precedent: "equip abilities last").
* **Pings are activations, not casts.** In goldfish they are folded to our end step (PingDorkEndSweep / Finish). In the
  duel they become searched targets on our turn (E1/PG2) and responder options on theirs (PG4). Neither is part of this
  order.
* **No main 2.** `DeckUsesSecondMain` is false, so every cast is main 1 in goldfish and duel (README question).

## Proposed order (one card per position)

| # | Card | main (if m2 existed) | Why |
|---:|---|---|---|
| 1 | Land drop | m1 | A fetch (Bloodstained Mire) cracks on play. A karoo (Izzet Boilerworks, Dimir Aqueduct, Rakdos Carnarium) is already deferred until after the casts by the engine (`karoo_deferred`), so it returns a land whose mana is spent. Crumbling Necropolis enters tapped. |
| 2 | Izzet Signet | m1 | Mana rock first (generic tier 5). Its {U}{R} fixes Niv's {U}{U}{R}{R} and Razorfin's {U}{R}. It goes before Mind Stone so that the Stone's {C} can feed the Signet's {1}. |
| 3 | Mind Stone | m1 | Rock. Its sacrifice-draw is a late activation (with Niv out it also pings). |
| 4 | Goblin Fireslinger | both | Cheapest pinger first. Among #4-#7 no card text separates the pingers, so the order is mana value, then name. |
| 5 | Razorfin Hunter | both | MV 2 pinger, summoning-sick unless Greaves. |
| 6 | Goblin Sharpshooter | both | MV 3. It stays tapped after one ping and untaps on any creature death. Casting does not interact with that. |
| 7 | Vulshok Sorcerer | both | MV 3, haste: it pings this turn wherever it sits in the casts. |
| 8 | Chandra's Spitfire | m1 | *"Whenever an opponent is dealt noncombat damage, +3/+0"*. It must be on the battlefield before this turn's pings and Niv draw-pings, so it goes ahead of Niv. |
| 9 | Master of Cruelties | m1 | Attacks alone, and an unblocked attack sets life to 1, so any ping kills. It needs Greaves to attack the turn it lands (equip follows the casts). Duel: the best blocker (first strike + deathtouch). |
| 10 | Niv-Mizzet, the Firemind | m1 | Ahead of Curiosity (its best host: the draw/ping loop) and ahead of any draw this turn, so every draw pings. |
| 11 | Curiosity | m1 | Enchant creature: its host must already be in play. The host is a searched variant. It goes before every equip, because a Greaves'd creature has shroud and cannot be enchanted by us (CR 702.18a, modelled). |
| 12 | Basilisk Collar | m1 | Cast {1}, equip {2} later. Goldfish: lifelink only, nearly dead. Duel: the engine card (a deathtouch pinger kills any creature). |
| 13 | Gorgon's Head | m1 | Collar without lifelink. After Collar: same role, less text. |
| 14 | Lightning Greaves | m1 | Last cast. Its equip {0} must come **after** Collar / Head equip onto the same creature: shroud makes Collar's equip illegal afterwards, while Collar-then-Greaves reaches every board Greaves-then-Collar does, and more. So this is a sound ordering and costs no line. |

## Goldfish vs duel

The cast order is the same for both. The differences sit in activations and targets (pending W1-2, E1/PG2-PG4):
* the end-step ping sweep must not fold away holding pingers up through the opponent's turn;
* ping and equip targets become real choices.

For the USER's review, **orders only, nothing removed** (both choices stay searched):
* **Collar / Head equip-target order:** Goblin Sharpshooter (machine gun: each kill untaps it), Vulshok Sorcerer,
  Razorfin Hunter, Niv-Mizzet, Master of Cruelties, Chandra's Spitfire, Goblin Fireslinger. Fireslinger last because its
  ping hits players only, so Collar gives it lifelink only.
* **Curiosity host order:** Niv-Mizzet, Goblin Sharpshooter, Vulshok Sorcerer, Razorfin Hunter, Goblin Fireslinger,
  Chandra's Spitfire, Master of Cruelties. Master is last because it deals no combat damage when unblocked.

## Provisional positions

Not implemented (W1-2): Basilisk Collar, Gorgon's Head, Goblin Sharpshooter, Chandra's Spitfire, Master of Cruelties.
Razorfin, Crumbling Necropolis and Dimir Aqueduct are data on `wip/ctl-w1` (W0b). Curiosity on a non-Niv pinger does
not draw yet (E2).

## Questions for the USER

1. **Equip-target and Curiosity-host orders above** (provider ORDER, both searched)? Default: **as listed**.
2. **Master of Cruelties in the duel:** do you hold it back as a blocker more often than you attack alone with it?
   This is not a cast-order item, but it decides whether #9 wants a hold preference later. Default: no preference; the
   search decides.
3. **A searched main 2 for this deck in the duel** (README-batch-D). Default: no change.
