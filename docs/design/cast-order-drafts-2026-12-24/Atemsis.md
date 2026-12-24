# Atemsis: cast-order draft (2026-12-24, agent draft, USER to review)

**Status: (D) no order exists.** No provider names the deck. From the routing code (read, not run), nothing in the
list trips an archetype signature (Myriad Landscape uses `land_search_count`, not `fetch_land_types`), so it would play
on Generic tiers:
* Sol Ring at 5;
* Medallion at 16;
* everything else at 20, with ties decided by hand order. Ponder, Flow, Lórien and Cruise are ORDER-OPAQUE, so they
  stay in plan order.

**Mechanism:** an own `AtemsisProvider` with the EE full-table shape:
* rank = 10 x position;
* `CastOrderTotalByName` and `OrderOpaqueCastsByRank` true;
* ability rows through `CastOrderActionRank`;
* a conditional `MainPhaseOverride` (the Atemsis attack turn, below).

`AtemsisDuel : DuelBase<AtemsisProvider>` inherits all of it. As in Counterspells, the order covers only what the
search casts on our own turn; holding up countermagic is WP-C6, not this table.

## Proposed order (own turn)

| Pos | Item | Main (gf / duel) | Why |
|---:|---|---|---|
| 1 | Sol Ring | m1 / m1 | The rock comes first, so its mana is available to the rest of the line. |
| 2 | Myriad Landscape: fetch two basics (ability) | m1 / m1 (or end step) | It **shuffles**, so it must come before every top-setter (Ponder, the Sanctuary trigger). Its two Islands also raise Flow of Knowledge's count. In a duel its home is the opponent's end step once that window exists. |
| 3 | Lórien Revealed: islandcycling {1} (ability) | m1 / m1 | Finds the land for this turn's drop. It also shuffles, so it goes before the top-setters. |
| 4 | Land drop (Island; Mystic Sanctuary with its recur-to-top trigger; Jwari Ruins / Silundi Isle back faces) | m1 / m1 | Before the draws: Flow counts Islands at resolution, and an untapped Sanctuary's top-set must come before the draws that pick it up. See Q1. |
| 5 | Ponder | m1 / m1 | The cheapest look ({U}, which Medallion does not discount). |
| 6 | Atemsis, All-Seeing: loot {2}{U} (ability) | m1 / m1 | Card selection early, but only on a turn Atemsis does not attack (the loot taps it). The search makes that choice. The discard feeds delve. |
| 7 | Slip Through Space | m1 / m1 | A cantrip, and "unblockable" must land before combat on the Atemsis attack turn. It is colourless (devoid), so Medallion does not reduce it. |
| 8 | Archmage's Charm (draw-two mode) | m1 / m2 | {U}{U}{U}, which Medallion cannot reduce: draw before committing to Medallion. |
| 9 | Sapphire Medallion | m1 / m2 | Before every discounted blue spell below. |
| 10 | Teferi, Mage of Zhalfir | m1 / **m1** | **Duel:** while Teferi is out, the opponent can cast spells only at sorcery speed, so nothing we cast after him can be countered or answered at instant speed (Merfolk's Hexcatcher, Cyclone's Remand, Burn's burn at Atemsis). He therefore goes before every big spell below. In goldfish he is a 3/4 flash body. |
| 11 | Narset, Parter of Veils | m1 / m1 | Her static (opponent draws capped at one per turn) starts this turn. |
| 12 | Narset: -2 dig (ability) | m1 / m1 | Immediately after her (information). Any noncreature, nonland card it finds is castable later in the turn. |
| 13 | Silundi Vision | m1 / m2 | A dig for an instant or sorcery (information) before the big draws. In a duel its home is the opponent's end step. |
| 14 | Cryptic Command (draw + tap / draw + bounce) | m1 / m1 | Before combat on an attack turn: "tap all creatures your opponents control" removes the fliers and reach creatures that could block Atemsis, and bounce removes one. Otherwise it is an expensive draw. |
| 15 | Flow of Knowledge | m2 / m2 | After the drop and Myriad (maximum Islands). Its discard 2 feeds delve and puts Commit in the graveyard for Memory. |
| 16 | Lórien Revealed (cast, draw 3) | m2 / m2 | The sorcery draw goes after the instant draws (those are held in a duel). |
| 17 | Treasure Cruise | m2 / m2 | Delve goes after everything that fills the graveyard this turn. Exiling with delve must not take Commit // Memory (searched pin). |
| 18 | Dig Through Time | m2 / m2 | as 17 (an instant, so in a duel it is held for the end step) |
| 19 | Atemsis, All-Seeing (cast) | m2 / m2 | No haste, so main 2. In a duel with Teferi out, flash it in at the opponent's end step. |
| 20 | Commit (own-turn use: tuck an opposing nonland permanent) | - / m1 | Duel only. Before combat when it removes a blocker of Atemsis. |
| 21 | Memory (aftermath, from the graveyard) | m2 / m2 | **Last**: it shuffles our hand and graveyard away. Every card worth casting goes first, delve uses the graveyard first, then refill seven. |
| 22 | Counterspell | (resp.) | Positions 22-25 are response-only cards: never own main-phase casts (goldfish: a dominated self-counter rider). Listed only so the list is total. |
| 23 | Memory Lapse | (resp.) | goldfish_inert |
| 24 | Jwari Disruption (front face) | (resp.) | goldfish_inert. Its land face is covered at position 4. |
| 25 | Dismiss | (resp.) | |

## The Atemsis attack turn (main-phase rule, both modes)

Atemsis's trigger counts the hand's **distinct mana values at combat damage**. The values available in this list are
0, 1, 2, 3, 4, 5, 6, 8 and 10 (Commit // Memory counts as 10 in hand). Every main-1 cast removes a value from the
hand. So on a turn when an untapped, non-sick Atemsis can attack:
* every cast that is not needed before combat is **classified m2**;
* Slip Through Space, Cryptic's tap or bounce, Commit on a blocker, and Teferi in a duel stay **m1**;
* Ponder and the loot stay **both**, because a draw can complete the six-value set before damage.

A scalar per-card classification cannot express this. It needs a conditional `MainPhaseOverride` keyed on "an
Atemsis able to attack".

## Not yet implemented (positions provisional)

* **W0a:** Slip Through Space.
* **W0c:** Jwari Disruption.
* **I1:** Dismiss, Sapphire Medallion, Mystic Sanctuary.
* **W1:** Lórien Revealed (W1-1), Narset (W1-2), Flow of Knowledge and Silundi Vision (W1-3), Atemsis (W1-4).
* **P4:** Cryptic Command, Archmage's Charm.
* **P5:** Treasure Cruise, Dig Through Time, Commit // Memory.
* **W3:** Teferi.
* **Implemented:** Counterspell, Memory Lapse, Ponder, Sol Ring, Myriad Landscape, Island.

## Questions for the USER

1. **Land drop before Ponder** (position 4), departing from principle 1, "draw before the land drop". The finders
   that shuffle (Myriad, islandcycling) still come first. **Default: land first.**
2. **Duel: Teferi before the other big spells** of the turn, so the opponent cannot counter them. Only the cheap
   cantrips, Charm and Medallion go ahead of him. **Default: yes.**
3. **Atemsis attack turn:** hold every non-essential cast to main 2 to keep the hand's mana-value spread at damage.
   **Default: yes** (the conditional override above).
4. **Memory always last**, after the other casts and after delve. **Default: yes.**
