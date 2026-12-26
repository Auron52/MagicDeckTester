# Early same-batch searched PLAY-cost recipe — AUTHORED, NOT RUN

Objective: get actual preliminary Hinata versus Cantrips PLAY cost **before** the
11,250-outcome training and 22,400-outcome held-out quality cohorts. ROOT owns
source selection, qualification, big-run admission, process monitoring, and the
tracked convergence ledger. This authoring task runs no engine, build, suite,
viewer, remote operation, or qualification. No suite/cache/source files change.

The Python driver has three explicit commands: `stage`, `run`, and `compare`.
It uses the actual batch-manifest schema in `BatchRunner.cpp` and mirrors
`test/regression.sh`: d3 explicitly pins depth with `ignore_play_profile:true`;
d5 omits depth and attaches the real profile/sidecars. The comparator refuses
any effective depth other than the row's intended d3/d5, wrong budget, or wrong
provider. 2HG uses the same apparatus, starting life 30, two opponent heads.
Every job uses horizon 8, zero starting game-index offset, and unrestricted
same-seed concurrency. Hinata's suite LPT weight is preserved; measured cached
suite weights are not imported. One queue and one fresh-`nproc` engine are used.

All relevant FULL searched row counts and seeds are retained:

| Key | Depth | Seed | Games | Budget ms |
| --- | ---: | ---: | ---: | ---: |
| cantrips | 3 | 2002 | 100 | 10 |
| cantrips | 5 | 2002 | 500 | 20 |
| cantrips | 5 | 3003 | 500 | 20 |
| cantrips2hg | 5 | 2002 | 150 | 20 |
| hinata | 3 | 2002 | 75 | 10 |
| hinata | 5 | 2002 | 150 | 30 |
| hinata | 5 | 3003 | 150 | 30 |
| hinata2hg | 5 | 2002 | 75 | 30 |

Exactly eight jobs / 1,700 outcomes (Cantrips 1,250; Hinata 450). These are
the searched rows from the unadopted proposed 2,250-game Cantrips regression
entry and shipped Hinata regression cases. Both d0 rows and Hinata's 3+3
budget0 backstops are omitted entirely. The stager validates both row lists
against snapshots of their actual files and refuses changed row geometry.
There is no arbitrary sample trimming. A future matrix change requires
reviewing the constants and restaging under a new destination.

The metric matches `suite_gate.py`'s pinned
`searched_depth_budget_pooled_seeds_v2`: sum `ms` and games over seeds **within
each (deck key including 2HG, depth, budget)**, divide, then take the largest
shape for each deck family. Do not average the two d5 seed means unweighted,
merge standard with 2HG, compare training throughput, use a cached Hinata cost,
or substitute total core-ms for the gated number. As SuiteGate does, round
each deck's maximum ms/game to four decimals before testing
`candidate <= 3 * reference`. Job `ms` is the engine's summed game-wall/core-ms
measure, influenced by SMT and draining load; `cpu` is reported alongside and
does not replace the contract's `ms`. Same pool/box/binary/run is required.
The report includes all pooled shapes, worst shape, ratio, deterministic work,
physical outcomes, and searched-subset totals. It cannot report full-tier totals.

## Stage only after candidate qualification

Copy `early-play-cost.AUTHORED.input.example.json` to a NEW caller input file.
Replace every placeholder with current, reviewed facts. No source identity is
hardcoded: a later pure-prune integration must first receive its own official
fresh PGO and exact-source green functional qualification. The PGO receipt
must have `normal_rc:0`, `source_tree`, and a `pins` mapping containing at least
`build/PGO/mtg`, its `SRC_TREE`, cards/defaults and official build scripts.
The functional receipt must have `all_checks_passed:true`, `source_tree`, and
the current `test_tree`. Caller-selected `expect` fields bind exact reviewed
statuses; receipt hashes bind the underlying results, so this is not a claim
that a free-form status proves qualification. Existing receipt schemas match
these fields; a different future schema requires an explicit reviewed adapter,
not weakened checks. PGO's training test tree may predate test-only repairs;
current functional test identity is recorded separately.

`pin_sets` validates actual nested receipt pin mappings relative to their
declared roots. `input_pins` must additionally name every pre-training input,
actual normal-process exit and supporting qualification receipt ROOT relied on.
The stager verifies these, the complete candidate src/test file inventory,
all PGO receipt pins, and all runtime inputs before staging and before the
final comparison. Keep the caller checkout/qualification files frozen through
comparison; mutation deliberately invalidates the report. This is a strict
recipe for exact current source, not an adapter to revive old unqualified PGO.

The example candidate flags are an explicitly reviewable **unadopted** snapshot:
buckets+cantrip ON, scry+reorder OFF. ROOT must select the sensible candidate.
The stager requires explicit boolean settings for **every** `MTG_CANTRIPS_*`
per-job lever declared by the supplied source's `HeuristicArm.h`; add all later
copy/trigger/pure-prefix levers with deliberate values if integrated. It copies
and hashes that source's actual `heuristic_defaults.env`. Hinata runs its actual
shipped policy with those common defaults and without a candidate flag override.

Until the final profile, use the common earlier
`baseline-profile/decks/Cantrips/Cantrips.profile.json`. The stager verifies the
baseline receipt and all its pins, pairs its exact decklist to candidate source,
and records `profile_is_final:false`. It does **not** regenerate mulligan/value
artifacts. A later qualified final apparatus may be supplied explicitly using
`profile_is_final:true` plus a hashed `final_profile_qualification` descriptor
with the same `path/sha256/expect/pin_sets` structure; then rerun in a new stage.

Hinata must exactly match the **entire current primary shipped directory**,
including `.value.json`, `.keepmodel.exhaustive.profile.json.gz`, `.escgate.json`,
and any other sibling/nested files. Both full apparatus directories are copied
with directory structure unchanged. No presence-gated sidecar is silently
dropped; additions/removals are checked as well as existing file hashes.
Symlink apparatus is refused. If future code adds an external apparatus path,
extend this recipe explicitly to copy and rewrite or preserve that dependency.

`ldd` resolves the actual PGO dynamic libraries in a clean loader environment;
all resolved libraries are hashed and rechecked. The resolved jemalloc, when
present, is copied beside the stage and loaded from that pinned directory.
`jemalloc_required:true` refuses a missing allocator. Both decks execute the
same copied `bin/mtg`; there is no Release fallback or implicit binary lookup.

```sh
python3 early-play-cost.AUTHORED.py stage /absolute/caller-input.json /absolute/NEW-cost-stage
```

Staging executes only read-only git/ldd provenance queries, hashes and file
copies. Outputs use exclusive creation. A failed preparation leaves its partial
stage for diagnosis; choose another NEW destination after resolving the defect.

## ROOT launch and monitoring

Review the staged manifest and `STAGED.json`. The root agent must finish other
heavy work, audit actual box load/memory, acquire **both** big-run locks in a
parent process for the entire launcher lifetime, arrange the acknowledged
same-type backup, and verify a completion waiter plus separate recurring
two-hour status timer and at-most-30-minute ownership timer **before** launch.
Do not launch this under a small lane or merely because the recipe exists.

Fill a NEW admission receipt from
`early-play-cost.AUTHORED.admission.example.json`: actual integer fresh
`nproc`, exact stage hash, real timer/waiter evidence, `admitted:true`, and
current load audit. Those strings document ROOT's independently verified tool
state; the Python process cannot verify host continuation cells or promise
survival after a closed turn. This runner also checks both locks are held,
fresh affinity count and available RAM. Set the explicit memory values from
the actual box; the example 6-GiB RSS/8192-MiB caches/14-GiB minimum available
are candidate settings to review, not portable machine facts. One engine is
launched. No sampling, waves, timeout, resume, or automatic repeat is allowed.

```sh
python3 /absolute/NEW-cost-stage/driver.py run /absolute/NEW-cost-stage --admission /absolute/root-admission.json
```

The runner strips inherited MTG/PGO/DOCTEST, loader and allocator tuning;
sets only pinned defaults, memory limits, `MTG_DUMP_WINS=1`,
`MTG_DUMP_UNITS=1`, and `MTG_ESC_SKIP_LOG=1` (the existing gdg switch);
then uses `--batch manifest.json --threads <fresh nproc> --gate-probe
--game-log-dir wins`. No full traces, extra oracle, census, discard, unprune,
or search-variant environment is inherited. stdout/stderr, engine PID,
actual `Popen.wait()` exit, start settings, load and memory are persisted.
`RUNNER_COMPLETE.json` is written only after final pins succeed.

ROOT's completion waiter must observe the **actual launcher process** return
and write a NEW external JSON receipt containing its observed `exit_code`,
`stage_sha256`, launcher PID/session and observation time. A written rc before
an assertion or a running process is insufficient; bind the exact stage hash.
Timers and next-stage work stay ROOT-owned. A pending run is not completion.

## Qualify completed output, then decide the next convergence stage

```sh
python3 /absolute/NEW-cost-stage/driver.py compare /absolute/NEW-cost-stage --launcher-exit /absolute/actual-launcher-exit.json
```

`compare` requires actual engine normal0, runner completion0, ROOT actual
launcher exit0, all eight summaries and the 1,700-game done footer. It rejects
duplicate/missing/extra identities; checks physical seed=`row seed + gi`,
game index, effective depth/budget/provider, `.wins`, `.units`, `[win]`, `[gdg]`,
summed units, loss-penalized average, FNV case digest and nonzero timing totals;
rejects unfinished partials or abandoned games; and rechecks all staged,
external qualification, source/test, library and apparatus pins. It writes
an immutable `comparison.json` with final output hashes and no overall
certificate. ROOT should inspect health/diagnostic stderr as well as the JSON.

Within 3x means only `WITHIN_RANGE_CONTINUE_QUALITY` for this source/policy
and attached profile; over 3x means optimize before admission. Neither result
changes the suite, its cost cache, ground truth, shipped policy or profile.
This probe does not run unit/scenario gates, nonconv/fd verification, all three
tiers, held-out quality/recovery, profile generation, Codex-play, viewer/CLI,
refsafe, Windows CI, or `verify_deck.py`. A later source/apparatus change needs
new cost evidence. Final SuiteGate admission/cache flow remains owed.

## Authoring handoff

Owner: bounded `cantrips_early_cost_recipe` Codex; ROOT acknowledged backup.
Authoring goal active until files/review/syntax checks complete. Verified
active-turn 25-minute timer: functions cell 2, armed 2026-12-22 23:48:42 UTC;
retire on actual authoring completion. No engine/build/remote PIDs exist for
this task. ROOT owns every existing process, tracked ledger and next action.
All files belonging to this task have the `early-play-cost.AUTHORED` prefix;
all other repository and scratch files belong to ROOT/other agents.

Validation status and final artifact hashes are recorded separately in the
same-prefix authoring receipt. Only syntax/schema and read-only contract
checks are authorized here; all staging, engine and comparator result paths
remain UNRUN until ROOT separately executes them.
