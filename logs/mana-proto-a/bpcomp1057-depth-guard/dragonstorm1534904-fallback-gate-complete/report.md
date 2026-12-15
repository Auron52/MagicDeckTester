# Dragonstorm 1534904: fallback depth gate and budget threshold

2026-12-15. Comparison-only diagnosis on the pinned composite candidate (source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`, Release binary SHA-256 `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`). The exact sixth-population original/A jobs for seed 1534904 were replayed separately with the shared `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_DUMP_UNITS=1` and `MTG_FD_ORACLE=1` flags. Every control reproduces the published original T7/digest `65e7f85dfebdb38d`/46,753 units and A loss/digest `9c02c8132daa2c40`/36,908 units, with no forecast divergence.

The earlier [turn-2 full-search trace](../dragonstorm1534904-fsw-t2-complete/report.md) prints the same 156 plan/tail rows in both arms and finds no line. `MTG_FD_TRACE=1` confirms that both then invoke `SolveWithLookahead` on a fresh budget. With `MTG_TRACE_SOLVE=1`, `MTG_TRACE_SOLVE_TURN=2` and `MTG_TRACE_SOLVE_BOARD=1`, the fallback trace shows the root decision:

| Arm | Completed fallback rollout depths | Last completed result |
| --- | --- | --- |
| Original | 0, 1, 2, 3, **4** | At depth 4, Unclaimed Territory projects T7 and is chosen. |
| A | 0, 1, 2, **3** | At depth 3, no candidate projects a win; the 200-value Mountain → Rite of Flame → Ruby Medallion plan is chosen. |

The loop's start gate precedes the `[trace] T2 top-level` header in `TurnSolver::SolveWithLookahead`. A's depth-3 pass commits, and it never enters depth 4; the start gate skips that next pass. This is a **finite-budget search-depth difference**, not a missing Territory plan. The trace diagnostic disables one nested tie prune for visibility; its complete game win turns, digests and units still match the published controls. A separate single-worker `MTG_TURN_CENSUS` control also reproduces both published game rows: each arm spends exactly 1,832 units in the turn-2 full-search root (root 2, 18,000-unit budget), while the fallback root (root 1) spends 24,594 units original versus 6,843 A. The original's completed depth-4 pass uses the allowed pass overrun; A's start estimate stops earlier. These units explain the immediate choice, not which A subsearch cost inflated its estimate.

An exact 12-game two-arm budget grid on the same seed used per-job `budget_ms`, without changing the deck profile:

| Budget (ms) | Original | A |
| ---: | ---: | ---: |
| 18 | loss | loss |
| **20 (shipped row)** | **T7** | **loss** |
| 24 | T7 | T7 |
| 32, 40, 80 | T7 | T7 |

At 24 ms, both arms have the original T7 digest. The earlier [two-seed Dragonstorm grid](../dragonstorm-budget-grid-complete/report.md) still has A later at 1525305 and 1525413 at 24 ms; at 32–80 ms both arms lose the original T4 line at 1525305. A deck-wide budget increase is therefore not supported by these examples. The next work is to measure the cost growth inside A's turn-2 fallback passes and find a source-level saving that retains useful lines.

`trace/`, `census/` and `grid/` retain all exact manifests, raw win/unit rows, compressed stderr and stdout; `census/` also retains the uncontended per-decision TSV. `verify-archive.py` rechecks every game against the published full block, the turn-2 trace, the census rows and the grid. `SHA256SUMS` protects the archive. The candidate, shared defaults and deck profile are unchanged.
