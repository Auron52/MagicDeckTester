# Zombies: complete action-order draft for user review

**Status (2026-12-31):** Draft only. The current Zombies provider inherits
generic cast tiers; no position below is enabled. This covers the current
60-card goldfish main deck: thirteen distinct nonland names and Swamp.

| Position | Action | Reason and timing |
|---:|---|---|
| Land | Play a Swamp | Prefer the land drop before the selected casts; the drop may be declined. |
| 1 | Cast Dark Ritual | Its black mana can fund every later spell, including Culling's fodder or Undead Warchief. |
| 2 | Cast Culling the Weak | Use a selected sacrifice target already on board. When none exists, cast the selected fodder first; Gravecrawler is preferred fodder if it can be recast. The sacrifice choice remains searched. |
| 3 | Cast Undead Warchief | Its reduction saves generic mana on later Zombie casts that have a generic cost, and its lord effect applies in combat. The one-black-mana creatures receive no discount. |
| 4 | Cast Blood Scrivener | Put its empty-hand draw watcher on board before the next draw step. |
| 5 | Cast Gravecrawler | A cheap Zombie, and recoverable fodder for Culling. Its graveyard cast is a separate action at this position once another Zombie is controlled. |
| 6 | Cast Dread Wanderer | A cheap Zombie; its graveyard-return activation is separately searched when the hand-size condition is met. |
| 7 | Cast Diregraf Ghoul | A cheap Zombie that enters tapped. |
| 8 | Cast Death Baron | The static lord effect benefits later combat and adds black devotion. |
| 9 | Cast Lord of the Undead | Static lord and black devotion; its graveyard-return tap ability remains separate. |
| 10 | Cast Cemetery Reaper | Static lord and black devotion; its graveyard-exile/token tap ability remains separate. |
| 11 | Cast Lord of the Accursed | Static lord and devotion; its team-menace tap ability remains separate before combat when useful. |
| 12 | Cast Gray Merchant of Asphodel | After the selected black permanents, so its entry drain sees their devotion. |
| 13 | Cast Fleshbag Marauder | After Merchant and, when sacrificing our own creature, after combat so the sacrifice does not remove an attacker or devotion before Merchant. |

**Proposed, explicit exceptions to review:**

1. If Culling is selected but no creature is available to sacrifice, move the
   selected fodder cast before Culling. This only changes the order of those
   two selected actions; it does not authorize arbitrary movement of casts.
2. If Fleshbag can make an opponent sacrifice a creature and we can sacrifice
   a zero-devotion token or body while preserving our other devotion, cast it
   before Gray Merchant. If Fleshbag survives, its own black devotion then
   increases Merchant's drain. Otherwise keep Fleshbag after Merchant.

| Ability/action slot | Preferred window |
|---|---|
| Lord of the Undead: return a Zombie from the graveyard | Before its selected recast, and before Merchant if that recast adds devotion. The return opens a breakpoint. |
| Dread Wanderer: return itself from the graveyard | After enough hand casts meet its hand-size condition; before Merchant if its devotion matters. |
| Lord of the Accursed: give Zombies menace | After selected main-one casts, before combat when an opponent can block. |
| Cemetery Reaper: exile a graveyard card and make a Zombie token | After selected casts or combat unless that token is needed earlier as fodder; choose the exile target separately. |
| Fleshbag Marauder: each player sacrifices | Resolve on entry at its chosen cast slot; our sacrifice choice and the opponent's available creatures determine whether exception 2 applies. |

Reaper's token and a returned creature can open a breakpoint, after which
the selected continuation is reconsidered. Mana-source taps and Culling's
sacrifice target are payment/target decisions, not new cast-order slots.

The reviewed-order assertion, if approved, is that no other legal sequence
of the same selected actions plays better. A mana-analyzer counterexample
must be investigated and any useful exception reviewed before adoption.
The old 2026-11-26 miner found Dark Ritual before Warchief in 113 decisions,
with none favoring the reverse; an isolated Warchief override tied all 400
paired win turns, so that measurement alone does not settle this full order.
See `docs/design/analysis-zombies.md`, Stage 5g.
