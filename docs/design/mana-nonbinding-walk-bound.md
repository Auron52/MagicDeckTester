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

## Proposed exact computation shortcut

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

- Stand aside when the selection-exact mana index is enabled: widening also
  disables that index.
- Stand aside for the selection-specific land-growth refinement.
- Stand aside for metalcraft's per-selection refinement.
- Stand aside if an UntapCreature candidate could enable the Lodge fold,
  which reads the numeric ceiling and subtracts growth credits.
- Audit every other reader of `mana_bound` and `augment_walk_widened`,
  including the plain DFS, legacy walk and ritual/rock driver. Scalar walk
  cuts must remain nonbinding on every possible position, preserving order.

## Evidence required

Not implemented at this checkpoint. Preserve the current frozen control and
measure whether model rebuilds/candidate builds actually fall; the earlier
empty-menu shortcut did not move those counts and was removed. Check all
known outcomes/fingerprints/work, including actuald8/b0 useful witnesses and
the13 known normal-settings losses. Measure CPU with matched compiler
settings and a balanced run. Do not infer CPU savings from the inequality or
from unchanged search units. This shortcut does not resolve the five worse
deck means or prove that an early model-negative prune is sound.
