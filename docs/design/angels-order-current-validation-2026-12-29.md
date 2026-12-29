# Angels: current-source validation of the reviewed cast order

The USER approved the full Angels order on 2026-10-14. It gives the
fourteen current nonland main-deck names distinct ranks, with two
conditional set-level rules: move Giada just after Greaves when her
hasted mana funds an earlier-ranked Angel, and move Thune/Lyra AoD
behind Giada/Youthful when no life-gain converter is present. The order
ships default ON through `MTG_ANGELS_ORDER`. The approved table is in
`docs/design/angels-cast-order-2026-10-14.md`.

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. Arms
differ only in `MTG_ANGELS_ORDER`; all other current defaults are the
same. Standard has 1,000 pairs from seed 9960001. 2HG has 500 pairs
from seed 9970001, 30 starting life and two opponent heads. Each pair
shares seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 16 | 0 | 247 | 0.94166 | 0.97831 |
| 2HG | 500 | 7 | 0 | 143 | 0.95929 | 0.93929 |

Every faster game gains one turn. There is no slower game to replay at
depth 8. The manifest, summary and per-game `.wins` files are in
`build/scratch/angels-order-current/`.

## Historical recovery check

The October adoption record has three depth-3 Giada-counter slower
cases that did not recover at depth 8: standard indices 873 and 1165
(seed base 11410001), and 2HG index 2425 (base 11460001). They were
outside the fresh sample above. Exact current-source depth-3 / 10 ms
and depth-8 / unlimited replays used the original per-game seeds:
11410874, 11411166 and 11462426. Both arms tie on wins in all three
cases at both settings: T4/T4 for the two standard games and T5/T5 for
the 2HG game. The standard index 873 has the same play digest at depth
8, as does 1165 at both settings; the 2HG play digests differ but the
win turn does not. The manifest and outputs are in
`build/scratch/angels-order-current/historical.*`.

**Verdict:** the complete USER-reviewed order remains default ON and
passes current-source validation. The historical nonrecoveries do not
reproduce on current source.
