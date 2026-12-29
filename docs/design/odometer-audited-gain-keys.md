# Odometer gain soundness by construction: an audited card-parameter flag (DEFERRED)

Status: deferred (coordinator decision 2026-12-28: "not now"). Nothing here is implemented.

## Problem

The plan enumerator's odometer refuses a selection when its mana cost exceeds a bound: the accounting pool plus
per-candidate gains (`BuildManaGateIndex` terms, the scalar `ManaPruneBound`). The bound must be a NECESSARY
condition of a line the payer can pay. A bound that is too tight is an ENUM-GAP: a payable line is never searched.

`MTG_ODO_PAYER_SUPPLY` (TurnSolver.cpp, `BuildOdoLineSupply`, 2026-12-28) widens the bound with:

* the payer's own board bound (`UntappedManaUpperBound`, which the `PaymentManaCovers` proof keeps sound per source);
* hand-listed line terms for growth that happens DURING the line: lifegain into Accomplished Alchemist
  (`mana_per_life_gained`), Raggadragga's cast-trigger untap (`cast_trigger_untap_pump_target_min_spent`), devotion
  growth under Nykthos, and surge pricing.

The line terms are listed by hand. A card added later with a new mid-line mana mechanism (a new "whenever you X, add
mana" parameter) is silently missing from the bound, and nothing reports it until a census happens to flag the line.

## Proposal

Follow the precedent of the load-time raw-key whitelists in `CardDatabase.cpp` (`walk_bound_audited`,
`fodder_*_audited`, `EfTotalDefPlain`):

1. Classify every `cards.json` parameter key, about 1,223 of them, as one of:
   * mana-neutral during a line (most keys);
   * covered by `UntappedManaUpperBound` (board sources);
   * covered by a named odometer line term;
   * NOT covered (a mid-line mana mechanism with no term).
2. At load, compute per card `odo_gain_audited = every present key is in the first three classes`.
3. In `BuildOdoLineSupply`, a candidate whose card is not audited, or a board permanent whose card is not audited,
   makes the gate fall back to "no refusal" for selections containing it. That is loose but sound, and it is
   counted, so the census shows the cost.
4. A unit test fails when a key appears in `cards.json` that the classification does not list, the same way the
   existing whitelists force a decision on every new key.

## Cost

* Needs a `CardDatabase.h` field, which means a full rebuild.
* The key audit is the real work, and it is judgement work (a reviewer per key family).
* Runtime: one bool per candidate, read inside a pass that already exists.

## Why deferred

The 2026-12-28 census showed the odometer-bound gaps left are not missing gain terms. They are oracle artifacts,
X-dominated variants, the Skirk burst menu, and lines the walk-admission whitelist refuses. The audited flag guards
against FUTURE cards. Revisit when a new mid-line mana mechanism is added, or when a census shows an odometer gap whose
cause is a missing term.
