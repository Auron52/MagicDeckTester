# Creature Giving Orchard slowdown: handoff 2 (Claude, 2026-12-13 ~03:30 UTC)

Handed off at ~250K context. Read `logs/cg-orchard/handoff.md` (first agent) for the method; this file supersedes
its "Remaining" list. The doc in progress is `docs/design/creature-giving-orchard-slowdown.md` (this branch).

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

## Running jobs (all mine; scratch S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard)
- `S/tools/build_arms.sh` (PID see `ps`; started by `S/tools/after_old.sh`): builds the arms in worktree
  `.claude/worktrees/cg-chain` through the lane, in order BANK, LASTPRI, C7fee, C186, C5f8, Cfed, Cc32, FINAL.
  Status: `S/BUILD_STATUS` (ends `BUILDS-DONE`; `FAIL` on error). ~25-40 min per arm (header changes rebuild all).
- **`S/tools/auto_run.sh` is NOT running any more** (it exited when this agent's turn ended, after TAPONLY). Relaunch it
  as a harness-tracked background job: `S/tools/auto_run.sh BANK LASTPRI C7fee C186 C5f8 Cfed Cc32 FINAL`. It ran each arm as soon as it is built (16 threads, NOLOCK because the sibling's 8-thread d8
  b0 batch holds `claude_box.lock`), results `S/runs/r1/<arm>/*.wins`, log `S/runs/r1/AUTO` (ends `AUTO-DONE`).
- FIX2 build (this worktree, diagnostic levers) -> log `S/build-fix2.log`, done at `EXIT <rc>`.
  NOT yet copied to an arm dir; do: `mkdir S/arms/FIX2; cp build/Release/mtg src/cards/data/cards.json S/arms/FIX2/`.

## Done
- OLD (25c36677a) reproduces the pre-Coin GT `a92f296d1^` byte for byte on all ten rows.
- fa578a6cb:src == 511b8c344:src == a92f296d1:src == this branch's base src, so the FINAL arm's expected output IS
  the landed GT `.wins` (build FINAL anyway to confirm).
- Per-step tables so far (`python3 S/tools/steps.py A=dirA B=dirB [-v]`):
  | step | slower | faster | sum (unwon = 99) |
  |---|---:|---:|---:|
  | OLD -> MAIN | 81 | 0 | +83 |
  | MAIN -> NOENTRY | 314 | 0 | +319 |
  | NOENTRY -> TAPONLY | 194 | 146 | +2600 (d0 rows +2681; searched rows -81) |
  | MAIN -> TAPONLY (net) | 329 | 2 | +2919 (d0 268 slower; searched 61 slower) |
  NOENTRY and TAPONLY are intermediate models (no bank tap yet), so the meaningful USER check is MAIN -> BANK and
  MAIN -> LASTPRI ("beginning of main -> on tap" must show no slowdown).
- OLD -> MAIN classified per game (doc section "OLD -> MAIN"): 20 T (threshold, class A), 55 S (sweep: legal
  response tap exists; 42 lethal-at-upkeep -> c3250e83d's default response; 13 nonlethal), 6 N (d0 runner, Priest
  drain timing). Traces: `S/g/om-OLD`, `S/g/om-MAIN`.
- Hole found: the NONLETHAL Orchard response to a Defense trigger is never searched (only the provider's
  immediate-win preview). FIX1 (commit bd0bc34a9 on this branch) searches it by flattening a tap count into the
  Defense pin's rank (`DothResponseChoice`, SpellEffects.h) plus the resolution-time recheck repair; unit tests
  added to test_rfx_pipeline.cpp (NOT yet built/run: mtg-test not built). Measured vs landed GT: budgeted rows
  0 slower / 5 faster (2HG gi8, d5 s2002 gi198/251/255, s3003 gi191: all S-nonlethal games), BUT budgeted wall 575 s
  vs ~90 s and the s30001 budget-0 backstop rows abandon at 2M units. NOT adoptable as is.
- FIX2 (uncommitted on top of bd0bc34a9): two DIAGNOSTIC env levers `MTG_CG_RESPONSE_LIVE` /
  `MTG_CG_RESPONSE_RECHECK` (default on) to split the cost between the live-sweep extras and the recheck-repair
  extras. Next: run `MANIFEST=S/cg_manifest.json NOLOCK=1 MTG_RSS_CAP_GB=10 S/tools/run_arms.sh <run> 16 FIX2` three
  times with env `MTG_CG_RESPONSE_RECHECK=0`, `MTG_CG_RESPONSE_LIVE=0`, both=0 (both=0 must equal landed GT) and
  compare wall + abandons. Remove the levers before anything lands (completeness fix: no flag).
- Smoke d5 gi0 (OLD 4, landed 5): the OLD line used the illegal entry Spirit and a Crop Rotation shuffle; a forced
  legal replay (`S/tools/cp.sh FIX1 1001 "1,0,0,0,-1,-1,5,0" --choices-then-auto`) draws differently and wins T5;
  Codex's d8 b0 (c934) also gives 5. Looks class A (threshold) but unproven.
- Varchild example: smoke d5 gi1 (MAIN 4, landed 5): MAIN's Defense triggered with ONE opposing creature at the
  previous turn's end; Varchild's upkeep gifts made it 3 (MAIN log `S/g/MAIN-sd5-1`). Legal correction (Cfed step).

## Remaining, in order
1. When BANK / LASTPRI land: `steps.py MAIN=... BANK=...`, `MAIN -> LASTPRI`, then each Coin step through FINAL
   (`OLD MAIN NOENTRY TAPONLY BANK LASTPRI C7fee C186 C5f8 Cfed Cc32 FINAL`). Note C7fee is BANK + the rest of the
   first squash WITHOUT LASTPRI, so also report BANK -> C7fee and LASTPRI -> C186.
2. Confirm FINAL == a92f296d1 `.wins` byte for byte.
3. For each step after MAIN with slower games: trace them on both arms (`mkgames.py` + `--batch ... --game-trace-dir`),
   classify with `upkeep_facts.py` + `showlog.py`; Varchild class = Defense resolved at the win upkeep with < 3
   opposing creatures at the previous turn's end and Varchild present (Cfed step). d8 b0 check for the rest
   (`mkgames.py out.json row:gi,... depth=8 budget_ms=0`, run on the newest arm). Codex's d8 b0 results on c934 are
   in `build/scratch/codex-coin/post827-cg-current-d8-c934/probe-wins` (manifest maps cg_current_d8_N to seed/gi).
4. The d0 rows dominate the late steps (TAPONLY: 268 d0 slower). The depth-0 runner probably never bank-taps an
   Orchard; check whether LASTPRI recovers them; if not, that is a playout-policy hole to fix (the USER's Stuffy
   ruling 7 is the natural policy: tap unneeded Orchards at the start of main 2 / last priority).
5. Make the response axis affordable or find the cost (FIX2 measurement), then validate: unit target through the lane
   (`./build.sh release -- --target mtg-test`, then the DotH tests), scenarios, deck-scoped smoke+regression.
6. Finish the doc; never accept GT; push only wip/* (this branch is `wip/cg-orchard-claude`).
