# Worldfire: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has thirteen distinct nonland names
and nine land names. `WorldfireProvider` already applies the USER's
missing-piece tutor and Rift Bolt hold rules. This proposal orders
their chosen casts while retaining the searched tutor, top-card,
storage-mana, and suspended-threat decisions.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play the chosen land | Prefer before a cast it funds. Storage/depletion lands can be charged or spent later, and a fetch may change colours. Keep the option to decline the drop or draw first when a payable cantrip can change the best land. |
| Suspend | Suspend Lotus Bloom for `{0}` | Start its three-turn clock early. Its upkeep free cast and later `{T},sac` mana activation are separate actions. |
| Suspend | Suspend Keldon Halberdier for `{R}` | Start its four-turn clock before the planned Worldfire turn. It can arrive with haste after Worldfire has reduced life totals to one. |
| 1 | Cast Mystical Tutor | Search for a missing instant or sorcery combo piece under the USER's target rule, then let a following draw take the top card. |
| 2 | Cast Personal Tutor | Same missing-piece rule for sorceries. Its top placement precedes the selected draw spell. |
| 3 | Cast Brainstorm | Draw three and put two back; keep the full put-back choice. A following Ponder can clear an unwanted put-back. |
| 4 | Cast Ponder | Look/rearrange or shuffle and draw; can take a tutored card or clear Brainstorm put-backs. |
| 5 | Cast Preordain | Scry two and draw, after the higher-volume looks by preference. |
| 6 | Cast Overmaster | Draw one; its uncounterable rider is inert against the passive opponent. A tutor can place the wanted card above it. |
| 7 | Cast Seething Song | Net red mana before a payoff; prefer before Feat because Feat allows only one more spell this turn. |
| Suspend | Suspend Rift Bolt for `{R}` | On a USER-approved go-off turn, put the one-turn delayed damage in exile before Worldfire exiles the hand. It will hit after life totals become one. The hold rule excludes ordinary early suspend. |
| 8 | Cast Irencrag Feat | Add seven red before Worldfire when it is the sole following spell. Cast any needed cantrips and Song first. |
| 9 | Cast Worldfire | Exile hands, graveyards, and permanents and set life totals to one after the delayed threat is arranged. The search chooses the payable route. |
| 10 | Hardcast Rift Bolt | Alternative to suspend, offered autonomously under the USER's lethal-only rule. It cannot be relied on from hand after Worldfire. |
| 11 | Hardcast Keldon Halberdier | Alternative body line when suspending it earlier is not the selected route. |
| 12 | Cast Memory Lapse | No opposing spell is cast in the passive goldfish, so this is a trailing completeness slot rather than an autonomous play. |

The land row covers Mountain, Island, Steam Vents, Mercadian Bazaar,
Scalding Tarn, Flooded Strand, Sandstone Needle, Saprazzan Skerry,
and Mistrise Village. Bazaar's storage counter choices, the depletion
lands' counters, Lotus Bloom's sacrifice, fetch targets, and Village's
opponent-facing uncounterable ability remain distinct. The USER's
missing-piece tutor rule can decline a tutor when nothing is missing.
Rift Bolt's hold rule and the early Halberdier exception remain in
force. Each draw opens a new search before the payoff is chosen.

**Review points.** Check the two tutors' order, Brainstorm before
Ponder, and the Song→Rift suspend→Feat→Worldfire tail. This table
orders selected plays; it does not require an unneeded ritual or a
premature Rift Bolt. After review, implement a deck-only default-OFF
order and validate paired standard and 2HG games, including the
suspended-threat timing and Feat's one-spell restriction.
