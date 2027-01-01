# TurnSolver.cpp, second half of the unread stretches in 72688-87225

All lines are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Short names: `DP` = `src/ai/DecisionProviders.cpp`,
`MPH` = `src/ai/ManaPayment.h`. Nothing was built or run. READ = seen in the code. COUNTED = a search or script, stated.
INFERRED = my reasoning, not reproduced in a game.

**What the stretch is.** 83640-87225 (3,586 lines, 749 of them whole-line comments): the end of the whole-turn prepay, the line payment helpers,
the viewer's queued-line matcher, the two joint payments, the unpayable-plan prune, the trailing order and the apply's log helpers.
It is mostly small functions with a clear purpose. The problems are places where a list or a sum is written by hand and has fallen behind.

---

## Bugs and wrong answers

### TurnSolver_cpp_6y-1. The "provably unpayable" prune can drop plans that can be paid
**Theme** bug. **Value** high for soundness; today's Maze's End list does not reach it.

`DropProvablyUnpayablePlans` (86270) must only drop a plan that has no payment in any order. Three of its inputs are too strict:

1. **Hybrid symbols lose their second colour.** `PlanUnpayableImpl` sums the steps with `AddManaCost(bill, st.cost)` (86211).
   `AddManaCost` (`src/ai/ManaPayment.cpp`:10169-10174) copies only the plain fields, where a hybrid symbol is stored as its first colour
   (`src/core/Card.h`:257-268). So a Kitchen Finks `{1}{G/W}{G/W}` in a plan is judged as `{1}{G}{G}`. Line 86140 does the same for activations.
   The comment (86044-86045) says a "hybrid overflow" keeps the plan, but `ok_cost` (86099-86102) does not test for hybrids.
   COUNTED: 18 cards in `cards.json` have a two-colour hybrid symbol in their cost.
2. **Creature-only mana is ignored.** The test pays with `for_creature=false` (86174), also when the step is a creature spell.
   Cavern of Souls, Unclaimed Territory, Secluded Courtyard, Ancient Ziggurat and Sliver Hive then count for less than they give.
   The gate `MazeNoNetManaPositiveCards` (DP:85171-85215) skips every land, so it does not switch the prune off.
3. **The gate's list of cost reducers is incomplete.** DP:85178-85185 lacks `chooses_creature_type` (Urza's Incubator, Herald's Horn),
   `anvil_spell_discount` and `reduces_buyback_generic`. `LineReducerCredit` in this same region has them (83976-83978).
   A line that casts Incubator and then a creature is summed at the creature's full cost.

- **Why it matters.** A dropped plan is unfindable at any budget, which breaks a project rule. The provider takes any list with Maze's End,
  so a user who edits the deck can reach this without a warning.
- **Change.** (1) Sum with `AddCostCarryingHybrids` (24758), and keep the plan when the sum would pass six hybrids. (2) Keep the plan when a
  creature is cast and a creature-only source or creature-only float exists. (3) One shared `IsCostReducer(const CardParams&)` for both lists.
- **Size** about 25 lines. **Play** identical for the current list (INFERRED: it holds none of these cards). **Risk** low. **Effort** S.
  Add three cases beside the existing prune tests in `test/unit/test_mazes_end_f5.cpp`.

### TurnSolver_cpp_6y-2. With a stated rest, the viewer prices later casts at their base cost
**Theme** bug. **Value** medium (human play only).

`LinePayStatedSteps` reserves mana for the queued casts that follow the current one. It prices each with `EffectiveCost(*d, s, a.splice_count + 1)`
(84262) and never reads the action's own choices. READ: the native walk it replaces does read them (kicked face 15606,
free and alternative costs 15647, buyback 15652, X 15691-15694).

| Queued cast | What is reserved |
|---|---|
| Kicked, bought back, or with X | Too little: the current payment may tap what the cast needs |
| Free or paid by an alternative cost | Mana that is never spent, so a good payment looks like a failure |

- This applies only when a `rest=` item is sent. The same line without one goes through `LinePayWalkRest` and is priced correctly, so stating
  more of the plan can make the payment worse. `test_stated_rest.cpp` has no case with a kicker, X, free or alternative cost (COUNTED by grep).
- **Change.** Use `a.cost`, as `LineCastCostTotal` does (83951), and an empty bill when `a.free_cast || a.alt_cost`. Or walk part 1 with
  `SeqWalkFixedOrderImpl` and only the stated items here.
- **Size** about 5 lines. **Play** none in search. **Risk** low: check the reducer case, where `EffectiveCost` reads the live board and `a.cost`
  was fixed earlier. **Effort** S, plus one test per row.

### TurnSolver_cpp_6y-3. The "are these two permanents the same" test misses six fields
**Theme** bug. **Value** medium (human play only).

`HumanTwinPermanents` (85062-85148) decides whether a queued click may run on another copy. Its comment (85051-85058) says every field that
can affect play is compared, and that "a false twin plays the wrong permanent".
COUNTED by a script that listed the members of `struct Permanent` (84) and looked for each in the function. Missing and relevant:
`temp_indestructible`, `sac_at_end_step`, `destroy_at_end_if_attacked`, `return_at_end_step`, `unearthed`, `temp_base_set`
(`src/core/Permanent.h`:640, 795, 819, 824, 834, 841).
`mana_flex` (scratch) and `created_by_number` (left out on purpose) are correctly absent. The missing `Card` members are caches.

- **Example (INFERRED).** Two equal creatures, one of them put in by an effect that sacrifices it at end of turn. The human sacrifices that one;
  the plan names the other. The matcher accepts them as equal and the lasting creature dies.
- **Change.** Add the six comparisons. Then stop it happening again: these fields are already "folded wherever `sac_at_end_step` is"
  in the engine's other keys, so add this function to that list and pin `sizeof(Permanent)` beside it, as `Dominance.h` does.
- **Also** 85103 repeats a test that 85081 already settled; delete it.
- **Size** 6 lines. **Play** none in search. **Risk** none: a stricter test can only give a refusal message. **Effort** S.
  Extend `test_human_sequence_pin.cpp`:269.

### TurnSolver_cpp_6y-4. A continuation that re-casts a graveyard or suspended card counts it twice
**Theme** bug. **Value** low.

`ContinuationLineOwed` (84632-84664) takes back the casts the continuation names again, so they are not owed twice. It looks at
`CastFromHand` only (84639, 84644, 84651). But the total it corrects, `LineCastCostTotal`, also holds graveyard casts, paid suspends and
`SacNamedTutorPut` (83928-83951). Its neighbour `ContinuationOpensUnseen` does handle graveyard casts (84590).
- **Effect.** A flashback or retrace cast named by both lists is owed twice. The hold only orders payments, so a wrong source may be tapped;
  nothing becomes illegal.
- **Change.** Count per (name, zone), reading the graveyard for `CastFromGraveyard`. About 8 lines. **Play** may move decks with flashback or retrace.
  **Risk** low, treat as a play change. **Effort** S.

---

## Speed

### TurnSolver_cpp_6y-5. The whole-turn prepay is solved twice on every line that owes an activation
**Theme** inefficiency. **Value** medium (Maze's End, Kithkin and other decks with paid activations).

`OwedActsJointPrepay` pays the casts on a scratch board to see whether an activation is stranded (85951-85973). Usually nothing is, and it
returns false. The caller then runs the same `BatchPrepayMainCasts` again on the real board (98041-98045). The inputs are equal:
same actions, `mint_prefix` false, `hand_demand` false (85804 already left human play), `allow_partial` true.
- The project fixed the same kind of repeat here before: removing a duplicate trial solve took one game from 16.1 s to 7.2 s
  (`docs/design/analysis-Maze's End.md`:4362). This is the remaining copy. I have no figure for its share.
- **Change.** Keep the entry board, prepay the real board once, run the cast and activation probe on a copy of the result, and restore the
  entry board only when the probe strands. There is one caller (COUNTED), so the prepay can move into the function.
- **Take care.** The probe runs under `TapSpeculationScope` and `RevealLogPause` (85944, 85953) and the prepay sets thread-local outcome fields. The
  committed prepay must run outside those scopes, and a stranded line must restore them.
- **Size** about 25 lines. **Play** identical. **Risk** medium. **Effort** M. Measure on `mazesend` first.

### TurnSolver_cpp_6y-6. The unpayable prune rebuilds the same board facts for every plan
**Theme** inefficiency. **Value** low to medium.

For each plan on the list, `PlanUnpayableImpl` repeats work that depends only on the board:
- the battlefield scan for lands, scaled lands, Amulets and draw watchers, into a fresh `vector<string>` (86057-86068);
- three searches of the hand for the same land by string (86092-86098, 86184, 86224-86225);
- a default `GameState` that is used only by the test hook (86234).

The function already shares its boards between plans (86230-86244), so the pattern is there.
- **Change.** `struct UnpayBoardFacts { lands, scaled, amulets, draw_subs }`, built once in `DropProvablyUnpayablePlans`; resolve the land's
  definition once per plan; move `local` into the test hook.
- **Size** about 30 lines. **Play** identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_6y-7. Small allocations on every apply
**Theme** inefficiency. **Value** low. No profile; INFERRED.
- `LineReducerCredit(state, acts)` (83989-83995) builds an index vector on each apply with two or more actions, then usually finds no reducer. The
  lever is on by default. `LineNoncreatureMv(acts)` (84070-84075) builds one before it reads its levers. Use the same template as
  `LineKeepBoundOver` (84021-84046), which needs no vector.
- `PrePlanSnapshotKeys` / `PrePlanAvailKeys` (86588-86603) return the shared vector by value, so every sibling plan copies it. Return a reference
  into the share, and keep a local vector only when there is no share.
- `OrderTrailingActivations` works out the provider rank inside the sort comparison (86498-86507) after a scan that already computed it. Compute ranks
  once and sort indices.
- `ContinuationOpensUnseen` copies a name to `std::string` and compares strings (84569-84573, 84589); interned names compare directly.
- **Size** about 40 lines. **Play** identical. **Risk** low. **Effort** S.

---

## Repeated code

### TurnSolver_cpp_6y-8. The two joint payments carry the same bill builder
**Theme** refactor. **Value** medium.
- The `add` lambda is the same at 85586-85595 and 85819-85828, and again with snow support at 25292-25302 in `TrailingOwedBill`. The "cost I can sum
  exactly" test is a fourth copy at 86099-86102. The hybrid limit is a bare `6` in each.
- The action switches (85596-85633 and 85829-85855) are near-copies. They differ in four places: how `chosen_x > 1` is read, `TapTargetPump`,
  library casts, and `Equip` / `ActivateBlink`. Only some are explained.
- The comment block 85562-85569 is repeated word for word at 85709-85716 (checked with `diff`).
- **Change.** `bool AddExactCost(ManaCost& bill, const ManaCost& c, bool allow_snow)` next to `AddCostCarryingHybrids`, used by all four; one builder with
  an options struct for the four differences; delete the first copy of the comment.
- **Size** removes about 50 lines. **Play** identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_6y-9. Line payment settings are seeded by hand at six places
**Theme** refactor. **Value** medium.
- The sequence "credit, bound, noncreature value, scope" is written at 14324-14326, 15459-15461, 17717-17719, 84625-84627, 88265-88267 and
  `src/ai/MainSetupPayment.h`:27-30. The last one calls `LineReducerCredit` twice and `LineKeepBound` twice for one answer.
- The full set of line settings is larger (hold, unseen opener, haste takers, noncreature count, sequence). `ObservedBreakpointFrame`
  (`src/ai/ObservedBreakpointFrame.h`:11-60) saves all of them. `BpPrefixSnap` (83832) saves only the unpaid cost: it does not carry
  `g_line_hold_has_acts`, so a resumed apply can hold an activation's share without the mark that says so. I found no line where this changes the
  result, because each continuation section clears the mark.
- **Change.** `struct LineSeeds { static LineSeeds For(state, acts); }` with one scope that installs it, used at all six places. Then let the
  snapshot carry the same struct. This adds to the earlier advice on `BpPrefixSnap` (merged-refactor, line 101).
- **Size** removes about 40 lines. **Play** identical for the seeding. **Risk** low. **Effort** S-M.

### TurnSolver_cpp_6y-10. Short repeated blocks
**Theme** refactor. **Value** low. All READ; identical play; effort S in one batch, about 90 lines.

| Lines | What | Fix |
|---|---|---|
| 84119-84121, 84248-84250, 84485-84487, 84524-84526 | "Is a sequence bound, and where does its rest start" | One helper that returns the rest, or nothing |
| 83643-83655, 83740-83749; also 81370, 82192, 83001, 83401, 83498, 83556 | "For each source this solve newly tapped" | `ForEachNewlyTapped(bf_snap, state, fn)` |
| 84828, 84839, 86463, 86464; also 23203 | "Is this a same-line sacrifice" | `IsSameLineSac(a)`, beside `IsSameLineChampionPut` |
| 86405-86416 with 86437-86452 | The four count-band modes listed twice | Has a band when `TrailingBandOf(a)` is 1 or 2 |
| 86785-86786, 86793-86794, 86888-86890 | Name of a permanent by number | Call `ApplyLogBfName` |
| 86997-87005 with 87048-87053 | First opposing creature | Lift the lambda out of the case |

Lines 85449-85455 hold a dead branch: `burst_left` is only ever 0 or -1 (85357, 85489), so `if (burst_left[i] > 0)` (85453) never runs. Make it a
`vector<char> is_loop` and correct the comment at 85350-85351.

---

## Switches

### TurnSolver_cpp_6y-11. `MTG_LINE_KEEP_ALL` was measured and refused; remove it
**Theme** dead-code. **Value** medium.
- Default off (`src/ai/EngineFlags.h`:576-580). Its document records the verdict: "not positive on average, so by the USER's rule it is NOT adopted"
  (`docs/design/line-keep-all-2026-11-18.md`:218), 36,000 pairs, net +3 turns, +3% CPU, reported to the USER on 2026-11-19.
  The narrower `MTG_LINE_KEEP_ROCK` and `MTG_LINE_KEEP_CRIT` were adopted afterwards and are on.
- The flag comment still says "adoption is the USER's call" (EngineFlags.h:567-569), which is out of date.
- **Change.** Remove the reader, the slot and its name together (`HeuristicArm.h`:2230), the two tests at 84025-84030 and 84057, and
  `test/unit/test_line_keep_all.cpp` (137 lines, one test). Drop the pins in `test_dragonstorm_line_keep.cpp`:181, 208, `test_worldfire_line_keep.cpp`:120 and
  `test_line_keep_crit.cpp`:135-148.
- **Keep** the board from the deleted test (Dragons, Atsushi and Mind Stone) if the rock test does not already cover it.
- **Size** about 170 lines. **Play** identical. **Risk** low. **Effort** S. Mention it to the USER, who saw the result.

---

## Comments and names

### TurnSolver_cpp_6y-12. Comments that are wrong, or sit above the wrong function
**Theme** docs. **Value** medium. No effect on play. Effort S.

| Lines | Problem | Action |
|---|---|---|
| 83795-83797, 83823 | The prefix cache is called byte-identical and "result-neutral". Measured otherwise: turning it off changed the play digest under a budget (`docs/design/per-deck-search-shape.md`:106) | Say: neutral only at unlimited budget |
| 84598-84616 | Describes `ContinuationLineOwed`, but stands above `BindContinuationLineSeeds` | Move to 84632 |
| 84812-84815 | Describes `IsTrailingActivation`, but stands above `IsSameLineChampionPut` | Move to 84846 |
| 84666-84667 | Heading for `BpPrepayPrefix`, but followed by the text for `BpNodeD0Only` | Move to 84745 |
| 83903-83910 | "DEFAULT OFF, measured ... Kept as a lever for that fix", then 83912 says adopted | Keep the rule in 3 lines; the history is in the deck's document |
| 85752-85753 | Says `AIEngine::TakeTurn` also calls `OwedActsJointPrepay` | It does not (COUNTED: no use in AIEngine). One caller, 98041 |
| 86844-86845, 86885 | Point at `walker_before`, `log_loyalty_if_fired` and `bf_name` in AIEngine | None exists there now |
| 86895-86898 | The apply logger is "unbound by default" and the executor's copies go "in step 4" | It is bound at `AIEngine.cpp`:5895. State what is true now |

33 lines in this stretch mention the executor or AIEngine. After the move to one applier, check them in one pass; this adds to ai_rest-10.

### TurnSolver_cpp_6y-13. `gy_exile_mode` holds bare numbers whose meaning depends on the action
**Theme** style. **Value** medium.
- COUNTED (code only, comments removed): 82 comparisons or assignments with a literal number: 62 in `TurnSolver.cpp`, 14 in `main.cpp`,
  3 in `TurnSolver.h`, 3 in `DecisionProviders.cpp`.
- The field means "exile for drain or life" on one action kind (`TurnSolver.h`:177, 610), "-1/-1" on another (198), a pump shape on a third
  (212). `ActivatePumpLogText` (86801-86842) shows the cost: eight pump shapes known only as 1, 3, 4, 6, 7, 8 and a rest branch.
- **Change.** `enum class PumpMode : int` for `ActivatePump` first, with the values unchanged so keys and saved references keep working. Make the log text a
  `switch` without `default`, so a new shape fails to compile.
- **Size** about 80 lines touched. **Play** identical. **Risk** low. **Effort** M.

### TurnSolver_cpp_6y-14. Make a new action kind fail to compile here too
**Theme** tests-tooling. **Value** medium.
- `IsTrailingActivation` (84846-84884) lists 30 kinds and ends with `default: return false`. Its comment asks people to keep it in step with the
  dispatcher at 96390. COUNTED: today they agree. About 25 places rely on it.
- A new kind added only to the dispatcher is quietly treated as "not an activation".
- 380 lines further on, `HumanStepVerbFor` (85257-85324) already solves this with a compile error for a missing case.
- **Change.** Name the other 11 kinds explicitly, remove `default`, and use the same guard. Put the guard in a macro pair for both.
- **Size** about 15 lines. **Play** identical. **Risk** none. **Effort** S.

---

## New sites of known patterns
- **Names compared as strings:** 84571, 85183, 86094, 86184, 86225, 86853, 87013 (search or apply); 84290, 84336, 84344 (viewer only).
- **Hand-written "find the permanent with this number":** 84276, 84452, 84474, 85069, 85651, 85662, 85667, 85676, 85985, 85997, 86195, 86786, 86794,
  86888-86890, 87009, 87080.
- **`1 - active_player_index` for the opponent:** 86958.
- **`getenv` for a number:** 83826.
- **A diagnostic printer between hot functions:** 85785-85800; also the 42-line hazard trace inside the prune (86295-86336).

## Healthy
- `BpPrefixSnap`: every field is written at both captures (98465-98495, 98509-98542) and read back at the resume (97759-97800, 88101, 88133, 98432).
- `LineJointPrepayCore` leaves the board untouched on failure. The two gates before the probe were checked over 950 games with no miss (Maze's End document).
- `ApplyHumanSequencePin` reports every action it does not run, and `DepletionSbaAtResolution` states where it differs from a real game and why.
- `g_lp_applies` and the child counters add nothing with statistics off, as far as this range shows.

## Suggested order
1. 6y-3, 6y-14, 6y-12, 6y-10: small, no play change.
2. 6y-1 and 6y-2, each with its tests.
3. 6y-8, 6y-6, 6y-9.
4. 6y-11 after telling the USER. Then 6y-5 with a measurement.
5. 6y-4 as a play change.

## Coverage
- **How I split the work.** The first reviewer did not read closely: 73990-74493, 79978-80453, 80736-80979, 81041-82599, 82691-82791, 82956-84890, 84890-85854,
  85855-86508 (skimmed or outline) and 86516-87225. That is about 7,150 lines. The second half by line count starts at 83648; I began at 83640, a block start.
- **Read in full, code and comments:** 83640-87230.
- **Read outside the range only to check a finding:** the resume and capture code (97745-97815, 98455-98545), the prepay call (97985-98075), the three wave
  loops' cache lines, `MazeNoNetManaPositiveCards`, `ObservedBreakpointFrame.h`, `MainSetupPayment.h`, parts of `ManaPayment.h`.
- **Not checked:** no game or test was run, so 6y-1 to 6y-4 have no reproduction. I did not compare `ApplyLogCastTargets` with the executor's target
  code line by line, and I did not look for reads of thread-local pins that `BpPrefixSnap` might miss beyond the line settings in 6y-9.
- **Left for the colleague:** everything before 83640.
