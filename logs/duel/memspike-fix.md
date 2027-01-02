# memspike-fix: the duel ATTACK-vs-HOLD fan keeps lazy candidate lists lazy

Branch `wip/memspike-fix` (on `wip/ctl-int13kb` 888bbf2175). Follows `logs/duel/duel-memspike.md` (the set10 RSS-cap
kill) and its handoff, option 1. No play change is intended: the same list, index for index.

## Root cause (confirmed before the fix)

A `MTG_PB_LAZY_MAT_TRACE=1` probe on the int13j binary, S11__Cyclone__EE__00 round 1 (27 min, 1 thread), found exactly
ONE site that materialised a lazy list: the duel attack-hold fan in `AppendSubdecisionAxes` ("DUEL: ATTACK vs HOLD TO
BLOCK", MTG_DUEL_ATTACK_HOLD, default ON). 134 materialisations, 12,386 entries in sum, up to 1,556 in one list, and
368 MB peak RSS at the point the probe stopped. The fan ran `PbLazyMaterialize`. It then built each entry's hold variants
as whole Plans, so the list grew with the count of put-back clones times the count of hold vectors. That matches set10's
steady ~80 MB/s growth at Cyclone's round-4 turn start.

The tutor-target fan and the Ponder keep-vs-shuffle pair (the handoff's other two suspects) are not the driver. Cyclone
has no tutor, and its keep/shuffle pair is a default-OFF proposal (`CYCLONE_PONDER_KEEPSHUFFLE`). Each whole tutor variant
or keep/shuffle member carries its OWN lazy put-back fan (one prototype plus a count), so those lists are not products of
whole Plans.

## What changed (src/ai/TurnSolver.cpp)

* New fan kind **`kFanHold = 7`** in `PbLazyLayout`.
  - An entry is a hold variant of a run of consecutive members of another fan (the base fan), at one hold count.
  - Entry e (1-based) is member `k0 + (e-1)/m` of the base fan, built by the base fan's own `Edit`. It then appends the
    `(e-1)%m`-th of the fan's m hold-code vectors to `reflect_targets`. That is the eager order: member outer, the
    odometer's vectors at this hold count inner.
  - The prototype is the base prototype with `kCombatPinMark` pushed and `bp_wave0` cleared, which is exactly what the
    eager variant adds besides the codes.
  - The `pin_flat` row is `[base fan, k0, m, count, m x count codes]`.
  - `EntryHeapBytes` prices it as the prototype, plus the base member's pin row, plus the codes.
* **The attack-hold fan walks the full list by position** (`Locate`, then the prototype plus `Edit` into one scratch
  Plan).
  - It probes each entry exactly as before, in the same order.
  - A REAL entry's variants are built whole as before.
  - A run of consecutive members of one fan with the same hold classes becomes ONE kFanHold fan per hold count. The run is
    bounded at 2^30 entries so the count stays an int.
  - The stable sort by hold count is unchanged.
  - Lazy items are emitted into a block at the list's current end, in the eager order.
  - Only `MTG_DUEL_AH_THREAT_FIRST` (default OFF) still materialises. It inserts a variant right before its base plan,
    which can split a fan.
* A counter line `[pb-lazy-cands] attack-hold fans held lazily=N` (written under MTG_PB_LAZY_CANDS_VERIFY / the dump).
* **Twin steps**: the legend-keep twin and the soulbond-decline twin copy a fan with the same kind and pin row. This is
  correct for kFanHold, because `Edit` of the base fan reads only that fan's kind and pin data, never its prototype.
* **The bp compaction** (`BpDeriveContinuationList`) renumbers fans, which would break a kFanHold base index. It can never
  see one:
  - the hold fan runs at `g_bp_enum_depth == 0` only;
  - the derivation enumerates under `++g_bp_enum_depth`;
  - the enum memo is bypassed there.
  A comment records this.
* **MTG_PB_LAZY_CANDS_VERIFY already covers the new case.** It re-runs the axes eagerly (`pb_lazy == nullptr`, so the hold
  fan takes its whole-Plan route) and compares every index of the lazy view. No extension was needed.

## Consumers: which went lazy, which still materialise, and why

Made lazy: the duel attack-hold fan. It was the only materialiser the Cyclone probe hit.

Still whole, with the narrowest bounded alternative for each:

| Site | Gate | Why whole | Narrowest alternative |
|---|---|---|---|
| Tutor-target fan, Ponder keep/shuffle pair (eager in the axes) | tutor deck / keep-shuffle proposal (default OFF) | ~50 axes after them would each need a lazy-aware member walk | the hold fan's run technique per axis, or a materialise-if guard per axis; deferred (not a driver) |
| m2 memo + `EnumerateM2PlansBody` first visit | every deck, m2 | the memo hands lists back whole | return plans + layout, iterate positions in FSLineTail / ApplySecondMainInSearch / SolveSecondMainInSearch (largest unported generic path) |
| `pb_lazy_materialize_if` axes (echo, lackey/tectonic/flinger/fresh, Call of the Wild, Loren, Master of Cruelties, walker, lake/early crack, dredge, Keranos, Loam, harvest, exchange, damage reflection) | deck-gated | each axis reads the full list | per-axis lazy walk when a deck's census shows it |
| Host filters (Miracle, PlanListFilterLive: EE / Maze's End / Elves, SacCostFallback: Shadowborn, CastDominance: Maze's End, land deferral: Vampires, Main1PlanFold: Sea Creatures / Shadowborn) | provider-gated | filter written against the vector | `CandOrder` selection (what the bp pipeline does) |
| SolveWithLookahead / FSLineWin folds (swl filter, EDF, Soulstoke HOLD twins, combat-pin share, put-bounce / etbc / Summit folds, escalation beam, order oracle) | mostly deck-gated | reorder / fold over the vector | `CandOrder` perm over lazy positions |
| Enum memo for a non-lazy caller, executor `EnumerateBreakpointPlans(Ref)`, diagnostics / verifiers | - | caller wants a vector | non-lazy callers are bounded by the m1 list they enumerate anyway |

No cap was added. Option 2 (abandon a game above N entries) is the USER's decision and was not built.

## Unit tests (test/unit/test_memspike_lazy.cpp)

1. The hold fan over a lazy put-back fan (Brainstorm, a Swiftspear that can hold back, a projected lethal crack-back):
   eager == lazy index for index, and the hold variants of the clones are held in the layout.
2. Tutor fan x put-back fan (Idyllic Tutor + Brainstorm): eager == lazy.
3. Ponder keep-vs-shuffle pair x put-back fan (Cyclone provider, arm `CYCLONE_PONDER_KEEPSHUFFLE=1`): eager == lazy.

RESULTS.
- **First run: FAILED, because of a defect in the TEST.** mtg-test-int13kd, `-tc="memspike*"`, 3 of 3 cases failed with
  290 failing CHECKs, all at the list comparison.
  - `SameListMs` compared every member with `operator==`, including `Plan::putback_group`. The eager and lazy
    enumerations draw that id from one per-thread counter (`t_pb_group_counter`) that a test cannot rewind.
  - So exactly the plans carrying a put-back id differed, and exactly the ones without one passed: the pass plan and its
    hold variant in the hold test, the pass plan in the Ponder test. Failing indices: 28 of 30 (hold), 254 (tutor), 8 of
    9 (Ponder).
  - Every structural REQUIRE/CHECK passed: clones > 2, clone hold variants > 1, tutor variants and their clones, the
    keep/shuffle pair and its clones, and `lazy_n == clones`. The run also printed
    `[pb-lazy-cands] attack-hold fans held lazily=1`.
- **Fix (in this branch):** `putback_group` is compared up to a consistent one-to-one relabelling (0 <-> 0, a bijection),
  which is what MTG_PB_LAZY_CANDS_VERIFY does for `dig_group` / `bounce_group`. Every other member is still compared with
  `operator==`.
- **Fix verification: PARTIAL.**
  - The fixed TU compiles cleanly (full -O3 compile, not only -fsyntax-only) against the int13kd headers
    (`git archive 8a6672e432 src`).
  - A read-only relink against the int13kd mtg-test objects was abandoned. The ctl-int13k build dir was being rebuilt
    for int13k-e (55 objects newer than the int13kd build, and its ninja file already listed int13k-e tests), so no run
    of the fixed test exists yet.
  - The coordinator cherry-picks the fix onto int13k-e and rebuilds that one TU, and the real check happens there.
- The full suite was not run here (the int13k-d validator runs it: `build/scratch/int13kd/VALIDATION.md`). Expect the
  3 memspike cases to fail there until the fix is picked.

## Identity replays (round 1, `stop_after_round` 1, 1 thread, one 1-slot box_lane job each)

Binaries.
- **D** = int13kd `mtg` (wip/ctl-int13kd 8a6672e432, which contains this commit as d310f92639; sha256 977646b5...). It is
  the ctl-int13k Release `mtg` linked at step 135 of the int13kd build, with a clean src, copied read-only to
  `build/scratch/memspike-fix/mtg-int13kd-early`.
- **B** = int13kb `mtg` (sha256 ded99ab8..., without this commit). B differs from D by more than this commit (the
  vote/ee/fc/fc2/cyc/cf/budget branches), so **B is only a confounded "before"**. Identity is therefore checked INSIDE D:
  `MTG_PB_LAZY_CANDS=1` (default, lazy) against `=0` (every list eager, which includes the old whole-Plan hold fan).

| Arm | Job | Digest | Game trace |
|---|---|---|---|
| D lazy | S11__Cyclone__EE__00 | 44fbd88bf0e37ff6 | reference |
| D eager (LAZY=0) | S11__Cyclone__EE__00 | 44fbd88bf0e37ff6 | A/B traces byte-identical; duel.json differs only in 2 `cpu_ms=` timing strings |
| D lazy + VERIFY=1 | S11__Cyclone__EE__00 | 44fbd88bf0e37ff6 | same as above |
| D lazy + VERIFY=1 | S11__EE__Cyclone__00 | 91f15818fa70e138 | reference |
| D eager (LAZY=0) | S11__EE__Cyclone__00 | 91f15818fa70e138 | A/B traces byte-identical; duel.json differs only in 2 `cpu_ms=` strings |

VERIFY results.
- `[pb-lazy-cands] attack-hold fans held lazily=2` on the Cyclone job. The new path ran in play.
- Lazy lists: S11__EE__Cyclone__00 verified 485,638 lists / 7.56M entries, MISMATCH=0; bp 70,162 lists, MISMATCH=0.
  S11__Cyclone__EE__00 verified 868,262 lists / 12.8M entries, with 76 lists flagged (bp: 145,515 lists, MISMATCH=0).
- **Every one of the 76 flags is `counter=0 first_bad=-1`.** Every index of the lazy view equals the eager list, and
  only `t_pb_group_counter` (the put-back group-id counter) ended at a different value after the eager re-run. The
  counter is bumped only in the put-back axis, which runs BEFORE the hold fan, and the verify harness restores the lazy
  run's value afterwards. The likely source is the nested enumerations inside the axes' probes (`ApplyPlanDirect`).
  Those run once in the lazy pass and again in the verify re-run, where memos warmed by the first pass can answer
  instead. The ids are labels; the LAZY=0 game is identical. **Pre-existing, not from this change:** int13kb (without
  this commit) with VERIFY=1 on the same job flags the same 76 lists, all `counter=0 first_bad=-1` (778,361 lists
  verified), and its digest is the same with and without VERIFY (0308ecc4310b9a53). This is a label-only artifact of the
  verifier; it is left as is and reported here.

## RSS / wall (same arms, /usr/bin/time -v)

| Arm | Peak RSS | Wall | User CPU |
|---|---|---|---|
| D lazy, Cyclone-EE r1 | 567 MB (580,644 kB) | 47:24 | 2,368 s |
| D eager, Cyclone-EE r1 | 566 MB | 46:30 | - |
| D lazy+verify, Cyclone-EE r1 | 609 MB | 1:00:04 | - |
| D lazy+verify, EE-Cyclone r1 | 583 MB | 29:04 | - |
| D eager, EE-Cyclone r1 | 573 MB | 30:10 | - |
| B (int13kb), Cyclone-EE r1 | 491 MB (503,128 kB) | 42:46 | 2,011 s |
| B (int13kb) + verify, Cyclone-EE r1 | 494 MB | 46:47 | 2,063 s |
| D lazy + MTG_PB_LAZY_MAT_TRACE=1, Cyclone-EE r1 | 565 MB | 47:31 | 2,244 s |

B against D is confounded. Their digests differ (0308ecc4 vs 44fbd88b: the other int13k-c/d branches move play), and D
holds more lazy lists (207,816 vs 190,195). The ~75 MB of extra peak RSS in D is therefore not attributable to this
commit. INSIDE D, lazy vs eager, the peak differs by under 2 MB.

**Materialisation trace.** D with MTG_PB_LAZY_MAT_TRACE=1 on the same round 1 printed **zero** `[pb-lazy-mat]` lines, so
no site materialised a lazy list. The int13j probe printed 134 in its first 27 minutes, all at the attack-hold fan
(12,386 entries in sum).

Round 1 is NOT the spike. Only 2 hold fans were lazy there, and the int13j probe's largest materialised list in round 1
was 1,556 entries. So round-1 RSS and wall are flat, lazy vs eager, as expected (the box was loaded, so wall is noisy).
The set10 spike was at S10__EE__Cyclone__01 round 4 side B, after a round-4 side-A turn of 31,238,584 cpu-ms (~8.7 CPU
hours), on int13h. A faithful before/after at that point costs many CPU hours per arm, and play on int13kd has moved
since int13h anyway. The evidence that the site no longer grows is structural instead:
- the unit test (`lazy_n == clones`, no materialisation);
- the `attack-hold fans held lazily` counter;
- the MTG_PB_LAZY_MAT_TRACE arm below. The `[pb-big-list]` note (7e3f1dbda9/05b96c0e5f) will name any remaining >=1M
  whole list in the next long duel run.
