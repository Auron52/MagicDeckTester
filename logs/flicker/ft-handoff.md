# Flicker free-turn perf -- handoff (agent 1 -> successor)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/flicker-integrated`, branch `flicker-integrated` (LOCAL only:
never push, never merge). Do NOT touch flicker-panh or other flicker-* worktrees. 1 thread for everything
(`MTG_BUILD_JOBS=1 ./build.sh release -- --target <t>`). Every engine run carries MTG_RSS_CAP_GB (12 batch / 4 single).
Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/flicker-ft/`. Checkpoint section: "2026-12-26: free-turn
census + same-round win cut" in docs/design/checkpoint-flicker-analysis.md (has all numbers so far).

## Done (commits on flicker-integrated)
- aca5566ee: same-round win cut `MTG_FT_ROUND_WIN_CUT` (heurarm FT_ROUND_WIN_CUT, default ON) + census `MTG_FT_CENSUS`.
- e52a0f914: census results (sample + g51) in the checkpoint.
- 9bc03e490: USER design-3 ruling verbatim + first g51 cut result (67.7M -> 674,881 units; 9,095 s -> 92 s).
- aac251087: design 3 `MTG_FT_ROLLOUT_TRUE_D0` (heurarm FT_ROLLOUT_TRUE_D0, default ON). Unit tests added to
  test/unit/test_free_turns.cpp (3 cases) -- NOT BUILT YET (mtg-test is a long 1-thread build).
- 55b6094fc: checkpoint update, A/B running.
- e3e25b9d0: ab2 results + cost bar in the checkpoint.
- Binaries: `mtg.b1` (cut only, aca5566ee), `mtg.b2` (cut + design 3, aac251087) in scratch.
- Baseline worktree for identity: `.claude/worktrees/ft-base` at 8fa9c106c (pre-change), NOT BUILT yet.

## Running
- ab2 is DONE (results in the checkpoint, commit e3e25b9d0): 0 slower / 0 faster at d5 b20 (cut-only and new) and d3 b10
  (byte-identical); g51 67.7M -> 602K units (design 3 alone 615K, same play as base); real-game 32,674 units/game =
  0.616x Hinata.
- Validation chain `build/scratch/claude/flicker-ft/chain2.sh`, process group 1064699 (scenarios.sh PID 1064700; started ~16:20 UTC 12-26).
  Steps and markers (each `chain2.<step>.done` holds the rc; `chain2.ALLDONE` at the end):
  1. scen: full scenario suite on mtg.b2, SCEN_JOBS=1 -> `scen.log`
  2. basebuild: build `.claude/worktrees/ft-base` (8fa9c106c, pre-change) -> `build_base.log`, binary copied to `mtg.base`
  3. identbase / identnew: `ident/m.json` (Hinata, Burn, Boars, Goblins; seed 97001; budget 20) on mtg.base / mtg.b2
     -> `ident/base_out.log`, `ident/new_out.log` (digests + units per job must match)
  4. testbuild: `./build.sh release -- --target mtg-test` in flicker-integrated -> `build_test.log`
  5. unit: `build/Release/mtg-test -tc="free turns*"` -> `unit.log`
  Wait on it with a run_in_background `until [ -f .../chain2.ALLDONE ]` loop (or `kill -0 1064700` for the scenario step only), never pgrep -f.

## Remaining, in order
1. Read the chain results. Scenario FAILs: check whether they are Flicker/free-turn fixtures moved by the change
   (root-cause; a sound cut should not move an asserted win turn). Identity: any digest/units mismatch on a no-free-turn
   deck is a defect (the only global change is the heurarm slot count; in_free_turn gates the rest). Unit test failures:
   fix test or code (the tests' boards: test/unit/test_free_turns.cpp, last 3 TEST_CASEs).
2. Record in the checkpoint section, commit (never push), remove the ft-base worktree only via
   scripts/safe_worktree_remove.sh after `python3 scripts/check_references_safe.py` (or leave it and say so).
3. Final report to the coordinator: census answer (cost = product of children per consecutive free turn; 98% of g51
   under level-0 entries whose playout wins this round), cut + design 3, A/B, g51, cost bar 0.616x, tests.

## USER rulings (verbatim)
- "If we knew we could reach lethal with free turns we could test that and stop early and maybe that is worth doing if
  we don't already. The problem cases are the ones where we can't reach lethal because we would need to find a
  relatively optimized line. In this case that would mostly be a line where we have landed a good amount of power on
  board, but we also need to consider that there might be a win available which makes it more difficult to stop the
  search early."
- "As-in, Extra Turns and Blood Sun have a lot of help because they can heuristically go off and reach a win condition
  in most cases. Here things are much less consistent."
- "I'm not sure about the budget option. It seems like we could lock ourselves out pretty easily and I still don't
  quite understand why the cost is so high. From what you said the deck usually has damage on board, so we should end
  the game with a few extra turns."
- "But I think the heuristic rollout to bound and-or find a win before the turn advances is probablly a good idea."
- "To be clear, I'm not 100% dismissing the budget case, but I have real misgivings about it because you can imagine
  extra turns happening where we literally have no budget remaining."
- Design 3: "2. Yes, this would be a depth 0 or some similar heuristic rollout. The idea is similar to Combo Off turns,
  but we perhaps do not need to build a dedicated heuristic because the main goal is to dump creatures and go for the
  kill as quickly as possible."
- Budget-aware nesting route: ON HOLD (do not build). Cost bar 0.65x Hinata real-game, primary shape = Flicker shipped
  play setting vs Hinata shipped play row; only the USER grants exceptions.

## Measurements so far
- Census g51 (cut off): 67,741,581 units, 9,095 s; level-0 free-turn entries 302, of which 214 (70.9%) have a
  same-round playout win and carry 98.0% of the game's units; entries per level 302/1,106/28,360/282,814/595,072.
- Census normal sample (93001 gi 0-39): free-turn nesting = 0.14% of units; playout hit 42.5% at level 0.
- g51 with cut only: 674,881 units / 92 s (T6). Hinata d5 b30: 53,069 units / 8,217 ms per game.
