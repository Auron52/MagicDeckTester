# Fresh 1536000 combined candidate: five exact recoveries

These are current combined-source A-arm replays of five later games from the complete fresh 69-deck population. Every job uses the pinned play job template plus `depth=8`, `budget_ms=0` and `ignore_play_profile=true`, with both repair flags on. All five engine commands exited 0, emitted no forecast divergence or memory cap, and returned the matching original-arm win turn.

| Deck | Seed | Play A turn | Original turn | Exact d8/b0 A turn |
|---|---:|---:|---:|---:|
| Accomplished Alchemist | 1536734 | 5 | 4 | **4** |
| Accomplished Alchemist | 1536866 | 8 | 7 | **7** |
| Accomplished Alchemist | 1536988 | 6 | 5 | **5** |
| Hinata | 1536506 | 7 | 6 | **6** |
| Mazes End | 1536040 | 5 | 4 | **4** |

The sixth later game, Alchemist 1536753 (play T5→T6), remains active at exact depth 8/unlimited. It is **unresolved**, not recovered. `replays.tar.gz` preserves each complete manifest, engine stream, win and unit row. The source and binary identities are pinned in `meta.json`. No adoption or shared default changed.
