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
