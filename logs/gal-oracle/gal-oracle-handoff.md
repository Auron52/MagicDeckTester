# gal-oracle handoff (Galadriel mana-oracle CPU)

Branch `wip/gal-oracle`, worktree `.claude/worktrees/gal-oracle`. Scratch S = `/workspaces/MagicDeckTester/build/scratch/gal-oracle/`.
Brief: `/workspaces/MagicDeckTester/build/scratch/gal_oracle_brief.txt` (read it first).

## Where the time went (measured)
- Gate binary (gate-1128 PGO), seed 30076004 T4 m1 (264 plans): 21,314 applies but 4.38 M verify payments + 3.32 M state
  keys, 72 CPU s. 45 distinct payment tables (memo served 233 more), ALL cut at the 131,072-probe ceiling -> every plan
  UNMODELED "payment enumeration capped" (S/x2.err: pay-probes trace).
  * {1}{U}{G} (Galadriel) tables: 25 x 131k probes, 50 options each. Board: 4 Rumble Arena + 4 Crystal Grotto ({1},{T}: any
    colour) + Temples. ExtendFed (one converter tap at a time, every face, recursing on every paying extension: ~4^8 per
    paying set) and Verify's retries of a failing fed set (every order, then every named feed colour, MTG_ORACLE_FEED_COLOR
    458632474): 8! reorders for the first failing 8-converter leaf. Cap fell after TWO paying sets (S/x3.err level-4 trace).
  * Crackle with Power X=14 ({X}{42}{R}{R}): 16 x 131k probes, 15 options each; every colour assignment of every Temple
    class verified (pre-tap keys differ), plus ExtendSurplus (Skerry UU multi-unit) supersets.
- Heavy gate games (1,000-3,000 s) are CAPPED-DECISION at T4/T5 m1 on 2-cast plans ({land + Galadriel + Galadriel}): every
  first-payment frontier is incomparable and needs its own second table.

## Cuts (src/ai/ManaOracle.cpp; tests in test/unit/test_mana_oracle.cpp, last 4 cases)
1. MTG_ORACLE_FED_ZERO_FOLD (ON): no ExtendFed under a paying set that left nothing floating (dominated extensions only).
2. MTG_ORACLE_PURE_FACE_FOLD (ON): exact-cover pure-face assignments of already-paid copy counts are counted, not paid
   (byte-identical tables).
3. MTG_ORACLE_TAP_GOAL_FOLD (ON): a frontier with fewer untapped lands of a monotone class (always-enters-tapped names,
   no untapper/changer) than the engine's end board is not expanded; redo in full if not covered or any unscripted outcome.
4. PreKey: stable counting sort instead of a per-class scan (same key).
Check modes: MTG_ORACLE_FED_ZERO_FOLD_CHECK, MTG_ORACLE_PURE_FACE_FOLD_CHECK, MTG_ORACLE_TAP_GOAL_FOLD_CHECK.

## Status (2026-11-29 ~10:40 UTC)
- Commit 72bd1f9f4 (WIP): the three folds + PreKey sort + 4 unit tests (tests NOT yet compiled/run: only `--target mtg` was
  built). Binary of that tree (+ a pay-probes `fz=` trace field, committed with the handoff): S/mtg.q2.
- What the folds did on seed 30076004 T4 m1 (S/d3.err vs gate S/x2.err; one decision, same play digest e5b3bca1120610bf):
  * Pure-face fold: works (X tables' 3.7 M base verifies of exact-cover assignments counted, not paid); tables identical.
  * Fed zero fold: fires (30 of 80 paying sets in the {1}{U}{G} tables), but the tables STILL cap at 131,072 probes:
    the other 50 paying sets have a LEFTOVER (the DFS adds m copies of a class at once, so {U, G, C, C} is a base set
    beside {U, G, C}), and ExtendFed under a leftover set is the full ~4^8 ordered-face tree (fed=131,070 site-1 verifies
    per table, 1 probe each; the reorder/feed-colour retries are no longer the bulk). The decision now makes 442 K applies
    (21 K on the gate binary) because each capped table yields 230 options instead of 50: it is still UNMODELED-capped
    everywhere, 45-49 CPU s.
  * Tap goal fold: eligible on 262 plans but folds nothing on single-cast plans (no frontier below the root). Its target is
    the 2-cast plans of the CAPPED-DECISION games: S/q55 (fold ON) and S/q55_tgoff (fold OFF), seed 30076055 (gate: 1,756 s,
    T4 m1 CAPPED-DECISION on {land + Galadriel + Galadriel}) -- RESULTS PENDING when this was written (see below).

## Remaining, in order
1. Read S/q55.out/.err and S/q55_tgoff.out/.err (`python3 logs/gal-oracle/topdec.py S/q55.err`; tap-fold summary line in
   .err; digests must match). If the tap fold cuts that decision, keep it; if a TAP-GOAL-FOLD-CHECK run shows mismatches
   (run S/arm.sh with MTG_ORACLE_TAP_GOAL_FOLD_CHECK=1), fix or drop it.
2. THE OPEN COST: ExtendFed under a paying set WITH a leftover (the {1}{U}{G} tables). Ideas, none implemented:
   (a) the dominance argument does not close for a leftover (the table records each sequence's FIRST paying feed
       assignment, so a shorter chain need not hold the same leftover); (b) a post-tap-key memo on ExtendFed nodes whose
       base order PAID is exact (same post-tap board -> same result, seen) but saves only the payment + key, not the board
       copy; (c) dedupe ordered face sequences within a class (copy swaps) -- exact only if the default feed's trajectory
       is order-free, which it is not in general. A real cut probably needs either a proof that extensions deeper than
       the leftover size are dominated by an in-table result, or a cheaper pool-only trajectory evaluation.
   Without it Galadriel's oracle-on cost stays far above the 20x target (~1.8 s/game).
3. Full unit build + run: `flock .../claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2
   ./build.sh` then `bash scripts/box_lane.sh --slots 2 -- bash scripts/unit_par.sh build/Release/mtg-test 2`; the 4 new
   cases are the last ones in test/unit/test_mana_oracle.cpp (they may need adjusting: they have never run).
4. The 60-game A/B: `bash scripts/box_lane.sh --slots 2 -- S/ab.sh S/mtg.<tag> <tag>` (on, nooracle, off arms; the off arm
   pins all three folds off), then `python3 logs/gal-oracle/cmpdec.py S <tag>_off <tag>_on` and the perfstat files.
5. Docs: draft section in S/doc_draft.md -> append to docs/design/mana-completeness-oracle.md with the numbers.
6. Push wip/gal-oracle only; CI watch in the background.

## USER rulings in force (verbatim from the brief)
- NO GREEDY PICK INSIDE THE SEARCH WINDOW. Heuristics may only restrict or order options, in a DecisionProvider.
- A sound collapse defaults ON; a lossy narrowing needs its A/B; everything must stay findable at unlimited budget.
- "cut CPU": suite headroom never justifies extra CPU.
- Cast order is USER-owned: never change ranks.
- Every default-ON play change gets GT (your change must not change play at all; prove it with digests).
- Push only wip/gal-oracle. NEVER push phase-1-2-deck-analyzer. Build only via the flock+box_lane command in the brief;
  small jobs via scripts/box_lane.sh --slots N<=2; big runs under claude_box.lock with MTG_RSS_CAP_GB=38 MTG_PGO=0.

## Apparatus
- S/arm.sh <tag> <bin> <manifest> <threads> [ENV..]: one pooled batch, MTG_MANA_ORACLE=2, HEAVY=1, perf stat instructions:u,
  flag lines cut (S/<tag>.err/.out/.perfstat, S/<tag>.DONE).
- S/m60.json: 60 one-game jobs, seed 30076000+i, gi 76000+i. S/ab.sh <bin> <tag>: on / nooracle / off arms in sequence.
- logs/gal-oracle/cmpdec.py <S> <tagA> <tagB>: per-decision flag identity (finished+uncapped on both), class moves, digests.
- logs/gal-oracle/topdec.py <err>: heaviest decisions.

## Running jobs at handoff (all mine, lane 1 slot each; kill freely -- my own experiments)
- seed 30076055, tap fold ON: S/q55.{out,err,perfstat}, marker S/q55.DONE (arm.sh). Fold OFF (same binary S/mtg.q2,
  MTG_ORACLE_TAP_GOAL_FOLD=0): S/q55_tgoff.*, marker S/q55_tgoff.DONE. mtg PIDs at handoff: 52666 55122 (wait with
  `tail --pid=<pid> -f /dev/null`). Gate reference for this game: 1,756 s wall, T4 m1 CAPPED-DECISION. After ~20 min the ON
  arm had not finished, so the tap fold alone does not rescue it (the second-cast tables are the same capped {1}{U}{G}
  tables: item 2 is the lever).
- CI: run 46253080635 (wip/gal-oracle push 6f309e0c3), watch output S/ci.log.

## q55 result (tap fold ON, arrived after the handoff was first written)
seed 30076055: 2,399 s wall / 2,170 CPU s (gate: 1,756 s wall on another binary under other load), digest a0886704797950a6.
T4 m1 (286 plans) still CAPPED-DECISION (BUDGET-SPENT skipped=272, WALL-BP-CAP): 1.14 M applies, 207.6 M payments
(531.7 priced s) and 202.4 M state keys (758.7 priced s) -- the second-cast payment tables, as predicted. Tap goal fold: 24
plans, 629 frontiers not expanded, but 17 of the 24 plans were realised AGAIN in full (folded realisation did not cover the
engine's board), so on this decision it mostly costs a second pass. Investigate why it does not cover (likely a class key
or monotonicity assumption that does not hold here, e.g. the second Galadriel / legend rule or the plan's land) before
keeping it ON. The OFF arm (S/q55_tgoff.*) was still running.

## Windows CI on 6f309e0c3 (run 46253080635): RED -- two of the four new unit tests fail (4361/4363 pass)
- test_mana_oracle.cpp:2434 `CHECK(t_on.size() < t_off.size())` (fed zero fold, raw MinimalPayments table: the menu-verdict
  half of that test passed, so the fold fires under Realize but not, or not visibly, on the bare table -- check that the
  override reaches MeasureFace's fed_inert and that some paying set there leaves nothing floating).
- test_mana_oracle.cpp:2544 `CHECK(f2 > f1)` (tap goal fold: no frontier folded on the Sol Ring + Galadriel Temple board --
  the engine's realisation may tap no Temple the fold can count, or the plan never makes a second frontier; pick a board
  where it must fold, or drop the case).
These are the new cases only; nothing else regressed. Branch is wip/gal-oracle (not shared), so no other session is
affected, but fix before landing.
