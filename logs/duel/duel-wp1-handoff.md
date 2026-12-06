# WP1 handoff (opposing-target legality helper) -- agent 1 -> successor, 2026-12-06

Brief: /workspaces/MagicDeckTester/logs/duel/audit2/WP_BRIEF.md (read it). Package: WP1 of
docs/design/duel-audit-round2.md section 5 (rows R2-1, R2-3, R2-38 target set; general fix G1).
Branch wip/duel-wp1, worktree /workspaces/MagicDeckTester/.claude/worktrees/duel-wp1, based on origin/wip/duel-audit2
(decb5b704, src tree cb4cf3339b8c). WP2 (another agent) owns duel/DuelChannel.cpp and duel/DuelRunner.cpp: WP1 does
NOT touch them (WaveTargetable / SearchFov / R2-2 / R2-4 are WP2's or later).

## Done (WIP commit on wip/duel-wp1 -- see `git log -1`; NOT yet compiled or tested)
* `OpposingUntargetable(state, q, controller)` in core/SpellEffects.h (forward-declared near EtbDestroyTargetLegal,
  defined where CtrlOppUntargetable was): opposing permanent with Keyword::Hexproof or PermanentHasShroud. It REPLACES
  CtrlOppUntargetable (no longer gated on ctrlperm::Active), so Shriekmaw / Acidic Slime, Foundation Breaker,
  Archdruid's Charm, O-Ring-class sites now apply it in a duel too. No flag (legality fix).
* Sites patched (executor + rollout twins together):
  - Searing Blood / Skred: FindBurnKillTarget. Searing Blaze: AIEngine::FindOpponentCreature + TurnSolver rollout
    Blaze loop + HasLegalCreatureTarget. Swords: FindLifegainRemovalTarget, HasOpponentCreature gate, rollout
    fallback and human default. RemovalOpponentTargetIndex, RemovalHumanLegalTargetCount (Path). AltPayloadTargetLegal.
  - Grim Lavamancer: TurnSolver enumeration + ApplyGraveyardDamageAbility legality check.
  - Ulamog cast trigger: CastTriggerTargetClasses (any opposing type). Cyclone FreeCastTakeDominated / TakeFreeCast
    count only targetable opposing permanents (R2-3).
  - Lands: Spreading Seas (LegalEnchantTargets land arm + ResolveEnchantTarget both arms); kicked Tide Shaper
    (base DecisionProvider::KickedIslandizeTargets moved from DecisionProvider.h into DecisionProviders.cpp with
    shroud/hexproof filter; Merfolk prune list; SelectIslandLandTarget gained a `controller` param, callers in
    EffectHandler.cpp and TurnSolver.cpp updated); White Orchid ResolveEtbDestroyNonbasicLandOptional; Fulminator
    (new NonbasicLandTargetLegal; AnyNonbasicLand(state, controller) -- R2-38 target set).
  - Others found by a sweep: Skateboard ResolveEtbTapMandatory, evoke liveness EvokeEntryLiveOnBoard, planeswalker
    loyalty (damage_target_creature, destroy_own_noncreature, steal_creature, elk human list) in SpellEffects and the
    TurnSolver enumeration, Chupacabra/Cathar/Abominable Treefolk resolvers, StealTargetLegal (signature now
    (state, q, controller); 5 callers updated), Ballista CollectCounterPingOffers, Rimefeather Owl IceCounter,
    Crackle order, Soulfire count/order, kTrickOpponentTarget (enumeration + ResolveSoloTargetTrick), Unexpectedly
    Absent (AIEngine + rollout + human retarget), Jitte -1/-1 (enumeration + ApplyJitteMode in SpellEffects.cpp),
    DamageReflection LegalReflectTargets, main.cpp human lists, Terastodon human list.
* Not changed (noted): own-side shroud gaps (Soulfire own order, Heliod lifelink human list), incinerator has_target
  probe gate (resolution already checks), protection from colours (not modelled anywhere; R2-4 is channel work).
* New unit tests: test/unit/test_duel_targets.cpp (registered in CMakeLists.txt after test_duel.cpp). Not yet compiled.

## Remaining, in order
1. Build: a lane build was queued (`box_lane.sh --slots 2 -- env -C <wt> ./build.sh -- --target mtg`, pid 1449442,
   log /workspaces/MagicDeckTester/build/scratch/duel/wp1/build_new1.log, ends with `rc=N`). It was still waiting for
   lane slots at handoff. UPDATE: that queued build ended rc=143 (SIGTERM, killed before compiling anything) --
   re-launch it. Fix any compile errors. Then build mtg-test the same way and run the unit tests
   (test_duel_targets cases are named "WP1 ..."; plus test_duel). Tests were written blind: adjust if an expectation
   is wrong for a non-WP1 reason (e.g. the Lavamancer fuel spec or a provider pick), never weaken a legality check.
2. Freeze the binary: `cp <wt>/build/Release/mtg /workspaces/MagicDeckTester/build/scratch/duel/wp1/bin/mtg`
   (mkdir bin first).
3. Identity: `bash /workspaces/MagicDeckTester/build/scratch/duel/wp1/ident.sh` (run_in_background; marker
   wp1/ident.DONE). Base = frozen /workspaces/MagicDeckTester/build/frozen/duel/cb4cf3339b8c/mtg; manifest
   wp1/ident/gf.json = s11 gf.json (5 control + 7 goldfish) + goldfish for Spirits, Cyclone, LFE, AL, CL, PD, 1DB, MRW.
   Compare wp1/ident/base/*.wins vs new/*.wins byte-for-byte (and batch.err digest lines). Expect identical: no
   goldfish opponent permanent carries hexproof/shroud; control mode already applied the same test.
4. Duel A/B new arm: `nohup bash /workspaces/MagicDeckTester/build/scratch/duel/wp1/ab_loop.sh` (queues on BOX.lock
   behind base8; markers wp1/ab/DONE / STOPPED). Manifest wp1/ab/manifest.json = first 90 base8 pairs of each of
   antilife, burn, critter, cyclone, elementals, merfolk, modernrwburn, onedropburn, pd, spirits (900 jobs, same names
   and seeds as base8). OLD arm = base8 (coordinator: do NOT re-run it; binary frozen/duel/cb4cf3339b8c; results in
   build/scratch/duel/base8/batch.err or batch.err.iter*; DONE marker base8/DONE). Pair by job name with
   build/scratch/duel/s14/cmp.py (`cmp.py <new batch.err> <base8 batch.err files...>`); report per-deck EE win-rate
   paired delta with se and sign counts (to_ee / to_opp). Do not use a_cpu_ms/b_cpu_ms for cost.
5. Commit, push `git -C <wt> push -u origin wip/duel-wp1` (never another branch). Update docs/design/duel-audit-round2.md:
   mark R2-1, R2-3, R2-38 (target set) DONE with the commit hash and the A/B result.
6. Final report to parent <= 15 lines.

## USER rulings (verbatim, from duel-audit-round2.md section 1, those touching WP1)
* "I suspect there are a lot of these kind of limitations in the engine or in card implementations that do not work
  well in 1v1. We should analyze and fix all of them."
* Brief: "Legality fixes are not lossy, so no flag."

## Measurements so far
None (nothing compiled yet).

## Completed by the successor (2026-12-06 ~06:55 UTC)
Compile fixes f4c250489; units 4487/4487; identity (wp1/ident_box.sh, BOX.lock) 20 jobs byte-identical; A/B new arm
wp1/ab DONE: 897/900 identical vs base8, MER +1, MRW -1, net 0. R2-1 / R2-3 / R2-38 (target set) marked DONE in
docs/design/duel-audit-round2.md. Nothing running.
