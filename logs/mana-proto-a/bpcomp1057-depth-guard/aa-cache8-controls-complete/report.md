# Alchemist depth-8 cache-budget controls

Five exact candidate A-only depth-8/unlimited replays use the same
pinned binary, source, job templates and composite flags as their
previous archived recoveries. Only the existing cache-memory budget
is explicitly set to 8,192 MiB; the process RSS cap is 8 GiB.
All five jobs exited 0 with one CLI depth-8/budget-0 banner each,
no forecast divergence, and **identical win turn, digest and units**
to the prior default-cache runs. This focused check supports a
lower-cache retry if seed 1523401 exhausts its current 24 GiB cap;
it does not establish recovery for that seed.

| Seed | Win turn | Digest | Units |
|---:|---:|---|---:|
| 1523453 | 4 | `0a7514459d9551d5` | 41,337 |
| 1523669 | 5 | `437494697d20f5d4` | 37,581 |
| 1523850 | 5 | `5019f2d495865b07` | 3,873 |
| 1523885 | 4 | `c45f67c2430342df` | 133,412 |
| 1523948 | 5 | `d81936980ff6e9f9` | 95,562 |

Binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`; source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`;
manifest SHA-256 `94783c0b28005f5f98df8be48cb5af81092f75a546f81be1db5c1a7e1dd93ebd`. No shared defaults changed.
