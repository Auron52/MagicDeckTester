# Walls: reviewed complete action order

**Status (2026-12-31):** The user reviewed the original 2026-12-29
draft and corrected Arcades, Green Sun's Zenith, and Assault Formation.
`MTG_WALLS_FULL_ORDER` stages this revised order default OFF. The first
paired pilot has five slower games, so adoption is pending line review.
The Release build and both flag states of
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

## Initial runtime probe, 2026-12-31

Ten standard and ten 2HG paired games kept every win turn. Play digests
changed in six standard and eight 2HG games, confirming that the trial
flag reaches play. In standard game index 1, the old turn-four sequence
was Wall of Omens → Overgrown Battlement; the reviewed arm cast
Battlement → Omens. Both arms cast Shield Sphere → Wall of Blossoms →
Arcades on turn six because Blossoms drew Arcades at that point. Arcades
was not available to cast before those defenders; that line does not
contradict the reviewed Arcades-first preference.

## Paired pilot and slower-game review, 2026-12-31

Across 300 standard pairs, the reviewed arm had zero faster and two
slower games, with 179 changed play digests. Across 150 2HG pairs, it
had zero faster and three slower games, with 103 changed digests. Work
units were 5,966,421 → 5,916,642 standard and 4,734,104 → 4,751,050
2HG; CPU was 222,847 → 236,911 ms standard and 231,258 → 245,838 ms
2HG. The slowdown indices are standard 24 and 252, and 2HG 43, 99,
and 107. The order remains default OFF.

The first three old/new traces diverge in selected actions before any
same-cast order comparison is possible: standard 24 keeps Birds on
turn one in the reviewed arm while the old arm casts it; standard 252
casts Shield Sphere on turn two in the reviewed arm while the old arm
holds it; 2HG 43 chooses Assault Formation instead of Overgrown
Battlement on turn two, with a subsequent fetch changing draws.
The standard-252 baseline also contains a same-selected-cast payment
example on turn three. With one ready Battlement, it casts Wall of Denial
({1}{W}{U}), then Shield Sphere (free), then Zenith for X=2 ({2}{G}).
Those defenders raise the existing Battlement's tap output from one to
three. The reviewed Zenith-before-defenders sequence cannot pay all
three selected casts in that board state, while the baseline sequence
can. This is a specific defender-before-Zenith funding counterexample,
even though the two full games diverged earlier and are not a clean
paired test of that selected cast set.
A controlled turn-three fixture reconstructs the baseline's two ready
lands, ready Battlement, Forest drop, and the three selected casts.
Defenders → Zenith casts all three with no dropped step. Zenith →
defenders is rejected as unpayable, with the verifier pointing to the
defenders-first order. The fixtures are
`/workspaces/MagicDeckTester/build/scratch/walls-reviewed-20261231/funding-{defenders_first,zenith_first}.json`.
They isolate payment on that board; the library uses filler Forests, so
their Zenith tutor resolution is not a reproduction of the full game.
At depth eight with no time budget, standard 24 and 2HG 99/107 recover
their old win turns. Standard 252 remains turn five versus old turn four;
2HG 43 also remains turn five versus old turn four. The first 2HG 43
T4 line casts a second Overgrown Battlement before Green Sun's Zenith
for X=4. That new defender raises an existing, ready Battlement's mana
output enough to pay for both spells. It is a concrete candidate for a
narrow Battlement-before-Zenith castability exception; the baseline's
fetch also changes subsequent draws, so non-clairvoyant replays are
needed before proposing it for adoption. The larger paired gate waits
for the cause of these two unrecovered slowdowns.

The two non-clairvoyant replays (standard 252 and 2HG 43) were attempted
both with the play profile and at depth eight without a budget. Neither
four-job batch completed even one game after roughly 10 and 14 minutes,
respectively, so both were stopped to release the measurement lanes. This
is an inconclusive clairvoyance check, not evidence of recovery.

The first prototype moved only a newly cast Battlement before Zenith when
that swap made the selected cast set payable. On 2HG 43 it changed neither
the turn nor the play digest at normal settings or at depth eight without
a budget (turn five in both arms). It therefore did not address the
observed full-game slowdown and was superseded by the mechanism below.

A second default-off prototype, `MTG_WALLS_DEFENDER_GSZ_FUND`, tested the
specific funding mechanism common to standard 252 and 2HG 43. With an
existing ready Battlement and selected casts containing Zenith followed
by a non-drawing defender, it first checks exact sequential payability.
It moves the selected defenders before Zenith, preserving their relative
order, stopping at the first prefix that makes the full selected cast set
payable. It never moves Wall of Blossoms or Wall of Omens, whose draws
open different breakpoints. The prototype changed neither win turn nor
play digest in standard 252 or 2HG 43 at normal settings or at depth
eight without a budget. It was removed rather than retained as an
unproductive order exception. The counterexamples remain open because
the reviewed rank changes which cast set the search selects before this
arrangement hook sees it. Any remedy must be measured and reviewed.
