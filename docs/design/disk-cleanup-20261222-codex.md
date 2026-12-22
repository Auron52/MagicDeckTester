# Disk cleanup, 2026-12-22

Owner: ROOT Codex. User requested cleanup before further Cantrips work because
Windows C: is nearly full. The original no-trade/Cantrips goal remains active;
do not start new builds or simulations until cleanup has made room.

At 10:25 UTC C: had 14 GB free of 952 GB. The build volume is ext4 within the
Docker disk: 419 GB under `build/`, including `build/wt/` 226 GB and
`build/scratch/` 181 GB. Container root reports 481 GB used / 475 GB available.
Freeing ext4 files may require host-side Docker/WSL disk compaction before the
Windows filesystem sees the space; do not claim host reclamation without `df`.

The container was restarted before this continuation (uptime about five minutes
at 10:25). All old task PIDs 1312120, 1314765, 1355026, 1367518 and 1370112
are absent. These are interrupted, not successfully completed: old primary PGO,
private full-unit build, viewer sweep, and settled-source private PGO. Their
logs, provenance, binaries, source patches and runtime inputs remain protected.
Do not duplicate or restart them until the current cleanup is complete.

Read-only inventory running: full directory sizes; reference safety scanner;
`python3 scripts/worktree_audit.py --no-size --json`, output
`build/scratch/disk-cleanup-20261222-worktrees.json`.

Completed safe reclamation: 6,801 unopened generated `.keeptable`/`.keepref`
cache files (27,587,747,840 allocated bytes), then 11,896 inactive compiler
objects/static libraries older than two days (55,378,804,736 allocated bytes).
All Cantrips/no-trade/control-mode paths and every executable were excluded
from the latter. Exact candidates/stat guards and removal receipts are in
`build/scratch/disk-cleanup-20261222-{cache,intermediate}*`. Container usage fell
from 481 GB to 404 GB; C: still has 14 GB free. `sudo -n fstrim -v build`
failed with FITRIM Operation not permitted; host reclamation is not yet proven.

Running lossless archive of 449,571 heap-profiler snapshots from old
`build/scratch/claude-{etb-twin,lazy-fans}` directories (83.2 GiB allocated),
session 52777. Script/list/stat manifests/log/archives/receipts live under
`build/scratch/disk-cleanup-20261222-heap-archives/`. Each gzip tar archive must
pass GNU tar content/metadata comparison against every original, then unchanged
stat checks, before only the archived `.heap` originals are removed. Two-slot
small-job lane; no source, binaries or profiling summaries are removed. Next:
verify process/log and wait for successful receipts; preserve archives.

Cleanup policy: preserve source, tracked artifacts, references, generation
journals/queues/checkpoints, unpushed work, all current Cantrips/no-trade
evidence, and control-mode. Reclaim verified inactive compiler intermediates
first. Show the worktree audit dry-run list before pruning; remove only stale,
clean, remotely preserved worktrees through the repository safety wrapper after
the full reference scan passes. Do not delete volumes, images or the Docker disk.

ROOT live 25-minute timer: exec cell 4, armed 10:25:47 UTC. Same-type standby
`/root/cleanup_continuity_backup` acknowledged repository access and read-only
ownership; its 25-minute timer is verified. Neither survives a closed turn/host
failure by guarantee. Keep this turn active and update after material changes.

Next: inspect largest files and stale audit; remove only concretely verified
rebuildable intermediates; verify bytes reclaimed and C: free space. Then update
the no-trade/Cantrips continuation with the restart and exact resume actions.

Worktree audit completed rc0: 185 STALE, 70 KEEP. Additional ignored-file audit
selected only 35 clean, pushed-by-hash, non-nested worktrees containing no
unclassified ignored files (only Python bytecode and/or build symlink). Kept
139 further candidates: ignored files include actual generation journals and
draft patches. Excluded control-mode, Cantrips/no-trade, nested paths/parents,
and local-only commits even where patch-equivalent. Dry-run list shown to user:
`disk-cleanup-worktree-dry-run-20261222.md`. Exact selected paths:
`build/scratch/disk-cleanup-20261222-remove-worktrees.txt`; classification
receipts in `disk-cleanup-20261222-worktree-candidates.json` and original audit.
Full reference scan session27224/PID3746 completed rc0: all255 checkouts safe.
Fresh pre-removal checks passed35/35 for actual HEAD, clean tracked/untracked
state and unchanged ignored files; no process has a working directory in any
selected path. Removal now uses `scripts/safe_worktree_remove.sh --batch-file`
(also scans selected references again), log
`build/scratch/disk-cleanup-20261222-worktree-removal.log`. Keep all branches
and ext4 build directories. Only claim removals after wrapper output/exit0.

Active archive process PID9819/session52777; waiter exec23 verified live with
30-second polling. Separate two-hour timer exec24 armed10:32UTC. ROOT25-minute
timer exec4 due10:50:47UTC; standby25-minute timer due10:51:06UTC. Source scans
and sizes remain active; duplicate read-only size scans4339/5087 were stopped
before ten minutes to reduce Windows mount load. No source workload interrupted
by cleanup, no source worktree yet removed.

The original broad size probe3495 was also stopped after its finer-grained
evidence superseded it; its partial directory totals are not a complete host
inventory. This was ROOT's read-only exploratory probe, not a user-requested
simulation/build. The separate primary logs/GT size probe remains active.
