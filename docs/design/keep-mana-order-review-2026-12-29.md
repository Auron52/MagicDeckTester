# Keep Mana: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. This covers all eleven distinct nonland names and the seven
land names in the current main deck. `KeepManaProvider` already carries
the USER's land-search, Eye tutor, mana-retention, and Omnath-turn
main-2 rules. Those rules remain in force; the ranks below only state
the preferred action order when more than one play is available.

| Position | Action | Reason and condition |
|---:|---|---|
| 1 | Cast Exploration | Prefer before this turn's land drops to allow a second. Move a land earlier when it pays for Exploration or another cast. |
| Land | Play the chosen land | Forest, Breeding Pool, Misty Rainforest, Simic Growth Chamber, Myriad Landscape, Eye of Ugin, and Boseiju, Who Endures share this timing slot; their mana, tapped entry, bounce, fetch, and tutor consequences remain searched. The search may decline a drop. |
| Suspend | Suspend Search for Tomorrow for `{G}` | Early ramp with a delayed free cast at its upkeep trigger. The later upkeep cast is not held to the main-phase hardcast position below. |
| 2 | Cast Nature's Lore | Fetch a Forest card, using the USER's preferred Breeding Pool target when available. The land may supply mana this turn. |
| 3 | Hardcast Search for Tomorrow | Immediate basic-land search, using the USER's Forest preference. This is an alternative to the suspend action, not another name in the deck. |
| 4 | Cast Omnath, Locus of Mana | Keeps green mana and grows with retained green, so establish it before banking mana and before an attack it can make. |
| 5 | Cast Kruphix, God of Horizons | Keeps unspent mana as colorless across boundaries and removes maximum hand size. The search decides whether a cast is worth delaying a payoff. |
| 6 | Cast Horizon Stone | Another unspent-mana keeper. Prefer Kruphix first when both are payable; compare the two when a creature body or coloured payment matters. |
| 7 | Cast Wilderness Reclamation | End-step land untap grows the stored pool when a keeper is present. On an attacking-Omnath turn, retain the existing USER-approved main-2 deferral. |
| 8 | Cast Awakening | Untaps lands and creatures at each upkeep. Its upkeep triggers and the resulting banked mana are separate from this cast position. On an attacking-Omnath turn, retain the existing main-2 deferral. |
| 9 | Cast Emrakul, the Aeons Torn | Preferred Eldrazi payoff and extra turn on cast. Its attack remains a later combat action; the cast trigger is immediate. |
| 10 | Cast Kozilek, Butcher of Truth | Draw four on cast and attack on a later turn. This follows Emrakul in the USER's threat preference, but can move before it when the draw finds a same-turn line. |
| 11 | Cast Ulamog, the Ceaseless Hunger | Two cast-trigger exile targets use the USER's existing fixed-pick policy; its later attack mills. It follows Kozilek in the USER's goldfish threat preference. |

**Ability and timing windows.** Misty Rainforest uses the USER's
crack-on-play policy and preferred Breeding Pool target; Myriad
Landscape's paid search and Eye of Ugin's `{7},{T}` tutor are separate
actions. Eye fetches Emrakul, then Kozilek, then Ulamog as availability
requires. Bank green mana before an untap when that improves the stored
pool. If Omnath can attack, the existing rule defers Eldrazi casts, Eye
tutor, and untapper casts to main 2 so their mana spend does not shrink
the pre-combat Omnath. Search for Tomorrow's suspend upkeep cast and
Kozilek's draw can open new decisions; retain their searched
continuations. The full order applies to chosen plays and does not force
an unaffordable or unwanted card.

**Review points.** Please check Exploration versus land when both are
available, Kruphix versus Horizon Stone, and the Emrakul–Kozilek–Ulamog
cast sequence. The Eldrazi sequence follows the approved *threat*
preference; cast-trigger draw might justify a different cast sequence.
After review, stage a deck-only default-OFF order and validate paired
standard and 2HG games, including Omnath attack/main-2, retained mana,
and Kozilek-draw lines.
