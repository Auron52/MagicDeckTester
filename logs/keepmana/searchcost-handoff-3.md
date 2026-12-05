# Keep Mana search-cost agent #3 -- HANDOFF 3 (2026-12-05)

Read first: `searchcost-handoff-2.md`, `searchcost-3-addendum.md`, `searchcost-brief.md` (all in this dir), CLAUDE.md,
`.claude/skills/coding-conventions.md`. Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana-search`,
LOCAL branch `keepmana-search`. NEVER push. CORES 1,2,3 ONLY (`taskset -c 1,2,3`, `--threads 3`, `MTG_BUILD_JOBS=3`);
no `nice`, no `timeout`, no `pkill -f`, no `cd` in compound commands, no `rm -rf`. Scratch:
`/workspaces/MagicDeckTester2/build/scratch/kmsearch3/`.

## Commits
- `c3622f2db` WIP (on top of 6092293f1): ALL of A-D in ONE commit. **NOT YET COMPILED** when committed (the build
  below was still running) -- the code is consistent and was written carefully, but expect possible compile errors.
  Before landing, split it into: (1) generic fixed pick, (2) KeepMana opt-in, (3) redundant-legend fold, (4) tests.
  A hunk splitter is ready: `build/scratch/kmsearch3/tools/split.py <full.diff> --list` lists hunks;
  `split.py full.diff out.patch "0:0,0:1,..." [drop_regex]` writes a patch of chosen hunks (drop_regex removes '+'
  lines, e.g. `DUP_LEGEND_INERT` to keep that heurarm slot out of commit 2); then `git apply --cached out.patch`.
  Make the diff with `git diff 6092293f1 c3622f2db`.

## Running job
- Build: `MTG_BUILD_JOBS=3 taskset -c 1,2,3 ./build.sh release -- --target mtg-test mtg`, started detached
  (setsid nohup), PIDs 1441496 (wrapper bash) / 1441497 (build.sh). Log `build/scratch/kmsearch3/build.log`,
  DONE marker `build/scratch/kmsearch3/BUILD_DONE` (holds the exit code). Builds into the worktree's
  `build/Release` (symlink to `/workspaces/MagicDeckTester2/build/wt/keepmana-search`). Wait on the marker only.

## What was built (code map)
A. **Ulamog fixed target pick** (USER-approved lossy provider prune, default ON for Keep Mana):
   - `src/ai/DecisionProvider.h`: new virtuals `CastTriggerTargetFixedPick()` (base false, no state read) and
     `CastTriggerTargetFixedOrder(s, controller, destroy, class_reps)`; the "ORDER ONLY" contract comment of
     `CastTriggerTargetOrder` amended (the fixed pick is the one licensed restriction).
   - `src/ai/DecisionProviders.cpp`: `DecisionProvider::CastTriggerTargetFixedOrder` (generic, param-driven, before
     `UntapPumpTargetOrder`): tier 0 opponent (power asc); 1 destroy -> our indestructible; 2 useless: a
     `kruphix_banks_mana` permanent other than the kept bank (kept = no_max_hand_size/creature, else oldest), then
     Exploration (`static_extra_land_drops`) with no land in hand; 3 lands: non-utility first (utility =
     tap_tutor_put_to_hand / reduces_spell_subtype / fetch_land_types / land_search_count), then produces_amount asc,
     colours asc, tapped first; 4 forced: other (e.g. Exploration with a land in hand), kept bank, Omnath
     (retains_unspent_green_mana), untappers (each_upkeep_untap_all / end_step_untap_lands), creatures by power.
   - `src/core/SpellEffects.h`: `CastTriggerTargetFixedPickLive(state, untap_pump)` (false in human play / with the
     board-click chooser / for Raggadragga); `CastTriggerTargetClasses` uses the fixed order when live;
     `ChooseCastTriggerTargets` uses rank 0 when live, ignoring any pin.
   - `src/ai/TurnSolver.cpp` `AppendSubdecisionAxes` CTT axis: `if (n_max > 0 && CastTriggerTargetFixedPickLive(...))
     n_max = 0;` -> width 1, no `cast_trigger_target_choice` clones.
   - KeepMana opt-in (own small section at the END of the KeepMana code in DecisionProviders.cpp, after
     `RestrictedSecondMainAdmits`; decl in `DecisionProviders.h` KeepManaProvider + `keepmanaprune::UlamogFixedTargetOn`):
     `MTG_KEEPMANA_ULAMOG_FIXED_TARGET`, heurarm slot `KEEPMANA_ULAMOG_FIXED_TARGET` (HeuristicArm.h), DEFAULT ON.
     (Sibling m2 #3 edits the discard-bucket section; mine is elsewhere, but the heurarm enum/table may conflict.)
B. **No second Ulamog**: ALREADY in effect before this work -- the existing `DecisionProvider::OfferDuplicateLegendCast`
   (MTG_PRUNE_DUP_LEGEND, template whitelist: Ulamog CH is `vanilla_creature`, no cast-upside veto) prunes it; the new
   fold (C) also covers it and adds the same-turn half. Emrakul (extra turn) / Kozilek (draw 4) stay offered.
C. **Redundant-legend fold** (sound, DEFAULT ON, `MTG_DUP_LEGEND_INERT`, heurarm `DUP_LEGEND_INERT`):
   - `src/cards/CardDatabase.h/.cpp`: load-derived bytes `CardDefinition::dup_legend_inert` / `watch_free` from
     `DupLegendBytesFromJson` (reviewed key / template / keyword whitelists, fail closed). In cards.json only Keep
     Mana's pool is all watch_free (checked by a python mirror); inert legends: Kruphix, Omnath LoM, Ulamog CH (+ Questing
     Beast, Atsushi, Linvala, Cosmic Spider-Man, whose decks' pools are not watch_free -> no other deck moves).
   - `src/ai/DecisionProviders.cpp`: `DuplicateLegendInertOn()`, `DuplicateLegendCastDominated(s, controller, def)`
     (pool scan of every zone; soundness comment incl. the Emrakul graveyard-shuffle coupling argument), called at the
     top of `OfferDuplicateLegendCast` (battlefield half). Decls at the end of `DecisionProvider.h`.
   - `src/ai/TurnSolver.cpp` `CollectActions`: same-turn half -- with two hand copies (none in play), only the first
     non-staged hand copy is offered a cast.
D. **Unit cases**: appended to `test/unit/test_keep_mana_search_prunes.cpp` (8 new TEST_CASEs: routing/slot, opponent
   pick ignores pins, axis width 1 vs >=2 off, forced own-side ranking with exact class-front order, board-click chooser
   sees all, card bytes, no 2nd Kruphix/Omnath/Ulamog but Emrakul/Kozilek offered + fail-closed with Enchantress's
   Presence in library, hand-dup only first copy). UNTESTED: one risk is whether CollectActions already emits casts for
   only one of two identical hand copies (then the hand-dup test's Emrakul `size()==2` / arm-off Omnath `size()==2`
   expectations need adjusting).

## Remaining steps, in order
1. DONE: the build FINISHED with exit 0 (BUILD_DONE = 0): `c3622f2db` COMPILES (mtg + mtg-test, Release, 414/414).
2. Units: `taskset -c 1,2,3 scripts/unit_par.sh build/Release/mtg-test 3` (cwd = keepmana-search worktree). Fix tests.
3. `test/scenarios.sh` (prior: 698 passed).
4. Pooled A/B + gate batch (ONE batch; manifest DRAFTED at `build/scratch/kmsearch3/ab/ab.json`): held-out seeds
   std d5 b20 120 g @731000, 2HG d5 b20 60 g @732000, d3 b10 120 g @733000 (ignore_play_profile), each off/on arm via
   per-job flags `MTG_KEEPMANA_ULAMOG_FIXED_TARGET` + `MTG_DUP_LEGEND_INERT`; plus the gate4 rows `gate_km_*` and
   `gate_hinata_*` (flags stripped = defaults ON). Est ~95 min on 3 cores. Run with cwd = keepmana-search root:
   `MTG_PGO=0 taskset -c 1,2,3 build/Release/mtg --batch <ab.json> --threads 3 --game-log-dir <dir>` via setsid nohup +
   DONE marker. Only Keep Mana moves (Gods has 1 Kruphix; Blood Sun / Extra Turns / Cyclone pools are not watch_free and
   do not opt in to A). Report paired avg win turn (unwon = 9; `.wins` files: `<idx> <turn|-1> <digest>`), units, and
   every slower game re-run single-game at `depth 8, budget_ms 0` (manifest shape:
   `{"name":..,"deck":..,"profile":..,"games":1,"seed":BASE+i,"game_index":i,"depth":8,"budget_ms":0}`, plus the
   arm's flags and the shape's starting_life/opponent_heads).
   Gate ratio: per shape ms/game pooled over seeds, KM worst / Hinata worst (gate4 base: KM 2HG d5 26,826 ms/g vs Hinata
   std d5 8,694 -> 3.09x). Note main-2 tail / bucket changes are not on this branch.
5. Smoke: `MTG_PGO=0 THREADS=3 taskset -c 1,2,3 bash test/regression.sh --smoke` (~2 h). Known pre-existing movers: 4
   Gods rows (gods_smoke_d0/d3/d5_s1001, gods2hg_smoke_d5_s1001) + cyclone_smoke_d5_s1001. Expect nothing else
   (Keep Mana not in the suite); explain any other mover.
6. Split the WIP commit (above), update `docs/design/keepmana-search-cost.md` with the measurement, short report.
7. If context allows: per-node profile; Myriad two-ability fold (handoff-2 "Remaining steps" 2-3).
- Report to the USER: the ranking used (A), so they can amend it; the forced own-side frequency (handoff-2: 2 of 11
  real-game casts were forced, both after an Emrakul annihilator cleared the opponent); that B was already pruned.

## USER rulings (verbatim)
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*
- *"We should not be changing the mulligans in order to get it below the gate."*
- *"That also sounds like the same kind of deal. It is a change meant to cheat the gate rather than optimize play."*
- *"We don't need to optimize mulligans. That is what the mulligan profile does."*
- *"Or rather than optimize to reduce its cost by making it weaker."*
- *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps everywhere.
  What I don't want to do are changes that only impact the performance before the mulligan profile. That is what I
  consider cheating the gate."*
- *"Essentially those changes do not help mulligan profile generation or the search after, so they are completely
  useless."* / *"All they do is make it look like the deck is faster than it actually is."*
- *"1. Yes, that makes sense to me. There is nothing on our end that we want to remove. Also, I don't believe we really
  care what it hits on the opponent's side so we should just choose 2 permanents and call it a day."*
- *"2. Fixed seems fine as well, but we should work on a good heuristic for this. We might need to be careful of
  exiling too many lands as that greatly decreases our ability to store mana. Preferably we would target useless
  effects like extra store mana cards first."*
- *"That order is probably okay. Realistically we won't need to exile most of those essentially ever, especially as we
  should never cast the second Ulamog."*
- *"We should do the search work first anyway. Let's try to get it under 3x as that shouldn't require much."*
- On the start-gate overrun: *"We could look into it for sure once we are done with other changes."* (do NOT touch the
  overrun gate)
- *"Naturally if there is a tradeoff we will need to go through those details."* (report any tradeoff per game)

## Measurements so far
None new (nothing run yet on c3622f2db). Prior probe (handoff-2): opponent-only CTT probe cut 2HG d5 units -31.1%
(real-game -50.7%), std d5 -7.0%; the fixed pick removes the rest of the fan.
