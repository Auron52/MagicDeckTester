# Creature Giving Orchard slowdown: handoff 3 (Claude, 2026-12-13 ~08:10 UTC)

Branch `wip/cg-orchard-claude` (this worktree, .claude/worktrees/cg-orchard-claude). Doc with every number:
`docs/design/creature-giving-orchard-slowdown.md` (sections from "Searched rows: budget, depth" onward are this session's).
Scratch S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard.

## USER rulings, complete and VERBATIM (in order)
1. "We should not be accepting Hinata and Stuffy being slower..."
2. "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
3. "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the beginning of the main phase."
4. "And then work from there to change it to the final result."
5. "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the justified losses."
6. "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything different and we can discuss further."
7. (Stuffy) "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
8. "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should be created before we cast and pay for the costs."
9. "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
10. "(to pay the higher cost for Blasphemous Act)"
11. "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger. However, it is also correct that we wouldn't choose that as it simply wastes mana."

Coordinator's reading: only OLD->MAIN slowdowns are accepted, and only lines that needed the opponent's creature before
the upkeep with no legal way to get it there. Every later step must show no slower games (a slower game = defect to
root-cause and fix soundly). Tapping the Orchard during payment for the higher cost is legal but dominated; pruning it
is a sound fold. The sibling on `wip/orchard-recover-claude` owns the general "Orchard tap before the cast" fix
(cherry-pick it; at 03:30 it had no commits beyond 511b8c344). VARCHILD (fed9d3f40): default until the USER answers =
accept a game only with the Orchard class's standard of proof; list those games separately as their own class.

Coordinator's reading (brief, 2026-12-13): only OLD->MAIN slowdowns are accepted, and only lines that needed the
opponent's creature before the upkeep; every later step must show no slower games. Tapping the Orchard during payment is
legal but dominated; pruning it is a sound fold. VARCHILD default until the USER answers: accept a game only with the
Orchard class's standard of proof, and list those games separately. Coordinator correction: never restart auto_run.sh;
big runs go under build/scratch/claude_box.lock, one at a time.

## Running jobs
None of mine. build_arms.sh (PID 3135358, the coordinator's) may still be finishing a no-op rebuild of FINAL in cg-chain.

## Commits this session (wip/cg-orchard-claude)
- f7032ec10 playout HOLD (MTG_ORCHARD_GREEDY_HOLD; bare Orchard tap -1 in rollout/d0 only)
- f35d43e1f FIX1 diagnostic levers removed (FIX1 = bd0bc34a9 costs nothing vs landed)
- e312099ba CGHOLD experiment: MTG_CG_ORCHARD_HOLD_EVAL in the GENERIC DecisionProvider::BankManaTapEval keyed on
  Name()=="CreatureGiving" (scratch shape -- must become a CreatureGivingProvider override before adoption)
- 6c0d01c29 ORCHARD READER FOLD: CreatureGivingProvider::RestrictsSelectedPrefixActions / SelectedPrefixActionsAllowed
  (MTG_CG_ORCHARD_READER_FOLD); soundness argument in the code comment
- 2d8876021 reader fold edge: keep the tap while an etb_bounce_land card is in hand -- NOT BUILT, NOT MEASURED
- doc commits 6d6cc7088, 297c04c64, 927b53b6b

## Key measurements (all in the doc)
- FINAL == landed GT on all ten CG rows; the chain table is in the doc. Biggest searched step: C186 -> C5f8 (Orchard
  pre-cast tap, 5f8c3b18e) 219 slower / 35 faster.
- USER check FAILS: MAIN -> LASTPRI 147/5 searched, MAIN -> FINAL 334/12 searched.
- CGFOLD (arms/CGFOLD = 6c0d01c29 build): MAIN -> both 132/22 searched, 48/7 d0; landed -> both 27/266 searched.
  fold only 160/22, hold eval only 167/18.
- gi0 smoke d5 s1001: draw-identity artifact, proven (doc). gi4/gi18: fixed by CGFOLD.
- Varchild class: d0 gi515, gi611 (s2002), gi114, gi251, gi317, gi597 (s1001); searched smoke d5 s1001 gi1, gi17, gi70;
  plus reg d5 s2002 gi187/226/351/391, s3003 gi151/gi7 (C5f8 -> Cfed traces, `S/g/fed.class`).
  Residual census of MAIN -> CGFOLD in `S/g/res132.class` (18 Varchild) and `S/g/d0b.class`.

## Remaining, in order
1. Rebuild CGFOLD at HEAD (2d8876021) under the big lock and re-run `S/tools/run_env.sh` both/none on cg_manifest.json.
2. Investigate the two turn-1 bare taps CGFOLD still takes with only the Orchard out (2hg gi7, reg d3 gi51): the fold
   should refuse them; find which path admits them (a hook site other than TurnSolver.cpp 72466 / 99507?).
3. d0 residual: 20 games with identical action logs (`S/g/d0b.class` 'nodiv') -- extend upkeep_facts to d0 traces and
   prove or refute Varchild/intervening-if for each.
4. 10x-budget and d8 b0 checks on the 114 non-Varchild searched residuals (`S/g/res132.class`), MAIN vs CGFOLD.
5. Move the hold eval into a CreatureGivingProvider::BankManaTapEval override; drop both env levers (the reader fold
   is a sound fold, default ON with no lever; the hold eval is an ordering change -> USER decision after a held-out A/B).
6. FIX1 validation: `./build.sh release -- --target mtg-test`, test_rfx_pipeline.cpp, scenarios, deck-scoped smoke.
7. HS rows (Hinata/Stuffy) were NOT run on BANK..FINAL this session (BANK on HS rows was pathological, >1 h games); ask
   the sibling/coordinator whether they still want them.
