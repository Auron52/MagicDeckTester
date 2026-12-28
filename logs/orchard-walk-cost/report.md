# Orchard walk cost: why Preordain's scry twins made Hinata h102 100x slower, and the fix

Branch `wip/orchard-walk-cost-20261228`. Status: mechanism found; pooled A/B, compaction exactness, and focused
unit tests passed. The paired h102 probe showed a large CPU saving. Shared-branch landing validation remains.

## The game
Hinata h102: seed 3105, game index 102, play settings d5 b30.
- Before 25402952e: won T5 in 53-63 s, 163,618 units.
- After it: won T6 in 4,826 s, 680,496 units, digest 050af4c1dc7cbac1.

25402952e is correct (no-greedy rule): it gives every `cast_scry` card searched scry twins, so Preordain becomes 5 casts.

## Mechanism
Four multipliers stack.

1. **The priced ceiling trips, and the walk ignores it.** Every searched decision here reaches the priced ceiling:
   - limit 27,000 units, i.e. 67,500 priced ms;
   - T1 lands exactly on it (67,501);
   - T3 and T4 spent twice the ceiling (136,1xx).

   Once the ceiling trips, `MTG_BP_DERIVE_PRICED_STOP` refuses each remaining subset of a breakpoint-continuation derivation. It did not stop the walk, though. The odometer kept visiting every remaining position only to refuse it, and the interrupted derivation's list is discarded anyway (EMPTY, never stored).
   - 268,145,546 refused visits.
   - That is about 80% of the game's derivation odometer.
   - Each visit was still billed as `kOdoVisit`.

2. **The plan cache thrashes.** The default plan pool is 3.2 GB. Once a decision's working set outgrew it, clear-on-full threw away every list.
   - At T5 that meant 3,721 large derivations of only 586 distinct lists. The working set was 6.2 GB and each list was re-derived 6 to 9 times.
   - At T4, 238 of 504 large derivations re-did lists that T3's lookahead had already derived.

   With a 10 GB pool, T5 falls from about 3,800 s to 400 s, with digest and units identical. So pool residency really is wall-only here.

3. **The twins swell every list that holds them.** 82% of the plans h102 stored were scry twins.

4. **Per-emit cost.** The Orchard walk runs `OrchardSelectionUsesPreparation` and an SPS payment walk on every emit. The twins split the SPS memo's single slot (`spsx::WalkSame` compared `scry_pin` strictly), so they thrashed it. In derivations, 96% of Orchard walks repeat a board already walked.

## Fixes (all default ON)
| lever | kind | what it does |
|---|---|---|
| `MTG_ORCHARD_PREP_FOLD` | exact (identity) | per-candidate opener/payoff flags; the rest memoised per walk with each twin read as its base |
| `MTG_SPSX_SCRY_FOLD` | verdict-exact, moves priced counts | the SPS cross-enumeration memo treats scry twins as one walk (the payment walk never resolves the spell) |
| `MTG_BP_PRICED_STOP_WALK` | re-pricing of waste | an interrupted derivation's walk stops at once (`enum_priced_stop`) |
| `MTG_BP_CACHE_KEEP_CURRENT` | wall-only | a full bp cache evicts only entries the current decision has not stored or served, and refuses the new list when nothing is evictable |
| `MTG_BP_STORE_COMPACT` | wall-only | stored lists are held as exact prepared-action rows (2.2x fewer bytes); h102 paired probe 7.5x faster with identical play and units |

None of these adds a branch, removes one, or picks greedily. At `--budget-ms 0` every one of them is inert or exact: the priced ceiling is never armed there, and residency is result-neutral.

## h102 numbers
Digest 050af4c1dc7cbac1 in every run. The box was heavily loaded, so wall times are noisy; compare runs launched together.

| config | wall s | units |
|---|---|---|
| origin | 4,826 | 680,496 |
| origin, 10 GB pool | 1,246 | 680,496 |
| both folds, 10 GB pool | 529 | 680,484 |
| folds, 3.2 GB pool | 3,276 | 680,487 |
| folds + stop-walk, 3.2 GB pool | 3,200 | 680,487 |
| + keep-current v2 | 5,679 (heavily contended, so no wall verdict) | 680,487 |
| + compaction (c7on, default 3.2 GB pool) | 277 | 680,487 |
| same binary, compaction off (c7nc) | 2,067 | 680,487 |

The keep-current v2 probe (`c6on.DONE`, rc 0) won T6 with the same digest and 680,487 units. Its 5,679 s wall and
4,355 s CPU are load-confounded, so this run establishes identity but cannot establish a speed gain. The c7 paired
probe used one binary, identical settings except `MTG_BP_STORE_COMPACT=0` in c7nc, and one lane slot per arm. Both
won T6 with digest `050af4c1dc7cbac1` and 680,487 units. The default compact arm took 277.144 s wall / 276.313 s
CPU; the noncompact arm took 2,067.286 s wall / 2,060.306 s CPU. The 7.46x CPU ratio establishes a real speedup
on this pathological game, beyond load variance. Both returned rc 0.

## A/B
- One pooled batch at play settings, seed 88101, binary at 2b7c83790 (no compaction).
- Arms:
  - `on`: defaults;
  - `off`: SPSX fold and stop-walk off;
  - `ident`: as `off`, plus the prep fold off. It must equal `off` game for game.
- Sample sizes: 200 games per arm on the scry decks, 100 on the Orchard-only decks, and 10 on every other suite deck (the stop-walk screen).
- All 2,740 paired games across 85 decks have identical win turns and play digests between `on` and `off`; no game is faster or slower. Every deck's aggregate is unchanged. The `ident` controls (prep fold also off) match `off` in win turn, digest, and units for all 50 games of each of four decks.
- Units differ only on Extra Turns (on/off 0.9409), Maze's End (1.0001), and Niv-Mizzet Combo (0.9996); the other decks are unit-identical. The full per-deck table is `build/scratch/orchard-walk-cost/ab/analysis.txt`.

## Recovery at d8 b0

There is no slower A/B game to replay. The held-out sample meets the per-deck net <= 0 adoption bar with every aggregate equal.

## Unit tests

The full Release unit targets built successfully after compaction. Focused `mtg-test` source filters covering Hinata,
searched scry, payment, continuations, RFX, restrictor order, Alchemist, Karoo, manual taps, Triad prepared rows,
lazy candidates and related providers passed **696/696 cases, 694,243/694,243 assertions**. The separate
`mtg-cantrips-test` passed **117/117 cases, 175,793/175,793 assertions**. Logs:
`build/scratch/orchard-walk-cost/test7-focused.log` and `test7-cantrips.log`.

The c7 cache-lever exactness batch passed all **11/11 jobs, 2,000 games**: with both cache levers disabled, each
game log matched the c6 A/B on-arm log byte for byte. This checks the source revision apart from the cache levers
across the affected scry and Orchard decks (`ab/exact-check.txt`, rc 0). The h102 compaction on/off pair above also
matches win turn, digest and units under the default cache size.

## For the user
- `MTG_SPSX_SCRY_FOLD` and `MTG_BP_PRICED_STOP_WALK` move the priced meter, so they are re-pricings of waste. They are default ON, pending this A/B. On h102 neither moved the digest; the SPS fold moved units by a few.
- `MTG_BP_DERIVE_METER` stays off. Derivation work is still unpriced (bp-cont computations charge 0 units), and that remains the user's decision.
