# NC search ignores the play budget: many decks are intractable under MTG_NC_SEARCH (2026-12-27)

Status: DEFERRED (found during the NC rung-retirement A/B, not fixed). Pre-existing, identical in both arms of that
A/B, so not caused by the retirement. Self-contained.

## The problem

The non-clairvoyant play instrument (`MTG_NC_SEARCH=1`) is the honest bar for clairvoyance questions and is the
shape 1v1 / control-mode play inherits. Under it, most main-phase decisions are **unbudgeted**: the deck's play
depth and budget (`--depth`, `--budget-ms`, the profile's `value_play`) do not bound them at all. Multi-hour games
report `units=0..57` in batch output: the budget-unit counter sees only the non-main decisions (mulligans, combat,
the odd provider search), not the NC plan choice that dominates the CPU.

So a deck's NC games run at a fixed, unbounded cost per decision that grows with the menu size and the game length.
Decks with wide menus (tribal creature decks, mana-dense decks, storm/ritual chains) take tens of minutes to many
hours per game, and memory climbs with them.

## Where the budget is skipped (read-only look; not fixed here)

`AIEngine.cpp` (around line 5760, the real-play plan choice) routes both mains to
`TurnSolver::ReshuffleAvgChoosePlan(state, s_nc_k, s_nc_depth, m_max_turns, m_search_post_combat, is_pre_combat_main)`
when `NcSearchOn()`. It takes **no budget argument**, and its parameters do not come from the play settings:

* `K = MTG_NC_K` (default 8) reshuffled futures, `depth = MTG_NC_DEPTH` (default 2). The deck's play depth (5/6) and
  per-decision budget are never read, so `--depth 8 --budget-ms 0` and the play setting give the **same** NC plan
  choices (confirmed 2026-12-27: Dragonstorm gi185 and Stuffy Doll gi75 replay byte-identically at both).
* `TurnSolver.cpp` `ReshuffleAvgChoosePlan` (around line 155473): for each of K samples x each root plan
  (`NcRootPlans`), it applies the plan, simulates combat, then runs `SolveWithLookahead(..., depth, max_turns, nullptr, ...)`
  for this turn's second main and `SimulateToEnd(r, depth, max_turns, nullptr, ...)` for the rest of the game, both
  with `budget == nullptr`. Under `HonestTeacherGuard` each continuation turn re-plans against a fresh reshuffle,
  i.e. a depth-2 search at **every** future ply of every sample of every candidate, unmemoised (the function's own
  comment: "expensive by construction (K x #plans x unmemoised honest rollout)").
* Cost per decision is therefore about K x |root plans| x (turns left) x (one unbudgeted depth-2 solve per ply). With
  wide menus each depth-2 solve is itself large, and nothing caps it. `MTG_NC_TRACE=1/2/3` already instruments it
  (menu size, slow (plan, sample) evaluations over 1 s, per-decision wall).

## Evidence (seed 9900001, `mtg.ret` on `wip/nc-retire-rungs-20261226`, both arms identical in this respect)

Scratch: `/workspaces/MagicDeckTester/build/scratch/nc-retire/` (`ab1`..`ab5`, `pilot`, `chain.log`; heartbeat and
`SLOW-GAME` lines in the `.err` files). 32 workers.

| Deck | What happened |
|---|---|
| Goblins | gi10 ran **7.3 h** without finishing (base arm; heartbeat `slowest 7.33h goblins__base gi=10`, rss 13.5 G); gi70 similar, 5-7 h. 14 finished games over 10 min, max 123 min (`units=0`). |
| FiveColour | gi4 pair never finished; 36 finished games over 10 min, max 45 min. |
| Gods | games 1-2 h each (60 finished games over 10 min, max 83 min); ret arm reached only 40 games before the batch was stopped. |
| Elementals | about 31 games over 2.3 h in flight when stopped; 41 finished games over 10 min, max 72 min (`units=0`). |
| EDF | games about 1.8 h each at 20 workers (43 over 10 min, max 94 min); base 122/200, ret 0 when stopped. |
| PD | gi143 ran over 5 h in **both** arms (never finished); 26 finished games over 10 min. |
| Hydras | NC games 20-30 min each with memory climbing until the batch hit its own 40 G RSS cap and aborted (rc 137), although the 4-game pilot said about 9 s/game. |
| Greenstompy | games about 0.5 h. |
| Kitty v3 | completed, but 51 games over 10 min, max **175 min** (gi164). |
| Beasts | completed, 22 games over 10 min, max 135 min (`units=0`). |
| Fluctuator, Bruna, Martyr, Elves | completed, with games of 37-40 min. |
| Excluded by the 4-game pilot (NC-slow or unscreened in time) | buyback, cipher, coinflip, creature_giving, donate, extraturns, firebreathing, landfall, melira, merfolkturns, mill, modernauras, shades, shadowborn, snow, treefolk, vampires, whiteknights, worldfire (13 with a game over 17 min in the pilot, 6 that never finished one). |
| Excluded before the A/B (known NC-intractable) | NivMizzetCombo, AccomplishedAlchemist, Walls, Maze's End, Hinata, Cyclone. |

About half of all `SLOW-GAME` (over 30 s) lines across ab1..ab5 report `units=0` (3,526 of 6,836).

A separate oddity seen in the same runs: **Sea Creatures never wins under NC** (200/200 games unwon, about 5 ms per
game, `units=0`) while its budgeted suite rows win around turn 5.8. Not investigated; likely the NC root menu or a
provider path returning an empty/idle plan for that deck. Worth a look in the same pass.

## Why it matters

* NC is the bar for "is this loss clairvoyant?" (the slower-game clairvoyance test) and the measurement for
  non-clairvoyant quality questions (the partial-line payment work, `MTG_NC_RETIRE_RUNGS`). A third of the suite
  cannot be measured at a useful cost, so those decks get no NC evidence at all: the 2026-12-27 rung-retirement A/B
  had to run in five batches and still covers only 49 decks fully.
* 1v1 / control-mode play is non-clairvoyant by nature; if it inherits this route, its games inherit the cost.
* It contradicts the project's budget rules: a budget may re-price work, and every search should respect the play
  setting. Here the play setting is not consulted at all, and memory is unbounded (Hydras hit the cap).

## Directions (for whoever picks this up; none tried)

1. Thread the decision budget into `ReshuffleAvgChoosePlan` (charge units per (plan, sample) continuation, share the
   per-decision budget across the K x plans evaluations), and pass it to the inner `SolveWithLookahead` /
   `SimulateToEnd` instead of `nullptr`. Under the completeness rule, at `--budget-ms 0` it must stay as today.
2. Decide what "play depth" means under NC (today `MTG_NC_DEPTH`, default 2, independent of the deck's depth) and
   make it a setting rather than a hidden constant.
3. Memoise the honest continuation where the key allows it (the sampled library is part of the key).
4. Re-run the NC pilot screen (4 games per deck) afterwards; the goal is every suite deck NC-measurable.
