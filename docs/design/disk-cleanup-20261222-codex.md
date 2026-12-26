# Disk cleanup, 2026-12-22

Owner: ROOT Codex. User requested cleanup before more Cantrips work because C:
was nearly full. Original no-trade/Cantrips goal remains ACTIVE:
`01a29b50-a2ee-7de3-a124-459cf5650049`. Cleanup is complete; authorized validation resumed11:10UTC.

## Completed cleanup

Verified 10:56:19 UTC: C: free space increased from approximately14 GiB to
**48 GiB** (51,511,885,824 available bytes). Separately, exact net reclamation
inside Docker is **167,416,033,280 bytes = 155.918 GiB**. Container filesystem
usage fell from481 GB to325 GB. These are separate measurements; do not claim
Docker's internal free blocks have already been returned to Windows.

- Removed6,801 unopened, generated keep-table cache files:27,587,747,840 bytes.
  Source profiles were preserved. These cache files can be regenerated.
- Removed11,896 inactive compiler objects/static libraries older than two days:
  55,378,804,736 bytes. Excluded every Cantrips/no-trade/control-mode path and
  preserved all executables, sources, logs, journals and checkpoints.
- Losslessly archived449,571 old heap-profiler snapshots. Every original passed
  GNU tar content/metadata comparison plus unchanged-stat checks before removal.
  Allocated89,331,732,480 bytes became4,882,251,776 archive bytes.
- Removed34 stale, clean worktrees whose commits are preserved on origin by hash.
  All29 named branch heads are unchanged; all6 detached candidate commits remain
  available. Registered checkouts fell255→221. Exact dry-run candidate list is
  `disk-cleanup-worktree-dry-run-20261222.md`; one candidate was retained below.

All source, references, current work and generation journals were protected.
Initial audit found185 STALE/70 KEEP. A stricter ignored-file check kept139
further candidates containing unclassified logs, draft patches or generation
journals. Nested worktrees/parents, control-mode, Cantrips/no-trade and local-only
commits were excluded from removal. No branches, volumes or images were deleted.
Primary `logs/`44 GB, `test/logs/`26 MB and `.git/`3.9 GB were retained.

## Verified archives and receipts

Under `build/scratch/disk-cleanup-20261222-heap-archives/`, retain:

- `claude-lazy-fans.heap.tar.gz`:100,994 files;
  SHA256 `31206915240e3bc60b6dfe6a6ac816b8e912427d3e6bcef3c63ca77d432064a2`;
  allocated36,617,330,688→1,970,397,184 bytes.
- `claude-etb-twin.heap.tar.gz`:348,577 files;
  SHA256 `526b2da64434102fa5e8e36f0b44f9e757f25c33e83ae35c5a856843aab6ea39`;
  allocated52,714,401,792→2,911,854,592 bytes.

Candidate/stat manifests, scripts and receipts are in `build/scratch/` with
prefix `disk-cleanup-20261222`. The final receipt records actual removed paths,
retained branch/commit checks, registered count and Windows free bytes:
`disk-cleanup-20261222-final-receipt.json`. Archive script/session52777 completed0.

Full reference scan255 PASS; safe wrapper's selected35 scan PASS. Actual removal
used `scripts/safe_worktree_remove.sh --batch-file
build/scratch/disk-cleanup-20261222-remove-worktrees.txt`, PID20203/session10952,
log `disk-cleanup-20261222-worktree-removal.log`. Wrapper exited1 solely for the
permission failure below;34 removals were individually confirmed and independently
verified absent. Observer47 completed. Final all221 reference scan completed normally rc0, confirmed11:06UTC;
log `disk-cleanup-20261222-final-reference-safety.log` reports every reference
on origin or autosave, with no warnings. Immediate observer80 completed.

## Retained permission-blocked checkout

Windows refused deletion of `.claude/worktrees/maze-r1`. Git nevertheless
removed its administrative registration and partially deleted31 tracked files
under `.agents/`, `.claude/`, `.devcontainer/`. ROOT restored only administrative
HEAD/ref, commondir, gitdir and index, then exclusively recreated those missing
non-reference files from the unchanged original HEAD:
`3becde4d8f4f4727cc3572d4714f98cddfbdb95a`, branch `wip/maze-r1`.
No existing working-tree file was overwritten and no reference file was changed.
Final Git status is clean; checkout registration and original branch are intact.
Receipt: `disk-cleanup-20261222-maze-r1-registration-repair.json`. Retain this
checkout; do not force-delete it or bypass host permissions.

## Host reclaim and recurrence

This container has no Docker socket, Windows interop or host administration tool.
`sudo -n fstrim -v build` failed with FITRIM Operation not permitted. Docker's
managed-disk architecture can reclaim space on quitting Desktop; legacy
`docker-desktop-data` installations require a different compaction procedure.
Host compaction must identify the actual disk and coordinate shutdown with the
user; do not guess a disk path or interrupt another session. Sources:
[Docker disk reclamation](https://www.docker.com/blog/docker-desktop-4-34/),
[Microsoft compact vdisk](https://learn.microsoft.com/windows-server/administration/windows-commands/compact-vdisk).

Old profiling scripts set jemalloc `prof_gdump:true`, creating449,571 high-water
snapshots in two runs. Bound future dump counts and compress raw diagnostics
once summaries are retained. A separate92.7 GiB is duplicated dependency Git
history in `build/wt/*/_deps/`; it was not removed. Any shared/shallow fetch
strategy needs build validation before adoption. No build recipe changed.

## Continuity and next steps

The container restarted before10:25UTC. Old processes1312120/1314765(primaryPGO),
1355026(privateunits),1367518(vieweraudit),1370112(settled-sourcePGO) are absent.
Those stages are INTERRUPTED, not complete. Logs, binaries, source patches and
runtime inputs are protected. Resume from
`notrade-cantrips-codex-continuation-20261222.md` after cleanup verification;
inspect partial builds and source/input pins before selecting restart commands.

ROOT ownership, active goal and both source workloads checked11:22UTC. Root
replacement25-minute timer109 is verified, next11:46:55UTC. Same-type standby
`/root/cleanup_continuity_backup` acknowledged the full continuation and remains
read-only; its timer12 is verified, next11:41:46UTC. Cleanup-only two-hour timer24
retired. Primary PGO has its own completion observer98/two-hour timer99; repaired
unit build had observer104/two-hour timer105. Neither timers nor standby have a
closed-turn/host-failure survival guarantee. Keep the owner turn active.

The optional timing question received no reply after a reasonable window. ROOT
stated the default and resumed already-authorized validation with48GiB host
headroom: primary eight-deck PGO wrapper35119/session5507 started11:10UTC,
training384games completed normally, profile-use build progressing30/31 at11:22.
Private final-source full/focused/regression unit target build reached its normal
done marker; session handle unavailable after context transition, so a no-op
build confirmation is running with fresh capture session40988. No host shutdown
is authorized or attempted. Original no-trade/Cantrips goal remains active.

USER subsequently explicitly selected resume validation and deferred Docker
shutdown/compaction unless space becomes tight again. Continue with disk-growth
monitoring; no pending timing approval remains.
