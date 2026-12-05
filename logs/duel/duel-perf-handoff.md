# Duel perf handoff (first duel-perf agent, 2026-12-05). Read docs/design/duel-perf-results.md first.

Worktree `.claude/worktrees/duel-perf`, branch `wip/duel-perf` (pushed; from `wip/duel-s1` 3faefc1f0). Scratch
`build/scratch/duel-perf/` (run.sh = lane runner; e071/ = single-duel instruments; samp/ = 48-pair RDW sample).

## DONE (commits on wip/duel-perf)
* e85af83bc: (1) EE Utopia Sprawl colour fold {W,G} (EnchantedEveningProvider::EtbChoiceCandidates, sound dominance,
  default ON, MTG_UNPRUNE=etbcolor opens); (2) lazy counterfactual forecasts (ForecastAlt::Turns, MTG_DUEL_ALT_LAZY
  default ON, byte-identical by construction; MakeForecast refactored into PlayForecast + PrepareForecastThread);
  (3) diagnostic in-duel budget knob, manifest duel key `a_turn_budget_ms` / `b_turn_budget_ms` (after the mulligan;
  the other side's forecast of that side keeps budget_ms; mulligan shared across arms).
* a5133ea6d: fold proof fix (Enchanted Evening is {3}{W/U}{W/U}: the first proof saw it as blue and disabled the fold;
  bin1 runs therefore have the fold INERT).
* (this commit) results doc + handoff.

## Measurements
* e071 unit breakdown, T1 root dump, verdicts: results doc sections 1, 5.
* frozen b20 sample (48): EE wins 23/48; 16.3k units / fresh turn; EE own turns 516 s CPU; opponents' forecasts of
  EE 4,333 s.
* lazy alts (bin1 b20 vs frozen): 46/46 identical at last read; matched forecast CPU 4,169 s -> 1,745 s (-58%).
* fold (bin2 b20 vs frozen): 48/48 DONE: 44/48 identical, EE wins 23 -> 24, 1 flip (creature_giving e002 loss -> EE win), 0 reverse;
  units -21% on 45 matched duels (15.7k -> 12.6k per fresh turn).
* b100 vs b20 (interim 19/48): 12/19 identical, 7 differ, 0 winner flips; units/turn 22.4k -> 70.1k.

## RUNNING (all lane jobs, 2 slots each; none holds BOX.lock)
* `samp/new_lazy` (bin1, m_new.json: b20 + b100 arms, 96 duels): marker `samp/new_lazy/DONE`. The b100 arm is the
  "how many duels does the binding budget affect" answer. When DONE:
  `python3 logs/duel/perf/cmp.py frozen=build/scratch/duel-perf/samp/frozen_b20/batch.err b20=build/scratch/duel-perf/samp/new_lazy/batch.err:b20 b100=build/scratch/duel-perf/samp/new_lazy/batch.err:b100`
  (identical / winner flips of b100 vs the b20 reference = duels the binding budget changes).
* `samp/fold_b20` (bin2, 48 duels): marker `samp/fold_b20/DONE`; compare `fold=` vs `frozen=` with cmp.py.
* `e071/n2` (bin2, census + P16 + root dump on e071 RDW): queued; shows T1's root plans after the fold.
* units: `build/scratch/duel-perf/units_chain.sh` (setsid, pid in units_chain.pid) waits for the queued mtg-test
  lane build (pid in build_test.pid, log build_test.log), then runs `units.sh` (shadow root
  build/scratch/duel-perf/ut/root, 2 workers) in the lane; markers `ut/DONE` (rc) or `ut_STOPPED`; log `ut/units.log`.

## REMAINING, in order
1. When fold_b20 and new_lazy are DONE: fill results doc sections 2a (full fold numbers) and 4 (b100), commit, push
   wip/duel-perf.
2. Units (ut/DONE): must be all pass; test_duel.cpp uses ForecastAlt aggregate init (still valid).
3. Not done: the leftover-wave (results section 5) is a PROPOSAL only.

## USER rulings quoted in the brief (verbatim from CLAUDE.md, still in force)
* COLLAPSE WASTED SEARCH: "Wasted work is wasted work regardless of the situation."
* BUDGET: "You can use practically any methods with good results to utilize the budget better, but everything
  should be findable at unlimited or large budgets."
* Turn order: "I prefer solutions that fully complete a turn before going to the next".
* Constraints from the brief: do NOT take build/scratch/control-mode/BOX.lock, do NOT touch exp6 (loop PID 1186786)
  or its files; lane only (`scripts/box_lane.sh --slots 2`); never edit the `duel` worktree; push wip/duel-perf only;
  never push/land phase-1-2-deck-analyzer, never push_queue.py.
