# Avoid modeling extra capacity when the walk cannot use it

## Measured motivation

The i79 whole553 comparison spends most of A's extra CPU in games with the
same win turn/final fingerprint and no A-admitted query. Those final-state
groups are not action-trace identity proofs. The selected Gods1060480 profile
has roughly 2.9 million prefilter/model rebuilds but only238 augment asks.
The plain-walk diagnostic606 also sees only11 above-old-ceiling selections
in this game, all refused before native plan emission. Its ritual/rock walk
was not instrumented;609 extends that scope. This is a lead, not a claim that
every model rebuild is unnecessary.

## Prototype computation shortcut

Before compiling A's walk-capacity summaries, bound the largest scalar cost
of any selection: sum the largest nonnegative cost in each alternative group,
plus each nonnegative independent and automatic candidate cost. Counting
positions this way remains an upper bound even if an index occurs in more
than one list. All costs use the walk's own `Action::cost.ManaValue()`.

If this maximum already fits `base_mana_bound`, extra scalar capacity cannot
emit another subset. This is a statement about selection weights, independent
of which legal payments the resource model knows. A still answers any later
legacy payment refusal, building its summaries lazily there. No candidate,
order or payment alternative is removed.

## Other consumers must be guarded

Changing the numeric ceiling or `augment_walk_widened` can affect consumers
besides the simple walk. Do not implement the shortcut solely from the
maximum-cost inequality. In particular:

- Stand aside when the selection-exact mana index is eligible to build under
  the old ceiling: widening also disables that index. Its global switch is
  defaultON; an irrelevant or otherwise ineligible index is not a blocker.
- Stand aside for the selection-specific land-growth refinement.
- Stand aside for metalcraft's per-selection refinement.
- Stand aside if an UntapCreature candidate could enable the Lodge fold,
  which reads the numeric ceiling and subtracts growth credits.
- Audit every other reader of `mana_bound` and `augment_walk_widened`,
  including the plain DFS, legacy walk and ritual/rock driver. Scalar walk
  cuts must remain nonbinding on every possible position, preserving order.

The default-off `MTG_AUGMENT_NONBINDING_BOUND` prototype is now implemented
in `TurnSolver.cpp`, with its per-job slot appended to `HeuristicArm.h`.
It requires all four guards above, using absence of any UntapCreature
candidate as the conservative Lodge condition. The corrected version shares
the unchanged index-eligibility predicate with the existing builder. All three scalar walk paths
read the same action mana-value weights; the ritual/rock driver's row bound
uses the minimum cost of an actual mana-side line, so it cannot cut a row
whose maximum possible combined weight fits this ceiling.

## Validation and limits

Build622 completed, but source review rejected its overbroad guard before
the engine comparison: requiring the global selection-index switch to be
off prevents any benefit under normal settings. Preflight623 deliberately
returns75 without an engine run; its source snapshot and reason are kept.
Build625/control626 test actual eligibility instead. All680 baseline games
retain exact outcomes/work; all292 additional featureON games also keep
featureOFF win turns, digests, final states and work. These include the
existing useful actuald8/b0 witnesses and the13 known normal losses. There
are zero board/enabler mismatches. Model builds fall4.0%, candidate builds
49.6%; the selected dominant Gods1060480 rebuild count does not change.

The explicitly rebuilt unit target627 passes all4,847 cases /3,858,030
assertions with zero skips. Build633 then corrects two stale comment lines
and rebuilds all three targets; its engine is byte-identical to the626/631
frozen engine (SHA d09fe066744facfda2f6392ae1b2a1cce2825992306a3983a661d97b7194819d).

Quick matched-Release CPU631 measures four repeated normal-setting cases in
one32-worker pool, balanced order, with exact outcomes/work. Selected
Alchemist CPU falls about4.9%, but aggregate CPU is unchanged (ratio1.000),
and the costly Gods case does not improve (1.008). This is narrow computation
work removed; it does not resolve the whole-deck CPU increase or the five
worse means. No PGO/all-deck timing claim or early model-negative prune
follows. The flag remains defaultOFF. Evidence:
`logs/mana-proto-a/nonbinding626/validated.json` and adjacent controls.
