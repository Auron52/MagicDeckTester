# mburn idea agent: handoff (2027-01-02)

Branch `wip/idea-mburn` (worktree `.claude/worktrees/idea-mburn`, base wip/ctl-int13ke 9e201dfc89). Deliverable doc:
`docs/design/duel-idea-mburn.md`: ranked ideas, per-card audit, cost drivers, the +1,737 s attribution, validation
plan and USER questions.

## Done (commits)
- 28b072b65c: the doc; W1 `MTG_DUEL_WINDOW_LANDFALL_HOLD` (OFF, lossy): `opresp::LandfallWindowCastAdmitted` in
  `src/ai/duel/OpponentResponses.{h,cpp}` (read in PairedBurnOptions); `test/unit/test_idea_mburn.cpp` registered in
  CMakeLists.txt; the analysis scripts in `logs/duel/idea-mburn/` (turns.py, dupvotes.py, mbcost.py).
- 9b55034293: doc script paths.
- 81af92a7f6: R1 `MTG_PHASE_REENTRY_NOPROG_STOP` (ON, sound fold): `execdrop::PhaseReentryRepeats` in
  `src/ai/ExecDropResolve.h`, guarded in `GameEngine::MainPhase` after the first pass and after each re-entry pass; unit
  tests; doc section 3b.
- This handoff commit. All pushed to origin/wip/idea-mburn.

## Pending syntax checks (NOT yet verified; run through the lane, 1 slot)
1. `OpponentResponses.cpp` + `test_idea_mburn.cpp`. Output:
   `/tmp/claude-1000/-workspaces-MagicDeckTester/e44065e6-6f8e-4ff4-a4af-7bdb887af71f/tasks/beti4v9af.output`
   (done when it holds 2 `rc=` lines). Logs: `build/scratch/idea-mburn/syn/`.
2. `GameEngine.cpp` + `test_idea_mburn.cpp` (with the R1 tests). Output: `build/scratch/idea-mburn/syn2.out`; DONE
   marker = a final line `DONE`. Logs: `build/scratch/idea-mburn/syn2/`.

If these tmp paths were lost with the session, re-run:
`bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 build/scratch/idea-mburn/syntax.py build/wt/ctl-int13k/compile_commands.json build/scratch/idea-mburn/syn3 1 <worktree>/src/ai/duel/OpponentResponses.cpp <worktree>/src/core/GameEngine.cpp <worktree>/test/unit/test_idea_mburn.cpp`

Risks to check in the results:
- `c.site->blocks` element type in the W1 lambda (copied from CreatureTargets' usage).
- `std::uint64_t` in GameEngine.cpp: ExecDropResolve.h includes `<cstdint>`.
- In the test, GameState default construction plus ProgressStamp (it calls `state.Opponent()`; players is a std::array,
  so this should be fine).
- No anonymous-namespace link risk: the new functions are in namespace opresp (non-anonymous, defined after the
  reopened namespace near "SacDrawSurplusOn") and inline in ExecDropResolve.h.

## The re-entry loop (the coordinator's urgent item): findings
- Set11 (int13j binary, which has neither source fix) has four MBurn turns with 54-63 byte-identical NC-K votes, all main
  1 (`pre=1`). The AB arms of Cyclone__MBurn__00 (seed 11610091, T2/T3) show 27-63 per turn. This is ~900 s in the
  fresh games alone.
- Mechanism: the section snapshot was taken before MergeStagedIntoHand, so a staged LUtS card read as "gained". The
  breakpoint armed, giving `m_bp_resolve`. `GameEngine::MainPhase` then re-entered up to
  `bp_reentries = library + hand + 8` (= 61-62, the "guard near 64"). Each re-search played `<pass>` and re-armed.
- The source fix is ALREADY in int13kb/int13ke: s11fix-vote2 B (54ee27677d), `MTG_EXEC_SECTION_AFTER_MERGE` and
  `MTG_BP_RESOLVE_NOPROG_FOLD`, both ON. `strings` confirms they are absent from mtg.s11 and present in mtg-int13kb.
- R1 is the loop-level backstop for any other no-progress re-arm path, e.g. the post-entry `pe_blind` site at
  AIEngine.cpp ~13610, which has no executor fold.
- Replays for the parent (not run): see doc section 3b. Use S11__Cyclone__MBurn__01 with stop_after_round 4, and
  AB__ctl__Cyclone__MBurn__00 with stop 3, once with defaults and once with the two s11fix-vote2 flags =0.

## Remaining, in order
1. Read both syntax results and fix any error; commit and push.
2. Parent: fold wip/idea-mburn (CMakeLists test line is a union with the other idea branches), build, and run
   `mtg-test -tc="idea-mburn*"` and the section 3b / section 4 replays.
3. Design items, not built (doc section 2):
   - A: window pass-branch re-price `MTG_DUEL_FOV_OWNTURN_PRICE`, top rank;
   - B: no-win land-keep tie order;
   - C: burn target ORDER hook;
   - D: mana-aware leaf burn term.
   Each needs the USER questions in doc section 5.

## USER rulings relied on (verbatim, from the FIX-BRIEFs)
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."
- "We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of those."
- "If these give us the same decisions with less time then sure." (FC_R_CARRY / FIT_CAL_ZERO / FIT_CAL_REUSE)
- 10 (Burn targets): "That kind of makes sense, though some of your examples are dubious. Hitting a creature like Curator
  rather than face is usually a very bad idea. It's a different story if casting Searing Blaze, though. There we need a
  target and may take advantage of a poor target to get the face damage through."
- 11 (Burn T1 land): "For a turn 1 land I would always play mountain over a land like Fiery Islet unless I need the other
  colour. (we don't in burn)"
- "I would rather not cut the counterfactuals in any significant manner."
- Speed: "Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we
  don't want it taking longer than a minute to make its plays."

No running jobs of mine other than the two lane syntax checks (pids are not needed; they exit on their own).
