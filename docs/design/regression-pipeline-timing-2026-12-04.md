# Rebase, build, and regression timing reference (2026-12-04)

## Sea Aura order Release measurement, 2026-12-09

On this 32-thread box, the source-matched **Release** pooled smoke/full
regression ran **745 jobs** in **28m20s** game-batch wall and **29m35s** tier
wall. Smoke was **283/283** unchanged; regression was **461/462** unchanged,
with the single Sea Creatures digest change reviewed and accepted at the same
T5 win. Strict viewer replay checked **1,063** references without drift or
gap, and both require-beat games passed. The only unit target built was
`mtg-regression-test` (**10s**). Log:
`build/scratch/sea-aura-order-sea-scope-both-20261209.log`. This is a pooled
time, so it does not isolate smoke cost. The source rebuild before the run
compiled `TurnSolver.cpp` and the two engine executables; it did not build
the full `mtg-test` target.

## Clerics audit fix measurement, 2026-12-08

On this 32-thread box, a source-matched PGO pooled smoke/full regression
run passed **745 jobs / 205,106 games** in **21m05s** game batch wall and
**22m32s** tier wall. Smoke passed **283/283**, regression **462/462**,
strict viewer replay checked **1063** references with zero drift, and the
per-game audit found no changes. The only unit target built was
`mtg-regression-test` (**32s**); the full `mtg-test` was not built. The
queue-head fetch found no new shared commits and rebase was a no-op.
The target-limited incremental Release build passed, then standalone
smoke passed **283/283** in **5m20s** game batch wall and **5m34s** tier
wall. The 136-worktree reference safety scan and 1653-entry ground-truth
check passed. These are warm-cache timings; the no-op rebase and incremental
build do not estimate a conflict-heavy rebase or a cold build.

## Worldfire Ponder before Feat measurement, 2026-12-07

The corrected source-matched PGO pooled smoke/full regression gate
passed **734 jobs / 202,867 games** in **19m20s** game batch wall and
**20m20s** tier wall. Smoke passed **279/279**, regression **455/455**,
scenarios **709/709**, and strict viewer **1052** references, with
zero changed configs. Only `mtg-regression-test` was built (**12s**),
not the full `mtg-test`. The 329-worktree reference scan passed
concurrently. Log: `build/scratch/wf-ponder-feat-bloom-blue-narrow-both.out`.
Queue-head fetch found no new shared commits and rebase was a no-op.
The incremental Release build of only `mtg`, `mtg-analyze`, and
`mtg-regression-test` passed in **26.37s** without `mtg-test`.
Standalone Release smoke passed **279/279** jobs and **709/709**
scenarios with zero changed configs in **7m30s** game batch and
**7m43s** tier wall. Log:
`build/scratch/wf-ponder-feat-bloom-blue-narrow-queue-smoke.out`.

## Worldfire double Feat Bloom-red measurement, 2026-12-06

The source-matched PGO pooled smoke/full regression gate passed **734
jobs / 202,867 games** in **19m45s** game batch wall and **20m49s** tier
wall. Smoke passed **279/279**, regression **455/455**, scenarios
**709/709**, and strict viewer **1052** references, with zero changed
configs. Only `mtg-regression-test` was built (**13s**), not the full
`mtg-test`. The 329-worktree reference scan passed concurrently. Log:
`build/scratch/wf-double-feat-bloom-red-both.out`.
Queue-head fetch found no new shared commits and rebase was a no-op.
The target-limited Release build passed without `mtg-test`;
standalone Release smoke passed **279/279** jobs and **709/709**
scenarios with zero changed configs in **7m35s** game batch and
**7m49s** tier wall. Log:
`build/scratch/wf-double-feat-bloom-red-queue-smoke.out`.

## Worldfire tutor before Overmaster measurement, 2026-12-06

The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games** in **19m50s** game batch wall and **20m56s** tier
wall. Smoke passed **275/275**, regression **448/448**, scenarios
**703/703**, and strict viewer **1052** references, with zero changed
configs. Only `mtg-regression-test` was built (**12s**), not the full
`mtg-test`. The 329-worktree reference scan passed concurrently. Log:
`build/scratch/wf-tutor-overmaster-both.out`.
At queue head, a Wellwisher Elves landing had expanded the suite. The
target-limited merged-tip Release build passed without `mtg-test`;
standalone Release smoke passed **279/279** jobs and **709/709**
scenarios with zero changed configs in **7m41s** game batch and
**7m56s** tier wall. The Worldfire target seed remained zero miss on
the merged binary. Log:
`build/scratch/wf-tutor-overmaster-queue-smoke.out`.

## Latest Worldfire Bazaar-blue measurement, 2026-12-06

The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games** in **19m43s** game batch wall and **20m50s** tier
wall. Smoke passed **275/275**, regression **448/448**, scenarios
**703/703**, and strict viewer **1052** references, with zero changed
configs. Only `mtg-regression-test` was built (**12s**), not the full
`mtg-test`. The 329-worktree reference scan passed concurrently. Log:
`build/scratch/wf-bazaar-blue-both.out`. The build volume stayed near
**323 GiB free** through the PGO rebuild, three 5,000-game oracle
batches, and this gate; host free space was about **405 GiB** afterward.
Queue-head Release smoke passed **275/275** jobs and **703/703**
scenarios with zero changed configs in **7m09s** game batch and
**7m23s** tier wall. The Release build was limited to `mtg`,
`mtg-analyze`, and `mtg-regression-test`. Log:
`build/scratch/wf-bazaar-blue-queue-smoke.out`.

## Latest pooled measurement, 2026-12-06

The Worldfire Halberdier tutor oracle change ran source-matched PGO
`test/regression.sh --both` on this 32-thread box. The pooled game batch
took **19m59s** for **723 jobs / 200,597 games**; total tier wall was
**21m02s**. Smoke passed **275/275**, regression **448/448**, scenarios
**703/703**, and strict viewer replay checked **1052** references with
zero drift or gap. The only unit target built was the six-source
`mtg-regression-test` (**10s**). The all-worktree reference safety scan
ran concurrently. Log: `build/scratch/wf-halberdier-tutor-both.out`.
This pooled time measures smoke and regression together, so it is not a
standalone smoke cost. The build volume stayed at about **324 GiB free**
through the PGO build, three 5,000-game oracle blocks, and this gate.
The queue-head standalone Release smoke on the same source passed
**275/275** jobs and **703/703** scenarios with zero changed configs:
**7m37s** game batch, **7m51s** tier wall. The target-limited Release
build completed without compiling the full `mtg-test` executable.
Log: `build/scratch/wf-halberdier-tutor-queue-smoke.out`.

The next Worldfire Halberdier/Song payment change repeated the pooled
PGO `--both` gate at **19m50s** game batch wall and **20m55s** tier wall
for the same **723 jobs / 200,597 games**. Smoke **275/275**, regression
**448/448**, scenarios **703/703**, and strict viewer **1052** all
passed with zero changed game configs. The six-source
`mtg-regression-test` stage took **10s**; the full `mtg-test` was not
built. The 329-worktree reference safety scan ran concurrently. Log:
`build/scratch/wf-halberdier-song-red-bank-both.out`.
Its queue-head standalone Release smoke passed **275/275** jobs and
**703/703** scenarios with zero changed configs in a **7m30s** game
batch and **7m43s** tier wall. The target-limited Release build covered
`mtg`, `mtg-analyze`, and `mtg-regression-test`, with no `mtg-test`
build. Log: `build/scratch/wf-halberdier-song-red-bank-queue-smoke.out`.

The next Worldfire double-Personal-Tutor Bloom-blue source change
repeated pooled PGO `--both` at **19m41s** game batch and **20m44s**
tier wall for the same **723 jobs / 200,597 games**. Smoke **275/275**,
regression **448/448**, scenarios **703/703**, and strict viewer
**1052** all passed with no changed configs. The six-source
`mtg-regression-test` took **12s**; the full `mtg-test` was not built.
The 329-worktree reference safety scan ran concurrently. Log:
`build/scratch/wf-double-personal-bloom-both.out`.
Its queue-head standalone Release smoke passed **275/275** jobs and
**703/703** scenarios with no changed configs in a **7m10s** game
batch and **7m24s** tier wall. The target-limited Release build covered
`mtg`, `mtg-analyze`, and `mtg-regression-test`, without building
`mtg-test`. Log: `build/scratch/wf-double-personal-bloom-queue-smoke.out`.

This reference measures the Worldfire landing workflow on the 32-logical-thread
dev box (AMD Ryzen 9 9955HX, 16 cores with SMT, 47 GiB RAM). The worktree's
`build/` is on the ext4 build volume. Use wall time for scheduling; `units`
compare engine work across machines, while `ms` in batch logs includes host
contention.

## Required build scope

For a rebase that changes engine code, build Release `mtg` with
`./build.sh release -- --target mtg`. Smoke uses that engine and compiles no
C++ unit target. The full regression builds and runs only the six-source
`mtg-regression-test` target automatically. The much larger `mtg-test` target
belongs to the overnight tier and is excluded from this workflow. The mana
analyzer's long oracle runs can use a source-matched PGO+LTO `mtg` built
separately; PGO training is not needed for the landing smoke gate.

## Measured reference

| Stage | Wall time | What was measured |
| --- | ---: | --- |
| Fetch | **38.22s** | `git fetch origin`; fetched several other branches. |
| Rebase | **2.32s** | `git rebase origin/phase-1-2-deck-analyzer`; already up to date, no commits replayed. Conflict resolution and a real replay are not represented. |
| Release build | **6.37s** | `./build.sh release -- --target mtg` after the no-op rebase; fingerprint and flag registry only, no C++ object recompiled. |
| Release source rebuild | **3m28.10s** | Same target-limited command after editing `src/ai/TurnSolver.cpp`; compiled that file and the generated flag registry, then linked `mtg`. No full unit executable. |
| Smoke | **8m45.71s** | Standalone `MTG_PGO=0 test/regression.sh --smoke` on Release: 271/271 pass, 84,662 games, game batch 8m32s, scenario stage 1m22s concurrent, per-game audit 4s. |
| Full regression | **21m34.01s** | Standalone `MTG_PGO=0 test/regression.sh` on Release: 434 jobs, 113,320 games, 412 pass, 22 unchanged known failures, zero new; 20m54s game batch, 10s `mtg-regression-test` build/run, 12s audit. |
| Pooled smoke + regression | **21m16.24s** | Source-matched PGO `test/regression.sh --both`: one shared 20m11s game batch, 705 jobs, 197,982 games. Smoke 271/271 pass; regression 412 pass, 22 unchanged known failures, zero new. |
| Optional PGO+LTO build | **17m04.26s** | `./build.sh pgo` after the next Worldfire source change, including instrumented compile, 340-job training batch, and optimized link. Needed for long oracle runs, not for a queue-head Release smoke. |
| Reference safety scan | **about 12m35s** | Checked 345 worktrees before landing. Duration is the scan log's creation-to-last-write interval; filesystem and checkout count matter. This is outside the regression harness. |

A second queue-head landing on this box replayed six commits without a
conflict, rebuilt only `mtg`, `mtg-analyze`, and `mtg-regression-test`, and
passed **123/123** targeted unit cases. Its standalone Release smoke took
**9m11s** tier wall (**8m56s** batch) for **275/275** cases. The case count
grew after other shared changes landed, so this is a second measurement,
not an exact repeat of the 271-case row above. The all-worktree reference
scan again passed **345** worktrees, and the ground-truth check found **1600**
consistent logs. The same landed commit's Windows CI took **1h27m12s**
end to end; its Release build step ran from 18:26:06 to 19:47:40 UTC,
about **81m34s**. That Windows result is a separate machine and workflow,
not part of the local landing smoke budget.

The next queue-head landing, after rebasing the shared replay repair,
passed the **346**-worktree reference scan and the same target-limited
Release build and **123/123** small unit cases. Standalone Release smoke
passed **275/275** in **8m45s** tier wall (**8m30s** batch). The ground-truth
check again found **1600** consistent logs. This is a third standalone
smoke measurement on the same box.

The previous source-matched PGO pooled gate on this box completed 705 jobs
and 197,982 games in **20m48s of batch wall**. Its small regression unit
build/run took **11s**; scenario sanity took 3m14s, strict reference replay
2m45s, and the two require-beat checks 2s. These side stages ran beside
the game batch on shared tokens. The per-game smoke and regression audits
then took 4s and 13s. Source: local
`build/scratch/wf-pond-preord-feat-regression.out`.

The measured **fetch + no-op rebase + no-op Release build + standalone
smoke + standalone full regression** sequence totals **41m07s**, excluding
queue wait, reference safety scan, and CI. The two standalone tiers repeat
some setup and scenario work; a pooled `--both` run is faster when both
tiers are needed together. The rebase had no replay or conflicts, and
the first build did not recompile C++, so those two rows are lower bounds.
A one-file engine rebuild on the next Worldfire change was **3m28s**;
substituting it for the no-op build makes the sequence **44m29s** before
queue wait and reference scan, or **about 57m04s** including the measured
all-worktree scan. A full clean build may cost more. The test stage walls are real
measurements on the landed Tarn/Bloom source.

The repository's stated tier budgets are smoke **under 15 minutes** and
regression **under 45 minutes**. Standalone Release smoke has **6m14s** of
headroom; standalone Release regression has **23m26s**. Neither tier is near
its limit on this box, so this measurement does not justify pruning. The
current matrix already warns that seven play rows are below its Hinata
sample floor. A slow machine may
cross these limits and needs its own stage times before changing the case
counts.

## Smoke rebalance, 2026-12-05

Seven expensive smoke rows now retain a short seed-1001 prefix and run
their remaining **252** games in regression with the original global game
indices. All **275** smoke jobs remain, including play depth and 2HG
coverage; the complete `--both` inventory remains **200597** games with
zero additions or removals. The standalone source-matched PGO smoke passed
**275/275** with a **5m21s** game batch and **2.8 worker-hours** of job
time, versus **3.4 worker-hours** for the previous matrix. The earlier
standalone **8m45s** figure used Release, so the wall figures are useful
for scheduling but are not a same-binary A/B attribution. The final
matrix log is `build/scratch/smoke-trim-final.out`.

The follow-up pooled `--both` gate took **20m22s** of game batch wall,
versus **20m25s** before the transfer; all seven moved tail jobs matched
their old per-game baseline, and the 22 known full-regression failures
were byte-identical. The full-tier unit target took **10s**, with no
`mtg-test` build. Log: `build/scratch/wf-needle-smoke-trim-both.out`.

On the rebased queue-head source, standalone Release smoke passed **275/275**
with a **7m58s** game batch while the **346-worktree** reference safety
scan ran concurrently. The earlier Release smoke batch was **8m30s** on
a different shared source without the concurrent scan, so these are
scheduling observations rather than a controlled A/B. The target-limited
Release build and **123/123** small unit tests passed; only
`mtg-regression-test` was built. Queue logs:
`build/scratch/wf-needle-{queue-smoke,reference-scan,release-build,unit}.out`.

The next Worldfire queue-head standalone Release smoke passed the same
**275/275** jobs and **700/700** scenarios with an **8m08s** game batch,
zero changed game configs, and no lost game groups. Its target-limited
Release build covered `mtg`, `mtg-analyze`, and the six-source
`mtg-regression-test`; it did not build `mtg-test`. Logs:
`build/scratch/wf-prebrain-queue-{release-build,smoke}.out`.

The later Worldfire Skerry queue-head gate again kept **275/275** smoke
jobs and **700/700** scenarios. Its standalone Release game batch took
**7m22s**, with zero changed configs. The target-limited Release build
included `mtg`, `mtg-analyze`, and `mtg-regression-test`, and still did
not build `mtg-test`. Log:
`build/scratch/wf-skerry-marker-queue-{release-build,smoke}.out`.

A later queue-head Release `--both` gate on the rebased Worldfire
Ponder/Rift source completed **723 jobs / 200592 games** in **28m55s** of
game batch wall. Smoke passed **275/275**, scenarios **700/700**, strict
reference replay covered **1034** games with no drift or gap, and full
regression had **426 passed, 22 unchanged known failures, zero new**.
The six-source `mtg-regression-test` stage took **13s**; no full unit
executable was built. The 346-worktree reference scan ran concurrently
and passed. This is a pooled Release measurement, not a standalone
regression or smoke measurement. Log:
`build/scratch/wf-ponder-rift-queue-both.out`.

The Worldfire Vents/Bloom source-matched PGO pooled gate on 2026-12-05
completed **723 jobs / 200,592 games** in **18m34s** of game batch wall
and **20m08s** of tier wall. Smoke passed **275/275**, scenarios
**700/700**, strict reference replay **1,042** with zero drift or gap,
and regression had **426 passed, 22 unchanged known failures, zero new**.
This is a pooled timing point; standalone Release smoke and the
queue-head reference scan are measured separately. Log:
`build/scratch/wf-vents-bloom-both.out`.

After rebasing the storage-lands shared landing, target-limited Release
`mtg` and `mtg-analyze` built successfully. Standalone Release smoke
passed **275/275** jobs and **700/700** scenarios in **7m26s** of game
batch wall and **7m40s** of tier wall, with zero new failures or searched
play changes. This is the same broad smoke matrix, run by itself, on the
rebased source. Log: `build/scratch/wf-vents-bloom-queue-smoke.out`.
The reference safety scan then checked **347** worktrees and passed;
its own log is `build/scratch/wf-vents-bloom-queue-reference-scan.out`.

The rebased Halberdier candidate's fresh source-matched PGO+LTO build
took **16m57s** from log creation to completion on this box. It compiled
only `mtg` and `mtg-analyze` in each build phase and trained on the
suite's **345 jobs / 9,168 games**. This is an optional long-oracle setup
cost, separate from the queue-head Release build and standalone smoke.
Log: `build/scratch/wf-halberdier-pgo-build.out`.

On that PGO binary, the repeated pooled `--both` gate completed
**723 jobs / 200,592 games** in **19m05s** batch wall and **20m10s**
tier wall. The tier built and ran only `mtg-regression-test` in **11s**,
passed smoke **275/275**, scenarios **700/700**, strict reference replay
**1,042/1,042** with zero drift or gap, and full regression **448/448**
with no changed games. The first pooled run took **18m50s** batch wall
but had one intermittent same-score Merfolk play digest; isolated
same-binary replays and a six-case Merfolk regression passed, and the
repeat full gate passed. Logs:
`build/scratch/wf-halberdier-{both,both-repeat,merfolk-regression}.out`.
The corresponding all-worktree reference safety scan checked **347**
checkouts and passed in **12m08s** (log creation to last write), outside
the pooled regression tier. Log:
`build/scratch/wf-halberdier-reference-scan.out`.

At the Halberdier queue head, a clean three-commit rebase over the
Beasts landing left the engine source tree unchanged. The target-limited
Release `mtg` and `mtg-analyze` build passed; it recompiled
`TurnSolver.cpp` after checkout. Standalone Release smoke then passed
**275/275** jobs and **700/700** scenarios in **8m03s** game batch
wall and **8m17s** tier wall, with zero changed games. The post-rebase
reference safety scan ran concurrently, so this smoke wall includes
that filesystem activity. The scan passed **347** checkouts in **14m55s**
from log creation to last write. Logs:
`build/scratch/wf-halberdier-queue-head-{release-build,smoke,reference-scan}.out`.

## Storage oracle landing, 2026-12-06

The source-matched PGO pooled `--both` gate completed **723 jobs /
200,592 games** in **20m16s** game batch wall and **21m38s** tier wall.
Smoke passed **275/275**, scenarios **700/700**, strict viewer replay
**1,042/1,042** with no drift or gap, and full regression **448/448**
with zero changed games. Its only unit build was `mtg-regression-test`
(**32s**). The all-worktree reference scan ran concurrently and passed
**348** checkouts in **20m32s** from log creation to last write. The
queue-head target-limited Release build took **about 6s** with no C++
recompile, then standalone Release smoke passed **275/275** in **7m19s**
batch wall and **7m32s** tier wall. Logs:
`build/scratch/wf-storage-batch-{both,reference-scan,queue-release-build,queue-smoke}.out`.
The long reference scan and pooled gate shared the filesystem, so this
is a simultaneous-work measurement rather than an isolated scan cost.

The next Worldfire batch-settlement landing's source-matched PGO
`--both` gate completed **723 jobs / 200,592 games** in **20m02s**
batch wall and **21m11s** tier wall. Smoke passed **275/275**,
scenarios **700/700**, strict viewer replay **1,042/1,042**, and full
regression **448/448** with zero changed games. Its concurrent reference
safety scan passed **348** worktrees in **20m16s** from log creation to
last write. Queue-head target-limited Release build passed, then
standalone Release smoke passed **275/275** in **7m35s** batch wall and
**7m50s** tier wall. Logs:
`build/scratch/wf-batch-variants-{both,reference-scan,queue-release-build,queue-smoke}.out`.
That landed commit's Windows CI passed in **1h28m47s** end to end;
the Windows machine and full unit build are separate from the local
target-limited landing measurements.

The next Worldfire Ponder/Overmaster/Halberdier source-matched PGO
`--both` gate completed **723 jobs / 200,592 games** in **19m02s**
batch wall and **20m02s** tier wall. Smoke passed **275/275**,
scenarios **700/700**, strict viewer replay **1,042/1,042** with zero
drift or gap, and full regression **448/448** with zero changed configs
or play digests. The full-tier unit stage built only the six-source
`mtg-regression-test` in **11s**. The all-worktree reference safety scan
passed **348** checkouts. Log:
`build/scratch/wf-overmaster-halberdier-both.out`.
The source-matched PGO+LTO build for this candidate took **about
16m30s** from build-log creation to completion, including its pooled
345-job training batch. Log:
`build/scratch/wf-overmaster-halberdier-pgo-build.out`.
The queue-head target-limited Release build reused compiled objects
after a no-op rebase. Standalone Release smoke passed **275/275** and
**700/700** scenarios with zero changed games in **7m20s** batch wall
and **7m33s** tier wall. Log:
`build/scratch/wf-overmaster-halberdier-queue-smoke.out`.
The post-rebase all-worktree reference safety scan passed **348**
checkouts in **12m18s** from log creation to last write. It ran after
the standalone smoke, so its wall was additional queue-head time.
Log: `build/scratch/wf-overmaster-halberdier-queue-reference-scan.out`.

## Worldfire Song storage oracle candidate, 2026-12-06

The source-matched PGO+LTO build took **16m33s** from build-log creation
to completion, including its pooled training batch. Tree:
`f2b727d1fd72b92f710214c3c1ed0bf71fe5ae5e`; log:
`build/scratch/wf-song-storage-keep-pgo-build.out`. The candidate's
all-worktree reference safety scan passed **348** checkouts before the
queue-head validation. The queue-head rebase was a no-op. The
source-matched PGO `--both` gate passed **723 jobs / 200,597 games** in
**20m18s** batch wall and **21m30s** tier wall. Smoke passed **275/275**,
scenarios **700/700**, strict viewer replay **1042** references with
zero drift or gap, and full regression **448/448** with no changed
configs or play. The full tier built only the six-source
`mtg-regression-test` in **20s**. The post-rebase reference scan passed
**348** checkouts. The queue-head target-limited Release build passed
without recompiling the engine objects. Logs:
`build/scratch/wf-song-storage-keep-{both,queue-reference-scan,queue-release-build}.out`.
Standalone Release smoke passed **275/275** and **700/700** scenarios
with zero changed configs or play. It took **7m57s** batch wall and
**8m13s** tier wall. Log:
`build/scratch/wf-song-storage-keep-queue-smoke.out`.

## Worldfire Tutor/Song/Halberdier queue head, 2026-12-06

The rebased Worldfire Tutor/Song/Halberdier candidate on 2026-12-06
passed a source-matched PGO pooled `--both` gate: **723 jobs /
200,597 games**, **20m27s** game batch and **25m39s** tier wall. The
rebased six-source `mtg-regression-test` build took **3m51s**; no full
unit executable was built. Smoke passed **275/275**, scenarios
**703/703**, strict viewer replay **1,042** references, and regression
**448/448**, with no searched play changes. The target-limited Release
`mtg`, `mtg-analyze`, and `mtg-regression-test` build passed. Standalone
Release smoke passed **275/275** and **703/703** scenarios in **9m17s**
batch wall and **9m39s** tier wall. A read-only worktree audit overlapped
the first part of smoke, so this is a scheduling observation rather than
an isolated smoke benchmark. Logs:
`build/scratch/wf-tutor-song-halberdier-queue-{both,release-build,smoke}.out`.

## Worldfire double-suspend Tutor candidate, 2026-12-06

The source-matched PGO+LTO build took **16m21s** from build-log
creation to completion, including 345 training jobs / 9,168 games.
The flag-off fitted 5,000-game oracle control took **3m57s**;
the flag-on run including its oracle-off play-identity arm took
**6m11s**. These are repeated-source measurements, not part of the
landing smoke budget. Tree:
`9c0a2279535ab1b3f6d2e38beed5a9628d66d268`; logs:
`build/scratch/wf-double-suspend-tutor-{pgo-build,fit-off,fit-on}.out`.

The source-matched PGO pooled `--both` gate passed **723 jobs /
200,597 games** in **20m17s** game batch wall and **21m16s** tier
wall. Smoke passed **275/275**, scenarios **703/703**, strict viewer
replay **1,052** references with no drift or gap, and full regression
**448/448** with no searched play changes. Its only unit build was
`mtg-regression-test` (**11s**); no full `mtg-test` executable was
built. A reference safety scan of **329** worktrees ran concurrently
and passed. Log: `build/scratch/wf-double-suspend-tutor-both.out`.
The queue-head fetch/rebase was a no-op; the target-limited Release
build passed. Standalone Release smoke then passed **275/275** jobs and
**703/703** scenarios in **7m19s** batch wall and **7m33s** tier wall,
with zero changed games. The ground-truth check found **1,607**
consistent logs. Log:
`build/scratch/wf-double-suspend-tutor-queue-smoke.out`. This is
another broad standalone smoke measurement below the 15-minute budget.

## Worldfire Feat/Ponder double-suspend candidate, 2026-12-06

Source-matched PGO+LTO pooled smoke and full regression on the 32-thread
box took **18m48s game batch wall** and **19m49s tier wall** for
**723 jobs / 200,597 games**. Smoke passed **275/275**, full regression
**448/448**, scenarios **703/703**, and strict viewer replay **1,052**
references with zero drift or enum gap. The only unit target built was
`mtg-regression-test` (**13s**). Log:
`build/scratch/wf-feat-double-suspend-both.out`.

The queue-head fetch required no rebase replay; the target-limited
Release build completed in **6s** with no source recompile because the
candidate had already been built. Standalone Release smoke then passed
**275/275** jobs and **703/703** scenarios in **5m34s batch wall** and
**5m50s tier wall**, with zero changed configs. The ground-truth check
found **1,607** consistent logs. Log:
`build/scratch/wf-feat-double-suspend-queue-smoke.out`. This is a
measured standalone smoke cost well below the 15-minute maximum.

## Worldfire Bazaar red before Song candidate, 2026-12-06

Source-matched PGO+LTO pooled smoke and full regression on the 32-thread
box passed **723 jobs / 200,597 games** in **19m02s game batch wall**
and **20m04s tier wall**. Smoke passed **275/275**, full regression
**448/448**, scenarios **703/703**, and strict viewer replay **1,052**
references with zero drift or enum gap. The only unit target built was
`mtg-regression-test` (**14s**). Log:
`build/scratch/wf-song-bazaar-both.out`.

The queue-head fetch required no rebase replay, and the target-limited
Release build passed. The ground-truth check found **1,607** consistent
logs; the all-worktree reference scan passed **329** checkouts.
Standalone Release smoke passed **275/275** jobs and **703/703** scenarios
with no changed configs in **4m54s game batch wall** and **5m12s tier
wall**. Log: `build/scratch/wf-song-bazaar-queue-smoke.out`. This is
another broad standalone smoke measurement below the 15-minute budget.

## Worldfire Ponder pin-gap repair, 2026-12-07

Source-matched PGO+LTO pooled smoke and full regression passed **734 jobs /
202,867 games**: smoke **279/279**, regression **455/455**, scenarios
**709/709**, strict viewer **1,052 refs**, and zero changed configs.
Game batch wall was **19m17s** and tier wall **20m17s**. The only unit
target built was `mtg-regression-test` (**11s**); no full `mtg-test`
executable was built. Log:
`build/scratch/wf-ponder-feat-payoff-guard-both.out`.

Queue-head fetch/rebase was a no-op. The target-limited Release build
took **26.17s**. Standalone Release smoke passed **279/279** jobs and
**709/709** scenarios with zero changed configs in **7m41s** game batch
wall and **7m55s** tier wall. Log:
`build/scratch/wf-ponder-feat-payoff-guard-queue-smoke.out`.

## Worldfire Personal Tutor/Song storage oracle, 2026-12-07

Source-matched PGO+LTO pooled smoke and full regression passed **734 jobs /
202,867 games**: smoke **279/279**, regression **455/455**, scenarios
**709/709**, strict viewer **1,052 refs**, and zero changed configs.
Game batch wall was **20m46s**, tier wall **25m33s**. The only unit
target was `mtg-regression-test` (**3m51s**) after an oracle header
change; `mtg-test` was not built. Serial stale-worktree cleanup was
running at the same time, so this is an overlapping-workload timing.
Log: `build/scratch/wf-personal-song-storage-both.out`.
Queue-head fetch/rebase was a no-op; the target-limited Release build
took **39.72s** without `mtg-test`. Standalone Release smoke passed
**279/279** jobs and **709/709** scenarios with zero changed configs
in **8m30s** game batch wall and **8m45s** tier wall. Serial worktree
cleanup overlapped this run. Log:
`build/scratch/wf-personal-song-storage-queue-smoke.out`.

## Worldfire double-Song Bazaar suspend blue bank, 2026-12-07

Source-matched PGO+LTO pooled smoke and full regression passed **734 jobs /
202,867 games**: smoke **279/279**, regression **455/455**, scenarios
**709/709**, strict viewer **1,052 refs**, and zero changed configs.
Game batch wall was **19m42s**, tier wall **20m45s**. The only unit
target was `mtg-regression-test` (**11s**); `mtg-test` was not built.
Log: `build/scratch/wf-double-song-bazaar-suspend-both.out`.
Queue-head fetch/rebase was a no-op. The target-limited Release build
took **26.39s** without `mtg-test`. Standalone Release smoke passed
**279/279** jobs and **709/709** scenarios with zero changed configs
in **7m31s** game batch wall and **7m47s** tier wall. Log:
`build/scratch/wf-double-song-bazaar-suspend-queue-smoke.out`.

## Historical slow-machine comparison

`CLAUDE.md` records a 2026-11-20 lease on the 12-thread, roughly 11 GiB
machine: **19m rebase, 87m Release build while swapping, 61m PGO build,
49m smoke**. That was an overbuilt path. The repository now directs queue
holders on that machine to build Release only and smoke with `MTG_PGO=0`;
the target-limited build above also avoids the full unit executable. Those
historical times are context, not a controlled A/B against this box.
