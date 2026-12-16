# Fresh 69-deck check of the corrected wave reserve

2026-12-16. Private comparison source `adeeac97f` (`src` tree
`b686d64021ee8da4d445dd80f13f443af61205f5`) ran on its exact
suite-trained PGO+LTO binary SHA-256
`ebc9fe9587c6d6acd8831b7d6ef89b28e7ba209dc5ccf5e9051ce4ed59f79a0d`.
This is the alpha-1.26/Bloom source plus the corrected A-only 10% depth-one
breakpoint-wave reserve; walk cut was off. Both arms used the same binary,
deck/profile/value inputs and non-arm flags. Each of 69 decks used 1,000
**new paired seeds** (1542000–1542999) at shipped play settings. The engine
completed 13,800 jobs / 138,000 games with 32 workers from 22:09:16 to
23:31:07 UTC. The independent verifier checks every job summary and raw
win, digest and search-unit row, and recomputes the aggregates and costs.

| Fresh result | Count |
|---|---:|
| Decks net better / tied / worse | **6 / 62 / 1** |
| A-earlier / A-later-or-lost games | **34 / 9** |
| A minus original summed turns | **−25** |
| Forecast-divergence seeds, original / A / A-only | **12 / 12 / 0** |
| A/original thread CPU | **1.10442 (+10.44%)** |
| A/original deterministic search units | **1.00071 (+0.07%)** |

The net-better decks are Elves −18, Eldrazi Displacer Flicker −4, Bruna
−2, and Beasts, Blood Sun and Niv-Mizzet Combo −1 each. **Storage Lands is
net worse by +2**: seeds 1542271 and 1542473 each move original T6 to A
T7, with no offsetting earlier game in the 1,000-seed pair. Hydras is net
neutral here, consistent with the [known-block closure](../bp-wave-balanced-positive-all69-1541000-complete/report.md).
The separate [published Goblins control](../bp-wave-balanced-positive-goblins1526322-complete/report.md)
still loses one turn with the same PGO binary and guard.
A [same-binary reserve-off ablation](../bp-wave-balanced-positive-storage-ablation-complete/report.md)
restores both Storage Lands T6 rows exactly, proving the guard caused
those new losses.

The nine A-later games are six Accomplished Alchemist, one Eldrazi
Displacer Flicker and the two Storage Lands seeds. The [exact depth-8,
unlimited-budget recovery](../bp-wave-balanced-positive-fresh1542000-recover-complete/report.md)
passes all nine: eight match the original win turn, and Alchemist 1542070
wins one turn earlier. An A-later finite-budget game remains a quality
failure even if it recovers or improves at unlimited budget.

The paired CPU excess is 7,439,520 ms, while deterministic units rise by
only 1,119,147. Alchemist contributes 1,851,093 ms of that excess and is
net tied despite six earlier and six later games. EDF, Gods, Cyclone,
Blood Sun and Snow add another 2,652,178 ms; those six decks together
account for 60.5% of the excess. The premium is again primarily a cost
per unit and integration issue. The earlier 1541000 block showed +8.36%
on a different source and seed range; it cannot establish that this
source made cost better or worse. This run establishes **no measured CPU
reduction path**.

The corrected guard closes the known Hydras seed without broad same-seed
quality regressions, but the new Storage Lands +2 means that quality has
**not converged under fresh held-out sampling**. Together with published
Goblins +1 and the CPU premium, this fails the literal every-deck
net-≤0 adoption rule and triggers the [narrower integration review](../../../../docs/design/mana-proto-a-integration-rethink-2026-12-16.md)
ahead of the December 22 gate. Keep adoption **HOLD** and the candidate
comparison-only. No shared default, profile, ground truth, clean-deck
ledger or reference changed.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here to verify the
retained receipts. `main69-table.md` lists every deck; `wins.tar.gz`
retains every raw row.
