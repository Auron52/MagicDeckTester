# Walls: complete action-order draft

**Status (2026-12-30):** Full order revised by the USER on 2026-12-30;
implementation and paired validation in progress; the order remains DEFAULT OFF after a mixed pilot. This covers all twelve distinct nonland names and ten land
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

## Initial paired pilot and funding investigation (2026-12-30)

The complete preferred order, with `MTG_WALLS_FULL_ORDER=1`, moved 300
standard games 2 earlier and 7 later (five net turns lost); 150 2HG games
had 1 earlier and 1 later. Work ratios were 1.0174x standard and 0.9794x
2HG, while CPU ratios were 1.1681x and 1.0963x. The order stays default off.

Depth-8 unlimited replays have identified a concrete funding loss at
standard seed 15503120, game index 119. The old order casts Perimeter
Captain before Green Sun's Zenith on turn 3, raising an existing Overgrown
Battlement's output so Zenith can pay X=4 and fetch Tree of Redemption.
Assault Formation then gives the defenders a turn-4 lethal attack. The
preferred order casts Zenith before Captain, can pay only X=2, fetches
Wall of Blossoms, and wins turn 5 even at depth 8 with no budget limit.

A staged prototype gave Zenith later *funding* rungs after the small
defenders, before the original earlier-Arcades fallback. It did not
change Zenith's preferred slot immediately after Arcades, but the exact
index-119 replay still won on turn 5. The ladder only moves a cast when
its current X cannot be paid; Zenith's smaller X=2 is payable, so moving
the rank after payment projection cannot generate the desired X=4 line.
The prototype was reverted. A later experiment would need to expose the
larger X before sorting, with a separate review of its tradeoffs. Another
depth-8 loss at standard seed 15503278, game index 277, changes fetch,
Zenith and draw timing. Its non-clairvoyant replay was stopped after 27
minutes on the first arm because the independent index-119 loss already
blocks adoption. Of the eight
pilot slowdowns, six recover their old win turn at depth 8 with no budget
limit, including the one 2HG case. The two persistent standard cases are
indices 119 and 277. No Walls default will be adopted until the slower
lines satisfy the replay bar.

### Ready-Battlement rank prototype

A default-OFF prototype ranks Zenith after the cheap defenders when
an untapped, ready Battlement is already on the battlefield and one of
those defenders is in hand. It leaves the ordinary Arcades → Zenith slot
alone on all other boards. The exact index-119 replay will decide whether
that earlier defender makes the X=4 Tree line available. This is a trial
only; no default or approved table changes until its paired costs and
slower lines are measured and the USER reviews the exception.
The first exact run still cast Zenith X=2 before Captain: the static
fallback list for Zenith began at rank 3 and overrode its dynamic rank.
The next trial suppresses that fallback only on the ready-Battlement
board. The repeated exact replay then cast Captain before Zenith X=4,
fetched Tree of Redemption and restored the turn-4 win. The ready-board
rule is still a proposed exception to the USER-approved preferred order.

On the original 300-standard / 150-2HG paired pilot seeds, the new
prototype had three faster and four slower standard games (one net turn
lost) and one faster / one slower 2HG game (net zero) versus inherited
play. The first approved-order trial had two faster / seven slower in
standard and the same 2HG result. The new rule recovers three of its
standard slower games, including index 119, but index 277 remains a
slower shipped-setting game. Work ratios versus inherited play were
1.003 standard and 0.979 2HG. CPU differed with box load and is not
used as a quality verdict. Exact depth-8 replays of the remaining four
standard slowdowns and the 2HG slowdown were started. The first two
standard pairs, indices 111 and 182, tied at turn four. Index 277 still
lost a full turn at depth eight with unlimited budget: inherited turn five,
trial turn six. Its trial cost 775,968 work units versus 71,450 inherited.
That persistent loss alone blocks adoption, so the remaining index 294
and 2HG index 11 trial jobs were stopped to avoid spending more CPU on an
arm that cannot ship. Their earlier full-order exact pairs tied, but no
ready-Battlement exact verdict is claimed for them. The previously
attempted non-clairvoyant index-277 replay did not finish, so this loss
is not classified as clairvoyance. Leave the complete order OFF and
return to it only with a concrete way to recover index 277.
