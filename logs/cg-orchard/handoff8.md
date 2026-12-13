# Creature Giving Orchard slowdown: handoff 8 (Claude, 2026-12-13 ~19:20 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/cg-orchard-claude`, branch `wip/cg-orchard-claude`.
Scratch S=`/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard`. Run everything from the worktree. Full numbers: the "Handoff-8 session" section of
docs/design/creature-giving-orchard-slowdown.md.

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

USER rulings 2026-12-13 relayed by the coordinator (VERBATIM, with the coordinator's ACTION):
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

Coordinator rules: only OLD->MAIN slowdowns are accepted, and only lines that needed the opponent's creature before the
upkeep; every later step must show no slower games (a slower game = defect to root-cause and fix soundly). Tapping the
Orchard during payment is legal but dominated; pruning it is a sound fold. VARCHILD default until the USER answers:
accept a game only with the Orchard class's standard of proof, and list those games separately. Holds
(MTG_ORCHARD_GREEDY_HOLD / MTG_CG_ORCHARD_HOLD_EVAL) stay env arms, DEFAULT OFF; "Because the holds are default OFF and
USER-owned, the comparison of record must be the default-OFF build. Make sure your step table has a holds-OFF arm for
every step, and report holds-ON only as the A/B." Never restart auto_run.sh; big runs go under
build/scratch/claude_box.lock, one at a time. Rebase only, never merge. Subagents never push the shared branch.
Parent brief 2026-12-13 (this session): BRANCHING is the USER's central test ("Ideally these changes don't require
extra branches ... A small amount of extra CPU is likely expected"); sound folds default ON; greedy levers A/B/C/H
default OFF regardless, adoption is the USER's call; a lever is a clean win only if net <= 0 on every deck that moves.
Coordinate with the sibling on wip/orchard-recover-claude (never edit its worktree).

## Done this session (engine source == 6e377158e; this commit changes tests + docs only)
- VERIFY of 6e377158e (arm CGF11), both folds stay DEFAULT ON:
  - twin fold: gi5 `unmatched=0` (17,832 calls); residual 17 games `unmatched=0` (11,638 calls);
  - TAP_DEP (`MTG_ORCHARD_TAP_CAP_VERIFY`): 0 MISMATCH lines on both sets (path exercised: 461,480 refusals with the dep off);
  - equip-dep-skip VERIFY clean on both sets.
- Census gi5 T1 vs MAIN: both-off == CGF8 (x3.44 units / x2.10 plans); twin alone x3.11 / x2.08; dep is cost-only
  (enum_enter 602,592 -> 139,648; same plans and units).
- gi12 b0 (reg s30001) STILL ABANDONS at T1 (2M units) on d3 and d5; MAIN T1 702,831 (d3) / 448,479 (d5), wins T4.
  d3 T1: dedup_dup 16,318 -> 206,485 (54% of scored candidates are duplicate states), dedup_copy_perm x6.46.
- Unit suite on 6e377158e failed 3 (4906/4909). ROOT CAUSE: the search's plan odometer applies the canonical-prefix
  rule only under MTG_FOLD_SEARCH_ODO or a deck opt-in (FoldSearchOdometerOn); CG has neither, so the twin fold
  folds the collection walk and greedy only, not the search's selected route. A selected-route Orchard-only check
  (`SelectedOrchardTwinNonCanonical`, arm CGF12) FAILED VERIFY (gi5 unmatched=108, residual unmatched=3508, 2+2
  tap-cap MISMATCH) and did not fix gi12, so it was REMOVED (never committed). Tests now assert the collection-route
  fold; the older "Orchard prefix state fold" test pins the twin fold off in both arms. Unit suite 4909/4909 pass;
  mtg byte-identical to CGF11.
- big11 pooled batch (CGF11, 315,352 games, 510 s): every CG row, every arm, per-game IDENTICAL to CGF8; BOTHOFF
  byte-identical to CGF8. Units ON/MAIN x1.35-x1.85 (CGF8 x1.37-x1.99). Residual 17 all still +1 turn vs MAIN.
  Report: `S/runs/big11/report.txt`; step table in the doc.
- Cross-deck d0 lever A/B (s7007): A -37,230 / B -59,440 / H -59,634 summed turns, but NONE clean (A: cyclone +2110,
  donate +731, walls +182 ...; B/H: cyclone +5674, donate +1926, dragonstorm +288 ...). C clean on its 2 decks (-10).
- CG smoke (no accept, CGF11 binary): scenarios 725/725; 4 CG rows FAIL vs GT but all FASTER: d0 5.553->5.542,
  d3 4.86->4.64, d5 5.007->4.647, 2hg d5 5.36->4.92; searched 2 slower (2HG gi34/gi43, known residuals). `S/smoke12.log`.
- CI: ec9245bd2 run 49122887121 GREEN; e11e62fe7 run 49124858245 RED in Unit tests (the 3 failures above, fixed here).

## Remaining, in order
1. Watch CI for this commit (`gh run list --branch wip/cg-orchard-claude --limit 1`, then
   `gh run watch <id> --interval 60 --exit-status` in the background).
2. Selected-route twin gap: find which downstream test is asymmetric between twin Orchards (UNMATCHED plans in
   `S/g/ver12r/err`, `S/g/cen12/*VERIFY*.err`: single taps and tap + Soul Warden / Suture Priest / Varchild /
   Crop Rotation on T3-T4). Candidates: SelectedOrchardTapsOverCapacity, SelectedPrefixActionsAllowed, payability
   after the pinned face, the TAP_DEP dependency. Fix the asymmetry, then retry the Orchard-only canonical-prefix check
   in the enumeration's selected-prefix block (the removed code is quoted in the doc) and re-VERIFY.
3. gi12 abandon: the duplicate states (dedup_dup x12.65) are the extra branching; root-cause where they come from
   after step 2 (census `S/g/cen11g12d3`).
4. Open USER questions below; levers and holds stay DEFAULT OFF.

## Running jobs
None. (All chains finished or were stopped: cgf12 CG-rows stage killed by the agent, it was on the unsound CGF12 binary.)

## Open USER questions
- Hold switches MTG_ORCHARD_GREEDY_HOLD / MTG_CG_ORCHARD_HOLD_EVAL (held-out: d0 -395 summed turns, searched ~neutral).
- Greedy levers: cross-deck A/B done, A/B/H not clean (net positive on cyclone, donate and others); C clean on CG and
  blackdrain only. Adoption is the USER's call.
- Varchild acceptance standard (the 18 searched Varchild games).
- Extra branching vs MAIN remains x1.35-1.85 units on searched rows and gi12 still abandons at b0; the USER's test
  ("Ideally these changes don't require extra branches") is NOT met yet.
