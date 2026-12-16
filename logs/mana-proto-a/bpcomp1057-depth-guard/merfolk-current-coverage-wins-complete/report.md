# Merfolk Turns current-source coverage: per-game objective screen

2026-12-16. The ten Merfolk Turns seeds in the [current-source coverage
census](../current-source-coverage-conv896-complete/report.md) were replayed
in both arms with the same jobs and global flags, retaining per-game win
turns and digests. The combined-source PGO binary SHA-256 was
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`.
One small-lane worker used a 4 GiB cap. Both jobs exited 0, reproduced the
census's ten-game average, aggregate digest and units, and matched on all
ten per-game win turns and digests. The raw jobs, oracle stream, game rows,
runner and checker are archived here.

All selected gaps are in seed **30005001** (game index 1), which wins on
**turn 5** in both arms:

| Selected class | Reports per arm | Decision turn | Objective call |
|---|---:|---:|---|
| `ORACLE-GAP` | 4 | T4 | **Potentially useful**: a turn-4 win remains possible, not established |
| `ORACLE-GAP` | 48 | T5 | **No earlier win from these T5 decisions** in this game |
| `APPLY-DROP` | 1 | T4 | **Potentially useful**: a turn-4 win remains possible, not established |

The original and A arms have the same reports at the same turns. The T4
oracle gaps compare payments and resulting boards for plans involving
Rogue's Passage, Tidal Warrior, Stonybrook Banneret and sometimes Merfolk
Sovereign. The T4 apply drop concerns Deeproot Pilgrimage in a plan with
Tidal Warrior and Stonybrook Banneret. This screen does not establish
whether an omitted T4 outcome is legal or can win immediately; those
questions need a forced-line or deeper outcome check. It does establish
that repairing the 48 T5 disagreements cannot make this already-T5 game
win earlier from those decisions.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` in this
directory to verify the archive. The screen changes no source, profile,
default or adoption verdict.
