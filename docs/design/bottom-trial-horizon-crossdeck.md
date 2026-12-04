# Bottom-trial horizon v2 (`MTG_BOTTOM_TRIAL_HORIZON`): cross-deck evidence (2026-12-04)

This is evidence for a USER decision. Nothing was adopted: the lever stays default OFF and no GT was accepted.
For v1/v2, the Keep Mana A/B and the root cause of v1's train/serve mismatch, see `keepmana-perf.md`, "Step 2".

Binary: `keepmana-perf` tip `ddbbc00ee`, Release (`MTG_PGO=0`), src clean. One pooled `mtg --batch`
(`b1.json`, 289 jobs, 86,662 games, `--threads 2`, `taskset -c 3,5`, `MTG_BOTTOM_TRIAL_TRACE=1`). The batch held:
- every smoke job with `"flags": {"MTG_BOTTOM_TRIAL_HORIZON": true}`, compared against the committed smoke GT;
- the held-out A/B with the lever off and on, per job.

Scratch: `build/wt/keepmana-perf/scratch/hzx/`. Summaries and tools: `logs/keepmana/hzx/` (gitignored).

## 1. Which decks v2 touches

**From the code.** v2 does something only on a bottom trial that the strict turn cut stops at round S
(`m_bottom_turn_cap > 0`, `AIEngine::RolloutWinTurnFrom`). The real-game half only arms when the chosen bottom's
trial was one of those trials and won by S (`BottomCards`, end). A game moves only if all of these hold:
1. It searches (depth > 0, so `LookaheadBottoming()`). Every d0 row is inert.
2. It mulligans, and the exhaustive table does not answer the bottom. That happens with no table, a hand
   containing an unbucketed card, or a missing bottom row.
3. The turn cut is on. That is off when the profile has a refine stage (`bottom_eval_topk > 0`) or an external
   chooser is active.

A game with no clipped trial is byte-identical: with the lever on, `RolloutWinTurnFrom` only restores
`m_max_turns` to the value it already has.

**Static table coverage** (`tools/coverage.py`). Every 7-card composition under the deck's bucket caps was
checked for a bottom row of length K at every mulligan count 1..6, on the play and on the draw. All
**65 suite decks with a table: complete, `bottoming_enabled=true`, no unbucketed card.** So for those decks
condition 2 never holds, and v2 is **provably inert** for them in every format at the current artifacts.

| deck | table | profile bottom policy | v2 |
|---|---|---|---|
| Walls, Clerics, Storage Lands | none | none | **TOUCHED** (std + 2HG) |
| Keep Mana (not in the suite) | none | none | **TOUCHED** (measured in keepmana-perf.md) |
| Beasts | none | `bottom_eval_topk=5`, depth 1 (refine) | inert: the refine turns the turn cut off. Smoke ran 491 trials, 0 of them clipped. |
| the other 65 suite decks | complete | (Gods/Melira refine; Kitty `units=600`, PD `budget=1`) | inert: the table answers every bottom. Smoke trace: 0 trials in all their rows. |

Empirical check (the smoke trace): bottom trials appeared only in the Beasts, Clerics, Storage Lands and Walls rows,
and clipped trials only in Clerics, Storage Lands and Walls.

**Latent hazards (dormant today, worth knowing):**
- A deck whose table goes stale after a decklist edit (an unbucketed card) falls through to the trials and
  becomes touched.
- A no-table deck whose profile sets `bottom_eval_depth/budget/units` without a refine gets the trial clip but
  **not** the real-game half (that half requires real play settings). That is exactly v1, which failed on
  Keep Mana (11 slower, 0 faster). No suite deck is in that state today: Kitty and PD have complete tables.

## 2. Smoke with v2 ON vs smoke GT

9 of 271 jobs moved, and **no game is slower.**

| job | GT -> v2 | games | trials / clipped |
|---|---|---|---|
| walls_smoke_d5 | 4.6100 -> 4.6000 | gi4 5->4; gi15, gi68, gi87 play only | 303 / 272 |
| walls2hg_smoke_d5 | 5.1600 -> 5.0800 | gi15 6->5, gi24 6->5 | 69 / 62 |
| walls_smoke_d3 | 4.7200 (same) | gi15, gi26 play only | 157 / 142 |
| storagelands_smoke_d5 | 6.2250 (same) | gi23 play only | 70 / 63 |
| gods (d0, d3, d5, 2hg), cyclone d5 gi65 | pre-existing | (the known 5 movers) | 0 / 0, so not v2 |

The clerics rows ran 233+87+87 clipped trials and did not move.

## 3. Held-out A/B, off -> on (seeds 20020 / 21021 / 22022, outside every tier's seed range)

| deck / shape | games | avg off -> on | slower | faster | units/g on/off | ms/g on/off |
|---|---|---|---|---|---|---|
| walls d3 b10 | 60 | 4.6667 -> 4.6333 | 0 | 2 (gi15, gi49 5->4) | 0.961 | 0.911 |
| walls d5 b20 (play) | 150 | 4.6733 -> 4.6733 | 0 | 0 | **1.066** | 1.009 |
| walls 2HG d5 b20 | 60 | 5.1000 -> 5.0833 | 0 | 1 (gi45 6->5) | **1.141** | 1.113 |
| clerics d3 b10 | 100 | 5.4100 -> 5.4100 | 0 | 0 | 0.814 | 0.790 |
| clerics d5 b20 (play) | 200 | 5.2800 -> 5.2800 | 0 | 0 | 0.961 | 0.898 |
| clerics 2HG d5 b20 | 100 | 6.1200 -> 6.1200 | 0 | 0 | 0.929 | 0.939 |
| storagelands d3 b10 | 100 | 6.5600 -> 6.5500 | 0 | 1 (gi40 7->6) | 0.856 | 0.948 |
| storagelands d5 b20 (play) | 150 | 6.5067 -> 6.5067 | 0 | 0 | **1.045** | 1.082 |
| storagelands 2HG d5 b20 | 80 | 5.9750 -> 5.9750 | 0 | 0 | 0.889 | 0.446 (wall noise) |

Per deck over all shapes (paired games; games that ran trials in parentheses):

| deck | paired | net turns | units on/off |
|---|---|---|---|
| Walls | 270 (57) | **-3** | **1.077** |
| Clerics | 400 (89) | 0 | 0.924 |
| Storage Lands | 330 (67) | **-1** | 0.954 |

- **Quality: 0 slower and 4 faster over 1,000 paired games.** Every deck's net is <= 0. Clerics plays
  byte-identically: all games have the same digest, and the lever only re-prices its trials.
- **Cost is NOT uniformly down.** Units fall on every d3 row, on Clerics everywhere and on Storage Lands 2HG.
  They **rise at the play depth on Walls (+6.6%, 2HG +14.1%) and on Storage Lands d5 (+4.5%)**. Read units;
  the wall ms is 2-thread and noisy (e.g. Storage Lands 2HG at 0.446x against units of 0.889x).

**Where the extra units go** (trace `u=` per trial, `trialunits.txt`). The trial cost accounts for all of the
change. The real-game half is cost-neutral: the non-trial units move by -4%..+0% on every row (Walls d5:
+1,310 units of 4.03M). Clipping makes the losing trials' early turns more expensive on every deck. Mean
turn-1 units of a clipped losing trial, off -> on:

| shape | off | on |
|---|---|---|
| Walls d5 | 8,631 | 10,809 |
| Walls 2HG | 9,539 | 14,106 |
| Storage Lands d5 | 10,863 | 16,161 |
| Clerics d5 | 7,606 | 8,838 |

Walls d5 gi15 shows it most clearly: a stop-4 losing trial costs 5,127 units on turn 1 at horizon 8 and 35,615 at
horizon 4. That is more than the unclipped first trial's own 20,755, so lost TT sharing alone cannot explain
it. The sim key folds `max_turns`, so clipped trials do not share the first trial's entries, but that is only
part of the cost. The likely mechanism: with horizon S, no line wins inside the horizon, so the search gets no
win-turn cutoff, and each decision spends its whole budget. At horizon 8 the same search finds a later win and
cuts early. The clip saves the late turns of a losing trial. Where those turns are cheap, the net is an
increase: Walls and Storage Lands at d5, unlike Keep Mana, Clerics, and every deck at d3.

## 4. Slower games

**None**, in the smoke (vs GT) or the held-out A/B. So no d8 b0 recovery or salt test was needed. The faster
games were not attributed.

## 5. The USER decision (stated, not adopted)

v2 is engine-generic. Today it can move exactly **Keep Mana, Walls, Clerics and Storage Lands** (the decks with
lookahead bottoming and the turn cut on), and it is provably inert on the other 65 suite decks.

- **Quality passes the bar everywhere it acts.** There are 0 slower games: 0/360 on Keep Mana, 0/1,000 here, and
  0 in smoke. Every touched deck nets <= 0 turns.
- **Cost is mixed.** Keep Mana: -23..-36% units, 1.87x Hinata on the gate instead of ~2.6-3.0x. Clerics: -4..-19%.
  Storage Lands: -11..-14% on d3/2HG and **+4.5% at d5**. Walls: **+6.6% at d5, +14.1% on 2HG**, -4% at d3. So
  adopting it generically buys Keep Mana's cut at a few percent more search on Walls' and Storage Lands' play
  rows. The quality is equal or better there, but those rows cost more.
- **The options:**
  1. **Default ON for all decks.** No new code. Accept smoke/regression GT: the movers above, all equal or faster.
  2. **Keep Mana only** is **not an option the engine has.** The lever is env/per-job only.
  3. **A per-deck scope** needs a small build: a profile key (e.g. `bottom_trial_horizon: true`) read in
     `MulliganProfileIO.h` beside `bottom_eval_*`, and the three `heurarm::Flag(BOTTOM_TRIAL_HORIZON, ...)` reads in
     `AIEngine.cpp` (~2257, ~2265, ~2988) defaulting to it, with env still winning. That is about 20-30 lines
     plus a unit case, following the `bottom_eval_*` per-deck precedent. Only the opted-in decks would move.
  4. **Make v2 cost-neutral first** (a generic fix): find why horizon-S searches of losing trials cost more on
     their early turns (no win-turn cutoff inside the clip), then re-measure Walls and Storage Lands. Untried.
