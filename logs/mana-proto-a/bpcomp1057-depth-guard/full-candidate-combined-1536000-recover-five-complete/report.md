# Fresh 1536000 combined candidate: five exact recoveries

These are current combined-source A-arm replays of five later games from the complete fresh 69-deck population. Every job uses the pinned play job template plus `depth=8`, `budget_ms=0` and `ignore_play_profile=true`, with both repair flags on. All five engine commands exited 0, emitted no forecast divergence or memory cap, and returned the matching original-arm win turn.

| Deck | Seed | Play A turn | Original turn | Exact d8/b0 A turn |
|---|---:|---:|---:|---:|
| Accomplished Alchemist | 1536734 | 5 | 4 | **4** |
| Accomplished Alchemist | 1536866 | 8 | 7 | **7** |
| Accomplished Alchemist | 1536988 | 6 | 5 | **5** |
| Hinata | 1536506 | 7 | 6 | **6** |
| Mazes End | 1536040 | 5 | 4 | **4** |

At the time of this five-job archive, Alchemist 1536753 was still active.
It subsequently completed at T5 in the [all-six recovery archive](../full-candidate-combined-1536000-recover-all-six-complete/report.md).
`replays.tar.gz` preserves these five complete manifests, engine streams,
win and unit rows. The source and binary identities are pinned in
`meta.json`. No adoption or shared default changed.
