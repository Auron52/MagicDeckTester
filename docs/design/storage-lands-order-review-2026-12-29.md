# Storage Lands: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has nine distinct nonland names and
eleven land names. `StorageLandsProvider` already applies the USER's
Drop of Honey restriction, ritual-pruning, X-burn target, and discard
rules. This draft leaves those rules in place and orders the selected
casts and mana-storage actions.

| Position | Action | Reason and condition |
|---:|---|---|
| 1 | Cast Exploration | Prefer before a land drop so a second land can be played this turn. Move a land earlier if it pays for Exploration. |
| 2 | Cast Burgeoning | Establish before the opponent's next land entry so a held land can enter then. The triggered land put is separate. |
| Suspend | Suspend Lotus Bloom for `{0}` | Start its three-turn clock early. Its later upkeep free cast and `{T},sac` three-mana activation are separate actions, not a second copy in this table. |
| Land | Play the chosen land | Prefer an early mana/depletion/storage land when it advances the payoff. A held storage land can tap to bank a counter instead of producing mana, or cash counters for a later spell; keep both options searched. The search may decline the drop. |
| 3 | Cast Seething Song | Net red mana before the closer; can enable Fall of the Titans' surge cost. Keep the USER's no-unspent-ritual prune. |
| 4 | Cast Irencrag Feat | Add seven red when a single following spell spends it. Place after Song and before the chosen closer because only one more spell may be cast this turn. |
| 5 | Cast Crackle with Power | Search X and target set; five times X damage may provide immediate lethal. |
| 6 | Cast Fall of the Titans | Search X, one or two targets, and ordinary versus surge cost. A Song, Feat, or Lotus Bloom cast may enable surge. Its two-head reach is especially relevant in 2HG. |
| 7 | Cast Emrakul, the Aeons Torn | Cast-trigger extra turn and later combat attack. The search may choose it ahead of a burn spell when that is the earlier kill. |
| 8 | Cast Drop of Honey | Only the USER-approved situation with a suitable opposing creature and unused green mana is offered in autonomous play. This trailing slot must not bypass that restriction. |

The land row covers Rushwood Grove, Forest, Hollow Trees,
Hickory Woodlot, Maze of Ith, Dwarven Hold, Mercadian Bazaar,
Sandstone Needle, Stomping Ground, Tinder Farm, and Gemstone Mine. The storage
lands' counter-building taps, counter-spending mana modes, the depletion
lands' counters, Tinder Farm's sacrifice mode, and Gemstone Mine's
counter use remain payer or activation choices; a fixed land list
would lose those decisions. Maze of Ith is usually inert against the
passive opponent and should not displace a live mana land. Bloom's
suspended upkeep cast can enable an instant Fall in that upkeep window.
The table orders chosen plays, not mandatory casts or a forced X value.

**Review points.** Check Exploration before Burgeoning, Crackle before
Fall before Emrakul, and the late Drop slot. The preferred burn order
does not replace the searched payoff choice. After review, implement a
deck-only default-OFF order and measure paired standard and 2HG games,
including Bloom→surge, Song→Feat→one closer, and storage counter
spending.
