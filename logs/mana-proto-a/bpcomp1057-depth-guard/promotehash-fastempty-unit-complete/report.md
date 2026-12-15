# Fast-empty promotion variant unit verification

The isolated one-line guard variant built its Release `mtg-test` executable successfully. A full suite pinned to one CPU core passed 4,866 of 4,867 cases; its sole failing assertion was the concurrent tier-2 overflow-store test expecting eight threads to overlap and fill the shared budget. The same focused case passed 1/1 cases and 4/4 assertions with normal CPU affinity. The complete unpinned suite then passed **4,867/4,867 cases and 3,858,795/3,858,795 assertions**, exit 0.

The pinned failure is a test setup effect, not evidence of an engine regression: this variant changes only the empty pending-promotion hash path in `TurnSolver.cpp`, while the failing test exercises `Tier2Overflow.h` directly. Both raw output sets are preserved for review. The variant remains comparison-only; this unit result does not establish CPU benefit or alter the adopted candidate.
