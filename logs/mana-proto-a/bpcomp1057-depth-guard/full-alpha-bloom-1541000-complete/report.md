# Fresh 69-deck alpha/Bloom candidate population

2026-12-16. The private comparison source `6385e446b` (source tree
`db5b06c86ba40786de0cadf1bd2b15f2a6492774`) ran on its stamped
PGO+LTO binary SHA-256
`83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39`.
The run uses the fixed combined candidate flags plus default-off alpha
1.26 and Dragonstorm turn-one Bloom provider ordering in **both** arms.
All 381 deck, profile and value input hashes match the earlier combined
screen. Each of 69 decks uses its shipped play profile, including Jumbo
Cactuar at 20 ms, on 1,000 fresh paired seeds (1541000–1541999).

The engine completed 13,800 jobs / 138,000 games with 32 workers, from
14:06:57 to 15:25:23 UTC. The independent archive verifier checks all
13,800 job summaries and **every raw win, digest and search-unit row**;
it recomputes deck aggregates, CPU totals and forecast-divergence records.

| Fresh result | Count |
|---|---:|
| Decks net better / tied / worse | **7 / 61 / 1** |
| A-earlier / A-later-or-lost games | **33 / 5** |
| A minus original summed turns across decks | **−29** |
| Forecast-divergence seeds, original / A / A-only | **13 / 13 / 0** |
| A/original thread CPU | **1.08360 (+8.36%)** |
| A/original deterministic search units | **1.00119 (+0.12%)** |

The net-better decks are Elves −17, Accomplished Alchemist −3,
Eldrazi Displacer Flicker −3, Niv-Mizzet Combo −3, Dragonstorm −2,
Beasts −1 and Storage Lands −1. **Hydras is the sole net-worse deck, +1**:
seed 1541284 is original T6 versus A T7, with no offsetting earlier game
in its 1,000 fresh seeds. Goblins ties with no earlier or later game.
Dragonstorm's fresh −2 gain is independent of the six published blocks
where the same alpha/Bloom source reached pooled neutrality.

All five A-later games recover the original win turn at exact depth 8,
budget 0, with the current PGO binary and no forecast divergence. The
[recovery archive](../full-alpha-bloom-1541000-recover-complete/report.md)
checks their job flags against this manifest. A same-binary alpha-1.10
control for Hydras 1541284 reproduces **both** alpha-1.26 play rows,
digests and search units exactly. Thus the alpha change did not create
this fresh Hydras deficit; it remains a finite-budget issue in the
underlying combined candidate. The exact recovery does not erase its
shipped-setting +1 aggregate.

The CPU ratio is a within-run paired-arm measurement; a few small exact
replays shared the machine during part of the batch. It is not a causal
alpha-1.26-versus-1.10 CPU estimate, and it shows **no CPU saving**. The
earlier combined-source fresh block used another seed range and source,
so its 9.45% premium cannot establish an improvement or regression in
source cost here. The deterministic-unit ratio is only +0.12%, leaving
the A-side per-unit cost premium an active design issue.

This fresh source still **fails** the user's literal every-deck net-≤0
adoption gate because Hydras is +1. The published Goblins +1 remains
unrepaired, and selected coverage usefulness and CPU reduction are open.
Keep adoption **HOLD** and all levers comparison-only. No shared default,
profile, ground truth, clean-deck ledger or reference changed.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
verify the retained receipts. `main69-table.md` lists every deck.
