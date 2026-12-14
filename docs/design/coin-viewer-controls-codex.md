# Coin Flip viewer controls — Codex continuity

Root owns this isolated tree/branch wip/coin-viewer-controls-codex, based on
PRIMARY98e2a9559 (source5eb6e0a498031e23933cf5bd0bdaad4ce2204a90).
Objective: fix user's Fiery Gambit128win menu, raise manual Efreet default beyond128,
and choose Tavern Scoundrel sacrifice on the actual battlefield. Part of root's
existing ACTIVE Triple/Orchard/Coin readiness goal, not artifact adoption.

Stage: implementation authored, focused DOM check passed; official engine build next. Read CLAUDE and authoritative mtg-rules/mtg-ai.
Oracle data: Fiery Gambit tiers at1/2/3wins; Tavern {1},{T}, sacrifice ANOTHER
permanent; Efreet any finite prequeued zero-cost stack. Preserve exact physical
victim IDs, no opponent/source sacrifice; no artificial infinite activation.
Chosen manual range1..512 with numeric control default512. Gambit1..3 plus
remaining luck needed by live Chance Encounter, per user correction: "possibly
there might be a situation with Fiery gambit where we might consider enough to
increase Chance Encounter to the maximum. I will grant that possibility as well." Automated
provider ranges stay unchanged. Tavern existing CheckLine sub kind=sacrifice,num
already records victim, frontend currently renders generic modal. Reuse existing
variantTargetPick physical-board path. Check cancel/back/duplicate named permanents.

Next: implement, official build.sh Release mtg/test target as appropriate, focused
protocol/client verification plus reference replay of saved Coin games. Then queue
one ready viewer-fix batch for shared landing, fast-forward PRIMARY/rebuild or pin
matching tested engine, protect refs and restart only when safe. Viewer MUST remain
PRIMARY; current PID14086,0.0.0.0:8081, immutable engine50b6b55a80eca31c717542dff747f9b267f5a73a1d5b4192523175e27d0d18f1.
No live code or binary changed yet. All3newCoinrefs committed/pushed PRIMARY
8c46b6c09/e7dcb7800/98e2a9559, persistent backup/autosave on.

Root timer4019788/toolobservercell3 active, actual12:13:28fire checked12:14:16.
Shared same-type backup continuity_backup acknowledged newtree coverage; timer
4095203/observer24160/cell2 live, next12:38:57 and13:07. Root remains sole owner,
backup only takes over if inactive. Closed-host wakeup guarantee unavailable.
Other agents: H/S3 owns orchard-recover-claude (allocator probes, no quality retry
until reviewed); CG owns cg-orchard-claude. Do not edit their paths or cancel jobs.
Root also owns triple-triad-codex and triple-orchard-integrated-codex; combined
5223unitsPASS at source1160 recorded there. Merfolk attribution open/preserved.

Implementation: manual Gambit tiers plus remaining luck threshold; Efreet manual
range512/automated128; numeric count prompt defaults maximum and rejects missing
counts; positive-ID sacrifice variant dimensions reuse existing physical-board
picker, other sacrifice shapes retain their existing UI. DOM coverage includes
512default, invalid gap, old128selectability, two same-named lands, exclude source,
cancel and exact second-land commit. Three engine scenario fixtures assert3tier/
4Chance/512Efreet variants. No binary/liveviewerchange yet. Build via2slot lane
MTG_PGO=0 MTG_BUILD_JOBS=2 MTG_BUILD_STAGED=1 ./build.sh release -- --target mtg.

Build checkpoint12:22UTC: commit a2841f702 pushed, frozen src5da7a2155c86906981bf2cbac76710cd2a714d5f/test9f02cb7f25c9dc64cc41102f53883a2b92a135ef. Detached lane2/cap4
launcher38423/driver38437 executing scratch coin-viewer-controls-20261214/validate.py.
Actual completionwaiter38660 cell87/session75114 READY; source/test/tools freeze
asserted before/after build. Build only mtg, then3scenarios+DOM+strict3Coinreference
replay, immutablemtg SHA saved. Do not restart PRIMARY until fullresult and
reviewable queue landing. Queue status only: staleBuybackP4 head; not joined.
Root ownership fire12:13:28 checked and receipt persisted12:20:39; backup informed.

12:31 checkpoint: official Release engine build PASS, immutable engine
1c4f15b575f36e3c440a48eef1a8990c5e87a48132a2809119017c03af9ea953.
First scenario stopped at setup: Grizzly Bears is absent from this card database.
Failed receipt preserved at scratch coin-viewer-controls-20261214/validation.json;
no engine assertion was reached. Fixtures now use supported Elvish Mystic as the
sole opponent creature. Source unchanged. New test-only attempt required before
landing; cell87 completed. Feature Windows/Linux CI49284696763 is running,
watch session62061/observercell113 uses the required60second polling.

12:33 attempt2: Gambit tiers3 and Chance1/2/3/10 PASS. Efreet fixture used
unsupported line token `activate=` (ignored as empty line); corrected to documented
`act=`. Bounded diagnostic on the unchanged immutable engine now PASSes all512
variants including stack1 and stack512. Failed attempt2 logs remain preserved.
New clean validation attempt includes the broader viewer client suite as well as
focused DOM, all3scenarios and strict3reference replay before queue join.

12:36 live checkpoint: attempt3 launcher42524 / driver42538, waiter42702
cell136/session58017 acknowledged READY. Official build and all3 engine scenarios
PASS at unchanged source5da7/test7b8452004d4e9c44e4141b7f5fadae3c616382f4.
Exact Gambit milestone labels1/2/3/10 and all Efreet512..1 verified. Broader
viewer-client suite is running, then strict Coin reference replay. New fourth
reference s4gi3 committed/pushed immediately in PRIMARY3f45599f5 and copied by
cherry-pick26515bfec here, before strict replay starts; original remains intact.
Queue not joined yet; stale BuybackP4 head remains. Prepared but NOT launched
scratch landing.py performs global safety, actual scope, default Release build,
full smoke under common BIG lock, GT consistency and Coin replay under queue hold.
Only one ready viewer batch, no unvalidated broad Triple/Orchard code included.

12:44 ready checkpoint: attempt3 VERIFIED, all3scenarios, focused DOM and full
viewer client PASS; all4 full browser games reproduce undo histories. Strict
Coin replay: all6 repaired by intent with identical wins/turns, zero drift, board
divergence, enum gaps or contract failures;179 interactive steps/no fallbacks.
Exact count-label audit saved. New sixth reference originalPRIMARYf12f0ec42 is
committed/pushed. Rebased this own feature branch onto PRIMARYf12f0ec42 to keep
all original reference commits in ancestry; copied duplicates dropped naturally.
Source/test/tools bytes exactly unchanged vs validated dc0b025b7. No force update
of PRIMARY, no reference deletion/overwrite. Queue join is next.
Actual root ownership12:42:28 checked and recorded; daemon4019788 unchanged, new
observer49402/cell170/session68783 actually delivered READY/selftest12:43:01.
Old observercell3 ended. Next root13:11:29/separate14:00:29; shared backup actual
12:38:58 checked12:39:21, next13:03:57/separate13:07.

12:46 queue-head checkpoint: wait automatically reaped stale BuybackP4 lease;
our head began12:44:36. Fetched shared77806ca0c (new Buyback/provider and
search-default work) and cleanly rebased, so old pre-rebase binary is NOT the
deployment candidate. New frozen source dff04a5dbf89e83600e52da9a6e5b8bb8cc6c34a,
test f180376edf3ad7b8f48fd6a52df00d3704af57bb, tools a731c7cbc2f9464e00d9256e901aa2c312122cb0.
Lease keepalive50516 / validation driver50517 runs scratch landing.py; completion
waiter cell188 exists and will report READY_TO_LAND or FAILED_REQUEUE_BEFORE_DEBUG.
Required order: all-checkout reference safety, computed scope(full), default
Release mtg+mtg-analyze via two-slot lane, full smoke under common BIG lock, all
GT consistency, strict sixCoin replay and focused DOM. No full unit or PGO under
lease. On failure requeue before debugging. On success inspect results then land.
PRIMARY still old source/engine/server14086/8081; six original refs intact. New
shared server.js adds optional cantrip advice, so account for loaded server code
when deploying; preserve the user's unfinished game's old pinned engine.

12:59 expanded scope checkpoint: user added missing Chance Encounter counters
(seed8 example, recorded102 luck counters) and Thumb resolve-remaining preference.
Safely stopped ONLY our own lease process50516/50517 during read-only reference
scan, preserved landing/validation.json STOPPED_USER_SCOPE_EXPANDED12:48:32,
requeued then LEFT12:49:55 before debugging. No current queue lease or deployment.
New code serializes Luck in viewer JSON and logged board snapshots; gold luck badge.
New charged Chance scenario starts3 luck and must offer1/2/3/7. Seed8 replay check
observes last aligned main frame and requires102 luck on the wire plus same win.
RED on immutable1c4f15... at12:57 failed exactly missingcounter(expected102,
Chance Encounter num8); Python harness itself reached correct state normally.
Thumb UI offers keep wins / keep losses for remaining consecutive coin choices,
uses actual offered legal result indices, tracks same source+turn, resets on
unrelated decision/result/error/undo/newgame. Stop interrupts future choices.
Subsequent automated answers group with initiating click for Undo; no protocol
change and no change to random outcomes or forced flips. Focused DOM firstPASS
at12:54; added turn/unavailable-result/error checks next. Full rebuild/replay
required for latest source, then ONE ready batch queue. Old validated binary is
not deployment candidate. Live viewer remains unchanged PRIMARY14086/8081.
All NINE Coin references promptly committed+pushed in PRIMARY, latestf64c2d987,
originals intact; ninth copied here. Feature has new dirty source/HTML/tests until
this checkpoint commit. No user saved game altered.
Root goal remains ACTIVE. Timer4019788/observer49402/cell170 verified12:58;
next13:11:29, separate14:00:29. Shared backupcontinuity_backup acknowledged.
H/S3 rotated cleanly at~267K with430a3bac1/handoff15; interrupted before appointing
fresh same-type orchard_hinata_stuffy_4. Existing diagnostic processes untouched;
shared backup covers new owner. No closed-host wakeup guarantee available.

13:00 build checkpoint: code997fc209d pushed; frozen src
c9aec00fb0c0af967049a904d9ab6256edc08f6b, test0d3eef11ffbac83c515f868f3af1ec8789eb1d2a,
tools c7fb20c493447057984da950736d2aff9bc3ea1f. Attempt4 default officialRelease
mtg+mtg-analyze launcher62867/driver62881 via2slot/cap4 lane; heavyTUs staged1job,
remaining2. Actual completion observercell230 verifies launcher/status and reports
terminal VERIFED/FAILED; READY delivered. On build success:4scenario fixtures,
seed8counter102GREEN, focused and full client, strict all9Coinrefs; noqueueheld.
CI49291718720 pending; background60s watcher required. H/S4 handoff16d6401f9f3
pushed, ownverifiedtimer62438/62439 and standbycoverage; noBIGlaunch/queue.

13:10 latest source validation: default Release mtg+mtg-analyze PASS. Immutable
attempt4/mtg SHAa939463ee45ac9c74e3431cea1e74813b6a5192989a97bb03dd8c439d9ba0a33.
All4scenarios PASS; exact labels audited1/2/3,1/2/3/10,charged1/2/3/7,
Efreetall1..512. Seed8 GREEN exact102luckonwire and recordedwin reproduced.
Focused Thumb/Luck DOM PASS includingstop/undo/turn/source/role/unavailable/error.
Full viewer client suite running; strict10Coinreplay follows. Source/test/tools
unchanged. Userfinished10refs and explicitlyauthorizedovernight continuation,
evaluationvsrefs and eventualCoinmulligan; CMC Burn/Donategenerationfallbackwhen
otherworkrunsout. Readapplicablemulligan/analyze workflows. Baseline fallbackaudit
reports documentedadmission/correctness forboth, but freshPGO/freeze andsettings/
projection remain beforegeneration. No fallbackstage or source waiver.
PRIMARYAPI confirmslastSaveS10localok,pushedtrue,errors[],persistentbackup/no warning;
servercurrentlyhasnoenginechild, consistentwithfinishedsavedgame. Recheckagainbefore
restart afterlanding. Protected10refsoriginalsremainintact.

13:20 READY checkpoint: attempt4VERIFIED. Default officialRelease,4scenarios,
exactcountaudit,seed8GREEN102,focused/fullclient and strictall10Coinrefs PASS.
All10wins/turnsexactlyreproduced;0drift/boarddiverged/enumgap/contractfail,
438interactivesteps/0statelessfallbacks. Intentindexrepairsinformational, nofiles
rewritten. FullbrowserUndoPASS all4games(16/17/16/29rests); panelsclean.
Three existingprefix-specificSKIPs(passguard,pastcaporder,nosilentrevertB)remain
explicitlyreported, notclaimednewcoverage. Redreceiptpreservedluck-counter-red/
againstimmutable1c4f15; newa939463GREEN. Source/test/toolsunchanged.
Rootactual13:11firechecked, daemon4019788unchanged; newobservercell276 delivered
READY+ACTUAL13:11/PIDstate, old49402/cell170retired afterverification. Next13:40:29,
separate14:00:29. Sharedbackupacknowledged. All10originalsPRIMARYprotected.
JoinONEreadybatchnow; preparedlanding2.py(NOlaunchyet) usesnewdirectory, safety,
computedfullscope, defaultRelease,4scenarios, commonBIGfullsmoke,GTlogs,strictrefs,
focusedDOM+seed8counter. Do notholdleasefordebugging. NoPGO/fullunitunderlease.

13:22 queueHEAD: joined13:20:57, fetched/rebased (shared77806unchanged), all frozen
src/test/toolsidentical. hold79277 runs landing2.py; actualcompletionobservercell303
READY+REFERENCE_SAFETY_RUNNING delivered. Global209tree scan may take5–8min; nothung
while gitstatuschildrenadvance. No debugging underlease; requeuefirstonfailure.
Concurrentquick10game search-reference comparison launcher79943 via2slot/cap4lane,
refbench/run.py, actualobservercell305 READY+BENCH_RUNNING. Immutablea939/c9src,
all10refs/cards/deck/profileinputhashes frozen, sameforcedhands/physicalindices,
committedplaypolicy; own scratch summary only, no primary ref_bench.json mutation.
Release quickdevelopmentcomparison, no wallcostdeliverable orPGOadoptionclaim.
H/S4 normalallocatorcomparison4/4PASS13:20:31, equalturn/digest/units/wins, peak
3,585,628KiBjemalloc vs3,578,880libc. Similarpeak proves allocatorisn'tsolutionto
largeliveplans. ConditionalnextR4fourworker14GiBguardedresume followsrootBIGsmoke
release; notqueued/launched. Source/PGOfrozen andpostruninputcheckadded.

13:24 quickCoinreferencebenchmark NORMALcomplete13:22:58: sourcec9/a939engine,
all10forcedhandsmatch,0shortfalls,8equal/2faster(seeds1:5→3,4:7→4), mean4.4vs4.9.
Companiontrackedcoin-reference-benchmark-20261214-codex.{md,json} preserves all
inputhashes/command/physicalrows. Runtimebenchcacheuntouchedduringlandingfreeze.
Observer305deliveredcompletionanddrained; nocurrentbenchengine. Noartifactadoption.

13:27 continuity/ownership: readonlyfallbackauditgoalcompleted; sameCodexagent
artifact_fallback_readiness nowowns boundedMerfolkdiagnostic, exclusivelytemporary
triple-triad-codex/src/ai/TurnSolver.cpp andnewmerfolk-top-familydoc. Rootdoesnotedit
that treeuntilhandoff. ItmustfreshbuildNO_TOPcontrol+one-linegroupcounterfactual
becauseUpkeepPriority.hchangedafterold6fbcontrol; sourcebackup/restorefinally,
one smallslot, noBIG/adoption/fullquality. Sharedstandbyacknowledged. Thisusesfree
smallcapacityduringread-onlylanding scan, preservesviewerpriority.
H/S4conditionalR4approvalrecorded onlyafter landing2 passedcontains full_smoke;
actualprerequisiteobserver47/waiter83149 read-only, noqueue/launchbeforethatpass.
Rootreviewednormal4/4matchingproof andguarded4workerresume/postrunfreezeconditions.
Globalreference scan79316stilladvancesgitls-tree/gitstatuschildrenat13:26; nofailure.

## 2026-12-14 13:35 UTC — generation readiness and deployment preflight

The separate static Coin verifier reports all 19 cards covered, static viewer and
wiring, provider, suite membership and recorded Codex-play sweep PASS, but missing
overnight GT FAIL. Network/runtime checks were explicitly skipped; ten-reference
replay and reference benchmark are separately recorded. The new tracked
`coin-generation-readiness-20261214-codex.{md,json}` records the remaining gates and
latest user authorization. A later Coin overnight command is
`flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock bash test/regression.sh --overnight --deck=coinflip,coinflip2hg`
from a frozen committed checkout, allowing the driver to ensure matching PGO. It
must wait for current priority work, and its new results require inspection before
GT acceptance. No generation or timing scout is running.

The actual PRIMARY viewer is Node14086, cwd `/workspaces/MagicDeckTester`,
stdout `build/scratch/claude-triple-fold/rb/primary-viewer-8081-20261214.log`,
PORT8081, PLAY_HOST0.0.0.0, PLAY_AUTO_BENCH0 and persistent backup directory. No
engine child was present at the preflight. All ten PRIMARY reference bytes match
the candidate; pushed last-save seed10 is successful. Exact hashes, existing HEAD
and protected untracked paths are in
`build/scratch/coin-viewer-controls-20261214/deploy/before.json`. Recheck immediately
before deployment; preserve originals, branches and protected untracked files.
The live queue gate remains FULL_SMOKE_RUNNING (driver79278/hold79277), with
reference safety, scope, official default Release and four Coin scenarios passed.

## 2026-12-14 13:41 UTC — complete lease validation and actual ownership check

Actual root timer fire13:40:28 inspected13:41: ownership/timer4019788, observer276,
shared standby4095203, viewer14086, H/S4 timers62438/39 and Merfolk86869 live.
No closed-host wake guarantee is asserted. Landing2 completed READY_TO_LAND13:40:48:
303/303 smoke configurations byte-identical, zero searched/d0 changes, GT logs
1762 consistent/0stale/0missing. All ten Coin references reproduce wins and turns,
zero drift/divergence/gaps/contracts, 438 interactive steps without fallback. Focused
DOM PASS and seed8 actual102Luck+recordedwin PASS. Frozen source/test/tools hashes
remain exact. Hold79277 and driver79278 ended normally; completion observer303
delivered terminal status and was drained. All log files remain under landing2.
The H/S4 guardedR4 full-smoke prerequisite is now fulfilled and owner was notified.
Next land this ready batch, update PRIMARY with all reference/untracked hashes
preserved, install the validated immutable engines, and restart verified idleviewer.

## 2026-12-14 13:47 UTC — landed and PRIMARY viewer live

Landed09b4c75b7 at13:41:53 through the queue; lease passed to nobody. PRIMARY
rebased onto that exact shared commit, naturally dropping its ten duplicate
reference patches while preserving all original bytes. Backup branch
`backup/primary-before-coin-controls-20261214` retains oldcb1fe77db, whose original
remote remains untouched. PRIMARY branch `primary/viewer-landed-20261214` now
tracks origin/phase-1-2-deck-analyzer for later normal updates.

Verified idle oldNode14086 with clean references and successful pushed seed10 save,
then restarted ONLY it. NewNode110960 serves PRIMARY on0.0.0.0:8081 with auto-bench0,
pinning1, search-defaults1 and the persistent reference backup directory. Installed
immutable landing2 mtg SHAa939463e and mtg-analyze89a4d0b7; full source/test/tools
trees match the validated candidate. Actual HTTP verification13:45:02 matches the
new index bytes/SHAfe2dc857, Thumb batch buttons, count control and luck CSS;
/api/decks succeeds and reference backup directory has no warning. The initial
two-second startup HTTP client was too short and was stopped without touching the
detached viewer; the replacement sixty-second health check completed normally.
Final check preserves all1125 existing reference files and all3 protected untracked
files by SHA256. Exact deployment receipt is tracked in the sibling JSON.

Shared Windows CI49299899632 (head09b4c75b7) has an actual active60s watcher:
functions cell366/session35160, READY observed. Earlier same-source privateCI
49292203443/cell243 remains watched separately. No CI verdict is claimed yet.

Guarded H/S R4 actually started engine111075 at13:43:45 and confirmed297/3 reuse,
jemalloc mappings and unchanged32CPU affinity with4workers; ownerH/S4 and exact
completion observer remain active. Merfolk matched diagnostic069359c95 isolated
the top-family grouping line and restored the old22-entry physical play exactly;
production CPP was restored, and no500-game quality sample/adoption has run.
Root next: review that bounded production repair and broader gates while H/S
validation progresses. Coin overnight GT/settings/mulligan and CMC/Donate fallback
remain authorized and pending appropriate correctness gates/alone-box timing.
