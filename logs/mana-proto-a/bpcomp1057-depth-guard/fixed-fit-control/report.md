# Fixed-candidate FIT unit control (2026-12-15)

The fixed composite candidate is commit `65b01c460`, source tree
`949c0e3d77b59231a04f6c6305b34a6a76b31b12`. A fresh
`./build.sh release -- --target mtg-test` through one `box_lane` slot
completed all 405 build steps with exit 0. Its Release `mtg-test` SHA-256 is
`4e62c3d05b4a2718fe665fce9b85a5c52f03e3d0b05d41500832f05a32db9965`.
The candidate source and test paths were clean at the time of the run.

The exact case `FIT: a shallow rollout cannot inherit the native EDF1199992
probe horizon` ran alone through one lane slot with a 2 GiB RSS cap. It exited
1: one case failed, with 6/9 assertions passing. The three failures were:

| Assertion | Observed values |
|---|---|
| `line.win_turn > state.turn_number + committed - 1` | `6 > 6` is false |
| `line.phases.size() == 1` | `2 == 1` is false |
| `committed == 1` | `2 == 1` is false |

After replacing only the worktree path in the test output, the entire
fixed-candidate stdout matches the [isolated hash variant's output](../promotehash-unit-screen/fitunit.out)
byte for byte. This establishes that the variant did **not introduce this
FIT test failure**. In `FullSearchLineHybrid`, the existing `held_verified`
predicate regards a turn-6 result with two committed phases from turn 5 as
searched through its win turn. That suggests the test's one-phase expectation
is too narrow for the composite candidate, but this control does not prove
the returned phases execute correctly. Neither source tree has a green full
unit suite from this evidence. The full build log, test streams, exit code and
SHA-256 receipt are retained here.
