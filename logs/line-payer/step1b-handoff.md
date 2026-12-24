# Line payer step 1b: handoff (2026-12-24)

Branch `wip/line-payer-20261224`, worktree `.claude/worktrees/line-payer`. Report: `logs/line-payer/step1b-report.md`.

## Done
- c0bcbe4de live line backtracker behind `MTG_LINE_PAYER` (default off), rollouts split behind `MTG_LINE_PAYER_ROLLOUT`.
- d8764a9b9 plan checkpoint.
- 551b9c991 live non-restartable frames record nothing (perf only; digests identical, k2 == k1), unit-test include fix, recovery manifest script.
- Report commit (see git log after 551b9c991).
- Applier only (`ApplyPlanDirect` wrapper: search, rollouts, real play via ApplyPlanLive). NOT done: payability walks
  (`SubsetPayableAsExecutedImpl`, `SeqWalkFixedOrder`, `OrderPrepaysWholeTurnImpl`) and continuation sections
  (`BindContinuationLineSeeds`).

## Remaining, in order
1. If ab2 had not finished when this was written: see the report's block-2 section; it is filled in once ab2 lands.
2. Walks: run the same backtracker in the three payability walks (they currently disagree with the applier only where
   the applier now repairs a drop: check the walk's verdict against a live apply on the oracle corpus).
3. Continuation sections (`BindContinuationLineSeeds`): ~97% of the 3,035 line-keep "last" firings are casts that open a
   breakpoint (Ponder, Preordain, Brainstorm, Stroke, Tandem Lookout, Gitaxian Probe); covering them needs cross-frame
   lines (restart at the outer apply) — USER ruling says past a breakpoint the payer pays as today, so raise it.
   ~2.5% protect activations (Generator Servant, Wirewood Lodge, Signet) -> needs activations in the line.
4. USER decision on adoption (search-only arm, then rollouts arm) and on deleting the first rungs (LINE_KEEP_CRIT/ROCK/
   SEQ_WALK, LINE_SPARE_TIGHT, PREPAY_FLOAT_POOL, RAMP_FEED_ROUTE are subsumed on their pinned unit boards).

## USER rulings (verbatim)
- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used to significantly speed up convergence."
- "a full line payer does not replace smart payment on smaller lines. This is especially true for the non-clairvoyant player using the viewer and non-clairvoyant 1v1 play"
- "Most cases we want to be solved without any extra search." and "If there are ordering issues I think we can take those up explictly. I don't want to search every order."
- The mana oracle stays a separate implementation: the payer must not reuse oracle code.
- "With the extra search I think it could be okay under some circumstances, but I would want to review them because we want to keep this to a minimum."
- "I would rather cost CPU than quality" and "the biggest concern is that we struggle to support the new case without breaking something else."
- "I would probably split them to start, since our primary target is the search. Then we can make a call on whether the rollouts should be impacted based on the data and on other costs."
- Adoption bar: "+1 is not neutral. 0 is neutral."

## Jobs / scratch
Scratch `/workspaces/MagicDeckTester/build/scratch/line-payer/`. Binaries mtg.lp1 (c0bcbe4de), mtg.lp2 (551b9c991),
mtg-test.lp2. Runner `run_1b.sh MANIFEST TAG THREADS NEWBIN BASEBIN arms...` writes `<TAG>.<arm>.out/.err/.DONE`.
Block 1 = ab1 (seed 8100001), block 2 = ab2 (seed 8200001), 15 decks x 400. Compare:
`python3 logs/line-payer/ab_compare.py <off.out> <on.out> [--moved FILE]`. Recoveries: `make_recovery_manifest.py` + `run_rec.sh`.
