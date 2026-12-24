# Crucible: cast-order draft (2026-12-24, agent draft, USER to review)

**Status: (D) no order exists.** The plan marks it *"cast order owed (USER-owned)"*.

**Routing risk (code read, not run).** Sylvan Scrying and Profane Tutor (`tutor_to_hand`) and both fetches
(`fetch_land_types`) set the `anti` signature (`DecisionProviders.cpp` ~31869). Unless an earlier archetype claims
the deck, it would therefore route to **AntiLifegainProvider**, the known misroute class (Cyclone, Pirates). Verify
with `--cast-order-report` before implementing anything.

**Mechanism proposed:** an own `CrucibleProvider`, plus `CrucibleDuel : DuelBase<CrucibleProvider>`, with the EE
full-table shape:
* rank = 10 x position;
* `CastOrderTotalByName`;
* ability rows through `CastOrderActionRank`;
* ranges through `CastOrderFallbackRanks`.

**Land drops.** The first drop stays engine-owned: it is folded into the search at depth > 0, and
`LandDropCastOrderRank` stays **-1**. That hook's condition 1 fails here, because holding the drop can pay: a Strip
Mine sacrificed first and then replayed, a Karoo, the Field census. The row below is guidance for d0 and the playout.
Extra drops (Exploration, Azusa, Icetill, Gitrog) are searched site-10 continuations and are never ranked.

## Proposed order (own turn)

| Pos | Item | Main (gf / duel) | Range | Why |
|---:|---|---|---|---|
| 1 | Inquisition of Kozilek | m1 / m1 | ideal 1, falls behind the land drop (pos 10) when the drop pays for it | Information first: the revealed hand informs every later choice (Deluge X, Wasteland target, removal). It goes before Thoughtseize because the pair of picks reachable is the same in either order, and seeing the hand first lets the search skip Thoughtseize's 2 life when nothing is worth it. |
| 2 | Thoughtseize | m1 / m1 | as 1 | The second discard. |
| 3 | Toxic Deluge | never / m1 | - | **Duel only** (goldfish_inert by USER ruling 2026-10-27). It must come before ANY of our creatures enters this turn (Azusa, Icetill, Gitrog, our own Zombies take the -X/-X too). It goes after the discard because the revealed hand helps choose X. |
| 4 | Sylvan Scrying | m1 / m1 | - | The land tutor goes before the drop it finds. |
| 5 | Strip Mine: destroy target land (ability) | m1 / m1 | - | Before the drop that replays it from the graveyard (Crucible / Icetill): activate, then replay it. That is the lock turn. |
| 6 | Wasteland: destroy target nonbasic land (ability) | m1 / m1 | - | as 5 |
| 7 | Verdant Catacombs: crack (ability) | m1 / per timing model | - | Before the drop that replays the fetch (two landfalls: Field, Icetill mill). In a duel the land-timing model (`DuelLandTimingFold`) governs the crack. A replay line is a different action set, so the fold keeps it. |
| 8 | Windswept Heath: crack (ability) | as 7 | - | as 7 |
| 9 | Crucible of Worlds | m1 / m1 | ideal 9, falls behind the land drop when its mana is needed | It must be out before a graveyard land can be the drop. |
| 10 | Land drop (first) | m1 / m1 | falls to position 0 when its mana pays for 1-9 | Engine-owned (see above). |
| 11 | Exploration | m1 / m1 | - | The cheapest drop enabler goes first: its extra land helps pay for 12-14. Entering mid-turn adds its drop that turn, so it loses nothing by coming after the first drop. |
| 12 | Azusa, Lost but Seeking | m1 / m1 | - | +2 drops. Cheaper than 13-14. |
| 13 | Icetill Explorer | m1 / m1 | - | +1 drop and graveyard lands. Its landfall mills from here on (feeding the graveyard lands). |
| 14 | Thalia and The Gitrog Monster | m1 / m1 | - | +1 drop. "Opponent's creatures and nonbasic lands enter tapped" starts before their turn either way. |
| 15 | Crop Rotation | m1 / m1 (or held) | - | After the landfall pieces (Field, Icetill) are out, so the land it puts in triggers them. Before the extra drops when the sacrificed land is to be replayed from the graveyard. In a duel it is often held as an instant (answer LD, end-step landfall). |
| 16 | Maelstrom Pulse | both / both | - | Removal, USER removal-timing rule: *"as late as possible, but before the target does something negative to us"*. Main 1 only when it clears a blocker for this turn's attack. |
| 17 | Abrupt Decay | both / held | - | An instant: in a duel, held for the opponent's turn by default. Own-turn use as for 16. |
| 18 | Profane Tutor (suspend {1}{B}) | m2 / m2 | - | The effect arrives at the T+2 upkeep whenever we suspend it, so it spends the leftover mana last. |
| 19 | Indatha Triome: cycling {3} (ability) | m2 / end step | - | A leftover-mana sink. In a duel it moves to the opponent's end step once that window exists. |
| 20 | Karakas: bounce target legend (ability) | m1 / their turn | - | Own turn: remove a legendary blocker before combat. Mostly a responder ability on the opponent's turn (outside this order). |
| 21 | Maze of Ith (ability) | - / their turn | - | Opponent's combat only. Listed so the list is total. |

**Implemented in the engine, not in the order:**
* Field of the Dead's landfall Zombies, Golgari Rot Farm's bounce, Overgrown Tomb / Temple Garden shocks, Ancient
  Tomb: all ride the drop.
* Urborg and Yavimaya's type grants are passive.

## Goldfish vs duel

* **Goldfish:** discard strips the passive opponent's dealt hand (plan Q6, free-turn fairness), Deluge never casts,
  and Strip / Wasteland only target our own lands. The order is the landfall engine: tutor, enablers, drops.
* **Duel:** the order changes in three places.
  1. Deluge enters at position 3.
  2. Strip / Wasteland and the Crucible replay become the mana-denial lock. The LD **target** order (colour source >
     utility > untapped) is a separate plan item for the USER.
  3. The instants are held: Abrupt Decay, Crop Rotation, Karakas and Maze act on the opponent's turn.

## Not yet implemented (positions provisional)

* **W0a:** Indatha Triome.
* **W0b:** Azusa (engine item E13, the drop re-arm cap).
* **W1-1:** Karakas.
* **W1-4:** Field of the Dead, Thalia and The Gitrog Monster.
* **P1** (typed destroy): Strip Mine, Wasteland, Maelstrom Pulse, Abrupt Decay.
* **P6:** Crucible of Worlds, Icetill Explorer.
* **P15:** Urborg, Yavimaya.
* **P20** (discard): Thoughtseize, Inquisition of Kozilek.
* **W3:** Maze of Ith.
* **Toxic Deluge is uncastable in duels today** (E11).
* **The deck must pass the 3x Hinata cost gate** before it enters the suite.

## Questions for the USER

1. **Discard before the land drop** when it is payable from lands already in play. The alternative is land first,
   always. **Default: discard first, with the fallback range.**
2. **Strip Mine / Wasteland in our own main, before the drop**, so that Crucible replays it the same turn. The
   alternative is to activate on the opponent's upkeep, which gives no more information. **Default: own main, before
   the drop.**
3. **Drop enablers cheapest-first** (Exploration, Azusa, Icetill, Gitrog), all ahead of the extra drops.
   **Default: yes.**
4. **Profane Tutor last**, suspended with leftover mana. **Default: yes.**
