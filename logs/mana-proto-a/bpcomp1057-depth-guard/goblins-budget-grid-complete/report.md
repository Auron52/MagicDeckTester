# Goblins 1526322 play-budget grid

Candidate composite and guard flags on in both arms; exact
depth-7 play profile with explicit 60/80/120/200 ms budgets.
All eight jobs exited 0 with no FD. The 60 ms win/digest/unit
rows match the paired 1526000 population exactly.

| Budget ms | Original turn | A turn | Original units | A units |
|---:|---:|---:|---:|---:|
| 60 | 3 | 4 | 103,185 | 109,782 |
| 80 | 3 | 3 | 121,211 | 131,058 |
| 120 | 3 | 4 | 96,501 | 108,003 |
| 200 | 3 | 3 | 96,501 | 113,672 |

A recovers T3 at 80 ms, falls back to T4 at 120 ms, and
recovers T3 again at 200 ms; original stays T3. This one-seed
nonmonotonic result does not establish a safe deck budget
change. No shared budget/profile/default changed.
