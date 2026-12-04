# ctrl-perf handoff (agent 1 -> next agent)

Worktree `.claude/worktrees/ctrl-perf`, branch `wip/ctrl-perf` (pushed), off `origin/feature/control-mode` f3c55aa62
(src tree 1097c7d98be3 == the frozen v4 binary's). Design doc: `docs/design/control-replay-cost.md` (sections 1-3
written; section 4 "Measurements" still to fill). Tools: `logs/ctrl-perf/tools/`.

## USER quote (2026-12-04, verbatim)

*"I don't know much about this, but it sounds unreasonable. We need an approach that is less costly so you can do
what needs to be done, but just cutting accuracy is not good enough. We need an actual solution."*

Not acceptable: fewer games/seeds, a subset, lower budget/depth, early stop (USER 11-29: every cell to max_turns 15).
Allowed: charge uncharged work correctly; make the budget bind (inert at budget 0); sound folds default ON.
No greedy in the search window, no lossy narrowing without the USER, no unbudgeted-only changes. Lane only
(`scripts/box_lane.sh --slots <=2`), never touch the v4 chain / its scratch / binary. Subagents never push the shared
branch; push `wip/ctrl-perf` only.

## Done (commits on wip/ctrl-perf)

- 524f0b7d9 `MTG_STAGEB_CUT` (default ON): EnumeratePlanPositions Stage B (payoff side of the two-stage walk) walked
  as a DFS from the most significant digit with a radix cut: a block whose fixed high part already fails the
  whole-row skip, with nothing below that can add mana / carry a discount (block) / cost < 0, is refused. Sound
  identity fold: kept lines, digits, order unchanged -> emitted selections byte-identical; no unit or priced
  charge moves (Stage B positions were never charged; kOdoVisit is per EMITTED selection). Only the strided
  `stop()` poll count changes (void-game wall cap / mana-oracle cap backstop).
- b8659075c census columns dupc_remand/pitch/copies/fireblast (diagnostic only).
- Binary with both: `build/scratch/ctrl-perf/bin/fix1/mtg` (copied from build/wt/ctrl-perf/Release/mtg).

## Mechanism findings so far (evidence in the doc, section 1-2)

- Forbidden Orchard Spirits (1 per Orchard per turn) reach 25-27 by round 14 in stalled EE games; Soulfire targets
  every opposing creature and stages one card per target -> 20-30 card hands on the final rounds (gi10: hand 33,
  21 staged on round 15). The rollouts reach those boards from round ~7 on (search plays toward max_turns 15).
- Census/branch shape gi10: 99.98% of enumeration odometer on plans landing on round 15 (6.6e9 positions, 111k
  calls); two-stage report: 2.9e9 payoff lines, 99.6% unfundable under every mana line.
- perf (v4 binary, WITH census): EnumeratePlanPositions 33%, MeasureManaSideCollapse 26% (= census-only diagnostic
  `enumstats`; NOT in the real v4 run -- so measure cpu with NOCENSUS=1), memmove 4%, BuildSimKeyBase 2.5%.
- (a) budget does not bind by design: per-pass overrun ceiling 25x (pass 0 unarmed), nested lookahead in rollouts
  unbounded, priced ceiling 100 budgets; units_after_budget_spent = 80% (gi10). Several late decisions hit the
  priced ceiling (67.5 s priced) exactly. (b) Stage B positions are unpriced and uncharged -> wall 4-9x the priced
  estimate on late decisions. (c) X is single-valued (generic provider); the redundancy is the payoff x mana cross.
- EMIT-side waste still present after fix 1 (not yet built): ~65% of EnumeratePlans' emitted selections are rejected
  by SubsetHasDuplicateSacSource (25.8M of 39.6M in gi10), almost surely the REMAND clause (remand variants live in
  the Remand copy's group, so the odometer pairs "Remand rides X" with "cast X"). Candidate Fix 2: prefilter at the
  pair loop (remand-slot vs cast-slot bitmasks per line), and to stay byte-identical keep the skipped entries'
  `++enum_charge.visits` (priced kOdoVisit is added at EnumChargeScope exit, so t_priced within the walk is
  unchanged). Not implemented. Verify the clause first with the new dupc_remand census column (fix1 binary).
  CAUTION for Fix 2: EnumeratePlanPositions has TWO callers -- EnumeratePlans' eval_and_push (site 1: PricedExceeded
  poll + ++enum_charge.visits per entry) and SolveUncached's `consider` (site 0: greedy-walk visit accounting,
  kGreedyVisit priced + MTG_SOLVE_CHARGE units per entry). A prefilter that skips entries must replay each caller's
  per-entry accounting (e.g. a `skipped(n)` callback per caller) or play moves. Remand variants exist =>
  pre.dup_source and kDupRemand are live (SubsetFilterPre, ~TurnSolver.cpp:27746).

## Measurements so far (cpu = user s, 1 thread, small lane, box contended by a 24-thread duel run)

| cell | binary | census | units | cpu s | digest |
|---|---|---|---|---|---|
| hinata bd59a9110c gi10 m15 | v4 | on | 1,045,768 | 369 (time: 354 user) | 69ba62b430a84231 |
| hinata 0ca4073319 gi13 m15 | v4 | on | 2,350,679 | 491 (477 user) | 5a028d5d937b043e |

(v4 census runs: `build/scratch/ctrl-perf/repro/h1{0,3}_v4.*`; perf data `*.perf.data`, `perf report -i ... --no-children`.)

## Running / queued jobs (all in the small lane; markers = `<tag>.DONE` / `<dir>/DONE`)

Scratch `build/scratch/ctrl-perf/`. Repro tags under `repro/`: `<tag>.json` manifest, `<tag>.out/` (batch.out,
batch.err incl. /usr/bin/time, trace/), `<tag>.perf.data`, `<tag>.census.tsv` (census runs only), `<tag>.DONE`.
- `h10_nc`, `h13_nc` (v4, NOCENSUS, perf) -- the true v4 cpu baseline for the two Hinata cells.
- `h10_f1`, `h13_f1` (fix1 binary, NOCENSUS, perf, MTG_STAGEB_CUT_STATS=1 -> `[stageb-cut] blocks_refused=` in
  batch.err). Digest MUST equal v4 (69ba62b430a84231 / 5a028d5d937b043e).
- `edf_nc beasts_nc et_nc snow_nc alch_nc` (v4, NOCENSUS, perf): other-deck cells (Snow 73e8b23bc6 gi13, Beasts
  e2c3b1c2df gi2, Alchemist 035c2f3f1f gi15, EDF 5f9c764a24 gi16 [7.5k units / 205 s!], Extra Turns 60d11bd945
  gi10). Hydras: no v4 game played yet (no SLOW-GAME, no batch line); covered by the sample below.
- `sample_v4/`, `sample_f1/` (2 threads each): `sample_k3.json` = 195 single-game jobs, 3 per deck x 65 decks,
  stratified from pass7's remaining games (`tools/sample_make.py`, seed 20261204). Use for the projection +
  byte-identity rate (compare per-job digests / .wins).
- `gf_v4/`, `gf_f1/`: the same 195 games with ctrl_* stripped = goldfish identity check (which goldfish decks move).
- Lane queue was ~8 foreign jobs deep at 12:40 UTC (two ctrl-doubleblock unit-test jobs running 1h40m, then more
  unit tests and a pb-lazy-mat build), and a 24-thread duel batch is the box's big process. Expect my jobs to start
  ~2-3 h later. Agent 1 stopped at ~215K context rather than poll that long. Queue order of mine: h10_nc, h13_nc,
  h10_f1, h13_f1, edf/beasts/et/snow/alch _nc, sample_v4, sample_f1, gf_v4, gf_f1.
- Wait with ONE background waiter, e.g. `until [ -e .../repro/h13_f1.DONE ]; do sleep 60; done` (run_in_background).

## Remaining, in order

1. When h10/h13 nc + f1 land: check digests identical, cpu before/after, perf profile after. Fill doc section 4.
2. Other-deck nc runs: read each perf profile; name the mechanism per deck (is it Stage B? the emit path? something
   else, e.g. EDF's 27 ms/unit). Re-run the slow ones on fix1 if Stage B shows up.
3. Decide Fix 2 (emit-side Remand prefilter) from the post-fix1 profile; implement byte-identically if worthwhile,
   build in the lane (`box_lane.sh --slots 2 -- env -C <wt> ./build.sh release -- --target mtg`, ~25 min), re-measure.
4. Projection: `tools/remaining_cost.py` gives pass7 games left per deck (272k games in pass7; arms a/b/c) x v4
   s/game (only ~24 decks measured in v4 so far; the sample gives the rest). Projected cost under fix =
   sum_deck left x sample s/game(fix). Report byte-identity rate from sample_v4 vs sample_f1 digests.
5. Goldfish: diff gf_v4 vs gf_f1 digests -> which goldfish decks move (expected: none).
6. Write `logs/ctrl-perf/report.md`, finish the doc, `git add -f logs/ctrl-perf`, commit, push wip/ctrl-perf.
