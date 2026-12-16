# Merfolk T4 coverage objective bound on current combined source

2026-12-16. A one-game replay of Merfolk Turns seed 30005001 in both
original and A arms used the same combined-source PGO binary as the
[ten-game coverage screen](../merfolk-current-coverage-wins-complete/report.md),
SHA-256 `427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`.
It used the screen's manifest flags and global flags
`MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`,
`MTG_AUGMENT_HASTE_SPLIT=1`, `MTG_EDF_EMPTY_M2_MIRROR=1`,
`MTG_MANA_ORACLE=2`, `MTG_RESOURCE_BOARD_CHECK=1`, plus game traces and
per-game win/unit output. Both jobs exited 0 in the one-slot small lane.

Both arms reproduce the ten-game screen's game-5001 row exactly:
T5, digest `922fc0c985ca7923`, 15,276 units. Each has four T4 and 48 T5
`ORACLE-GAP` reports plus one T4 `APPLY-DROP`. At T4 draw, the structural
traces match the [earlier forced-line witness](../../merfolk658/merfolk658-result.json)
by physical card IDs for the full own battlefield, own hand, and opponent
battlefield, and by life totals (20/17). All own permanents are untapped.
The current run casts the same first library spell, Stonybrook Banneret#46,
and draws the same next library card, Aether Vial#2, on T5. It attacks for
eight damage on T4, leaving the opponent at nine.

The older forced-line bound for this exact T4 position is **at most eight
damage on T4**, below the opponent's 17 life: ready power is five, the
one accessible Sovereign raises it to eight, newly cast bodies/tokens
cannot attack, and the next library card blocks Mihail from reaching
another useful spell. The current board and draws reproduce the
bound's inputs. Therefore none of this game's four T4 oracle reports or
one T4 apply drop can improve its native T5 win to T4. This is a
**no earlier objective gain for the sampled position** call, not a
resolution of the payment/board disagreements, a blanket prune, or a
claim about other Merfolk seeds.

The raw manifest, batch streams, two structural traces, per-game rows,
checker, and checksums are archived here. Run `python3 verify-archive.py`
and `sha256sum -c SHA256SUMS` in this directory. No source, shared
default, profile, ground truth, or adoption verdict changed.
