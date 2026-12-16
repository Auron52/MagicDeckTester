# Depth-one wave reservation: Hydras improves, 248 selected games retain gains

2026-12-16. Private, default-off source `f1f6e1657` on
`wip/mana-proto-a-bp-wave-reserve-20261216` adds
`MTG_BP_WAVE_RESERVE_PCT`. At a finite-budget committed depth-one node,
the base candidate loop stops when the remaining budget reaches the
specified reserve and a breakpoint rank is already known; the existing
wave walker then scores the already-scanned bases. Unlimited search is
unchanged. Source tree `0d2af815131be59773862130b028ee2fa53e0230`;
PGO+LTO binary SHA-256
`96fd4dfd04d35b4c2beb582581fe596e9e403b999c6c55f0a0ad1a18c5d68958`.
The source also carries the previous walk-cut comparison flag, held at
`0` throughout. The shared prototype branch and defaults are unchanged.

The focused Hydras 1541284 Release control reproduces the published A
T7/77,389-unit result with reserve `0`. Reserve `10` stops after 75 of
78 base candidates at 16,868 of 18,000 allowed decision units, then
finds the exact original T6 Nissa line at 17,254 units. The per-game
digest is `912008e578e5db59`; total A units are 76,366. Reserve `20`
also gives exact T6, but stops earlier (58/78), so 10 is the candidate.
A separate print-only 40-ms trace finds the same wave at 19,440 units
without reservation, 1,440 beyond the shipped 20-ms limit. Five focused
Release seed controls keep EDF 1525080, Dragonstorm 1525305/1525413
and Goblins 1526322 exact; only Hydras changes. Goblins remains T4.

The PGO screen selects **all 248 A win-turn-change games** from six
published 69-deck populations and the fresh alpha/Bloom block (210+38).
It replays the A arm on the same pinned binary with reserve `0` and `10`,
all published per-job flags, and the current global comparison flags.
Both 248-game batches finish with zero forecast divergences. The
flag-off fresh-block rows match all 38 published current-source A rows
exactly in win turn, digest and units. Flag-on differs in only two rows:

| Game | Reserve 0 | Reserve 10 |
|---|---|---|
| Hydras 1541284 | T7, 77,389 units | **T6**, 76,366 units; exact original digest |
| Niv-Mizzet Combo 1525603 | T6, 172,409 units | T6, 163,899 units; same digest |

All other 246 selected game rows, including the known A gains, are exact.
This is a strong selected-witness check, **not yet a full-deck closure**:
the reservation could change a previously unchanged game, and it also
applies to the original arm in this source version. The emitted
`[bp-wave-reserve]` diagnostics make its 412,410 vs 408,155 ms selected
CPU totals unsuitable as a clean cost comparison. Before a full PGO
population, gate that diagnostic and restrict the schedule to the A arm;
then rerun same-source controls. The adoption recommendation remains
**HOLD**, pending a full same-seed all-deck screen, fresh held-out block,
depth-8 recovery for any new later games, and a measured CPU path.

`runs.tar.gz` retains both 248-game manifests, raw `.wins`/`.units`,
stdout/stderr and metadata. `focused.tar.gz` retains the Hydras unit
trace and five seed controls. `run-bp-wave-reserve-changed.py` is the
pinned runner. Run `python3 verify.py` here and
`sha256sum -c SHA256SUMS`.
