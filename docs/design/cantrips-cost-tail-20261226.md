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

## Lever (a) built: MTG_REPEAT_ABORT_SKIP (2026-12-26, 92d4d2625, DEFAULT OFF, USER-owned)

**The rule.** A decision root's pass k aborts at the proportional overrun ceiling or the priced ceiling, with no
anytime rescue. Later decisions of the same root kind, in the same turn and phase, then do not start pass k or any
deeper pass, and commit what they hold. The root kinds are the FullSearchLine ladder (including the p18 b1/b2/b3
bootstrap sites) and the SolveWithLookahead root (where pass 0 always runs).

**Scope and inertness.**
- It applies only to real decision roots: never a rollout, a nested solve, or a mulligan trial game (`t_probe`).
  The memory is per thread and cleared per game. The logic and its unit tests are in `src/ai/RepeatAbortMemory.h`
  and `test/unit/test_repeat_abort.cpp`.
- It is inert at an unlimited budget: no ceiling can trip there, so nothing is noted, and Skip() refuses a null or
  unlimited budget.
- It has a heurarm slot, so one manifest can run both arms. `MTG_REPEAT_ABORT_TRACE=1` prints notes and skips.

**What it hits.** In every traced tail game the repeated abort is FS **pass 1** (`H1` status 1). The pass runs to
the 450k ceiling, and its units are almost all rollout leaves. The turn re-solves after each cantrip draw, and every
re-solve aborts the same pass again.

**Screen** (the 11 kept-7 tail games, one pooled batch, `build/scratch/cantrips-land/ras/screen.*`).
- ON vs OFF: the turn sum stays 65 -> 65, with **identical digests in all 11 games**.
- Units 50.09M -> 40.78M (**-18.6%**). Wall 1,997 s -> 1,656 s (-17.1%).
- The OFF digests equal the old base binary's, so the lever is inert when off.
- Four games never abort and are unchanged.

**Held-out paired A/B** (`ras/ab.*`).
- Setup: Cantrips d5 b20 with the profile, seeds 7262001+off, game_index = off, 100 games per arm, arms innermost,
  one batch.
- Results:

  | arm | games won | avg turn | units/game excl. bottoming | CPU/game excl. bottoming |
  |---|---|---|---|---|
  | OFF | 100 | 5.1800 | 597,723 | 24.56 s |
  | ON | 100 | 5.1800 | 539,794 (**-9.7%**) | 22.17 s (**-9.7%**) |

- **All 100 digests are identical.** There is no slower game, so nothing needs a ladder replay.
- Bottoming units are identical on both arms (269.7M), so bottoming is untouched.
- The skip fired 21 times: 14 at FS roots, 7 at SWL roots.

**Effect on the gate.** Applying the screen's per-game savings to the regression rows' tail games gives an estimate:
- cantrips d5 s2002: -9.6% units excluding bottoming.
- cantrips d5 s3003: -8.4%.
- That would move 0.71-0.73x Hinata to about 0.65-0.66x, right at the 0.65x bar.
- This is an ESTIMATE, not a gate measurement.

**Status.** Play-identical on 111 games, but not proven play-identical in general. A skipped pass might have
completed on the new board, and the cache state differs. So it stays default OFF until the USER decides.

## The idwaste in the no-win SWL fallback (task 2, 2026-12-26)

Question: is any of the "idwaste 17.3M units" in s2002 gi45 T3's SolveWithLookahead fallback soundly removable
(byte-identical play)? **No.** Measured with `MTG_NESTED_LA_STATS=1` (b996a1330, print-only) on gi45 and gi56, plus
the census rows:

- **The number is a counting artifact, not 17.3M units of work.** `idwaste_units` adds `Used() - used_before` for
  every aborted pass, and nested solves under a finite budget all share the decision budget. When the priced
  backstop (`MTG_DECISION_PRICED_X`) trips, every open nested solve bails (`nested_bail`, LaNestedBailOn), and each
  open level books its own inclusive span. The 1,122 "aborted passes" overlap: the decision itself spent 2.31M units.
- **The SWL root never left pass 0.** Its census row has `idpass_starts = 0` (the pass ceiling is armed only for
  pass >= 1). So no deeper pass was aborted and rolled back. Pass 0 ranks the candidates with greedy rollouts, and
  the backstop cut it partway through.
- **All 2.31M units are inside ONE first-level nested solve.** That solve is a PrepPlyMerge stub-endpoint search at
  the host pass's fidelity (depth 1, a single pass): `[nla] ... k1:2/2312600/0/...` (2 calls; the second is a memo
  hit or trivial). The other two decisions of the turn (2.36M, 2.20M) look the same. First-level nested solves run
  ONE pass each (`passes == calls` on every row), so no superseded iterative-deepening pass exists at that level to
  reuse. About 77% of the units are main-preparation DFS children (`u_dead_cross`). The earlier census already
  showed these to be forced applies (1.02 children per node).
- **No repeated identical nested solve is expensive.** After fixing the repeat key (now BuildDedupKey; CensusStateKey is 0 with the census off),
  every first-level repeat (the same board, phase, depth, horizon and gate earlier in the decision) costs 0-170
  units. On every expensive decision of gi45 and gi56, the costly nested solves are unique. So a per-decision result
  memo, even one charging the recompute's units, would buy nothing here.
- **Why none of it is byte-identical to remove:**
  1. The work before the trip decides where the trip lands, and so which candidates are scored on complete
     rollouts. Removing any of it moves the trip point and changes the committed plan.
  2. The work after the trip is already near free: every later nested solve bails at its first check.
  3. A cut endpoint search cannot be memoised. Its pick is a placeholder that depends on where the budget ran out,
     which is why `prepplymemo` refuses to store it. Completed endpoint searches are already memoised per decision.
  4. Skipping warm-up passes of deeper non-gated nested ladders would change the unit meter that the root's start
     gate and the nested exhausted-budget admissions read. It would also remove the rollback target that a nested
     bail falls back to. So it changes budgeted play and is not an identity fold.
- **What does remove it is a re-price, and re-prices are lossy and USER-owned.** The handoff's lever (c) is one: a
  no-win FS fallback gets the leftover FS budget or a smaller priced X. MTG_REPEAT_ABORT_SKIP does not reach these
  fallbacks: it records the SWL root's pass-0 trip, but pass 0 always runs (it is the ranking every deeper pass falls
  back to), so each same-turn re-solve repeats the ~2.3M fallback. gi45 saves only its three repeated FS pass-1
  aborts (1.34M).
