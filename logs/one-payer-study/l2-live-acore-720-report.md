# Shared A-core payer: matched 720-game play screen (in progress, 2026-12-23)

This default-off experiment compares the same Release binary at shipped play
settings with native payment (`MTG_MANA_L2_PAYER_PROTOTYPE=0`, cache off) and the
copied A-core selector shared by search and real apply
(`MTG_MANA_L2_PAYER_PROTOTYPE=1`, `MTG_MANA_L2_PAYER_CACHE=1`). The latter uses
an exact-request cache and the SAFE payment hook. Both arms use
`l2-flex-single-event-720.json` (18 jobs of 40 games, six decks, same seeds),
`MTG_PGO=0`, and 16 batch workers. They ran serially under the box lock. Raw
receipts are `build/scratch/one-payer-study/l2-live-acore-720-{native,acore}/`.
The native arm completed all 720 games; the A-core arm is still running.

As of 11:22 UTC, 15 of 18 A-core jobs have completed. Their 600 paired games
score **4.613333 native → 4.615000 A-core** (loss scored 9), paired delta
`+0.001667 ± 0.005004 SE`: four faster, five slower, no loss-count change,
and 89 changed play digests. The three unfinished jobs are all Gods. The 15
completed jobs consumed **1,215,291 native → 6,320,773 A-core** reported CPU
milliseconds (5.20×), with work units **15,036,133 → 16,344,468**. These are
matched-job cost figures; the active Gods jobs are excluded. One finished Gods
game took 1,846,982 ms, and three further Gods games have each run for over
40 minutes. This cost tail is already a serious obstacle to using A-core as the
general payer.

The complete 720-game decision waits for the remaining win files and job
receipts. No shared branch, defaults, ground truth, profile, or reference has
changed. The one-applier adoption decision is separate.
