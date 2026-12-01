# Blood Sun admission decision — 2026-11-29

The user approved a **Blood Sun-specific exception** to the 3× Hinata cost gate. This does not change the gate for other decks or count as a verified gate pass.

The reasons are:

1. Blood Sun is an unusually difficult search deck.
2. Full-search mulligan bottoming accounts for much of its measured work. A completed mulligan profile is expected to remove that fallback cost, so the deck may ultimately cost less than Hinata. This is a prediction, not a measured post-profile result.
3. Extensive correctness and performance work improved the deck but reached diminishing returns before the 3× threshold.

The last full-play, full-lookahead-bottoming ordinary depth-5 same-run gate measured **3.733983× Hinata**: Blood Sun's worse 50-game block used 26,421.04 core CPU ms/game and pooled Hinata used 7,075.833 core CPU ms/game. The prior 2.04× result reduced fallback bottoming and is invalid for this decision. In a representative 30-game run, bottoming trials accounted for 7,788,888 of 9,330,374 charged units (83.5%); this is a work share, not a CPU share. These figures describe the tested topic-branch configuration and must be rechecked for the shared integration build before citing them as its cost.

The measured topic-branch configuration passed all 12 saved first-winning-turn references. A historical seed 3003/index 1 T6→T7 difference against an older binary/configuration remains unresolved; same-current-binary flag comparisons did not reproduce a regression. The exception accepts the cost overage; it does not waive correctness checks or justify describing that historical result as clairvoyance.

The fallback bottomer retains full play depth and budget. Blood Sun's profile generation remains deferred at the user's request so the other container can use the machine. When generation resumes, start a fresh journal against the then-current play digest. The stopped earlier journal has a different play digest and cannot be resumed normally. The experimental 16 MB tier-1 TT allocation, unvalidated land-order prunes, and default-off diagnostic arms are not adopted by this decision.

Detailed measurements, counterexamples, and experiment logs remain on the `bloodsun-analysis` and `bloodsun-mach-prune` topic branches. No `VERIFIED_GATE_PASS` marker should be written for this exception.

## Temporary suite pause — 2026-11-29

The user approved removing Blood Sun from **all three** regression tiers while its exhaustive keep table is unfinished. Its entry rows cost about 14.85 million core-ms in a deck-only regression run; compared with an earlier full-suite run without Blood Sun, that is an estimated 27–30% of the resulting regression cost. This is a cross-run estimate, not a measured same-run share. The attempted K=19 generation projected roughly a week to complete, so the expected near-term reduction in fallback bottoming cost is unavailable. The cost-gate exception above remains historical context, not a claim that Blood Sun currently belongs in the suite.

The 18 removed case rows, fingerprints, per-game `.wins` logs, and job cost estimates can be restored exactly from commit `2bbac47e2e45c1ab31a5e012d2a16f43e06b0b1c`. Restore all three tiers together, then remeasure and accept any ground truth that has changed. Blood Sun's card, scenario, reference, and viewer checks remain available independently. Removing the suite mapping intentionally makes `mullgen.sh run` and `valueleaf.sh run` refuse a new generation until the user chooses to restore the deck or explicitly overrides their suite precondition.

The paused K=19 generation journal remains in the `bloodsun-ship` worktree at `decks/Blood Sun/Blood Sun.keepmodel.exhaustive.raw.json.journal` (397,846 records at pause). Its local `logs/bloodsun_sunday/progress.md` records the pause and resume context; no automatic restart is armed.

## Failed Grim Tutor continuation — 2026-12-01

One sampled six-card mulligan cell repeatedly re-searched the same state after an unpaid Grim Tutor attempt following Blood Sun's draw. There were 39 identical breakpoint re-solves before the recursion cap. A Blood Sun-only guard removes that no-progress loop: the cell still wins on T8, while charged work falls from 335,455 to 116,701 units. The sampled continuation used the diagnostic paired-library sort before an unbiased shuffle; the same hand under the ordinary fixed-seed shuffle wins T7 and does not hit the loop. In the paired 600-rollout diagnostic sample, all 600 win turns matched and total work fell 1.70%; this repairs a possible rare tail rather than establishing a dependable full-profile speedup. Paired checks also found byte-identical traces on all 12 saved references and 60 ordinary full-play games at shipped depth/budget with full fallback bottoming. The general failed-cast switch remains unchanged for other decks. The guard's on/off state is included in the mulligan digest so old journals cannot resume under a different policy.
