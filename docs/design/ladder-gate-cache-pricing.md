# Ladder start gate fooled by cache-answered passes (deferred; found 2026-12-19, Flicker perf 4)

Status: **DELETED 2026-12-24 (USER ruling; see "Outcome" at the end).** Was built default OFF (2026-12-19, Flicker perf 5)
and measured on Flicker; the fleet A/B was never run.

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

## Built (2026-12-19, Flicker perf 5) -- `MTG_LADDER_GATE_HIT_PRICE`, default OFF

`gatehit` in `src/ai/TurnSolver.cpp`: side maps `t_glc` / `t_iw` (entry key -> {stored cost, storing decision id}),
written at every gamelc / inwin store and widen when the lever is on; the cost is the node's GameWorkMeter units plus the
priced hits inside its subtree. Every hit (gamelc win / no-win / leaf-free / leafless-reads-leafed, inwin win / no-win)
adds the entry's cost to a thread-local sum; FullSearchLine's start gate reads each pass as units + its priced hits
(`gc_prev`, `gc_prev2`). Per-job heurarm slots `MTG_LADDER_GATE_HIT_PRICE` and `MTG_LADDER_GATE_HIT_PRICE_XDEC` (price
only entries an EARLIER top-level decision stored; `gatehit::DecScope` at FullSearchLineHybrid). `MTG_P16_TRACE` prints a
`g<k>:<priced>` record per pass. Not applied to the jump ladder (`s_esc_jump`, escalation only) or the sampled-gate arms.

Measured (Flicker 40 games seed 9001, one pooled batch, `MTG_FD_ORACLE=1`; details in `analysis-Flicker.md`, "Perf pass 5"):

| arm | d3 b20 avg / units | d5 b40 avg / units |
|---|---|---|
| off | 6.2250 / 17.76M | 6.2000 / 37.56M |
| on | 6.2500 / 12.80M (-27.9%) | 6.2250 / 20.28M (-46.0%; cpu -23%) |
| xdec | 6.2500 / 12.83M | 6.2250 / 20.79M |

Slower under on: gi 9 (6 -> 7), gi 19 (5 -> 6); faster gi 1 (7 -> 6); same at both depths. d3 b0 per-game units and win
turns identical in all three arms (inert at unlimited budget). The on arm exposes an end-step blink pin overflow (seed 9007
T8, 12 ordinals; census overflow 30,720) that must be fixed before shipping. Still owed: the gate re-measure vs Hinata,
the fleet spot set (7 decks + Hinata, held-out seed). d8 b0: gi 9 T6, gi 19 T5 (both recover).

Perf 12 (2026-12-20): perf 11's "priced seed 9006 gi 5 d3 b0 ran > 3 h" was a misread (batch 4 was killed at 3 h of batch
wall; no running game was older than 17 min). Pooled d3 b0, 12 games, arms off / on / nowin+mult4 / refuse-only: identical
digest and units. The lever is now inert at b0 BY CONSTRUCTION rather than by `Remaining() == LLONG_MAX` arithmetic:
`gatehit::On()` is false in an unbudgeted play frame (`g_unbudgeted_play`), so nothing is written or read there. Budgeted
priced play unchanged (d3 b10 seed 2002, 60 games: d10d6906 / 11,188,205). Details: `analysis-Flicker.md`, "Perf pass 12".

## Outcome: lever DELETED (USER ruling, 2026-12-24)

USER ruling, verbatim: *"Yes, I would drop it entirely if we don't start to see signs of a notable win. So far all of the
results have been significantly negative in my estimation."*

The final measurement showed no win: 200 paired Flicker games, seed 93001, d5, each arm on the same seeds.
Every job carried the per-job flags `MTG_FLICKER_TIER_MV=true`, `MTG_FLICKER_SITUATIONAL_BLINK=true`,
`MTG_FLICKER_HOLD_FETCH_FOLD=false` (binary built at bd0a306e4, whose src tree is identical to bfd96e94d's); the table, the
repro-game counts and the game 51 figures below hold under those flags, not under default flags.

| arm | avg win turn | paired diff vs off | total ms | ms excl. gi51 |
|---|---|---|---|---|
| off, b20 | 6.215 | -- | 26.33M | 5.14M |
| on, b20 | 6.270 | +0.055, se 0.0176, 12 worse / 1 better | 4.37M | 4.27M |
| off, b16 | 6.230 | +0.015, se 0.0112 | 26.90M | 4.75M |

- In the 13 targeted repro games (d5 b20) the lever was a turn slower in 11 and faster in 1 (g153).
- Game 51 (repro `--seed 93052 --game-index 51 --games 1`) took 21,196 s and 98.9M units with the lever off, against 98 s
  and 0.65M units with it on. The lever hid an unbudgeted blow-up; it did not fix one.
- Verdict: worse quality, and a worse cost/quality trade than simply lowering the budget.

Deleted: the heurarm slots `LADDER_GATE_HIT_PRICE` / `LADDER_GATE_HIT_PRICE_XDEC` (`HeuristicArm.h`), the `gatehit`
namespace and every use of it in `TurnSolver.cpp` (the gamelc / inwin side maps and their hit / store sites, the start gate's
priced estimate and its recovery arms, the FIT walk's priced and `_raw` probe records, the `'g'` P16 trace record, the
`DecScope`), the env readers `MTG_LADDER_GATE_HIT_PRICE{,_XDEC,_MULT,_NOWIN,_REFUSE_ONLY}`, and the per-job `ValueArm`
fields / manifest keys `gate_hit_mult`, `gate_hit_nowin`, `gate_hit_refuse_only`. The lever was default OFF, so the deletion
is byte-identical for default play (digest batch below). The design note above stays as the record of the defect: the
cache-fooled start gate is still real, and any future fix must answer the quality result here.

Byte-identity check (default flags; one pooled `--batch` per binary, 2 threads, `MTG_PGO=0`; base = Release built from bfd96e94d's src):

| job | base digest / units | after deletion digest / units |
|---|---|---|
| Flicker d5 b20, seed 93001, 20 games | fb4fcb045b72c885 / 3,138,381 (avg 6.30) | fb4fcb045b72c885 / 3,138,381 |
| Flicker d5 b20, seed 91122 gi 121 | 925ad523e1de9a2f / 2,180,742 (wt 7) | 925ad523e1de9a2f / 2,180,742 |
| Eldrazi Displacer Flicker (play settings), seed 1001, 10 games | c022eb8e5391bd50 / 133,149 | c022eb8e5391bd50 / 133,149 |
| Hinata (play settings), seed 1001, 10 games | 8868e4850cdc7414 / 928,969 | 8868e4850cdc7414 / 928,969 |
