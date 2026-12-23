# Shared A-core payer: censored matched play screen (2026-12-23)

This default-off experiment compared the same Release binary at shipped play
settings with native payment (`MTG_MANA_L2_PAYER_PROTOTYPE=0`, cache off) and the
copied A-core selector shared by search and real apply
(`MTG_MANA_L2_PAYER_PROTOTYPE=1`, `MTG_MANA_L2_PAYER_CACHE=1`). The latter uses
an exact-request cache and the SAFE payment hook. Both arms used
`l2-flex-single-event-720.json` (18 jobs of 40 games, six decks, same seeds),
`MTG_PGO=0`, and 16 batch workers. They ran serially under the box lock. Raw
receipts are `build/scratch/one-payer-study/l2-live-acore-720-{native,acore}/`.

The native arm completed all 720 games. The A-core arm completed 717 games,
including 15 complete jobs and 117 streamed Gods outcomes. It was stopped
after approximately 55 minutes of wall time because the last three Gods games
had each consumed more than 50 CPU minutes and were still running. Those
three games were `gods_l2root_s1569001` index 23, `gods_l2root_s2573001`
index 0, and `gods_l2root_s3573001` index 14. The process exited 130 by
interrupt; this is a **censored cost screen**, not a completed 720-game A/B.

| Deck | Paired games | Native mean | A-core mean | Delta ± paired SE | Faster / slower | Losses native → A-core |
|---|---:|---:|---:|---:|---:|---:|
| Alchemist | 120 | 4.933333 | 4.933333 | 0.000000 ± 0.016737 | 2 / 2 | 0 → 0 |
| Elves | 120 | 4.250000 | 4.250000 | 0.000000 ± 0 | 0 / 0 | 0 → 0 |
| Gods | 117 | 5.598291 | 5.606838 | +0.008547 ± 0.008547 | 0 / 1 | 2 → 2 |
| Hinata | 120 | 5.316667 | 5.325000 | +0.008333 ± 0.008333 | 0 / 1 | 2 → 2 |
| Jumbo | 120 | 4.066667 | 4.066667 | 0.000000 ± 0 | 0 / 0 | 1 → 1 |
| Niv | 120 | 4.500000 | 4.500000 | 0.000000 ± 0.016737 | 2 / 2 | 0 → 0 |
| **All paired** | **717** | **4.774059** | **4.776848** | **+0.002789 ± 0.004412** | **4 / 6** | **5 → 5** |

Means use the loss-penalized score (`-1`/unwon = 9). The 717 outcomes come
from the per-game `[win]` stderr records, paired to native `.wins` by job and
game index. All 600 games in the 15 completed A-core jobs also have `.wins`
files; 89 of their play digests differ. Their matched engine-reported CPU is
**1,215,291 native → 6,320,773 A-core ms (5.20×)**, with work units
**15,036,133 → 16,344,468**. The three unfinished Gods jobs are excluded
from these matched cost totals. The A-core arm has no measured score gain in
the 717 completed pairs, but the three missing outcomes prevent a complete
quality estimate. Its severe cost tail and the 5.20× cost on completed jobs
reject this A-core selector as the general shared payer at current settings.

The ten moved scores are Alchemist indices 0 (T5→T4), 5 (T5→T6), 6 on the
third seed block (T5→T4), and 17 on the second block (T6→T7); Niv indices 39
on the first block (T4→T5), 25 (T4→T5) and 34 (T5→T4) on the second, and 28
on the third (T5→T4); Hinata index 34 on the third (T4→T5); Gods index 4 on
the third (T7→T8). No new losses occurred in the completed pairs. This
candidate remains default-off. The next live payer design needs a bounded
native upgrade with a hard-line witness and a soft expected-use rank; the
one-applier adoption decision is separate.

No shared branch, defaults, ground truth, profile, or reference changed.
