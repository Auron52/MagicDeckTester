# Selesnya Lifegain v2 cast order: review draft

Status: **unreviewed, unimplemented, unvalidated**. This replaces the
2026-10-14 agent draft, which names Verdant Sun's Avatar, Accomplished
Alchemist, Wellwisher, Blossoming Sands and Selesnya Sanctuary. None is
in the current `decks/Selesnya Lifegain/Selesnya Lifegain.cod`. The current
deck has Fyndhorn Elves and Heroes' Reunion instead. Its provider has no
deck-specific cast-order hook.

The USER's existing cheapest-first Elf preference applies here: cast the
cheap Elves before tapping a Priest of Titania or Archdruid whose mana
output grows with the Elf count. The mana payer, including Wirewood Lodge
untaps, chooses taps; this list chooses only the order of already selected
casts and non-mana activations.

## Proposed preferred order

Each row is a distinct priority, including the otherwise equivalent
one-mana Elves. Copies of one card share its priority. Land drops remain
a separate decision.

| priority | cast or non-mana activation | reason |
|---:|---|---|
| 0 | Llanowar Elves | First one-mana Elf; grows a Priest/Archdruid already on the board before its tap. |
| 10 | Elvish Mystic | Equivalent mana Elf, fixed tie break. |
| 20 | Fyndhorn Elves | Equivalent mana Elf, fixed tie break. |
| 30 | Priest of Titania | Scaled mana source before expensive setup. |
| 40 | Elvish Archdruid | Scaled mana source and Elf lord. |
| 50 | Ageless Entity | Must be present before the lifegain it turns into self counters. |
| 60 | Nykthos Paragon | Must be present before the lifegain it turns into team counters. |
| 70 | Blossoming Bogbeast | Its attack trigger uses life gained this turn; cast now for later attacks. |
| 80 | Genesis Wave | Spend remaining mana after Elf setup; puts can establish a payoff before hand lifegain resolves. |
| 90 | Feed the Clan when ferocious is already active | Ten life before combat and before later small gains can spend a Paragon trigger. |
| 100 | Heroes' Reunion | Seven life; before Feed when Feed would gain only five. |
| 110 | Feed the Clan when ferocious is not yet active | Five life, after the larger Heroes' Reunion gain. |
| 120 | Craterhoof Behemoth | Last creature so its entry pump counts every earlier body; see the Feed fallback. |
| 200 | Activate Blighted Steppe to gain life | After the payoff bodies enter; before combat when Bogbeast can use this turn's gain. |
| 210 | Activate Horizon Canopy to draw | A draw breakpoint may start a new cast-order decision; otherwise use after the selected casts. |

The split Feed rows are one card with a board-dependent key, not two
search branches. This table covers every nonland card in the current
main deck. Wirewood Lodge's untap, the lands' mana taps, and the
scaled-dork tap choice stay with the mana engine.

## Payable and timing fallbacks to review

1. Try the preferred order on the selected cast line. If it cannot pay
   the line, move only the smallest mana-enabling Elf prefix ahead of the
   expensive payoff that blocked it. Keep the cheap Elves ahead of a
   scaled source's tap when possible. Use the engine's exact payment
   check; do not add a search branch over orders.
2. Feed's ferocious condition is evaluated at resolution. When the line
   has no power-four creature until Craterhoof enters, try Craterhoof
   before Feed if that makes the ten-life Feed payoff or a Bogbeast
   attack materially better and still pays the line. Otherwise keep
   Craterhoof last for its larger entry pump. This fallback is a new
   proposal and needs a focused example before it is implemented.
3. If no preferred rung pays, use the existing comparator order and
   report any dropped cast. A land-play timing change is separate: this
   order does not move Blighted Steppe, Brushland or Horizon Canopy land
   drops around casts.

The older draft's Avatar-first, Alchemist X-mana, Blossoming Sands
deferral and Sanctuary bounce analysis do not apply to this list. The
current deck's same-turn life gain and Paragon trigger timing still
need verification with the actual provider and engine.

## Validation required before adoption

Implement a Selesnya-only default-OFF arm. Check exact boards for Elf
growth before a scaled tap, both Feed modes, Paragon taking the larger
gain first, Wave puts, and Craterhoof's entry count. Compare held-out
standard and 2HG games, CPU and work; replay every slower searched game
at depth 8 with unlimited budget and use non-clairvoyant checks where
relevant. Include the remaining Selesnya mana-oracle life flags in that
audit, separating cast sequence from payer tap choice. Submit the
measured full list and fallbacks for USER review before enabling it.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Forest**, **Blighted Steppe**, **Wirewood Lodge**, **Brushland**, **Branchloft Pathway**, **Horizon Canopy**, **Razorverge Thicket**. The land drop and each land activation remain separate actions under the existing deck rules.
