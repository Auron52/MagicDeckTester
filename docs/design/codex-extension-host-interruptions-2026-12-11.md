# Repeated Codex IDE interruption: 2026-12-11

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
