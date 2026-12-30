# Fungus v3 reviewed cast-order trial

The full current-list proposal and the user's answers to its ordering
questions are in `docs/design/fungus-cast-order-proposal-2026-11-13.md`.
The older October draft describes an archived decklist and does not apply
to v3. This branch stages the reviewed preferred ranks behind
`MTG_FUNGUS_CAST_ORDER` (default OFF while validation runs).

Preferred sequence: land drop → Wild Growth → Sol Ring → Brightcap Badger
(creature) → Concordant Crossroads → Doubling Season → Undercellar Myconid
→ Utopia Mycon → Thallid → Sporecrown Thallid → Shroofus Sproutsire →
Saproling Migration (unkicked) → Fungus Frolic (Badger's adventure) →
Saproling Migration (kicked) → Saproling Burst → Beastmaster Ascension.
Every v3 cast remains in main 1 under the existing phase rule. The search
still chooses whether to cast each card and resolves Adventure, kicker,
land-Aura host, spore/fade pops, Mycon sacrifice, mana taps, and combat.
The payer and unlock-order search may move a producer earlier when the
preferred sequence is unpayable; this branch has not added the proposal's
R1-R3 provider-specific reorder conditions.

The Release build and `--cast-order-report` pass. The report shows each
listed physical card at its preferred slot; it cannot display the
Adventure/kicker mode slots, which are ranked by `CastOrderActionRank`.
The existing `fungusv3_burst_landing_main1` and
`fungus_site9_adventure_continuation` scenarios pass with the arm ON.

Paired first screen: 200 standard / 100 2HG on identical seeds. No win
turn changed. Work ratios ON/OFF were 1.0000 / 1.0011; CPU ratios were
0.9665 / 0.9601. A disjoint 1,000-standard / 500-2HG check had two
faster standard games, no slower games, and no 2HG win-turn changes.
Work ratios were 0.9924 / 0.9987; CPU ratios were 1.0147 / 1.0429.
The full November adoption matrix completed (44,000 paired games):

| Cell | Pairs | Faster | Slower | Net turns | Work ON/OFF | CPU ON/OFF |
|---|---:|---:|---:|---:|---:|---:|
| standard shipped d5/b20 | 4,000 | 4 | 0 | -4 | 0.9995 | 1.0411 |
| 2HG shipped | 2,000 | 0 | 0 | 0 | 1.0007 | 1.0441 |
| standard d3/b10 | 4,000 | 4 | 0 | -4 | 0.9992 | 0.9861 |
| 2HG d3/b10 | 2,000 | 2 | 1 | -1 | 0.9977 | 1.0156 |
| standard d0 | 10,000 | 17 | 3 | -14 | n/a | 1.0372 |

All four slower cases were replayed at d8 with no budget. The three d0
games (indices 283, 5900, 7372) tied at that depth. The 2HG d3 game
616 persisted: OFF wins turn 4, ON turn 5. The first divergence is turn
one: OFF casts Wild Growth on a Forest, ON casts Sol Ring. With the
subsequent Sporecrown draws, the Wild Growth line casts Badger on turn
two and has lethal turn four. The Sol Ring line delays Badger to turn
three and wins turn five. The full trace is under
`build/scratch/fungus-order-20261230/trace_616/`. With
`MTG_NC_SEARCH=1`, both arms win turn 5 and make the same turn-one
Sol Ring and turn-two Wild Growth/Badger choices. The only persistent
ordinary-search slowdown is therefore a clairvoyant choice of the
turn-one Wild Growth line using later Sporecrown draws. The approved
R1-R3 funding conditions still need resolution. No default-on decision
is claimed yet. Batch artifacts are
under `build/scratch/fungus-order-20261230/`.
