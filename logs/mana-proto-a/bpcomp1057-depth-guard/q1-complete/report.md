# Guard-on composite q1: terminal matched sample

The comparison-only composite breakpoint candidate and deferred-depth guard ran
on the exact archived q1 manifest: 880 jobs, 4,400 play-setting games per arm
across ten decks. Frozen candidate source commit `65b01c460` and binary SHA-256
`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`
are in `meta.json`; manifest SHA-256 is
`30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523`.
The two-worker run completed all 880 jobs with engine exit 0 on 2026-12-14 at
14:15 UTC. `wins.tar.gz` retains all 880 win and 880 unit files;
`receipt.json` hashes the archived evidence.

`analyze-q1.py` compares guard-on to the archived guard-off candidate on every
job. The **only win-turn changes** are Gods 1519162 in both arms: T8 to T7,
79,930 to 54,410 units, restoring frozen i137's digest `acc05fecc262009e`.
There are eight additional same-turn digest changes per arm. All five
forecast-divergence lines are exactly identical between guard settings.

`assess-q1-vs-i137.py` compares the same guard-on jobs directly to frozen i137.
There are **three improvements and no worsened win turns**: EDF 1519426 T5 to
T4 in both arms, and EDF 1519700 T6 to T5 in A. EDF's paired turn sum improves
from −4 to −5; all other paired deck sums are unchanged. In particular,
Alchemist stays −5, Elves −13, Gods 0, and NivMizzetCombo +1 on this q1
subset. The candidate's Gods loss seen with guard off is gone. EDF 1519700's
play-setting recovery is backed by the earlier depth-8/unlimited focused
candidate check; this q1 batch itself is at play settings.

| Arm | Frozen i137 units | Candidate units | Candidate / i137 |
| --- | ---: | ---: | ---: |
| Original | 89,115,346 | 95,696,747 | 1.07385 |
| A | 89,566,992 | 96,218,294 | 1.07426 |

Guard-on job CPU totaled 3,887,076 ms original and 4,571,299 ms A (A/original
1.1760). The earlier guard-off q1 ran under different concurrent load; its
job CPU cannot identify the guard's causal CPU effect. The frozen i137 archive
has in-game CPU, rather than this candidate's whole-job CPU, so it cannot
provide a like-for-like absolute CPU ratio either. The fresh 69-deck paired
population is required for the candidate's broad quality and CPU verdict.

The q1 result supports running that population; it does **not** pass A's
adoption bar. Niv's +1 here, the frozen prototype's Jumbo +2/Cyclone +1
across held-out populations, and six unfinished Alchemist depth-8 recoveries
remain open. The candidate stays on its private branch, default off.
