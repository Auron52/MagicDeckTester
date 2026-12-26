# Native Cantrips work differences: bounded diagnosis plan

This review preserves two unexplained work differences. It does **not** qualify the still-running full cohort or establish that the storage change is lossless. All proposed experiments below are **UNRUN**. ROOT owns their source, admission, runtime and publication.

At the immutable 08:39:14 UTC audit, 657 of the fixed 1,700 games had complete streamed records. Two Cantrips records differed in units; the other 655 had matching turn, digest and units. These are partial results:

| Original job | Physical seed / global index | Win turn | Digest, unchanged | Old units | New units | Difference |
|---|---|---|---|---:|---:|---:|
| cantrips_regression_d5_s2002 | 2064 / 62 | 5 | a0fb42010d7cb396 | 3,428,219 | 3,428,221 | +2 |
| cantrips_regression_d5_s2002 | 2204 / 202 | 5 | 21b0ff21c389db4f | 4,202,337 | 4,202,343 | +6 |

The source-bound facts, hashes, original job, explicit replay manifests and decision gates are in [evidence-plan.json](evidence-plan.json). The audit is a historical snapshot, not a new claim that PID 381368 remains live at delivery. ROOT's completion waiter 2706 owns that run.

## What the source establishes

The compared PRIVATE revisions are `f90f999973138d7532144ec44679cd2a12b04dc0` (source `4dd8bf680fc7fc145c44fbc91a11b02444cf7944`) and `f5183f74983a81e2ff32055c3d01a58f51d043fe` (source `b4549e20006f32cae7b3761d8cab79f10a596aa9`). Only `src/ai/TurnSolver.cpp` changed in production source.

At current line 130157, an empty-stack Pass borrows the popped preparation node instead of constructing a copied child. Its actual step returns Complete immediately (`UpkeepPriority.h:363`); constructors, the real step, key construction, read witnesses, ConsumeAt, census, dominance and endpoint handling remain. Pass is visited last, and the borrowed endpoint cannot become a pending mutable child. The native test-epoch seam is uncalled by production; its addition cannot directly advance a native game's epoch. The borrow counter itself has no budget charge.

That makes storage reuse a reasonable optimization candidate, but does not explain +2/+6. Const key and endpoint reads can warm incidental `Card::m_def` caches in the live node instead of a discarded child. Library copying also compacts its drawn prefix, whereas borrowing retains its existing storage. No causal path from either difference to these units has been established. Native cache history, global pool residency, accounting/read-guard behavior and binary/compiler sensitivity remain competing hypotheses. None is a finding of “cache noise.”

The old/new cost manifests compare equal. Their explicit environments compare equal after replacing the stage path. All staged runtime library files, Cantrips deck/profile, cards data and heuristic defaults compare byte-for-byte equal. The executables differ, as expected for different source builds. Both launches log actual 32 workers, affinity 32, 8,192 MB memory budget, 6 GiB RSS cap, TT 349,525 entries/table, FSL pool 819 MB, FSL cap 2,000,000 and plan cache 512 MB. The original job omits depth, resolving to d5 through the normal default plus budget CLI path; preserve that omission and its profile behavior.

## What the earlier evidence proves

The v4 functional qualification passed all ten checks, including the 2,834-assertion constructed storage fixture at normal observer depth and fresh normal decision epochs. It compares AA, AB, BB and reverse BA, plans, scripts, complete replayed endpoints, work and read witnesses across 24 configurations. It does not include these two native games or reproduce native pooled worker history.

The negative A/A diagnostic independently reproduced direct-fixture history leakage: the old copy arm could differ from its repeat because `ClearPerGameCaches` did not clear preparation memo state and direct enumeration did not advance the epoch. The fixture was corrected with a test-only fresh epoch. Native production roots already have their own epoch driver. Reusing that explanation for +2/+6 would require new evidence. The separate pre-existing observer preparation-cache completeness concern remains outside this optimization; observer mode also changes cache semantics and must not establish normal native accounting equivalence.

The qualified old two-game diagnostic is a useful apparatus precedent. It reproduced exactly:

| Physical seed / global index | Turn | Digest | Units |
|---|---:|---|---:|
| 2469 / 467 | 5 | 7482f85254aec2f4 | 231,910,796 |
| 2378 / 376 | 7 | 99aaa956beb37d62 | 4,766,693 |

Its two actual workers retained affinity 32 and the same derived cache caps as the old 32-worker cost run. Its copied executable and complete pinned library closure were verified using the staged loader with `--inhibit-cache --library-path`; normal engine, host, outer and timer exits were captured. Bounded perf sampling changed timing, so that run is not cost evidence. Reproducing these two earlier identities does not establish thread/history invariance for every game.

The preparer in `docs/design/cantrips-current-cost-diagnostic-20261223/` selects the maximum and lower-median old work records. It will **not** select seeds 2064 and 2204 unchanged. Create a separate explicit-target recipe and immutable stages; preserve the qualified recipe and completed stages.

## Smallest discriminating sequence after cost completion

1. Let the fixed 1,700-game run complete normally. Qualify its actual exits and strict output, then compare every physical identity against the old complete result. Freeze the complete mismatch list, including any later WT, digest or unit differences. Pin both runtime closures before source/default integration. Do not subtract these units or normalize the lists.

2. Run fresh-process old A0, new B0, old A1 and new B1 using the two exact target records in each process. Batch the two games with two actual workers, keeping affinity 32, stack 64 MiB, the original 1111 flags, profile, 20 ms budget, depth omission, max turn 8, single opponent, life 20, memory settings and unset cache overrides. The JSON contains the complete manifests and explicit loader argv. Preserve physical seeds 2064/2204 **and** global indices 62/202; do not add the global index to the already physical seed. Use fresh admission, verified completion/status waiters and normal completion, with no sampler.

   The distinct diagnostic job names follow the qualified two-game apparatus. They preserve physical RNG and global game identity, but a job change reconstructs the worker's AI/GameEngine. They therefore test fresh-process replay and A/A stability, not the original same-job worker history. Save that limitation with the result. If preserving the original name is necessary for a discriminating follow-up, use a separately qualified single-original-job replay or native harness rather than claiming renamed jobs reproduce engine reuse.

3. Interpret A/A before attributing A/B. Stable old-original and stable new+2/+6 localizes the problem to the source/binary change under the replay context, but still does not identify its mechanism. An arm differing from itself requires a determinism/context investigation. Equal low-worker arms differing from native32 require history/thread controls. Any WT or digest difference escalates to gameplay and finite-budget admission analysis.

4. Only as needed, compare fresh targets with meaningful preceding native games and reversed order, first at one actual worker and then two. Keep the original job identity for same-job engine reuse. A contiguous original-job prefix is expressible by today's manifest; replaying selected noncontiguous predecessors under the same job needs a separately reviewed native harness. Record actual worker-slot item acquisition if original-history reconstruction is needed: completion order does not reveal assignment. Without such a trace, an exact original per-worker history has not been reproduced. Do not launch an entire expensive prefix before this distinction makes it necessary.

5. After uninstrumented reproduction, use matched existing diagnostics to find the first divergent turn, decision and charge: `MTG_TIER1_STATS` reports actual/replayed per-kind work; bounded `MTG_TURN_CENSUS` and `MTG_PRICED_TRACE_UNITS=a:b` can narrow its location. Verify traced versus untraced WT/digest/units in each arm. Census enables extra diagnostic counters, so its harmlessness must be checked rather than assumed. Keep cache guards and caps unchanged; distinguish actual computation, replay charging, priced work and the game's unit meter.

6. Only if these controls cannot separate storage from binary/history effects, add a diagnostic native-driver seam in a new source stage. The existing test setter is not a CLI or environment switch. A single diagnostic binary could select original copying or borrowing on the actual worker and compare AA/AB/BB/reverse BA through native decisions. Keep production epoch driving and normal observer depth; capture full states, ordered plans, work and read witnesses at the first divergence. This requires a separate official build and qualification. No seam, cache fix, prune or production edit is implemented by this review.

Actual-worker clamping matters throughout: one game cannot use 32 batch workers, and two items clamp to at most two even with `--threads 32`. Conversely, `MemBudget::Workers()` uses CPU affinity, not actual batch workers. Restricting affinity to two CPUs changes the derived caps and invalidates a claim of unchanged cache settings. A real 32-worker test needs at least 32 meaningful native items and fresh full-lane admission; filler games are not an acceptable substitute. The current full cohort supplies one 32-worker context, not repeated determinism evidence.

All deltas remain recorded until a source-supported explanation is established. Matching WT and digest do not prove complete state or work equivalence, and this review makes no unmeasured saving claim. Current frozen NoTrade OFF/life guard ON, queued user-approved guarded ON, 1v1 OFF and `control-mode` remain ROOT-owned and unchanged here.
