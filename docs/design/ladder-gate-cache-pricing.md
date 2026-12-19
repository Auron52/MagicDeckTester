# Ladder start gate fooled by cache-answered passes (deferred; found 2026-12-19, Flicker perf 4)

Status: **diagnosed, not built.** A fleet-wide change to budgeted play, so adoption is the USER's call.

## The defect

The iterative-deepening ladder in `TurnSolver::FullSearchLineHybrid` (`src/ai/TurnSolver.cpp`, the "Start gate" block)
admits pass k+1 when `c_k * (c_k / c_{k-1}) <= gate_alpha * remaining`, where `c_k` is the budget units pass k
consumed. When pass k (and k-1) was answered from a cache, mostly the per-game line cache (`gamelc`, "cross-decision
tree reuse": the previous decision's subtrees one ply down) and the in-window cache, its cost is a few units and it
ran no leaves. The ratio is then ~1 and the estimate is tiny, so pass k+1 is admitted, and that pass is the first one
that really searches. It costs 5-10x the decision's budget.

Example: Flicker seed 2034 gi 32 (d5 b20, budget 18,000 units), a T4 decision in a mulligan bottom trial,
`MTG_P16_TRACE=1`:

```
T4 used=189876 limit=18000 cd=4 | H1:2/0 H2:2/0 H3:2/0 H4:189870/183500
```

Passes 1-3 cost 2 units each with 0 leaf units; pass 4 cost 189,870 (96.6% leaf units).

The engine already documents the same thing for a bounded pass 1 (`_pabb`: "a bounded pass 1 answered from the game
cache is no predictor of pass 2", HO2 Mill 19410160 T2), and fixes it only as an A/B arm (deck-key tag) and only for
the rollout game cache, whose entries store their cost (`rgc::E::cost`). `gamelc` and `inwin` entries store no cost.

## Size

Census batch (`MTG_TURN_CENSUS`, p4a binary, seed 2002; Flicker d5 b20 30 games, Hinata d5 b30 75 games). "Cheap-warm
commit" = a decision whose committing pass cost more than the budget and more than 20x all its warm-up passes together:

| deck | over-budget decisions' share of units | excess over budget | cheap-warm commits | their share of units | their excess |
|---|---|---|---|---|---|
| Flicker d5 b20 | 65.3% | 33.3% | 73 of 902 | 25.9% | 12.9% |
| Hinata d5 b30 | 72.5% | 34.7% | 3 of 294 | 1.7% | 0.4% |

So both decks overrun the budget by about a third overall (the ordinary ladder overshoot), but the cache-fooled shape is
Flicker's (gi 32 alone: 82% of the hybrid's units sit in decisions whose final pass cost > 20x the previous pass).

## Proposed fix (not built)

Price a cache-answered subtree at its stored computation cost IN THE START GATE'S ESTIMATE only, not in the budget:

1. At each `FSLineWin` node that stores into `gamelc` / `inwin`, record the node's cost: budget units consumed in its
   subtree plus the priced cost of the cache hits inside it (a thread-local running sum, so nesting prices
   recursively). Keep it in a side map keyed like the entry, so `sizeof(FSLineEntry)` and every byte cap derived from
   it are unchanged.
2. On every hit, add the entry's stored cost to that thread-local sum.
3. In the ladder, the gate's `c_k` = units consumed + the priced-hit sum accumulated during pass k.

Properties: inert at unlimited budget (the gate does not run), so nothing becomes unfindable; it changes budgeted play
wherever the cache answered the warm-up passes (those decisions would commit at the cached pass instead of running a
5-10x pass). Upper bound on the saving at Flicker's gate shape is about the cheap-warm share (~26% of units); Hinata
~2%. It also moves the other decks' play wherever it fires, so it needs the usual play-change validation (held-out A/B
on the decks that move, GT accept) and a USER decision: it trades depth on those decisions for budget adherence. The
USER's 2026-10-30 rule that a cache hit should charge what its miss would (`cache-unit-neutrality-audit.md`, the
"transposition class" #11-#14) is the same question asked of the budget itself; this is the narrower gate-only form.

## Context for the Flicker suite-cost gate

The same census splits Flicker's cost: 135 playthroughs for 30 games (the pre-keep-table mulligan bottom trials play
each candidate bottom as a full game), the real game being 26% of units (~87K units/game against Hinata's 79K) and
11.2K units per decision against Hinata's 20.2K. Per-unit wall is ~1.23x Hinata's. So Flicker's real-game search is
about Hinata's; the ~9x gate ratio is the bottom trials.
