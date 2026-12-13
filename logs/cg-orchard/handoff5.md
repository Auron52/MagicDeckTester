# Creature Giving Orchard slowdown: handoff 5 (Claude, 2026-12-13 ~10:55 UTC)

Worktree `.claude/worktrees/cg-orchard-claude`, branch `wip/cg-orchard-claude` (push only this branch). Scratch
S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard (arms in S/arms/<ARM>/{mtg,cards.json,COMMIT}; tools in
S/tools: run_multi.sh, run_env.sh, table.py, slowlist.py, classify.py, mk10x.py, mkgames.py, pair.sh, cen.sh, cencmp.py).
Full write-up: docs/design/creature-giving-orchard-slowdown.md, sections "Handoff-5 session", "CGF6 results", "Why the
d0 rows lose games with the holds OFF".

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


### USER rulings 2026-12-13 relayed by the coordinator (VERBATIM, with the coordinator's ACTION)
1. Varchild: USER: "Hmm... Are we starting with the critters on the field? If so, we should isolate the change for testing."
   ACTION: isolate the fed9d3f40 Defense-of-the-Heart beginning-upkeep snapshot: build MAIN + the snapshot ONLY (plus any
   prerequisite), run pooled vs MAIN on the same manifest (searched + d0 + b0); every slower game must be the Varchild class.
   Also split C5f8->Cfed so the remaining folds are measured without the snapshot. Report both tables, and confirm in one
   line: tokens from Varchild's PREVIOUS upkeep count; only the same-upkeep ones do not.
2. End-of-turn Orchard taps: USER: "Possibly, but we should still tap orchards before the end of turn when goldfishing with
   these decks." ACTION: confirm every unused Orchard is tapped before end of turn in searched, playout and d0; Spirits must
   exist before the next upkeep. Any path that lets an untapped Orchard pass the turn is a defect: fix it.
3. Recovery bar: USER: "That's a maybe from me. Ideally these changes don't require extra branches, so I'm a bit dubious. A
   small amount of extra CPU is likely expected, though. Naturally Creature Giving will have more branching because it wins
   later." ACTION: target is NO extra branches vs MAIN/pre-Coin; report census branching (units/nodes) next to turns; small CPU
   increase OK; extra branching only from winning later is expected; name any other extra branching and fold it where sound.
Hold rule (playout HOLD / hold eval) still unanswered: keep both as env arms, DEFAULT OFF, A/B as planned. Subagents never
push the shared branch.


Coordinator rule (2026-12-13, this session): "Because the holds are default OFF and USER-owned, the comparison of record
must be the default-OFF build. Make sure your step table has a holds-OFF arm for every step, and report holds-ON only as
the A/B." Keep commits on top of 9919fc478 and c3d4aca2e (rebase only, never merge).

## Done (commits on wip/cg-orchard-claude, all pushed unless noted)
- bc41f81a6, f421cc968: doc checkpoints (holds-OFF arms, CGF5 refactor proof, NOENTRY samples).
- 57b81e3b0 (CGF6): any-colour pre-cast Orchard tap (CG only; `DecisionProvider::OrchardTapFloatsAnyColour`, face '*',
  wild unit in `ApplyKruphixBankTap`), cross-route duplicate fold in EnumeratePlansCore (`MTG_ORCHARD_ROUTE_DEDUP_VERIFY=1`
  checks), lethal end-step Orchard tap (`PerformOrchardLethalEndStepTaps`, EndStep + SimulateEndAndStartNextTurn), unit
  tests in test/unit/test_rfx_pipeline.cpp. All sound, default ON, no lever.
- 9b1fff69f, 834ba31e4: doc (CGF6 tables, Varchild isolation, d0 root cause). (834ba31e4 and later: push pending if
  not on origin -- check `git log origin/wip/cg-orchard-claude`.)
- wip/cg-vonly-claude 0987a7a37 (worktree .claude/worktrees/cg-vonly): MAIN + the DotH snapshot only (VONLY arm).

## Key results (holds OFF = record; tables in the doc)
- MAIN -> CGF6: searched 35/36/-1, d0 62/13/+1232, b0 2/0/+2, abandons 0 -> 2, searched units 1.58x, b0 units 2.06x.
- CGF5 -> CGF6: 3/64/-66 searched, abandons 6 -> 2, units 0.60x. Verify arm: 0 mismatches, digests identical.
- Holds ON (A/B only): MAIN -> CGF6on searched 35/35/0, d0 6/16/-10.
- Varchild: MAIN -> VONLY 18/0/+18 searched, 6/0/+6 d0, 2/0/+2 b0; CfedPre -> Cfed identical counts on the SAME 24
  games; classify.py on traces S/g/vo: all 24 VARCHILD class. C5f8 -> CfedPre 68/40/+31 searched, 54/789/-10787 d0.
- All 18 searched Varchild games are in MAIN -> CGF6's 35 slower; the residual 17 are S/runs/cgf6/resid17.list.
- d0 holds-OFF loss root-caused (greedy subset-sum ties to smaller mask + 0-eval creatures from T6); policy fixes A/B/C
  in the doc, all USER-owned.
- Census gi5 b0 T1: CGF6 710K units at depth 5 vs MAIN 146K (x4.9); enumerations x11, bp-wave units x6.4, pay_calls
  x5.7, act_fired x9. NOT yet at "no extra branching vs MAIN".

## Jobs in flight at writing (all mine; each writes its own STATUS with DONE)
- Hold A/B on held-out seed 7007 (S/cg_holdab.json: d5 b30 300 games, d0 1000, 2HG d5 100): `run_multi.sh holdab`
  (PID 3406128, waits on build/scratch/claude_box.lock, held by another session's chain_f.sh 3381860), arms CGF6,
  CGF6on (both holds =1), MAIN -> S/runs/holdab/{STATUS,CGF6,CGF6on,MAIN}. Tabulate:
  `python3 S/tools/table.py --base MAIN=S/runs/holdab/MAIN CGF6=... CGF6on=...` (table.py ROWS are the cg_manifest
  row names; the holdab rows have different names, so diff the .wins with winsdiff-style code, not table.py as is).
- 10x budget on the 17 residual games: chained after holdab DONE, `run_multi.sh r10` with MANIFEST=S/g/r10/games.json,
  arm CGF6 -> S/runs/r10/CGF6/*.wins. Compare each game to MAIN's turn (S/runs/r1/MAIN).
- mtg-test build in the lane (PID 3399566, log S/build-mtgtest.log, `rc=` at the end), building HEAD 57b81e3b0's tree.
- MTG_BP_WAVE_SHAPES census of gi5 b0 (MAIN vs CGF6), lane, -> S/g/bpw/{STATUS,*.err} (the shapes print at exit in
  the .err files): which choice fans out the bp waves.

## Remaining, in order
1. Residual 17 searched slower games: read r10 results; run d8 b0 (`mkgames.py out.json <specs> depth=8 budget_ms=0`,
   size ~2 h per game-thread, one pooled batch under the big lock) on those still slower; trace MAIN vs CGF6
   (pair.sh) and classify each as NOENTRY-class justified (no legal line gives the opponent 3 creatures before the
   upkeep: prove it) or a defect to fix. Known samples: smoke d3 gi11 (land-order choice, legal line exists).
2. Branching: CGF6 is still x4.9 MAIN at gi5 T1 and 1.58x over the manifest. Use S/g/bpw shapes + census to name the
   fan-out (suspects: bp waves after each Orchard tap's Spirit enters with Soul/Essence Warden or Suture Priest out;
   the collection-prefix walk enumerating a whole tail per prefix that the reader fold then discards -- a sound
   pre-check could skip a prefix when no reader can appear, but Sylvan Scrying (tutor_to_hand Land -> Azorius
   Chancery, a bounce land) and Crop Rotation (sacrifice_land) are readers that must be honoured). Fold where sound.
3. Hold A/B report (USER decision; both holds stay default OFF).
4. FIX1 validation on the final tree: freshly built mtg-test (all unit tests incl. the 4 new ones in
   test_rfx_pipeline.cpp and test_doth_axis), test/scenarios.sh, `test/regression.sh --smoke
   --deck=creature_giving,creature_giving2hg` (never accept GT). Report expected Hinata/Stuffy GT movement from
   9919fc478, c3d4aca2e and the lethal end-step tap (generic to every Orchard deck; only makes wins earlier).
5. Update the doc, push wip/cg-orchard-claude, final report to the parent (step table, units vs MAIN, b0 abandons,
   residual classification, commits, USER questions).

## Open questions for the USER (state them; do not block)
- Hold switches (`MTG_ORCHARD_GREEDY_HOLD`, `MTG_CG_ORCHARD_HOLD_EVAL`): holds OFF loses 62 d0 games (+1232 turns, 14
  unwon) on the d0 rows; holds ON they are 6/16/-10 vs MAIN; searched is ~neutral either way. Held-out A/B pending.
- d0/playout greedy policy fixes (A tie-break toward casting more, B creature eval floor, C Wurm-sweep win projection):
  default OFF, held-out A/B, USER's call. The tie defect also exists in MAIN (Phantasm dropped beside Enlightened Tutor).

## Coordinator note (10:58 UTC): sibling greedy changes on wip/orchard-recover-claude
284c94ae0 MTG_GREEDY_ORCHARD_FLAT_FOLD (greedy no longer scores each Orchard both as a flat tap and in the tap-sequence
walk) and 7ee7cb764 MTG_GREEDY_ORCHARD_PROMOTE (pre-tap played only where executing both shows it dominates). That agent
measures them on CG d0 rows. Do NOT cherry-pick; do not build anything conflicting. Checked: `git merge-tree HEAD
7ee7cb764` is clean (no textual conflict with 57b81e3b0). Semantics: our cross-route duplicate fold is the SEARCHED-host
analogue (EnumeratePlansCore keeps the selected route and drops collection-route duplicates); FLAT_FOLD is the greedy's.
PROMOTE should remove the d0 bare-tap trigger of the tie defect (the d0 root cause in the doc), so re-measure the CG d0
rows after integration before proposing fixes A/B/C.

## State at stop (11:05 UTC)
Box lock still held by the sibling's chain_f.sh (3381860, hs_tier stage), so holdab (3406128) and the chained r10 have
not started; the lane is full of other sessions' jobs, so the S/g/bpw census is still queued; mtg-test build at 212/410.
All four continue on their own; check their STATUS files / `rc=` lines. The next agent needs its own waiters on them.

## mtg-test build (11:10 UTC)
First lane build failed at 322/410 in test/unit/test_passive_bp_records.cpp only: `#pragma once` HeuristicArm.h
"multiple definition" against the PCH (cmake_pch.hxx) -- a PCH/header-identity problem in a file this branch did not
touch (last changed 5321741fb), not a compile error in our code. Retried incrementally in the lane (log
S/build-mtgtest2.log, `rc=` at end). If it fails the same way, touch nothing in src: rebuild the PCH (delete
build/Release's CMakeFiles/mtg-test.dir/Release/cmake_pch.hxx.gch) and build again, then run
`build/Release/mtg-test -tc="*Orchard*,*orchard*,*lethal end-step*"` and the full unit run.
