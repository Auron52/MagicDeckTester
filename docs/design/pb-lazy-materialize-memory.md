# The idle-pass append materialised the lazy clone fans (2026-12-04)

**Status:** fixed on `wip/pb-lazy-mat-fix` (pure memory fix; play byte-identical by construction and by measurement).
Measurements: section 5. Code: `AppendSwlIdlePass` / `PbLazyOrderAppendReal` in `src/ai/TurnSolver.cpp`, unit tests in
`test/unit/test_bloodsun_perf.cpp` ("Idle pass on a lazy list: ...").

## 1. The symptom

The control-mode Enchanted Evening replay (frozen binary `build/frozen/control-mode/1097c7d98be3/mtg`, branch
`feature/control-mode`) aborted its 24-thread batch at the 36 GB RSS cap four times. Two Merfolk Turns games were the
culprits (arm (a), gi 16): `5e0e63298d` went from 0.2 GB to 23.9 GB in 20 s played alone on one thread, and
`7ed2e34225` sat at 1.5-4.5 GB for 300 s and then jumped to 8.4 GB in 5 s. Both were quarantined from the replay
(`build/scratch/control-mode/ee_replay_v4/QUARANTINE.json`).

With `MTG_PB_LAZY_MAT_TRACE=1` the last line before the abort is

```
[pb-lazy-mat] line 134615 lazy=8239796 real=552
```

i.e. `PbLazyMaterialize` called from `TurnSolver::SolveWithLookahead`'s idle-pass append, inside a horizon rollout's
pre-combat solve (`RolloutPreCombatSolve`), expanding a candidate list whose lazy clone blocks held 8,239,796 entries
into 8.2M whole `Plan`s.

## 2. Why the list was that big

The lazy clone layout (`PbLazyLayout`, `MTG_PB_LAZY_CANDS`, default on) exists precisely so that such lists are NOT
built: each fan is one prototype plus a count, and an index is synthesised when the scorer reads it
(`docs/design/niv-putback-fan-memory.md` for the history). Merfolk Turns' fans are the Wanderwine Prophets champion
axis (`kFanProphetsChampion`): one clone per assignment of a victim rank (or the decline) to every champion event the
plan can produce, i.e. `(width + 1)^entries - 1` clones per base plan. `entries` counts the plan's own Prophets entries
plus every linked Prophets on the battlefield or in exile that could return and champion again, and `width` is the
provider's victim-width upper bound. On a large, never-attacking board (control mode's `ctrl_attack hold` lets Merfolk
pile up to turn 15) that product reaches millions per plan. The width is an upper bound on purpose (an under-sized fan
would make a choice unreachable; clamped ranks dedup after apply), and holding it lazily costs one prototype.

## 3. Root cause: the append materialised a list it did not need to touch

`IdlePassMissing` + the append is the USER hard rule "DO NOTHING MORE IS ALWAYS AN OPTION" (2026-11-22, commit
`3edb7af0e`): wherever a searched list lacks the apply-empty pass, the host appends it, after every plan, and fans its
sub-decision axes. Before that change `SolveWithLookahead` appended the pass only to an EMPTY list (and in the narrow
FU-hold case), where no layout exists, so its `PbLazyMaterialize(...)   // the pass and its clones go after every plan`
line was harmless. `3edb7af0e` made the append unconditional on "pass missing" and made the materialisation
unconditional with it. A pass is missing at every mid-turn solve with the land drop spent and at every main with no
land in hand (the DEFER branch that normally carries the pass only exists while a drop is open), so from then on
every such list with a fan was expanded in full. `FSLineWin`'s idle append (`PbLazyMaterializeOrdered`) has the same
shape.

The materialisation was never needed for the placement. A block `b` of the layout sits right BEFORE `L[blk_at[b]]`,
and every `blk_at <= L.size()`, so an entry pushed onto the real vector `L` lands after every block, i.e. after every
plan of the full list: exactly where the materialised list puts it. And nothing the append runs reads the list's other
entries:

* the pass is `list.back()`; `AppendIdlePassAxes` fans it on a one-plan copy and appends the clones after it;
* `AppendIdleDigSiblings` reads `list.back()` only; `AppendIdleEchoVariants` reads `[idle_at, end)` of `L`, which is
  the pass and its clones either way;
* `IdlePassMissing` scans real entries only (a synthesised clone carries its fan's varied field and is never
  apply-empty), so it gives the full list's answer on the lazy one;
* `idle_at > 0` (the pass is `land_decided` beside other plans) reads the real count: every fan has a real base plan,
  so it is 0 exactly when the full list is empty; and the "lone pass" test reads the view's size.

So the lazy list after the append IS the materialised list after the append, index for index. Everything below the
append in `SolveWithLookahead` already consumes the view (`CandSeq cands`) or materialises for its own reason (the
consumers that index the whole list: the EDF combo shortcut, the Soulstoke HOLD twins, the combat-pin share, the
put-bounce / ETB-counter / Summit folds); that is the same path the list took before whenever the pass was present.

### 3.1 The second site: the put-bounce fold materialised for nothing

With only the idle append fixed, the repro still blew up (section 5.3): the same 8,239,796-entry list was now
materialised one step later, by `SolveWithLookahead`'s put-bounce fold (`PutBounceFold::Build`, attack mode). The host
materialised whenever `pin_fold_here` (some candidate carries a combat pin) was set -- and Merfolk Turns' Prophets
SACRIFICE variants (`prophets_sac_choice`) are combat pins. But `Build` reads the list only beside the combat-pin
share's map `cp_base_of` (one entry per candidate) and returns at once when that map's size differs from the list's;
the map is filled only by the share (land-search decks with a pinned variant), which materialises the list itself
before it fills the map. So without the map the materialisation bought nothing, and with it the materialisation was a
no-op. FSLineWin's twin (`BuildMasked`) is gated on `state.deck_has_land_search` already.

## 4. The fix

* `AppendSwlIdlePass(state, is_pre_combat, candidates)`: `SolveWithLookahead`'s append, unchanged, without the
  materialisation; the lone-pass test reads `cands.size()`.
* `FSLineWin`: the same append onto the real list, then `PbLazyOrderAppendReal` extends the list's `CandOrder` with
  the appended entries' full-list indices (`FullOf(li) = li + P`), so they follow every ordered position, as the
  materialised list appends them. An empty perm is the identity and needs nothing.
* The put-bounce fold materialises only when `cp_base_of` is non-empty (section 3.1), i.e. never in practice: Build's
  inputs and result are unchanged.
* Test hook `TurnSolver::IdlePassAppendViewForTest` and three unit tests on the Ulamog cast-trigger fan fixture: the
  lazy view after the append equals the eager list after the append index for index (pre- and post-combat), the pass
  is present, `land_decided`, after every clone, and the layout is still lazy afterwards; a list that already holds
  the pass is untouched.

Completeness: nothing is pruned, folded or reordered; every candidate the list held before is held at the same
position, the pass included ("do nothing more" stays offered at every root it was offered at). No lever: it is an
identity, not a quality change.

What it does NOT change: the fan's SIZE. A list of 8.2M candidates is still 8.2M candidates for the scorer to walk;
the walk synthesises one entry at a time (and the put-back fold declines a put-back clone without building it). See
section 6.

## 5. Measurements

Scratch: `build/scratch/pb-lazy-mat/` (scripts `repro_frozen.sh`, `run_ctrl.sh`, `run_ident.sh`, `run_ident_ctrl.sh`,
`compare.py`, manifests `ident.json`, `ctrl_after.json`). Every run went through `scripts/box_lane.sh` beside the
control-mode replay; RSS sampled from `/proc/<pid>/status` (1-2 s).

### 5.1 The repro, before (frozen control-mode binary, `5e0e63298d` alone, 1 thread, cap 4 GB)

RSS flat at ~0.1 GB for 58 s, then 0.09 -> 0.80 -> 1.72 -> 3.23 -> 4.79 GB in 4 s; the watchdog aborted at 63 s
(`rss=5.70G EXCEEDS the cap 4.00G`). The trace's last lines: fans of 78,872 and 114,188 entries materialised at the
idle append, then `lazy=8239796 real=552`. (The control-mode agent's earlier runs: 8.22 GB at 25 s under a 6 GB cap,
0.2 -> 23.9 GB in 20 s under a 24 GB cap; `7ed2e34225` 4.5 -> 8.4 GB at ~305 s.)

### 5.2 Goldfish: the same path, small fans

`ident.json`, 729 goldfish games pooled in one batch (Merfolk Turns: the repro's seed 8100017 gi 16 as goldfish plus
400 games; NivMizzetCombo 100; Extra Turns 40; Unpredictable Cyclone 40; Landfall Elementals 60; Hinata 8 at b30;
Stompy Surprise 40; Burn 40 at b30; d5 play settings, b20 unless noted), frozen control-mode binary (no injection =
goldfish), `MTG_PB_LAZY_MAT_TRACE=1`, 2 threads:

| caller | materialisations | largest lazy fan | lazy entries built in total |
|---|---|---|---|
| SolveWithLookahead idle append (line 134615 in that tree) | 13,990 | 9,014 | 339,050 |
| SolveWithLookahead, the put-bounce fold (line 135321; section 3.1) | 176 | 784 | 19,464 |

Process totals: `materialised_on_demand=15011` (the ordered FSLineWin materialisations are counted there but not
traced), so the idle append is 93% of every on-demand materialisation in goldfish play. Peak RSS of the 2-thread batch
0.35 GB. So goldfish runs through the same defect thousands of times per few hundred games, but in this sample the
fans stay below ~10K entries (tens of MB at most); the multi-million fans need control mode's never-attacking,
fifteen-turn Merfolk boards.

### 5.3 The repro after fix part 1 (idle append only): the blow-up moved to the put-bounce fold

Control-mode freeze tree + part 1 (`.claude/worktrees/pb-lazy-mat-ctrl`, Release), both quarantined games in one
batch, 2 threads, cap 8 GB: RSS <= 0.2 GB for 40 s, then 0.5 -> 2.0 -> 3.0 -> 3.9 -> 4.8 -> 5.9 -> 7.2 -> 8.4 -> 9.7 GB
in 8 s, abort at ~50 s. Trace: 63 materialisations, ALL from the put-bounce fold line, the last `lazy=8239796
real=554` (the 554 real entries = the 552 plus the pass and its twin). Hence part 2 (section 3.1).

### 5.4 Goldfish identity, control-mode tree, part 1

`ident.json` on the frozen binary vs the control-mode tree + part 1: **9 of 9 jobs, 729 of 729 games byte-identical**
(`.wins`: game index, win turn, play digest). On-demand materialisations 15,011 -> 1,128 (idle append 13,990 -> 0;
the put-bounce fold line took 968 of the rest, largest 1,272 -- part 2 removes those). Peak RSS 0.35 -> 0.37 GB
(sampling noise; 2 threads).

### 5.5 The repro after the full fix (parts 1 + 2)

Control-mode freeze tree + parts 1 and 2 (`ctrlfix2`), both quarantined games in one batch (`ctrl_after.json`, the
control-mode injections, `ctrl_attack hold`, d5 b20, max 15 turns), 2 threads, cap 4 GB, `MTG_PB_LAZY_MAT_TRACE=1`
(`build/scratch/pb-lazy-mat/ctrl_after2/`):

| game | before (frozen / part 1) | after (parts 1 + 2) |
|---|---|---|
| `5e0e63298d` | abort at 63 s, 5.70 GB (cap 4 GB, alone) | finishes, win turn 8, 64 s wall, 0.80M units |
| `7ed2e34225` | abort at ~50 s, 9.7 GB (part 1, both games) | finishes, turn 9 (`wt=9`), **13,757 s (3.82 h) wall**, 62.9M units |

* **Zero materialisations** traced in either game (no `[pb-lazy-mat]` line at all): the 8,239,796-entry list is never
  built, and no third site materialises it.
* Peak RSS of the batch **1.05 GB** (at 717 s, both games running); 0.32 GB from 1,200 s to the end while
  `7ed2e34225` ran alone. Before: 5.7-23.9 GB and an abort every time.
* The wall time is the open item in section 6: the fan is still 8.2M candidates, walked one synthesised entry at a time.

### 5.6 Goldfish identity, shared-branch tree (unpatched `1c5ab04be` vs parts 1 + 2)

`ident.json` (section 5.2) on the base and on the fix: **9 of 9 jobs, 729 of 729 games byte-identical** (`differ=0
unpaired=0`). On-demand materialisations **15,011 -> 160**: no traced site fires any more (idle append 13,990 -> 0,
put-bounce fold 176 -> 0); the 160 left are FSLineWin's ordered materialisations (beam / order oracle / fold, counted
but not traced), on small fans. Peak RSS 0.38 -> 0.37 GB.

### 5.7 Goldfish identity, control-mode tree, parts 1 + 2

`ident.json` on the frozen control-mode binary vs the control-mode tree + parts 1 and 2: **729 of 729 games
byte-identical**; materialisations 15,011 -> 160 (same split as 5.6); peak RSS 0.35 -> 0.38 GB (2-thread sampling).

### 5.8 Unit tests

Full suite on the fix (parts 1 + 2): **4,336 of 4,336 test cases, 3,687,186 assertions pass**. The three "Idle pass on
a lazy list: ..." cases run by name: 3 of 3 pass, 153 assertions.

## 6. Open items

1. **The fan's size (wall time, not memory).** `7ed2e34225` now finishes, but takes 3.82 h and 62.9M units at b20.
   For scale, the control-mode replay's Merfolk Turns jobs (10 games each) had a median of 63 s and a maximum of
   2,187 s per job. The game was not profiled; the likely cost is the Wanderwine Prophets champion axis
   (`kFanProphetsChampion`, `(width + 1)^entries - 1` clones per plan, section 2), which the scorer still walks
   entry by entry. Clamped ranks dedup only AFTER apply, so wherever the width bound exceeds the real victim count,
   many clones clamp to the same assignment (how many in this game is unmeasured). The follow-on is a sound identity
   fold on that axis: lay out only distinct effective assignments (clamp before the fan is built, not after apply), so
   the list holds what the dedup would keep anyway. That is a
   collapse of wasted search, default ON once shown sound, and is not part of this memory fix. Profile the game
   first to confirm where the 3.8 h goes.
2. **The two quarantined control-mode games** (`build/scratch/control-mode/ee_replay_v4/QUARANTINE.json`) can be
   replayed once this fix reaches `feature/control-mode`; their wall time (item 1) is the cost to plan for.
3. **Cleanup:** worktrees `.claude/worktrees/pb-lazy-mat-base` (detached `1c5ab04be`, nothing to keep) and
   `.claude/worktrees/pb-lazy-mat-ctrl` (branch `wip/pb-lazy-mat-ctrl`, an uncommitted copy of the patch on the
   control freeze) via `scripts/safe_worktree_remove.sh`.
