# Jumbo Cactuar: single-flag diagnosis on the two known play losses

Frozen i137 Release binary SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`,
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`.
The exact fresh1049/1051 original and A job templates were narrowed to
one game at seeds 1519021 and 1520125; every other template field was
preserved. For each seed, seven A jobs each disabled one enabled prototype
flag. The engine completed all 18 jobs with exit 0, all 18 win/unit pairs,
and no forecast-divergence line. Original and full-A controls reproduce
the published win turns, play digests and units exactly.

| Setting | 1519021 win turn / units | 1520125 win turn / units |
|---|---:|---:|
| Original | **4 / 6,283** | **3 / 37,489** |
| Full A | 5 / 39,034 | 4 / 40,406 |
| A with `MTG_MANA_SOLVER_AUGMENT` off | **4 / 6,283** | **3 / 37,489** |
| A with any other one of the six enabled flags off | 5 / 39,034* | 4 / 40,406* |

The `MTG_MANA_SOLVER_AUGMENT`-off jobs also reproduce each original play
digest. The six other one-flag ablations all preserve the full A win turn
and digest. Their units are likewise equal to full A except for two tiny
changes: disabling `MTG_MANA_NATIVE_TAIL` adds 18 units on 1519021, and
disabling `MTG_AUGMENT_NO_PLAN_PRICE` removes 18 units on 1520125.
No single supporting flag repairs either loss; the effect is within the
core augmentation path or the search work it induces. This is a focused
diagnosis, not a proposal to disable core A: it would also remove the
unrecoverable-line gains A was built to provide. The remaining direction
is to reduce or schedule augmentation work while preserving its useful
lines, then remeasure all decks on held-out seeds.

`manifest.json`, `meta.json`, both streams, and all 36 per-job `.wins` and
`.units` files in `wins.tar.gz` are archived with SHA-256s in
`receipt.json`. The generating runner is
[`jumbo-flag-ablation.py`](../jumbo-flag-ablation.py).

## Where the core work appears

A separate four-job replay of the exact original/full-A controls enabled
only the print-only `MTG_MANA_SOLVER_PLAY_STATS=1` diagnostic. All four
win turns, play digests and units still match the ablation controls; the
four `[mana-play]` lines and win/unit pairs are under [`stats/`](stats/).
In both A games, all augmentation asks are at the enumerator's gate,
with zero at Solve's consider site:

| Seed | A gate asks | A gate admits | Scalar prefilter refusals | Fast memo hits |
|---:|---:|---:|---:|---:|
| 1519021 | 74,287 | **0** | 49,242 | 24,494 |
| 1520125 | 19,641 | **345** | 8,070 | 10,519 |

The first game loses a turn even though no A gate ask admits a line in
the realised game; this supports a search-cost or scheduling mechanism.
The second game has 345 gate admissions, so its loss may also involve
which augmented plans enter search. These counters do not identify a
safe prune: they cover the realised game, not every forecast line that
could be useful elsewhere.

A further two-job print-only replay enabled `MTG_AUGMENT_WALK_CHECK=1` and
again preserved both A win turns, digests and units. Its diagnostic checks
subsets whose scalar cost exceeds the original mana bound, asks the
augmentation model whether they could pay, and watches for emitted plans
**only when that model refused**:

| Seed | Widened subsets checked | Model refusals | Plans emitted from refused subsets |
|---:|---:|---:|---:|
| 1519021 | 3,918 | 2,130 | 0 |
| 1520125 | 718 | 427 | 0 |

This finds avoidable-looking work in both realised games. The zero-emission
column says nothing about the 1,788 and 291 widened subsets the model did
not refuse; those may still provide useful lines. It is also only a
two-game observation, not a general proof that early refusal is safe.
The exact diagnostic stream and receipts are under [`walk-check/`](walk-check/).

## First play divergence

Four frozen-i137 original/full-A games were replayed with JSON play
traces. Their win turns, play digests and units match the controls above
exactly; engine exit 0 and no FD. In both seeds the opening hand, draw
and turn-1 play match, and the first action difference is on turn 2:

| Seed | Original turn-2 choice | A turn-2 choice | Resulting win turn |
|---:|---|---|---:|
| 1519021 | Wild Growth, then Green Sun's Zenith X=1 | Wild Growth, then Voyaging Satyr | 4 / 5 |
| 1520125 | Wild Growth ×2, Utopia Sprawl, then Chariot of Victory | Wild Growth ×2, Utopia Sprawl, then Nylea | 3 / 4 |

On 1519021 the original casts Satyr on turn 3, then Tooth and Nail on
turn 4; A delays Green Sun's Zenith to turn 3 and wins turn 5. On
1520125 the original casts Green Sun's Zenith X=7 and equips Chariot
on turn 3; A casts Chariot only on turn 3 and wins turn 4. These are
search-choice differences at finite budget, with no forecast divergence;
the traces alone do not establish which internal cost or ranking caused
each choice. The four JSON traces and eight win/unit files are archived
under [`playtrace/`](playtrace/) with a receipt.
