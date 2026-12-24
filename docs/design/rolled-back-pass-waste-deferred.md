# Deferred: wall time spent on search passes that are rolled back

Status: DEFERRED, 2026-12-24. The USER expects a quality loss from changing this. A similar attempt on Flicker,
made on another machine, gave mixed results at best. Cantrips already measures under its cost bar without it.

## Finding (Cantrips census, 2026-12-23, d5 b20)

Each decision deepens one pass at a time inside a per-decision budget (`src/ai/TurnSolver.cpp`).
- **Start gate:** the next pass starts only if its estimate fits. The estimate is the last pass's cost times the
  growth ratio of the last two passes, or `kDefaultGrowth = 6` when only one pass has finished.
- **Overrun guard:** a pass that runs past budget continues until `kOverrunBudgetMult = 25` times the decision
  budget, then aborts and rolls back. The previous depth's answer is played.

On Cantrips:
- 51 decisions hit the 25x ceiling, and they were 66-69% of wall.
- In those decisions, 91-93% of units were spent after the budget was exhausted.
- In 8 of the 10 ceiling decisions of game gi280 (seed 3003), `lad_commit_units` was 0: nothing from the
  over-budget pass was kept.

A rolled-back pass leaves play exactly as if it had never started. So the work is pure waste whenever the
abort can be predicted.

## Possible levers (none built)

1. **A tighter start gate:** don't start a pass whose projected cost exceeds the overrun ceiling. On Cantrips the
   default growth of 6 underestimates the real growth.
2. **An early abort:** stop a running pass once a projection says it cannot finish under the ceiling.
3. **A lower multiplier:** least attractive. The calibration comment at `kOverrunBudgetMult` records about 2.8x
   measuring far worse than the validated allowance.

These levers change only how a finite budget is spent. At unlimited budget the ceiling cannot be reached, so they
are the permitted shape. Each one changes play wherever its prediction is wrong (a pass that would have completed
is skipped), and the change is engine-wide.

## Required before adoption

- A USER go-ahead.
- A multi-deck held-out A/B.
- Slower games recovering at d8 b0, and every deck's aggregate net <= 0.
