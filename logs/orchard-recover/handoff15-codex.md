# H/S Orchard continuation checkpoint — 2026-12-14 12:49 UTC

This supersedes handoff14 for current ownership and process state. Read
handoff13 for the complete immutable validation audit and handoff14 for the
allocator investigation history. The objective is unfinished. This checkpoint
is the requested approximately 250K-context same-type ownership rotation, not
completion, abandonment or permission to restart any existing process.

## Ownership and continuity

Outgoing owner: `/root/orchard_hinata_stuffy_3`. Root acknowledged the rotation
and will assign the next fresh Codex owner. Until root transfers ownership,
outgoing owner remains the only H/S writer. Worktree:
`/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch
`wip/orchard-recover-claude`. Root owns PRIMARY, Triple integration and viewer
landing; CG owns `cg-orchard-claude`. Do not touch their files or processes.

Concrete goal remains ACTIVE:
`01a27471-daf0-7ba2-8e48-43f384b5514e`, “Complete the existing H/S Orchard final
validation, quality, and census objective from handoff13: diagnose measured
retained memory, execute safe exact-source resumed validation, resolve
correctness and slower-game checks, and produce auditable final evidence without
shortcutting gates.” Latest pre-checkpoint usage was 246,089 tokens at 12:48.
A replacement must continue this same objective and record its takeover, rather
than declaring the diagnostic or the end of a turn to be completion.

Verified same-type standby `/root/continuity_backup` acknowledged repository
access and shared coverage. Its timer 4095203 and observer cell 2/session 71843,
PID 24160 survived the observed reload. Last actual shared ownership check was
12:38:58 (process inspection 12:39); next 13:03:57, separate two-hour 13:07.
Root coordinates any takeover; do not have two H/S owners.

Our detached ownership timers are 30794 (30 minutes) and 30795 (two hours),
script `$S/codex23-owner-timer.py`, logs `$S/codex23-owner3-30m.jsonl` and
`$S/codex23-owner3-2h.jsonl`. The first actual owner check fired at
12:36:26.486 and was inspected. Next 13:06:26; separate two-hour 14:06:26.
Active-turn observer cell 5 was verified and delivered the actual fire. It
cannot be promised to survive a closed or replaced conversation. Detached
processes surviving a reload are not a closed-host wakeup guarantee. The next
owner must arm and verify its own timers/active observers and confirm standby
before long work; retire predecessor timers only after replacement is verified.

`S=/workspaces/MagicDeckTester/build/scratch/claude-orchard` throughout.
Dynamic process registry: `$S/codex23-active-jobs.json`.

## Frozen correctness/build state

`HEAD:src = 407fe5c34a3f380e7aff756bad08d78589b62728` remains unchanged.
Production source commit was 428a91ec765f6a4176fa6024c6ee105dcd08088c.
Immutable engine `$S/mtg-codex23-pgo`, 25,280,952 bytes, SHA256:
`5d7b6af5bbdb21a4fa785d49c9906081b9aca2cab2d56cab381420e72c7e9eb7`.
Official all-three-stage PGO completed normally at 10:58; focused 11 cases/
1,043 assertions and full 4,913 cases/3,861,832 assertions passed on this
standalone source. Root's later integrated full units passed separately.

No source, GT, deck, pruning, cache-budget or search-semantic changes were made
by owner3. Sound folds remain ON, lossy greedy trial OFF by default. Keep the
full correctness/resource/adoption gates in handoff13. All builds use build.sh;
all long engines use PGO+LTO. The old reference engine/worktree are required and
must remain. Never restart obsolete b17 engine 3596487: it vanished during an
IDE reload without normal receipt, status UNKNOWN_IDE_SESSION_LOSS.

## Validation coverage remains incomplete

Original manifest `$S/codex22-validation.json`: 62 jobs/23,545 games,
SHA256 `ab2b60e420e274cc2238cc95033bc457a19c4701fd7d9a4bd6a2b4f4d4cf16af`.
Four original attempts at 32/24/16/8 workers hit measured memory limits; retain
every artifact. The last R3 wrapper 15371/engine 17654 stopped at 11:57:40 by
the intended exact-owned 14 GiB RSS+swap guard, rc -15. This was not session loss.

Authoritative audit `$S/codex23-handoff13-audit/coverage.json` contains six whole
jobs/675 games plus 297 additional checksum-valid physical records from three
unfinished R3 jobs, no torn/conflicting records. Six whole jobs: Hinata2HG
base/nr/ns (75 each), Hinata base/nr/pay (150 each). Three partials:
`hinata2hg_ho_d5_s7007__pay.partial` (74),
`hinata_ho_d5_s7007__ns.partial` (149),
`hinata_smoke_d5_s1001.partial` (74).

Remaining manifest `$S/codex23-handoff13-audit/remaining-manifest.json` is
56 exact original jobs/22,870 games, SHA256:
`f3d05ff0c97083a7b62afff5e43e252d7df398a4b4f293e5d4ee7c96d7947b2d`.
Resume MUST be enabled from the FIRST quality launch. Copy/hash the three
immutable partial files, then require the engine's authoritative identity and
ceiling verification. No fabricated wins or hand-edited game records. Partial
records preserve turn/digest/units/ms but NOT whole-run CPU/provider census;
never claim complete counters from a resumed receipt.

## Completed allocation experiment and CURRENT live process

Q=`$S/codex24-memory`. All four-game diagnostics are EXCLUDED from quality,
census and performance adoption evidence. They preserve exact physical seeds,
global game indices and original flags/profile/budget, using the immutable PGO.
Two workers are an explicit measured-memory diagnostic exception, with full
32-CPU affinity and unchanged 32-CPU-derived cache budgets.

An initial sampled profiler with `prof_gdump:true` created 48,406 files in
31 seconds. Owner stopped that own diagnostic for excessive I/O at 12:10:24,
exact pidfd SIGTERM, rc -15. All artifacts and stop receipt remain in
`Q/jemalloc`; original script `Q/probe-v1.py` is preserved. This was not a
quality run. Corrected sparse sampling disables gdump and uses lg_prof_sample20,
lg_prof_interval35; existing highwater and plan-pool diagnostics are enabled.

Sparse jemalloc experiment completed normally at 12:44:54.940144, DONE 0:
launcher 35526/owner 35538/engine 35543 are TERMINAL. Completion observer cell27
delivered the actual receipt. Four exact normal receipts:

| Physical game | Turn | Digest | Units |
| --- | ---: | --- | ---: |
| Hinata ns seed7136 gi129 | 7 | 3beae4cf40c94be8 | 5,787,261 |
| Hinata2HG pay seed7021 gi14 | 8 | 26a80b8e1f6c0c68 | 78,981 |
| Hinata smoke seed1047 gi46 | 5 | c0a6f6b67e158c8a | 1,457,959 |
| Hinata smoke seed1025 gi24 | 5 | 807fe55b5a79313b | 124,640 |

`Q/jemalloc-sparse` preserves DONE, out/err, provenance, actual allocator maps,
memory samples, 561 sparse heap profiles and all game records. Process sampled
peak RSS+swap 3,585,628 KiB, swap zero. Profile `heap.35543.83.i83.heap` sampled
live estimate 3,385,083,537 bytes. Breakpoint enumeration/derivation dominates;
real Plan copies, collected Orchard prefixes and subdecision axes contribute.
Existing enum highwater reports a 262,838-plan breakpoint result approximately
1,759,234 KiB, turn8/battlefield26/hand24. A tail sample still has 480,468,087
estimated live bytes, 87.1% through BpEnumEntryFor. These establish large live
plan sets; do not infer all memory is retained caches from RSS alone.

Readelf/maps independently prove current PGO lacks libjemalloc DT_NEEDED while
the current Release and old reference load it. CMake cache and actual Ninja link
line name jemalloc. GCC default --as-needed plus LTO is only a suspected linkage
cause, not a proved compiler bug. No linker/source change under the freeze.

**CURRENT matched libc stage**, started 12:44:55.250844:
lane launcher **50180**, Python guard owner **50192**, engine **50197**.
Actual `/proc` maps verified jemalloc absent at 12:44:57.252346.
Command (already running; DO NOT repeat):

```sh
bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- \
  python3 /workspaces/MagicDeckTester/build/scratch/claude-orchard/codex24-memory/probe.py libc
```

Probe internally invokes the immutable engine with Q/manifest.json, --threads2,
--resume and Q/libc-sparse/w. Same four games/diagnostic flags as jemalloc.
The wrapper removes LD_PRELOAD/MALLOC_CONF for libc. Guard: exact-owned pidfd,
6 GiB RSS+swap, 8 GiB engine RSS watchdog, host swap reserve8 GiB, available1 GiB
twice; admission10 GiB available/10 GiB swap free, every2seconds, fail closed.
No timeout. At12:49:55 committed3,153,564 KiB/swap0, healthy reserves, no guard.
The first two libc jobs (ns gi129 and 2HG pay gi14) have normal receipts identical
to jemalloc in turns/digests/units. The two smoke jobs remain pending. All exact
live PIDs and timers were verified12:49:55; recheck before acting.

Detached chain **35996**, script `Q/compare-chain.py`, gated libc start on
jemalloc normal DONE0, and now waits its exact child50180. It writes
`Q/chain.DONE` only after normal libc completion. Chain completion waiter
**35998**, session**98470**, active observer **cell33** were verified READY.
Cell32 had an incorrect session ID and failed; cell33 is the corrected observer.
Do not confuse a failed tool waiter with engine loss. Reattach/replace active
notification observation in the next owner; preserve the actual detached chain.

Next command ONLY after both diagnostic DONE files contain0:

```sh
python3 /workspaces/MagicDeckTester/build/scratch/claude-orchard/codex24-memory/compare.py
```

It requires exactly four unique one-game receipts with correct global indices,
no abandonment, equal played/avg/digest/units and identical physical wins files.
It writes Q/comparison.json with artifact hashes and both memory peaks. If a guard
stops libc, preserve all artifacts, do not claim a normal match or queue quality.
Sampling changes overhead and phase overlap: no wall/CPU performance claim from
these diagnostics, even if turns/digests/units match.

## Prepared next quality review — NOT launched, NOT queued

R=`$S/codex24-validation-review`: strategy.md, run_guarded.py, coverage-audit.json,
manifest.json, assemble.py. Selftests/syntax checks passed without an engine
launch. Root rejected eight workers because measured live allocations leave
insufficient guard margin. Four workers is the current review direction, not a
permission to bypass the matched normal comparison or BIG coordination.

Proposed next batch: same immutable PGO/source, FOUR workers/full32 affinity,
unchanged default cache budgets, explicit physical jemalloc preload without
profiling/MALLOC_CONF. Actual engine maps must verify jemalloc, else fail closed.
Original56 jobs/22,870 games, copy/hash297 partials and --resume FIRST launch.
Retain 14 GiB process RSS+swap guard, 18 GiB engine RSS watchdog, host swap8 GiB,
available1 GiB twice, admission16 GiB available/10 GiB swap free, exact pidfd
every2seconds/fail closed. One BIG lock. Output `$S/codex24-validation-r4` does
not exist yet. No cap increase, source change, pruning shortcut or automatic retry.

Root requires: finish four normal matched games, compare turns/digests/units,
report concrete allocation findings, get root's strategy review, THEN coordinate
BIG. Root currently owns viewer Chance Encounter luck-counter follow-up and its
landing/default build/full smoke. H/S BIG remains UNQUEUED until root releases
and coordinates it. Common lock is `$S/../claude_box.lock` (resolve to
`/workspaces/MagicDeckTester/build/scratch/claude_box.lock`). Do not cancel root.

On approved next launch register exact PIDs and require allocator READY/maps,
engine resume acceptance, verified completion waiter, owner/two-hour timers,
active notification observer and tracked checkpoint before proceeding.

Assembler R/assemble.py requires R4 normal DONE0, exact disjoint six+56 original
jobs and all23,545 unique physical indices. It permits only the historical
unscored Hinata d3 s30001 gi1 abandonment, validates ranges/digests and every
played/average/FNV receipt. Its fold independently reproduced all six archived
whole jobs. It cannot establish complete CPU/census from partial prefills.

Then run original strict comparators against the assembled union:

```sh
python3 "$S/compare_codex22.py" UNION/w "$S/codex22-old-ho/w"
python3 "$S/compare_codex22_tier.py" UNION/w
```

Every deck's heldout base versus old must have ALL net<=0 and turnsum<=0;
+1 fails. Old heldout10 jobs/4,575 games completed and were hash audited.
Fresh provider census and every slower physical-game d8/b0 proof remain required.

## Still-required fresh census and slower-game work

Existing `codex22-census-run.py` and `codex22-d8-run.py` use nproc32 without a
combined-memory guard and MUST NOT run unchanged. Root explicitly forbids those
launchers until a measured worker limit and combined RSS+swap/host reserve guard
cover them. Eight census partitions need separate attributable process-global
footers; root permits serial fresh processes. Never reuse partial counters as
whole-run CPU/census evidence. Old/base/nr/ns census is30 physical games per
partition and must remain exactly pinned/attributed. Keep old engine/worktree.

`prepare_codex22_d8.py` must consume ALL THREE fresh slower JSONs. Each slower
physical game needs current-source depth8/budget0/ignore-profile proof, no
abandonment, turn no worse than the minimum reference alias. Obsolete b17 loss
does not prove or disprove recovery and must not be restarted. Zero-extra-branches
target remains UNMET/unmeasured on latest source. No GT acceptance, adoption,
landing or rebase shortcut is authorized.

## Next-owner first actions

1. Read AGENTS/CLAUDE and applicable authoritative `.claude/skills` plus this
   handoff, handoff13 audit and handoff14. Continue the same goal. Record takeover.
2. Verify exact50180/50192/50197 and35996/35998 identity/state, DONE/status/maps,
   source/binary hashes and resource samples. Do not launch a duplicate probe.
3. Arm verified own<=30-minute and separate2h timers, attach a new exact-chain
   completion observer, confirm root/shared same-type standby. Inspect each fire.
4. Finish normal paired comparison, publish exact findings to root, and obtain
   strategy/BIG coordination before quality. Continue all remaining gates above.
5. Keep meaningful updates within60seconds. At approximately250K context finish
   a concrete step and checkpoint for fresh same-type owner; never exceed400K.

Session-close reference scanner was started at12:48, session42564; its result
must be inspected and recorded before outgoing owner ends. Never revert, delete
or move references. No reference files were touched by owner3.

Final outgoing-owner verification at 12:54:36 UTC: the scanner completed with
exit0 after scanning209 checkouts/worktrees: every untracked/modified reference
is on origin or the autosave branch. No reference changes were made. Engine50197,
chain35996, waiter35998 and owner timers30794/30795 were still alive. Latest
committed3,153,240 KiB, swap0, host available16,487,940 KiB. Three libc games now
match normal jemalloc receipts exactly: ns gi129, pay gi14 and smoke gi46. Only
smoke gi24 remains; preserve the existing process and wait for normal completion.
The live-source/immutable-binary pins above remain unchanged. All owner3 work is
documentation or scratch diagnostics, with no source/GT/deck/reference edits.
