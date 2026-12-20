# Shades: the T1 "no win by T9" tie-break spends the kill card (DEFERRED)

Status: deferred 2026-12-20 (found by the Shades play batch, Stage 5f part 11 of
`docs/design/analysis-Shades.md`). Owner: unassigned.

## What happens

On turn 1 every root plan of the Shades search reads "no win by T9": the search sees no draws, so
no line from a one-land board reaches a kill inside the horizon. All plans tie on the primary
score and the tie-break picks among them. Two shapes of the same tie have been observed:

1. "Swamp; Dark Ritual" -- the ritual cast into nothing. The wasted-ritual fold
   (`MTG_SHADES_RITUAL_WASTE_FOLD`, default ON, sound) removes this one.
2. "Swamp; Dark Ritual; Wayfarer's Bauble; Exsanguinate" at X = 0 or 1 -- the deck's main kill
   spell spent for at most one point of drain. Seen in held-out gi 5121, gi 5337 and smoke d3
   gi13 (seed 1001) after the play batch. Nothing scores keeping Exsanguinate above casting it,
   because both read the same "no win" value.

## Candidate fixes

- **Sound fold (narrow):** an Exsanguinate cast at X = 0 that fires no extort trigger and feeds
  no other cast-count reader is dominated by the same plan without it (it changes nothing but
  moving the card to the graveyard). Same shape as the wasted-ritual fold: a
  `ShadesProvider::PlanListAdmit` filter, default ON, unit-tested, validated as a play change.
  X = 1 is NOT covered by that argument (it drains 1), so it needs the general cure.
- **General cure:** the no-win tie-break. When every plan reads "no win by the horizon", break
  the tie toward the plan that keeps more future value (kill cards in hand, unspent resources)
  rather than plan order. This is the horizon-honest tie-break territory of
  `analyze-deck.md` Stage 5c2; it touches every deck's no-win ties and needs the full play-change
  validation (held-out A/B on the moved decks, every slower game recovering at d8 b0).

Measure the narrow fold first (cheap, Shades-only); raise the general tie-break with the USER
before building it, since it moves every deck.
