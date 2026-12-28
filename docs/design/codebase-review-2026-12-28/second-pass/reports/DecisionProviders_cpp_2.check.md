# Check of DecisionProviders_cpp_2.md

Read-only check against the snapshot. Paths are relative to it; bare line numbers are `src/ai/DecisionProviders.cpp`.
All twelve findings were checked by reading the code and grepping the whole snapshot (excluding `references/`). Nothing was built or run.

| Finding | Verdict | In one line |
|---|---|---|
| 1 | corrected | Dead levers are real, and the docs settle more of them than the report says |
| 2 | confirmed | Repeated library scans are there; one detail overstated |
| 3 | corrected | The `discard_name` evidence is wrong; the real gap is `loyalty_ability`, and it is very narrow |
| 4 | corrected | The copies are real; the first suggested change is not small |
| 5 | confirmed | Rungs 0-8 are unshipped; the shared code after them must stay |
| 6 | corrected | `PAY_TIE` is not a finished arm; two "unknown" statuses are recorded |
| 7 | corrected | Five rows right; the Hinata doc already corrects itself at the top |
| 8 | corrected | Uncached reads are real, but the design doc keeps both diagnostics on purpose |
| 9 | confirmed | Structure and the five burn formulas are as stated |
| 10 | confirmed | All 13 names have no mention outside the file |
| 11 | confirmed | As stated |
| 12 | corrected | The loops are identical, but `AvailableManaPool` is not a substitute |

## 1. Corrected (still high value)
- The four levers in the first table are default off and nothing in `test/`, `scripts/` or `tools/` sets them. The verdicts quoted are in the comments.
- The second group needs no further research. The docs already settle it:
  - `MTG_GOBLIN_PLAN_AWARE`: mode 1 +2.0, mode 2 **+12.0** (1 better, 13 worse). `docs/design/goblins-tutor-handoff.md:58-60`, `goblins-enabler-worse-games.md` round 17.
  - `MTG_GOBLIN_LACKEY_REPEAT`: "MEASURED, REJECTED", `goblins-enabler-worse-games.md:524` on. Weights 25, 35 and 60 gave identical results.
  - `MTG_GOBLIN_IMPULSE_PER`: "measures exactly nothing", same doc, around line 815. `goblins-discard-policy-proposal.md:684` also tells readers not to reintroduce it.
- **Side effect the report misses.** `PLAN_AWARE` is the only code that reads the contents of `PlanContext` (`CurrentPlanContext` 24635, `PlanContextRest` 24653).
  The other uses, all in `TurnSolver.cpp`, compare or hash the pointer (13241, 13251, 16570, 16722, 137759, 137855, 138257, 166289).
  Round 17's preamble says "`PlanContext` stays". So either keep it, or treat removing it as a separate change: those pointer tests decide cache use.
  The comment at `TurnSolver.cpp:118538` also names the flag.
- **Caution.** These measurements were taken with the tutor window, which was deleted on 2026-11-22. They are old evidence, though nothing suggests the levers would now win.

## 2. Confirmed
- The repeated scans at 24850-24879, 25576-25580 and 25754-25795 and the three tutor-in-hand searches are as described.
- Overstated: the 14-value arrays are built only for pairs that pass the mana value, power and toughness tests (24865-24868), not for every pair. The `lookup(an)` scan does run for every pair.
- The first tutor-in-hand search (24715) also requires a Goblin creature, so a shared result must carry the card, not only its mana value.
- The size of the gain is unmeasured, as the report says.

## 3. Corrected: the stated evidence is wrong
- **`discard_name` is not used by Shades' self-discard.** Thoughtseize at ourselves stores the chosen card in `tutor_target`
  (`TurnSolver.cpp`, block starting "HYMN TO TOURACH / THOUGHTSEIZE", about 65338-65400), and all four folds compare `tutor_target`.
  `OffersSelfDiscardName` (29621) also limits the choice to flashback cards. The example of two plans merged by discarded card does not happen.
- **A field that is really omitted: `loyalty_ability`.** Liliana's three abilities are enumerated as `ActivateLoyalty` with the same card name and source.
  Usually another compared field separates them: her +1 carries `chosen_x` = pick + 1, her -3 carries a target, her -6 carries neither.
  Her +1 has `chosen_x` 0 only when the library holds no Swamp (`TurnSolver.cpp`, "search_swamp_to_hand"). Only then do +1 and -6 compare equal.
  - The max-X and single-X folds are exposed. Discard-into-X and ritual waste refuse plans with a loyalty activation.
  - I found no failing game. INFERRED: very rare, since it needs loyalty 6 and no Swamp left.
- **The proposed `==` helper needs care.** `Action::operator==` also compares `def`, `cont_pins` by pointer, `eval` and the recording fields.
  Any of these that differs between siblings would stop a fold from firing, with no error. That costs time, not correctness. The folds matter: the comments cite lists of 285,000 to 326,000 plans.
- **Cheapest fix** Add `loyalty_ability` to the comparisons now. Merge the four copies into one helper with an explicit field list, as a tidy-up.
- Value: low as a bug, medium as a clean-up.

## 4. Corrected (the cost is real)
- `Plan b = p; b.actions.clear();` is at all four places, and `ApplyProviderPlanListFilter` (`TurnSolver.cpp:127668`) runs these folds on whole plan lists. `Plan` is itself large, so the action list is only part of each copy.
- Max-X copies a second plan only after the actions match, so the number of copies follows matches, not pairs.
- "Put the non-action fields in a sub-struct" is not effort S: `Plan` spans `TurnSolver.h:1593-2568` and is used throughout. Blanking each plan at most once per call is the small version.
- The single-X fold also copies the whole action list twice per two-Exsanguinate plan (`std::vector<Action> target = acts;`). Include it.

## 5. Confirmed
- Only rung 9 ships, and only the five listed test scripts set `MTG_TH_DISCARD`.
- Rung 9 returns from inside the `variant >= Keep` block for every land. `kSurplus`, the `Mix` block, the `TapDig`, `NoDig` and `Tapped` blocks, and then the `th_role` helper, are all unreachable at the default.
- Keep: the final sort on `band`, the Tower and non-land rules at the top of `band`, and the untapped, depletion and dig slots. The report's "everything after the rung-9 path" is too broad.
- `MTG_TH_DISCARD_WIDTH`: the engine clamps the pinned index when it is used (comment above `TurnSolver.cpp:118997`). With a one-card list, extra ranks can only repeat the same choice. This supports the report's inference; two test scripts mention the flag in comments only.

## 6. Corrected
- **`MTG_HINATA_PAY_TIE` should not be in the "delete now" group.** `docs/design/hinata-cast-order.md:301-305` names it as the only arm that recovers gi 1538, and the status line says gi 82 and gi 1538 "stay open for the USER". Keep it until that is answered.
- `MTG_HINATA_FIND_LATE` is deletable: no use outside its reader and its slot in `HeuristicArm.h` (73, 1344).
- `MTG_HINATA_DORK_TIE` is used by `test/unit/test_hinata_cast_order.cpp:438` to test that ties break by name. Rewrite that test in the same change.
- **Status now established:**
  - `DORK_BEFORE_GAMBLE` was measured worse (+84, +14, +62; same doc, line 397). It is an alternative in section 0.7, which is pending the USER, so ask before deleting it.
  - `ORDER_FULL` and `GAMBLE_SEARCHED`: the doc's 2026-10-17 status line says no USER approval is recorded. This is a real open question for the USER.
- I did not establish the status of `RANGE` or `MANA_FLOAT_RANK` either.

## 7. Corrected
- Rows 15914, 17187, 25589 and 25066 are right. Row 26598 is right and already in the first review, as the report says.
- The Hinata doc row is only partly stale: the first status line already says both flags are ON and that the older text is superseded. Only the table in 0.5 and the verdict lines in 0.4 and 0.6 still say OFF.

## 8. Corrected
- Both reads are uncached, and `EnvOn` calls `getenv` each time (`src/core/EnvFlags.h`).
- `docs/design/fivecolour-fetch-ranking.md:202` says `MTG_FETCHKEY` "is kept alongside `MTG_FETCHRANK=1` as a permanent diagnostic". The "TEMPORARY" comments contradict that.
- So the safe change is two cached statics and corrected comments. Deleting them is a choice, not a clean-up of leftovers. Value: low, since two reads per call are small beside the ranking itself (INFERRED).

## 9. Confirmed
- The function runs from 24487 to 25931 with 723 comment lines (recounted). The "each opponent" burn formula appears five times (24838, 24898, 25094, 25538, 25686).

## 10. Confirmed
- A whole-word, case-insensitive search for each of the 13 names, with and without `MTG_`, found only this file.
- I read the three places the report had not:
  - 19833: turn-1 Mountain rule, default 1.
  - 20915: keep-source tie-break, default on. The comment records that the alternatives lost.
  - 26885: Five Colour holds mana creatures back from attacking, default on.
- All three can be fixed at the shipped value. Keep `MTG_TUTOR_RANK_DUMP_MAX`: it belongs to the dump that finding 1 keeps.

## 11. Confirmed
- No test or script sets any of the ten off-switches. `MTG_NO_PHASE_CLASSIFY` is also read at `TurnSolver.cpp:45079`.
- Several are cited in design docs as the way to reproduce an old result, so update those lines when a switch goes.

## 12. Corrected
- 17064-17073 and 17205-17214 are identical once spaces and comments are removed (compared by script). A local helper is safe.
- Do not use `AvailableManaPool`. It also counts floating mana, sacrifice and on-demand sources, granted mana abilities and the graveyard-land limit (`src/ai/ManaPayment.cpp:8732-8774`).
  The first loop deliberately has no floating mana, while the second adds it afterwards.

## Not checked
The report's counts of 157 flags and 723 comment lines were recounted and match. I did not recheck its 127-field count, the nine-line duplicate comparison, the function lengths other than `TutorCandidates`, or the "no dead functions" claim.
