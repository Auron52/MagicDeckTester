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

By 10:45 UTC both lossless heap archives completed rc0; GNU tar compared every
original's contents and metadata before original removal. Total exact net
reclaimed so far: **167,416,033,280 bytes = 155.918 GiB**, including cache,
compiler intermediates, and heap compression. Container usage now325 GB versus
481 GB initially; C: still14 GB free pending direct host cleanup/compaction.

Archive receipts (retain these archives):
- `disk-cleanup-20261222-heap-archives/claude-lazy-fans.heap.tar.gz`:
  100,994 files, SHA256 `31206915240e3bc60b6dfe6a6ac816b8e912427d3e6bcef3c63ca77d432064a2`;
  allocated36,617,330,688 →1,970,397,184 bytes.
- `disk-cleanup-20261222-heap-archives/claude-etb-twin.heap.tar.gz`:
  348,577 files, SHA256 `526b2da64434102fa5e8e36f0b44f9e757f25c33e83ae35c5a856843aab6ea39`;
  allocated52,714,401,792 →2,911,854,592 bytes.

Primary host inventory completed: `logs/`44 GB, `test/logs/`26 MB, `.git/`3.9 GB.
These have not been deleted. Worktree removal wrapper PID20203/session10952
is active. Its selected-reference check passed35/35; first removal (`ab-order`)
was confirmed10:47UTC. Observer47 polls30s;
existing two-hour timer24 and ROOT/standby25-minute timers cover it.

Recurring growth findings: old profiling scripts enabled jemalloc
`prof_gdump:true`, producing449,571 high-water snapshots in two runs. Future
diagnostics should bound dump counts and compress raw dumps after summaries.
Separate inventory found92.7 GiB of duplicated dependency Git history in
`build/wt/*/_deps/`; it is not yet removed. A future shared/shallow dependency
fetch strategy needs build validation before adoption; no build recipe changed.

Host reclaim limitation: no Docker socket, Windows interop or host administration
tool is available; FITRIM is denied in this container. Docker documents distinct
automatic-reclaim behavior for newer managed disks versus legacy
docker-desktop-data. Microsoft documents `compact vdisk` for a detached/read-only
dynamic VHD. Any host compaction must identify the actual disk and coordinate
Docker/WSL shutdown with the user; do not guess a path or stop other sessions.
Sources: https://www.docker.com/blog/docker-desktop-4-34/ and
https://learn.microsoft.com/windows-server/administration/windows-commands/compact-vdisk.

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
