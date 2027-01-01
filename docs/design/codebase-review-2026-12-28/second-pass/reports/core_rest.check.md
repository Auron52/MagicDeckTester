# Check of core_rest.md

Read-only check against the snapshot. All 15 findings checked; nothing built or run. READ / COUNTED / INFERRED as in the report.
Result: 8 confirmed, 7 corrected, 0 refuted. None repeats the first review.

- **1 confirmed.** `DeckLoader.cpp:62-67` drops the card on an `SB:` line and never clears the flag. The Python twin
  (`scripts/analyze_deck.py:174-198`) counts that card, but it also leaves `in_sideboard` true, so plain lines after an `SB:` line go to the
  sideboard there too. The fix must change the section handling on both sides. No committed `.txt` has such a line (grep in shrines-rb).
- **2 confirmed.** Whole-snapshot word grep: one declaration, four reads, no write. `AIEngine.cpp` has no resolver-side graveyard cast.
  Extra work: the `cards.json:21997` bracket note, `docs/design/analysis-Shades.md:442, 1709` and the comment at EH:749 say the executor keys on this field.
- **3 corrected (omission real; reach overstated).** `soulfire_targets` is not folded (`CardOrigins.h:40-93`). In autonomous play
  `DeclareSoulfireTargets` (SE:42582-42623) is a pure function of the board, controller and own-target count; only the viewer's chooser changes the pick.
  So two states collide only if they declared on different boards and then reached the same board with the spell still on the stack. Treat it as hygiene
  (low). Part (b), the structured binding, is the useful half.
- **4 confirmed.** An independent include walk gave the same figures: 31 and 434 files; OpponentDeckPool 21/407; LandSearch, DamageReflection,
  DamageEvents, Ring, CardOrigins 16/342; HandEntry 16/344; UpkeepPriority 4/4. `ApplyOne`, `AddPullRider`, `AddShieldRider` have no outside caller.
  Omission: `src/ai/Combat.cpp` also includes `DamageEvents.h` directly. The pool is already behind one accessor (`Pool()`, `OpponentDeckPool.h:10`).
- **5 corrected (counts right; the dredge gap has stronger evidence).** 46 hooks, all in `AllPlayHooksNull` and all saved, nulled and restored by
  `RevealLogPause`; the same 7 are missing from `ComboOffApplyPause`. The omission is already worked around by hand: `AIEngine.cpp:405-413`
  and `UpkeepPriority.h:532-538` each declare a local `DredgeTrialGuard` beside the pause. The real combo-off apply (`AIEngine.cpp:5564`) shows
  none, while its trial runs with every hook null. So a prompt there can differ from the trial (READ; no deck traced). Adding dredge is a separate
  small viewer behaviour change and must not hide in a refactor called byte-identical. The struct is used at about 14 sites, not only the
  button (`DecisionProviders.cpp`, `ManaOracle.cpp:9016`, `TurnSolver.cpp:162520`).
- **6 corrected (direction right; two statements wrong).** (i) `ApplyUpkeepResponsePrefix` does not rebuild the whole menu for every step: a rank-0 choice
  is checked against `menu[0]` alone (`first_only`, `UpkeepPriority.h:466-468`). (ii) `UpkeepResponseScriptKeyOf` (`TurnSolver.cpp:173818`) receives only the
  script, so it cannot read the trigger "from the state"; for a later step that state does not exist yet. Store the source card number and trigger
  kind in the choice and fold those, or rely on root hash plus `menu_rank`. A unit test pins the present check by altering `attack_trigger.chosen_x`
  (`test_extra_turns_permanents.cpp:1326`), and `test_cantrips.cpp:747, 3785` read the field. (a) changes key values. The 1,432 s was the O(M^2)
  re-collection, already fixed; no remaining cost was measured. 369 uses: confirmed.
- **7 corrected (table right; details).** The table matches the code, but the struct has seven fields, not eight. The table omits differences that
  a shared `FinishDeaths` must also carry: `SweepZeroToughnessSba` makes one pass while the other loops repeat; `CounterPingKillAt` kills one body;
  the watcher call comes after `OnCreatureDies` in two and before all of them, with a look-back list, in `ResolveAllCreaturesMinusX`; `SbaPass` calls it only
  for non-active controllers; `FireUnearthedLeaves` runs at different points; `CheckStateBasedActions` emits no death event. No list holds both Sin
  and a reflection card. Black Drain and Creature Giving hold Massacre Wurm (shrines-rb), so removing the "not called" flags needs those two decks.
- **8 confirmed, with limits.** Every row re-grepped; no other reader. The tests are not whole files: `test_searing_legacy_deaths.cpp` (31 cases) and
  `test_ordered_tutor.cpp` (19) also cover live code, so delete only the cases that use the three headers. `test_counter_list.cpp`
  covers the overflow counter. Removing the two `GameState` ints may trip the size assert (`Dominance.h:776`). The overflow path is a deliberate tripwire
  added after 5.8M silent overflows; the `static_assert` does make it unreachable, so this row is a choice, not plain dead code.
- **9 confirmed.** 49 pins; 27 cleared in both untap lists (26 by assignment or `clear()`, plus `scripted_mihail_pay_choice.Clear()`), with no difference.
  Note: `= {}` on the group can free vector storage that `clear()` keeps, on a per-turn rollout path; time it or give the struct a `Reset()`.
- **10 corrected (one switch is an open user decision).** `MTG_PD_PAIN_PAY` is not settled: `analysis-Prevent Damage.md:946` calls it PROVISIONAL
  ("Adopt / reject on review") and row D3 (`:1462`) sits under "Decisions awaiting the user". I found no recorded answer. Take it out of the batch and ask.
  `PAIN_DEFER` is recorded as adopted by the user (`:1789`). `HARM_LINE_REPAIR`, `LINE_HOLD_SEARCH` and `FLOAT_FLUSH` have recorded A/Bs
  (`mana-clean-pass-checkpoint.md:1252-1287`). There are 12 lever ids, not 13: `NONEXACT_LINE_FALLBACK` is a plain `EnvOn` (`DamageEvents.h:1616`).
- **11 confirmed.** All switches, defaults and uses as listed; none is used in test, scripts or tools. `MTG_TAP_TRIM` and `MTG_TAP_SCALED_LAST` are open
  (`analysis-Stompy Surprise.md:551-557`), and the two `_X_` switches are "OPEN (user's call)" (`budget-rebalance-checkpoint.md:112`). Deleting
  the first four also means editing the A/B recipes in the two `tap-backtrack-*.md` files and `tap-backtrack-blowup.md`.
- **12 corrected (idea sound; API cost understated).** An iterator that yields `{type, count}` by value is not enough: 12 loops bind `Counter&`,
  and most change the count in place (e.g. SE:5245, `ManaPayment.cpp:512`, `DecisionProviders.cpp:58404`). Three sites use remove_if plus erase
  (SE:5253, 46218, 47522), and several keys and comparisons index `counters[i]` (`DecisionProviders.cpp:58313, 59722, 59791, 62081`,
  `TurnSolver.cpp:85100`, `ManaPayment.cpp:545`). All need rewriting. That is well over 60 lines touched. Effort M to L; measure first.
- **13 confirmed.** Six copies of the target-player line (EH:665, 676, 685, 694, 1043, 1527), five in `ResolveImpl`; the direct graveyard push at EH:637 is as described.
- **14 corrected (the promised check would not fire).** No `-Wall` or `-Wswitch` appears in `CMakeLists.txt`, `cmake/` or `build.sh`, and GCC enables
  `-Wswitch` only through `-Wall`. The change must also add `-Werror=switch` for that file, or use a `static_assert` on the mode count.
  The chain has 33 terms, not 35. "Taps" is the documented default for modes left out, so a forgotten mode is a real hazard.
- **15 confirmed.** Comment counts match (1,904 / 781 / 1,113).

## Effect on the suggested order
1, 2, 8 (header and accessor rows) and 11 stand as the cheap first batch. Move 3(a) out of "Do first". Ask the user about `MTG_PD_PAIN_PAY` before 10.
