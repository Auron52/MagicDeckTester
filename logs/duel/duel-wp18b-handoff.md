# wp18b handoff (WP18 part B + WP19d), 2026-12-06

Branch `wip/duel-wp18b` (worktree `.claude/worktrees/duel-wp18b`, based on origin/wip/duel-wp11 4e826eb8f).
Scratch: `build/scratch/duel/wp18b/`. Briefs: `logs/duel/audit2/WP_BRIEF.md` + `PROVIDER_LANE.md` (primary checkout).

## Done (commit af33350bc, code + unit tests; NOT yet built or tested)
- R2-52/R2-53 + duel-provider.md B.2 item 3: `MillDuel` -- NeverCast -> false; LifeOnlyPhyrexianCast -> false;
  Surgical ranking reads the REAL opponent's printed list in a real duel (new `OpponentProfile::decklist`, filled in
  `DeriveOpponentProfile`; `MillProvider` got a protected virtual `SurgicalPrintedCount`, goldfish = opponentdeck list).
  "Real duel" = an opposing graveyard card / permanent numbered >= GameState::kDuelProjectionBase (mulligan rollouts
  against the goldfish pool keep the goldfish list).
- R2-54/R2-55 + B.2 item 3 + Q4 default (R2-56): `CreatureGivingDuel` -- DominanceOpponentBoard EqualRequired;
  AgeCounters EqualRequired; War-Riders not SacTutorFreeGainPut; land tutors = Orchard first + full generic list.
  Q4's other two items (Orchard gift only when tapped; War-Riders pay vs sac searched) are WP12a engine, not done.
- R2-59: `MerfolkDuel::KickedIslandizeTargets` = every land (generic set), identity-folded via
  LegendCopiesInterchangeable (same controller + name).
- R2-60: `SpiritsDuel` -- post-combat main opens on every real-duel post-combat state with the full menu.
- R2-61: `StompyDuel::UseLethalShortCircuit` -> false (StompyDuel.h only; wp16 edits StompyDuel.{h,cpp} for
  Vaultborn -> trivial merge, overlap is the header's member list).
- R2-64 (WP19d): Heliod lifelink-GRANT target searched in `CritterLifegainDuel` (real duel only). Shared-file touches:
  DecisionProvider.h (new hook `SearchesLifelinkGrantTarget`, default false), SpellEffects.h (`LifelinkGrantUsefulTargets`
  extracted from the GrantLifelink resolver + pin read of g_tap_target_pump_pin.target), TurnSolver.cpp (ModeSpec
  emission: one variant per identity class, sac_victim_id pin, equiv_tag 0; GrantLifelink added to the pin scope),
  AIEngine.cpp (pin-scope twin). Pin = FIRST activation's creature of a K block; later activations take the ranked rest.
- Unit tests: `test/unit/test_duel_wp18b.cpp` (registered in CMakeLists.txt).

## NOT done (report to parent)
- R2-64's per-life-gain-event Heliod +1/+1 COUNTER target is still a single pick: searching it needs an engine plan-level
  axis (a scripted_* pin like Plan::attack_reanimate_choice), beyond the provider lane.
- Q3 (Unexpectedly Absent in CL duel) not implemented: no WP row assigns R2-37; it needs a target pin (engine resolves
  "largest opposing nonland") and a tuck channel verb (a tuck crosses as exile today, overstating it).
- Duel-provider B.2 item 3 "Stompy decided pick -> contenders" not done (TutorCandidates is wp16's file area).

## Remaining, in order
1. Build: DONE, EXIT 0 (mtg + mtg-test at build/wt/duel-wp18b/Release/, from af33350bc). Units not yet run.
2. Units: `build/wt/duel-wp18b/Release/mtg-test -tc="WP18*,WP19d*"` then all `-tc="*uel*"`.
3. Freeze binary: `cp build/wt/duel-wp18b/Release/mtg build/scratch/duel/wp18b/bin/mtg`.
4. Identity: `build/scratch/duel/wp18b/ident_box.sh` (run_in_background; marker `wp18b/ident.DONE`), base = wp11/bin/mtg.
   Compare per-job `played avg digest units` in ident/base/batch.out vs ident/new/batch.out: must be identical
   (goldfish untouched).
5. A/B: `build/scratch/duel/wp18b/ab_loop.sh` (run_in_background; markers wp18b/ab/DONE / STOPPED). Manifest = 850
   base8 jobs (mill 100, creature_giving/merfolk/spirits/stompy/critter 150). Then
   `python3 build/scratch/duel/wp1/pair_se.py build/scratch/duel/wp18b/ab/batch.err build/scratch/duel/base8/batch.err`.
   Also compare a_cpu_ms/b_cpu_ms per deck (per-duel) -- Spirits' always-open main 2 and Stompy's cut-off may cost.
6. Mark R2-52..R2-55, R2-59..R2-61, R2-64 (and B.2 item 3 Mill/CG) DONE in docs/design/duel-audit-round2.md with
   commit + A/B numbers; commit; push wip/duel-wp18b.

## Running jobs
- Build: flock BOX.lock `./build.sh release -- --target mtg mtg-test` in the worktree, flock PID 1532990, log
  `build/scratch/duel/wp18b/build1.log`, marker `build/scratch/duel/wp18b/build1.done` ("EXIT <rc>"). Queued behind
  wp2's A/B and wp3/wp16 builds.
- Syntax check: box_lane PID 1533432 (`build/scratch/duel/wp18b/syncheck.sh`, prints FAIL <file> / SYNDONE).

## USER rulings (verbatim, from duel-audit-round2.md section 1)
1. "We will have to work on removing and editing prunes for the purposes of 1v1 play, likely in a separate provider, but
   with some code in common."
4. "I suspect there are a lot of these kind of limitations in the engine or in card implementations that do not work
   well in 1v1. We should analyze and fix all of them."
(7, wp16's: "That might make sense, but it is less obvious to me. I suppose if our opponent is known for removal and
especially the type that exiles (so that Worldspine Wurm is not so great) it would be quite good because it refills our
hand. Otherwise you probably want the immediate threat.")
Defaults used: Q1 (a) decklist profile; Q4 default (duel class only, goldfish unchanged).

## Measurements so far
None (base8 per-duel cpu, s: mill 127, CG 69, MER 92, SPI 64, STO 53, CL 121 -> A/B ~850 duels ~1 h at 24 threads).

## COMPLETED (successor agent, 2026-12-06)
- Units: WP18*/WP19d* 6/6; *uel* 86/86; full suite 4490/4490.
- Identity (wp18b/ident, base = wp11/bin/mtg): 23/23 jobs identical (played/avg/digest/units). The prepared gf.json
  had two jobs passing --depth to decks with an ENABLED value sidecar (gf_Creature_Giving, gf_Critter_Lifegain_prof),
  which aborts the batch at startup; both now omit depth (budget 10 ms, the sidecar's depth).
- A/B (wp18b/ab, 850 duels, one iteration, 24/24 workers): EE win-rate delta new - base8 (se; flips to EE / to opp):
  CG -0.007 (0.028; 8/9), CL +0.000 (150/150 identical), MER +0.013 (0.013; 3/1), MIL +0.000 (0.038; 7/7),
  SPI +0.027 (0.019; 6/2), STO +0.007 (0.015; 3/2); TOTAL +0.007 (0.008; 27/21).
- Cost (deterministic units, new/base8): CG 1.075, SPI 1.057 (digest-identical SPI games 1.128: the always-open
  post-combat menu), MIL 0.988, MER 0.998, STO 1.003, CL 1.000. cpu_ms ratios are noisy (identical CL games read 1.03/1.08).
- CL inertness checked: in B8__critter__e008_g03 under gdb, CritterLifegainDuel::SearchesLifelinkGrantTarget was
  called 683 times, all true; the search simply never left the ranked (highest-power) target in 150 duels.
