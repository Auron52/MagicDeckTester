# TurnSolver.cpp, part 11, second pass, second half (about 154800 - 159912)

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named.
READ = I read the code. COUNTED = I counted it with grep or a script. INFERRED = reasoned, not proved.
Nothing was compiled or run, so every "play identical" below is a prediction to confirm with smoke.
Items already in the merged pages are left out, or listed only as new places of a known pattern.

| Id | Theme | Value | One line | Lines | Play |
|---|---|---|---|---|---|
| 1 | bug | high | Myriad Landscape plan is returned without being scored | ~15 | may move (Extra Turns) |
| 2 | bug | high | Six sparse-ladder decks can take a search bound from another game | ~5 | may move (6 decks) |
| 3 | inefficiency | high | The reshuffle search (`MTG_NC_SEARCH`) has no cut-off at all | ~40 touched | same pick expected |
| 4 | dead-code | medium | Sampled gate modes 1, 2 and 5 ship on no deck | ~500 here, more in the sampler | identical |
| 5 | dead-code | medium | No-leaf escalation with a value pass, and "reserve" mode | ~100 | identical |
| 6 | dead-code | medium | Escalation confidence gate and its dump | ~125 plus files | identical |
| 7 | inefficiency | medium | The value-row labeller works on after its position is lost | ~10 touched | identical |
| 8 | bug | low | The labeller and the reshuffle search test loss as `life <= 0` | 4 | labels may move |
| 9 | refactor | medium | The labeller scores a candidate in four copied loops | ~100 | identical |
| 10 | tests-tooling | medium | Fit crossover: an A/B has been owed since September | 0 or ~50 | user or A/B decides |
| 11 | bug | low | Achieved-depth statistic is wrong for fit decks | 1 | identical |
| 12 | bug | medium | Turn crossings with no upkeep choice, new places | 3 sites | may move |
| 13 | refactor | low | A condition that is always true, with a false comment | ~5 | identical |
| 14 | style | medium | Two unlimited-budget-only gates give no structural reason | 2 sites | see text |
| 15 | dead-code | low | Finished diagnostics inside hot functions | ~200 delete, ~400 move | identical |
| 16 | refactor | low | How to split `SolveWithLookahead` and `FullSearchLine` | moves | identical |
| 17 | docs | low | Outdated comments and new sites of known patterns | few | identical |

---

## TurnSolver_cpp_11y-1. A Myriad Landscape plan is returned without being scored (bug, high)

**READ.** `prefer_myriad_now` is set at 159362 from the provider hook `ExtraTurnPreferMyriadNow`. At 159379-159395 the engine returns the FIRST candidate that sacrifices a Myriad Landscape. It calls `report(max_turns + 1, depth - 1)`, so it even reports "no win found".

- It runs with search depth left, at every budget, and at the enforcing root as well.
- It runs before the loop that looks for a win this turn (159398).
- When several plans use Myriad, the first in list order wins. The idle pass and all other plans are never compared.

This is the shape the no-greedy rule forbids: the host takes one of several options without branching. A provider may prune, but here the provider only says yes or no and the engine picks.

The hook (`src/ai/DecisionProviders.cpp:9806-9822`) is on by default (`MTG_ET_T3_MYRIAD_PREFER`). It needs turn 3, no pending extra turn, Emrakul in hand and no draw engine. COUNTED: no document, test or script names the hook or the flag. The comment above the block says "the whole-turn trial verifies any later chain". The block runs no trial.

`FSLineWin` does not have this pick, so the main search still sees every line. The pick acts in the fallback root and in nested playouts.

**Change.** Turn it into a restriction or an order: keep every Myriad plan plus the idle pass, then score them as usual. As a minimum, move the block below the win-this-turn loop. Compare by card id, not by `card_name.str()`.

**Risk.** Play can move on Extra Turns only. It needs the held-out A/B on that deck and the depth 8 unlimited check on slower games. Effort S plus the A/B.

## TurnSolver_cpp_11y-2. Six decks can take pass 1's bound from another game (bug, high)

**READ.** The ladder can bound pass 1 by the win turn the previous decision committed to. That value lives in per-thread variables and is matched on `game_seed` (155322-155326). The code's own comments say the seed does not name a game:

- 155308-155311: every mulligan bottom trial shares the seed with the real game. A trial's late commit raised Beasts 23050104's pass 1 from 889 to 1,545 units, and that admitted a pass 3 of 50.9k units.
- 155320-155321: "a batch's d3 and d5 jobs share it, and so do mulligan trial games. ... The sparse-ladder decks (s_pab) still match on the seed."

Decks that opt in through `LadderAspiration()` also check the game generation (`ab_game`) and the turn (`abt_on`). The sparse-ladder decks check neither. COUNTED: six decks ship `ladder: "sparse"`: Beasts, Maze's End, Merfolk Turns, Storage Lands, Treefolk and Walls.

**Why it matters.** A failed bound is searched again, so no win is lost. But the bound changes what a pass costs, and that cost decides which later passes start. Which jobs ran earlier on the same worker depends on scheduling. So play on these decks could depend on the thread schedule (INFERRED; the mechanism is READ, a differing game was not shown).

**Change.** Apply `s_pab_gen == t_game_gen` and the turn rule to everyone. Then `_pabt`, `ab_game` and `abt_on` go away.

**Risk.** Play may move on the six decks and nowhere else. Effort S plus their A/B. A cheap first check is one of these decks at one thread and at many threads, with d3 and d5 jobs of the same seeds in one batch.

## TurnSolver_cpp_11y-3. The reshuffle search has no cut-off (inefficiency, high)

**READ.** `ReshuffleAvgChoosePlan` (158499-158583) scores every root plan against K reshuffled libraries. The loop is sample outside, plan inside. Every one of the plans x K playouts runs with the full cutoff (`max_turns + 1`), no table and no budget.

`docs/design/nc-search-intractable-decks-2026-12-27.md` reports single games of 1 to 7 hours in this mode. The directions it lists are a budget, a setting and a memo. The cut-off below is not among them.

**Change.** The K libraries are fixed and shared by all plans, so a bound is easy:

1. Put the plan loop outside and the sample loop inside.
2. Keep each plan's running total. The best it can still reach is that total plus the current turn for each remaining sample, less the tempo bonus.
3. Drop the plan once that cannot beat the best total.
4. Pass the turn that would lose as the playout's cutoff.
5. Stop altogether when a plan wins this turn in every sample.

The tie rule is strict "less than", so the lowest index still wins if plans are visited in the same order.

**Risk.** Low to medium. The pick should be the same, but the cut-off inside the nested solve must be exclusive in the right direction, and the debug tie counts will change. Shipped play does not use this mode. Check by comparing the chosen plan index on a fixed set of games. Effort S to M.

## TurnSolver_cpp_11y-4. Sampled gate modes 1, 2 and 5 ship on no deck (dead code, medium)

**COUNTED** in `decks/*/*.json` at HEAD: `sampled_gate: 3` on three decks (Boars, Morph, Spirits) and `ladder: "sparse"` (mode 4) on six. No deck has 1, 2 or 5. No script sets them. `test/unit/test_sampled_gate.cpp` only parses 1 and 2.

Modes 3 and 4 set `p18_ll_done` before the loop at about 154585. So that loop, to 155055, and its tail to 155084 serve the unused modes only. The block holds:

- three near copies of "run an exact pass and settle it": 154587-154622, 154640-154668, 154672-154720
- two cost estimators: cluster sampling 154886-154998 and the reservoir 154999-155041
- two copies of the sample rollout: 154872-154885 and 154919-154939

About 500 lines go here. Related parts go with it: the arms on `p18_K > 0` in the plain ladder (155088, 155129, 155198, 155236, 155372, 155401, 155421-155426, 155490, 155573) and most of `p18::Sampler` (142253-142720).

**Evidence.** Mode 2 saved 1-2 % of work, and Boars moved from it to mode 3 (`sampled-gate-ladder.md:926`). For mode 5 the record says its gate never acts after turn 1. The guarded priced skip `_pgk` (155193-155233, 155496-155502) is recorded as rejected in `sparse-heuristic-ladder.md`.

**Tell the user first.** `sparse-heuristic-ladder.md:157` calls mode 5 the user's design. Modes 1, 2 and `_pgk` are the agents' own. Keep modes 3 and 4, the walk and the aspiration bounds.

**Risk.** Low; play identical. Effort M. Read 153262-154494 first: nobody has reviewed it closely, and it may read the same variables.

## TurnSolver_cpp_11y-5. Two escalation shapes no deck uses (dead code, medium)

**COUNTED.** No `decks/**/*.value.json` has a `commit` key.

- **No-leaf ladder with a value pass** (`nl_esc`, arm "escnlv"): 156483-156498, 156588-156639, 156648-156654, the `g_reserve_value_pass` arms (141972, 154598, 154653, 154709, 154726, 154740, 154768, 155133, 155141) and its counters (2161, 3418-3426). It needs `commit: "model"` with `leaf: "none"`. `per-deck-search-shape.md:164` records it as never a win in units.
- **Single pass "reserve"** (`MTG_ESC_SINGLE_RESERVE`, mode 1): 141985, 155166-155174, 156499-156504. `scripts/shape_probe.py:35` uses mode 2 only.

About 100 lines. `scripts/shape_menu.py:57` and the batch keys still name the first arm, so they change in the same commit.

**Tell the user first** for the first one: it was the user's own design (2026-09-09). Risk low, play identical, effort S to M.

## TurnSolver_cpp_11y-6. The escalation confidence gate (dead code, medium)

**READ.** 155867-155896 is a dump, and 155898-155960 a gate with its own hand-written JSON parser. The uses are at 157001-157023, 157800 and 157857-157865, plus `EscalationFeaturizer` at 71669. It only runs under `MTG_ESCALATION_GATE`, `MTG_ESCALATION_GATE_T` or `MTG_ESCALATION_DUMP`. The one plan that used it, `docs/design/hinata-gate-generation.md`, is headed SUPERSEDED (2026-09-03).

**Change.** Delete about 125 lines, with `scripts/esc_train_gate.py`, `scripts/attic/esc_collect.sh` and `decks/Hinata/Hinata.escgate.json`. Check `scripts/esc_analyze.py` for another use before deleting it. Risk low, play identical, effort S.

## TurnSolver_cpp_11y-7. The labeller works on after its position is lost (inefficiency, medium)

**READ.** `EnumerateEarliestWins` stops its loops only on `gamework::Poll()` (158034, 158087, 158115, 158150, 158224, 158294). That covers the whole-game cap. It does not cover the label's own unit ceiling (armed at 157970) or a truncation event. Once either happens the report is `truncated`, and `src/ai/AIEngine.cpp` (about 1307-1315) drops the whole position. Yet every remaining horizon still applies a plan and fights combat for every open candidate before `FSLineTail` returns at its entry check.

The comment at 158025-158033 measured this same waste for the game cap: about 100 seconds on one Alchemist game.

**Change.** Under `earliest_only`, leave the loops when `budget.Overrun()` is true or `g_fs_trunc_events` has moved from its entry value. Put the test in one small lambda used by all six loops.

**Risk.** Low. The kept labels are the same, since only dropped positions stop early. The drop counters must still be set; compare them before and after. Effort S. How often the ceiling trips was not measured.

## TurnSolver_cpp_11y-8. Loss is tested as `life <= 0` (bug, low; new places of 11x-2)

**READ.** 158042, 158235, 158311 and 158517. `SelfHasLost` (`src/core/DamageEvents.h:1645`) also covers drawing from an empty library and "you can't lose" effects. With the present test, a plan that decks us and then kills in combat is recorded as a win this turn. A label or a reshuffle score is then wrong.

**Change.** Call `SelfHasLost` at all four. Labels and research scores may move slightly; shipped play does not. Effort S; do it with 11x-2.

## TurnSolver_cpp_11y-9. Four copies of "score this candidate" in the labeller (refactor, medium)

**READ.** The probe loop (158103-158148), the main pass (158150-158197), the playout (158224-158262) and the version without a ladder (158301-158357) each repeat: load the state, apply the plan, test for a loss, fight, test for a win, look for a duplicate, search the tail.

**Change.**

1. One lambda, `score(i, depth, table, line_cache)`. It also removes the six cold-cache ternaries (158123-158124, 158161-158162, 158305-158306).
2. Delete `MTG_LABEL_LADDER=0` and its branch (158339-158355). The code documents that branch as unsound, with status FIXED. Only `test/label_ladder_ab.sh` and `test/label_throughput.sh` set it. Keep the rollout label branch (158322-158338); `MTG_EVAL_ROWS_ROLLOUT` uses it.

About 100 lines. Labels identical at defaults; compare one dumped rows file. Effort M. Doing 7 and 8 first, or together, makes them one-line edits.

## TurnSolver_cpp_11y-10. The fit crossover is still waiting for its A/B (tests-tooling, medium)

**READ.** `MTG_ESC_FIT_CROSSOVER` (156012-156030, 156697-156715, 156782-156794) is "default OFF pending the A/B". `shape-adoption-decisions.md:369-376` has carried that since September. COUNTED: 32 decks ship `ladder: "single"`, the shape it would act on. It is owed work, not dead code.

**Change.** Run the A/B, then adopt it or delete about 50 lines. Before running it, fix one thing. Its early returns skip `cd_finish`, the deferred second pass over dropped plans (INFERRED to be an omission; the gate's return at 157021 does the same).

`MulliganProfile::FallbackTakeAt` (`src/ai/MulliganProfile.h:373`) has no callers and can go now.

The "ladder" value of `fit_gate` (156840-156891) is different: `fit-climb-fleet-screen.md:158-160` leaves it to the user. Do not delete it.

## TurnSolver_cpp_11y-11. Achieved-depth statistic is wrong for fit decks (bug, low)

**READ.** 156896-156905 records both the probe depth and the redo depth as `committed`. The fit pass runs at `fit_pass_depth`, which can differ. So the `[hybrid-stats]` histogram of achieved depth is wrong on the decks that use the fit shape. Record `fit_pass_depth` in `redo_hdepth`. One line, no play change, effort S. Older conclusions drawn from that histogram on fit decks should be treated with care.

## TurnSolver_cpp_11y-12. Turn crossings without an upkeep choice (bug, medium; new places)

**READ.** These call the bare `SimulateEndAndStartNextTurn`, so an upkeep choice is not searched there: the labeller's playout (158242), the rollout label (158331) and the reshuffle search (158554).

The comment at 158975-158981 records a wider gap: in `score_gw`, echo, Defense of the Heart and face-up choices are not fanned. It says this is "owed" and "the USER's call". I found only the Maze's End fix in the documents. **Check that this question has actually been put to the user.** A code comment does not count as telling them.

**Change.** Use the known shared crossing helper for these too. The labeller sites move labels, not shipped play; `score_gw` moves play. Effort M, as part of the known item on crossing nodes.

## TurnSolver_cpp_11y-13. A condition that is always true (refactor, low)

**READ.** `BoundaryChooseByRollout` returns at 158918 unless `fan.Copies()`. The cut-off condition at 158930-158932 then tests `fan.Copies()` again. The flags are set only in the constructor, so the test is always true. The comment "The echo-only fan keeps its historical cutoff" describes something that cannot happen.

**Change.** `cut = best_wt <= max_turns ? std::min(cutoff, best_wt - 1) : cutoff`, and drop the comment. Play identical, effort S.

## TurnSolver_cpp_11y-14. Two gates that only run at unlimited budget (style, medium)

The ruling of 2026-10-14 asks each such gate for a budgeted version or a stated structural reason. Both of these are for Extra Turns, on by default, and state none:

| Flag | Lines |
|---|---|
| `MTG_ET_D0_BOUND` | 156517-156519 |
| `MTG_ET_ROLLOUT_CHAIN_PROOF` | 159274-159278 |

COUNTED: no document, test or script names either. The suite's normal rows never run them; only the few unlimited backstop rows can.

**Change.** Run them at every budget and test that as a play change on Extra Turns, or write the structural reason in the comment. Effort S plus an A/B. `MTG_ET_ROLLOUT_PRELAND` (156527) is also undocumented.

## TurnSolver_cpp_11y-15. Finished diagnostics (dead code, low)

| What | Lines | Advice |
|---|---|---|
| `MTG_VAMP_CAND_CENSUS` | 158815-158870 | Delete. `vampires-search-cost.md:40` holds the answer |
| `MTG_ESC_MEASURE` | 1557, 3598, 157716, 157739-157754 | Delete. Answered in `escalation-interior-reuse.md` |
| `MTG_CONDEMN_HONEST_PROBE` | 156507-156513 | Delete. `cast-order-ideal-with-ranges.md` records the answer: it recovered the five cells and gave back all the savings |
| `r_lv0` with `(void)` | 157558, 157582 | Delete, unused variable |
| `MTG_IDPROJ_TRACE` | 155354-155371 | Delete or move |
| `HybridStats` | 155712-155865 | Move to a diagnostics file; it is 154 lines, mostly printing |
| `MTG_FD_TRACE` replay | 155590-155693 | Move into its own function |
| `MTG_CAND_CENSUS` | 158687-158728 | Keep, documents still use it; move out |
| Reshuffle trace dump | 158466-158497 | Move out |

The `MTG_FD_TRACE` replay crosses turns without applying the line's own upkeep choices. Its predicted trace can differ from what the search found (INFERRED). Someone debugging with it could be misled, so fix or note that when moving it.

About 200 lines go and 400 move. Play identical, effort S each.

## TurnSolver_cpp_11y-16. Splitting the two long functions (refactor, low)

Each cut follows a boundary already in the code.

- **`SolveWithLookahead`:** the extra-turn chain trial (159269-159333), candidate preparation (159345-159494), and the combat-pin sharing plan (159565-159695) as `BuildCombatPinShare`, which returns the group map.
- **`FullSearchLine`:** parsing of the deck-key options into one struct (155284-155316), the aspiration bound (155317-155333), and one ladder pass.

Do this after 2, 4, 5 and 15, which remove much of the text to be moved. Play identical, effort M. The clone-safety scripts and the crossing-seam checks may name these functions, so check them first.

## TurnSolver_cpp_11y-17. Comments, and new places of known patterns (docs, low)

**Outdated comments**

- 159565-159571 says the variants change "only those two fields". Three choices are shared now; the combat land target joined later.
- 159376-159378, the Myriad comment (finding 1).
- 158930, the echo comment (finding 13).

**New places of known patterns**

| Pattern | Lines |
|---|---|
| Flag read from the environment on every call | 156527, 156817, 156835, 156880, 158567, 158590, 159291; `DecisionProviders.cpp:9806-9822` |
| Options found by searching the deck-key string | 155284-155316 (cached per key); `oraclek` at 155099 is searched on every pass |
| Card compared by name | 159392 |
| Long lists of unnamed arguments | 158990, 159101 |
| One more copy of the boundary-choice fields | 158881-158912, 158946-158963 |

---

## Healthy

- The combat-pin sharing proof is sound: full equality decides, the hash only sorts, and a counter checks which choices were read.
- `MTG_ESC_XO_SKIP` and `MTG_ESC_SKIP_PREDICT` state why they are safe and what they saved.
- The escalation budget policy is pinned by a unit test.
- A failed aspiration bound is always searched again from the ladder's own cut, so it cannot hide a win.
- The pass ceiling and the nested bail only re-price work, as the budget rule asks.
- The kill-only boundary check has recorded verification.
- The reshuffle search compares all plans on the same libraries, which is the right design.
- Apart from finding 1, these functions keep the idle pass on offer.

## Coverage

**Read with comments:** 154800-155695, 155697-156037, 156268-157140, 157200-157339, 157555-157876, 157879-158396, 158398-158685, 158687-159111, 159113-159939.

**Skimmed:** 154494-154800, 142330-142470, `SearchBudget.h`.

**Not read in this pass:** 157140-157200 and 157340-157555 (the first reviewer read them), and most of 156037-156268.

**Still unreviewed by anyone in this pass:** 153262 to about 154494, the start of `FullSearchLine`. The other half's reviewer did not reach it either. It should be read before finding 4 is carried out.

`docs/design` was searched by name and read in short extracts only. A verdict written under another name could have been missed.
