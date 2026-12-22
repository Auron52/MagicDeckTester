# Cantrips whole-look scry prune — private proposal

Owner Codex `/root`; active overall goal01a29b50. ROOT25min timer431, overall
2h269, SAME-TYPE cleanup_continuity_backup (timer28) own continuity. No verified
continuation survives host/container death; keep owner turn active.

The USER explicitly requested significant Cantrips prunes reusing the discard
buckets and then clarified one threat and three total mana net of battlefield
and hand, with very few excess lands/threats in small Brainstorm hands. Their
full verbatim rulings are in analysis-Cantrips.md. The current private prototype
reuses that allocator for cleanup, Brainstorm, Sleight, Ponder, scry defaults and
scry order. Its scry prune currently keeps every distinct kept SET searchable;
for two distinct cards this still leaves four sets.

Proposed experiment: a provider-owned whole-look single-candidate hook for scry
and surveil, default false in the base provider. Cantrips opts in through the
existing experimental prune lever and owner-library gate. The mechanism returns
the provider's existing TopDispositionPick, whose Retain allocator sees the
whole looked set plus fixed hand. A per-card ScryVerdict cannot express a quota
across two offered threats or lands, so it cannot implement this joint rule.
No generic depth or breadth cap, no new engine greedy choice. Human/unpruned
and opponent-library paths retain their legal full menus.

This is UNADOPTED. Preserve the original strict-floor Ring missed-lethal failure
and the pending USER question; this experiment does not authorize a lethal
override. Original and repaired menus must be reproducible with original flags
OFF. Need actual candidate and resolution tests across small hands, held versus
deployed payoff, missing versus satisfied mana and open/spent drop, duplicate
cards, human/unpruned/opponent scope, and per-job restoration. Measure separately
from previous correctness fixes before a combined quality/cost verdict.

Next action: prepare a new private combined tree from the eleven clean exports
plus the committed cleanup/Portent followups. PRIMARY source remains frozen for
the no-trade strict report. Implement the hook privately, build through
./build.sh in the small lane after one current build releases its slots; pin
source/test/binary and retain negative, baseline and known-failure receipts.
This proposal is not a final profile, suite admission or Stage5 PASS.


Private combined implementation checkpoint14:35UTC: checkout
.claude/worktrees/cantrips-convergence-20261222-codex, branch
wip/cantrips-convergence-20261222-codex. Base725fc9550 combines original11exports
and cleanup/Portent48c9; sourcefd0afc9157e9a52f23fec0a65ca5fd8358c6bae8,
test7b09d9e88d5f238076344a1bc87a70c830c384bb. Triad fixture c77e079 test-only
followup also applied. ROOT sole owner; SAME-TYPE standby ACK received14:33.
New provider ScrySingleCandidate and per-job MTG_CANTRIPS_SCRY_PRUNE defaultOFF
implemented privately. It is additionally gated by existing cantrip-prune and
human/unpruned/opponent bypasses. Three meaningful cases check whole-look
quotas, actual owned Opt/Preordain count versus physical draw, and pool restoration/
neutral-provider/target scope. Tests not yet built or run. Known original
strict-floor Ring failure remains unchanged and unapproved.

Next: build mtg, mtg-analyze, mtg-cantrips-test and mtg-regression-test with
./build.sh release, MTG_BUILD_JOBS2, box_lane slots2/cap3; source stays frozen
while building. Capture exact commands/PID and verified completion+2h timer
before long work. No PRIMARY runtime changes; pre-prune scoring remains active.


Build launched14:36UTC, wrapper137885/session67017. Exact command:
`bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-analyze mtg-cantrips-test mtg-regression-test`.
Log/PID/rc: PRIMARY build/scratch/cantrips-analysis-20261222/convergence-scry/build.*.
Completion571 and separate recurring2h572 VERIFIED (due16:36UTC); root25min431
and overall2h269 remain active. Build admitted; output lives on ext4 volume via
official build.sh symlink. Source2258506bcf97ee1d17b92fb87f060b54f2aff398,
test58c3ff43b4c403ff01bb0f58f20067b5a968f097, behaviorc59653b39.
Source/test frozen throughout build. Fresh SAME-TYPE cantrips_scry_prune_review
is read-only except its separate report; root backup ACK exchanged. No test
results yet. ROOT sole implementation/run owner; PRIMARYsrc stilla7bb frozen.

After normal0: pin fresh bins and run new three-case scry tests, normal combined
Cantrips (expect only unchanged Ring4assert failure), flags0baseline, human and
unpruned surfaces, CSV/restoration, human4Triad and CLI8groups. Review findings
are dependent work, not signoff. Then use explicit scry0/1 paired manifest for
small development diagnosis; PGO and full held-out quality/cost remain required
before adoption. Final original policy defaults remain USER-owned.


Independent review b079682cc found two issues before any adoption. ROOT stopped
its initial development build at14:41:40UTC (about5.5min;143), preserving
convergence-scry/build.initial-stopped.json and build.log. This is not a build
result; study42337 and fixed1000-score88332 continued. No compiler remains from
that initial attempt. Observer571 settled143 and separate2h572 retired.

Scope repair73eda9a58 adds RAII ownership in both RingScry count and
ScryTopForPlayer actual resolution. The new real-caller regression compares all
physical library results for each ordinal under both controllers and nested
outer owner flags. Separate policy correction60ebe8c55 preserves the allocator's
second-payoff fallback in the NEW firm-scry arm only. It adds a postcombat
second-Gutter + held life-paid Probe regression with four mana already out:
full keep can win this turn; bottom cannot. The reviewer withdrew an invalid
FI-cast trigger sketch; FI is an enchantment and does not trigger Guttersnipe.
The corrected construction still needs execution, so no empirical claim yet.
Neither correction relaxes the three-mana floor or settles the pending USER
lethal exception. New source2a006367dbccf774989f446e46f6a41efa801c7f,
test35e2664ce27f2e489ce1a84c24a44c232b2cde25.

Next action: fresh v2 build (same four targets/lane2/cap3/jobs2), then execute
new5cases, full original flags0baseline, known-failure DEFAULT, CSV, human and
unpruned, Triad4 and CLI8; preserve exact tree/bin receipts. Reviewer completed
and released its report-only ownership; ROOT sole source/test/run owner.


Owner checkpoint15:10UTC: corrected build wrapper141475/session1968,
completion589/separate2h590 still active; source2a006367/test35e266 frozen.
Reviewer followup59eae6498 closes the two scoped findings statically with no new
defect. ROOT's verification wrapper145039/session12075 now waits for normal0
build, then runs PRIMARY OUTC/convergence-scry/verify.py in lane1/cap3. Its
completion623 and separate2h624 verified; logs/rc/PID verify-v2.*, receipt
verification-v2.json. First5newcases must execute before any quality claim;
full DEFAULT should still fail ONLY original Ring4assertions. All other listed
surfaces must pass. Fresh 3-arm development census preparation script exists
but has not run. Root25min ownership timer618 now writes OUTC/owner-lease.json;
overall2h591 and SAME-TYPE backup33 active. The saved17:04UTC host continuation
check has unverified local attachment, so root turn stays active and no
host/container-failure guarantee is claimed. PRIMARY source remains frozen for
three no-trade tail games. No profile/suite/default adoption.


V2 build negative15:17UTC: core and analyzer compiled/linked, but the new
Cantrips test TU failed doctest's logical-OR decomposition at1978. Two CHECK
expressions now parenthesized in test-onlyc04ffb92b; source2a006367 unchanged,
testc5c203d8357ef5391b0332cd62d305b12b28f46f. V2 build normal1 and dependent
verification125 (not started) preserved;589/623 settled,590/624 retired. No
runtime result or pinned binary was emitted. V3 incremental four-target build
session58762 active through official build.sh/lane2/cap3, observer646 and
separate2h647 verified. A cwd mismatch in launch scratch setup was corrected
from PRIMARY; no duplicate build or source mutation. ROOT sole owner;
source/test remain frozen for build and fresh verification.


V3 executed checkpoint15:39UTC: official four-target build and qualified matrix
both completed normal0. Source2a006367/testc5c203d8, immutable CLI SHA256
867b6669d2a8c5afe5966e567dfd83ca6aba7c8205ca27623e8bc6ef845c4156.
New5cases/672 assertions and all bounded repair/human/unpruned/mana/CLI checks
PASS. Flags-off67/98286 PASS. DEFAULT66/67, FOUR unchanged original Ring
assertions fail: all_checks_passed=false, not adopted. Full receipt is PRIMARY
OUTC/convergence-scry/verification-v3.json. Three-arm single-seed development
census151249/session1971 now active in PRIMARY build/runs/cantrips-scry-dev-census-20261222-codex;
completion679 and separate recurring2h680 verified. No full quality/wall claim.
ROOT sole owner; source/test frozen through census. Same-type backup35 and
ownership618 remain verified. Finish census before further source changes.

## Completed development census and Windows results — 15:43UTC
## Completed development census and Windows results — 15:47UTC

Three-arm development census151249/session1971 completed normal0 and all runtime
pins/BATCHdone/three outcomes verified. Source2a006367/testc5c203; same Release,
seed7006/gi5/d5b20/maxT8, one worker. BaselineT5/319083units/dgebf292571e5a60d1;
prototypeT5/397522/dg9fcae128b500cfb5; plus firm scryT5/354354/same dg. Actual
prototype/scry turn records AND result are identical. Firm scry saves10.8593%
work versus prototype but still costs11.0539% more than baseline; no overall
saving claim. Aggregate census789629children/206345endpoints applies to all3arms,
not per-arm elimination. Stage comparison.json contains exact pins and receipt.
Completion679 settled and separate2h680 retired. Source freeze for census lifted;
ROOT remains sole source/test owner. No PGO quality/adoption/timing proof.

Windows51071600725 (first human repair2855/c8e2) SUCCESS15:39:03UTC, including
Release/full units/viewer line-build/reference safety. Windows51073806952
(first bucket prototype56731/784260) compiled successfully then unit FAILED:
5455cases/5454passed/1failed,3988774assertions/4fail, ONLY original Ring missed
lethal. Preserve negative; viewer steps skipped. JSON receipt and failed log are
OUTC/windows-proposal-repair-ci.receipt.json and
OUTPROTO/ci-watch-root.receipt.json + .failed.log. Completion456/495 settled;
separate2h457/488 retired. Later51083033934/51086039325 still ROOT-owned pending.

Next provider experiment under design review: default-OFF per-job whole reorder
choice for Ponder/own Portent, using the same joint bucket default to keep vs
shuffle. Existing ReorderSingleCandidate is absent from owned disposition host;
review must assess other providers before generic wiring changes. Fresh bounded
review owner cantrips_reorder_prune_review owns ONLY its new report in PRIMARY,
no source/build/run. ROOT backup acknowledges coverage; reviewer goal/timer
required. Current candidate/defaults remain unchanged until review/implementation.

## Reorder experiment implemented; fresh build next — 2026-12-22 15:53 UTC

ROOT remains sole source/test/run owner; overall goal ACTIVE. Bounded reviewer
cantrips_reorder_prune_review completed report-only work (104781 cumulative
usage), timer retired; ROOT owns followthrough. Review report saved in PRIMARY
and copied to combined private docs. New behavior commit84f4a4f3a83d62a2fee24e52f50a96899538b457,
sourcef733de28a1d8ed8225cc20b829b9ac9c267fc0bc,
test8c3935aa6a43a57b32e81bd7a4600a22251bca67. Source/test FROZEN for build/checks.
MTG_CANTRIPS_REORDER_PRUNE is a new default-OFF appended per-job lever; its
Cantrips-owned whole choice uses joint retention including second-payoff fallback.
Owned disposition host honors existing ReorderSingleCandidate before pair/scored
paths. Legacy gate moved into the first ordinary reorder's actual owner scope;
opponent Portent and Machinations stay full, no later look consumes the pin.
Human/unpruned bypass retained. Other providers' single levers remain OFF by
default; explicit Niv/Worldfire/Donate single-arm tests cover shared host wiring.
Five new tests cover restoration, flags/dependencies, complete physical menus
and draw timing under both controllers/targets/nested scopes, legacy vector/seq,
and unrelated disposition kinds/Machinations. They are WRITTEN, NOT YET EXECUTED.
Original Ring four assertions remain unchanged and open; no quality/adoption PASS.

Next official four-target Release build in private cwd through
bash scripts/box_lane.sh --slots2 --cap-gb3 -- env MTG_BUILD_JOBS=2 ./build.sh
release -- --target mtg mtg-analyze mtg-cantrips-test mtg-regression-test.
OUTR=build/scratch/cantrips-analysis-20261222/convergence-reorder will contain
build.log/build.pid/build.rc, immutable binaries and new verification receipt.
Fresh nproc32; RAM12GiB available/swap0; two compile jobs are bounded small-lane
memory exception alongside baseline32 workers and the explicitly allowed old
no-trade3-game tail. PIDs/completion waiter/separate2h timer follow immediately.
After normal0 run new5, old bounded matrix and unchanged expected Ring negative;
then a separate reordered development arm against pinned same-binary controls.
Do not claim performance or broader quality from unexecuted fixtures.


## Reorder build and queued verification owned — 2026-12-22 15:56 UTC

ROOT froze sourcef733de28/test8c3935aa at behavior84f4a4f3a. Official four-target
Release wrapper154459/session29925 active in private tree; OUTR/build.log/pid/rc.
Completion717 and separate recurring2h718 VERIFIED (next~17:54UTC). Full qualified
verification wrapper154810/session49972 waits captured154459 + build.rc0, then
runs OUTR/verify-reorder1.py through lane1/cap3. Completion721 and separate
recurring2h722 VERIFIED (next~17:55UTC). Expected5new reorder cases,72full cases,
16menu/repair cases per human/unpruned arm, all prior routing/CLI/mana/CSV checks.
Original Ring remains the only expected DEFAULT failure/four assertions, never
all_checks_passed=true. Failed aggregate build would skip verification125.
ROOT lease618 actually fired15:55:25; next16:20:25, overall2h591 next16:50.
Backup35 remains verified through15:56:37; ROOT sole owner, no duplicate work.
PRIMARY runtime remainsa7bb frozen for no-trade strict report. Earlier V3 receipts
and census are immutable; no fresh runtime claim until this new build/checks.


## Prepared next stages and static followup — 2026-12-22 16:05 UTC

Current build154459/verification154810 remain frozen at sourcef733de28/test8c3935aa;
no new fixture has executed yet. OUTR/stage_dev_census.py + dev-census.manifest.json
prepare FOUR same-Release seed7006 arms (baseline, prototype, firm scry, plus
single reorder), but are NOT launched and require qualified verification first.
OUTR/build_pgo_after_baseline.py is prepared, NOT launched: requires qualified
receipt/current clean tree then cantrips-next-big.lock and normal completed
baseline analyzer. Official build.sh pgo with compile jobs2, training=nproc,
normal named recipe48 per9decks (previous8 plus Cantrips to train new paths),
Cantrips experimental flagsON. This is compiler training only, not a reduction
of analyzer/admission/quality recipes. A later source/test change must update
these frozen pins/qualified receipt before use. No competing full-core pool.

A further STATIC issue needs a targeted negative before final PGO: legacy
single/pair gates still trust providers to honor MTG_UNPRUNED. Niv's existing
ReorderSingleCandidate and ReorderKeepShuffleOnly read their flags without that
guard, unlike the new Cantrips reader. Owned host already guards both; the
legacy host should also bypass both narrowing gates under MTG_UNPRUNED.
No executed failure or broader quality claim yet. Do NOT mutate frozen build.
Scratch-only OUTR/followup-tests.cpp contains3proposed next fixtures: actual
blind Portent owner/target context, actual retained-second-Gutter + Probe kill,
and legacy Niv single/pair UNPRUNED negative. After current build/matrix (and
useful development census), append/commit these test-only, build fresh Cantrips
target, record the expected legacy negative against unchanged source, then fix
the two legacy guards in a distinct source commit and rebuild/verify. Preserve
all previous receipts. No unilateral floor exception; original Ring stays open.
The scratch file is NOT compiled or part of test8c3935aa. Root remains sole
source/test/run owner; bounded reviewer finished, backup38 next16:21:52 verified.
Baseline now official700/1000; no-trade last3 still CPU-active after4h of those
games. ROOT ownership618 next16:20:25, overall591 next16:50; no closed-host promise.


## Four-arm reorder development measurement complete — 2026-12-22 16:39 UTC

Census160218/session31063 normal0; completion777 settled, separate2h778 retired.
Stage build/runs/cantrips-reorder-dev-census-20261222-codex/comparison.json:
all4outcomes/runtimepins/BATCHdone verified, seed7006/gi5/d5b20, one worker,
same Release804202f3b9 (sourcef733/test8c). AllT5; baseline319083units/dgebf292571e5a60d1,
prototype397522/scry354354/reorder324355, latter3dg9fcae128b500cfb5 and actual
turns+result EXACTLY equal. All3old control rows reproduced exactly. New reorder
saves8.4658% versus scry,18.4058% versus first bucket prototype, but STILL costs
1.6522% MORE work than original baseline. No overall-saving/adoption claim.
Aggregate all4census children1053161/endpoints266787, SpellResolve313689/236670;
not per-arm elimination attribution. Realcleanup0/rollout243. No timing proof
(Release+otherlongprocesses). Original strict-floor Ring negative remains open.

Frozen build/matrix/census are finished. ROOT next installs4scratch fixtures
(3reorderfollowups +1Brainstorm/Opt response-safety), test-onlycommits/builds,
executes unpruned legacy-Niv negative against unchanged sourcef733, THEN fixes
the2legacy reorder guards separately and rebuilds/reverifies all76cases.
No broad response prune. Root sole source owner; no new big run; baseline scorer
now in890s, no-trade last3 remain CPU-active. Goal remains ACTIVE.

