# Galadriel full turn-order review (2026-12-29)

**Status:** the USER approved the complete current-list order on
2026-12-30. The searched engine already applies most of it. The
depth-zero land-timing repair is enabled after the paired validation below.

The current deck has three distinct nonland cards: one Sol Ring, four
Galadriel of Lothlórien and two Crackle with Power. Lands include scry
lands, The Grey Havens, Rumble Arena and Saprazzan Skerry. Copies of
Galadriel and Crackle share their positions.

| Preferred position | Action | Current mechanism |
|---:|---|---|
| 1 | Cast Sol Ring | Generic mana-rock rank 5, so its mana can help pay the rest of the turn. The USER approved this position. |
| 2 | Cast Galadriel of Lothlórien | Generic creature rank 10; establishes the land-entry scry watcher. |
| 3 | Play the land | `MTG_GALADRIEL_SPOTS` prefers the first payable slot after Galadriel. The search retains land-first when Galadriel needs the drop's mana. |
| 4 | Cast Crackle with Power | Generic noncreature rank 20; use the mana and land-reveal chain first. |

The USER directed on 2026-10-17 that the typical order have Galadriel
before lands and Crackle after. The provider's land-entry spot rule ships
ON and implements that preference. The table makes Sol Ring's placement
explicit and covers every nonland card in the current main deck. There
are no other non-mana main-phase activations to rank. Scry and Galadriel's
reveal chain are separate searched/provider decisions, unchanged here.

This is a preferred payable sequence: if Galadriel needs the land drop
first, the searched land-first plan remains legal. The current generic
rank and spot rule implement the table inside the searched turn, but the
2026-10-17 analysis ledger recorded a gap: the beyond-horizon/depth-zero
runner played the land first. `MTG_GALADRIEL_D0_ORDER` repairs this when
Galadriel is already payable, and falls back to land first when the drop
funds her. The approved order needs no further USER review.

## Depth-zero adoption check (2026-12-30)

The focused test uses the placeholder cards that the actual deck loader
places in hand; the first version's direct `Card::IsLand()` check missed
these cards. The corrected provider checks the database definition.
Its payable and funding hands pass 14 assertions. The paired batch used
1,000 standard and 500 2HG games per arm, on the same seeds in each arm.

| Play mode | Faster with order | Slower with order | Old unwon | New unwon | Old / new mean turn | Work |
|---|---:|---:|---:|---:|---:|---|
| Depth 0, standard | 676 | 10 | 170 | 81 | 7.047 / 6.250 | CPU 659 / 666 ms |
| Depth 0, 2HG | 355 | 4 | 91 | 44 | 7.102 / 6.268 | CPU 337 / 344 ms |
| Normal profile, standard | 0 | 0 | 37 | 37 | 4.994 / 4.994 | 4,710,146 units in each arm |
| Normal profile, 2HG | 0 | 0 | 9 | 9 | 4.918 / 4.918 | 2,188,720 units in each arm |

Each of the 14 depth-zero slower seeds was replayed in both arms at
depth 8 with unlimited budget. All 14 tied at the same winning turn.
The normal-profile arms also matched per-game win turns and work, so
the new hook affects only the depth-zero fallback. Batch records are in
`/workspaces/MagicDeckTester/build/scratch/galadriel-reviewed-d0-20261230/`:
`batch-d0-fixed`, `batch-exact`, and `batch-fixed`.

## Combined gate (2026-12-30)

The unfiltered `bash test/regression.sh --both` run processed all 334 smoke
and 548 regression configurations. All 860 scenarios passed; the strict
viewer check reported 1,163 references with zero play drift or enum gap;
both required-beat games passed. Smoke matched 333 of 334 committed keys:
the one expected change was Galadriel at depth zero. Regression matched
527 of 548. Galadriel's depth-zero key changed, while all of its searched
keys matched; the other 20 changed keys belong to Burn, CMC Burn, Creature
Giving, Prevent Damage, and White Knights, whose reviewed-order defaults
landed after the last full regression ground truth.

The regression per-game audit found no Galadriel searched-depth change.
Across the other reviewed-order decks, it found two searched slowdowns,
both Creature Giving (s2002 gi116 and s3003 gi58), five faster searched
games, and 163 same-score play changes. Both Creature Giving slowdowns
reproduce with its Crop-order flag on at the shipped budget, while its off
arm wins on turn four. At depth eight with unlimited budget both arms win
on turn four. A pooled flag-off replay of all 405 changed non-Galadriel
games matched the committed ground-truth win turn and digest in every case.
The Galadriel smoke and affected reviewed-order regression keys were accepted
with a recorded note for the two Creature Giving budget-limited slowdowns.
The complete gate and audit are at
`/workspaces/MagicDeckTester/build/scratch/reviewed-order-gal-smoke-20261230/both.log`.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Crystal Grotto**, **Temple of Abandon**, **Temple of Deceit**, **Temple of Enlightenment**, **Temple of Epiphany**, **Temple of Malady**, **Temple of Malice**, **Temple of Mystery**, **Temple of Plenty**, **Temple of Triumph**, **The Grey Havens**, **Zhalfirin Void**, **Rumble Arena**, and **Saprazzan Skerry**. The land drop and each land activation remain separate actions under the existing deck rules.
