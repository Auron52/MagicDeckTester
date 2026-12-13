# Creature Giving Orchard slowdown: handoff 6 (Claude, 2026-12-13 ~14:45 UTC)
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


(The USER-ruling block above is copied VERBATIM from handoff5; it is complete as of this handoff.)

## Done this session (wip/cg-orchard-claude, pushed through 4611e1403; 9887d46f5 pushed with this file)
- 4d02c027e / 3d54dce98: r10 residual result (all 17 residual slower games BUDGET-class: 14 recover at 10x,
  gi43/gi304/gi423 at d5 b0 and d8 b0), held-out hold A/B, greedy levers A/B/C/H (default OFF) + diagnostics
  (MTG_ENUM_REJECT_CENSUS reject census, MTG_BP_DUP_DUMP).
- 6e981ad41: docs/design/greedy-turn6-horizon.md (the hard-coded turn-6 ExpectedAttacks horizon, root cause, lever
  table, CG d0 A/B).
- 4611e1403: ORCHARD TAP READ CAPACITY fold (sound, default ON, no lever) + MTG_ORCHARD_TAP_CAP_VERIFY + unit test.
  Full CG manifest (S/runs/cgf8): VERIFY 0 mismatches, byte-identical; CGF6 -> CGF8 changes 4 games; b0 units -13%.
  gi5 b0 T1 census: 710K -> 501K units (MAIN 146K), emitted 2.88x -> 2.10x MAIN.
- 9887d46f5: cross-route fold clears twin tags (sound; 0 effect on gi5), walk twin fold (inert on gi5; activity
  OPEN), MTG_ORCHARD_ROUTE_NEAR diagnostic. Unit suite on 4611e1403+these (S/unit10.log): 4907/4908 pass. The one
  failure was a twin-singularity assertion I had added; it is relaxed in 9887d46f5 and NOT yet rebuilt or rerun.
- CI Windows: 57b81e3b0 GREEN (run 49096848430); 4611e1403 GREEN (run 49109627030).

## Remaining, in order
1. Rebuild mtg-test on 9887d46f5 and run `-tc="CG Orchard*"` plus the full suite (lane; the box lock is often held by
   the orchard-recover sibling). Then test/scenarios.sh. Then the CG-scoped smoke WITHOUT accepting GT:
   `test/regression.sh --smoke --deck=creature_giving,creature_giving2hg`.
2. Full CG manifest (S/cg_manifest.json) for CGF10 (S/arms/CGF10 = 9887d46f5 minus the test edit) vs CGF8 under the
   box lock (`S/tools/run_multi.sh cgf10 CGF10:CGF10 CGF8:CGF8`). Expect identical or near-identical outcomes. Check the
   walk twin fold's activity (MTG_ORCHARD_WALK_TWIN_FOLD=0 arm); delete it if never active.
3. Branching left (priority 1): the twin-Orchard canonical fold for BOTH routes (the selected route keeps {tap s24, CR}
   and {tap s25, CR}), with a VERIFY that compares boards up to the twins' identity swap. Optionally move the cap
   check to the top of the subset callback (461K subsets are refused at selected-prefix-cap after every rules gate).
   gi12 (reg d3/d5 s30001) still abandons at 2M units b0 on CGF8 (MAIN does not): census it at the abandon turn.
4. Cross-deck held-out d0 A/B for the greedy levers (A first). Adoption is the USER's call.
5. Push 9887d46f5+ to wip/cg-orchard-claude only and watch CI (`gh run watch <id> --interval 60 --exit-status`).

## Running jobs
None of mine. (Sibling orchard-recover-claude jobs hold the box lock and lane slots; do not touch them.)

## Measurements (scratch S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard)
- S/runs/cgf8: MAIN / CGF6 / CGF8 / CGF8v .wins and per-job units (CGF8.log). MAIN->CGF8: reg d0 +665 (unwon
  14->21), smoke d0 +474 (18->23), d5 rows +2/-2/+3, 2HG -4. The d0 rows need the holds or lever A (USER decisions).
- S/g/cen8 (CGF8 gi5 census), S/g/cen10 (CGF10 twin on/off), S/g/near (route near-miss), S/g/dd (CGF7d dup dump).
- The step table, hold A/B and lever A/B are in docs/design/creature-giving-orchard-slowdown.md (Handoff-6 section)
  and docs/design/greedy-turn6-horizon.md.

## Open USER questions
- Hold switches MTG_ORCHARD_GREEDY_HOLD / MTG_CG_ORCHARD_HOLD_EVAL (held-out: d0 -395 summed turns, searched ~neutral).
- Greedy levers A/B/C/H adoption (CG: A cleanest; cross-deck A/B not yet run).
- Varchild acceptance standard (the 18 searched Varchild games).
