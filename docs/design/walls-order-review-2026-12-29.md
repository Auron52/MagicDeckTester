# Walls: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. This covers all twelve distinct nonland names and ten land
names in the current main deck. `WallsProvider` already searches Green
Sun's Zenith targets under the USER's situational target rules, plus
Assault Formation grants and pumps. This order keeps those choices.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play the chosen land | Prefer before a cast it funds. When Jaddi Offshoot is already payable, also offer Jaddi before the land entry. Keep fetch target, tapped entry, and bounce choices searched; the search may decline a drop. |
| 1 | Cast Birds of Paradise | Early coloured mana for Arcades and other spells. Its attack-versus-mana choice remains with the current `WallsProvider` heuristic. |
| 2 | Cast Green Sun's Zenith | Flexible green-creature put from the USER-approved target menu, including mana or a missing payoff. Search X and the legal target; the put's entry can trigger Arcades when the target has defender. Shuffle the Zenith back on resolution. |
| 3 | Cast Overgrown Battlement | Scaled green mana from defenders already on the battlefield. A newly cast copy waits for its tap ability to become ready; later defenders increase its output. |
| 4 | Cast Assault Formation | Allows defender attacks through its paid target grant and assigns toughness as damage. Its `{2}{G}` team-toughness pump is a separate searched action before combat. |
| 5 | Cast Arcades, the Strategist | Gives all defenders attack permission/toughness damage and draws when later defenders enter. Put it before payable defender entries when their extra draw can be used. |
| 6 | Cast Shield Sphere | Zero-cost defender after Arcades for a draw and before later Battlement taps for one more green. |
| 7 | Cast Jaddi Offshoot | One-cost defender before a land entry for its landfall life gain. Its life gain is usually not a goldfish damage route; its defender count still matters. |
| 8 | Cast Perimeter Captain | One-cost defender and a block-life watcher, normally inert against the passive opponent. |
| 9 | Cast Wall of Blossoms | Draw on entry, and another draw when Arcades is already out. The draw reopens the plan. |
| 10 | Cast Wall of Omens | Same draw windows as Blossoms, with white rather than green payment; keep the payer's colour feasibility. |
| 11 | Cast Wall of Denial | Large-toughness defender that attacks under Arcades or a Formation grant. |
| 12 | Cast Tree of Redemption | Large-toughness defender and a separate `{T}` life-total exchange action. Prefer after the draw and mana bodies unless its attack provides immediate lethal. |

The land row covers Temple Garden, Razorverge Thicket,
Boseiju, Who Endures, Hallowed Fountain, Breeding Pool, Forest, Plains,
Windswept Heath, Spara's Headquarters, and Flooded Strand. Fetches can enter the
chosen land before or after a Jaddi cast according to payability and
landfall. Zenith's put can find a defender, but its target search remains
under the existing `WallsProvider` rules; it must not become a fixed
target merely because the spell has a cast position. Arcades and both
ETB draw Walls create breakpoints. Formation's per-defender attack
grants, team pump count, Battlement's tap, Birds' tap/attack, and Tree's
life exchange remain separate decisions.

**Review points.** Check Formation relative to Arcades, Zenith before
the payoffs when both are payable, and the distinct positions of the
three small defenders. After review, implement a deck-only default-OFF
order and validate paired standard and 2HG games with exact slower-game
replays, including Arcades→draw-Wall, Zenith→Arcades, and
Formation→attack lines.
