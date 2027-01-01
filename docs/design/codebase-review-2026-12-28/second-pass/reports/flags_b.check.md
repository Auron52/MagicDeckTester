# Check of flags_b.md (`MTG_*` flags, L to Z)

Read-only; nothing was built or run. Paths are in the snapshot. The report's counts and line references are very good: every
count I recomputed matched. The corrections below are mostly about WHY a lever is deletable, and four levers that belong on
the USER list or in "keep" instead of a delete batch.

| Finding | Verdict |
|---|---|
| 1 emulated ladder is live | confirmed |
| 2 batch A, 19 flags | corrected: 16 stand as written; `TT_NOWIN_CACHE`, `PB_STRAND_FOLD`, `SAC_FODDER_TAP_MAKER` need changes |
| 3 Minotaur arms | confirmed |
| 4 batch C | corrected: `MAZE_ACTIVATE_FIRST` is an open USER call; `NO_M2_SOLVE` is a tool still in use |
| 5 flags that do nothing | confirmed, one wording fix |
| 6 USER list | corrected: three entries are out of date or incomplete |
| 7 legacy expiry | confirmed, with one missing step |
| 8 diagnostics | confirmed |
| 9 Worldfire switches | confirmed |
| 10 cost savers | corrected: three of the ten are not cost-only defaults |
| 11 wrong comments | confirmed, all 18 |

## 1. Confirmed
- `TurnSolver.cpp:153626-153628` reads `valuearm::t_deck_ladder >= 1`. `git grep` in the `shrines-rb` worktree gives exactly the
  eight decks named (plus Shadowborn Apostle's `.value.DISABLED.json`, which is not loaded). `per-deck-levers.md:38, 43` says "dead".
- No script, test or tool names any of the six environment flags.
- **Add:** `TurnSolver.cpp:149352` also says the ladder is "dormant today (... no deck profile enables it ...)". Fix it in the same
  change: that comment justifies a soundness guard on the grounds that it cannot matter, and it now can.

## 2. Corrected
- **`MTG_TT_NOWIN_CACHE`: delete it, but for a different reason.** Its only reader is `NoWinLeafMemoArmed` (`TurnSolver.cpp:137693`):
  `return TTNoWinCacheOn() || UnbudgetedLeafMemoOn();`. `MTG_UNBUDGETED_LEAF_MEMO` is default ON (`EngineFlags.h:3354`) and since
  2026-10-15 is no longer limited to unbudgeted play (comment at 137688). So the behaviour is already ON for everyone, and the lever
  changes nothing unless that other flag is set to 0. It is adopted, not rejected.
  - "Measured on that deck only" is wrong: `selesnya-keepgen-bulk-cost.md:130` (-3.7% instructions), `th-d5-five-hour-game.md:137`
    (about 8%) and `analysis-Snow.md:1431` also measured it.
  - Delete only the lever. The no-win half of the leaf table must stay. The comment at 137000 needs rewriting.
- **`MTG_PB_STRAND_FOLD`: a USER question is recorded.** `analysis-Unpredictable Cyclone.md:2654` (Q54) asks "Adopt it anyway as a
  payment-allocation fold ... or leave it off? Default: OFF", and `cantrip-search-optimization.md:305` calls it "a lossy candidate for the
  USER". I found no answer. Move it to finding 6. (The first review listed it for deletion too.)
- **`MTG_SAC_FODDER_TAP_MAKER`: the quoted verdict stops one sentence early.** `sac-fodder-created-in-the-same-line.md:308` continues:
  "It is worth keeping as a generalisation (it removes a restriction that was never doing any work)". Still a fair deletion
  (identical digests on both decks), but no rejection is recorded.
- `MTG_LEAF_CACHE`: stronger than stated. `escalation-interior-reuse.md:170` says the scaffold was REVERTED, yet it is still in the code.
- `MTG_RESERVE` / `ReservableSpecialMask`: confirmed. One caller, returns 0 at its first line. Seven comments cite the function by name
  (for example `ManaPayment.cpp:10455, 10472, 10480`, `TurnSolver.cpp:81639`), so reword them.
- `MTG_ZERO_POWER_EQUIP_FREE_ONLY`: the refutation is real (1 worse / 0 better, not recovered at 16x budget).
- The other rows' verdicts were found where cited. The count of 19 is right. The line total stays an estimate.

## 3. Confirmed
- With `MTG_MINOTAUR_EV_DISCARD` on, `v2_evhard`, `v2_ev`, `v2_dupes` and `v2_ev2` are all true, and `v2_play` / `v2_play2` are read only
  in the `else` of `if (v2_ev)`. No test, script or tool names any of the 12.
- **Two qualifications.** The Vial result was later withdrawn in the same document ("CORRECTION -- the round-1 Vial claim was
  over-read": t = 1.94, "barely measurable in either direction"), and the USER's own doctrine asked for it, so name it in the commit
  report. `_V2`, `_VIAL`, `_REDUCER` and `_CS*` do still act with the adopted rule on; they are off, not inert.

## 4. Corrected
- **`MTG_MAZE_ACTIVATE_FIRST` is not free to delete.** `analysis-Maze's End.md:788-790`: "Recommendation: leave OFF (the USER's call)", and
  the code comment says "DEFAULT OFF until measured and adopted by the USER". Move it to finding 6.
- **`MTG_NO_M2_SOLVE` is labelled temporary but is used as a standing upper-bound probe** in at least five analyses after its 2026-08-19 origin
  (Beasts, Kitty, Shadowborn Apostle, antilife, `kitty-interior-m2-tail.md`). It costs two lines. Keep it and correct the
  "TEMPORARY" comment.
- **`MTG_TUTOR_AXIS_REBASE` does have a verdict**, which the report could not find: `goblins-tutor-handoff.md:61`, "+0.0, 0/0 -- inert", and
  `goblins-enabler-worse-games.md:1541` parks it with `_POSTLAND` and `MTG_GOBLIN_PLAN_AWARE`. The three can go together. `_POSTLAND`'s
  +18 is confirmed; `PlanContext.h:24` names it, so edit that comment.
- Spore sub-modes: confirmed. `MTG_SPORE_HOLD_TURNS` is read from the environment only, so after the deletion the window can no longer be set
  per job in a pooled A/B.
- The two board-size gates: confirmed.

## 5. Confirmed
- `M2FixpointEnabled/Mode/Cap` have no caller outside themselves; `GameEngine.cpp:1731` uses `fp < 8`.
- Of the 1,229 table names, exactly the six claimed have no other literal in `src/`.
- `MTG_M2_FIX_RESOLVE` has an environment route under another name, `MTG_M2_FIXPOINT=2` (`DecisionProviders.h:7622`), and
  `MTG_M2_CAP1` has `MTG_M2_SEARCH_DEPTH=1` (`TurnSolver.cpp:9489`). So the fix can be a clear warning, not new readers.
- **Wording:** the dead names set by scripts are not silent. `WarnUnknownMtgFlags` (`FlagRegistry.cpp:23`) prints "is set but is not a flag
  this binary reads". The A/B is still meaningless, but the engine says so on stderr. A static check is still useful.

## 6. Corrected
Every lever is default off as stated, and the cited lines are right. These entries need updating before they go to the USER:
- **`MTG_LAND_AURA_HOST_PICK` / `_FOLD_KAROO`:** the stated blocker is gone. Eldrazi Displacer Flicker joined the suite on 2026-10-17
  (`regression_cases.sh:98, 874`). What is owed now is a measurement. A later one-pair test on Fungus read 1.019x with the same average
  (`fungus-generation-win-candidates.md:302`).
- **`MTG_METALCRAFT_EQUIP_HOIST`:** the row gives only the benefit. In generation it was 2.78x faster but made labels worse by 1,307 turns in
  total, about 0.065 per rollout, because hoisted equips are scored as free (same document, section 3). The USER needs both numbers.
- **`MTG_REAL_PAY_SCRIPT`:** not waiting on the USER, who already said to turn it on. It waits on an agent. One of its two blockers has
  landed (`MTG_MC_FEED_ALT` is ON, `SpellEffects.cpp:6647`); the Alchemist depth-0 defect is the one left on record.
- **`MTG_RESCUE_TAP_SOURCE`:** its A/B is "BUILT, NOT RUN" (`snow-continuation-pay.md:128`), so by the project's own rule it is not a
  question yet. `MTG_ROLLOUT_LAND_RANKER` is the same kind: work first, question later.
- Add `MTG_MAZE_ACTIVATE_FIRST` and `MTG_PB_STRAND_FOLD` (above).

## 7. Confirmed
- Counts recomputed: 45 legacy names, 15 of them Blood Sun (12 named nowhere outside `src/`), and 62 `MTG_NO_*`. The USER's "keep" is at
  `code-pruning-and-refactor-backlog.md:125`, so asking first is right.
- **Missing step:** `test/prepay_recheck.py:70-78` and `test/gt_line_playable.py:129-131, 353-362` set `MTG_LEGACY_STAGED_SUSPEND` and
  `MTG_LEGACY_RITUAL_WILD` to attribute old results. Two of the four suggested "first" deletions therefore break those tools' attribution.
  Start with `_CCO_PAY` and `_SHROUD`, or retire the tools too.
- `MTG_LEGACY_SHROUD` has five readers, not one: `main.cpp:4674, 4770`, `SpellEffects.h:7841, 27039`, `TurnSolver.cpp:3751`.
- The open check on two names is answered: `MTG_NO_LINE_HOLD` is used by the same two scripts, `MTG_NO_BATCH_PAY` by
  `test/pay_line_color_check.py`.

## 8. Confirmed
57 L-Z `_VERIFY` names, 108 in all. All 25 probe names appear nowhere outside `src/`, documents included.

## 9. Confirmed
77 `MTG_WF_*` and 10 `MTG_ORACLE_WF_*` names; 78 reads, all default on; 40 of them in `TurnSolver.cpp:43724-43925`; 41 of 77 named in
no test or script; `MTG_WF_HALBERDIER_BLUE_RESERVE` read twice. None has a per-job slot, so the proposed pooled A/B needs the five
group switches added to `HeuristicArm.h`.

## 10. Corrected
All ten are default on and unnamed in `test/`, `scripts/`, `tools/` and `.claude/`, so removing the off side is byte-identical. But the label
"cost-only" is wrong for three:
- **`MTG_PAY_BOUND`:** its off switch has moved results and found a real bug. `analysis-Bruna.md:937`: the bound wrongly "proved" Saproling Burst
  unpayable, and `=0` restored the turn-5 win. Two later investigations also used it to rule the bound out. Keep the switch, or make it a
  verify mode.
- **`MTG_TT_MULTI_DEDUP`:** changes which plans are listed (`TurnSolver.cpp:53090-53107` says the old width was "paid in search QUALITY").
  Deleting the off side is still fine, as an adopted play rule.
- **`MTG_TRANCHE_VACSKIP`:** sits inside `MTG_CONDEMN_TRANCHE`, which is default OFF (`TurnSolver.cpp:147992`), so it saves nothing in default
  play. Decide it together with that probe.
- `MTG_M2_EMPTY_FAST` also has a per-job slot, so two table rows go with it.

## 11. Confirmed
I read both sides of all 17 rows and `DecisionProviders.cpp:17187`; each is as described. `MTG_SAC_OUTLET_PAY` is the worst: a long header
says "REGRESSING ... fix the defect" above a switch the USER turned on.

## Not checked
The 303 / 214 split by name pattern; the "29 of 910" selection in finding 10; the line-count estimates; the smaller proposal levers in finding 6
beyond their readers and one document line each; most of the "could not settle" list.
