# Merfolk Turns: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has thirteen distinct nonland names
and four land names. `MerfolkTurnsProvider` already carries the searched
Seahunter target, Prophets champion/sacrifice, and conditional main-2
policies. Keep them. The generic payable-order decider already fixes the
Three Tree City growth gap when the given order cannot pay; this draft
does not restore the deleted deck-only grower override.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Island, Cavern of Souls, Three Tree City, or Rogue's Passage | Prefer before casts the land funds. Cavern chooses Merfolk; City's scaled mana output can grow after later Merfolk enter; Passage's unblockable activation is separate. The search may decline the drop. |
| 1 | Cast Sol Ring | One-mana rock that funds later spells and activations. |
| 2 | Cast Aether Vial | Needs future upkeep counters before it can put a Merfolk. Its tap-and-put action is separate from the cast sequence. |
| 3 | Cast Deeproot Pilgrimage | Put the tap watcher in play before ready nontoken Merfolk tap for an ability or attack; each event can make a token and increase City's later output. |
| 4 | Cast Rishadan Dockhand | One-mana Merfolk and City grower. Its `{1},{T}` opposing-land tap is separate; a tap may trigger Pilgrimage. |
| 5 | Cast Tidal Warrior | One-mana Merfolk and City grower. Its `{T}` land-to-Island ability can enable islandwalk before combat and trigger Pilgrimage. |
| 6 | Cast Stonybrook Banneret | Reduces generic costs of later Merfolk and Wizards. Dockhand/Tidal have no generic cost to reduce and may grow City first when that funds Banneret. |
| 7 | Cast Emperor Mihail II | Top-library Merfolk cast permission and a paid token trigger on later Merfolk casts. Put it before later spells when payable. |
| 8 | Cast Lightning Greaves | Establish free equip before a freshly cast Seahunter or Prophets needs haste. Attachments are separate searched actions; shroud can conflict with a later Sovereign target, so the equip itself may wait. |
| 9 | Cast Silvergill Douser | Merfolk body; its tapped power-reduction activation is separate and usually has no passive-goldfish creature target. |
| 10 | Cast Merfolk Sovereign | Lord and tapped unblockable grant for a chosen Merfolk. Put it before a combat line that needs its pump or grant. |
| 11 | Cast Svyelun of Sea and Sky | Attack-draw body. Its draw opens a new plan when its attack trigger resolves; its ward/indestructible riders are mainly opponent-facing. |
| 12 | Cast Seahunter | Its `{3},{T}` library put can fetch a missing Merfolk permanent, including Prophets. Greaves may let a new Seahunter tap this turn. Target choice stays under its current provider rule. |
| 13 | Cast Wanderwine Prophets | Champion a searched Merfolk on entry; combat damage can sacrifice a searched Merfolk to create an extra turn. Greaves, Sovereign, Tidal Warrior, and Rogue's Passage can help a fresh Prophets connect. |

**Ability and phase windows.** Vial's upkeep charge and put, Emperor's
top-card cast and `{1}` token payment, Dockhand/Tidal/Douser/Sovereign
taps, Seahunter's put, Greaves attachments, and Passage's unblockable
activation remain separate actions. Prophets champion and later
sacrifice-victim choices remain searched. On the existing Pilgrimage +
available City condition, the provider puts Pilgrimage, Sovereign,
Sol Ring, Banneret, and Greaves in main 1 and can defer other fresh
Merfolk to main 2; a Greaves in hand or on board reopens both phases.
The ranked cast order must preserve that policy. A chosen body entering
through Vial or Seahunter is a put, not a cast. Search after each
Emperor/Svyelun draw and after an extra turn starts.

**Review points.** Check Pilgrimage relative to the one-mana Merfolk,
Emperor before Greaves and Sovereign, and the Svyelun–Seahunter–Prophets
tail. After review, stage a deck-only default-OFF order and validate
paired standard and 2HG games, especially City-growth payment,
Greaves→fresh Seahunter, and Prophets extra-turn chains.
