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
`build/scratch/disk-cleanup-20261222-worktrees.json`. No deletions yet.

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
