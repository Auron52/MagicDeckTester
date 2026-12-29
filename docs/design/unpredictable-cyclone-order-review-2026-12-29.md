# Unpredictable Cyclone: refreshed complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not adopted or
validated. The October cast-order trial was superseded after its
draw-turn results; its default-OFF `MTG_CYCLONE_CAST_ORDER` and separate
draw-turn arm are not this proposal. The current main deck has thirteen
distinct nonland names and nine land names, with full card coverage and
a dedicated `CycloneProvider`. This order keeps the USER-approved
searched cantrip/put-back alternatives and cycle choices.

| Position | Action | Preferred condition |
|---:|---|---|
| 1 | Cast Long-Term Plans | Shuffle/search before a top-setting draw when finding a missing engine or payoff. Search the **later** slot after a put-back when the plan wants to shuffle two unwanted cards away; do not fix it first on every hand. |
| 2 | Cast Ponder | Look/shuffle before a top-setting put-back when assembling a Cyclone walk. Search Ponder **after** Brainstorm when the put-back cards should be shuffled away. The existing turn-1/turn-2 single-cantrip policy remains separate. |
| 3 | Cast Brainstorm | Cheap draw/put-back; its searched choice can set an Eldrazi on top for a later cycle or put junk back for a fetch/Ponder shuffle. Reopen the plan after the draw. |
| 4 | Cast Brainsurge | Draw/put-back after the cheaper Brainstorm when both are chosen; move before it when the searched top arrangement requires that. Reopen the plan. |
| 5 | Cast Remand | The searched self-spell cycle, or a Remand rider on a free Cyclone hit, belongs to its own target window. Do not force an ordinary opponent-spell counter in goldfish. |
| Land | Play the chosen land | Prefer after information casts if they can already be paid, or earlier when it funds them. Scalding Tarn and Myriad Landscape shuffle **before** a top-setting walk, or afterward on a deliberate junk-shuffle line. Keep land-drop, fetch crack, Landscape activation, and Xander's Lounge cycling distinct. |
| 6 | Cast Curator of Mysteries (hardcast) | Before Song when already payable; it then scries on later cycle/discard actions. Song can move earlier when its red float pays Curator's generic cost. This Q64 amendment remains unadopted. |
| 7 | Cast Seething Song | After selected information casts and a payable Curator, before a Cyclone or large creature it funds. Its red float cannot pay blue pips without a converter. |
| 8 | Cast Unpredictable Cyclone | After Song when it is funded; before the cycling actions that should become shared-type free-cast walks. A surplus copy may instead be cycled *before* this cast for an ordinary draw. |
| 9 | Cast Street Wraith (hardcast) | A rare body line; preserve the free life-cost cycle as a separate action, usually held for a Cyclone walk. |
| 10 | Cast Ulamog, the Ceaseless Hunger (hardcast) | Large payoff after selected mana-producing casts. Its free cast from a Cyclone walk happens in that cycle's resolution, outside this hand-cast rank. |
| 11 | Cast Ulamog, the Infinite Gyre (hardcast) | Same hand-cast/free-cast distinction. |
| 12 | Cast Emrakul, the Aeons Torn (hardcast) | Same distinction; its cast extra turn resolves with the chosen route. |
| 13 | Cast Toxic Deluge | Goldfish-inert trailing completeness slot; retain the provider's no-opponent-threat restriction. |

The land row covers Scalding Tarn, Island, Mountain, Steam Vents,
Watery Grave, Cascade Bluffs, Myriad Landscape, Xander's Lounge, and
Blood Crypt. **Cycling order** remains a searched action order: with
Cyclone out, spend spare `{U}` on Curator before free Street Wraith;
cycle Xander's Lounge after the creature walks, and a surplus Cyclone
last. With Cyclone absent, cycle a surplus Cyclone before casting one,
then a spare Lounge, Curator, and finally Wraith when keeping Wraith
for a future walk matters. Each cycle opens a continuation. Curator
scry, Ponder reorder/shuffle, Brainstorm/Brainsurge put-back, Long-Term
Plans search, free-cast take/decline, Remand target, and the seed's
colour split remain their existing searched choices. The sideboard
Architects of Will and extra Long-Term Plans are outside this current
goldfish main deck.

**Review points.** Confirm the preferred information-cast order with
searched shuffle alternatives, Curator hardcast before/after Song, and
the cycle sequence. After review, implement this as a deck-only order
without forcing draw-turn ranks, then measure paired standard and 2HG
games in the same blind-information mode and replay slower games at
depth 8/unlimited budget. The October lever must not simply be enabled
as a substitute for this revised order.
