# Repeated Codex IDE interruption: 2026-12-11

## 07:24 UTC follow-up

Same extension-host PID2315648 measured heapUsed327,603,568bytes (312.4MiB), heap limit4,496,293,888 and RSS1,630,519,296bytes. That is324,360bytes above the06:59 measurement over25minutes. Inspector9229 was closed and socket absence verified. No sustained heap growth reproduced during continued root work plus one PGO job; the earlier OOM allocation cause remains unproved. Last observed orphan-output warning is07:05:06 and refers to the retired old notifier call, not a new waiter.

Metadata-only session audit found preceding compactions16:34:45.848 before the16:46:40 crash (~714s), and03:05:52.168 before03:13:15.798 (~444s). Compaction timing alone does not prove a causal connection or validate any compaction-threshold fix. Local compaction-timeline.json contains timestamps/record counts without transcript contents.

Separate two-hour status timer actually fired07:23:27.771 and was harvested. Final-only next-fire watcher rearmed session84102/cell399/PID2372487 for owner07:28; OS timers remain alive. Coin full suite passed4,800cases/3,855,179assertions. PGO training remains active;361/365jobs completed, four Coin jobs left. Attempted read-only native stack sample could not attach because host ptrace access was denied; gdb exit0 is not a successful profile. No permission change or live process cancellation was attempted.

## Watcher output attribution — 2026-12-11 06:53 UTC

Repeated current orphan-output call_cb50d5c5ef8a4eedaf155307fcf43365 is the root agent's05:46 timer notifier (old cell74, sessions95822/37624), confirmed in the local session record. Last pre-crash minute03:12 also repeats root-owned notifier calls: call_f7c8f762323844c0a1efc97daefba813 (02:27 Triple build watcher,4warnings that minute) and call_49643659f39a4733bea1ede08e394e74 (02:05 Coin build watcher,1warning); a third call had2warnings and is not attributed here. These scripts use yield_control plus repeated notify outputs. Thus the tool warnings are demonstrably connected to the agent's own workflow. This establishes neither retained heap size nor that these warnings caused the V8 OOM. Current timer notifier was created after the crash; it illustrates the same pattern, not a pre-crash cause by itself.

Root terminated old JS notifier cells74/249/276; OS timer processes and engine/CI jobs remained live. Replacement waiters use one final result without notify or explicit yield_control. The grouped completion waiter286 was also replaced by independent303/306/300 so each process can report completion promptly. Next-fire waiter288 actually returned the07:03 owner timer event and was rearmed as340/session50346/PID2368310; next expected event is the separate2h timer07:23. No extension code/settings/history changes. The OS timer watcher exits on the next change in either owner or2h timer JSONL; rearm after each fire. Mandatory read-only standby continues25minute checks. Verify notifications and heap behavior before claiming the intervention fixed anything. Host RSS~1.58GiB still includes snapshot overhead. A one-shot Runtime memory read at06:59:21 verified the same host PID2315648: heapUsed327,279,208bytes (~312.1MiB), limit4,496,293,888bytes; RSS1,627,824,128bytes. This is modestly above the05:36 sample and far below the failure limit, not evidence of a cured leak. No second snapshot or allocation profiler was started; inspector9229 was closed and socket absence verified. Old orphan-output warnings still replay after stopping the old notifier, so their removal is not claimed.


Status: investigating; no cause attributed to an individual extension and no heap-limit change applied.

The user challenged whether agent activity caused repeated interruptions. That remains a valid hypothesis. A JavaScript heap OOM in the extension host does not exonerate the agent workflow. Root earlier emphasized the process boundary too strongly; container RAM remaining is not proof that the workflow is safe.

## Direct local evidence

`/home/vscode/.vscode-server/data/logs/20261206T100906/remoteagent.log`:

- First heap failure: 2026-12-10 16:46:40 UTC, extension-host PID1308944, SIGABRT, restarted as2058303.
- Repeated failure: 2026-12-11 03:13:15.798 UTC, PID2058303, `FATAL ERROR: Reached heap limit Allocation failed - JavaScript heap out of memory`; GC reports approximately4122MB. Exit SIGABRT03:13:17.148; replacement PID2315648 launched03:13:22.779.
- At root recovery05:21UTC all old task/timer PIDs were absent; old Codex agents were absent. Two task exit markers were missing. These are interruptions, not successful completions.
- Container uptime continued; cgroup memory.events oom/oom_kill counters were0. This locates the observed failure in the extension host; it does not identify the allocation source or exclude agent-caused pressure.
- The new host baseline inspector metric: pid2315648, heap_used330,085,488 bytes, heap_size_limit4,496,293,888 bytes. Captured after recovery, not at the failing host's peak. RSS after taking a snapshot includes diagnostic overhead and must not be compared directly with the pre-snapshot baseline.

## Current diagnostic work

PRIMARY `build/scratch/codex-host-diagnostics/` contains a local mode0600 baseline heap snapshot, summary and retainer paths. No transcript contents were printed. The approximately294MB snapshot describes the restarted host, not the crashed process; it cannot prove the previous OOM allocation owner. Some large retained items are normal extension source bundles; source size alone is not a leak.

A ten-minute allocation sampling session started05:26:32UTC, OS session89069, completion waiter18 verified live. It records bounded per-minute memory metrics and sampled live allocations by source into allocation-samples.jsonl and latest-allocation-profile.json, without printing message contents. Inspector is localhost-only and the sampler closes it when finished. No heap increase, extension disablement, history deletion or window reload was applied.

Root reduces large tool outputs and researcher fan-out during diagnosis. Only the required read-only continuity standby is active. No heavy deck job was restarted before this diagnostic phase. Code/ledger and completed results are preserved; interrupted jobs will resume from actual missing output once host diagnostics are established.

## Continuity recovery

Active goal remains full Coin landing (no mulligan/value artifacts), then Triple convergence. New owner25min timer PID2338368/session95822 armed05:23:28UTC, next05:48:28. Separate2h timer PID2338369/session37624 next07:23:28. Same-type standby continuity_backup_v3 ACK; timerPID2338354/session49562 next05:48:23, completion waiter11. All three PIDs verified alive05:24. These cover active-host work; none is a verified continuation across extension-host death. They must not be presented as a crash-surviving solution.

Coin CMake fixture coverage plus development ledger committed/pushed b3c4eb08f. Actual routine274cases/2,711,031assertions PASS; focused3/100PASS; eight controlsPASS. Hard Orchard prefix admission remains open. Triple temporary-hexproof build and c07 classifier were interrupted without exit markers; inspect completed artifacts before resuming. Root is sole live writer. Primary test/ref_bench.json and untracked deck/PID files remain untouched.


## 05:37 UTC diagnostic outcome and bounded recovery

Ten actual one-minute samples recorded297.7–302.5MiB heap used, final298.1MiB. No sustained growth reproduced under reduced output/fan-out. This neither identifies nor exonerates the previous allocation owner. Final sampled live OpenAI-extension allocations were404,160bytes in this interval; sampling is not complete retained-memory attribution. Sampler ended exit1 after its tenth saved sample because the cleanup Runtime.evaluate tried to serialize a Timeout object by value. The scheduled inspector close still executed; localhost9229 was verified closed. Cleanup expression corrected for future use; no second full run needed to validate already saved samples.

After diagnostics were established, root resumed only the three missing historical classifier jobs (729/732already complete), OSsession77995/completion26, exact oldPGO hash verified, two small slots/4GiB cap. Triple interrupted build resumed underheavy.lock with eight compile jobs as a23GiBmemory exception; initial recovery94224failed compilation because the draft test invented nonexistent temp_hexproof. That draft engine change was a no-op: Permanent::HasKeyword currently adds only temporary indestructibility. Root removed the no-op and replaced the invalid fixture with a real legal-but-indestructible destruction witness; corrected recovery session45781/completion39 is running. No temporary-hexproof feature was implemented or validated. Root standalone Coin admission acceptance compiled and now fails expected found=false (1case,21assertions), proving actual missing Spirit-target discovery; no green claim. Research draft remains unintegrated and root-owned after prior agent died.

## 05:54 UTC continuation

All732 historical classifier outputs recovered; final210/156 classification saved. Triple corrected fresh tests596/2,733,597 and human11/211 PASS, commit96fe0550e pushed. Root resumed Orchard development with one active writer. Initial new acceptance passed enumeration and rollout but failed live execution because the fixture did not enable postcombat execution; corrected fixture is rebuilding, not yet a passing claim. No additional researcher agents were started. Owner/standby05:48 actual fires verified; next06:13.

## 06:03 UTC: tool/event error correlation

The local Codex extension log (exthost2/openai.chatgpt/Codex.log) records repeated `Orphan custom tool call output` errors before the03:13 heap crash, including repeated call IDs. Between02:50 and03:13, 662 occurrences were logged (multiple errors can share one line). There are also388 occurrences after05:21 recovery through the latest05:49 entry. This is correlation with the tool/event path, not evidence of a particular retained-memory owner or proof of causation. Counts are preserved locally in codex-host-diagnostics/orphan-output-counts.json. Root has closed completed current waiters90/94; only the build completion122 and required status waiter74 remain active at this checkpoint. No extension or history mutation was performed.
