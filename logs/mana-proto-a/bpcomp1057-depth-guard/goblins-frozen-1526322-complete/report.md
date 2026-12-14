# Goblins 1526322: frozen i137 control

Two-arm one-game replays use the exact fresh 1526000 job template
at the Goblins play profile (depth 7, 60 ms). Candidate rows
exactly match the complete Goblins population slice in win
turn, digest and units. All four games exit 0 with no FD.

| Source | Original | A |
|---|---:|---:|
| Frozen i137 | T3 | T4 |
| Composite candidate | T3 | T4 |

The candidate changes search units slightly but neither win
turn nor digest. This A-later seed predates the composite fix.
The candidate A replay recovers T3 at depth 8/unlimited in
`full-b24-1526000-recover/Goblins-1526322/`. The complete
1,000-seed Goblins slice is still net +1, so it fails the
strict per-deck adoption bar.
