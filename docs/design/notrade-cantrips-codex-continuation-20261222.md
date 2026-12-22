# No-trade handoff and Cantrips continuation

Updated 2026-12-22 06:44 UTC. Active owner: Codex `/root`.
Objective: pull; complete `notrade-bound-handoff-20261222-claude.md`; then
analyze Cantrips through full convergence. The original no-trade measurement is complete; repair assessment and Cantrips
implementation remain active. Continue the work, not just a summary.
Concrete root goal: `01a29b50-a2ee-7de3-a124-459cf5650049` (ACTIVE).

## Ownership and continuity

- Root owns primary no-trade validation, these task docs, and later Cantrips stages.
- Root ownership/progress checked at06:36UTC after timer611 fired06:35:52.
  Verified recurring25-minute UTC status timer exec611, next07:00:52UTC;
  separate two-hour UTC timer exec610,
  next07:20:21UTC. Both actually fired process checks at05:20UTC. Timer507 missed its05:05 notification and was replaced by565 (timer only). Timers
  use JS Date.now/setTimeout without external clock-tool dependencies; UTC
  verified against shell date. Active-turn only, no host-failure guarantee.
- Same-type standby `/root/continuity_backup` has verified tools and ACK; its
  timer18 fired; replacement30-minute timer22 verified live, next~07:01UTC.
  Monitor only while root is active. Standby goal:
  `01a29b5d-1098-7881-a47b-415593a98d62`.
- No timer or standby is verified to survive a closed turn or host failure.
  Keep this turn active; do not promise autonomous overnight continuation.
- Cantrips private Stage2/3 delivered; integrator and its standby/timers stood down.
  PRIMARY integrated source d66e6f8d8+7cbda1aae and evidence833987ae3+77982bcb3.
  Final private35cases/1571assertions,CLI5groups,Ring-worst1/46 PASS; all later
  workflow remains root-owned. Private branch pushed70b0fa3ab; no private job.
  Handoff: docs/design/cantrips-implementation-handoff-20261222.md.

## Urgent new Cantrips defect (06:07UTC)

prepcensus::kKinds=9 but UpkeepResponseChoice::Kind RingResolve9/SpellResolve10;
unconditional increments overflow per-kind arrays even when MTG_PREP_CENSUS=0.
End-kind writes can pass the Counts object. This invalidates pre-repair Cantrips
admission evidence; it was found by root reading the new census. Root probe
PID1322747/session70300 completed0, measured12.91s Release elapsed (not previous
rough minute estimate). Its per-kind totals are corrupted, not interpretable.
Logs OUTC/prep-census-7006.{stdout,stderr}. No more old-source Cantrips probes.

Performance agent committed SEPARATE private cardinality/names repair19b41c4bc
and constructed-life test490639d26. Initial unsafe label build1323280 completed0;
no tests or games used that binary. Safe baseline build99883/waiter68 completed0
at06:41: counter+life2cases/247assertions PASS, full focused37cases/1,818assertions
PASS. Preserved OUTC/perf-audit/repaired-only/{mtg,mtg-cantrips-test,source-receipt.json};
sourcec008b1b0a25fc622d722c2a2b202e2c7bb400096, CLI SHA41674e92d5441a327e7fd835712c615d27adca002d61563ee71cce69f2d52504.
Separate label commit5c2d13749 now compiling: source04c98c8eaa66ae59b84557e5c693c63862bf7ccb,
PID1343123/session97485/waiter97, timer81/two-hour41 live. Next full equivalence/
focused tests, preserve combined binaries, same seed7006/gi5 pair without JSON.
Root builds remain protected/frozen; fullunits382/481 at06:43.
A nonblocking USER question is pending whether to stop and
restart PGO after repair; absent explicit cancellation leave it running. The
full unit build remains active, and will require repaired-source rebuild/rerun.
Root backup monitors root/perf; bounded read-only /root/cantrips_life_audit
finished39fd928de+333566f6e, closed its goal/timer, and verified references safe.
Its sourced verdict is docs/design/cantrips-life-resource-audit-20261222.md.
Wall of Blossoms ETB can draw an otherwise inaccessible Probe after the painful
payment, making life3vs2 a meaningful cast resource; actual engine outcome test
490639d26 PASSED with counter repair. See results/life-audit follow-up for hashes.
Existing default PAINLESS_AURA_PIP already prevents this exact
painful Brushland+WildGrowth payment in ordinary payer; do not overclaim a normal
full-game failure. First bill spends life, so one newly tapped source suffices
PayRefineAfter's caller trigger. Existing deck_life_inert/read_total omit Phyrexian
life payment and cannot alone certify inertness. Study's8decks have no owned-stack enablers: static StampDeckTraits audit
of main+sideboard PASS, receipt OUT3/owned-stack-scope.json (cards db SHA
c69f2336f5b88adfeed63314e6258cd4489331781bfc478258394a5463f80336).
Names absent from DB are listed as engine-ignored, NOT coverage-certified.
No candidate rule-enabler can enter from these decks; new choice kinds are not
reachable there. Thus the independent frozen-engine life study may proceed if
PGO completes; Cantrips evidence still requires repaired source.

## Machine and preservation

This host has 32 available CPUs, 23 GiB RAM and 24 GiB swap. One heavy process
uses PRIMARY/build/heavy.lock. Small lane: `bash scripts/box_lane.sh`, at most
2 slots per job, total4 slots, with measured memory admission. Build ONLY through
`./build.sh`; long runs use PGO+LTO. Source is on a nearly-full slow host drive;
compile output stays on the ext4 PRIMARY/build volume. Integrator build symlink:
PRIMARY/build/worktrees/cantrips-impl-20261222. No viewer from any agent worktree
or build directory: PRIMARY only. Preserve every reference and the paused Donate
K17 worktree. Early reference scan found250 trees all remotely protected; final
`python3 scripts/check_references_safe.py` remains required before ending.

## Pull and git state

Primary branch: `wip/notrade-cantrips-20261222`; combined source a7bb2d71;
last pushed checkpoint333566f6e (push26659 completed0). Performance audit doc
has an unstaged two-line update owned by the performance agent; preserve it.
Initial `git pull --rebase` fetched shared `origin/phase-1-2-deck-analyzer`
da5dd90a0, then hit an old doc conflict. Quit rebase, restore only that conflicted
doc from fetched HEAD, and start this WIP. Original branch
`primary/viewer-landed-20261214` remains at14d7b5bfc with66 local commits intact.
Never replay those unrelated commits. Shared landing requires push_queue and a
linear rebase; own WIP pushes are allowed. Preexisting untracked build.lock and
run4.pid are preserved. User's 60-card `decks/Cantrips/Cantrips.cod` is tracked
in903205bd0 and unchanged apart from git's line-ending normalization.

PRIMARY combined source is committed/clean: HEAD:src
`a7bb2d71d8e3bc656f051d3d6f5a8d51eeb078d1`, Cantrips source7cbda1aae.
Life-policy code9e53dc447 adds independent default-ON life guard with full-state
DIAG life-only classification and memo isolation; energy/positive-source guards
remain. Helper5cbd07433 adds balanced3arm study. Original strict reports revalidated
identical before runtime inputs changed. Earlier frozen runs remain preserved.
Modern Auras GT attribution/promotion c55b28fd3 remains valid historical evidence.

Root private life-policy build COMPLETErc0 (PID1309996/session85758/waiter631).
Private sourcea419d31e0 pushed; focused global-boundON7cases/343assertions PASS.
Full global-boundON987cases/3,404,959assertions PASS (session99346/waiter665).
The known Brushland payment is classified correctly: relaxed DIAG eligible1,
life_only1/other0. Memo switching and energy/converter tests pass both life modes.
Logs OUT2/life-policy-{build,focused,full-units}.log. Regression binary SHA256:
ec7a497f00e1b6645d387bdc2ca4da3423648822de034fda069962ed99ae8482.
No private source/build mutation is pending.

Combined PRIMARY Release unit build ACTIVE PID1313155/session6715/verified
waiter658. Exact command: `ulimit -s 65536; bash scripts/box_lane.sh --slots 2
--cap-gb 4 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test
mtg-cantrips-test mtg-regression-test`. Log/pid in
build/scratch/notrade-life-study-20261222/combined-units-build.{log,pid}.
Includes full shared-core units because Cantrips touches shared priority/upkeep/
combat. One small-lane2-job build, alongside heavy PGO2-job compile, for RAM.
Do not mutate PRIMARY source while either compiles.

Current heavy ACTIVE PID1312120/session68113/verified completion waiter646:
combined named-deck PGO ./build.sh pgo with the8affected decks plus
Cantrips (9 total), PGO_THREADS=32/PGO_COMPILE_JOBS=2/MTG_RSS_CAP_GB=17 under
build/heavy.lock. PRIVATE2job build may coexist; available18GiB at05:34.
Log build/scratch/notrade-life-study-20261222/combined-pgo-build.log; PID file
combined-pgo-build.pid in that directory. Freeze PRIMARYsrc/runtime inputs through fresh3arm study. After PGO preserve
receipt. Study manifest PREPARED:1024jobs18944games, SHA256
24dea64d99e633d27104367725f76b5303d4103d4b42a6d08b36ab5a2f958342.
Preparedcommit5669ffbf1, sourcea7bb2d71. Command used helper --out build/scratch/notrade-life-study-20261222
--seed-shift400000 --life-study (actual flags have spaces), stage/run/report
1024jobs18944games:5120physicalseeds3arms plus3584DIAGgames. Classify every
changed outcome and DIAGother before shipping recommendation. No default ruling.
Then complete Cantrips verification plan, no expensive mulligan/value generation
in analyze-deck. Performance must be understood before committing the expensive
fixed analyzer recipe. At06:28 training still has32/32 workers busy and recently
completed Cantrips games took2412–2559s, 5.2–6.9million units, T5–6.
All pre-repair Cantrips receipts are historical/exploratory because of UB.
The root's measured no-log Release seed7006/gi5/d5b20 replay took12.91s elapsed,
10.10s user CPU under contention, T5; the earlier roughly-one-minute polling
estimate was wrong and must not be used. Logs OUTC/prep-census-7006.*.

Stage5 performance audit90516fde0 documents a3s DWARF sample and source findings:
MainPreparationPlans41.20% inclusive, TopDispositionCandidates16.97%,
CollectUpkeepResponses15.12%, new/delete20.13% self (overlapping inclusives).
Forced singleton menus do enter lookahead, and upkeep prefixes replay from root;
neither isolated cost is measured. Whole-game trials retain configured depth:
m_in_rollout is NOT permission to use in-window greedy defaults. Audit agent
/root/cantrips_perf_audit is now authorized to implement only lossless label-free
TopDisposition enumeration in a NEW private worktree, with exact sequence/label
proofs and small-lane2/cap4/jobs2 build. No PRIMARY source mutation, no singleton
collapse, no big run. Agent has its goal/timer and root backup monitoring.

Provider tool8ccfad93c now uses engine_bin and actually audits decks without a
profile using default keep. Prior broad old-binary audit is invalid evidence.
After freshPGO run python3 scripts/provider_audit.py decks/Cantrips --check
BEFORE measurement. No Cantrips cost/win/admission/profile result yet.
Full PRIMARY unit build progress277/481 at06:28; source remains frozen.
This old-source build cannot certify repaired Cantrips: after final repairs,
rebuild and rerun full/focused units once with the final shared headers.

## No-trade: original measurement complete; resource repair ACTIVE

Latest USER: life preservation is not a goldfish objective; assess real drawbacks,
construct a consequence, and pursue a sensible repair before discarding savings.

Latest USER ruling, verbatim:
> For life the difference doesn't matter because it isn't something we are optimizing for, at least in goldfishing. However, it may matter more in 1v1 and be worth considering in that light. All that said, we need to really get a good idea of the drawbacks, since there are some savings from this. So far greater than a lot of other tradeoffs as the win turns haven't changed. But, if we can construct examples where it fails and can't come up with a sensible way to address the problem we can put it aside.

The first repaired variant retains both life/energy guards conservatively; this
is a measurement baseline, not a USER ruling that life must be optimized in
goldfishing. If that cost is material, separate mode-specific life protection
from the demonstrated energy/converter consequences before a shipping decision.

The new two-arm energy consequence test PASS1case/24assertions: after identical
`{1}{G}` payments and the next untap, only OFF can pay `{U}` through the actual
shared payer. Original-condition executable preserved under OUT as
`mtg-regression-test.original-bound`, hash/evidence in results. Root added
resource-cost guard (retain full refinement if original payment spent life or
energy). Release mtg+regression target built via./build.sh, session25529 completed
rc0. Guarded-ON focused4cases/65assertions and full985cases/3,404,780assertions
PASS; unit session29045 completedrc0. Next quick Release development census, then
Quick128-game Release development census DONErc0:67,633 guarded eligible,
zero improvements among them;95,950 resource vetoes;41.34% eligible calls retained.
No timing claim. OUT2=`build/scratch/notrade-resource-guard-20261222` contains
quick manifest, SHA pins, stdout/stderr and report. Session24915/waiter363 done.

Intermediate whole-suite PGO+LTO build COMPLETE, session14018 reaped by waiter464.
Training394jobs/10,361games complete; both LTO executables installed with source014c.
Preserved OUT2/intermediate-pgo/{mtg,SRC_TREE,TRAINED_ON,train.manifest.json,
train.log,train.err,receipt.json}; mtgSHA256
fc24da9d1ffb636e3aa808af211a29d9afc239d77f7dbdbcc956fa3a4d82b0b4.
Known converter defect means no full A/B of that intermediate is needed.

Final combined-guard PGO+LTO COMPLETErc0 at05:08UTC, former PID1295883,
session87221/waiter518 done. Two compile jobs for RAM safety; named-deck training
32workers,8jobs/384games completed04:56. Build recipe/log remains
OUT2/final-pgo-build.log. Source9d600; mtg SHA256
c3409e2b8bc6f21bea1808ae95e7accba9c54193293e4ba20ca249c8b1954fcf;
analyzer SHA256cff8fb11037abdb5d9271db2224ebfac226d78cb2ee95e150d8a7d0187fd097e.
Preserved OUT2/final-pgo/{SRC_TREE,TRAINED_ON,train.manifest.json,train.log,
train.err,build.log,receipt.json}. Named training avoids repeating unrelated
Coinflip's instrumented tail. Compare ON/OFF ratios within one frozen binary,
never absolute times across compiler profiles.

Final guarded census/A-B COMPLETErc0, PID1304145/session31616/waiter575 done.
672jobs/12,032games:1,792DIAG+5,120physicalpairs. Strict report PASS;
all pairs same outcomes/turns/digests, both means4.652734375. DIAG4,262,773
eligible/0better, resourceveto3,767,585,zeroNet0. Balancedwall/CPU≈0.995;
about0.5%saved, work0.009027%moreON. Full figures/evidence in results doc.
Frozen stage build/runs/notrade-resource-guard-20261222-codex; OUT2/report.json,
strict-report.stdout, balanced-wall.txt and source/runtimepins retained;
published logs/notrade-resource-guard-20261222-codex. PRIMARY freeze for this
measurement is released. Preserve original and repaired binaries/inputs.

CURRENT root stage: isolate life guard (USER goldfish objective), preserving
energy+positive-source guards. Add default-ON registered experimental life-guard
lever and diagnostic life-only vs other improvement classification; default
bound remainsOFF. Focused tests must cover both values, memo separation,
energy/converter protection. Integrator final15/16 proofs remain private;
after tested coherent commits can integrate before ONE combinedPGO, then
three-arm paired/census study. No costly profiles/Cantrips results yet. Update
exact process/build/manifest commands after launching. Root611/610+backup15live.

NEW executed residual failure: zero-net converter Astrolabe stays tapped ON
but is released OFF, enabling a second `{U}` payment that phase. No life/energy
spent. OFF/ON/DIAG proof PASS 1 case / 58 assertions, DIAG eligible=2/found=1.
Stronger fixture includes Wild Growth on Forest #1: one green surplus remains,
meeting PayRefineAfter's automatic two-taps-plus-surplus trigger. Logs
OUT2/zero-net-surplus-test.log; preserved OUT2/mtg-regression-test.zero-net-surplus. New proof is
root-owned test/unit/test_mana_oracle.cpp. Historical intermediate PGO was training at03:57; it is now complete/preserved.

Positivity repair is IMPLEMENTED AND TESTED in isolated private commit
`eabb428d45286a911d3085fee950f8be73efe36b`, source tree`9d600040cc823f16cd0f322371720ac708cbf470`.
Branch`wip/notrade-positive-guard-20261222`, worktree
PRIMARY/build/scratch/notrade-positive-guard-20261222. Root owns it; no viewer.
Build command:
`bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-regression-test`.
Build session65170/PID1277426/waiter443 completedrc0; incremental metadata
rebuild also completedrc0. Logs OUT2/positive-build.log and positive-metadata-build.log.
Focused globalON6cases/225assertions PASS; full globalON986cases/3,404,841assertions
PASS. Logs positive-focused-tests.log and positive-all-on-units.log. Regression
unit session26010 completedrc0. New source retains refinement for any source
class with max_net<=0 after the resource-cost veto; defaultOFF unchanged.
Converter OFF/ON/DIAG now all release Astrolabe and pay the subsequent blue cost.

Combined repair quick128-game development DIAG DONErc0, session80896/PID1281591:
67,633eligible,0better,95,950resource-veto,0zero-net-veto. All8 case digests,
outcomes and work exactly equal prior resource-only sample.41.34476% original
eligible calls retained; NOT runtime-saving measurement or exactness proof.
Evidence OUT2/positive.quick.{manifest,pins,report}.json and stdout/stderr.

Actual Selesnya witness DONErc0: seed96400024,gi23. Both repaired armsT5,
life26,work1347,per-game digestbef7c3acc8cc7659. Both entire turns/action/board
arrays EXACTLY match original frozen OFF. Original ON hadlife25/work1359.
Evidence OUT2/positive.witness.{manifest.json,stdout,stderr}, positive-witness-traces/.
Case aggregate digestd3a826693366b75c differs by digest type, not game sequence.
Private mtg SHA256:c3d1865a301b3907bf9f57816f263827cb9d4c217a721e5701866dce26551afa.
Regression SHA256:6a0a11df9be3dd19163cb0ae0c91489a044b7c7ed5d23a12785527185dae982b.

The tested private repair was cherry-picked into PRIMARY as6e80b767d; source
exactly equals tested9d600. Final PGO and strict measurement complete above. Old completion waiter464
still watches WindowsCIwatch74796; it also reaped finished intermediatePGO14018.
Timers611/610 and backup15 verified. Strict report/timing/publish are done; zero changed played lines to inspect.
Continue life-guard isolation above, then full Cantrips convergence.

Stage with vol_stage.VOLUME=PRIMARY/build/runs,
--name notrade-resource-guard-20261222-codex, --bin build/PGO/mtg,
envRSS17/DUMP_WINS1/ESC_SKIP_LOG1/PAY_REFINE_STATS1, --extra '--threads 32'.
Do not use automatic --publish: its child process loses the VOLUME override.
Publish via imported vol_stage.publish with explicit stage/root paths after the
strict report. Foreground heavy.lock + captured PID/session/waiter. Link OUT2/batch.stdout and
batch.stderr to batch.out/batch.err and STAGED.json to receipt; strict report
--outOUT2 and balanced ab_wall.py. Independent seeds96600001/96610001. Inspect
all changed outcomes/lines and residual DIAG found calls. Original stage preserved.

Cantrips implementation core commit2f644fe9f exists in private branch, NOT YET
ready to cherry-pick. Historical build11 focused32/32cases1,124/1,124assertions PASS,
including actual MM reservation, whole-combat Ring->freshM2, and repeated
all5 cantrip fresh SpellResolve receipts. CLIprotocol9 all5groups PASS, final
rerun pending. Parent review found broad ANY-instant non-owned admission would
expose numerical Mana branches; that rejected broad draft remains separate.
Integrator now gates new admission to owned-stack host, adds actual no-hook
searched ownership tests and nondefault tagged stack key folds (preserve old
keys when new fields unset), then exact-source rebuild/tests/commits.

Historical parent review at04:58UTC found the Triad-only GameEngine upkeep
default guard also affected new owned native rollouts; pending Portent loops
shared the gap. All3 were repaired and the exact native-trial tests pass in
build14 below. Ring fallback review adds one more source change, so await
build15 final signoff. Source freeze/no primary runtime changes still apply
through root no-trade strict report. Integrator CURRENT handoff owns build IDs.

Full proof, results and reproduction: `docs/design/notrade-bound-results-20261222-codex.md`.
Bound is DISPROVEN at equality: Brushland + Wild Growth can save life, and Aether
Hub + Wild Growth can save energy, with identical taps and total output. OFF and
DIAG tests pass; ON fails both. Third unit explains legacy Arbor Elf re-tapping
below the manual face ceiling. There is no exactness proof.

Frozen pooled PGO run:672 jobs/12,032 games,32 workers,17 GiB cap.
Census1,792 games; held-out5,120 physical pairs across8 eligible suite decks,
512 standard +128 2HG per deck. Strict input/manifest/output/work report PASS.
Both arms win5,099/5,120 and have the same21 nonwins byT8. Penalized mean is
4.639453125 both. Balanced chunk wall ratio0.966, CPU0.965, work reduction0.033%.
Actual Selesnya replay loses1 life ON despite matching action digest. Hinata's
only changed held-out digest still winsT8; OFF+DIAG eligible9,736/found0 proves
its line change came from priced verification work on the OFF trajectory.

USER replied that extra life is usually irrelevant in goldfishing, asked whether
there were slower turns/other issues, and about interactive1v1. Root answered:
all5,120 pairs match outcomes/turns (4,096 standard +1,024 2HG); one same-T8
Hinata line changes; energy-saving payments are also skipped in a direct test;
interactive opponents were not tested. A resource-sensitive eligibility guard
could preserve life/energy without discarding every shortcut, but would need
validation. No explicit default-ON ruling yet; default remains OFF. Continue
Cantrips independently.
Flags and DIAG instrumentation are pooled through appended heurarm slots.
Focused OFF4 cases/137 assertions PASS; DIAG2 cases/21 assertions PASS.
Full regression unit executable984 cases/3,404,753 assertions PASS.

ORIGINAL frozen PGO binary stage/bin/mtg SHA256:
`06ddfb31efe0fd5b467037e7288256c3d4eb58c17593cfae8d417e894aeaa428`.
Original PGO build completed; jemalloc verified. This describes the ORIGINAL
run, not the current PRIMARY binaries; use its frozen stage/bin/mtg. Current
PRIMARY PGO is rebuilding the combined guard as recorded above.
Scratch: `build/scratch/notrade-cantrips-20261222` (OUT below).
Frozen stage: `build/runs/notrade-bound-20261222-codex`.
Published evidence: `logs/notrade-bound-20261222-codex` (ignored but persistent).
Preserve OUT batch.stdout/stderr/STAGED.json symlinks to the frozen stage.

Current Cantrips private validation checkpoint05:14UTC: build14rc0,
33cases/1,394assertions and actualCLI5/5 PASS. Owned-only pre-draw admission,
all3 native upkeep default guards and positive-lookahead/no-hook native-trial
proofs now pass. A new root review found Ring loot's unpinned fallback chose
hand-order legal.front(); integrator confirmed d0 can reach it. Its sole-writer
fix uses provider discard ranking plus existing NONCLEANUP_SHED_WORST arm,
retains searched physical pins and full human legal menu. Build15 is active in
private small lane2/cap4/jobs2; final exact-source signoff/commits/audits still
owed. No primary integration before final guarded strict report.

## Combined validation and Modern Auras attribution: COMPLETE

Root combined command (session51711/waiter179 finishedrc1):
```
ulimit -s 65536
flock build/heavy.lock env -u MTG_PAY_REFINE_NOTRADE_BOUND -u MTG_PAY_REFINE_NOTRADE_BOUND_DIAG MTG_PGO=1 MTG_RSS_CAP_GB=17 THREADS=32 MTG_BUILD_JOBS=4 bash test/regression.sh --both
```
827 jobs/224,249 games; batch1735s, tier1809s. Smoke314/314 PASS. Regression
511 pass,2 stale Modern Auras failures. No searched slower/faster games; one
same-score searched line change. All side stages passed. Viewer1,132 refs:
470ok,661repaired,1beaten; zero play/board/enum/shuffle/mull/contract failures.
Both suboptimal references strictly beaten.

Failures were independently reproduced on untouched PULLED BASE da5dd90a0:
source tree `45e094244af6730e4e955fc6c0ce6a5bbe66b095`. Checkout (never viewer):
PRIMARY/build/scratch/notrade-pulled-base-20261222. Build session7841/waiter277
finishedrc0 via heavy.lock, MTG_BUILD_STAGED1, MTG_BUILD_JOBS4, ./build.sh release
-- --target mtg. Base binary SHA256:
`0c793215738f88e229cc9b56a949e122919a4d511a5691d8bb2b4514aca68bca`.
Base replay session35861/waiter308 finishedrc0 at32 workers. Current Release
replay51772/waiter282 also finishedrc0 (two small-lane workers during base build;
output/work comparison only). All1,060 per-game wins/digests match exactly across
pulled base, current Release and combined PGO; searched work is5,229,653 on all.
Runtime card database/defaults/deck/profile match by SHA256. Proof:
OUT/auras-compare/comparison.json, pins.json, manifest and all replay outputs.

- d0_s2002:5.6640 ->5.6030,47 faster,1 slower,29 same-score play changes.
  Reviewed gi737 (6->7): fetch/shuffle causes different draws fromT4; gi10 stays
  unwon with one extra late Rancor. Trace diffs saved under OUT/auras-compare.
- d5_s3003:4.7833 unchanged; onlygi54/seed3057 changes line. New T1 Scout
  versus old T2 Scout, earlier attack; both winT5. Trace reviewed and saved.

Filtered promotion COMPLETErc0, no rerun/hand edits:
`bash test/regression.sh --regression --deck=modernauras --accept`.
It promotes4 available Modern Auras logs (only2 actually differ), records job
costs and baseline snapshot. Full `check_gt_logs.py`:1,831 consistent,0 stale,
0 missing. Do not attribute these preexisting changes to no-trade instrumentation.
At that historical completion no engine/build/replay remained; the CURRENT
final guarded PGO owns the heavy lock as recorded above.

WindowsCI50946796382 SUCCESS, including full Release build, unit suite, viewer
line-build and reference safety (1h44m58s; sourcec07db5d1a, original frozenengine).
Watch session28769/waiter98 completed; OUT/ci-watch.log. This is not current
guard/Cantrips Windows evidence. Current guard source8853bc722 WindowsCI50965119967 is running; watcher launched
03:48UTC to OUT2/ci-watch.log, session74796, completion waiter464.
Detailed conditional face-family proof audit: notrade-bound-face-audit-20261222-codex.md.

## Cantrips: ACTIVE Stage2/3, next actions

All seven live per-card research drafts are tracked in `analysis-Cantrips.md`.
Integrator owns Opt, Portent, Manamorphose, Sleight, Talrand, Guttersnipe,
Fiery Inscription, Ring mechanics, dedicated neutral Cantrips provider and the
general owned-stack native host needed for their legal interactions. Build7 and
remaining M2/Manamorphose transport proofs described above; private handoff owns
exact process IDs/results. Root reviews only; await tested coherent commits,
then integrate serially after the final guarded strict census/A-B report. No expensive mulligan or
value profile generation. No cost/win numbers claimed for Cantrips yet.

Later-stage plan: `docs/design/cantrips-verification-plan-20261222-codex.md`.
After Stage2/3 review: baseline analyzer only, frozen PGO, same-run3x PINNED
Hinata cost gate, all three tiers including actual overnight and2HG, accepted
GT with the same filter, Stage5 mismatch/multidepth/outlier/tiebreak/heuristic/
discard-bucket/Codex-play (~20 agents)/actual human decision verification,
verify_deck green, Stage6 disclosures. Fix findings and iterate to convergence.
Do not declare Cantrips analyzed while any mandatory check is UNRUN.

Root read-only legendary review: `cantrips-legendary-review-20261222-codex.md`.
Integrator requested this review; all implementation fixes remain its writes.

Provider preflight05:34: broad provider_audit used old Release and reported
preexisting Landfall/Selesnya policy red flags; Cantrips has no profile yet and
was explicitly NOT AUDITED. Do not count this as Cantrips routing evidence.
After fresh combinedPGO, run direct no-profile routing receipt using the actual
new engine BEFORE baseline measurements; then rerun scoped provider_audit once
profile exists. Cantrips neutral class/certificate and OR signatures reviewed.
