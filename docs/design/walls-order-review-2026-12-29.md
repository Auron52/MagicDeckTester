# Walls: complete action-order draft

**Status (2026-12-30):** Full order revised by the USER on 2026-12-30;
implementation and paired validation in progress. This covers all twelve distinct nonland names and ten land
names in the current main deck. `WallsProvider` already searches Green
Sun's Zenith targets under the USER's situational target rules, plus
Assault Formation grants and pumps. This order keeps those choices.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play the chosen land | Prefer before a cast it funds. When Jaddi Offshoot is already payable, also offer Jaddi before the land entry. Keep fetch target, tapped entry, and bounce choices searched; the search may decline a drop. |
| 1 | Cast Birds of Paradise | Early coloured mana for Arcades and other spells. Its attack-versus-mana choice remains with the current `WallsProvider` heuristic. |
| 2 | Cast Arcades, the Strategist | Put its defender attack permission and enter-draw before every payable defender. A wall may go first when its mana or draw is needed to cast Arcades. |
| 3 | Cast Green Sun's Zenith | Immediately after Arcades, including when it finds a wall for Arcades' draw. Search X and the legal target; a mana target may be needed to fund Arcades before the preferred slot. Shuffle the Zenith back on resolution. |
| 4 | Cast Overgrown Battlement | First defender. Later defenders increase its green output; tap after adding them when possible, or earlier to fund a cast. A newly cast copy waits for its tap ability to become ready. |
| 5 | Cast Shield Sphere | Zero-cost defender after Arcades for a draw and before later Battlement taps for one more green. |
| 6 | Cast Jaddi Offshoot | One-cost defender before a payable land entry for its landfall life gain; its defender count also scales Battlement. |
| 7 | Cast Perimeter Captain | One-cost defender and a block-life watcher, normally inert against the passive opponent. |
| 8 | Cast Wall of Blossoms | Draw on entry, and another draw when Arcades is already out. The draw reopens the plan. |
| 9 | Cast Wall of Omens | Same draw windows as Blossoms, with white rather than green payment; keep the payer's colour feasibility. |
| 10 | Cast Wall of Denial | Large-toughness defender that attacks under Arcades or a Formation grant. |
| 11 | Cast Tree of Redemption | Large-toughness defender and a separate `{T}` life-total exchange action. Prefer after the draw and mana bodies unless its attack provides immediate lethal. |
| 12 | Cast Assault Formation | Cast after the defenders and other development. Its paid attack grants and `{2}{G}` team-toughness pumps are separate actions after useful wall and Battlement development, with a pre-combat floated-mana pump when needed. |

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

The USER's 2026-12-30 revision moves Arcades before all walls unless an earlier wall
is needed to make it castable, places Zenith immediately after Arcades, and puts
Formation's cast and pumps after the other development so Battlement can scale.
When Arcades is in hand, Zenith and each defender have a pre-Arcades funding
fallback that the cast-order ladder tries only if the preferred line cannot pay.
Validate a deck-only default-OFF order in paired standard and 2HG games with
exact slower-game replays, including Arcades→draw-Wall, Zenith→wall, funding
exceptions, and Formation→attack lines.
