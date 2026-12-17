# Behavior-neutral extraction before the incremental wave scheduler

**2026-12-17.** Private branch `wip/mana-proto-a-wave-stream-20261217`, source
commit `93e80a908`, moves the existing `FSLineWin` deferred-wave scorer into a
local callable block. Its sole call is still after the full base-plan loop;
this commit changes no scheduling. It is isolated from the later behavioral
prototype so a changed digest can be attributed to the right commit.

The optimized Release binary replays **all 11 focused rows** exactly: seven
reserve-off controls (Hydras, both Storage seeds, Blood Sun, published
Goblins, one EDF gain and one Elves gain), plus four reserve-on controls
(Hydras, one Storage seed, Blood Sun and Goblins). Every win turn, play digest
and search-unit count matches the prior PGO source's archived rows. The
Release/PGO comparison is valid for these deterministic outputs; no CPU
comparison is claimed. The branch remains default-off and private.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here. The archive holds
the exact runner, manifests, binary/source identity, batch output and each
raw `.wins` and `.units` row. No default, profile, ground truth or reference
changes follow from this refactor.
