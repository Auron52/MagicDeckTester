# set7 review fixes, group `exec` (branch `wip/s7fix-exec`, off `origin/wip/duel-fetchfix` 4ed09bb76)

Inference only. The changed files were syntax-checked (`g++ -fsyntax-only` with the ctl-int11 compile flags,
`logs/duel/s7fix-exec-syntax.sh`). Nothing was built or run. The parent's combined build has to run
`test/unit/test_s7fix_exec.cpp` and the repros below.

## 1. Defect 2c: the executor idles on an unexecutable plan (TOP PRIORITY)

**Cases.** S7__MBurn__Cyclone__02 seq 34 (r3 T3) and seq 51 (r4 T4), Cyclone-MBurn.md. Seq 69 (r5 T5) is probably the
same mechanism.

**Mechanism (static reading, not run).**
- The NC-K vote (AIEngine.cpp, the `s_nck > 1` block) PLAYED `{land= + Seething Song + Brainsurge + Ponder}`. That plan
  was scored in sampled worlds. On the real 2-land board it cannot be paid: Song costs {2}{R} and Brainsurge {2}{U}.
  Its root lines are `[bp child]` continuations, so under blind mode `CommittedPlanReplaysRecords` is false and the
  executor takes the uncommitted path (`fd_plan_committed = false`).
- On that path an UNPAID cantrip still armed the draw breakpoint. The arm condition was
  `cast_paid || !ExecFailedCastNoResolve()`, and the lever `MTG_EXEC_FAILED_CAST_NO_RESOLVE` defaults OFF.
  `resolve_draw_breakpoint(0)` then re-solves over what the draw brought, which here is nothing. Right after it,
  `(cast_paid || (!fd_plan_committed && !ExecFailedCastNoResolve())) && equip_bp_truncates(...)` truncated the plan
  (`bp_trunc_exec = true; break`). So the payable Ponder, later in the list, was never cast.
- The rollout twin (`ApplyPlanDirect`'s `apply_one`) returns on a failed payment BEFORE it arms anything. The line
  that was scored is therefore "Ponder only", while the executor played "nothing".
- The plan's land was `(defer)`, decided as empty. Nothing re-decided it once the plan collapsed, so the Myriad
  Landscape drop at seq 51 was lost too.
- `GameEngine::MainPhase` under `nc_redraw` overwrote `TakeTurn`'s return value with the unknown-draw count. Any
  "re-enter this phase" request from the executor was therefore lost in a duel.

**Fix (commit 657b1b93a, refactored in the item-3 commit into `src/ai/ExecDropResolve.h`).** The fix is scoped to a
duel side's REAL turn at search depth > 0 (`m_window_resolve_live && m_lookahead_depth > 0`). Goldfish and rollouts are
byte-identical.
- An unpaid cast is a DROP. It arms no draw breakpoint, no breakpoint truncation and no staging break: the
  `unpaid_resolves()` lambda replaces the 8 `!ExecFailedCastNoResolve()` sites in `TakeTurn`, and
  `stage_draw_break` is gated on `cast_paid || !exec_unpaid_is_drop`. The rest of the plan keeps executing, so Ponder
  is cast. This matches what `apply_one` scored.
- After the pass, if a declared cast was dropped (`m_real_drop_this_pass`), `TakeTurn` sets `m_drop_resolve`, clears
  the committed line and returns true. `GameEngine::MainPhase` honours `DropReSolveRequested()` like
  `WindowReSolveRequested()`, under `nc_redraw` too. The phase is then searched again from a fresh root on the real
  board. The idle pass is offered at that root, and an open land drop is decided again (the executor's `fold_land`
  plays a land before the casts, so the land never depends on a later cast).
- Termination (`execdrop::AfterDrop`). The pass is stamped before and after it runs (`execdrop::ProgressStamp`: zone
  sizes, cast/land counters, tapped permanents, floating mana, lives).
  - If the pass realised NOTHING, its root plan's `nck::RootKey` goes into `m_unexec_keys`. That list is excluded at
    the re-solve's full-line root (`nck::FilterScope` exclusion), in the NC-K completeness rounds, and in the NC-K
    aggregation.
  - If an already-excluded plan fails again with no progress (the fallback `SolveWithLookahead` reads no root filter,
    so it can re-pick one), the re-solves end.
  - So every request either follows real progress or excludes one more plan, and GameEngine's `window_reentries`
    bounds the passes as well.
  - Each decision prints one stderr line:
    `[exec-drop] seed=.. T.. pre=.. progress=.. excluded=.. resolve=.. {key} job=..`.

**Classification.** This is a PLAY CHANGE on duel real turns: a correctness/completeness defect (the side idled through
a phase; "do nothing" was chosen by no search). It is not a lever, it has no flag, and it is default ON. It removes no
line from any search. The exclusion only removes a root plan the real board has just proven it cannot execute from
this exact position.

**Unit tests** (`test/unit/test_s7fix_exec.cpp`, registered in CMakeLists.txt): the progress stamp sees each kind of
pass effect (land drop, a tap alone, a cast, floating mana) and separates main 1 from main 2. `AfterDrop` behaves as
follows:
- progress: re-solve, nothing excluded;
- no progress: exclude once, and the exclusion survives the re-solve's top-of-pass reset;
- a second unexecutable plan is excluded too;
- the same plan failing again stops the loop;
- a different position clears the list;
- at most 1 request for a repeated identical failure.

A `TakeTurn`-level fixture is NOT included. The unpayable plan comes only from NC-K world sampling: a search on the real
board picks a payable plan, so no fixture reaches the bug without the vote. The repro below is the end-to-end check.

**Repro the build must confirm.** S7__MBurn__Cyclone__02, B side (Cyclone), seed 10200093, gi 9792.
- r3 T3 (seq 34): `[exec-drop] ... resolve=1` on stderr. After that, Ponder or Brainstorm is cast. A Remand may still
  be held.
- r4 T4 (seq 51): Myriad Landscape is played, and Cyclone is not discarded to hand size unless the re-solve chose that.
- r5 T5 (seq 69): after Song resolves and Brainsurge fails on a red-only float, the re-solve runs on RRRRR. If
  Unpredictable Cyclone is castable then, the search can now find it.
- Expected seqs to move: 34, 51, 69 and everything after them in that game.
- Also check that `[exec-drop]` lines appear only in duel games (none in a goldfish smoke run).

**Seen but not changed.** At seq 51 the review records `<pass>` as "dropped: not playable on every world" in the
vote. The idle pass must always be offered at a search root (CLAUDE.md "DO NOTHING MORE"). After this fix the re-solve
root offers it again. But the vote dropping `<pass>` is its own question for the vote owner: probably the `<pass>` key
carries a land choice that differs per world. Worth checking in the repro's `[nc-k]` lines.

## 2. Rules bug: Utopia Sprawl survives Spreading Seas (CR 303.4d / 704.5m)

**Case.** S7__Merfolk__EE__02 seq 73-77 (EE-Merfolk.md, game 6). Merfolk's Seas enchanted EE's Temple Garden #41,
which held both Sprawls. EE answered with Force of Vigor on the Seas. Both Sprawls stayed attached through seq 87.

**Mechanism.**
- `SweepOrphanedAuras` (SpellEffects.h) already checks the "Enchant Forest" legality (WP8 R2-20). But it SKIPS every
  `def_absent` projection, and in the caster's (Merfolk's) state the Sprawls are projections "Utopia Sprawl (opp)".
- The sweep also runs only at checkpoints: turn start, combat start, and when DuelChannel applies an `Island` message.
- The Seas resolved in Merfolk's state. EE's after-cast window then removed the Seas before the end-of-turn Diff, so
  no Island message ever reached EE, and EE's real Sprawls were never checked.
- Wild Growth ("Enchant land") is unaffected: an Island is still a land.

**Fix.**
- `ProjectedLandAuraOnIllegalHost` reads a projected Aura's enchant restriction off its printed card by name (it is
  public). `SweepOrphanedAuras` now removes such a projection when its land is no longer a legal host. It records
  `NoteDuelLeave(Sba)`, so `Diff` sends `Dies` and the owner's state moves its real Aura to the graveyard.
- `SweepAurasAfterLandTypeChange(state, params)` runs the sweep right after a land-type-changing permanent attaches or
  enters (`land_aura_sets_island`, `kicked_etb_target_land_island`, `nonbasic_lands_are_islands`). That is the moment
  of the change, before any player gets priority (CR 704.3), so before the after-cast window.
  - Executor sites: `EffectHandler::ResolveImpl`'s Aura attach (after `PerformLightPawsAttach`) and
    `EffectHandler::EnterBattlefield` (after the push).
  - Rollout twins: `ApplyPlanDirect`'s `apply_one` Aura attach and creature-enter branch. The two worlds stay in
    lockstep.
- Checked the other small-set Auras. Wild Growth stays (Enchant land). Merfolk's Tide Shaper (kicked islandize) and
  Spreading Seas are the only land-type changers. Stompy, Cyclone and MBurn have no land Auras.

**Classification.** This is a RULES CORRECTNESS fix and a PLAY CHANGE, with no flag. It moves duels where Seas or a
kicked Tide Shaper meets a Sprawl (EE vs Merfolk). It is one param test for every other permanent, so goldfish decks
without these cards are byte-identical. Goldfish Merfolk lists have no Sprawl, so their sweep finds nothing to move.

**Unit tests** (`test_s7fix_exec.cpp`):
- `ParamsChangeLandTypes` is true for Seas and false for Wild Growth, Sprawl and Ponder.
- Projected case: Seas on the projected Garden kills the projected Sprawl and keeps the projected Wild Growth and the
  Garden. With the Seas then removed (FoV), `Diff` still sends `Dies` for #4, and `Apply` puts EE's real Sprawl in
  the graveyard.
- Own-state case: the immediate sweep removes the Sprawl and keeps the Seas.

**Repro.** S7__Merfolk__EE__02 (gi 9712). At seq 73-77, when the Seas resolves on 700041, Merfolk's view drops both
projected Sprawls, and at the sync EE's Sprawls 45 and 48 are in EE's graveyard. EE's FoV choice may change (the
Sprawls are already gone), so every later seq can move.

## 3. Log gap: Parallax Wave's fading sacrifice and the returns write no step

**Case.** S7__Merfolk__EE__02 seq 84-88 (r6 T6, EE's upkeep). The Wave vanishes between seq 84 and 87, and the four
returned Merfolk show up only as a SYNC at seq 88.

**Mechanism.** `PerformUpkeepFading` (SpellEffects.h) emits only a play-event-sink line. It calls
`FireLeavesBattlefieldTriggers` -> `ReturnExiledUntilLeaves`, which also logs nothing to the GameLogger. The upkeep is
already an "UPKEEP" off-phase on a traced duel side (`UpkeepOffPhase`, GameEngine.cpp), so it records only what is
logged to it.

**Fix.** In `GameEngine::UpkeepTail`, only while `m_logger->InOffPhase()` (a traced duel side), the fading sources
are snapshotted around `PerformUpkeepFading`. Then one ABILITY step is written per event:
- `fading: remove a fade counter (N left)`;
- `fading: no fade counter left -- sacrificed`;
- `returns to the battlefield (<Wave> left)` for each card that entered during fading.

Every step is written with `fold_digest=false` under `GameLogger::LogOnly`.

**Classification.** VIEWER DATA ONLY. There is no play change and the digest is unchanged: the off-phase plus LogOnly
fold nothing, and goldfish or untraced games never open the off-phase, so they take the unchanged `else` branch.

**Unit test.** None. The code lives in `GameEngine::UpkeepTail` and needs a full traced duel engine. The repro is the
check: S7__Merfolk__EE__02 seq 84-88, where EE's T6 UPKEEP off-phase should now hold "Parallax Wave: fading: no fade
counter left -- sacrificed" and four "returns to the battlefield (Parallax Wave left)" steps before the SYNC. The
fade-counter removals at earlier upkeeps should also appear (EE's T5 upkeep: "(0 left)").
