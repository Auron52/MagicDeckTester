# TurnSolver.cpp 145376-159912, second pass, first half: the plan loop, wave phases and stores of `FSLineWin`

- Snapshot `build/scratch/review2/tree`. Line numbers are `src/ai/TurnSolver.cpp` unless another file is named.
- **READ** = seen in the code. **COUNTED** = a search, stated. **INFERRED** = my reasoning. Nothing was built or run.
- "Byte-identical" means expected to be; smoke must confirm it.
- **`FullSearchLine` (from 153262) was in my half and I did not reach it.** See Coverage.

`FSLineWin` searches one turn. It tries plans in several loops, one after another:

| Loop | Lines | What it tries |
|---|---|---|
| main loop | 150369-151690 | the enumerated plans |
| node children | 151054-151249 | continuations of a plan that stopped at a breakpoint (a mid-turn draw or reveal) |
| breakpoint waves | 151749-151942 | the lower-ranked continuations |
| group waves | 151981-152122 | plans left out by the group cap |
| Revelation waves | 152137-152241 | further Diabolic Revelation packages |

| Id | Kind | Finding | Play | Effort |
|---|---|---|---|---|
| 1 | bug | Only the main loop searches the alternative attack; the other four never do | may move | M |
| 2 | bug | The "we died" test ignores "can't lose" and a draw from an empty library | rare | S |
| 3 | refactor | The four later loops are copies of one scorer | same | M |
| 4 | refactor | Ten hand-written "skip this plan" endings, and three that differ | same | S |
| 5 | bug, latent | Recorded plan values can land on the wrong plan | none by default | S |
| 6 | refactor | The two cross-search caches repeat their check and store code | same | S-M |
| 7 | refactor | Diagnostics and test code inside the search | same | S |
| 8 | bug, latent | Revelation waves stop at 60 without saying so | none seen | S |
| 9 | refactor | Three copies of the node's early-exit bookkeeping | same | S |

---

### TurnSolver_cpp_11x-1. The searched attack / hold choice exists only in the main loop
- **What it is.** When it is unclear whether a mana creature should attack, or whether Incandescent Soulstoke should stay home, the main loop
  plays both combats and keeps the better one (151338-151552).
- **Evidence (READ).** The other loops call `SimulateCombat(s)` once and move on: breakpoint waves 151862, group waves 152044, Revelation waves 152154.
- **COUNTED.** `DorkAtkContestedKind` is called once in this file, at 151338. So the node children do not search it either.
- **The comment says otherwise.** 1027-1037 says every host other than `FSLineWin`'s own branch carries the Soulstoke hold as a twin plan, and names the breakpoint and
  group waves. COUNTED: `AppendEotHoldTwins` is called only at 158418 and 159493, both outside `FSLineWin`. The mana-creature kinds have no twin at all.
- **Effect (INFERRED).** "Take a lower-ranked continuation, then hold the creature back" is never scored by this search at any budget. That breaks the rule that a
  line must be findable at a large budget. The normal attack is still scored, so no illegal line results.
- **Who.** `MTG_DORK_ATK_SEARCH` and `MTG_DORK_ATK_HOLD_DIR` are default ON (`EngineFlags.h:2447, 2470`). It needs a contested creature and a plan with a breakpoint or wave.
  I did not measure how often that happens.
- **Change.** Move 151338-151552 into one function, "score combat and tail, both variants", and call it from all five loops. It returns the tail, the pin to record
  (`atk_dork_release`) and whether the plan won this turn. This falls out of finding 3.
- **First step.** Count contested states in the four loops, then write a unit test with a wave continuation that wins only by holding.
- **Play.** May move on decks with mana creatures and draw spells; needs an A/B. **Risk.** Medium: more combats per wave plan. **Effort.** M.

### TurnSolver_cpp_11x-2. `life <= 0` is used as "we lost" in eleven places
- **Evidence (READ, COUNTED).** 146982, 147271, 147622, 147733, 147910, 148087, 151168, 151326, 151861, 152043, 152153 all drop a plan on `ActivePlayer().life <= 0`.
- The engine's own test is `SelfHasLost` (`src/core/DamageEvents.h:1645`). It differs in two ways:

| Case | `SelfHasLost` | These eleven | Result |
|---|---|---|---|
| The opponent controls Abyssal Persecutor, so we cannot lose | not lost | plan dropped | a legal line cannot be found |
| We drew from an empty library while casting | lost | plan kept | combat may still "win", and 151375 tests only `OpponentHasLost` |

- **Who.** COUNTED: only Abyssal Persecutor has the "can't lose" parameter, and only the Donate deck plays it. Giving it away is what makes the first row possible.
- **Second row (INFERRED).** The next-turn paths do test `SelfHasLost` (146836, 148761). A kill in the same turn is scored before they run. I did not trace whether every draw
  path sets `player_lost_on_draw` in time.
- **Change.** Use `SelfHasLost(s)` at all eleven sites. **Size.** 11 lines.
- **Play.** Rare. **Risk.** Low. **Effort.** S, with one unit test per row.
- Lines 147271 to 148087 are in the earlier reviewer's stretch; they are listed so the fix is complete.

### TurnSolver_cpp_11x-3. Four copies of "apply, dedup, fight, search the tail, adopt"
- **Evidence (READ).**

| Copy | Lines |
|---|---|
| breakpoint waves | 151753-151940 |
| `score_tranche_plan` | 152017-152079 |
| `score_rev_plan` | 152141-152179 |
| node children | 151054-151249 (read by the earlier reviewer) |

- `score_tranche_plan` and `score_rev_plan` are the same function, about 40 code lines each. They differ in two points:
  - The first dedups with `LandTwinDup` and closes the twin set (152042, 152062). The second uses a plain `insert` (152152), so land-order twins are searched again.
  - The first carries the counters for node statistics (152026-152030).
- The breakpoint-wave copy also has the prefix cache and trace output. It does not have the "drop a refuted `freshmode_choice == 1` plan" rule that the main loop
  and both lambdas have (151565, 152066, 152166). I did not check whether that rule can matter there.
- "Record this turn's win and return" is written out six times: 151403-151417, 151497-151509, 151893-151897, 152088-152092, 152114-152118, and as the lambda
  `won_line` at 152180. "Adopt this tail" is written four times: 151641-151653, 151921-151930, 152067-152076, 152167-152176.
- **Change, in order.**
  1. Lift `won_line` and one `adopt(plan, bp, tail, release)` to the top of the function and use them everywhere.
  2. Merge the two tranche lambdas, keeping the dedup difference as an option.
  3. Bring in the breakpoint-wave body, with the applied state passed in, so its prefix cache stays outside.
  4. Then fix finding 1 in one place.
- **Size.** About -150 lines. **Play.** Steps 1-3 same. Using `LandTwinDup` for Revelation waves is a separate change that moves units.
- **Risk.** Low to medium (hot code). **Effort.** M. This continues finding 11-4, which covers the second main.

### TurnSolver_cpp_11x-4. Every fold writes its own "skip this plan" ending
- **Evidence (COUNTED by reading).** Ten places in the main loop do the same steps: push `max_turns + 1` to `node_vals`, give the beam slot back (`--_beam_i`),
  usually print a decline trace, `continue`. Lines: 150553, 150599, 150645, 150688, 150702, 150710, 150721, 150811, 151315, 151432.
- **Three skips differ:**

| Skip | Pushes a value | Gives the beam slot back |
|---|---|---|
| wave-0 collapse, 150577-150584 | no | no |
| deferred put-back tranche, 150372-150376 | no | not needed |
| we died, 151326 (and `freshmode`, 151566) | yes | no |

- The put-bounce, ETB and ETB-counter folds also each repeat a 10-line reset of the breakpoint counters before skipping: 150625-150634, 150670-150681, 150790-150804.
  Only the third resets `g_bp_demoted_last`. I found no harm in that, but a new counter must be added three times.
- **Change.** `auto decline = [&](const char* why) {...}` and `ReplayFoldedApply(plan, index, trace)`. Decide the three exceptions explicitly.
- **Size.** About -50 lines. **Play.** Same if the exceptions are kept. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_11x-5. The recorded plan values assume one push per plan, in list order
- **Evidence (READ).** With value recording on, the loop appends each plan's win turn to `node_vals`. The beam later reads it by position (149927-149934).
- Two paths break that:
  - The wave-0 collapse skips without a push (150584), so every later value moves up one place.
  - The put-back wave walks plans in another order (150371) but still appends, so the values follow the walk and not the list.
- A third case needs checking: the iteration hint rotates one plan to the front (150015-150031). The recorded list is then in rotated order, while the reader sorts its own unrotated list.
- **Today: latent.** Recording runs only for a non-static beam (156352). `MTG_BP_W0_FSW`, `MTG_BP_W0_CHAIN_COLLAPSE` and `MTG_ROOT_PUTBACK_WAVE` are default OFF.
- **Effect if armed.** Wrong ordering of the beam, so a worse cut. No wrong result is reported as a win.
- **Change.** `node_vals.assign(pre_n, max_turns + 1)` once, then write `node_vals[idh_static_idx(pre_i)]`. That also removes the push from all ten endings in finding 4.
  Check the one early store at 151700 and the "not empty" test at 151708, which rely on a partial list.
- **Size.** About 15 lines. **Play.** Same at default settings. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_11x-6. The game-line cache and the in-window cache repeat each other at the end of the node
- **Evidence (READ).** 152361-152474 and 152476-152565 each do: decide "complete", compare a hit with the fresh answer, print a disagreement, then store or widen a "no win" bound.
  - `complete` is the same five-term test at 152363 and 152478. The memo store at 152578 uses it again without `best.truncated`.
  - "Insert a no-win entry, or raise its bound" is written three times: 152444-152450, 152456-152471, 152533-152562. The byte accounting is written with it.
- Findings 11-10 and its check already cover `MTG_P18_LEAFFREE`. Removing it takes the middle copy (152452-152471) and the check at 152375-152384.
- **Change.** One `const bool complete`, one `StoreOrWidenNoWin(map, key, bound, bytes)` and two cold functions for the disagreement printouts.
- State in a comment why 152578 may ignore `best.truncated`, or use the same flag. I did not decide which is right.
- **Size.** About -60 lines, 70 moved. **Play.** Same if 152578 keeps its test. **Risk.** Low. **Effort.** S-M.

### TurnSolver_cpp_11x-7. More diagnostics and test code in the middle of the search
New sites of the pattern in finding 11-8. All print-only or test-only (READ).

| Lines | What |
|---|---|
| 150379-150424 | `MTG_IDPROJ_TRACE` plan dump, 45 lines at the top of the loop |
| 151383-151402 | `[res-win]` dump |
| 151449-151456, 151487, 151570-151637 | `MTG_FSW_TRACE`, `_PATH`, `_BOARD`, `_LINE` |
| 151803-151834 | `MTG_DEV_SEQ_DUMP` |
| 151867-151889, 151912-151920 | the wave form of `MTG_FSW_TRACE` |
| 152250-152345 | `tie` and `nil` probes |
| 152928-153005 | `OrderOracleProbe` |
| 153054-153191 | two `...ForTest` functions with the same 17-line save / restore struct |

- **`MTG_FORCE_T1_LAND`** (150494-150496) can drop plans, so it is not print-only. COUNTED: only `docs/design/analysis-Eldrazi Displacer Flicker.md` names it. Delete it if that dig is closed.
- **`MTG_ORDER_ORACLE`** replays each root pass three times to compare plan orders. COUNTED: only design documents name it, no script or test. It is a removal candidate together with
  `g_oo_mode`, whose tests run through the main loop. Read the documents for an open question first; I did not.
- **Change.** Move the dumps to cold functions; share one `DevSeqGlobalsRestore` between the two test functions.
- **Size.** About 300 lines moved, 80-120 deleted if the oracle goes. **Play.** Same. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_11x-8. The Revelation waves have a silent limit of 60
- **Evidence (READ).** `for (int k = 1; ... k < 60; ++k)` at 148705, 152190 and 163328. The comment at 152126 says "an unlimited budget drains every wave".
- If wave 60 is ever reached with packages left, the loop ends as if finished. `g_fs_trunc_events` is not raised, so the node may be cached as fully searched.
- **Reach.** I saw no deck that gets there; the number of waves depends on the library's package count, which I did not compute.
- **Change.** Drop the constant, since `more` and `pend` already end the loops. Or keep it as a guard that raises the truncation counter.
- **Play.** None expected. **Risk.** Low. **Effort.** S.

### TurnSolver_cpp_11x-9. Leaving the node early repeats the same store, hint and record steps
- **Evidence (READ).** 151679-151686, 151698-151701 and 151707-151711 each store the win, record the ordering hint with the same 200-character call, and save `node_vals`.
- The first two save values only for `g_oo_mode == 1`; the third saves them always. That is deliberate (the list is partial), but only a careful reader sees it.
- **Change.** `auto finish = [&](bool partial) {...}`. **Size.** -10 lines. **Play.** Same. **Risk.** Low. **Effort.** S.

---

## New sites for known findings
- **11-9 (boundary pins copied by hand).** Confirmed at 148157-148172, 148204-148219, 148227-148242, 148263-148278 and 148285-148301. With one `BoundaryPins` struct the reset
  block at 148263 becomes one line.
- **`MTG_ID_HINT_STATIC_TIE`** (already listed for deletion at 150321). Its helpers also serve `MTG_ID_HINT_ROOT=2` (150323-150330, 150426-150435, 151407, 151501, 151670, 151693).
  Decide on both together: with both gone, about 40 more lines go. The default is `MTG_ID_HINT_ROOT=3`.

## Healthy
- The put-bounce, ETB-counter and tail-skip folds each check that the apply was clean before they reuse it, and have a verify mode.
- The scratch board is reused between plans, and the lazy candidate list is not expanded unless a fold needs positions.
- Every budget stop I read in these loops raises `g_fs_trunc_events`; finding 8 is the exception.
- The start-gate and overrun constants (152643-152874) carry their measurements. I read their code only, not the notes.

## Coverage
The stretches the earlier reviewer did not read closely come to about 9,000 lines. The first half is about 4,500: 148130-148280, 149990-150895, 151270-152623, 152643-153191 and
`FullSearchLine` from 153262 to about 154800.
- **Read:** 148130-148302; 149990-150410 with comments; 150411-150897, 151270-152623 and 152643-153191 with most comments stripped. That is about 3,000 lines.
- **Not reached:** `FullSearchLine` 153262 to about 154800, roughly 1,540 lines. No finding here covers it, and it still needs a reviewer. I stopped at the context limit.
- **Left to the colleague:** about 154800 to 159912.
- **Only spot-checked:** 151054-151249 (greps), 148660-148724, `docs/design` (file names and a few lines).
