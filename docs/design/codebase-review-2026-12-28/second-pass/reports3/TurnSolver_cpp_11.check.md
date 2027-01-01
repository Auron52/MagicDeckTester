# Check of TurnSolver_cpp_11x.md and TurnSolver_cpp_11y.md

All 26 findings were checked against the snapshot. Lines are `src/ai/TurnSolver.cpp` unless a file is named. Nothing was built or run.
The snapshot has no `decks/` directory, so I counted deck settings in the `shrines-rb` worktree at `1e75a6fb7`.

**What changes most**
- **x-5 is live, not latent.** The plan-value lists can be rotated in shipped play on Anti-Lifegain and Keep Mana.
- **x-8 is refuted.** Wave 60 can only be reached after about 4.6e18 packages.
- **y-8, and the second row of x-2, are mostly refuted.** `OpponentHasLost` already returns false after a failed draw.
- **y-2 repeats item 1 of the first review**, and it affects five decks, not six.
- **y-15 must not delete `MTG_IDPROJ_TRACE`.** Another recommendation in this review relies on it.

| Id | Verdict | One line |
|---|---|---|
| x-1 | corrected | Gap is real; the comment does not contradict the code |
| x-2 | corrected | Only the Abyssal Persecutor row is a bug |
| x-3 | confirmed | One open question answered |
| x-4 | confirmed | |
| x-5 | corrected | Live on two decks |
| x-6 | confirmed | The `best.truncated` question is answered |
| x-7 | corrected | Most documents naming `MTG_ORDER_ORACLE` mean another tool |
| x-8 | refuted | |
| x-9 | confirmed | |
| y-1 | confirmed | |
| y-2 | corrected | Five decks; already in the first review |
| y-3 | corrected | Sound idea; research mode only, so medium |
| y-4 | corrected | Dead as stated; the `Sampler` range is too wide |
| y-5 | confirmed | |
| y-6 | confirmed | |
| y-7 | confirmed | |
| y-8 | corrected | The stated case cannot happen |
| y-9 | corrected | Two of the four loops do less than stated |
| y-10 | corrected | At most 12 of the 32 decks can be affected |
| y-11 | confirmed | The one-line fix needs a fallback |
| y-12 | corrected | Two of the three sites are playouts |
| y-13 | confirmed | |
| y-14 | confirmed | |
| y-15 | corrected | Keep `MTG_IDPROJ_TRACE` |
| y-16 | confirmed | |
| y-17 | confirmed | |

---

# Report 11x

## x-1. Corrected
- **True (READ).** `DorkAtkContestedKind` has one caller in this file, 151338. The node children (151169), breakpoint waves (151862), group waves (152044) and Revelation waves
  (152154) each run one natural combat. A hold behind a wave continuation is never scored at any budget.
- **Wrong: "the comment says otherwise".** 1031-1032 lists `SolveWithLookahead`'s passes, *its* breakpoint / group waves and its escalation.
  `DecisionProviders.cpp`, above `EotHoldTwinGate`, says "its breakpoint / group waves" outright. The comments do not cover `FSLineWin`'s own waves, so this gap is undocumented.
- **Which kinds are live.** Kinds 1, 2 and 4 are on by default. Kind 3 (`MTG_DORK_ATK_PROVIDER_HOLD`) is default OFF. Kinds 1 and 2 also need the collapsed main.
- Counting contested states in the four loops first is the right order of work.

## x-2. Corrected
- **Row 1 stands.** With an opponent-controlled Abyssal Persecutor, `SelfHasLost` is false at 0 life or less, but the eleven sites drop the plan. Only the Donate deck holds the card.
- **Row 2 is refuted.** `OpponentHasLost` (`src/core/GameState.h:2772`) returns false at line 2787 when `player_lost_on_draw` is set, for every deck.
  So combat cannot score a win after a failed draw. `FSLineTail` then returns no win on `SelfHasLost`.
- The eleven-site change is still good: it fixes row 1 and skips a useless combat in row 2. It needs one unit test for play, not two.

## x-3. Confirmed
- The two lambdas were read side by side; the differences are as stated. `score_rev_plan` also lacks the `bp_twins.Close` call that goes with `LandTwinDup`.
- **More copies.** The node children hold a seventh "record this turn's win" (151170-151183) and a fifth "adopt this tail" (151207-151222).
- **Open question answered.** The breakpoint-wave copy does not need the `freshmode_choice == 1` rule. `best.win_turn` starts at `max_turns + 1` (150229) and adoption
  is a strict `<`, so a tail beyond `max_turns` can never be adopted there. The rule is redundant in both lambdas too.

## x-4. Confirmed
- COUNTED: `--_beam_i` appears at the ten listed sites, plus 151248 for the node children, which has its own condition.
- `MTG_FORCE_T1_LAND` (150496) is one more `continue` that pushes no value.

## x-5. Corrected: the rotation case is live
The report calls this latent. Its two default-off paths are latent. Its "third case" is not:

1. Recording runs for a deck with `beam_width` > 0 at its play depth (156350-156352). COUNTED: four decks ship `beam_width: 3`, `beam_leafdepth: 2`:
   Anti-Lifegain, Creature Giving, Dragonstorm and Keep Mana.
2. The hint map covers the probe and the escalation (`IdHintScope`, 156141), and `MTG_ID_ORDER_HINT` is default ON.
3. In the probe the beam width is still 0, so `beam_here` is false and `idh_on` (149998) can be true. A node at depth 2 or more may then rotate one plan to the front.
4. The loop appends `node_vals` in rotated order. Nothing maps them back.
5. In the escalation `beam_here` is true, so `idh_on` is false and the list is not rotated. The reader (149920-149942) applies the values by position to that unrotated list.

- **Who.** The learned-leaf decks, Anti-Lifegain and Keep Mana. Creature Giving and Dragonstorm use leaf "none": every value stored for a no-win node is the same, so a rotation changes nothing.
- **Size.** Only depth-2 nodes whose hint moved a plan. The engine's comment puts the static best plan first at about 97 % of nodes, so expect about 3 % of them. Not measured.
- **Effect.** The beam ranks some plans by a neighbour's value. It spends a finite budget in a worse order; it reports no false win.
- **Fix.** The proposed `node_vals[idh_static_idx(pre_i)]` is right. **Play may move on those two decks**, so it needs their A/B. It is not "same at default settings".

## x-6. Confirmed
- **Open question answered.** 152578 may ignore `best.truncated`. It is in the no-win branch, and every place that sets the flag also adopts a strictly earlier win. With no win adopted the
  flag is false. One shared `complete` is safe there.
- **Limit on the helper.** The two caches differ in entry type, byte accounting and verify record, so `StoreOrWidenNoWin` must be a template or take callbacks. Expect less than -60 lines.

## x-7. Corrected
- The listed blocks are print-only or test-only as stated, and `MTG_FORCE_T1_LAND` is named only in the Displacer Flicker document.
- **`MTG_ORDER_ORACLE`.** Four documents contain the name, but three (`enumeration-feasibility-via-executor.md`, `sequential-plan-evaluation.md`, `analysis-Auras.md`) mean a
  different, planned cast-order tool; `sequential-plan-evaluation.md:57` says it was never built. Only `leaf-vs-heuristic-asymmetries-2026-10-20.md:195` describes this probe.
- Its question was answered: the order hint it measured was adopted on 2026-10-21. I found no open question, so deleting it is reasonable.
- **Keep the `MTG_IDPROJ_TRACE` dump** (150379-150424); move it only. See y-15.

## x-8. Refuted
- `src/core/RevelationPackages.h:38-49`: wave 0 holds 4 packages for each X, and wave k ends at `4 * (2^(k+1) - 1)`. Sixty waves cover about 4.6e18 packages for each X.
- `WaveOf` stops at the same 60, and one wave more would overflow the 64-bit shift. The constant is an overflow guard, not a silent budget stop.
- Do not drop it. At most give the four uses one named constant.

## x-9. Confirmed
- If the order oracle goes (x-7), the two partial saves go with it, and only the shared store / hint call is left to merge.

---

# Report 11y

## y-1. Confirmed
- The block was read. It runs only at depth 1 or more, because the depth-0 case returns earlier. It returns the first Myriad plan, reports `max_turns + 1`, and runs before the win-this-turn loop.
- `prefer_myriad_now` also switches off an argument of `EnumeratePlansWithLand` (`!prefer_myriad_now`). A fix must restore that too.
- The hook came in with commit `47e0e06b3` ("Improve Extra Turns chain walk and early Myriad ramp"), which has no body text. I found no record of a user decision, so tell the user.
- The deck plays 4 Myriad Landscape. The main search (`FSLineWin`) is not affected, as the report says.

## y-2. Corrected
- **Already reported.** This is item 1 of `docs/design/codebase-review-2026-12-28/search.md`, with the same mechanism and the trial-game case. It is not in `merged-*.md`. Count it once.
- **Five decks, not six.** Storage Lands ships `sparse_aspiration: false`, which turns the bound off (155289). Affected: Beasts, Maze's End, Merfolk Turns, Treefolk, Walls.
- **New since that review.** `s_pab_gen` now exists, so the smaller fix is to drop the `!lad_asp ||` from `ab_game` and use the turn rule everywhere.
- Both rules are needed. The generation check alone may not separate a real game from its own bottom trials.
- The thread-schedule effect needs two same-seed games back to back on one worker, so it is occasional.

## y-3. Corrected
- **True.** Every playout gets `max_turns + 1`, a null budget and a null table. The libraries depend only on the sample index, so putting the plan loop outside is valid.
- **Priority.** `MTG_NC_SEARCH` is default off and no shipped deck uses it. Medium, not high.
- **Details to respect.**
  - The tempo bonus is subtracted after the averages and only for land plans, so the bound must include it. "Stop when a plan wins this turn in every sample" is valid
    only if no land plan can still win through its bonus.
  - `MTG_NC_TRACE` levels 2 and 3 print full averages for each plan. They need the cut-off disabled.
- The saving was not estimated. Plans with close averages are cut late.

## y-4. Corrected
- **Confirmed.** Deck counts are right: mode 3 on Boars, Morph and Spirits; `ladder: "sparse"` on six; none on 1, 2 or 5. Modes 3 and 4 both set `p18_ll_done`, so the loop at 154564 never runs for them.
- **Range too wide.** 142253-142720 also holds `Knob` / `Knobs()`, which modes 3 and 4 use, and unrelated flags at its end. Only the `Sampler` struct, `t_smp`, its `Offer` call at 148857 and the unused knobs go.
- `test/unit/test_sampled_gate.cpp` checks that values 1 and 2 parse. Change it in the same commit, and make the loader reject the removed values.
- Asking the user first about mode 5 is right (`sparse-heuristic-ladder.md:157`).

## y-5. Confirmed
- No deck ships a `commit` key.
- `ladder_emul_commit` also serves the emulated ladder. Remove only the `nl_esc` combination, not the key's reader or `t_deck_commit_model`.
- For mode 1, `scripts/shape_menu.py:40-41, 59-60` also names `v_sres` and `nl_sres`.

## y-6. Confirmed
- `ParseJsonNumArray` has no other user. `per-deck-levers.md:93` already calls the `.escgate.json` file dead.
- `scripts/esc_analyze.py` reads only the dump's rows, so it goes too. `code-pruning-and-refactor-backlog.md:495` lists `esc_train_gate.py` as live only because `src/` names it.

## y-7. Confirmed
- All six loops test only `gamework::Poll()`. `report.truncated` is exactly "truncation counter moved, or `budget.Overrun()`", and `AIEngine.cpp` returns on it.
- Stopping at the first truncation can hide a later overrun, so the split between the two drop counters may shift. The number of dropped positions does not.

## y-8. Corrected
- **Refuted:** "a plan that decks us and then kills in combat is recorded as a win this turn". `OpponentHasLost` returns false once `player_lost_on_draw` is set (`GameState.h:2787`).
- **What remains:** the Abyssal Persecutor case, on the Donate deck only. Do it with x-2 for consistency; expect no label to move on any other deck.

## y-9. Corrected
- The probe loop and the main pass do not test for our loss or a this-turn win; pass 0 (158034-158060) settles those first. They repeat load, apply, combat, duplicate check and tail.
  The playout and the version without a ladder do have both tests.
- So the shared lambda needs a "settled earlier" option, or a two-part split. The saving is below 100 lines unless the `MTG_LABEL_LADDER=0` branch goes too.
- That removal is sound. `test/nowin_cache_check.sh` and `test/label_bnb_check.sh` set the flag to 1, so clean them as well.

## y-10. Corrected
- **Reach is much smaller.** All 32 `ladder: "single"` decks ship `leaf: "none"`. The gate also needs a crossover table; COUNTED, only 12 of the 32 carry one: Angels, Auras, Dragons,
  Fluctuator, Giants, Goblins, Minotaur, Mirrorwing Dragon, Pirates, Slivers, Soldiers, Treasure Hunt.
- **On those 12 the table does not fit.** It was measured for a learned leaf's line. Here the probe has a constant leaf that never claims a win, so skipping the rollout pass would keep
  an unrated no-win line. The code's exclusion for leafless lines (`line_constant`) covers only the `commit: "model"` shape.
- **Advice.** The A/B as written would test the wrong thing. Prefer deleting the gate, and tell the user, since the record says "pending the A/B".
- `FallbackTakeAt` has no callers, but deleting it is already in `merged-style.md` (ai_rest-12).

## y-11. Confirmed
- 156896-156905 index both histograms by `committed`.
- `fit_pass_depth` stays 0 on the unlimited-budget branch and after a partial line is kept. Use it only when it is above 0, else `committed`.

## y-12. Corrected
- The three bare crossings and the `score_gw` gap are as stated.
- **Not the same kind of defect.** 158242 is an upper-bound playout for a position past the label horizon, and 158331 is a deliberate greedy label. Both are playout policy, which the project
  rules allow to pick. Only the reshuffle search (158554) and `score_gw` choose between plans inside a search.
- I found no document that puts the `score_gw` gap to the user. It should be raised.

## y-13. Confirmed
- I found no code after the constructor that clears a flag or shrinks the echo list, so `Copies()` cannot turn false.

## y-14. Confirmed
- Neither flag appears outside `TurnSolver.cpp`, and neither comment gives a structural reason.
- `MTG_ET_ROLLOUT_CHAIN_PROOF` must not be deleted; `merged-dead-code.md:322` already says so.

## y-15. Corrected
- **Do not delete `MTG_IDPROJ_TRACE`.** `merged-tests-tooling.md:233` proposes to use this very block, and `analysis-Donate.md:486` says it stays.
- The other rows hold. `MTG_CONDEMN_HONEST_PROBE`, `MTG_ESC_MEASURE` and `MTG_VAMP_CAND_CENSUS` are named only in documents that record their answers.

## y-16. Confirmed
- The cut points exist as described. I did not check the clone-safety scripts.

## y-17. Confirmed
- The environment reads at 158567 and 158590 run only with the trace on, and 159291 only in the unlimited Extra Turns path. None is hot.

---

## Not checked
- **`FullSearchLine` from 153262 to about 154480 is still unreviewed.** Both reports say so. Read it before carrying out y-4.
- I did not re-read the test-only blocks of x-7, or every line range in y-16 and y-17.
