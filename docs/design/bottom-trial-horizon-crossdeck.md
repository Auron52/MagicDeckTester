# Bottom-trial horizon v2 (`MTG_BOTTOM_TRIAL_HORIZON`): cross-deck evidence (2026-12-04)

> **DELETED 2026-12-05 per USER.** The code for `MTG_BOTTOM_TRIAL_HORIZON` (v2, incl. the real-game horizon hand-off)
> and `MTG_BOTTOM_TRIAL_REFUTE` (+ the `budgetbind::t_silent` silent-cut counter) has been removed from the engine.
> USER: *"Essentially those changes do not help mulligan profile generation or the search after, so they are
> completely useless."* / *"All they do is make it look like the deck is faster than it actually is."* This document
> is kept as the record of what was measured.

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

## 6. Option 4: root cause of the extra cost, and `MTG_BOTTOM_TRIAL_REFUTE` (2026-12-04, hzx2)

### Root cause: the fallback lookahead, not a missing win-turn cutoff

The hypothesis in section 5 item 4 is **refuted as stated**. The clipped **line search is cheaper** at horizon S:
on Walls d5 clipped losing trials it falls from 4.32M to 3.09M units (-29%). The extra cost is the **fallback**
in `AIEngine::TakeTurn` ("No committed play for this phase", `SolveWithLookahead` on a FRESH budget).
`FullSearchLine` ranks only by win turn, and at horizon S it refuses every leaf estimate past S. So a losing
trial's line search returns **no line at all** at every decision, and every decision pays a second search. At
horizon 8 the same search usually returns a leaf-estimated line (e.g. "win=5") and needs no fallback.

Single-game repros (`MTG_FD_TRACE=1 MTG_DECISION_PROGRESS=1 MTG_BOTTOM_TRIAL_TRACE=1`, lever 0/1, unchanged src),
clipped losing trials only:

| shape | arm | decisions | fallbacks | line units | fallback units | total |
|---|---|---|---|---|---|---|
| Walls d5 s20020 (31 games) | horizon 8 | 829 | 119 | 4,321,026 | 383,791 | 4,704,817 |
| | horizon S | 829 | **829** | 3,086,512 | **2,269,149** | 5,355,661 (+13.8%) |
| Walls 2HG s22022 (11 games) | horizon 8 | 374 | **0** | 2,905,945 | 0 | 2,905,945 |
| | horizon S | 365 | **365** | 2,281,362 | 1,324,223 | 3,605,585 (+24%) |
| Storage Lands d5 s20020 (25 games) | horizon 8 | 1,146 | 70 | 5,968,681 | 399,685 | 6,368,366 |
| | horizon S | 1,150 | **1,150** | 3,894,809 | 3,133,901 | 7,028,710 (+10.4%) |

Worked example, Walls d5 gi15 (`--seed 20035 --game-index 15 --budget-ms 20`), trial stop 4, T1. Horizon 8: one
line search, depth 2, 5,127 units, line "win=5". Horizon 4: line search depth 3, 26,612 units, no line, then the
fallback (9,003 units), 35,615 in all.

The second waste: from T2 on, the clipped line search often **completes** the max-turns-clamped rung through S
with no win. At an unlimited budget the existing proven-no-win finish ends the trial there. Under a budget the
trial plays on, and every later decision searches the same subtree again and pays a fallback.

### The fix built: `MTG_BOTTOM_TRIAL_REFUTE` (HeuristicArm slot, default OFF)

This is the budgeted twin of the unlimited proven-no-win finish, for a horizon-clipped bottom trial only
(`AIEngine::m_trial_clip_active`, set in `RolloutWinTurnFrom` around the clipped `PlayOutFrom`). A clipped trial
ends (`state.proven_no_win`) at the first decision where all of these hold:
- the budgeted line search's clamped rung reached S (`turn + searched_depth - 1 >= m_max_turns`);
- it found no win;
- `!line.truncated`;
- no new `TurnSolver::TruncEvents()`;
- no new `budgetbind::t_binds`.

Properties:
- **Inert at unlimited budget.** The unlimited branch fires first, under the same test minus the cut signals.
- **Applies at every budget.**
- **No greedy pick.** It ends a trial; it chooses no play.
- **The real game never stops on it.** The chosen bottom's trial won, so it never met the test.
- **Dry-run record.** `[btrial] ... refute=<strict>,<loose>` records the first turn each test held, whether the
  lever is on or off.

Touched: `src/ai/AIEngine.cpp` (RolloutWinTurnFrom clip flag; the TakeTurn proven-no-win block), `src/ai/AIEngine.h`
(`m_trial_clip_active`), `src/ai/HeuristicArm.h` (slot + name), `src/core/GameEngine.cpp/.h` (trace field, thread_local
`t_bottom_trial_refute`), `test/unit/test_bottom_trial_refute.cpp` (+ CMakeLists).

**Why it is still a lever and not a sound fold.** The list of "prunes that bump no counter" in
`proven-no-win-finish.md` is **stale**. Twin reuse now books `g_fs_trunc_events`. The tranche bound books a bind.
The m2-fix skip and the greedy walk exit through `Exhausted()`/`Overrun()`, which book binds (or through game
abandonment, which voids the game anyway). Two kinds of read are still unaudited, so "no bind" is not yet a proof:
- the quiet spent-budget reads: `BudgetSpentQuiet` behind the provisional no-win, and the `Spent()` memo
  (~119255);
- the ~39 `Remaining()`-scaled pass and escalation gates.

Most of those gates only limit how deep the search gets, and the test already demands the rung through S. An
audit of those sites, ending in a unit case showing that a budget-starved decision never sets the flag, would
turn the lever into a collapse-freely fold.

### After the audit: the silent-cut counter (2026-12-04, refaudit)

The audit the paragraph above asked for is done: `proven-no-win-finish.md`, "Budgeted refutation: the site audit".
Every budget-dependent read reachable from the S rung was classified (table rows: RECORDS 43, HARMLESS 95). Three
mechanisms could drop work with no bind and no truncation: the priced-ceiling stops in plan enumeration and bp
derivation, the dev-seq orchestrator reporting pass 1's depth after pass 2 stopped shallower on a quiet start gate,
and the go-off cast seeds that only an unlimited node runs. There is also one latent mechanism, the unit meter
(disarmed). Each now bumps `budgetbind::t_silent`, which only the refutation reads. The strict test also requires
`t_silent` unchanged since the game's cache clear, because the FS / game-line / in-window caches live for the
whole game. With that, the lever is a **sound fold relative to the unlimited search**. It is still default OFF,
for the USER.

Re-run of the refute rows of the A/B below (`scratch/refaudit/ab.json`, one pooled batch, cores 3+5): every off
row and every lever-off v2 row reproduces its digest and units (lever-off identity). Every v2-fixed row keeps its
digest and avg win turn. Units changed only where a refutation was withdrawn:

| shape | strict refutations before -> after (withdrawn) | v2-fixed units before -> after | fixed/off after |
|---|---|---|---|
| Walls d5 s20020 | 216 -> 195 (21) | 8,934,368 -> 9,119,007 (+2.1%) | **-5.7%** (was -7.6%) |
| Walls 2HG s22022 | 85 -> 76 (9) | 6,090,853 -> 6,161,594 (+1.2%) | **+7.0%** (was +5.8%) |
| Walls d3 s21021 | 76 -> 72 (4) | 2,051,671 -> 2,055,328 (+0.2%) | -9.7% (was -9.8%) |
| Keep Mana d5 s5005 | 843 -> 838 (5) | 13,280,563 -> 13,294,625 (+0.1%) | **-46.1%** (was -46.2%) |
| all other shapes (8) | unchanged | unchanged | unchanged |

None of the 39 withdrawn trials won. Clerics and Storage Lands lost none. The withdrawals were not attributed
between the priced stop and the dev-seq pass 2: none of these decks holds a seed piece, so it was one of those two.

### Pooled held-out A/B (one batch, cores 3+5, binary = WIP 7a5c9cf91)

Units per shape. The off arms for Walls, Clerics and Storage Lands come from b1 (section 3). Byte identity holds:
this batch's `walls_off_d5_s20020` reproduces b1's digest `9b8d8bf1f482c53b` and units 9,672,084, and every
v2-old row reproduces b1's v2 units.

| deck | shape | off | v2-old | v2-fixed | old/off | fixed/off | avg win turn off / old / fixed |
|---|---|---|---|---|---|---|---|
| Walls | d5 s20020 (150) | 9,672,084 | 10,307,819 | 8,934,368 | +6.6% | **-7.6%** | 4.6733 / 4.6733 / 4.6733 |
| Walls | 2HG s22022 (60) | 5,756,313 | 6,566,327 | 6,090,853 | +14.1% | **+5.8%** | 5.1000 / 5.0833 / 5.0833 |
| Walls | d3 s21021 (60) | 2,275,121 | 2,187,266 | 2,051,671 | -3.9% | -9.8% | 4.6667 / 4.6333 / 4.6333 |
| Storage Lands | d5 s20020 (150) | 14,778,910 | 15,447,346 | 14,403,220 | +4.5% | **-2.5%** | 6.5067 (all) |
| Storage Lands | 2HG s22022 (80) | 8,937,456 | 7,945,329 | 6,901,238 | -11.1% | -22.8% | 5.9750 (all) |
| Storage Lands | d3 s21021 (100) | 7,761,697 | 6,640,773 | 6,457,664 | -14.4% | -16.8% | 6.5600 / 6.5500 / 6.5500 |
| Clerics | d5 s20020 (200) | 5,667,250 | 5,448,397 | 4,360,437 | -3.9% | -23.1% | 5.2800 (all) |
| Clerics | 2HG s22022 (100) | 6,630,537 | 6,157,941 | 5,467,857 | -7.1% | -17.5% | 6.1200 (all) |
| Clerics | d3 s21021 (100) | 2,198,316 | 1,790,389 | 1,686,606 | -18.6% | -23.3% | 5.4100 (all) |
| Keep Mana | d5 s5005 (120) | 24,669,419 | 18,587,564 | 13,280,563 | -24.7% | **-46.2%** | 5.9833 / 5.9583 / 5.9583 |
| Keep Mana | 2HG s5005 (60) | 19,943,821 | 14,127,586 | 10,842,704 | -29.2% | **-45.6%** | 6.2000 / 6.1667 / 6.1667 |
| Keep Mana | d3 s6006 (30) | 3,113,021 | 2,432,828 | 2,295,043 | -21.8% | -26.3% | 6.1667 (all) |

- **Slower games: none.** That holds for v2-fixed vs off, v2-fixed vs v2-old, and v2-old vs off. v2-fixed and v2-old
  differ in **0** games on every shape, so the refutation never changed a bottom pick here. The games where v2
  differs from off (1-3 per shape) are all faster. No d8 b0 recovery was needed.
- **Lossiness on this sample: none observed.** Of 2,958 clipped trials in the v2-old arm (lever off, dry-run record),
  2,870 met the strict test and 2,872 the loose test. **0** of either then won. All 86 clipped wins are among the
  trials the test never met.
- **The goal is met on 11 of 12 shapes.** The miss is **Walls 2HG, still +5.8%** against off (down from +14.1%).
  The cause is the per-turn split of its clipped losing trials (units): off T1 0.82M, T2 0.79M; v2-fixed T1 1.17M,
  T2 1.31M; T3+ is cheaper. Walls 2HG trials refute mostly at T3/T4 (66 of 85). Their T1/T2 line searches bind,
  so no refutation is possible there, and each of those decisions still pays the fallback.

### Is there a sound way to skip the fallback at a decision whose line search bound?

**No, not with zero loss at every budget.** The reasons:
- In a clipped trial the fallback's job is to choose the trial's play when the budgeted line search found no win
  inside S. Its rollouts, capped at S, can find a win that a bound line search missed, and the trial then follows
  it.
- So skipping it is sound only where no line from the current state wins by S. Only a COMPLETE search proves that,
  and a decision whose budget bound is by definition not complete.
- **Giving the fallback the line search's leftover budget** (rejected earlier) is a greedy pick in the window. With
  the budget spent, pass 0 of `SolveWithLookahead` aborts after its first candidate and plays it.
- **Letting `FullSearchLine` return a non-winning line** would be a new ranking policy. At unlimited budget it would
  change which line is played, so it is not a no-loss change.
- **Sharing the line search's work through a cache** can only cut wall time. Units must be re-charged (caches must
  not change units), so the budgeted decision cannot change.
- **An admissible damage upper bound** ("even the most optimistic line cannot deal lethal by S") would be a sound,
  budget-independent refutation. But it needs a deck-generic bound that holds for combos and other unbounded
  engines, and no such bound exists in the engine today.

The sound skip that does exist is the one built: end the trial where the budgeted search did complete the rung
through S. Finishing the audit above would make it sound outright. The T1/T2 fallbacks at bound decisions are the
residual cost, and only a USER-sanctioned lossy rule (or a settings change) can remove them.

### USER decisions (data in)

1. **`MTG_BOTTOM_TRIAL_REFUTE` (default OFF).** Audited 2026-12-04: with the silent-cut counter it is a sound fold
   relative to the unlimited search (see "After the audit"). 0 observed losses; 0 slower games; units -2.5..-46% vs
   off on 11 of 12 shapes (Walls 2HG +7.0%). It only acts together with v2.
2. **v2 itself (section 5).** With REFUTE, option 1 (default ON for all decks) costs more than off on one shape only:
   Walls 2HG, +7.0% after the audit (+5.8% before it withdrew 9 refutations).
