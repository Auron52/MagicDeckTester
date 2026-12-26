# Cantrips search cost excluding bottoming: where it goes (2026-12-26)

Branch `wip/cantrips-land-20261225`. Binary: 65ec6a348 + diagnostics 395720e09 (play-identical).
Context: the suite cost gate failed at 4.23x Hinata, mostly from bottoming (80-85%). The USER bar of 0.65x Hinata
excludes bottoming. This page covers the part that remains. Do not touch bottoming before the mulligan profile.

## Per-game split (regression d5 rows, 20 threads, shared box)

Measured by re-running the three searched Cantrips rows with the new `bottom_ms=` / `bottom_units=` fields on
SLOW-GAME lines (`build/scratch/cantrips-land/split/`). Digests are identical to the gate run.

| row | games | excl-bottoming ms/game | excl units/game | top-5 share of excl ms | median excl ms |
|---|---|---|---|---|---|
| cantrips d5 s2002 | 60 | 42,479 | 887k | 59% | 14.4 s |
| cantrips d5 s3003 | 60 | 26,258 | 555k | 46% | 13.0 s |
| cantrips2hg d5 s2002 | 30 | 28,427 | 600k | 63% | 14.0 s |

- **The excess is a tail, not broad.** Kept-7 games cost 4-15 s at the median. The top 5 games of each row are 46-63%
  of the excluded-bottoming cost, and every top game kept 7 cards (bottom_ms = 0).
- **2HG is not dearer than 1v1 per game** (28.4 s against 34.4 s pooled). The same seeds are the tail in both shapes
  (gi29, gi17 and gi6 of s2002). Its 1.13x reading is against hinata2hg, which is cheap (26.6 s, against 48.5 s for
  Hinata d5). Measured the gate's way (worst Cantrips shape over worst Hinata shape), excluding bottoming gives
  0.71-0.73x, and the 1v1 d5 shape drives it.
- Bottoming units count in the game meter: one game (s2002 gi53) spent 52.0M units in bottoming.
- Units are not exactly repeatable between two 20-thread runs: s3003 read 211,023,948 and then 211,023,934 units,
  with the same digest.

## Where the tail's cost is (11 single-game replays, census + prep census + node-kind)

The replays are in `build/scratch/cantrips-land/replay/` (`cr_*`: `.census.tsv`, `.err`). The games are s2002
gi45/29/34/17/6, s3003 gi28/56/38, and 2HG s2002 gi29/17/6.

- **95% of the tail games' wall is in 109 of 288 decisions that ran past 5x their budget** (18,000 units at b20):
  - FullSearchLineHybrid decisions: 96 of them, 66% of the wall. Many stop at exactly 25 x 18,000 = 450,000 units,
    the proportional overrun ceiling (`kOverrunBudgetMult`).
  - SolveWithLookahead fallbacks (run on a fresh budget when FS verifies no win): 13 of them, 29% of the wall. These
    reach 2.2-2.4M units and 80-120 s each, and stop at the priced backstop (`MTG_DECISION_PRICED_X` = 100, about
    45 s of priced work). Most of it is nested iterative-deepening waste: one decision recorded `idwaste_units`
    17.3M across 1,122 discarded nested passes.
- **Same-turn re-solves repeat the blow-up.** After each cantrip draw the turn is re-solved, and every re-solve runs
  into the same ceiling again. For example, s3003 gi56 T3 had 5 decisions at 450,051-450,340 units, and s2002 gi45
  T3 had three FS + SWL pairs of about 2.8M units each.
- **About 70% of the units are main-preparation DFS children** (the native priority walk after each cast). They
  are billed at unit site `dead_cross` (`ConsumeAt(budget, unitsite::kDeadCross)` in MainPreparationPlans), not at
  boundary fans. With every cantrip prune ON the walk is almost all forced steps: prep census on gi45 shows 7.56M
  nodes and 7.74M children (1.02 per node). Pass has 5.45M children and SpellResolve 1.61M.
- Upkeep boundary fans are not the cost. Every upkeep menu met is a singleton Pass (`MTG_UPKEEP_OFFER_STATS`: 3,590
  offers in a 14 s game, all width 1), because the response prunes remove the instants.
- **Per node, the profile is flat.** In a flat `perf` profile of s2002 gi6, the biggest symbols are BuildSimKeyBase
  (5.9%), the GameState copy (3.3%) and CollectActions (3.1%). **Exception unwinding is about 5.5%**: libgcc_s
  4.2% plus `__gxx_personality_v0` 1.3%. A 4.6 s game throws 16,183 exceptions, nearly all `NativeMainCompleted`
  from the `apply_one` wrapper in ApplyPlanDirectBody (TurnSolver.cpp, after `run_continuation()`). Each native-main
  window ends by throwing through every enclosing cast frame.

## Measured lever: overrun multiplier (existing env lever, kept-7 games only, so bottoming is untouched)

`build/scratch/cantrips-land/mult/`: 11 tail games, single thread, 18 in parallel.

| arm | total wall | turn sum | slower games |
|---|---|---|---|
| base (25x) | 2,280 s | 55 | - |
| MTG_OVERRUN_MULT=10 | 1,958 s (-14%) | 57 | 2HG gi6 T5->6, s3003 gi56 T5->6 |
| MTG_OVERRUN_MULT=5 | 1,632 s (-28%) | 58 | 2HG gi6, s2002 gi6, s3003 gi56 (each T5->6) |

The lever is weak and lossy. The three costliest games (gi45, gi29, gi34) barely move, because their cost is the SWL
fallback, which the priced backstop bounds, not the unit ceiling. The lever is also global: it moves every deck and
bottoming trials. Not proposed.

## Proposals

There is no sound collapse with a large saving here. The forced prep steps are real applies (their units are work,
not waste), and the upkeep fans are already cheap.

1. **Throw-free native-main completion (sound, byte-identical, per node).** Replace `throw NativeMainCompleted{}` with
   a completion flag that every `apply_one` caller in ApplyPlanDirectBody checks and returns on. The ceiling on the
   saving is about 5% of wall on every owned-stack deck. The refactor is risky: there are many call sites inside
   nested lambdas. Prove it with digests plus units on smoke.
2. **Abort memory for same-turn re-solves (lossy re-price, user-owned, lever default OFF).** Suppose a decision's
   pass k aborts at the overrun ceiling with no anytime rescue. The next decision of the same turn (a re-solve after
   a draw) then does not start pass k. It is inert at unlimited budget (no ceiling there). Expected saving: up to
   450k units per repeated FS decision. Measure it held-out and paired, then run slower games up the ladder.
3. **Start-gate growth for owned-stack decks (lossy re-price).** The gate admits passes that then cost 25x their
   estimate. A growth estimate learned from the same decision's earlier passes (or the previous decision's) would
   refuse them. It is inert at unlimited budget.
4. **Fallback budget after a no-win FS (lossy, user-owned).** The SWL fallback gets a fresh budget plus its own
   priced backstop, so a no-win FS decision costs about two decisions. One option is to hand the fallback what is
   left of the FS budget, or to give it a smaller priced X. It risks quality (the fallback is "the baseline turn").

The adoption bar for 2-4: every slower game recovers at d8 b0, every deck is net <= 0 on a large held-out sample, and
the change must apply to budgeted play (no unbudgeted-only gates).
