# Selected-source fresh official PGO recipe — AUTHORED, runtime UNRUN

ROOT owns selection, qualification, preparation, resource admission and every
runtime action. The artifact author has run syntax/JSON and read-only contract
checks only. No checkout, source, test, index, official script, build, engine,
remote operation or existing evidence was mutated by this authoring task.

The obsolete a162 432-game training run remains unchanged. Its Cantrips GENd5b20
tails do not qualify later source4dd8 or a future integrated TriggerFirst
candidate. Do not reuse its instrumentation/profile data, use `--resume-use`
across source, alter its counts/budgets, restamp it, or treat it as quality data.

`selected-source-pgo.AUTHORED.py` exposes three explicit commands:
`stage`, `run`, and `qualify`. Nothing launches on import or artifact creation.
ROOT must choose the final source identity; none is hardcoded here.

## Frozen source, history and training inputs

Use a ROOT-owned checkout with exact current `HEAD:src`/`HEAD:test`, a clean
tracked tree, and a reviewed **green** exact-source functional qualification.
A future pure-prefix/default-OFF integration needs its own complete functional
qualification before using this recipe. `input.example.json` requires that
receipt's exact status/hash and explicit supporting normal-process/runtime
input receipt hashes. Caller-pinned official scripts must match the selected
checkout: `build.sh`, `scripts/build_pgo.sh`, `pgo_train_manifest.py`,
`suite_gate.py` and `deck_registry.py`. The staged receipt also hashes all
tracked src/test/scripts/cmake files, CMakeLists/presets, deck apparatus and
default environment. Keep these frozen through qualification.

The official command replaces `build/PGO` binaries/stamps and
`build/pgo-work/train.*`, and **deletes old `profdata`** before instrumentation.
Before staging, ROOT must inspect both resolved output trees, preserve every
needed historical binary/profile-data/log/manifest/provenance artifact under
NEW paths, verify its hashes, and confirm no other live writer uses the target
build tree. Fill `history.example.json` with that actual review and preservation
inventory, then pin the receipt in the input. The driver verifies preserved
hashes; completeness of the historical inventory is ROOT's review responsibility.
An empty preservation inventory is allowed only when both output trees are
absent. There is no automatic archive/delete/clean/checkout/clone action.

If a dedicated checkout is preferable, ROOT may separately create and qualify
one after reference-safety checks. It must contain the exact selected source,
tests, scripts and actual runtime/deck inputs; use its own reviewed build tree.
This recipe does not create it or transfer qualification from another source.
Existing build-volume symlinks should already be inspected: official `build.sh`
may provision its normal worktree build links; no custom CMake route is added.

The first eight named decks retain their actual paths, profiles, value and
keep siblings, and current official GEN settings:

1. `decks/Hinata`
2. `decks/Jumbo Cactuar`
3. `decks/Selesnya Lifegain`
4. `decks/Eldrazi Displacer Flicker`
5. `decks/Accomplished Alchemist`
6. `decks/Elves`
7. `decks/Wellwisher Elves`
8. `decks/Green Stompy`

The ninth directory is a NEW `<stage>/training/Cantrips` containing the exact
selected-source `Cantrips.cod` plus the copied common provisional profile from
`baseline-profile/decks/Cantrips/Cantrips.profile.json`. The list must match
the profile's baseline list. Only these two JSON fields change in the COPY:

```json
{"value_play":{"mull_gen_depth":1,"mull_gen_budget_ms":3}}
```

Other existing `value_play` fields are preserved; the driver verifies semantic
equality after restoring/removing only those two GEN keys. No value/keep sidecar
is invented for the training-only copy. The original baseline profile, actual
candidate profile, PLAY policy, shipped sidecars and suite counts remain intact.

The official manifest generator reads `.profile.json` then `.value.json` GEN
keys. The copied directory has the intended d1/b3 GEN values. The unchanged
eight real directories keep their normal precedence. Stage runs that **unchanged
official generator only**, with `PGO_GAMES=48`, and pins its preview bytes:
9 jobs, 48 each, 432 total, seed7001, explicit GEN depth/budget and
`ignore_play_profile:true`. Actual build training must exactly match that preview.
This change is compiler layout training, not a claim about game quality.

The input's candidate flags are an explicit unadopted example. Set every
`MTG_CANTRIPS_*` per-job lever declared in the **selected source's**
`HeuristicArm.h`, including later copy/trigger/pure-prefix levers if integrated.
The driver refuses missing/unknown keys. Training receives these booleans as
`=1`/`=0` alongside the exact selected-source `heuristic_defaults.env`.

```sh
python3 selected-source-pgo.AUTHORED.py stage /absolute/REVIEWED-input.json /absolute/NEW-stage
```

Stage only writes its new training copy/preview/driver/input receipt and uses
read-only provenance queries. `PYTHONDONTWRITEBYTECODE=1` prevents generator
imports from changing the source tree. The official build remains unstarted.
A failed staging directory is retained; use a NEW path after diagnosing it.

## Admission and official build

ROOT independently verifies the actual completion waiter, separate recurring
two-hour status timer, at-most-30-minute ownership timer, acknowledged Codex
backup, exact launcher ownership and a current exhaustive load/RAM audit.
Admission strings record that evidence; Python cannot verify host conversation
cells or guarantee continuation after the turn closes. Maintain the active ROOT
turn, canonical tracked handoff and real process supervision.

Two explicit admission routes exist. The ordinary `admission.example.json`
uses `route:"idle"`; the driver takes both standard big locks for its entire
lifetime, plus a distinct `build/cantrips-selected-source-pgo.lock` ownership lock.
It fails immediately if a required lock is occupied. It does not queue behind a
hidden long process. ROOT should perform this launch when big capacity is ready.

If approved existing jobs are measured tails still holding old big locks,
ROOT may instead fill `tail-admission.example.json`. This is a **new explicit
approval** to run serial compile and subsequent full-`nproc` training beside
the exact listed tails. Record all live relevant PIDs, Linux `/proc/<pid>/stat`
field22 start ticks, cmdline SHA256, actual combined CPU sample/duration, fresh
affinity count, safe RAM, observed UTC, and the stated next-stage settings.
ROOT verifies that the PID list covers all existing heavy/tail CPU and no writer
shares the selected target build directory. The driver then rechecks PID identity,
takes its own two-second per-thread CPU sample, requires combined existing actual
CPU **<= half fresh affinity**, and checks available RAM against the explicit
reviewed minimum. It holds the distinct ownership lock without acquiring either
occupied old lock. There is no automatic tail detection, cancellation, worker
reduction, budget/count change, or silent lock bypass. The tail permission is
specifically for this stage, not blanket permission for later overlapping pools.

Review the example memory settings on the actual box: RSS6GiB, cache budget
8192MiB and minimum available14GiB are candidate values, not portable host facts.
Compile uses `PGO_COMPILE_JOBS=1` and `MTG_BUILD_JOBS=1`; training uses freshly
read `nproc` via `PGO_THREADS`, keeping all affinity CPUs available to its pool.
The established stack allowance is 64MiB and is recorded. Inherited MTG/PGO,
loader/allocator, compiler-override and tuning environment is stripped. No
extra trace/census/search experiment is enabled beyond explicit selected flags.

```sh
python3 /absolute/NEW-stage/driver.py run /absolute/NEW-stage --admission /absolute/ACTUAL-root-admission.json
```

The only build command is:

```text
./build.sh pgo <the eight unchanged named directories> /absolute/NEW-stage/training/Cantrips
```

It uses the official instrumented-build -> one pooled training batch ->
profile-use+LTO build -> atomic install/stamp chain. No raw CMake, fresh-source
`--resume-use`, custom training runner, sample trimming or alternate binary path
is introduced. ROOT owns the actual launcher completion waiter and next action.

## Normal completion and early-cost handoff

The runner records the official build child PID, `Popen.wait()` normal exit,
stdout/stderr and final input checks. `RUNNER_COMPLETE.json` is written only
after those checks. ROOT must separately observe the actual **launcher process**
return and write an external JSON receipt with `exit_code:0`, exact
`pre_training_sha256`, PID/session, observation time and evidence. A running
process or an rc written before later assertions is insufficient.

```sh
python3 /absolute/NEW-stage/driver.py qualify /absolute/NEW-stage --launcher-exit /absolute/ACTUAL-launcher-exit.json
```

Qualification requires all three normal0 results, unchanged selected source/test
and input pins, actual PGO/train source stamps, exact NUL-delimited TRAIN_ARGS,
TRAINED_ON, preview-identical actual manifest, complete 9-job/432-game footer
and all nine 48-game summaries, actual GEN settings, actual fresh-nproc workers,
Release `-O3`, `-fprofile-use`, partial training and `-flto=1` configuration.
Both installed binaries and actual resolved libraries are hashed; when required,
both DT_NEEDED and actual jemalloc resolution are checked. All qualification,
script, runtime, training apparatus, actual trained-manifest/log/stamp, binary
and library pins are emitted into NEW `qualified.json`. Source-root paths are
relative and external training/receipt/library paths absolute.

The result matches `early-play-cost.AUTHORED.py`'s PGO receipt contract:
`normal_rc:0`, `source_tree`, `test_tree`, reviewed status
`SELECTED_SOURCE_OFFICIAL_PGO_COMPLETE_NOT_POLICY_ADOPTED`, and `pins` including
`build/PGO/mtg`, `SRC_TREE`, cards/defaults and official build scripts. Point its
PGO descriptor at this exact hashed `qualified.json`, with `pin_sets:[{"field":
"pins","root":"<selected source root>"}]`. Also pin `pre-training-inputs.json`,
actual launcher exit and the still-current functional qualification in the early
cost input. Keep the common original Cantrips profile as the cost apparatus;
**never use the GEN-overridden training copy as the quality/PLAY apparatus**.

PGO qualification is compiler provenance only. ROOT next stages and admits the
actual 1,700-outcome same-batch early Hinata PLAY-cost probe before giant quality
cohorts. No quality/adoption/profile-finality/suite/cache/overall certificate
comes from this build. A changed source requires another fresh official build.

## Bounded authoring ownership

This author owns only NEW `selected-source-pgo.AUTHORED*` artifacts in
convergence-reorder. ROOT is the acknowledged same-type backup and owns the
canonical tracked ledger, all source choices, current old runs, future staging,
admission and runtime. Authoring goal/timer are retired only after syntax/schema
and read-only contract checks. The companion authoring receipt records hashes,
source/script provenance and exact validation scope; no staging/build PID exists.
