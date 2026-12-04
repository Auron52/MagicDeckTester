# Why the EE control replay is expensive, and what removes the waste (2026-12-04)

Status: IN PROGRESS (branch `wip/ctrl-perf`). Write-up and raw numbers: `logs/ctrl-perf/` on that branch.

## The USER's brief (2026-12-04, verbatim)

*"I don't know much about this, but it sounds unreasonable. We need an approach that is less costly so you can
do what needs to be done, but just cutting accuracy is not good enough. We need an actual solution."*

Out of bounds: fewer games or seeds, a subset, a lower budget or depth, or stopping a cell early (every cell runs
to max_turns 15, USER 2026-11-29).

## 1. What makes a late Hinata game expensive

Repro cells (frozen v4 binary `build/frozen/control-mode/1097c7d98be3/mtg`, 1 thread, small lane):
`XA__hinata__bd59a9110c__c15` gi 10 and `XA__hinata__0ca4073319__c15` gi 13.

The chain, read off the game trace and the turn census:

1. **Forbidden Orchard feeds the opponent one 1/1 Spirit per Orchard per turn** (modelled per the card:
   "assume the active player taps each Orchard every turn"). A goldfish Hinata game ends by round ~5.5 with
   ~6-10 Spirits. Under EE's exile loop Hinata never sticks, the game runs to round 15, and the opponent holds
   25-27 Spirits by round 14 (gi 10: 1, 3, 5, ... 27).
2. **Soulfire Eruption targets every opposing creature** and exiles one card per target, playable until the end
   of the next turn. With 27 Spirits a Soulfire stages ~21-27 cards: the gi 10 hand is 7 cards on round 14 and
   33 (21 staged) on round 15. The search meets the same boards inside its rollouts from round ~7 on, because
   it plays toward max_turns 15.
3. **The plan enumeration over a 30-card hand explodes in the two-stage walk's payoff side (Stage B).** The
   branch-shape census for gi 10 puts 99.98% of the game's enumeration odometer (6.6e9 positions over 111k
   calls, 59k per call) on plans landing on round 15, and the two-stage report counts 2.9e9 payoff lines of
   which **99.6% no mana line can fund**. Stage B built every one of those lines (a `Line`, its digits pushed
   to `pdig`, its aggregate folded) and only then dropped it with the whole-row skip. perf (census run):
   `EnumeratePlanPositions` 33% of cpu, the single largest function.

## 2. The three questions

(a) **Why a decision's work is not bounded by its budget.** By design, three allowances stack: the per-pass
overrun ceiling is 25x the budget (`kOverrunBudgetMult`, calibrated 2026-09-09; pass 0 is never armed); a
nested lookahead inside a rollout scores every candidate to completion (`enforce_budget=false`); and the priced
per-decision ceiling is 100 budgets of priced work (`MTG_DECISION_PRICED_X`, USER 2026-11-03). gi 10's
round-12..14 decisions bill 281-287k units against 27k (10.6x), inside the 25x ceiling; 80% of the game's units
are spent after the decision's own budget is exhausted (`units_after_budget_spent=0.80`). Tightening any of
these is a budget change, which the brief excludes and which is the USER's call.

(b) **Why units under-charge work.** Stage B's positions are billed nothing -- not a unit, not a priced event
(`workctr` prices only EMITTED selections, `kOdoVisit` at `eval_and_push`). So a decision whose cost is the
payoff odometer reads as cheap in units AND in priced work: gi 10's round-15 decisions bill 94k / 54k units and
69 s priced, against 439 s / 280 s wall (6.4x / 4.1x the priced estimate).

(c) **Redundancy in the X-spell / payment enumeration.** X is not the axis: the generic provider offers one X
(max affordable). The redundancy is the payoff x mana cross product: payoff lines no mana line can fund, built
and discarded one at a time. See fix 1.

## 3. Fixes

| # | commit | what | sound / lossy |
|---|---|---|---|
| 1 | 524f0b7d9 | `MTG_STAGEB_CUT` (default on): Stage B as a DFS from the most significant digit, refusing a block whose fixed high part already fails the row skip when nothing below can add mana, a discount, or negative cost | SOUND identity fold: same lines, same order, same emitted selections; no unit or priced charge moves |
| - | b8659075c | census columns `dupc_remand/pitch/copies/fireblast` | diagnostic only |

## 4. Measurements

(filled in below)
