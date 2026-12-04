# Duel S1 handoff (2026-12-04, first agent, stopped at ~300K context on the coordinator's request)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel`, branch `wip/duel-s1` (off `feature/control-mode`
4ffc3f4f8), pushed. Spec: `git show wip/true-1v1-scoping:docs/design/true-1v1-scoping.md` (521a731e5). Plan:
`docs/design/duel-s1-plan.md` on this branch. READ THE PLAN FIRST: it is the design of everything below.

## USER words (verbatim, 2026-12-04)
> "Please try your best to come up with good defaults. I'm not so set on any particular idea at this time. I'm
> treating this more as a prototype with the goal being to model the advantage in real play. Unfortunately you are
> absolutely right that control cards on the gauntlet decks side are undermodeled and this itself might be an issue.
> Possible true 1v1 will be the only real option and we may need to build it sooner rather than later even just to
> determine that."

## Done (commits)
* 1e83bd6c9 `docs/design/duel-s1-plan.md`: files, classes, threads, projections, channel, searched blocks, race leaf,
  batch-manifest form, defaults, gates, remaining S1 work.
* 0f17ba341 first vertical slice (WIP, NOT YET BUILT; every changed/new TU passed `g++ -fsyntax-only` against the
  control-mode build's deps):
  - `src/duel/DuelChannel.{h,cpp}`: Snapshot/Project (projections, number = 700000 + owner's number, nonland baked
    vanilla `"<name> (opp)"` with def_absent), Diff -> Msg (Life/Poison/Destroy/Exile/Bounce/Tap), Apply (via the new
    `ctrlinject::ApplyOwnerOp`), DefenderLeaf (race leaf), SearchBlocks (enumerate all declarations, resolve each on a
    copy with the real `ResolveCombatDamage` + forced plan, score), PrepareDuelState.
  - `src/duel/DuelRunner.{h,cpp}`: RunDuel; each side on its own helper thread (SideThread) for thread-local
    isolation; round loop; B forced to the opposite play/draw of A.
  - `src/ai/Blocking.{h,cpp}`: `SetDuelBlockHook` + `DuelForceScope` (inert unless a duel registered that exact state).
  - `src/core/GameEngine.{h,cpp}`: `BeginDuelGame`, `RunDuelTurn`; `DuelForceScope` just before the real combat's
    `ResolveCombatDamage`.
  - `src/core/ControlInject.{h,cpp}`: `ApplyOwnerOp(Destroy/Exile/Bounce/Tap)`.
  - `src/runner/BatchRunner.cpp`: `"duel"` job block (Job::DuelSpec), run in place of RunGame, `[duel]` stderr line;
    duel jobs default max_turns 15.
  - `CMakeLists.txt`: the two duel TUs in mtg-core, `test/unit/test_duel.cpp` in mtg-test.
  - `test/unit/test_duel.cpp`: projection, channel ops, damage-only channel, searched blocks (kill-and-survive,
    chump at lethal / no chump at 20, flier vs ground), full duel Stompy vs Goblins determinism.
* 423e7dc5e drop the committed line before every duel turn (reality interrupts); `scripts/duel_summary.py`
  (summarises `[duel]` lines: A/B/none/draw shares, mean round, A win share on play / draw).

## Build UPDATE (08:16 UTC): FINISHED, EXIT 0 -- `build/wt/duel/Release/{mtg,mtg-test}` exist (mtg 08:14, mtg-test 08:16).
Still do one incremental rebuild before testing (it may predate 423e7dc5e's DuelRunner.cpp edit). Step 1 below starts at the tests.

## Running job (as it was when the first agent stopped)
* Build: `bash scripts/box_lane.sh --slots 2 -- env -C .claude/worktrees/duel ./build.sh release -- --target mtg mtg-test`
  - box_lane PID **644280** (parent shell 644279). It was QUEUED in the lane behind two other 2-slot builds
    (ctrl-doubleblock, ctrl-keyword-audit) when I stopped; it is a child of my session's shell, so it may die with
    the session. Check `kill -0 644280`; if gone and no DONE marker, relaunch the same command (via
    `run_in_background`, never a timeout).
  - log `/workspaces/MagicDeckTester/build/scratch/duel/build1.log` (ends with `EXIT <code>`), DONE marker
    `/workspaces/MagicDeckTester/build/scratch/duel/build1.DONE`. The build started before 423e7dc5e's edit to
    DuelRunner.cpp may or may not include it: rebuild (incremental) after it finishes either way.
  - Binary will be at `/workspaces/MagicDeckTester/build/wt/duel/Release/{mtg,mtg-test}` (worktree build/ is a symlink
    onto the build volume).

## Remaining, in order
1. Build green (fix compile/link errors), then `mtg-test -tc="Duel*"` (the duel tests) and the full `mtg-test`.
   Run tests through `scripts/box_lane.sh --slots 2 --`. Expect possible fixes in SearchBlocks/Project (first real
   execution of all of this).
2. Goldfish identity check: manifest ready at `build/scratch/duel/identity/manifest.json` (5 control-replay jobs taken
   from the v4 pass4 manifest, 4 games each, ctrl_block rule + ctrl_inject; 7 plain goldfish jobs, 6 games each, d3
   b10; 62 games). Reference binary = `build/frozen/control-mode/1097c7d98be3/mtg` (its SRC_TREE == 4ffc3f4f8:src,
   verified). Run both from the duel worktree (`env -C .claude/worktrees/duel <bin> --batch <manifest> --threads 2
   --cards-json <its cards.json>`; for the frozen one also `MTG_HEURISTIC_DEFAULTS_FILE=build/frozen/control-mode/
   1097c7d98be3/src/ai/data/heuristic_defaults.env`), stdout to build/scratch/duel/identity/{base,new}.out, compare
   every job's `played avg digest units` (ignore ms/cpu). Must be identical.
3. Duel fixture: `build/scratch/duel/fixture.json` (Stompy Surprise A vs Goblins B, 20 games + 2 logged), then
   `build/scratch/duel/ee.json` (EE A vs Stompy Surprise B, 20 + 2 logged). `mtg --batch <m> --threads 2` via the lane;
   summarise with `python3 scripts/duel_summary.py <batch.err>`. Sanity: games resolve, losers at <= 0 life, blocks
   searched count > 0, `[duel-msg]` destroy lines after combats, deterministic across two runs.
4. Update `docs/design/duel-s1-plan.md` with results / any design changes; commit; push `wip/duel-s1` only.
5. Then the plan's section 6 list (sidecar race leaf + race objective for each side's search, channel counters/
   gifts/discard/edicts, cross-side statics whitelist, passive-opponent fold audit, projection-identity gate, the
   experiment driver).

## Defaults taken (also in the plan, section 4)
1. Defender blocks SEARCHED (enumerate all declarations, resolve each with the real combat code, score with a race
   leaf); `RulePlan` as a standing exemption is the USER's call (scoping doc Q1). Manifest `blocks: rule|none` exist
   only as A/B arms.
2. Each side clairvoyant on its own library, never sees the other's hidden zones (structural).
3. First-slice leaf = board-power race (survive, then kill fastest, then material); the sidecar-based opponent clock
   on one seeded determinisation comes next.
4. Each deck uses its shipped profile/keep table; EE its default route.
5. Each side's own search unchanged (turns-to-win, opponent passive, projected blockers modelled by RulePlan).
6. Projections carry no abilities; cross-side statics not yet modelled.
7. Unresolved at max_turns 15 = not won for A (`winner=none`).
8. B is forced to the opposite play/draw of A even when seed parities match (flagged `parity=forced`).
9. Channel messages apply to the owner right after the acting side's turn; the owner then re-searches.

## Measurements so far
None (nothing built yet). Box: 24 threads, a 24-thread control-mode replay (pass4, PID 599165) holds BOX.lock: do not
disturb it; everything goes through the lane at <= 2 slots.

## Open question for the USER (nothing waits on it)
* Scoping doc Q1 (blocks: searched vs RulePlan as a standing greedy exemption) remains open; searched is the default.
