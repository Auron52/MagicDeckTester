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

## Status / open
(see bottom; updated as I go)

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
