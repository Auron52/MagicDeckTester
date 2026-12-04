# Keep Mana cost work -- handoff (2026-12-03, perf agent, stopped at ~380K context)

Worktree `.claude/worktrees/keepmana`, branch `keepmana-analysis` (LOCAL, never push). Full write-up: ledger
`docs/design/analysis-Keep Mana.md`, section "Cost work".

## Done (commits)
- `5e747118c` Free-turn reach certificate now serves annihilator / library-exile decks (SOUND, default ON).
  `GoldFishRunner::DeckLockNeedsLandStrip` no longer excludes `annihilator` or `attack_exile_defender_top`.
  `DeckTouchesOpponentZones(deck, library_exile_attack=false)` was added for it. The proof is in the code comment.
  There is a unit case in `test/unit/test_free_turns.cpp`. This re-arms the rollout kill-only identity for Keep Mana.
  - Units on the keepmana regression rows: -4.2% (d5 s2002 -2.2%, d5 s3003 -5.2%, 2HG -4.9%, d3 -4.0%).
  - 164/165 games digest-identical, 1 faster, 0 slower.
  - `MTG_FREE_TURN_REACH_AUDIT`: UNSOUND=0, hand_touched=0, 22.4% of checks certified.
  - Unit 4569/4569; scenarios 698/698.
  - Smoke (THREADS=4 MTG_PGO=0): 266/271. The 4 Gods rows are the pre-existing phase-A bank-fold movers (same digests
    as phase A/B). The one new mover is cyclone d5 s1001 gi65 T6->T5. Everything else is byte-identical. GT NOT accepted.
- `8638e11df` Ledger: clean gate re-measurement plus the extra-turn edge probe result.
- Working tree is clean.
  - CAUTION: `build/Release/mtg` is currently the UNSOUND PROBE build (FreeTurns.h edit, since reverted in source).
    Run `MTG_BUILD_JOBS=4 ./build.sh` before using it.
  - The committed-source binary is saved at `build/scratch/kmperf/bin/mtg.c1`. The pre-change baseline is `bin/mtg.base`.

## Gate numbers (clean, one pooled batch, commit 5e747118c, 4 threads; `build/scratch/kmperf/gate.out`)
| shape | s/game | K units/game |
|---|---|---|
| keepmana2hg d5 b20 (worst) | 37.05 | 424 |
| keepmana d5 b20 | 25.51 | 306 |
| keepmana d3 b10 | 12.94 | 171 |
| hinata d5 b30 (worst) | 9.08 | 69 |
| hinata 2HG | 6.57 | 60 |
| hinata d3 | 4.86 | 45 |

**Ratio 4.08x, still FAILS the 3x gate.** The earlier 3.74x run was contaminated by overlapping runs that inflated Hinata.

## Key finding
- 89.8% of units (89.5% of wall) are mulligan-bottoming TRIAL games. The real game is ~39K units/game.
- The static keep rule (`curve_check two_drop`) mulligans 67% of games and 43% twice.
- Counterfactuals measured, nothing adopted. Each takes the worst shape to ~3.5 s/game, about 0.4x Hinata:
  - `MTG_BOTTOM_ROLLOUTS=0`: 3.54 s
  - profile `curve_check none`: 3.15-4.77 s; mulligan rate 4.8%
- The bottoming machinery is already tight. No sound cut beyond it was found.
- The extra-turn edge-prune stand-down has zero prize: the unsound probe moved no units.

## Remaining, in order
1. USER decision on the gate. These are USER-owned options, so surface them and do not adopt:
   - a keep-rule change (e.g. `curve_check none`);
   - per-deck `bottom_eval_*` cheap trials;
   - `MTG_ALLOW_UNTESTED_DECK=1`, so the keep table can be generated first.
2. Rebuild Release from clean source.
3. Optional: accept nothing. The parent decides on GT for the Cyclone mover with the other phase changes.

## Running jobs
None. All of my batches finished; PID 682151 (gate) is done.

## USER rulings in the brief/ledger (verbatim)
- "Please analyze Keep Mana, though we should keep the CPU usage low for now (say no more than 6 threads) to allow for work in the other container"
- Bank fold: "We don't need to search this. I don't think the viewer should be obnoxious about it either. Asking me about individual lands certainly would be. It should just bank it when it would be wasted otherwise. i.e. Just before any untaps."
- "I think Gods was the only other deck with Kruphix and realistically it doesn't really use this effect, so it is primarily important for this deck."
- "It can be Awakening and 10 mana or Awakening + Wilderness Reclamation and 7 mana"
- "once the deck can produce 20 mana with Eye of Ugin out we have an Emrakul loop."
- "It doesn't need to be 20 mana's worth of lands. It can be Awakening and 10 mana or Awakening + Wilderness Reclamation and 7 mana"
- "We have almost no blue in the deck (only Kruphix which only needs one blue) so there is no real drawback to banking like this. The only exception is if we want to use the Simic Growth Chamber blue mana, but that should just be used up in main 1 to be safe."
- Extra turns count as part of the same round (USER ruling 2026-10-26, Unpredictable Cyclone).
- Brief constraints: at most 4 threads for this agent; no lossy narrowing (report it, leave it OFF); mulligan/keep policy is USER-owned (coordinator: "do NOT change the profile's keep rule").
