# Orchard pre-cast tap -- handoff (2026-12-10)

Branch `wip/orchard-pretap` (worktree `.claude/worktrees/orchard-pretap`, based on wip/coin-admit b49121dee).
Scratch: `/workspaces/MagicDeckTester/build/scratch/orchard-pretap/games/` (manifests, *.out per arm, cmp.py, tr.py).

## USER ruling (verbatim, 2026-12-10)
"There should be no cost to Stuffy Doll or Hinata, since you can just tap it to make the spirit. The Defense of
the Heart case is a different story and will have to be fixed as you said. In particular tapping it in the upkeep
won't do the trick because it checks the condition at the start of upkeep to decide whether the trigger goes on
the stack and upon resolution of the trigger to decide if it fires."

## Done
* `ea0060cbd` -- MTG_ORCHARD_PRECAST_TAP (default ON, rules fix; CR 601.2c/f/g):
  - `TurnSolver::IsOrchardPreCastTap(a)` (BankManaTap on a taps_spawn_opp_token source; single flag reader).
  - ApplyPlanDirect + AIEngine::TakeTurn apply those taps at the IsPreTrickPut point (before prepay and casts)
    and filter them from the trailing pass (lockstep); skipped under the human's own ordered sequence.
  - `SameTurnAffinityDiscountFor`: +1 creature per such tap for cost_less_per_creature_on_battlefield (Act).
  - Unit tests appended to `test/unit/test_rfx_pipeline.cpp` ("Forbidden Orchard: tap it, then Blasphemous Act
    for {2}{R} -- offered, paid, lockstep", "...IsOrchardPreCastTap names an Orchard BankManaTap only").
* `9432537cd`: `MTG_HINATA_ORCHARD_TAP_PRUNE` lever (DEFAULT ON = prune unchanged; =0 lifts
  HinataProvider's Orchard BankManaTap prune) for the measurement below. No play change by default.

## Per-game results (41 PERSISTS games from claude-coin/classify_{smoke,regression}.log; one pooled batch per
binary, threads 2; old = build/wt/origin-base, unfixed = coin-admit b49121dee, fix = ea0060cbd)
Means: old 3.95, unfixed 4.90, fix 4.12. 31 of 38 Stuffy games return to the old turn, incl.
stuffy_smoke_d5_s1001 gi6 (T3). Remaining slower with fix:
| game | old | unfixed | fix | 4x | 16x | note |
|---|---|---|---|---|---|---|
| stuffy_regression_d5_s2002 gi101 | 4 | 5 | 5 | 4 | 4 | budget churn (recovers) |
| stuffy_smoke_d5_s1001 gi78 | 5 | 6 | 6 | 5 | 6 | churn-ish; draws diverge T3 |
| stuffy2hg_regression_d5_s2002 gi3 | 7 | 8 | 8 | 7 | 7 | budget churn (recovers) |
| stuffy_regression_d5_s2002 gi38 (+d3, +2hg) | 4 | 5 | 5 | 5 | 5 | d8 b0 = 5. T1 hidden-info choice: old cast Loran's Escape (scry), new Nomads; draws diverge T2. In the new physical game Nemesis is drawn T4 and Nemesis+Act on 3 lands is unpayable -> T4 impossible. Variance, not a defect. |
| hinata2hg_regression_d5_s2002 gi45 | 5 | 6 | 6 | 6 | 6 | d8 b0 = 6. Draws diverge T2 (Gamble/Ponder shuffle; old T2 Orchard+Ponder vs new Monastery+Sol Ring). |
| hinata_regression_d3/d5_s2002 gi26 | 6 | 6 | 6 | | | NOT slower on this replay (classify said 6->7; likely tier timing). |

Coin Flip (depth 5, budget 20, profile, max_turns 8): seed 1011 gi10 T3/T3 identical digest, units 8509/8509;
seed 3003 gi0 T4/T4, units 66199 (unfixed) -> 33511 (fix).

## Remaining (in order)
1. Hinata prune A/B: `games/hin_ab_manifest.json` (held-out seeds 770001 d5 x200, 2HG 771001 x100, d3 772001
   x100). Run the fixed mtg twice (MTG_HINATA_ORCHARD_TAP_PRUNE unset vs =0), compare avg turn + units.
   Provider prune = USER's call: report numbers + recommendation. Known gap: Hinata's target-count discount
   (HinataAvailableTargets / Crackle declared count at enumeration) does NOT credit a same-plan Orchard Spirit,
   so with the prune lifted the pricing is conservative (under-credits by 1 target); a credit like the Act one
   would be the follow-up if the lift is adopted.
2. Unit run DONE: `mtg-test -tc="*Orchard*,rfx*"` 102/102 pass; the new Act test FAILS with MTG_ORCHARD_PRECAST_TAP=0 (checked=0), so it discriminates. Full mtg-test not run (parent: 5 pre-existing base failures, fixed by 47eca971f).
3. Optional: held-out Stuffy A/B unfixed vs fix (the 41 games are a selected sample).
4. Continuations: Orchard BankManaTap inside a breakpoint CONTINUATION plan still applies in that continuation's
   trailing pass (only the top-level plan hoists, like IsPreTrickPut). Not seen to matter in these games.
