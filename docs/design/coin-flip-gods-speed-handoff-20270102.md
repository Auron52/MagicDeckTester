# Coin Flip and Gods: make them fast enough for the regression suite

Handoff written 2027-01-02. For the agent on the other machine that takes these two decks.

## The job

Both decks are being pulled from every test tier because they are too slow (USER 2027-01-02). Your job is to make
their games cheaper until each passes the suite cost bar, then put their rows back.

- **Bar:** at most 0.65x Hinata's cost per real game, bottoming excluded, each deck at its shipped play setting.
  Measure with `scripts/suite_gate.py --cost decks/<Deck>` (read "THE COST RULE" in `CLAUDE.md` first).
- **Only the USER grants exceptions.** Report a near miss with its numbers; don't propose a way round the bar.
- **Allowed:** search and per-node speed work.
- **Not allowed:** changing keep, mulligan or play settings to get under the bar, or anything that makes a line
  unfindable at an unlimited budget.

Cantrips has the same problem and stays on the first machine. Don't work on it.

## Where the cost is

Measured on fresh games (not suite seeds), build of `533d16c726`, one pooled batch, 32 threads. CPU seconds per game,
bottoming excluded. The range is a 90% bootstrap range for the ratio.

| Deck | Format | Games | Mean | Median | vs Hinata | Needed for 0.65x | Slowest 10 games' share | Slowest 20 |
|---|---|---:|---:|---:|---|---|---:|---:|
| Hinata | 1v1 | 300 | 11.1 s | 4.2 s | 1 | | 37% | 48% |
| Hinata | 2HG | 150 | 13.1 s | 5.0 s | 1 | | 54% | 65% |
| Coin Flip | 1v1 | 295 | 14.8 s | 0.9 s | 1.33x (0.86-1.9) | halve it | 60% | 81% |
| Coin Flip | 2HG | 147 | 23.4 s | 1.1 s | 1.79x (0.98-3.1) | cut by 64% | 70% | 89% |
| Gods | 1v1 | 300 | 13.1 s | 1.9 s | 1.18x (0.85-1.7) | cut by 45% | 43% | 61% |
| Gods | 2HG | 150 | 18.8 s | 2.6 s | 1.44x (0.91-2.4) | cut by 55% | 48% | 72% |

A typical game is quick in both decks. Almost all the cost is in a few very slow games, so work on those.

- **Coin Flip is understated.** Eight of its games never finished (the run hit its memory cap), and unfinished games
  are likely to be slow ones.
- **The ranges are wide** because of those few games. Use several hundred games before claiming a ratio.
- **Gods does about 1,700-4,800 work units per CPU second in its slowest games, Coin Flip mostly 4,000-8,000.** So
  Gods also pays more per unit. Look for work that the budget doesn't count.

### Games to rerun

Each is one game: the number is the game index `i`, then CPU seconds in the pooled run. Run alone, a game is usually
2-4x faster than that.

- **Coin Flip 1v1:** 43 (409), 28 (373), 193 (281), 123 (242), 36 (242), 210 (239), 96 (230), 59 (216), 162 (186), 87 (181)
- **Coin Flip 2HG:** 128 (497), 47 (405), 49 (301), 94 (235), 83 (233), 77 (202), 73 (152), 114 (142), 27 (119), 62 (116)
- **Coin Flip, never finished:** 1v1 11, 24, 185, 247, 263; 2HG 26, 90, 98
- **Gods 1v1:** 166 (295), 149 (207), 118 (195), 295 (193), 242 (163), 30 (140), 183 (136), 211 (129), 54 (110), 157 (106)
- **Gods 2HG:** 29 (177), 52 (176), 0 (166), 91 (153), 8 (147), 96 (134), 46 (114), 135 (106), 113 (99), 65 (91)

The seed is `276000000 + i` for 1v1 and `276500000 + i` for 2HG, with `game_index` = `i`. This writes the manifest
for the whole 450-game sample of each deck plus Hinata; filter `jobs` by name for single games:

```python
import json
D = {'hinata': ('decks/Hinata/Hinata.cod', 'decks/Hinata/Hinata.profile.json', 30),
     'coinflip': ('decks/Coin Flip/Coin Flip.cod', 'decks/Coin Flip/Coin Flip.profile.json', 20),
     'gods': ('decks/Gods/Gods.cod', 'decks/Gods/Gods.profile.json', 20)}
jobs = []
for i in range(300):
    for d, (deck, prof, b) in D.items():
        for f in ('std', '2hg'):
            if f == '2hg' and i >= 150: continue
            j = dict(name=f'{d}_{f}_{i}', deck=deck, profile=prof, games=1, budget_ms=b, game_index=i,
                     seed=(276000000 if f == 'std' else 276500000) + i)
            if f == '2hg': j.update(starting_life=30, opponent_heads=2)
            jobs.append(j)
json.dump({'jobs': jobs}, open('m.json', 'w'))
```

Run it as one `mtg --batch`. Real cost is `cpu` minus `bottom_cpu_msec` on each result line. These seeds are now
development seeds: confirm the final number on new ones.

## What is known so far

- **Coin Flip:** one slow game has been profiled (1v1, seed 2061, `game_index` 59, budget 20: 411 s alone, 3.3M units,
  won on turn 4). Paying for spells is the largest visible item (`TapForCostSharedOnceImpl` and its inner function,
  about 13%), then comparing and copying permanents, cards and game states, then `CollectActions` (4%). No single
  function dominates.
- **Gods:** no current profile. Start there. `docs/design/analysis-gods.md` has older findings (2026-11): many states
  rather than large menus, optional Kruphix mana taps and Coliseum activations in the heaviest menus, and no branching
  on dredge.
- **Worth checking in both, not proven for either:** one decision may run up to 25 times its budget
  (`kOverrunBudgetMult` in `src/ai/TurnSolver.cpp`). In Cantrips, such decisions are where the slow games come from.
- **The Cantrips branch** (`wip/cantrips-perf-20270102-claude`) has three shared-engine changes. The Cantrips work lands
  them; test them on your decks, but don't build on them yet.
  - `MTG_PREP_TRUNC_EXACT` lets finished results be saved and reused when the budget ran out at the end. On 450 fresh Cantrips
    games: 0.83x CPU, two games faster, none slower. It looks sound so far; stored no-win results are still unchecked.
  - `MTG_NATIVE_WINDOW_TWIN_FOLD` is not proven sound and makes a unit test fail. Keep it off (it is on by default there).
  - `MTG_SIMKEY_SHUFFLE_IDS` (not compiled yet) is for an older shared bug: the rollout cache key holds the library's card
    names, but a mid-game shuffle orders cards by number, so two different boards can share one saved result. Gods and Coin
    Flip may be affected if they shuffle mid-game.
- **In the slow Cantrips games,** 60-75% of work units are forced steps with only one option, and most searched windows
  repeat a board already seen. Check whether your decks look the same.

## Work in flight that touches these decks

- **Coin Flip's discard and bottoming order is done and approved.** It lands from `wip/suite-shrink-20270102-claude`
  and cuts mulligan games from about 103 to 12 CPU seconds (1v1), 138 to 20 (2HG). Don't change it. It doesn't
  affect the bar, which excludes bottoming.
- **Gods' play is being changed by another session** on `gods-pbs-20261231` (dredge, Loam and deck-out trials; last
  commit 2027-01-02 04:03 UTC). Check that branch before you start. Report any play question to the USER rather than
  settling it, and re-measure if those changes land.
- **Coin Flip's Fiery target** (`wip/coin-fiery-target-20261228`) is a separate open item, not part of this.
- `src/ai/TurnSolver.cpp` is edited on several branches, so keep changes narrow and rebase, never merge.

## Checks before a change ships

1. **If it should not change play,** prove it: same win turns and digests on a few hundred games, plus the unit tests.
2. **If it changes play,** run a comparison on new seeds. Each deck must come out no slower overall, and each slower
   game must recover at `--depth 8 --budget-ms 0`. Use `"ignore_play_profile": true` in those jobs.
3. **Check other decks too.** Shared engine changes need the full smoke and regression tiers.
4. **Land through `scripts/push_queue.py`**, as one batch.

## Putting the decks back

Once a deck passes the bar, restore its rows, file entries and ground truth from `533d16c726`
(`test/regression_cases.sh`, `test/regression_gt.txt`, `test/gt_logs/`, `test/job_cost.tsv`), then regenerate the ground truth with the
normal accept flow, since the engine will have moved. If the removal hasn't landed yet when you start, that is
expected: it is on `wip/suite-shrink-20270102-claude`. Smoke must stay well under 15 minutes and regression under 45
with the decks back, so check the timing and tell the USER if it gets tight.

Keep progress in this file.

## Progress: Coin Flip (second machine, started 2027-01-02)

Branch `wip/coinflip-perf-20270102-claude`. Gods has not been started.

- **Where the units go.** In the slow games nearly all units are in a few decisions that run to the 25x overrun ceiling
  (18,000 -> 450,000 units). Seed 276000043 (1v1): five decisions, over 99% of its 2.26M units. It is the FIRST rollout
  pass that overruns, and 99.9% of that pass is horizon rollouts (`[p16] ... H1:90007/90003`, traced at a 5x ceiling).
- **The same pass is then run again.** With no completed pass and no win there is no line to commit, so the executor
  falls back to `SolveWithLookahead` on the identical board with a fresh budget. Its pass 1 plays the same rollouts
  and hits the same ceiling (450,009 then 450,073 units). The fallback repeats are 38% of seed 276000043's units.
- **Lowering the ceiling for everything is not safe:** at 5x, 1v1 game 96 wins on T5 instead of T4.
- **Tried and deleted (added nothing once the cause was fixed):** `MTG_REPEAT_ABORT_CROSS` (default OFF). The fallback does not start a pass the
  full search of that same board just aborted. Inert at an unlimited budget. It is a play change, so its default is
  the USER's call after a held-out comparison.
- **Being screened:** `MTG_FIRST_PASS_STAGE` on the 12 slowest finished games. It was rejected on Last Stand (0.72x units, +6
  turns in 100 games; `first-pass-budget-staging.md`), so it needs Coin Flip's own numbers.

### Cause found and fixed (2027-01-02, default OFF until the USER decides)

- **Cause:** a depth-0 rollout is the playout beyond the search horizon. Entered at an extra turn, it was given the round's ply
  back, so that turn ran a full depth-1 candidate list, whose own playouts could take another extra turn and do it again. On
  seed 276000043 one horizon leaf nested lists of 293, 1,092 and about 500 candidates and spent the whole ceiling.
- **Fix:** `MTG_ET_ROLLOUT_D0_ALL`, the rule Extra Turns already has (`MTG_ET_ROLLOUT_TRUE_D0`), for every deck. Extra turns inside
  the window are still searched in full, so nothing becomes unfindable at a large budget.
- **The 12 slow games** (development seeds): 16.88M -> 1.00M units, 13,798 -> 905 CPU s, win-turn sum 59 -> 54, four games
  sooner, none later.
- `MTG_REPEAT_ABORT_CROSS` changed nothing on top of it (identical results), so it is deleted. `MTG_FIRST_PASS_STAGE` was worse.
- **Running:** paired comparison on new seeds (277,000,000 and 278,000,000) for Coin Flip, Unpredictable Cyclone, Merfolk Turns,
  Storage Lands, Keep Mana, CMC Burn, Blood Sun and Planeswalkers.
- **Partial reading, 14:31 UTC:** Coin Flip 1v1 297 games -10 turns at 26% of the units, 2HG 150 games -1 at 24%. Unpredictable
  Cyclone 1v1 +2 in 100 and Blood Sun 1v1 +2 in 30, so those two get a larger new sample (279,000,000+) and every slower game
  is replayed at depth 8 with no budget (`ab2` in the shrines-land scratch folder).
- **Next look:** seed 276000036 still takes 238-324 CPU s for 27,614 units, so it has work the budget doesn't count.
