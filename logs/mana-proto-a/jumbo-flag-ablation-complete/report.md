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
