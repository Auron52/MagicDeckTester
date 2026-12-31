# Walls: reviewed complete action order

**Status (2026-12-31):** The user reviewed the original 2026-12-29
draft and corrected Arcades, Green Sun's Zenith, and Assault Formation.
`MTG_WALLS_FULL_ORDER` stages this revised order default OFF for paired
standard and 2HG validation. The Release build and both flag states of
`--cast-order-report` passed on 2026-12-31: the reviewed state prints the
land followed by twelve distinct ranks 101–112 in exactly the order below;
the control prints the prior generic creature/noncreature tiers.

| Position | Card or action | Timing |
|---:|---|---|
| Land | Play the chosen land | First by default. A payable Jaddi Offshoot may precede a land entry for landfall. A land may precede a cast when it funds that cast. |
| 1 | Birds of Paradise | Early coloured mana, with its tap and attack decisions separate. |
| 2 | Arcades, the Strategist | Before every defender entry it can watch. A defender may precede it only when that is needed for castability. |
| 3 | Green Sun's Zenith | Immediately after Arcades so a selected target can provide a wall. X and the legal target remain searched. |
| 4 | Overgrown Battlement | First defender; later defenders increase an existing Battlement's tap output. |
| 5 | Shield Sphere | Free defender and Arcades draw when Arcades is present. |
| 6 | Jaddi Offshoot | Defender and landfall watcher; may move before a payable land drop. |
| 7 | Perimeter Captain | Defender; its block-life watcher is normally inert in goldfish. |
| 8 | Wall of Blossoms | Entry draw, plus an Arcades draw when watched. |
| 9 | Wall of Omens | Entry draw, plus an Arcades draw when watched. |
| 10 | Wall of Denial | Large-toughness defender. |
| 11 | Tree of Redemption | Large-toughness defender; its life exchange is a separate activation. |
| 12 | Assault Formation | Cast after the other spells. Its attack grants and `{2}{G}` team pump are late, separately searched actions before combat. |

The land row covers Temple Garden, Razorverge Thicket, Boseiju, Who
Endures, Hallowed Fountain, Breeding Pool, Forest, Plains, Windswept
Heath, Spara's Headquarters, and Flooded Strand. Fetch targets, tapped
entries, and bounce choices stay searched. A land drop can be declined.
Zenith's target rule remains the existing Walls provider rule, including
its unpruned and human-play views. The cast order does not fix the target.

This is an assertion that no other legal sequence of the same selected
actions plays better. The mana analyzer may test another order; a better
line needs a specific reviewed exception or an engine fix. The only
order exceptions approved here are the Arcades castability case and
Jaddi-before-land landfall case above. A generic “move any cast earlier”
exception is not part of this order.

The current deck has twelve distinct nonland names. The implementation
assigns a unique rank to each, slots the land first, and opts draw and
tutor casts into rank ordering so the searched plan and its execution
use the same preference. Validate paired games, inspect every slower
game at depth 8 with no budget, and check Arcades-to-draw-Wall,
Zenith-to-Arcades, and Formation-to-attack lines before enabling it.
