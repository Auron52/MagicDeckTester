# WP10e handoff (EE's Parallax Wave + Opalescence loop sweep in every opponent-turn window, EtbTrigger window, own-turn macro)

Agent for parent session 9343bb0f, 2026-12-09. I stopped at the parent's request at about 290K context.
Worktree `.claude/worktrees/duel-wp10e`, branch `wip/duel-wp10e`, based on wip/duel-wp10b 8f9ed2ed1 (LOCAL commit; not
on origin when I started). Scratch: `build/scratch/duel/wp10e/`. WP9b (WaveLoopNeed) is NOT merged; not needed here.

## 1. Done

All code is in ONE WIP commit on wip/duel-wp10e (see `git -C <wt> log -1`; the hash is in the parent report). It is NOT
built yet. A syntax-only compile ran (`build/scratch/duel/wp10e/syncheck.py`, log `syncheck1.log`; result recorded in
section 4). TurnSolver.cpp and SpellEffects.h users were not syntax-checked separately (TurnSolver is too big for the
check; the full build will catch them).

Files:
* `src/core/DuelResponseHooks.h`: new `Window::EtbTrigger` (kWindowCount 6, name "etb-trigger"), with the doc of its
  semantics; `WindowSite::after_resolve` (out); `duelhook::AfterResolve` + `thread_local t_after_resolve`.
* `src/core/GameEngine.cpp` (ResolveStack): after the AfterCast window, for a spell whose def has `self_etb_trigger` and
  is a creature, opens the EtbTrigger window (site.spell = the entry); a chosen `after_resolve` is installed in
  `t_after_resolve` keyed by the spell's card number and run right after `EffectHandler::Resolve` (so after the creature
  entered and its inline ETB resolved).
* `src/cards/CardDatabase.{h,cpp}`: `CardDefinition::self_etb_trigger`, derived at load from raw parameter keys (`etb_*`
  minus replacements/as-enters choices/`etb_other_*`/`etb_created_token_*`, plus self-inclusive watchers
  dragon_ping_on_enter, land_search_on_enter_or_attack, hone_counters_on_enter_or_attack, enters_look_top_land_or_hand,
  creature_enters_includes_self, etb_token_includes_self). The engine never reads oracle text.
* `src/ai/duel/DuelResponse.h`: `Option::after_resolve`, `Option::wins_ties`, `Option::remap_spell_targets`.
* `src/duel/DuelChannel.{h,cpp}` SearchResponse: new arg `wins_ties(y)`; a flagged option takes a TIE from pass and from
  unflagged options; never demoted by race_ties. Pass is still always scored.
* `src/duel/DuelRunner.cpp` GenericWindow: EtbTrigger continuation = AfterCast's (push the spell back, resume);
  `resolve_stack_first` for it too; probe after-resolve via `RespCtx::probe_after`, installed as `t_after_resolve` on the
  FovForecast X thread around ResolveStackForDuelWindow + PlayOutFrom; real path sets `site.after_resolve`; spell target
  REMAP by card number when the chosen option sets `remap_spell_targets` (probe: in cont; real: const_cast on
  site.spell, which is ResolveStack's local non-const entry).
* `src/ai/duel/EnchantedEveningDuel.cpp` ("WP10e" block, both USER quotes in the comment): `LoopLive` (own state minus
  permanents whose projection left the active battlefield; Opalescence + creature Wave + counters >= enablers+1),
  `LoopTargets`, `ActiveLoopSweep` (exile their targetable creatures for good, blink Wave+enablers via ActiveWaveSeq,
  repeat up to 8 cycles if the blink returned creatures), `LoopSweepOption` (first in the menu, wins_ties; windows:
  BeginCombat, AfterAttackers, AfterBlockers, AfterCast, EtbTrigger; NOT EndStep = WP9 SweepWindow; pay = own-state
  OwnWaveSeq blink; EtbTrigger: after_resolve exiles the entrant unless hexproof). Spell targets: all removed ->
  Counter::Graveyard (AfterCast only); none removed -> remap; partly -> no option. `DuelResponseWindows` adds the five
  windows when the loop is live. BeginCombat/EtbTrigger return after the loop option (WP10b offers nothing there).
* `src/core/SpellEffects.h`: own-turn MACRO. `kWaveLoopSweepPin` (-0x5753); `ResolveFadeExileCreature` with the pin runs
  `PerformWaveOpalSweep(state, "our main phase")` (play-event label now takes `when`, default "opponent's end step");
  the perm-ability legality check accepts the pin iff `WaveLoopSweepOffered`; `WaveLoopSweepOffered(state, ctrl, src)`
  = deck flag, ctrl active, a targetable opponent creature that is a DUEL PROJECTION (>= kDuelProjectionBase; keeps
  goldfish/control byte-identical by validity), Opalescence, and src is the first loop-legal Wave.
* `src/ai/TurnSolver.cpp` CollectActions Parallax Wave block: emits the macro action (sac_victim_id = pin) FIRST among
  the Wave's actions (not in human play).
* Tests: new `test/unit/test_duel_wp10e.cpp` (7 cases, registered in CMakeLists.txt): sweep first in every window and
  not at end step; no loop / Opal gone / no creature -> no option, window mask; target handling (Fists of Flame at their
  creature -> Graveyard; Bolt at our Exploration -> remap; Bolt at our Wave -> Graveyard); EtbTrigger after_resolve +
  self_etb_trigger flags; SearchResponse tie order + pass scored; engine order AfterCast -> EtbTrigger -> after_resolve
  after the Finks lifegain (life 22) and none for Goblin Guide; own-turn macro offered only vs a projection and only on
  our turn, and sweeps. `test_duel_wp10b.cpp` updated: lord test expects 2 options (loop first), windows test expects
  the two new bits with the loop live (and WP10b's mask without Opalescence).

## 2. Remaining, in order

1. Fix anything the syntax check flagged (section 4), then the full build under BOX.lock:
   `flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock env -C <wt> ./build.sh release -- --target mtg mtg-test`
   (log in build/scratch/duel/wp10e/build1.log). Copy build/Release/{mtg,mtg-test} to build/scratch/duel/wp10e/bin/.
2. Units: `-tc="Duel WP10e*"` and `-tc="Duel WP10b*"` first, then the full mtg-test, in
   `bash scripts/box_lane.sh --slots 2 -- ...`. Likely fragile: the engine-order test (bare state ResolveStack of
   Kitchen Finks; life 22 assumes etb_self_lifegain resolves inline), the SearchResponse test (Determinise on a bare
   state), CheckSwept on the AfterBlockers window (blocks rows of size 1).
3. Identity (23 goldfish/control jobs): copy build/scratch/duel/wp10a/ident.sh part A with BIN = wp10e/bin/mtg, OLD =
   wp9/identity/new, cards base9/cards.json. Must be byte-identical. Also optionally the MTG_DUEL_WINDOW_PROBE run on
   non-EE duels.
4. A/B: `bash build/scratch/duel/wp10e/ab.sh new build/scratch/duel/wp10e/bin/mtg` (written; 840 jobs =
   wp9/ab/manifest.json minus Breaching, manifest at wp10e/ab/manifest.json; pairs vs wp10b/ab_new/batch.err with
   wp1/pair_se.py -> ab_new/paired_vs_wp10b.txt; markers ab_new/DONE|STOPPED). Per-deck table: wp9b/perdeck.py.
   New decks: gauntlet_v2/screen_new_manifest.json (360 jobs, 6 new decks) has only a WP10a baseline in progress
   (gauntlet_v2/wp10a, chain.sh, chain.pid) -- no WP10b baseline. Default taken: include them paired vs WP10a and say
   it measures WP10b+WP10e together.
5. Replay + attribute every flipped game (pattern wp9/replay/{mkmanifest.py,run.sh,attribute.py}; old = wp10b/bin/mtg;
   look for `window <name>: Parallax Wave + Opalescence loop ...` lines and "Opalescence (our main phase)" events).
6. READY: build/scratch/duel/wp10e/READY.txt (binary, sha256, commit, `git rev-parse HEAD:src`, cards, manifest, units,
   identity). Push wip/duel-wp10e only.
7. Report: commits; per-window EE behaviour; per-deck table vs WP10b with flips; open questions.

## 3. Design decisions (state them in the report)

* TIE ORDER: the loop sweep wins ties against pass and every other option (Option::wins_ties); a strictly better pass or
  option still wins. In TurnSolver (own turn) the macro is enumerated first among the Wave's actions; TurnSolver's own
  tie handling otherwise applies.
* EtbTrigger is opened BEFORE the creature spell resolves (the engine resolves ETBs inline): an option's `resolve` acts
  on the board the creature enters, its `after_resolve` on the creature after its trigger resolved (LKI equivalence).
  Simplification: watchers ("whenever another creature enters") of creatures the response removes do not trigger; a
  counting ETB counts the entrant itself. Only creatures with their own ETB open it; others are swept at EE's next
  window (next spell's after-cast -- after its costs, as the USER said; begin combat; after attackers; end step).
* No-slip check (coordinator's ask): a creature entering in main 1 is swept at the next spell's after-cast or at begin
  combat, before attackers; tokens entering attacking are swept at after-attackers; main 2 entrants at the end step.
  Remaining gap: activated abilities of the active side (no window, R2-13) and a haste creature tapping for a non-stack
  ability before EE's next priority (rules-correct: EE had no priority).
* A spell partly targeting what the loop removes gets no sweep option in that window (index-based targets).
* Own turn: macro, duel only by validity (projection targets); the existing single Wave activations stay searched.

## 4. Running jobs / syntax check

* Syntax check DONE: `build/scratch/duel/wp10e/syncheck1.log` -- rc=0 for GameEngine.cpp, DuelChannel.cpp,
  DuelRunner.cpp, EnchantedEveningDuel.cpp, CardDatabase.cpp, test_duel_wp10e.cpp. test_duel_wp10b.cpp was NOT checked
  (no compile-db alias); TurnSolver.cpp not checked. The full build is the next step.
* Nothing else of mine is running. Other sessions' jobs: gauntlet_v2 chain (BOX.lock), a duel-viewer-ui build.

## 5. USER rulings (verbatim)

* USER 2026-12-09: "Are we not sweeping at their attack step? That was one of the ideas. End of our turn is not a
  complete waste, but not as crucial. The more likely problem case would be if they played creatures that play off each
  other. In that case, we may want to sweep in response. In theory we could just do that. Eliminate creatures as the
  next step we can exile them. To be clear, this does not allow us to eliminate a cost reducer before the cost reduction
  for the next spell has occurred, but it does let us prevent extra powerful ETBs that depend on the other creatures."
* USER 2026-12-09: "So yeah, it actually might make sense to immediately sweep once the combo is active and prepare to
  do it again every time a creature enters."
* USER ruling 7: "The default for Parallax Wave and Opalescence in this deck should be to exile all opponent creatures.
  Then when Enchanted Evening drops all of the opponent permanents are creatures. This means that they should all be
  exiled."
* USER ruling 17 (2026-11-25): "No, we don't want to spend them until the combo is active again."
* Q2 (2026-12-06): "I'm not sure what this means, but if you have an instant speed sweep then sure. If it is Sorcery
  speed you cast it in your main phase."
* CLAUDE.md: no greedy pick in the search window (providers restrict/order only); pass / do-nothing always offered;
  push only wip/duel-wp10e; one big job under BOX.lock; no timeouts, no pgrep -f.

## 6. Measurements

None yet.

## 7. Session 2 (second agent, 2026-12-09)

* Build done clean (build/scratch/duel/wp10e/build1.log); bins in wp10e/bin/. Fix fab03ea0a (WP10b tests :229/:356 expect
  only the loop sweep; CI 48242103560 red) pushed; CI 48269134597 watched (log wp10e/ci_48269134597.log).
* Filtered units (Duel WP10e*, Duel WP10b*): 14/14 pass, 731 assertions (wp10e/units_wp10e.log).
* Chain wp10e/chain.sh (pid in chain.pid): units -> ident.sh (BOX.lock; identity/identity_result.txt) beside full units
  (units_full.log) -> ab2.sh new = ONE pooled 1200-job batch (manifest ab/manifest_all.json = 840 main + 360 gauntlet_v2
  new-deck jobs) -> ab_new/paired_vs_wp10b.txt and ab_new/paired_new_vs_wp10a.txt. Markers chain.DONE / chain.STOPPED,
  stage log chain.log.
* CI 48269134597 green. Identity 23/23 byte-identical; full mtg-test 4612/4612 pass. A/B (ab2.sh new) started ~11:04 UTC.
  Prepared: wp10e/perdeck.py [main|new], replay/mkmanifest.py, replay/run.sh, replay/attribute.py.
* A/B DONE (ONE pooled 1200-job batch, 11:03-16:51 UTC incl. lock wait). Main 840 vs WP10b: +0.018 se 0.005, 17 ->EE /
  2 ->opp, 743 identical digests; CPU 0.851x. New decks vs WP10a (= WP10b+WP10e): +0.000 se 0.011, 8/8; CPU 0.825x.
  Tables: wp10e/perdeck_main.txt, perdeck_new.txt.
* Replays of all 35 flips reproduce the A/B digests 35/35 (both arms). Attribution (replay/attribution.txt) + a DIAGNOSTIC
  replay with the own-turn macro switched off (diag/, MTG_DIAG_NO_LOOP_MACRO in an UNCOMMITTED scratch build, reverted;
  the worktree's build/Release/mtg is that diag binary until the next build):
  - opponent-turn loop sweep windows (macro-off game == new): main +11 -0, new decks +3 -0.
  - own-turn macro (macro-off game == old): main +6 -2 (losses critter e042_g07, cyclone e057_g12: EE's Force of Vigor
    choices change because the FoV scorer's forecast of EE's turns now contains the macro), new decks +3 -4 (losses
    hydras e033/e043, landfall e058, merfolkturns e014: the OPPONENT's development forecast of EE's turns now includes the
    macro and it plays around it).
  - new decks, neither / WP10b: boars e061 +, merfolkturns e023 +, hydras e023 -, landfall e020 -, merfolkturns e017 -,
    merfolkturns e076 - (WP10b only).
* READY.txt written (wp10e/READY.txt).
