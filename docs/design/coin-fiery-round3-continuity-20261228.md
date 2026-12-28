# Coin Fiery round3 continuation — 2026-12-28

Objective: complete current-source full units and held-out round3 B versus historical r2 A, recover every slower game at d8 b0, report std/2HG turns, units and observed wall/RSS, then commit/push only wip/coin-fiery-target-20261228. Never land a net-positive change or enable the user-owned opposing dominance prune.

Owner: Codex /root/coin_round3. Root /root is first backup and /root/continuity_backup explicitly acknowledged coverage through root. One active writer. No host-closure-surviving timer/waiter/backup guarantee exists; owner keeps this turn active.

Source: addd7992d; A base149964dc3 (not older1c03cf1c4 in root summary). Original detail: logs/coin-fiery/handoff.md and analysis-Coin Flip.md. Current stage: build approved and about to queue behind PW on common build/claude-build.lock, scripts/box_lane.sh2slots cap3GB/slot. Full build: ./build.sh release -- --target mtg mtg-test. No simulation launched.

Active-turn status timer functions.exec cell3 is verified running; every30min reads handoff and process state; separate2h status notification. Completion waiter will accompany each long job. These cannot wake a closed host session.

Commands/results: /workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3/ holds build.pid, build.log, build.time, build.DONE. Build wrapper acquires /workspaces/MagicDeckTester/build/claude-build.lock before entering2-slot lane. Next: full mtg-test through lane, then ONE500-job B manifest through2threads + common claude-side.lock after Curses. No numerical play settings changed. MTG_PGO=0 on historical A and B; MTG_FIERY_OPPOSING_DOMINANCE=0 explicit on B. Historical A supports turn/work comparison only; observed wall/RSS will be reported without cross-run speed claim.

Other agents own primary PW/global workflow and Curses worktree; do not alter their files/runs. Preserve inherited PW run. Curses chain4 has priority on side lock.

Completed evidence inherited: round3 Fiery/coin21/21,1451assertions; full units pending. r2 net+4std/0twoHG,4slower, all recover; round3 slow4 restores gi304/369, gi49/240 remain slower. Remaining run and recovery are mandatory. Drafted rankings must be full, one item per line, distinct ranks; do not change target order during measurement.

Next action: verify build PID and completion, full units, prepare frozen500-job manifest and matching parser, coordinate Curses side handoff, run B, compare every result, pool recovery ladder for every slower game, update ledger and wip push. Goal active through verification and handoff, complete only when all these outputs are delivered.

Prepared500unique paired jobs (A/B deck/profile bytes and numerical settings identical); SHA256 manifest255aadc2d3e34e42a408fd470bfefb4c54fc19601f67342b6b33e69a83ec4117. New runner uses ONE pooled B batch2threads, per-process cap4GB, inherited runner preserved as run_b.inherited.sh. Guards refuse repeated b.STARTED and require successful build/units plus unchanged src tree. Comparator rejects missing/duplicate/incomplete rows; dry-run A versus itself gives500identical,0delta and1.0unit ratio. Chain units_then_b.sh waits build.DONE, takes common side lock for full units, releases it, then takes it anew for B; queued after Curses. PID/markers chain.pid and chain.DONE in r3. Owner timers cell3, build completion waiter cell12; chain waiter to be armed immediately.

Exact live PIDs at20:18UTC: build1206845/native71629, units→Bchain1210083/native72711. Waiters cell12 and19 verified running. Both queued, no engine started. Original logs/coin-fiery/handoff.md now includes this takeover and points here; it is tracked for backup readers.

20:19UTC: Curses short side batch completed and released side lock; Coin has side priority when build/units ready. Prepared recovery_after_b.sh PID1212739, native session71565, completionwaiter cell24 verified. It waits successfulB, writes strict comparison.json, then pools EVERY slower game's5b80/5b320/8b0 in one2thread lane2slot cap4GB batch under side lock. Markers recovery_chain.{pid,DONE}, recovery.{STARTED,out,err,time,DONE}, recovery_manifest.json. No engine launched; build still queued behind PW.

20:20UTC prebuild review found dangling test pointers: GambitCasts returned Action pointers into temporary CollectActionsForTest vectors. Helper now owns copies and callers use Action values; engine src unchanged. This validation-only repair is included before queued current-source unit rebuild.

2026-12-28 20:23 UTC: test lifetime repair f33f0608d committed before build; HEAD:src and addd7992d:src match ca8d46b373cf73073058cda1c4e133f1b4e0f50a. Build/units/B/recovery still pending their guarded dependencies. Wip-only checkpoint push now preserves scripts and ownership for backup.

2026-12-28 20:41 UTC: first build launcher failed rc126 before compiling because scripts/box_lane.sh is tracked100644 and was invoked directly. All dependent guards stopped (no units/B/recovery games ran). Failed markers preserved in r3/launch-failure-2040. Wrappers now invoke bash scripts/box_lane.sh; requeue behind Curses build without interrupting it. Prior PIDs1206845/1210083/1212739 and waiters12/19/24 ended. Goal active, owner timer3 live.

2026-12-28 20:41 UTC: corrected live chain: buildPID1247267/native48801 queued behind Curses common build lock; units→B1247549/native21192; recovery1247550/native58934. One verified completion waiter cell43 covers all3and reports full-unit completion separately. Timer cell3 still live. All lane invocations now explicitly use Bash. No simulations ran in the failed attempt.

2026-12-28 20:45 UTC: first30min ownership timer fired20:43:51 and was handled: replacementPIDs1247267/1247549/1247550 verified live/queued, no Coin engine launched, goal active. Curses build currently4/480 after header/core change; memory9GBavailable. Asked parent to coordinate possible second incrementalCoinbuild after PWunit lane release; no resource/lock changes made without coordination.

2026-12-28 20:50 UTC: parent approved bounded second-worktree-build exception after root PW full-unit lane release. Read-only Ninja dry-run7steps: fingerprint/flag-registry generators, tiny1.9KB FlagRegistry.cpp, owned test_coin_route.cpp, archive+mtg+mtg-test links; no broad/PCH/TurnSolver/DecisionProviders rebuild. Confirmed old wrapper never STARTED; cancelled only queuedPID1247267 and its flock child1247339, preserved queued pid/reason under r3/queued-cancelled-for-incremental. New incremental buildPID1254299/native90609, completionwaiter52 verified. It uses Bash lane2slots cap3GB/slot without common buildlock for this explicitly approved bounded overlap with Curses. Existing units→B1247549/native21192 and recovery1247550/native58934 remain live via waiter43. Engine hash still ca8d46b373cf73073058cda1c4e133f1b4e0f50a. At20:50 available14GB; no Coin engine yet.

2026-12-28 20:52 UTC: bounded incremental attempt compiled only test_coin_route.cpp (generated steps restated away), peak816700KB,17.84s. Compiler caught two leftover unary* dereferences in the test helper adaptation, now corrected at448/451. Full units/B/recovery never ran; all guardedchains ended, waiters43/52 finished. Failed attempt preserved under r3/test-compile-failure-2051. Relaunch same bounded2slot build; no sourceenginechanges.

2026-12-28 20:53 UTC: live replacement chain for corrected test commit52443a05f: incrementalbuildPID1256644/native46640; units→BPID1256961/native86316; recoveryPID1256962/native57306. Completionwaiter59 verified live, owner30min/separate2h timer3 live. Build admitted lane2cap3 via approvedboundedoverlap with Curses, only testTU needs compiling. Next remains fullunits→500B→all slower recoveries→final ledger/wip push.
