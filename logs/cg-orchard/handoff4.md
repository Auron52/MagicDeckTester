# Creature Giving Orchard slowdown: handoff 4 (Claude, 2026-12-13 ~09:40 UTC)

Branch `wip/cg-orchard-claude` (worktree .claude/worktrees/cg-orchard-claude). Doc: `docs/design/creature-giving-orchard-slowdown.md`
(section "Handoff-4 session" is this session's). Scratch S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard.
Big runs: `flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock` (S/tools/run_cgf2.sh, S/tools/bigbuild.sh do it);
small jobs: scripts/box_lane.sh --slots <=2. Never tools/auto_run.sh. Codex PID 2688203 is protected.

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

## Done this session (commits on wip/cg-orchard-claude)
- 4f2fe8c4d reader fold also judges the COLLECTION-PREFIX route (`CreatureGivingProvider::CollectedOrchardTailAllowed`,
  shared `CgOrchardTapIsRead`). Arm CGF2. MAIN -> CGF2 searched 102 slower / 26 faster (CGFOLD was 132 / 22).
- 9919fc478 RULES FIX: an Orchard tapped by `TurnSolver::BatchPrepayMainCasts` (joint prepay; taps via
  TapForCostBacktrack, which fires no Orchard trigger) made NO Spirit. RAII guard `PrepayOrchardTriggers` makes one Spirit
  per Orchard the prepay committed. d0 s1001 gi77 now wins T4 (= MAIN). Arm CGF3. Affects every Orchard deck (Hinata,
  Stuffy too): play changes, their GT will move -- tell the coordinator/Hinata-Stuffy owner.
- c3d4aca2e searched enumerator: a selected Orchard-tap plan must be payable AS EXECUTED (pinned face). The turn-1 bare
  taps (2HG gi7, reg d3 s2002 gi51) were `{land Orchard, Crop Rotation, tap W}`: fold admitted (Crop Rotation reads), the
  W float could not pay {G}, Crop Rotation dropped -> bare tap (MTG_FD_TRACE + MTG_EXEC_TAP_TRACE shows float{w1}). Arm CGF4.
  Applies to the 3 providers with a selected-prefix rule (CG, Hinata, StuffyDoll).
- (step 5) reader fold: no lever, always on. Hold eval -> `CreatureGivingProvider::BankManaTapEval` behind
  MTG_CG_ORCHARD_HOLD_EVAL DEFAULT OFF; playout HOLD MTG_ORCHARD_GREEDY_HOLD DEFAULT OFF (coordinator: both stay env arms,
  default off, A/B as planned). Arm CGF5 (= HEAD src) -- build was running at handoff (see Running jobs).
- Doc commit for the above.
- Ruling 2 verified in code (no change needed): `PerformOrchardLastPriorityTaps` (SpellEffects.h) taps EVERY untapped
  Orchard of ours, called in the executor (`GameEngine::UntapStep`: real play, searched and d0 alike) and the rollout
  (`SimulateEndAndStartNextTurn`, TurnSolver.cpp: every search node and playout); those are the only turn-advance sites;
  it runs before our untap/upkeep, so the Spirits count for Defense. NOTE: it runs after the turn number advances, so a
  Suture Priest drain from it is credited to the NEXT turn; an in-turn bare tap (admitted by the fold's drain-watcher
  exception) is the only way to drain this turn. Moving the auto-tap to OUR end step is NOT weakly dominant (an untapped
  Orchard can pay an off-turn instant: Crop Rotation / Enlightened Tutor), so it was left alone.
- Ruling 1 answer (confirm the coordinator's reading): YES -- Survivors from Varchild's PREVIOUS upkeep are on the
  battlefield when this upkeep begins and count for Defense of the Heart's intervening-if; only the Survivors made by
  Varchild's trigger in the SAME upkeep (it resolves after the beginning-of-upkeep check) do not (CR 603.4).

## Budget-0 abandons (step 8): root cause so far
The abandons arrive at TAPONLY -> BANK (the searched Orchard bank tap): b0 rows go from 20/20 played, ~0.85-1.4M units,
to 15/20 played, 3.8-6.7M units (S/runs/r2/BANK.log vs r1/MAIN.log). Single game reg d5 s30001 gi5 (`MTG_FD_TRACE`,
S/g/b0fd/): MAIN fully searches turn 1 at depth 5 in 145,595 units; CGF2 spends the whole 2,000,000-unit ceiling on TURN 1
and reaches depth 4 only. T1 hand: Breeding Pool, Orchard, Hunted Phantasm, Soul Warden, Crop Rotation, Tree of Tales.
Extra branching named (ruling 3): every Orchard tap is enumerated per colour FACE (colour fold keeps all 5 demanded colours
+ C for CG), in TWO routes (selected subset taps and the collection-prefix walk, which duplicate each other for tails that do
not read the Spirit), and Crop Rotation / drain watchers keep the reader fold admitting them deep in the tree. The turn
census emits nothing at budget 0 (it needs a bounded budget); use MTG_FD_TRACE `used=` per root.
Proposed sound folds (NOT implemented): (a) a pre-cast Orchard tap floats WILD (colour chosen when spent -- the standing
mana-payment exemption) instead of one plan per face; or at least (b) a plan whose Orchard float is never spent keeps one
canonical face; (c) drop collection-route plans that duplicate a selected-route plan (tail does not read the Spirit).
CGF4 b0 rows were NOT yet measured.

## Running jobs at handoff (all mine; they finish on their own; none touches the shared branch)
- `S/tools/run_cgf2.sh CGF3 cgf3 both=...` -> S/runs/cgf3/{both.log,both.err,both/,STATUS} (DONE marker in STATUS). Non-b0
  manifest (S/cg_manifest_nob0.json), both levers =1. Queued on the big lock behind the sibling's Hinata/Stuffy tier.
- `S/tools/run_cgf2.sh CGF4 cgf4 both=...` -> S/runs/cgf4/ (same shape), queued after CGF3.
- `S/tools/bigbuild.sh CfedPre=.claude/worktrees/cg-varchild:350a4e245` -> S/arms/CfedPre (status lines in S/BIGBUILD_STATUS).
  350a4e245 = c477c195a^ = Cfed WITHOUT the five Defense-snapshot commits (c477c195a 866764ee9 c8a2c41c1 f82aa331c
  fed9d3f40, the top of Cfed), i.e. the C5f8->Cfed split the coordinator asked for.
- CGF5 build (HEAD src, step-5 refactor) in the lane -> build/Release/mtg of this worktree; log S/build-CGF5.log (`rc=` line
  appended at the end). Snapshot it to S/arms/CGF5 with COMMIT = the refactor commit (git log -1 on src).
Read any result with: `cd S/tools && python3 steps.py MAIN=S/runs/r1/MAIN CGF2=S/runs/cgf2/both CGF3=S/runs/cgf3/both CGF4=S/runs/cgf4/both`
(note: S/runs/r1/MAIN is the MAIN baseline; s30001 b0 rows need the full manifest S/cg_manifest.json).

## Measurements so far
| step (8 non-b0 rows) | searched slower/faster/sum | d0 slower/faster/sum |
|---|---|---|
| MAIN -> CGFOLD (6c0d01c29) | 132 / 22 / +129 | 48 / 7 / +133 |
| CGFOLD -> CGF2 (+collection hook) | 9 / 46 / -41 | 0 / 0 / 0 |
| MAIN -> CGF2 | 102 / 26 / +88 | 48 / 7 / +133 |
| MAIN -> CGF3 (+prepay Spirit fix), MAIN -> CGF4 (+as-executed) | pending (runs queued) | pending |
Of the 102 MAIN->CGF2 searched slower games, 30 are already >= as slow at NOENTRY (MAIN minus its ILLEGAL Orchard-entry
Spirit -- Forbidden Orchard has no ETB) and 70 are not; d8 b0 must settle each. Possible USER question if any persist: MAIN
still carries the pre-Coin entry Spirit; are games that need it "justified" like class A?

## Remaining, in order
1. Read CGF3 / CGF4 results (above). Then measure CGF5 on the FULL manifest (incl. s30001 b0 rows) with default env (holds
   OFF) AND with MTG_CG_ORCHARD_HOLD_EVAL=1 MTG_ORCHARD_GREEDY_HOLD=1 -- one run_cgf2.sh call, two tags. Report units next to
   turns per row (ruling 3: *.log has units=). Check CGF5 default == ? (no byte-identity expected vs CGF4 since holds now OFF;
   CGF5 holds-ON should equal CGF4 both=1 byte for byte -- verify the digests; that proves the refactor).
2. Ruling 1: run CfedPre on the full manifest; tables C5f8 -> CfedPre (other folds) and CfedPre -> Cfed (snapshot alone; S/runs/nc
   has C5f8 and Cfed). Build MAIN + snapshot only: `git cherry-pick c477c195a 866764ee9 c8a2c41c1 f82aa331c fed9d3f40` onto
   b1fec9f78 CONFLICTS (CMakeLists.txt, src/ai/Dominance.h, src/ai/TurnSolver.cpp) -- resolve by hand in
   .claude/worktrees/cg-varchild (clean, currently at 350a4e245), build, run pooled vs MAIN (searched + d0 + b0); every slower
   game must pass the Varchild test (S/tools/classify.py / upkeep_facts.py).
3. Step 8 / ruling 3: implement a sound fold for the per-face Orchard tap branching (proposals above), measure reg d5 s30001
   gi5 units at b0 (S/g/b0g5.json; MAIN = 145,595 units on T1) and the b0 rows; target: no abandons, units near MAIN.
4. Step 4: residual MAIN -> CGF5 slower list (S/tools/slowlist.py), 10x budget (S/tools/mk10x.py <out> <list> 10) in one
   pooled batch, then d8 b0 (mkgames.py depth=8 budget_ms=0) on the ones that persist at 10x -- d8 b0 is ~2 h/game-thread
   (Codex's probe), so size it. Classes: Varchild (separate list), class A, entry-Spirit (NOENTRY), cast/land choice.
5. Hold A/B (USER decision): CGF5 default vs CGF5 with both holds =1 on HELD-OUT seeds (not 1001/2002/3003/30001), d5 b30 +
   d0 + 2HG, report slower/faster/sum per row; defaults stay OFF until the USER rules.
6. FIX1 validation: `./build.sh release -- --target mtg-test` under the big lock, unit tests (test_rfx_pipeline.cpp,
   test_doth_axis.cpp), test/scenarios.sh, then `test/regression.sh --smoke --deck=creature_giving,creature_giving2hg`
   vs committed GT. Do NOT accept. Expect Hinata/Stuffy GT to move from 9919fc478 (rules fix) and c3d4aca2e -- report it.
7. Step 7 (C5f8 -> Cfed 133 non-Varchild) is now best done as the CfedPre split in item 2.
8. Hinata/Stuffy BANK..FINAL rows: skipped by the parent's ruling (another agent owns them).

## CGF3 result (landed after handoff; 9919fc478 = + prepay Orchard Spirit rules fix; both levers =1, non-b0 manifest)
- CGF2 -> CGF3: 2 slower / 48 faster / -142 (d0 rows carry it: smoke d0 0/17/-108, reg d0 0/20/-21). The 2 slower: reg d3 s2002 (+1), reg d5 s2002 (1 game).
- MAIN -> CGF3 searched (d3/d5/2hg rows): 95 slower / 28 faster / +75 (MAIN -> CGF2 was 102/26/+88).
- MAIN -> CGF3 d0: 12 slower / 8 faster / +4 (was 48/7/+133) -- the prepay rules bug was most of the d0 residual.
- Per row MAIN -> CGF3: smoke d0 7/3/+4, smoke d3 3/0/+3, smoke d5 10/2/+9, 2hg d5 3/7/-4, reg d0 5/5/0, reg d3 8/0/+8,
  reg d5 s2002 42/15/+30, reg d5 s3003 29/4/+29.
- Table: `python3 S/tools/steps.py MAIN=S/runs/r1/MAIN CGF3=S/runs/cgf3/both`. CGF4 still queued.
