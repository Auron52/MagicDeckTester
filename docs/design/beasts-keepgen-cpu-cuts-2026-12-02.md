# Beasts keep-table generation: CPU cuts (2026-12-02)

Branch `wip/beasts-cost`. Brief: cut the Beasts `fast` keep-table generation cost (projected ~41-47 h) with sound
changes; USER widened it the same day to "look at all optimization options and plan to ship all of the ones that are
good", counting what can be retained across engine versions.

## Method

* Bench: `logs/beasts-cost/ibench.sh <bin> <tag> <N>` -- `MTG_KEEP_BENCH=N` size-7 floor rollouts (the generator's own
  `run_one`, uniform over cells), d1 b3, `MTG_DECISION_WORK_X=1000` (as `mullgen.sh`), 2 threads pinned. `perf stat -e
  instructions:u` attaches at the `[bench] start` marker, so the count is the rollouts' alone (the play-digest battery
  and its bottoming are excluded -- the earlier replay profiles were dominated by them). Instructions, not wall: the
  box was shared with a 32-core run for most of the day.
* Identity: play digest (64-game battery) + bench digest + per-rollout win turn and units (`logs/beasts-cost/cmp.py`).
* Every new proof carries a `_VERIFY` diagnostic that runs the skipped walk anyway and counts a disagreement.

## Shipped cuts (all default ON, `=0` restores)

| change | where | Beasts bench (600 rollouts) |
|---|---|---|
| `MTG_SPWF_DEVOTION_PREPAID`: SubsetPayableWithFilters' supply gate credits Nykthos growth only from casts whose whole bill and the {2} feed fit in the other mana (`DevotionGrowthBoundSpwf`) | TurnSolver.cpp | -2.0% instructions; walks proved short 7.12M -> 7.44M of 8.19M; verify 0 |
| `MTG_EF_TOTAL_CEIL`: exec-feas rescue compares TOTAL demand (`combined`, reducer-credited) with total supply (flat + Aura bonus + devotion growth paid out of that supply) and the colours of `combined` against the flat units + Aura bonus + fed X as wild, where every live-cost / supply mechanism is one it prices (`EfTotalCeilEligible`) | TurnSolver.cpp | -6.2% (with the next row's weights); 142,015 of 396,782 eligible refused; verify 0 |
| ...growth weights = each cast's cost less its reducer credit (was: pips) | TurnSolver.cpp | -1.3% more |
| **total (f6, incl. the refine skip below)** | | **788.8G -> 715.7G instructions (-9.3%)**; play digest 62a70ac8a37b7186, bench digest, every rollout's win turn and units identical |
| `MTG_SPWF_SUPPLY_COLOUR` (built after f6, measurement pending): the SPWF gate also checks the bills' colours against AvailableManaPool's units + Aura bonus + fed X as wild | TurnSolver.cpp | pending |

DROPPED: `MTG_PAY_REFINE_SUBSET_SKIP` (skip RefinePayment on a surplus-only payment over plain lands whose proper
subsets cannot cover the bill). Worth only -0.5% on Beasts, and the cross-deck verify smoke found 33 refines it
skipped that DID find a better payment (bills {2} and {4}{U}{U}; PermanentManaYield misses bonuses such as
Extraplanar Lens's), and its skipped refines' payments moved the priced meter (extraturns_smoke_d5_s1001 gi71, same
T5 win, different line). Deleted, not levered.

FIXED after the first verify smoke: the ef-total ceiling refused 14 Goblins subsets the walk pays ({Aether Vial,
Goblin Lackey, Goblin Warchief}: Skirk Prospector sacrifices the joining Goblins for mana). Eligibility now refuses a
live sacrifice-for-mana outlet and any member that is one; same for the SPWF colour check.

Cross-deck: unit tests 4475/4475; smoke and a verify-flag smoke -- see the commit/report for the result.

## Retention (USER 2026-12-02)

PROBE-CARRY now honours `MTG_KEEP_RETAIN_FOREIGN=<probe digest>` (named digest only; every other fingerprint and the
rollout config still required; `probecarry::Judge`, unit-tested). Tested on a copy of the Beasts probe with its digest
edited: without the flag it is refused with the hint; with it, 2,185,288 cell-sides carried, the journal header
records `probe_retained_from`, and `MTG_KEEP_RETAIN_VERIFY=100` re-rolled 100 carried cells paired: 100/100
identical. The cuts above leave the play digest unchanged, so the real probe carries as an ordinary match. If a later
change moves the digest, also pass `MTG_KEEP_BUCKETS_FROM=<the probe>` (the discovery cache is keyed on the digest).

## Projection (fast recipe, 32 threads)

F2 model from `logs/beasts-cost/handoff.md` (rollouts x per-rollout cost; median 45.6 h at r_batch 8 on the scout's
PGO binary, 39.9 h with the probe carry; origin ~1.02x per rollout) x 0.907 (the bench's instruction cut, assumed to
hold for sub-table rollouts too, which the bench does not sample): **~42 h without the carry, ~37 h with it**
(p90 ~52 h / ~46 h).

## What is left in the profile (f6, rollout window)

Flat: ApplyPlanDirect 25% incl., TapForCostShared 18%, SubsetPayableSequential 8.5% (UnlockOrderSearch 4.2% of it,
the devotion order domain), PayRefineAfter 6.9%, SubsetPayableWithFilters 5.7%, BuildSimKeyBase 4.5% self, CollectActions
6.6%. Remaining exec-feas walks are mostly subsets with enough total mana that fail on colour / host / order.

Candidates not built:
* SPWF colour check (the ef-total colour test applied to the filter rescue's exact bills; ~1% est.). Needs the
  verify run across decks, since it leans on AvailableManaPool's colour model.
* `EtbPutTargetDefs` library scans (Bellower put targets) memoised per board (~0.5%).
* Narrowing `DevotionOrderDomain` when no growth cast can resolve before a fed tap: NOT sound as a pure collapse --
  the order search also admits subsets payable only in a non-rank order for colour reasons, which would then be lost.
  A completeness question, so not shipped.
