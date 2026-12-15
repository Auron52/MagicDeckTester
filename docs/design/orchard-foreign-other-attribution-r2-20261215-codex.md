# Orchard actual foreign-other attribution R2

Owner Codex /root/orchard_r4_counter_verdict; parent Codex /root active backup.
Root authorized this diagnostic-only eight-counter patch after b50/51 measured
ready0/68601 per consumer. It is NOT an activation/optimization repair. No guard,
observer lifetime, hint behavior, receipts, work/budget or tests change. Original
b50 native images,35case/2263assertion pass,51counter controls and raw files remain
preserved; Windows CI49498801787 still belongs to b50/source3e10 head.

## Verified source ownership (b50 line numbers)

* FSLineWin creates revwave::ContPendScope at136719 before EnumeratePlansWithLand
  at136739. The completed list is checked within123344, while t_cont_scope is
  necessarily live. Strict ForeignContext checks that observer pointer. Thus every
  such host call remains blocked after hint isolation, independent of hint maps.
* SolveWithLookahead's initial list is enumerated before its ContPendScope146274;
  subsequent scoring and nested lists may inherit that scope. The hosts differ.
* ContPendScope owns n/nest/prev and restores its parent pointer on destruction.
  NoteContPending83790 increments current n when a read continuation entry has
  rv_more and the rollout nesting matches. RevContWaves135718 and node139017 /
  139116 use that n to decide package-wave reachability. It is meaningful output.
* Do not move observer construction based only on the twin ordering. The initial
  enumeration pipeline includes ApplyPlanDirect in AppendSubdecisionAxes, e.g.
  the Well probe115674 and Incinerator probe117474. Those apply existing plans
  under scoped recorders. A complete scope/read audit is needed before ruling
  out continuation observations there. AppendBreakpointVariants itself107056..
  107189 emits variants only; earlier conversational attribution to that function
  as the direct applying site was corrected.
* First-pass FullSearchLine installs g_devseq_dirty, _meta, _keys, _hard_keys at
  140355..140361. Handoff g_devseq_lc_handoff is consumed and set null140518..519;
  those four observers remain. SearchFramesInstalled excludes them, so its zero
  does not establish absence of all search observers. LocalFslMemoHit131173 reads
  dirty membership as provenance; DvsRecordDirtyKeys131189 and DvsDirty136400
  write carry invalidation/metadata. They are not disposable counters to clear.
* CollectMemoScope47925 is per CollectActions call; CollectMemoFor requires exact
  state pointer45096..45125. Its presence remains strict and is measured as a
  separate possible overlap, never assumed to be the real remaining cause.
* ApplyPlanDirect increments g_apd_depth82237; breakpoint derivation increments
  g_bp_enum_depth151980; SimulateToEndImpl installs RolloutNestGuard126540.
  Their observed counts overlap. All three unsupported contexts stay strict.

These facts establish definite blockers on named paths, not a measured attribution
of all28922 foreign_other calls. The prior51 counters cannot distinguish them.

## New eight additive counters

Only inside actual Context foreign rejection AND the existing foreign_other
category (apply/BP/rollout depths0, SearchFramesInstalled false):
foreign_other_cont_pending, foreign_other_dirty, foreign_other_dirty_meta,
foreign_other_dirty_keys, foreign_other_dirty_hard_keys,
foreign_other_collect_memo, foreign_other_known_union,
foreign_other_unattributed. Six flags overlap. Each category call increments
exactly one union/unattributed count, so foreign_other = known_union + unattributed.
Each flag <= union <= sum(flags). Union means at least one of those six was live;
unattributed means none was live. Union does NOT exclude simultaneous unlisted
predicates; unattributed is NOT a count of every unknown coincident predicate.
Do not infer a sole blocker or new eligibility from one flag covering the union.
Original51 names/order preserved; total59. No new flag, result path or state write.
Reconstruction after removing only new enum/name/count blocks matches original
b50 TurnSolver.cpp byte-for-byte. All original r1 receipt pins remain exact.

## Prepared validation, not launched

New source tree f36cebff8f78a8f0074a6a963f817ec204e8e532; tests remain35e3cffe8f8f8f3647428c3ed2f5a19a6fac635b;
scripts6d493934546fa23fb797f7ca455aa5498e07c348. UNCOMPILED/UNRUN.
New r2 guards preserve the original r1 helper files because their bytes are
receipt-pinned. Python syntax/diff checks PASS. Driver starttime is now recorded
in new receipts as well as child starttime. Admission/own-session guards, official
one compiler, frozenimages and no-auto-retry remain identical. R2 controls require
normal r2focused units,59source-ordered ON/0OFF, list/consumer partitions, sixflag
union bounds/equality,4freshOFF+4freshON rawfooters+stdout/physical .wins/.units;
all physical outputs must also match the preserved b50 controls. Prior51receipt
and its55pins are checked/pinned alongside original bd4baseline pins. No old
baseline engine rerun or wall/quality/adoption claim. Commands ONLY AFTER ROOT
REVIEWS DIFF/PINS AND ADMITS EACH STAGE:

```
bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- python3 docs/design/orchard-hint-isolation-build-r2-guard-20261215-codex.py --launch
bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 docs/design/orchard-hint-isolation-validation-r2-20261215-codex.py units --launch
bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 docs/design/orchard-hint-isolation-validation-r2-20261215-codex.py controls --launch
```

After actual attribution, consider a separate, explicitly reviewed proof-only
ContPendScope parking design only if useful: preserve caller pointer and complete
n/nest/prev payload, privatize nested owner effects, scope Context and whole Apply
per trial, keep strict public/direct seam and every other unsupported guard.
That extension is not implemented here. DVS dirty maps remain strict regardless;
clearing them without preserving dependency semantics could corrupt carry proofs.

## Actual R2 validation verdict — 09:41:01 UTC

Official guarded native build NORMAL0 at09:37:48, sourcef36/test35e3/scripts6d49,
all6pins+3frozenimages rehashed, captured sessions drained, peak4,459,712,512bytes,
no guard. Focused units NORMAL0 at09:39:31:35/35cases,2263/2263assertions,0failed,
all11pins+3images rehashed, bothPIDs drained. Controls NORMAL0 at09:41:01:
4newOFF+4newON physical games,4distinct, no baseline reruns. Independent raw audit
79pins+3images,2four-job/four-game footers,59unique source-ordered ON/0OFF,
all8physical stdout avg/FNVcase-digest/units and .wins/.units vs OFF/ON+b50+bd4
PASS byte-exact. Original51counter values are identical to prior b50 controls.
Recorded controls peak182,607,872bytes; no guard, allprocesses drained.

| Actual isolated other-context field | Calls |
|---|---:|
| foreign_other | 28922 |
| continuation observer | 28922 |
| dirty vector | 27722 |
| dirty metadata | 27722 |
| dirty keys | 27722 |
| dirty hard keys | 27722 |
| collection memo | 0 |
| known union | 28922 |
| unattributed (none of six flags) | 0 |

Each consumer still ready0/68601, declined68601. The continuation observer is a
verified blocker on every measured OTHER call; DVS overlap is substantial. Zero
unattributed does not exclude unlisted simultaneous predicates. These counters
are pooled, not a per-deck ownership census. Within the original observed frames,
parking continuation alone while keeping even one dirty guard strict can expose
at most1200/137202context calls (<0.875%), potentially stillzero. Trial charges can
change later budget trajectories, so this is an observed-frame bound, not a
forecast for a new physical run or a speed claim.

Root explicitly rejected another low-yield compiler for continuation-only parking.
No activation change, no quality/adoption claim, and original Hinata2300 +12games/
+13turns adoption block persists. Sourcef36 WindowsCI49508915255 exacthead381842e3c
completedSUCCESS11:06:58: Release, fullunit1/1 (236.41sec), viewerline and
reference-safety PASS. Full log and terminal metadata are preserved on BUILD,
with SHApins in HOST windows-ci-49508915255/terminal.json. Completion156 drained;
both watcher processes exited. Windows Python/bash reference fixture section F
was skipped; separate local all214 reference scanner passed10:03:00. Earlier b50
CI49498801787 PASS remains a separate proof. Immutable receipts/raw files are under primary
logs/Orchard_hint_isolation/{build,units,controls}-r2-20261215 and BUILDscratch/
codex-orchard-hint-isolation. R1helpers/images/logs remain byte-exact.

Requested READ-ONLY private-DVS/complete-output feasibility review is complete in
orchard-dvs-private-observer-feasibility-20261215-codex.md. It supplies explicit
read/write/destructor boundaries, copy-cost formula, unknown escapes and a
bounded highest-yield next source decision. No implementation/build/engine
authorization follows. Preserve all strict unsupported guards, no global
ThreadState swap, work/budget refund, or lifetime move that drops real observations.
