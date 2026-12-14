# Composite candidate on the six older Alchemist later seeds

The candidate replayed both arms at play settings on all six Accomplished
Alchemist later seeds from frozen-i137 fresh1059. Every deck/profile/flag,
starting-life, opponent, max-turn and play-setting template field matched
the archived fresh1059 job except name, seed, game index and games=1.
Candidate source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`,
binary SHA-256
`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`;
both arms enabled the composite and deferred-depth guard comparison flags.
The 12 jobs used two small-lane slots capped at 4 GiB each beside the
separate frozen-i137 d8 long tail. Engine exit 0; all 12 win/unit pairs
complete; no forecast divergence.

| Seed | Frozen i137 original / A | Candidate original / A |
|---:|---:|---:|
| 1523401 | 4 / 5 | **4 / 5** |
| 1523453 | 4 / 5 | **4 / 5** |
| 1523669 | 5 / 6 | **5 / 6** |
| 1523850 | 5 / 6 | **5 / 6** |
| 1523885 | 4 / 5 | **4 / 5** |
| 1523948 | 5 / 6 | **5 / 6** |

The candidate preserves the later A play outcomes on all six seeds.
Some same-turn digests and unit counts change, so this does not prove
identical search paths. It also does not establish a d8/b0 recovery result:
the frozen-i137 profiled A replay of 1523401 remains live without a
win/unit row, and candidate d8/b0 checks on these six older seeds are
separate outstanding work. The five new candidate Alchemist later seeds
from the complete 1524000–1524999 block all recovered at d8/b0; they are
different games.

The exact manifest, metadata, batch streams, traces, all 12 win/unit
files and SHA-256 receipt are archived here. No defaults or adoption
state changed.
