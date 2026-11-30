# Compilation profile — 2026-11-30

Measured on the 12-core, 10.9 GiB Linux development box with GCC and the Release
configuration. Builds used `MTG_BUILD_JOBS=4` to keep four concurrent C++ compilers
within the available memory. The simulator and `mtg-core` remain at `-O3`.

## Test translation units

The `mtg-test` target already uses a precompiled header. Its 377 test source files
consumed about 164 core minutes in the completed Release rebuild; the 24 engine
library source files consumed about 41 core minutes. Three representative test
files were compiled alone with the target's compiler command, varying only the
optimization flag:

| Test source | `-O3` | `-O2` | `-O1` | `-O1` saving vs `-O3` |
|---|---:|---:|---:|---:|
| `test_deeproot_pilgrimage.cpp` | 31.39 s | 29.43 s | 24.34 s | 22% |
| `test_mill_rules.cpp` | 45.69 s | 46.46 s | 32.69 s | 28% |
| `test_accomplished_alchemist.cpp` | 61.01 s | — | 37.65 s | 38% |

`CMakeLists.txt` now appends `-O1` only to GCC/Clang Release test compilation.
The rebuilt test executable passed 4,407 cases and 3,761,783 assertions. The
simulator binary's compile command still has only `-O3`.

For the final landing rebuild, four jobs were used while the large engine
objects compiled. Once `mtg` linked, the incremental `mtg-test` build was
restarted with six jobs. This keeps the peak memory of the engine compiles
separate from the many smaller test compiles on the same 10.9 GiB box.

## Large engine files and repeated builds

In the same full rebuild, `TurnSolver.cpp` took 692 seconds and
`DecisionProviders.cpp` took 439 seconds. Syntax-only compiles took 17 and 12
seconds respectively, so parsing accounts for little of their Release compile
time. A precompiled header for these files is unlikely to help much; splitting
them would need careful separation of the many shared helpers and a new full
correctness gate.

A rebase containing only `src/analyzer` edits refreshed the working tree's
source timestamps, and Ninja rebuilt 400 steps. The rebuilt `mtg` binary had
the same SHA-256 hash as the previous binary. A compiler cache is a candidate
for this repeated work. CMake supports a
[compiler launcher](https://cmake.org/cmake/help/latest/prop_tgt/LANG_COMPILER_LAUNCHER.html),
but [ccache's precompiled-header requirements](https://ccache.dev/manual/latest.html#_precompiled_headers)
include relaxed macro checks. The test target needs a correctness check before
adopting that configuration.

## Build selection and long-tail order

The ordinary Linux and Windows build wrappers now request only `mtg` and
`mtg-analyze`. The full 377-source `mtg-test` target is built explicitly by the
overnight regression gate and Windows CI. The routine regression gate builds a
six-source `mtg-regression-test` target covering mana payment/oracle, required
tutor shuffles, keep-table loading, provider policy, and rollout cut/store.
Its first Release build took 84 core seconds across the six objects and PCH,
with the link ready 33 seconds after compilation started; all 123 cases and
2,703,337 assertions passed. Ordinary builds therefore avoid the full test
target's roughly 164 core minutes of compilation. Smoke builds no unit target.

Within `mtg-core`, `TurnSolver.cpp` and `DecisionProviders.cpp` now lead the
source list. CMake emitted them as the first two Ninja object edges, allowing
their long optimization passes to start before the smaller engine objects.
This changes scheduling, not compiler flags or the linked engine's source set.
