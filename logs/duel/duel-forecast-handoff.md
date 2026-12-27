# Duel forecast fix: handoff (2026-12-27)

Worktree `.claude/worktrees/duel-forecast`, branch `wip/duel-forecast` (pushed). It is based on origin/wip/ctl-int9
18efb911a. The findings doc is `logs/duel/duel-forecast.md`; read it first.

## Done
- 41ba8d645: the fix (three levers, all default ON) plus `test/unit/test_duel_forecast_threat.cpp`. The 6 forecast test
  cases pass.
- feb833a7e: the findings doc. The tip after that holds the doc updates.
- Full unit suite: 5886/5887 pass. The one failure is the split parity test "Duel human side over the split" (Cyclone vs
  EE, seed 22). Root cause: a pre-existing split gap that the fix exposes (`ScratchX` samples X's hidden zones, while
  the in-process FovForecast in an nc-off duel reads X's real ones). Details are in the doc. The test is left unchanged;
  that is an open question for the parent.
- Identity check: passed. With the levers off, the fix plays as 18efb911a; non-Cyclone games are byte-identical.
- bigq A/B jobs written (NOT activated): `build/scratch/bigq/jobs/5x-forecast_{base,tip}.job.pending`, dirs
  `build/scratch/bigq/forecast_{base,tip}`, report `python3 build/scratch/bigq/forecast_tip/report.py`. Both arms run
  the same binary; BASE sets the three levers to 0.

## Running
- Lane job: the 16 set6 Cyclone games on `build/scratch/fcast/new_bin/mtg`, 2 slots, writing to
  `build/scratch/fcast/rerun_new/` (out.txt, err.txt, trace/). `rerun_new/DONE` appears when it finishes. It is SLOW:
  CEN__Cyclone__EE__00 was still at round 4 after 1 h (base took 32 min for the whole game). The rest may take hours.
- Compare against the "before" traces in `build/scratch/ctl-integrated/probe_ctlint5/trace`. Base reproduces the probe
  digests. Tools: `build/scratch/eeplay/tools/diverge.py <old_trace_dir> <new_trace_dir> <job>`, and the per-side
  `<job>_gi<N>_{A,B}.txt` step lists.

## Re-run status at handoff (14:30Z)
Done: Stompy__Cyclone__00 (changed; verdict in the doc), Stompy__Cyclone__01 (unchanged), Cyclone__EE__01 (unchanged,
+50% wall). Cyclone__EE__00 is at round 7. 12 games remain.

## Remaining, in order
1. When `rerun_new` games finish, judge each changed decision. Fill in "RERUN_PENDING" in the doc. In particular:
   does EE still Oblivion Ring its own Utopia Sprawl at round 3 in CEN__Cyclone__EE__00? (The probe has it at T3;
   EE won that game at round 7.) Note the wall-time increase per game.
2. Commit and push wip/duel-forecast (never a shared branch).
3. Report to the parent: branch + tip, fixes, tests, the split-parity test failure, re-run verdicts, the A/B job pair,
   open questions.

## User rulings (verbatim, as relayed)
- "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
- Mulligans are taken into account when modelling the opponent's hand; revealed cards are tracked (the opponent-model
  agent did this on wip/duel-nckeep; do not redo it).
- Stone Brain may use the decklist plus revealed cards (Q-B5-6).
- No greedy pick in the search window. Heuristics only in providers, only to restrict or order. "Do nothing" always
  stays an option.
- Subagents never push shared branches.
