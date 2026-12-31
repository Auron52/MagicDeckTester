# Duel speed: a budget-faithful duel decision (checkpoint, 2026-12-31)

USER (2026-12-31, verbatim): *"One thing that we absolutely need to deal with is those super slow games. The duel running
needs to be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."*
and *"So this means we are lacking necessary prunes."*
USER (2026-12-30): K stays >= 8 (*"hence the 8 world minimum"*); cost comes from a mix of heuristic prunes, *"and likely an
occasional prune that cuts some options, but also reigns in weird behaviour. We don't want to rely on that too much"*.

Branch `wip/duel-speed` (base `wip/ctl-int13i` 240fc0995b). Scratch: `build/scratch/duel-speed/`.

## Status

* Built and unit-tested (doctest `duel-speed*`, 3 cases): the levers below, all DEFAULT OFF, env-only (no heurarm slot
  yet: a pooled per-job A/B needs slots added at integration; they were left out so the change touches no widely included
  header and rebuilds 5 TUs instead of ~700).
* Panel running (see "Panel"): `panelA` = ctl arms, `panelB` = bundle arms, both with `MTG_DUEL_DCOST=1`.

## The levers (src/duel/DuelSpeed.h)

| lever | class | what |
|---|---|---|
| `MTG_FCAST_AFFORD` | (b) re-price | every lazy counterfactual game a lookahead line reads inside the horizon (set games: land / mana / hand / addition; ForecastAlt removal games) is played only if the decision's remaining budget covers its estimate (the forecast's own game units, x `MTG_FCAST_CPU_PRICE` when on), and the decision that PLAYS it pays its units (pay on play; a played game reads free). Refused: additions dropped, else no set game, else the alternative skipped. Supersedes R1's once-per-decision charge while on. Generalises `MTG_DUEL_FC_ADD_CF_AFFORD`. |
| `MTG_FCAST_CPU_PRICE` | (b) | exists (s9slow-cyc): x16 on the forecast-game price |
| `MTG_DUEL_BLOCK_PRICE` (+`_UNITS`, default 4) | (b) | P1: each scored block declaration in `SearchBlocks` charges 4 units (107 us / the 25 us reference unit), +1 per 64 staged, via `TurnSolver::ChargeDecisionUnits` |
| `MTG_NCK_COMPLETENESS_PRICE` | (b) | P2: exists |
| `MTG_NCK_RESCORE_BASE_CEIL` | (b) | P6: the deciding-cell re-score's overrun ceiling is 25 x the BASE decision budget, not 25 x its 4x budget (`duelspeed::OverrunBaseScope`) |
| `MTG_DUEL_DCOST=1` | log only | one `[duel-dcost]` line per real NC-K main-phase decision: budget, units, own-thread CPU, forecast-game CPU by kind (main / alt / set / add / ctr, booked to the reading thread), block calls / declarations / ms, vote extra / rounds / cells / re-scores, afford refusals and paid units. `build/scratch/duel-speed/dcost.py` tabulates it. |

Every one is inert at an unlimited budget: `TurnSolver::DecisionBudget()` is null there, the admission admits, the charges
return 0, and the re-score never runs.

## The human-play path

`tools/play/server.js` -> `mtg <human deck> --claude-play --duel-opponent <deck> --depth 0` (main.cpp RunClaudeDuel).
The AI side plays at its deck's `value_play` (none of the five small-set decks has one, so the built-in **d5 / 20 ms =
18,000 units per decision**), K = 8 (`MTG_DUEL_NC_K`), the duel manifest's defaults (race, respond, develop 3 turns,
develop_alt, NC), **no turn budget** (the batch's `a/b_turn_budget_ms: 100` is not applied). Single-threaded: the K world
searches and the vote run in sequence on the side's thread, and every forecast game runs on a scratch thread the reader
joins at once. So the human waits the AI decision's full CPU.

## First measurements (2026-12-31 ~02:00 UTC)

* set10 (int13h, per half-turn): Enchanted Evening pays the addition counterfactuals -- P__EE__Stompy__01 round 4 EE:
  7,946 s CPU of which 7,801 s forecast games (86 s with MTG_DUEL_FC_ADD_CF=0); P__Cyclone__EE__00 round 2 EE: 3,479 s,
  3,308 s forecasts. Merfolk's own search vs Stompy: 664 us per unit (block scoring); EE 250 us, Cyclone 81 us; the
  reference unit is 25 us.
* Trace of Cyclone vs EE round 1 (int13i): 106 addition games in EE's first turn, ~169k game units each.
* Bundle (AFFORD + CPU_PRICE + BLOCK_PRICE + COMPLETENESS_PRICE + RESCORE_BASE_CEIL) at the human route's settings
  (d5 b20, no turn budget), EE vs Stompy seed 01 to round 4: 619 s CPU for the 8 half-turns, worst decision 180 s
  (Stompy's: own search 135 s on 808k units, 8 EE main forecasts 46 s); main forecasts are half the CPU.
* The per-search admission does not bound a decision: each of the vote's ~100 searches gets a fresh budget and admits
  about one game (bundle EE T3 at turn budget 100: 99 addition games, 100 s) -> MTG_FCAST_POOL (one allowance per
  decision, K x budget).

## Next steps

Panel arms running (build/scratch/duel-speed/handoff.md): ctl (panelA), bundle (panelB), bundle + pool (panelC). Then:
identity check of the levers-off binary vs int13i; a perf profile of one Stompy-vs-EE decision (own search at ~167 us
per unit is not block scoring); EE main forecasts (~10 s per game, 8 per opponent decision) need either fewer / cheaper
forecasts (USER-owned settings) or the K worlds and their forecasts run in parallel for the human route (an identity
change, wall / K).
