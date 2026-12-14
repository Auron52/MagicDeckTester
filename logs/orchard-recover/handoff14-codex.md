# H/S recovery handoff14 — owner takeover 2026-12-14 12:06 UTC

Objective UNFINISHED: complete original 62 jobs/23,545 games validation union,
heldout per-deck ALL net <= 0 and turnsum <= 0, every slower searched game d8/b0,
fresh attributed census and zero-extra-branches target. Handoff13 is the complete
historical evidence and exact frozen source/binary record; retain and read it.
This file supersedes its ownership/next-action state only.

Owner `/root/orchard_hinata_stuffy_3` replaces stopped H/S2. Root is active orchestration
and integration owner. Shared same-type standby `/root/continuity_backup` explicitly
acknowledged repository/tool access and <=30min checks with root-coordinated takeover.
No recursive spawn. Concrete goal active in owner thread: complete SAME unfinished
H/S Orchard final validation, quality and census task, diagnose measured memory first.

Own tree ONLY `.claude/worktrees/orchard-recover-claude`, branch
`wip/orchard-recover-claude`; root owns primary/triple-triad-codex and
triple-orchard-integrated-codex; CG owns cg-orchard-claude. No GT/deck/card/generator
edits, shared-header freezes or unrelated process management. Root unit attempt3
currently uses two small-lane slots; preserve it. Viewer14086 serves primary8081.

Source remains407fe5c34a3f380e7aff756bad08d78589b62728, production428a91ec7,
immutable PGO `$S/mtg-codex23-pgo` SHA256
5d7b6af5bbdb21a4fa785d49c9906081b9aca2cab2d56cab381420e72c7e9eb7.
S=/workspaces/MagicDeckTester/build/scratch/claude-orchard.
Standalone units4913/3,861,832 PASS and official three-stage PGO PASS recorded in13.
No H/S engine running at takeover. R3guard STOP was intended exact-child RSS+swap
14GiB guard rc-15 at11:57:40, NOT session loss. Old b17 vanished during IDE reload,
UNKNOWN_IDE_SESSION_LOSS; never restart obsolete source to reconstruct it.

Current audited physical evidence remains six whole jobs675games plus297 additional
checksum-valid pergame partials. Audit `$S/codex23-handoff13-audit/coverage.json`;
remaining56jobs22,870games manifest SHA256
f3d05ff0c97083a7b62afff5e43e252d7df398a4b4f293e5d4ee7c96d7947b2d.
`--resume` mandatory FROM FIRSTlaunch, engine-authoritative identity/ceiling acceptance;
partials persist turn/digest/units/ms but NO complete CPU/census diagnostics.
Four32/24/16/8worker cap stops preserved. NO blind unchanged retry/cap raise.
Root holds next validation launch pending materially revised memory strategy or
concrete cache allocation attribution. Source/semantic/pruning shortcuts forbidden.

Owner3 detached timers30794 (30min next12:36:26UTC) and30795 (separate2h next14:06:26UTC)
are `$S/codex23-owner-timer.py` with logs `codex23-owner3-{30m,2h}.jsonl`;
startup and five-second heartbeat verified. Active-turn notification observercell5
runs independent30m/2h intervals. Shared standby timer4095203/observercell2,
session71843/PID24160 survived reload, next12:13:57/separate13:07. No longjob
active, so no current longjob completion waiter required. These survive observed
agent interruption/IDE reload when detached; no verified closed-host wakeup guarantee.
Owner must keep turn active and inspect progress on every fire. At~250Kcontext,
finish concrete step, write full handoff and ask root for fresh replacement;
normal stop250–350K, never exceed400K, no early150K trigger.

## Current memory diagnosis and next action

NEW concrete lead12:09: ldd immutable PGO shows libc allocation and NO jemalloc,
although CMake cache in build/pgo-work says MTG_USE_FAST_ALLOC ON and JEMALLOC_LIB
/usr/lib/x86_64-linux-gnu/libjemalloc.so. Actual reason not yet known. Thus retained
RSS can include glibc arenas/fragmentation and not only live plans. Existing
function-local bp scratch and materialized lazy t_ref have retained-list paths,
not proved as dominant. Existing pool~1GiB and small free lists64MiB/thread cannot
alone explain27GiB. No speculative source repair or changed cache-budget flags.

NEXT: inspect link/source identity, run bounded same-source diagnostic hard cells
in one pooled2worker batch through small lane (<=2slots, measured cap); existing
MTG_ENUM_HIWATER_KB and MTG_PLAN_POOL_STATS for attribution; a separate sampled
jemalloc LD_PRELOAD diagnostic can identify live allocation stacks without changing
engine source. Diagnostics are not quality/performance/census union evidence.
Pin full actual32CPU affinity to preserve memory-derived worker budgets. Preserve
root units. Arm detached exact-child guard, completion waiter, update this ledger
with exact commands/PIDs before any long probe. Report material findings to root
before next validation attempt.

Prepared strict comparators, d8 and fresh census commands remain exactly in13.
No quality/adoption/landing verdict, no GT accepted. Work remains active.


### Bounded diagnostic launched12:14UTC

Root explicitly approved allocator diagnostic (distinct from validation union),
existing host reserves, exact-owned guards, <=2slot lane. Detached launcher34228:
`bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- python3
$S/codex24-memory/probe.py jemalloc`. Four pooled literal hard cells: Hinata
s7136/gi129/ns, Hinata2HGs7021/gi14/pay, Hinatas1025/gi24/base ands1047/gi46/base.
All other original job settings retained; diagnostic names/chunk offsets explicit.
`--resume` from first launch; full32CPU affinity/two workers. MTG_ENUM_HIWATER_KB65536,
MTG_PLAN_POOL_STATS1, default small pool unchanged. LD_PRELOAD actual jemalloc .so.2,
MALLOC_CONF sampled1MiB/prof_gdump/prof_final. Script verifies /proc child maps.
Engine RSS watchdog8GiB, external exact pidfd guard6GiB RSS+VmSwap, hostswap8GiB,
MemAvailable1GiB twice. Lane admission10GiBavailable; script admission10GiBswapfree.
Outputs/provenance/profiles/memory samples `$S/codex24-memory/jemalloc/`.
Completion waiter PID34334/session68054 actualSELFTEST+READY; active-turn observer
cell19 verifiedREADY. It waits launcher exactpidfd; no timeout. Check DONE/status
before next step. Owner timers30794/95 andcell5 remain active.
