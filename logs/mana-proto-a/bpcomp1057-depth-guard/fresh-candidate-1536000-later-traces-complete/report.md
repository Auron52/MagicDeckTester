# Fresh combined-candidate later games: first action differences

2026-12-16. Twelve single-game jobs replay all six A-later seeds from the
fresh 1536000 69-deck population, in both arms, on the exact combined-source
PGO binary (`c02173b86`, source tree `8b8debb6`, binary SHA256
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`).
Every job uses its published deck, profile, flags and seed. The composite,
haste split and EDF mirror flags are on globally. The engine exited 0;
[the archive verifier](verify-archive.py) matches all 12 win turns,
digests and search-unit rows to the published population and checks the
first action difference from each raw trace. Opening hands and mulligan
decisions match within every pair. No forecast divergence was emitted.

| Deck / seed | Original → A win turn | First realized action difference |
|---|---:|---|
| Mazes End 1536040 | T4 → T5 | T4 main 1: after the same initial land, Exploration, Summit, second Exploration, gates, Amulet and Maze's End sequence, original activates Maze's End; A casts Sylvan Scrying and another Amulet, then never activates it that turn. |
| Hinata 1536506 | T6 → T7 | T6 main 1: original casts Soulfire Eruption and Reality Spasm; A casts Irencrag Feat and Magma Opus. |
| Alchemist 1536734 | T4 → T5 | T4 main 1: original opens Living Wish and reaches Combo Off; A opens Ezuri, Renegade Leader. |
| Alchemist 1536753 | T5 → T6 | T3 main 1: original first casts Arbor Elf; A casts two Feed the Clan before Arbor Elf. |
| Alchemist 1536866 | T7 → T8 | T2 main 1: both play Forest; A also casts Nourish. |
| Alchemist 1536988 | T5 → T6 | T5 main 1: original reaches Combo Off; A opens Utopia Sprawl and Feed the Clan. |

These are realized-play boundaries, not causes of the search choices. They
occur on turns 2–6 and across three providers, so a single local ordering
change is not established by this trace set. All six A games have exact
depth-8/budget-0 recoveries in the [separate recovery archive](../full-candidate-combined-1536000-recover-all-six-complete/report.md). The
candidate still fails the full per-deck quality gate. No source, shared
default, profile, ground truth or reference changed.

The manifest, runner, analyzer, batch streams, wins and traces are retained
here. `python3 verify-archive.py` verifies the archived rows and differences.
