# Fixed 10% wave reserve fails the full 69-deck screen

2026-12-16. Private source `fda797e18` (tree
`c487df17cbcaa82ba88804ce6c28a3118e592998`) limits the default-off
`MTG_BP_WAVE_RESERVE_PCT=10` schedule to the A arm and gates its trace.
The stamped suite-trained PGO+LTO binary SHA-256 is
`5f8eddf5d3cb5e8e726fee74af44ea41436cd902dea447b4bf9ae346c292e48f`.
The 6,900-job, 69,000-game A-only replay uses every trial job and seed from
the [published paired fresh block](../full-alpha-bloom-1541000-complete/report.md),
with the same deck settings and global candidate flags. It ran from
19:40:11 to 20:22:57 UTC with 32 workers. The original rows are the
published original arm, whose source schedule is unchanged by the A-only
gate. This is a same-seed quality screen, not a clean same-run CPU A/B.

| Same 1,000 seeds per deck | Prior A | Fixed 10% reserve A |
|---|---:|---:|
| Decks net better / tied / worse | 7 / 61 / 1 | **9 / 53 / 7** |
| A-earlier / A-later games against original | 33 / 5 | **38 / 58** |
| A minus original summed turns | −29 | **+38** |
| A-only forecast divergences | 0 | **1** (Blood Sun 1541895) |

The seven net-worse decks are Blood Sun +43, Unpredictable Cyclone +16,
Hinata +3, Landfall Elementals +2, Snow +2, Hydras +1, and Martyr Lifegain
+1. The reservation changes 1,406 A game rows, including units, and makes
54 games later than the prior A arm. Hydras 1541284 does recover its exact
original T6 line, but Hydras 1541164 moves from T5 to T6, so the deck stays
+1. The selected 248 changed-win-turn screen had missed these previously
unchanged games.

The full run **rejects the fixed percentage reserve**. It trades useful
base choices for deferred wave work, creates an A-only forecast divergence,
and fails the user's every-deck net-≤0 rule. No fresh population or
unlimited recovery sweep is warranted for this rejected candidate. A
separate private branch `wip/mana-proto-a-bp-wave-balanced-20261216`
tests one bounded condition: only reserve when unscanned base choices are no
more numerous than known breakpoint slots. Its ten focused Release controls
restore the known Blood Sun, Hinata, Landfall, Cyclone and second Hydras
rows while retaining the Hydras 1541284 T6 improvement; broad validation
remains pending. Neither branch is adopted.

`verify.py` independently reconciles the archived 13,800 raw `.wins` and
`.units` files, all 6,900 job summaries, deck sums, changes and forecast
divergences against the published paired block. Run it and
`sha256sum -c SHA256SUMS` in this directory. `main69-table.md` lists every
deck. The pinned runner and analyzer live one directory above.
