# Check of TurnSolver_cpp_12.md

Read against the snapshot; nothing built or run. Line numbers are `src/ai/TurnSolver.cpp` unless a file is named.
All 15 findings were checked. None is refuted. Eight need a correction that changes what to do.

| Id | Verdict | In one line |
|---|---|---|
| 1 | corrected | The missing guards are real, but no wrong play is shown: "suspected", not "bug, high". Stronger evidence below |
| 2 | confirmed | Five copies, two without the `g_bp_demoted_last` reset; `FSLineWin` has the same two gaps |
| 3 | confirmed | The two census blocks are identical once comments are stripped |
| 4 | confirmed | 36 vectors, 32 checks; the table must also hold integer verbs and one special case |
| 5 | confirmed | All five flags are unreferenced outside `src/` and `docs/`; two are named in a debugging recipe |
| 6 | corrected | `MTG_M2_KEY_COARSE` is also a per-job flag, which the finding missed |
| 7 | corrected | Dead as stated, but because of one commit on 2026-12-23; three more functions died with it |
| 8 | corrected | One more reader of the EDF flag; keep `MTG_NONCONV_TRACE_SEED`; case for the probe is stronger |
| 9 | confirmed | Diagnostic only, and the lazy-list guard at 159359 is needed as stated |
| 10 | corrected | `score_gw` does have bound tests; it lacks only `EdgeNoWin` |
| 11 | confirmed | The code's own comment describes "top K plus the winner" |
| 12 | confirmed | The level 3 loop and `SameBpListExact` are the same algorithm |
| 13 | confirmed | Same recursion, different field tests |
| 14 | corrected | The site-9 flag is not fully redundant when it is on |
| 15 | corrected | Real, but Hinata only |

## 1. Main-2 memo stores results computed under a budget cut -- corrected
**Holds.** `SearchedSecondMainMemoized` stores without a test (163931). `RolloutPreCombatSolve` skips the memo when overrun (164043) and
refuses to store after a truncation, a budget bind or a spent decision meter (164118).

**Evidence the finding missed.**
- There is a third twin, and it was fixed for this reason. The greedy solve memo refuses to store a cut walk (72858,
  `MTG_SOLVE_MEMO_BIND_GUARD`, default on). Its comment (71971-71982) records an observed failure on Maze's End 2HG d1 b1 g491, where a cut
  plan was served to "a budgeted host with budget left". The main-2 memo is the only one of the three without the guard.
- A hit replays truncations and condemnation drops, but not budget binds. `solvememo::Entry` has no field for them. So a main-1 solve
  that reuses a cut main-2 plan may see no change in `budgetbind::t_binds` and store its own result as budget-free. This weakens the
  main-1 guard too. (Read; I did not show that it happens.)

**Why "bug, high" is too strong.**
- Within one epoch and one budget, units used only grow. A later arrival would normally re-solve with less budget left, so the stored plan is
  often no worse than a fresh one. Harm needs a host with more budget in the same epoch: a nested budget, or a restored ceiling.
- The 84 Donate mismatches do not prove the defect. The verifier re-solves with the live, poorer budget (163866-163868), as the finding says.

**Do.** Run the diagnosis as proposed. If it shows a real cut plan being served, use the main-1 store rule and add a binds field to the entry.
Kind: suspected bug. Priority: medium until diagnosed.

## 2. Candidate loop resets -- confirmed
- The put fold (160869) and the in-plan bounce fold (160899) do not clear `g_bp_demoted_last`; the other three do. `FSLineWin` drifts the
  same way: 150625 and 150670 lack it, 150790 and 150827 have it.
- The helper must keep more than the five counters: the Summit and enters-with-counters folds also publish `g_apd_last_dug`, and the bounce
  fold replays deltas and the `sup` flag from its trace.
- Clearing the value in all five is almost certainly neutral, but that is inferred. To be strictly byte-identical, land the helper first with
  the difference kept as an option.

## 3. Duplicate census -- confirmed
- I diffed 161118-161256 against 161408-161546 with comments and indentation stripped: identical.
- The helper needs more than four sets: `census_seen`, `census_names`, `census_exact`, `census_exact_first`, `dupdiff_first`, plus the plan, both
  states and the three `dd_*_before` counters.
- 160188-160225 also declares live sets (`pin_fold_seen`, `put_fold`). Move only the census ones. Empty containers are cheap, so
  the gain is readability, not speed.

## 4. `CheckLineExact` table -- confirmed
- Counted again: 36 `sorted*` vectors in 168882-169022 and 32 `v2 != sorted` checks.
- `sortedJitteModes` and `sortedGyExiles` are integers, so the table needs two element types.
- `sacout` is not a plain row: when the exact match fails, a loop-count rule applies (169340-169376). Keep it by hand, like
  figure, equip, blink and untap.

## 5. Five breakpoint-key switches -- confirmed
- No reference in `test/`, `scripts/`, `tools/` or `HeuristicArm.h`, so no per-job use. `CASTS_NARROW` is read only in the `CASTS_CANON` branch.
- `docs/design/auras-put-in-hand-turn-loss.md:372` names `CASTS_NONE` and `NARROW` as debugging arms. Update that line too.
- Keep `key_before_casts`, `t_bp_castset_probing` and the `0x5F1D` tag: the cast-set probe and the default fold use them.
- The comments also hold the only copy of some reasoning (why "not in hand now" is not "unreachable"). Keep two lines of it.

## 6. Coarse main-2 key -- corrected
- The verdict and the sites are right, but the flag is also a **per-job slot**: `HeuristicArm.h:61` (enum) and `:1332` (name table), read at 36117.
  Remove both entries together, since the two lists are matched by position.
- One more reason to delete: a per-job arm with the variable unset runs mode 1 (36118), the mode the document calls unsound.
- 148492 is a diagnostic context word (`SfxProbeCtx`), not a memo key. The comment at 72053 also names the flag.
- No use in `test/`, `scripts/` or `tools/`.

## 7. Functions with no caller -- corrected (dead, with a known cause)
- All four have only a declaration and a definition. The callers of three went in **`1d53c873c` (2026-12-23, "One applier: the real game
  applies plans through the search's applier")**, which deleted the executor's copy: `PickBreakpointPlan` (4 calls),
  `EnumerateBreakpointDemoted` (4) and `TraceAuraHostProof` (1).
- So `PickBreakpointPlan` is safe to delete. The memory fix it carried is not lost: the live game now uses the shared applier, which reads the
  memo entry directly (89549, 89571).
- `TraceAuraHostProof` lost its call in that rewrite, and the commit message does not mention it. Restore one call or delete it, and correct
  `analysis-Bruna.md:1074` either way.
- **More from the same commit**, also only declared and defined: `BpNodeHostedSites` (44200), `BpNodeSearch` (44199) and `PartitionCantrip`
  (44198), plus `PlainCantripBreakpointClassOn` (137952). `NewOnlyBreakpointContinuationsActive` (7768) is now called only by a test.
- I checked only the names that commit removed from `AIEngine.cpp`. Other leftovers are likely.

## 8. Finished diagnostics -- corrected
- `MTG_EDF_HAND_GOFF_DEBUG` has a seventh reader: `DecisionProviders.cpp:73491`.
- The witness shares `MTG_NONCONV_TRACE_SEED` with live diagnostics (`AIEngine.cpp:1403`, `EngineFlags.h:25`, 138251). Delete the witness
  code and keep the flag. `SimulateToEnd` also has five `nonconv_note` mentions and builds a string and a guard object on every call, so
  removal trims a hot function slightly.
- `MTG_XTURN_M2_FOLD_PROBE`: `analysis-Donate.md` (part 5, task 3) says the probe "over-counted and was unsound as a lever". The fold it priced
  is no longer in `src/`. Its sibling `MTG_XTURN_DUP_CENSUS` shares the namespace; the same document describes that as a print-only
  diagnostic, so decide on both together.
- `MTG_COMBO_OFF_STANDALONE`: also remove its use at 162965.

## 9. Branching census and dump -- confirmed
Both are reporting only. 159359 turns the lazy list off for them, and must stay.

## 10. Four copies of the scoring sequence -- corrected
- `score_gw` does test the bound before its rollout: it skips when `pass_best_win <= copy.turn_number` and tightens the cutoff. It lacks only the
  `EdgeNoWin` test that the main loop (161593) and the waves (161954) make.
- The unfanned boundary choices are as described; the comment at 158975-158981 calls them owed and the USER's call.
- Conversion order is sensible. Keep `esc_eval`'s separate return codes (`max_turns + 2` means "stop").

## 11. Escalation scores the winner twice -- confirmed
- The comment above the block says "the top-K finalists ... plus the filtered winner itself", so K alternatives matches the stated design.
- The winner is among the top K only if fewer than K earlier candidates share its win turn, because the sort is stable and ignores plan value.
- Skipping the winner without adding a candidate saves work and cannot change this decision's pick. Looking at one more can move play.

## 12. `BpEnumEntryFor` verifiers -- confirmed
Same relabelling and comparison at 166478-166500 and 166320-166341. `s_lvl3` and `s_lvl` read the same variable. A third verifier
(`bplibcheck`, from 166643) belongs in the same move.

## 13. Four matchers -- confirmed
Same backtracking in all four. `BlinksMatch` alone returns true for an empty request. Expect nearer 50 lines than 70 once the four field
tests are written out.

## 14. Stale comments -- corrected
- **Site 9.** At the defaults, dropping the test is byte-identical because the flag is off. The comment's claim that the new counter "covers this
  flag's case" is not exact: `g_bp_latent9_last` is counted only when `g_rollout_nest == 0` and `g_bp_enum_depth == 0` (98248), while the flag's
  watch (98239) has no such limit. So with the flag on, the two can differ inside rollouts.
- The flag is a per-job slot (`HeuristicArm.h:284`), and 41800-41803 calls its adoption a quality question. Find out whether that
  question is still open before deleting. If it is closed, delete the flag, its slot and `NobpSite9FixOn`, not only the test.
- The other three comment items are right.

## 15. Orchard setup copies -- corrected
- The copies are as described (162582, 162595). `MainSetupHiddenZonesUnchanged` also copies the hand, graveyard, staged and suspended lists.
- Only `HinataProvider` offers this setup (`DecisionProviders.cpp:7997`), so the gain is Hinata's alone. Hinata is the cost yardstick:
  the work-unit gate is unaffected, but its milliseconds would shift slightly.
- `Library::operator==` also compares the cast-visibility latch and the known top and bottom fields. A new comparison must keep them.

## Not checked
The areas the report lists as not read (`BpDeriveContinuationList`, `BpCanonFront`, `BoardActivationIllegalReason`, most of the payment walk). I
did not re-check its line-count estimates beyond the counts above, or its "checked and healthy" list.
