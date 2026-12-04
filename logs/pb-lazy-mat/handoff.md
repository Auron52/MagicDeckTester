# pb-lazy-mat handoff (2026-12-04 ~04:30 UTC)

Stopped early (context ~90K, NOT the 250K rule) because every remaining step is a box-lane job and the lane is
FIFO-blocked for many hours: at 04:15 the two ctrl-keyword-audit census batches (manifest_A/B, ~460 jobs each, ~1
job/min) held all 4 slots, with true-1v1 (2 slots) and the duel worktree build (2 slots, ~2.5 h at 2 jobs) queued
ahead of every job below. Polling that queue from an 90K-context agent for 8-12 h is the "idling agent" cost the
250K rule warns about, so the whole validation runs unattended and writes its own markers.

## UPDATE 20:30 UTC: DONE (read first)
* Every chain finished. Repro after parts 1+2: both games finish, 0 materialisations, peak RSS 1.05 GB (was 5.7-23.9 GB
  + abort); `7ed2e34225` takes 3.82 h / 62.9M units (fan size, doc section 6 item 1, follow-on). Goldfish identity
  729/729 on both trees, materialisations 15,011 -> 160. Units 4336/4336; the 3 idle-pass cases pass. Doc 5.5-5.8 and 6
  filled. Branch ready to land; owed: Prophets champion identity fold (doc 6.1), worktree cleanup (doc 6.3).

## UPDATE 11:05 UTC (read first; supersedes the 07:45 note below)
* **Fix part 1 alone did NOT stop the repro.** ctrl_after (control tree + part 1): RSS <= 0.2 GB for 40 s, then 0.5 ->
  9.7 GB in 8 s, abort ~50 s. All 63 materialisations came from SolveWithLookahead's PUT-BOUNCE FOLD line
  (`if (pin_fold_here && ... PutBounceFoldOn()) PbLazyMaterialize(...)`): Prophets sacrifice pins arm pin_fold_here,
  but `PutBounceFold::Build` returns at once unless `cp_base_of` (the combat-pin share's map, land-search decks only)
  matches the list, and the share materialises before filling it. **Part 2** guards that materialisation with
  `&& !cp_base_of.empty()` (`build/scratch/pb-lazy-mat/patch/apply2.py`). Doc section 3.1 / 4 / 5.3 / 5.4 written.
* Part 2 is COMMITTED on the branch (written via a temporary index, because the fix worktree's build was running);
  the fix worktree's FILE gets it from `chain_shared2.sh` once `build_fix.DONE` exists. After that, `git -C
  .claude/worktrees/pb-lazy-mat status` must be clean (if it shows the index differing, `git -C ... reset -q`, a mixed
  reset that touches no file).
* Patch-1 goldfish identity (control tree): 729/729 games byte-identical; materialisations 15,011 -> 1,128.
* Running (lane congested again: 5 ctrl-perf jobs + 2 duel jobs ahead):
  - `chain_shared.sh` (fix build [~300/406] since 08:16; then unit + ident base + ident fix (part 1) -> ident_compare.txt, SHARED_DONE)
  - `chain_shared2.sh` (waits build_fix.DONE; applies part 2 to the fix worktree file; incremental build -> S/fix2;
    unit_fix2.log; ident_fix2; compare vs ident_base -> ident2_compare.txt; SHARED2_DONE / SHARED2_STOPPED)
  - `chain_ctrl2.sh` (control tree, part 1+2 already applied: incremental build -> S/ctrlfix2; ctrl_after2 (THE repro
    after the full fix: peak RSS, finishes?), identc_ctrlfix2 vs identc_frozen -> identc2_compare.txt; CTRL2_DONE)
* Remaining: read ctrl_after2 (does each game finish, peak RSS, wall; if ANOTHER line materialises the 8.2M list, fix
  that site the same way: find the consumer, show the list is not needed or read it through the view), ident2_compare
  (expect 0 differ), identc2_compare, unit_fix2.log ("Idle pass on a lazy list" cases pass); fill doc 5.5+ and 6; push.

## UPDATE 07:45 UTC (read first)
* The lane moved faster than feared: ctrl build DONE rc 0 at 06:37 (so the patch COMPILES; mtg target only, the unit
  test file is not built yet); `identc_frozen` DONE (goldfish scan on the frozen binary, written into doc section 5.2:
  13,990 idle-append materialisations in 729 goldfish games, largest fan 9,014, 93% of all on-demand
  materialisations, peak RSS 0.35 GB -> goldfish IS on the defective path, fans small).
* Running: base build at [75/406] (~2.3 steps/min, so ~2.5 h); fix build is the lane HEAD waiting for the duel build;
  ctrl_after + identc_ctrlfix queued right behind it. Doc section 5.1/5.2 written (uncommitted edits are committed
  with this update); 5.3 (repro after), 5.4 (identity), 6 (open items) remain.

## Done
* Root cause found and fixed; commit `491fcf32f` on `wip/pb-lazy-mat-fix` (pushed). Doc
  `docs/design/pb-lazy-materialize-memory.md` (sections 1-4 written; 5 "Measurements" and 6 "Open items" to fill).
* Root cause: `3edb7af0e` (2026-11-23, USER rule "do nothing more is always an option") made SolveWithLookahead's
  idle-pass append unconditional on IdlePassMissing AND made its `PbLazyMaterialize` unconditional (before: only
  `fu_hold`); FSLineWin got `PbLazyMaterializeOrdered` the same way. The pass needs no materialisation: a real entry
  pushed onto L follows every lazy block. Fix = append onto the real list (`AppendSwlIdlePass`; FSLineWin extends the
  CandOrder perm via `PbLazyOrderAppendReal`). Identity by construction. Unit tests: 3 cases "Idle pass on a lazy
  list: ..." in test/unit/test_bloodsun_perf.cpp (hook `TurnSolver::IdlePassAppendViewForTest`). NOT YET COMPILED.
* Goldfish code path: identical on the shared branch (SWL line 134603, FSLineWin 126022 at 1c5ab04be); the control
  freeze a1915d1c4 has merge-base = 1c5ab04be and differs by 19/7 lines in TurnSolver.cpp. So goldfish hits the same
  materialisation at every mid-turn root / every main with no land in hand whenever the list holds a lazy fan;
  whether goldfish fans get LARGE is what the scans below measure.
* Fans in the trace are Wanderwine Prophets champion fans: (width+1)^entries - 1 per plan (kFanProphetsChampion).

## Running (all unattended; scratch S = build/scratch/pb-lazy-mat)
* `S/chain_shared.sh` pid 678508, log `S/chain_shared.log`: lane builds of `.claude/worktrees/pb-lazy-mat-base`
  (detached 1c5ab04be, unpatched) and `.claude/worktrees/pb-lazy-mat` (fix) in parallel -> `S/base`, `S/fix`; then
  full unit suite on fix (`S/unit_fix.log`), the pooled goldfish manifest `S/ident.json` (729 games: Merfolk Turns
  repro seed 8100017 gi 16 + 400 MT, 100 Niv, 40 Extra Turns, 40 Cyclone, 60 Landfall Elementals, 8 Hinata b30, 40
  Stompy, 40 Burn b30; trace on) on both -> `S/ident_compare.txt`. Markers `S/SHARED_DONE` / `S/SHARED_STOPPED`.
* `S/chain_ctrl.sh` pid 678509, log `S/chain_ctrl.log`: waits for `S/build_ctrl.DONE` (lane build of
  `.claude/worktrees/pb-lazy-mat-ctrl` = control freeze a1915d1c4 + the same patch, queued 03:31, script
  `S/build_ctrl.sh`), then the two quarantined games on the patched binary (`S/ctrl_after`, rss.txt per second,
  batch.err trace) and the goldfish manifest on it (`S/identc_ctrlfix`), compared with the frozen binary's run
  (`S/identc_frozen`, queued separately, `S/identc_frozen.lane`) -> `S/identc_compare.txt`. Markers `S/CTRL_DONE` /
  `S/CTRL_STOPPED`.
* Q1 DONE (`S/repro_frozen`, frozen binary, 1 thread, cap 4 GB): RSS flat at ~0.1 GB for 58 s, then 0.09 -> 0.80
  -> 1.72 -> 3.23 -> 4.79 GB in 4 s; abort rc 137 at 63 s (`rss=5.70G EXCEEDS the cap 4.00G`), the last trace line
  `[pb-lazy-mat] line 134615 lazy=8239796 real=552` (preceded by fans of 78,872 and 114,188). Reproduced.

## Remaining, in order
1. When SHARED_DONE and CTRL_DONE (and repro_frozen/DONE) exist: `python3 S/compare.py` outputs are already written.
   Check: unit suite green (`S/unit_fix.log`); ident_compare `differ=0 unpaired=0`; fix arm shows no materialise
   calls from the two idle-append lines (base: SWL line 134603; FSLineWin's ordered materialise is not traced, read
   the `[pb-lazy-cands] ... materialised_on_demand=` totals instead); ctrl_after peak RSS and whether both games
   finish (and their wall time: an 8.2M-entry list is now walked lazily; the nested-bail ceiling should stop it under
   b20, but check). identc_compare `differ=0`.
2. If a build fails: fix the compile error in `.claude/worktrees/pb-lazy-mat` (and the same edit in pb-lazy-mat-ctrl),
   rerun the failed stage (scripts are re-runnable; move the *.DONE / STOPPED marker aside first).
3. Fill doc sections 5/6, commit, push `wip/pb-lazy-mat-fix` ONLY (never phase-1-2-deck-analyzer), report to parent.
4. Cleanup later: worktrees `.claude/worktrees/pb-lazy-mat-base` (detached, nothing to keep) and
   `pb-lazy-mat-ctrl` (branch wip/pb-lazy-mat-ctrl, uncommitted patch copy) via scripts/safe_worktree_remove.sh.

## Rulings in the brief (verbatim essentials)
* "Push `wip/pb-lazy-mat-fix` only. The parent session will take it through the push queue to the shared branch; you
  never push `phase-1-2-deck-analyzer`."
* "Every build/run goes through `scripts/box_lane.sh --slots 2 --cap-gb 4 -- <cmd>` (at most 2 slots), pooled in ONE
  `mtg --batch` manifest per measurement"; "A 24-thread replay runs under BOX.lock and must not be disturbed".
* "If the fix changes which plans a finite budget reaches, that is a play change and needs to be validated as one;
  ideally it is a pure memory fix with byte-identical play."
