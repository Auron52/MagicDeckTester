# Orchard hint isolation candidate — 2026-12-15

## Final checkpoint — 11:09 UTC

Candidate implementation, native build/focused tests, exact controls, Windows CI,
raw audits and requested read-only feasibility review are complete. No Orchard
activation was achieved: each consumer remains ready0/68601. No speed, held-out
quality, adoption, shared landing, or new observer implementation is claimed.

Frozen candidate sourcef36cebff8f78a8f0074a6a963f817ec204e8e532,
test35e3cffe8f8f8f3647428c3ed2f5a19a6fac635b, scripts6d493934546fa23fb797f7ca455aa5498e07c348.
Native R2 NORMAL0,35cases/2263assertions PASS,8fresh physical controls exact vs
both b50 and bd4,79pins+3images independently verified. Actual Windows49508915255
SUCCESS11:06:58 exacthead381842e3c9177147529f1e390ba41c7abba2931f: Release PASS,
fullctestunit1/1 PASS236.41sec, viewerline and reference-safety PASS. Logs/metadata
are SHA-pinned in logs/Orchard_hint_isolation/windows-ci-49508915255/terminal.json.
Windows reference-suite F Python/bash fixture section was skipped on that OS;
separate local all214 reference scanner completed NORMAL0/no warnings10:03:00.

CI completion156 drained; original watcher610802/start77803293 and child610811/
start77803297 both exited. No local build/engine is running. Final evidence push
baf0f642c verified clean and equal to origin. Codex goal COMPLETE11:10:17;
ownership205 and two-hour228 then explicitly terminated with both tool results
confirming Script terminated. No repository implementation, validation, process,
timer or goal work remains pending in this scope. Parent /root retains broader
work and all future activation/landing decisions.

Next parent decision is the bounded source-closure audit in
orchard-dvs-private-observer-feasibility-20261215-codex.md: prove safety of ALL
invoked PlainPlan/ApplyPlanDirect paths, including runtime rejection before
observer writes; then choose a small owned transport, a separately reviewed
complete observer-result capsule, or stop this activation route if proof/cost is
not bounded. No further counter compiler or continuation-only parking experiment.
The old Hinata2300 +12games/+13turns adoption block remains in force.

Owner Codex `/root/orchard_r4_counter_verdict`, sole writer in this checkout.
Parent `/root` is the acknowledged same-type backup, has repository/tool access,
and owns broader Triple/Coin work. No recursive backup. Historical stage entries
below retain their then-current process/timer state; the final checkpoint above
is authoritative. No verified wakeup after host/session closure was promised.

Objective: implement narrowly hint-only per-trial/per-consumer proof isolation
and meaningful populated/nested/sibling/state/work-charge tests; deliver a
compiled/tested candidate for parent review. No adoption, shared landing,
large held-out run or quality claim. The Hinata quality failure remains blocking.

New persistent checkout `.claude/worktrees/orchard-hint-isolation-codex`, branch
`wip/orchard-hint-isolation-codex`, from diagnostic verdict `2e237c27f`.
Frozen diagnostic checkout `.claude/worktrees/orchard-recover-claude` and its
src/test/helpers/logs remain untouched; original HS6 branch stays3012d276d.

Initial setup: sparse checkout completed normally (`git checkout`, PID580564,
tool72976 drained0).
Exact setup: `git worktree add --no-checkout -b wip/orchard-hint-isolation-codex
.claude/worktrees/orchard-hint-isolation-codex 2e237c27f`, then
`git sparse-checkout init --cone`, `git sparse-checkout set src test scripts docs
cmake tools .claude/skills .agents/skills decks/Hinata 'decks/Stuffy Doll'`,
`git checkout`. Host free space after setup started 7,595,638,784 bytes (>4GiB).

No build/engine launched. Initial host MemAvailable9.50GB cannot cover measured
4.5GB TS compiler plus8GiB host reserve. Before compilation require measured
small-lane admission, one compiler, own cap sufficient for TS, host8GiB,
SwapFree10GiB and host disk4GiB. Coordinate with parent if memory is insufficient.
Official `./build.sh` only; compiler output/binaries on BUILD volume. No PGO.

## Candidate authored — 08:31 UTC

TurnSolver now has separate HintIsolatedContext/HintIsolatedApply wrappers,
defined after IdHintScope. HintTrialScope detaches only g_idh_map, leaving caller
payload/nodes intact, and swaps out idhgame::t_prev. It restores ownership after
nested destructors, independently for each Context and whole Apply trial.
Both completed-list consumers use the wrappers. ForeignContext/Context/Apply
and public direct negative seam retain strict unsupported-context rejection.
No whole ThreadState swap and no work/budget restoration. No new flags.

Tests authored in existing test_rfx_pipeline TU (already included in the current
mtg-regression-test target): populated same-key/different-field maps and node
addresses; nested owning and borrowing scopes, previous-map fallback, private
state reset across repeated trials; A/B/A accepted/static/runtimeBP/lethal/
Spirit-lethal proofs with sentinel receipts and actual apply/payment/priced
charges; 14 unsupported contexts combined with populated hints; both actual
consumers fold repeated lists with hints while retaining all physical outcomes.

Static diff whitespace check PASS. No compile/runtime result yet. Host
MemAvailable fell to8.54GB, below compiler-plus8GiB reserve; parent notified for
serial resource coordination. Prepared next official command is one-compiler
`./build.sh release -- --target mtg mtg-analyze mtg-regression-test` in an
admitted guarded small lane. No CMake/test matrix changes. R4's unchanged
consumer counters report installed restored caller frames on a decline, so
future hint-map counts are not an exclusive cause after this repair.

Candidate commit11f312ea66bf320b128dfd74b7e75be3387c0836 froze
srca560ac27dcd81ce98cb7c325afb5c0f9868b1dbd,
test35e3cffe8f8f8f3647428c3ed2f5a19a6fac635b, scripts6d4939 unchanged.
Parent requested direct isolated-result attribution before compiling. Four
additional counters under existing census flags now record each consumer's
actual optional context result: route_hint_context_ready/declined and
same_hint_context_ready/declined. Calls partition into gate-declined + these
ready/declined counts. Declined includes strict foreign or observed-context
refusal; it does not assert which. The first47 names remain unchanged, total51;
the immutable old47-counter control helper must not be reused for this source.
Live restored caller-frame census cannot measure remaining blockers or admitted
fraction. No inference that hint isolation alone fixes performance.

Next: freeze/commit candidate, obtain measured resource admission, compile and
run focused Orchard tests under a separate completion waiter. Preserve every
failed attempt, repair any defect, then freeze a new source if needed. Parent
reviews candidate/evidence before any adoption or wider quality/cost work.

## Parent review and dereference audit — 08:34 UTC

Parent reviewed ac12c4861 (srcb50ce33/test35e3cffe) and authorized pushing only
the new private candidate branch to existing Windows CI. Local build remains
UNLAUNCHED: Coin BIG still needs memory, no root build admission yet. Prepared
new immutable `orchard-hint-isolation-build-guard-20261215-codex.py` passes Python
syntax compilation without execution. It requires1 admitted small-lane slot,
14GiB initial available,6GiB own cap,8GiB host reserve,10GiB swap free and4GiB
host disk; uses official one-compiler Release target mtg/mtg-analyze/
mtg-regression-test, snapshots images only on normal completion, preserves
failure without retry. ROOT/BUILD scratch and PRIMARY result paths are in helper.

Static dereference audit: rg finds exactly one production IdHintFind call,
in FullSearchRec around line137006. Its idh_on predicate explicitly requires
g_idh_map!=nullptr; the call is immediately under idh_on. All four production
IdHintRecord calls require idh_rec=idh_on. Child proof scopes return/restore the
caller pointer before those later recording sites execute. The second
IdHintFind occurrence is this test seam's sibling block, inside an owning
IdHintScope, with hints forced ON only in the fixture. The two test recordings
likewise sit inside the real owning/borrowed scope. Decision-root owners remain
FullSearchLine and SolveWithLookahead; if a nested apply reaches search without
an owner, the explicit nonnull guard declines hint access. No unguarded newly
null IdHintFind path was found. PlainPlan/metadata guards contain no hint read.

Uncompiled static review is not runtime proof. Unsupported apply/BP/rollout
guards may still decline every real frame. Only fresh51-counter physical
controls can establish actual readiness; no performance/admitted-fraction claim.

## Actual private push and Windows CI — 08:36 UTC

Private branch only pushed3e10d9783fb7573c5352a4931c8e24ce8dd04f0c;
sourceb50ce33/test35e3cffe unchanged. Actual Windows run49498801787 was created
08:35:08 and verified in_progress with that exact head. WatcherPID587904 /
start77455735, unified exec28767 runs `gh run watch 49498801787 --interval 60
--exit-status`; completioncell61 verified running. Log is BUILD
scratch/codex-orchard-hint-isolation/windows-ci-49498801787/watch.log; HOST
logs/Orchard_hint_isolation/windows-ci-49498801787/watcher.json records ownership.
No CI pass claim. Recurring25-minute cell26 remains active, parent backup
notified and active. No local engine/build; await actual compiler headroom and
parent admission while continuing source/test review. On red CI pivot to its
precise compiler/test failure, preserve that immutable run, fix and rerun.

## Prepared next native checks — 2026-12-15

Parent requested preparing actual51-counter validation while local admission
is unavailable. New `orchard-hint-isolation-validation-20261215-codex.py` is
UNLAUNCHED. Python syntax check PASS. Its separate units phase requires normal
frozen build receipt/images, runs current mtg-regression-test filtered Orchard,
and requires actual positive test count plus normal success. Controls require
that unit receipt and unchanged native images. Each phase has separate immutable
output, one small-lane worker,4GiB own/8GiB host reserve/10GiB swap/4GiB disk
guards, source/test/script and file pins, actual owner session records, no retry.

Controls pool all four existing solo/2HG Hinata/Stuffy jobs into one manifest per
diagnostic arm, OFF then ON (8 new physical games). ON requires exactly51 unique
source-ordered counters, OFF zero; all per-game wins/digests/units must match
between candidate arms and stdout's physical counts/work must agree. Each
consumer's calls partition into gate-declined plus actual isolated ready/declined.
The four old bd4 R4-off baseline physical files are reused, all original20pins
and corresponding new checkout deck/apparatus bytes checked. Baseline/candidate
changes are reported, never treated as a quality/adoption result. No rerun of
old games, wall comparison, disabled hints, or relaxed unsupported guard.

Exact future commands, ONLY after root resource admission:
```
bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- python3 docs/design/orchard-hint-isolation-build-guard-20261215-codex.py --launch
bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 docs/design/orchard-hint-isolation-validation-20261215-codex.py units --launch
bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 docs/design/orchard-hint-isolation-validation-20261215-codex.py controls --launch
```
Every actual launch still requires PID/starttime registration and a completion
waiter; these prepared commands are not a running process or a result.

## Actual ownership check — 08:50:01 UTC

Recurring25-minute timer26 fired and was serviced; owner active, parent backup
confirmed active08:44, watcherPID587904/start77455735 exact and live, completion61
live. CI49498801787 still Release compiling, not a pass/failure or stalled-run
claim. Next recurring ownership check remains armed. Local build/units/controls
remain unlaunched. Latest host MemAvailable6,425,231,360; host disk4,482,166,784
bytes (~4.17GiB), only187MB above4GiB reserve. Parent immediately notified;
no own engine/build output caused the host growth, no cleanup/removal attempted.
Source/test remainb50/35e3; latest prepared-helper commit87ba468b1 is local,
remote CI still exact3e10d9783 (identical source/test).

## Prepared-control fingerprint hardening — 08:59 UTC

The UNLAUNCHED controls helper now cross-checks each physical .wins turn against
stdout avg and recomputes stdout's FNV case digest from the physical play digest,
using the source BatchPartial/GoldFishRunner convention. All12 preserved R4
physical results independently pass those checks; Python syntax and diff checks
PASS. No C++/test/source trees changed, no engine/build invoked, and no new
simulation result claimed. CI watcher/completion and recurring timer remain
active; parent /root remains sole backup and local build admission authority.

## Native build-r1 RUNNING — 08:59:45 UTC

Root explicitly admitted exactly the prepared one-compiler small-lane build after
both Coin jobs stopped on host-disk guard and root preserved inactive historical
logs onto BUILD. Actual admission MemAvailable20,572,770,304; SwapFree24,530,370,560;
HOSTfree7,483,535,360 bytes. Command is the first prepared command above, official
./build.sh release -- --target mtg mtg-analyze mtg-regression-test, no PGO.
Driver599508/start77595857, child599556/start77596050; unified exec72603,
completion waiter96 verified live. Receipt primarylogs/Orchard_hint_isolation/
build-r1-20261215/receipt.json; raw output BUILDscratch/codex-orchard-hint-isolation/
build-r1-20261215/build.log. Frozen commit541a23a49/sourceb50/test35e3/scripts6d49.
Guard own6GiB/host8GiB/swap10GiB/disk4GiB runs every0.5sec, records observations,
only kills its captured session on failure; no automatic retry. Parent /root
backup informed of exact processes. ACTIVE goal/timer26 and separate CIwaiter61
remain live. No native unit/engine/control authorized until normal build is
reviewed and root coordinates next stage. A running build is not completion.

## Ownership/progress check — 09:14:49 UTC

Owner still active; parent /root backup confirmed by08:59 explicit build admission.
Timer26 and completion waiters96(native)/61(CI) verified live. Exact native driver
599508/start77595857, child599556/start77596050 and CIwatcher587904/start77455735
all live. Native build32/52, changed TurnSolver and main/analyzer objects compiled,
no errors; peak4,459,585,536bytes, latest hostavailable18,764,619,776. CI still
Release compiling at exact3e10. No local unit/engine/control launched; remain
ACTIVE through completed build review, further admission and actual verification.

## Native build-r1 NORMAL0 — 09:16:58 UTC

All52 Ninja steps completed, including changed test_rfx_pipeline.cpp and allthree
links. Completion waiter96 drained terminal0. Driver599508 and child599556 both
exited. Independently rehashed all6receipt pins,3frozen images and three source
subtrees; PASS. Peak session committed4,459,585,536bytes; no guard fired. Receipt
stage COMPLETE_RELEASE_BUILD_REQUIRES_TESTS. mtgSHA5d9455eecea06fe5e69aae84181465829f53e4bfc91bd7cc60c23356cef5b0c1;
unitSHA805627b2aad7011083a905fb73ad94c5a6da914c02042eb6307c447f6fd5f93a.
Root received normal receipt evidence and request for focused-unit admission.
No native test/control engine yet launched; no adoption/quality claim.

At09:17:26 replaced prior status timer26 at this stage boundary with fresh
25-minute recurring timer111, verified live (next due09:42:26); old26 retired.
Goal remains ACTIVE, CI completion61 remains live, root backup confirmed active
09:15. The active-turn timer does not guarantee host wake after conversation
closure; parent explicitly retains backup ownership coverage.

## Focused native units NORMAL0 — 09:19:22 UTC

Root reviewed native build+validation helper and admitted exact units command
above, no controls. Actual admission09:19:15 MemAvailable19,635,056,640;
SwapFree24,530,583,552; HOSTfree6,966,951,936bytes. Frozen executable ran
--test-case=*Orchard*:35/35cases and2263/2263assertions PASS,0failed,323skipped.
Includes populated hint maps, nested owning destructor, sibling/A-B-A, accepted,
static/runtime rejection, lethal/Spirit lethal, unsupported guard and positive
actual-charge tests. Child605733/start77713401, driver605674, exec25818;
completion115 armed immediately and drained normal0. Driver own starttime was
not measured before this short process exited; child identity is recorded in
receipt. Both processes verified exited. All11receipt pins+3image hashes rechecked
PASS; recordedpeak51,941,376bytes, no guard. Receipt primarylogs/Orchard_hint_isolation/
units-r1-20261215/receipt.json and raw focused/out.txt+err.txt preserved. Stderr
includes subtype-registry Creature warning, no unit failure. Parent informed,
controls still UNLAUNCHED pending normal-unit review/resource coordination.
CI49498801787 remains pending. Goal/timer111 ACTIVE; parent /root active backup.

## Short51-counter controls RUNNING — 09:21:36 UTC

Root independently reviewed35focused cases/2263assertions and all11pins+3images,
then admitted exact prepared controls command above, one slot/own4GiB/host8GiB.
Actual admission MemAvailable19,785,076,736; SwapFree24,530,583,552;
HOSTfree6,731,337,728bytes. Driver606789/start77726810, OFFchild606861/start77727343,
exec12662, completion waiter122 armed and verified live immediately. Phase runs
exactly4newOFF then4newON games, allfour old R4physical baseline outputs reused,
no old engine rerun. Raw BUILDscratch/codex-orchard-hint-isolation/controls-r1-20261215;
HOSTreceipt primarylogs/Orchard_hint_isolation/controls-r1-20261215/receipt.json.
Parent /root backup informed exact ownership; timer111 and goal ACTIVE. Source
b50/test35e3/scripts6d49 and allfrozen images unchanged. Results require normal
terminal and independent raw51counter/wins/units review; no quality/wall/adoption
claim follows from controls alone.

## Controls NORMAL0 and scope continuation — 09:23:24 UTC

Completion122 drained0. ONchild607241/start77735008, OFFchild606861 and driver606789
all exited. Independent raw audit55pins+3images,2footers,51ON/0OFF counters, exact
partition,8physical stdout avg/FNVcase-digest/units and all .wins/.units vs both
candidatearms+4frozen baseline outputs PASS. Actual-wrapper ready0/68601 per
consumer; context_foreign137202 with searchframes0, apply21474/BP21474/rollout91646
(overlapping), other28922. No real list admitted and no optimization/quality gain
claimed. See orchard-hint-isolation-validation-verdict-20261215-codex.md for
full concise evidence/limits. Root explicitly extended scope to read-only exact
ownership/depth/foreign_other investigation and concrete next cause/design before
another source freeze/build. CI49498801787 still pending sourceb50 proof; keep
its result distinct from any later source. Timer111/goal ACTIVE; root backup
confirmed09:23. No new source/build/engine launched after completed controls.

## R2 actual-other attribution authored, NOT COMPILED — 09:32 UTC

Root authorized only eight additive actual-foreign_other counters (total59), no
observer lifetime/guard repair yet. Patch and distinct prepared r2build/validation
guards complete, source tree f36cebff8f78a8f0074a6a963f817ec204e8e532, test35e3/scripts6d49
unchanged. Original r1helpers and all prior build/unit/control receipt pins remain
byte-exact; original51 names/order preserved; source reconstruction PASS showing
no other C++ change. Python syntax/diff checks PASS, no runtime result. Full
verified owner/depth cause/design and precise overlap limitations are recorded in
orchard-foreign-other-attribution-r2-20261215-codex.md. Await root review of diff,
pins and separate stage admission before next build. No new source pushed yet;
CI49498801787 still b50 proof, waiter61 live. Goal/timer111 ACTIVE, root backup
confirmed by its latest explicit R2 authorization. No new engine/build after completed51countercontrols.

## R2 build RUNNING; b50 Windows CI PASS — 09:35 UTC

Root reviewed7377full39line C++ delta, pins and guards; authorized push and exactly
one guarded r2build after fresh admission. Actual head381842e3c/sourcef36/test35e3/
scripts6d49 pushed. Admission09:33:19 MemAvailable20,500,656,128;
SwapFree24,471,330,816; HOSTfree6,726,246,400bytes. Build-r2 started09:33:31,
driver610511/start77798456, child610539/start77798629, exec42132,
completion153 armed/verified live. Receipt logs/Orchard_hint_isolation/
build-r2-20261215/receipt.json; raw BUILDscratch/codex-orchard-hint-isolation/
build-r2-20261215/build.log. No r2unit/control engine admitted before normalbuild
review. R1images/helpers/evidence remain unchanged.

Actual prior WindowsCI49498801787 completedSUCCESS09:30:31 at exact3e10d9783
(sourceb50/test35e3): Release PASS; fullctestunit1/1 PASS127.98sec; viewerlinebuild
and reference-safety steps PASS. Full log+terminal metadata stored onBUILDscratch/
codex-orchard-hint-isolation/windows-ci-49498801787; HOSTterminal.json contains
SHApins. Completion61 drained normally. Expected fake-remote failure messages
inside reference-safety's negative test culminate in reference backup check:PASS.
This proves the b50candidate, not laterf36counters or quality/adoption.

Actual new CI49508915255 created09:33:21 exacthead381842e3c/sourcef36, IN_PROGRESS.
Watcher610802/start77803293 and ghchild610811/start77803297 live, exec16175,
completion156 armed/verified, ghinterval60. HOSTwatcher.json in windows-ci-49508915255;
raw watchlog onBUILDscratch/codex-orchard-hint-isolation/windows-ci-49508915255.
Timer111/goal ACTIVE; parent backup informed all exact processes and distinctions.

## R2 native build NORMAL0 — 09:37:48 UTC

Completion153 drained0, driver610511/child610539 exited. Receipt sourcef36/
test35e3/scripts6d49, exact recordedcommit381842e3c. Independent6pins+3images+
subtree hashes rechecked PASS, raw final8/8 and official donefooter. Ninja's
initial9-step estimate became8 after generation; no build failure. Peak session
4,459,712,512bytes, no guard. Frozen mtgSHA
bfdcb1c48d27bc45de4aefbbf9429a95a64bb020991fc832abb6355a4afd4515;
unitSHA11ede79844c47010dbec1f00b2b1be43b2a46a6ef609c223d379f555be889e16.
Root informed and normalbuild review/R2focused-unit admission requested. No R2
unit/engine/control launched. CI49508915255 exact381 still pending, completion156
live; timer111/goal ACTIVE, parent /root backup acknowledged.

## R2 units NORMAL0; controls RUNNING — 09:40 UTC

Root independently reviewed r2normalbuild/pins/images and admitted focusedunits,
then controls contingent on independent normal35cases/2263assertions, hashes and
freshresources; no additional permission round needed. Units admission09:39:25
MemAvailable18,209,767,424 / Swap24,471,334,912 / HOSTfree6,551,683,072bytes.
Units completed09:39:31 normal0,35/35cases,2263/2263assertions,0failed,323skipped;
all11pins+3images rehashed, both recordedprocesses exited. Driver612556/start
77834079, child612629/start77834470, exec19655, completion166 drained0.

Fresh controls admission09:39:46 Mem17,806,462,976 / Swap24,471,334,912 /
HOSTfree6,551,212,032bytes. Controls started09:39:54, driver612890/start77836640,
OFFchild612949/start77837167, exec30564, completion169 armed/verified live. Exact
prepared r2command, one slot/own4GiB/host8GiB,4freshOFF+4freshON, no oldbaseline
reruns; expected59counter names/union bounds/partitions and physical output
crosschecks against b50+bd4. Parent informed exact processes; no actual59cause
claimed before normalterminal/raw audit. R1source/image/helpers/logs unchanged;
sourcef36/test35e3/scripts6d49 frozen. CI49508915255/waiter156 and timer111/goal
remain ACTIVE, parent /root backup explicitly active.

## R2 controls NORMAL0 / recurring ownership check — 09:42:32 UTC

Completion169 drained0; ONchild613108/start77840450, OFFchild612949 and driver612890
all exited. Actual59cause and full raw audit recorded in attribution-r2design.
Independent79pins+3images,2footers,59ON/0OFF, all8physical stdout/wins/units and
original51values exact vs b50+bd4. Other28922 = contpending28922; eachdirtyflag27722,
collect0, union28922, unattributed0. Both actual-ready0/68601. Parent informed;
explicitly no further low-yield continuation-only activation compiler. Only
read-only DVS-privatecopy/complete-output feasibility review now authorized.

Timer111 actually fired09:42:26 and was serviced09:42:32: owner active, goalACTIVE,
CIwatcher610802/start77803293+child610811/start77803297 live, completion156 verified,
next recurring due10:07:26. Parent /root backup explicitly active in latest
review instructions. No local engine/build remains active. CI49508915255 exact381
still Releasecompiling; priorb50CI is separately preserved SUCCESS. No quality,
activation or speed/adoption claim from counters.

## Read-only private-DVS feasibility — 09:52 UTC

Completed59verdict/bounds preserved and pushed dc5b2fd6ef3fb3060e254c4e08688f311dc72fc0.
Root explicitly declined another continuation-only compiler and authorized only
read-only private-DVS/complete-observer-outcome feasibility. New tracked review
orchard-dvs-private-observer-feasibility-20261215-codex.md inventories populated
membership reads, destructor writes, pointer lifetimes, private-continuation
semantics, required outcome transport and symbolic full-copy cost. Four payload
copies alone are insufficient: strict Context still rejects their nonnull
pointers, current Apply hides scalar output in Receipts unwind, and DvsDirty can
write separate line-cache provenance maps. No direct named Apply->FullSearchLine/
FSLineWin/SolveWithLookahead call found; transitive callback escape safety remains
unproven, not a demonstrated corruption. Recommendation is no next activation
implementation/build without a closed small-surface proof and cost argument.

Only own docs changed. Sourcef36/test35e3/scripts6d49 still exact; git diff check
PASS. No compiler/engine launched. CI49508915255 remains exact381/sourcef36,
Release compiling09:50; watcher610802/start77803293 and child610811/start77803297
verified live09:52. Completion156, timer111(next10:07:26) and goal remain ACTIVE;
parent /root explicitly active backup. Next: actual CI terminal/full-step review,
then preserve result and report experiment candidate without adoption claim.

Reference close-check launched09:56:52 (read-only allworktrees):
`python3 scripts/check_references_safe.py`, PID617325/start77938763,
exec22384/completion196 armed and verified. Raw output on BUILD
scratch/codex-orchard-hint-isolation/reference-safety-close-20261215.log.
No reference writes, moves, deletes, or viewer action. Await actual terminal;
parent backup informed exact process. CIcompletion156 and timer111 remain live.

Reference check completed NORMAL0 at10:03:00, completion196 drained:214checkouts/
worktrees, final OK every untracked/modified reference on origin or autosave,
no warnings. Log SHA25623f9144f2da8339127e4966d3c24aef55bfd7345a7d9eceb4c212ea1fce369cf.
No reference edits. Windows49508915255 still Release compiling at10:03; its head
381842e3c/sourcef36 remains exact. Only CI remains pending for this scoped task.

Ownership checkpoint10:07:56 serviced: owner ACTIVE, parent /root and its standby
both actually running; CIwatcher610802/start77803293 and gh610811/start77803297
live. Old timer111 was still yielded but produced no second-fire output when
polled around its expected10:07:26 boundary; do not count an unseen fire as
evidence. Retired111 explicitly and armed/verified replacement recurring25minute
cell205 at10:08:22 (next due10:33:22), control key
orchard_hint_isolation_owner_timer_r3. Its immediate armed notification records
owner/backup/UTC/interval, and each25minute notification requires an actual
ownership/progress check. Completion156 remains active; no duplicate CIwatcher.
Goal ACTIVE, only Windows terminal verification pending. Source/test/helpers
unchanged; parent backup informed of timer replacement and exact state.

User/root priority10:19: focus on unsticking current work; additional mulligan/
artifact work held. No further Orchard activation/counter build authorized.
Feasibility ledger now gives the exact highest-yield next source decision and
stop condition: close accepted PlainPlan->ApplyPlanDirect admitted callback
paths against DVS/continuation/memo writers, distinguish all rejection exits,
then decide read-only owned transport vs complete owned observer-result capsule
vs stop this activation route if surface/cost cannot be bounded. It explicitly
excludes the precombat deferred-tail SimulateCombat branch via existing
PlainPlan/MayDeferToPostCombat guard, but does not overclaim closure of virtual
provider/effect callbacks. Root acknowledged priority; CI49508915255 still active
at10:20, no implementation, compiler, engine or new counter experiment launched.

Recurring timer205 ACTUALLY FIRED10:33:22 and was serviced10:33:42. Owner/goal
ACTIVE; parent /root and continuity_backup actually running. Watcher610802/
start77803293 and child610811/start77803297 both reverified exact live processes.
CI49508915255 head381/sourcef36 still Release compiling, tests pending; no failure
or terminal result. Completion156 verified yielded. Next timer due10:58:22.
The timer's stored control object is visible in its own yielded cell but a
separate exec load returned undefined; do not rely on cross-cell store access
to retire it. Use explicit functions.wait(cell205,terminate=true) after actual
completion. The actual timed notification proves its current in-cell operation;
it still makes no promise to wake a closed conversation. Parent remains backup.

Timer205 second ACTUAL FIRE10:58:22, serviced10:58:35: root and standby running,
owner/goal ACTIVE; exact watcher610802/start77803293 and child610811/start77803297
live. CI49508915255 exact381/sourcef36 remains Release building (began09:34:42),
tests pending, no reported failure or terminal result. Completion156 live; next
status11:23:22. No new source/helper/compiler/engine/experiment. Only pending work
is actual CI result/log verification and final scoped ledger/goal closure.

Separate recurring2hour CI process-status timer cell228 armed/verified11:00:51,
before the first2hour boundary of the09:34:17 watcher. First due11:34:17, then
every120minutes; each fire requires actual CI/watcher/ownership/stage review.
This is separate from completion156 and25minute ownership205 (next11:23:22).
Retire228 explicitly at normal terminal/review completion with205. No engine,
compiler, source or helper change. Parent /root remains active backup.

Actual CI49508915255 Release build PASSED11:02:37 on exact381/sourcef36;
full unit step started11:02:37 and is still running. Viewer checks pending.
This is a build-stage pass, not yet whole CI success. Completion156, ownership205
and separate2hour228 remain active through actual terminal/log verification.

Actual whole CI SUCCESS11:06:58 reviewed11:07..11:09. Unit1/1 PASS236.41sec,
100%passed footer; viewerline PASS11:06:39, referencebackupPASS11:06:55.
Full logSHA984854a5989e8c70d077b0a3c41af8d9902fb47a65202bbbe3e8f2a2b75e9283;
raw terminal metadataSHAff6a94666b6155c63e44ecedf6f327b06a11db6a7f2ceebd43499873e7fa9b40.
Both on BUILDscratch/codex-orchard-hint-isolation/windows-ci-49508915255; HOST
summary includes exactsource/test/head and platform skip. Expected fake-remote
negative fixture errors culminate in reference backup check:PASS; no production
reference mutation. Completion156 drained0; both original watcher PIDs exited.
Goal remains active only through final documentation push/tool closure; parent
backup informed actual full result. All source/test/helpers remain frozen.
