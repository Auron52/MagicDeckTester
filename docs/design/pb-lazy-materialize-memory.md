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

(filled in below)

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

## 6. Open items
