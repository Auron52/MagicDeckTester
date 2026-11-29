# gal-oracle handoff 2 (Galadriel mana-oracle CPU), 2026-11-29 ~17:50 UTC

Branch `wip/gal-oracle`, worktree `.claude/worktrees/gal-oracle`. Scratch S = `/workspaces/MagicDeckTester/build/scratch/gal-oracle/`.
Brief: `/workspaces/MagicDeckTester/build/scratch/gal_oracle_brief2.txt`. First handoff: `logs/gal-oracle/gal-oracle-handoff.md`.

## Done (commits)
- 5212d427c (built; binary copied to S/mtg.r1 is the tree BEFORE the dom fold, i.e. the r1 runs below):
  * TAP_GOAL_FOLD DELETED (code, header hooks, unit). Evidence: s30076055 fold ON 2,399 s / OFF 2,391 s, same digest
    a0886704797950a6; 17 of 24 folded plans were realised again in full, so it only cost a second pass.
  * Fed-zero unit fixed: on the bare table the fold fires (1055 subtrees) but the table is the same size (322/322: the
    DFS reaches those results itself). The test now checks the counter, `on <= off`, and the non-converter options.
  * MTG_ORACLE_FEED_SIM (default ON, oracle tables only, byte-identical by construction: a skipped try still counts as its
    probe). The chained-feed and feed-colour retries compute each try's pool on a ManaPool (SpendFloatingTowardCost, the
    payer's own spender) when every fed tap is a plain inert {1} converter; a try whose end pool cannot cover the bill is
    not paid. Plus an order-free bound that skips the whole retry in one step. Check mode MTG_ORACLE_FEED_SIM_CHECK.
  * MTG_ORACLE_FED_DUP_FOLD (default ON, oracle tables only): ExtendFed extension with the same base post-tap board key,
    (class, face) multiset and extension class as one whose subtree finished with no retry paying (and uncut) is not
    extended. Check mode MTG_ORACLE_FED_DUP_FOLD_CHECK.
  * MTG_ORACLE_FED_DOM_FOLD (default ON, oracle tables only): an extension floating the same pool (less set-aside) as one
    explored from no later a class with no more converters of any class (same unfed picks) is dominated -> subtree not
    extended. Guard: if the fold skipped anything and any extension's base payment failed (a retry launched) the whole
    table is re-enumerated with the fold off (MinimalPaymentsImpl pass loop). Check mode MTG_ORACLE_FED_DOM_FOLD_CHECK.
  * 4 new units (feed sim, dup fold, dom fold, CheckSameTable helper). Built; 12 of 13 targeted cases pass. The dom-fold
    case FAILS (f2 == f1): on a bare table ExtendFed asked Verify for the pool only when the DUP fold was eligible.
- 4d9765c7e (UNBUILT, UNTESTED): that gating fix (fd = dup || dom eligible; dup key/hit only under the dup flag).

## Measurements (logs/gal-oracle/r1/)
- s30076004 (m4.json, 1 thread, Release, oracle 2): r1_on 129 s wall / 1.273e12 instr:u (gate PGO run x2: 49 s; q2
  binary d3: 73 s), digest e5b3bca1120610bf everywhere. Dup fold 1,418,842 subtrees; check run 2,967,835 checked, 0
  mismatch. Feed-sim check run: no retries happen at all in this game (fed zero fold removed them). Still UNMODELED=252
  "payment enumeration capped": d4 trace (d4.capped_tables.txt): 25 {1}{U}{G} tables capped with dfs=11 paying sets,
  3 fed-zero-folded, fed=131,062 extension verifies, 549 options, fd=56,691; EVERY extension pays (no retry), so the
  tree is the problem -> the dom fold is the lever (r1 did not include it).
- Knights + Dragonstorm (oracle-knights check.json, 57 jobs, r1 binary): ORACLE-GAP 0 (stays fixed), feed colour 36
  tried / 18 paid (unchanged), feed sim skipped 18, all four check modes 0 mismatch, digests identical to the gate and
  to the knights v2 run.

## Remaining, in order
1. Build 4d9765c7e (`flock .../claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2
   ./build.sh`, after the ~200 s 9p wait), run `build/Release/mtg-test -tc='*fed zero*,*pure-face*,*feed simulation*,
   *duplicate-subtree*,*dominance fold*,*Ferrous Lake*'`; the dom-fold case must show f2 > f1 and t_on < t_off. If the
   bare board still folds nothing, check that MeasureFace computed fed_inert (fz_measure includes FedDomFoldActive).
2. s30076004 with the dom fold: `S/diag4.sh <bin> d5` (pay-probes trace: dom= and xr= fields) and a
   MTG_ORACLE_FED_DOM_FOLD_CHECK=1 run (`S/arm.sh <tag> <bin> S/m4.json 1 MTG_ORACLE_FED_DOM_FOLD_CHECK=1`): 0 mismatch,
   same digest, tables uncapped?
3. Re-run Knights/DS check: `bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- S/chk.sh <bin> <tag>` (+ all *_CHECK=1).
4. Full units: `bash scripts/box_lane.sh --slots 2 -- bash scripts/unit_par.sh build/Release/mtg-test 2`.
5. 60-game A/B (S/ab.sh <bin> <tag>; the off arm must also pin MTG_ORACLE_FEED_SIM=0 MTG_ORACLE_FED_DUP_FOLD=0
   MTG_ORACLE_FED_DOM_FOLD=0, and drop MTG_ORACLE_TAP_GOAL_FOLD), then cmpdec.py. Note s30076055 is in m60 and took
   ~2,400 s alone on older binaries.
6. Docs: logs/gal-oracle/doc_draft.md -> docs/design/mana-completeness-oracle.md (tap goal deleted + why; the three new
   mechanisms; numbers). Squash WIP commits, push wip/gal-oracle, CI watch.

## USER rulings in force (verbatim from the brief)
- NO GREEDY PICK INSIDE THE SEARCH WINDOW. Heuristics may only restrict or order options, in a DecisionProvider.
- A sound collapse defaults ON; a lossy narrowing needs its A/B; everything must stay findable at unlimited budget.
- "cut CPU": suite headroom never justifies extra CPU.
- Cast order is USER-owned: never change ranks.
- Every default-ON play change gets GT (your change must not change play at all; prove it with digests).
- Push only wip/gal-oracle. NEVER push phase-1-2-deck-analyzer. Build only via the flock+box_lane command; small jobs
  via scripts/box_lane.sh --slots N<=2; big runs under claude_box.lock with MTG_RSS_CAP_GB=38 MTG_PGO=0.

## Running jobs
None of mine. Apparatus added: S/diag4.sh <bin> <tag> (T4 pay-probes trace), S/chk.sh <bin> <tag> [ENV..] (check.json).
