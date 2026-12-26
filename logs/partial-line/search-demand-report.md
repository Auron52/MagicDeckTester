# Search-informed demand: prototype measurements (step 3, 2026-12-26)

Design: `docs/design/search-informed-demand-2026-12-26.md`. Branch `wip/search-informed-demand-20261226` (not landed).
Flags (heurarm slots, default OFF): `MTG_SEARCH_DEMAND` (the demand), `MTG_SEARCH_DEMAND_RETIRE` (measurement arm:
the rungs stand down under the NC guard too), `MTG_SEARCH_DEMAND_TRACE` (census lines).

## Identity (flags off)

| Check | Games | Result |
|---|---|---|
| Non-NC autonomous play, 12 decks x 40 games (Angels, Boars, Elves, Five Colour, Fungus, Goblins, Maze's End, Mirrorwing, Niv, Snow, Cyclone, Wellwisher), seed 7310001, head `5066130b0` vs prototype | 480 | **12/12 job digests identical** |
| NC play (`MTG_NC_SEARCH=1`) flag off, bruna / elves / selesnya_lifegain / stompy_surprise x 8, seed 7320001, head vs prototype | 32 | **4/4 identical** (p1); re-checked on p2 inside the A/B batch (below) |

Non-NC autonomous play cannot reach the code: the collection is inside `ReshuffleAvgChoosePlan` (NC only) and the
viewer path needs a `rest=search` token.

## Census (pilot: 30 decks x 3 NC games, seed 9700001, prototype p1, 425 real NC decisions)

PENDING-CENSUS

## (a) NC A/B and (b) rungs retired

PENDING-AB

## (c) Viewer strands with the search-stated rest and no human rest

PENDING-VIEWER

## (d) CPU

PENDING-CPU

## Questions

PENDING-Q
