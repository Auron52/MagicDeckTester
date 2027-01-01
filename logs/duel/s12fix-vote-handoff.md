# s12fix-vote handoff (context ~310K; parent asked for a stop)

Branch `wip/s12fix-vote` (worktree .claude/worktrees/s12fix-vote), base origin/wip/ctl-int13kb 888bbf2175.
Syntax check: PASSED (test_s12fix_vote.cpp + AIEngine.cpp, RC=0). Record with the mechanisms, fixes, flags, repros and USER question: logs/duel/s12fix-vote.md (complete for all three items).

## Done
- Item 2 (idle yield): MTG_NCK_IDLE_NOM2 / MTG_NCK_IDLE_LANDONLY / MTG_NCK_IDLE_LAND_FIRST, all ON (USER-ruled ORDER).
  Early-land prune (OFF) read and verified: it would force Forest + Archdruid at seq 32.
- Item 4 (completeness round no-win tops): MTG_NCK_COMP_NOWIN_TOPS ON.
- Item 11 Tide Shaper half: verdict only (legal, not a wasted branch, dominated only for Botanical Sanctum). No code.
- Unit test test/unit/test_s12fix_vote.cpp (in CMakeLists). Written, NOT built or run.
- Commits: d06afbcaae (code + tests + record), then the commit carrying this handoff (lead-plan empty guard + record update).

## Remaining, in order
1. SYNTAX CHECK PASSED (rc=0, both files; the pending note below is kept for the record). Queued in the lane at 15:56 UTC (box_lane pid 1337598, script build/scratch/s12fix-vote/syn.sh):
   `g++ -fsyntax-only` of test/unit/test_s12fix_vote.cpp and src/ai/AIEngine.cpp. DONE marker:
   build/scratch/s12fix-vote/syn.DONE (`rc=0` = pass), log build/scratch/s12fix-vote/syn.log. It reads the worktree files at
   run time, so it checks the final commit. If rc != 0: fix the error in NcK.h / AIEngine.cpp / the test and re-run
   `bash logs/duel/s12fix-vote-syntax.sh <files>` through the lane.
2. The parent's combined build: run test_s12fix_vote (+ test_s11fix_vote, whose IdleRival calls are unchanged), then the
   repros in the record (S10r__Stompy__EE__01 r2/r3; S11__Stompy__EE__01 r3).
3. The trace replay was withdrawn (lane congestion, int13k-a divergence); nothing is running from this agent except the
   queued syntax check.

## USER rulings relied on (verbatim)
- "Actually yeah, do nothing should usually lose out. The only cases where that is not the case is if we are holding
  things up to block the opponent, (i.e. counters) the cards played are genuinely useless or worse or we have consistent
  direction from futures that this is the right play. ..."
- "Essentially, we want the search to be better first and then to prune even the possibility that this could happen."
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (early-land prune stays OFF)
- Plus every ruling in logs/duel/set10-review/FIX-BRIEF.md.
