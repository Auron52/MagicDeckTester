# Repricing work units to track CPU (option B) -- DEFERRED by the USER

Status: **DEFERRED** (USER 2026-12-28) until the decks now in analysis (Recursion, Grozoth, Last Stand,
Flicker) are done. Not being worked on. When it is picked up, it is a fleet-wide play change (see "What it
costs") and needs the USER's go-ahead on the approach first.

## The decision

The suite cost bar (<= 0.65x Hinata per real game, each deck at its shipped play setting; enforced by
`scripts/suite_gate.py --cost`) is gated on wall ms by default; units are the gated currency only under
`--contended`, for a box whose other tenants make wall unreliable (units are deterministic). Three options were put to the USER: keep units as they are (A),
reprice units so they track real cost (B), or gate on CPU time (C). The USER's answer, verbatim:

> "As I said, wall time is preferred, but we need an approach that can work under contention as well.
> Regarding the reprice let's wait on that and find out how it would work after we have dealt with the
> current decks. I'll admit that A is kind of an issue. We probably shouldn't allow that. Potentially we
> could do a wall or CPU time sanity check on the bar just to make sure we aren't getting messed up by using
> units or something else that doesn't effectively track wall time."

What was done instead (2026-12-28): wall ms is the default gate and a pass on it is final (v6; USER, latest:
"The real gate is wall time, but we give some leeway on those numbers if there is contention."). The units bar
is the opt-in `--contended` mode, and it carries a time sanity check from the same pooled batch (thread CPU,
wall as the fallback): a time ratio >= 1.0x fails, 0.8x-1.0x flags a re-measure (v5). Details: the
`suite_gate.py` docstring, "v5" and "v6".

## Why repricing matters

A unit is a budget charge: one simulated rollout turn-step plus a set of search-loop sites and per-deck
re-prices. It is not a uniform measure of CPU across decks. Measured in one pooled batch each (real games,
mulligan-bottom trials excluded, each deck at its shipped play setting vs Hinata at d5 b30):

| deck | units vs Hinata | time vs Hinata |
|---|---:|---:|
| Recursion | 0.621x | ~0.36x CPU |
| Flicker | 0.604x | 0.439x wall |
| Grozoth | ~0.93x | ~2.3-2.8x wall (its search nodes cost ~3.3x Hinata's wall per unit) |

So a units-only bar can admit a deck that is much slower than Hinata in real time (a Grozoth-shaped deck
priced at 0.6x units would still be ~1.5x Hinata's wall), and it can reject a deck that is actually cheap.
The wall gate, and under `--contended` the sanity check, catch the first case. It does not fix the second, and it does not fix the budget itself:
a deck whose units are cheap per CPU-second gets more real search per budget millisecond than Hinata does.

## What a reprice would look like (sketches only, none measured)

* Stop charging post-apply duplicate candidates a full unit. A candidate that turns out identical to one
  already scored after it is applied costs a fraction of a fresh rollout step, but bills like one.
* Reprice plans per candidate. A plan-list price (`DecisionProvider::PlanListPricePer`, unit site
  `plan_price`) is billed only where a provider opts in; a uniform per-candidate price would bill every deck
  the same way for the same work.
* More generally, charge tree-node work (largely uncharged today, so model-leaf and hybrid decks do more CPU
  per unit; see `docs/design/units-are-not-shape-neutral.md`) and remove per-deck exchange rates. The target
  is that units per CPU-second are about the same for every deck.

## What it costs

* **It is a play change for every deck.** The search budget is denominated in units, so repricing changes
  what each deck's budget buys: different search, different decisions, different digests.
* **All ground truth is re-accepted** (smoke, regression, overnight) under the normal play-change flow, with
  a held-out A/B on the decks that move (CLAUDE.md, "NO UNBUDGETED-ONLY CHANGES" and the adoption bar).
* **Hinata's own figure moves**, so every recorded cost ratio in `test/suite_cost.json` and every per-deck
  ledger becomes stale and must be re-measured. Value leaves and keep tables are fitted to play and may need
  the USER's call on regeneration.

## When it comes back

After Recursion, Grozoth, Last Stand and Flicker are finished. Start by measuring units per CPU-second per
deck across the fleet in one pooled batch (the batch line's `units=`, `cpu=` and `bottom_cpu_msec=`), find
the sites behind the outliers, and bring the USER a proposed reprice with its measured spread before
changing anything.
