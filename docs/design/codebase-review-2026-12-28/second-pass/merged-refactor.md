# Refactoring: target structure and ordered steps

Read-only review of the snapshot in `build/scratch/review2/tree`. Nothing was compiled, run or changed. This page joins the
refactoring findings of the area reports, applies the checkers' corrections, and settles the places where two reviewers disagreed.
A third pass then read the parts of the three largest files that the second pass had only skimmed. Its 141 refactoring findings are
joined in here; those rows are marked **(3rd pass)**.

**How to read it**
- **Files:** TS = `src/ai/TurnSolver.cpp`, DP = `src/ai/DecisionProviders.cpp`, AI = `src/ai/AIEngine.cpp`, MP = `src/ai/ManaPayment.cpp`,
  MO = `src/ai/ManaOracle.cpp`, SE.h = `src/core/SpellEffects.h`, GE = `src/core/GameEngine.cpp`, EH = `src/core/EffectHandler.cpp`,
  GR = `src/runner/GoldFishRunner.cpp`, BR = `src/runner/BatchRunner.cpp`, EK = `src/analyzer/ExhaustiveKeep.cpp`,
  DR = `src/core/DamageReflection.h`, CD = `src/cards/CardDatabase.cpp`.
- **Source:** the report and item number, for example `mana-4` is item 4 of `out/mana.md`; the checker's note is in `out/mana.check.md`.
- **Play:** *same* = meant to be byte-identical. *may move* = needs an A/B and accepted ground truth. *same, then may move* = a first step
  that keeps play, and a separate second step that does not.
- **Lines:** the reviewers' estimates. "-" means removed, "moves" means relocated. None was measured by making the change.
- **Effort:** S = one small change, M = several sites or one careful landing, L = a project of several landings.
- **[unclear]** marks the two items the checkers could not settle (TurnSolver_cpp_3-12 and D1x-6). Every other item was confirmed or corrected.

- **Third-pass sources** use a short form: `T1x-2` is item 2 of `out3/TurnSolver_cpp_1x.md`, `D` stands for `DecisionProviders_cpp` and `S`
  for `SpellEffects_h`. The checker's notes are in `out3/<region>.check.md`.

## 1. Summary

1. **The main problem is rules written out two or more times and kept equal by comments.** The copies have already drifted in many places.
   Joining them is worth more than splitting files, because drift causes real bugs.
2. **The cheapest gains are two text moves:** give engine code a small provider header (item 1), and move the viewer's line checker out
   of `TurnSolver.cpp` (item 2). Together they cut rebuilds and create the internal header that later moves need.
3. **Remove before you move.** Worldfire alone has 77 switches for single boards, about 2,000 lines. Some of them branch the search on mana
   payment, which your 2026-12-16 ruling forbids.
4. **Do not cut `TurnSolver.cpp` by region.** Up to 1,327 local symbols cross such a cut. Move whole large functions, one per landing.
5. **None of this is urgent, and most of it conflicts with open branches.** Start only when landings slow down and no mulligan or
   value-leaf generation is running or paused, because every step changes the `HEAD:src` hash.
6. **Expected size:** adding up the reviewers' estimates gives roughly 8,000 to 10,000 engine lines removed, plus up to 12,000 in the
   unit tests. The third pass adds roughly 4,000 to 5,000 engine lines, spread over many small steps. The estimates overlap in places, so
   treat this as an order of magnitude.
7. **What the third pass changed (3rd pass).** It confirmed point 1 and found it at a smaller scale: the same loop, table or test written from twice to
   dozens of times. The main new entry is item 9, the pasted breakpoint and scoring sequences in the search. The sub-decision axes moved from item 9
   to item 11, and one table of activated-ability costs is new at item 12. The third pass also gives finer cut lines for the big functions (4.5).
8. **Most third-pass rows are small and keep play the same.** Do one when the code around it is already open. Few are worth a landing alone.

## 2. The top ten (each re-checked in the code for this page)

| # | What | Where | Lines | Play | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| 1 | Split `DecisionProviders.h`: access functions in one header, deck classes in another | `src/ai/DecisionProviders.h:358, 7561`; GR 75 | moves 1,300 | same | low | S | architecture-1 |
| 2 | Move the viewer line checker to `LineCheck.cpp` | TS 167521-172239 | moves 4,700 | same | low | S | architecture-3 |
| 3 | Give each area its own lever block | `src/ai/HeuristicArm.h:32, 1302` | moves 2,500 | same | medium | M | architecture-2 |
| 4 | Replace the Worldfire single-board rules | TS 43720-43992, 80597-80677, 107528-108148, 117298-117747; MP 14019-15078 | -2,000 | may move (Worldfire) | medium | L | six reports, section 4.1 |
| 5 | One helper for "a permanent dies or leaves" | SE.h 23874, 25372, 38706, 46270, 46448; GE 2541; DR 272 | -430 | same, then may move | low, then medium | M | SpellEffects_h_2-3, core_rest-7 |
| 6 | Share the turn-boundary and combat code between the real game and the rollout | GE 378-672, 1348-1447, 1938-2438; TS 99554-100783 | -480 | same, then may move | low to medium | S to M each | exec_vs_rollout-5, -7, -8, TurnSolver_cpp_7-9 |
| 7 | One field table for `Plan` and `Action`. A good first piece is the table of searched pins written after a plan is applied (3rd pass, section 4.4) | TS 16638, 36610, 36929, 37234, 37302, 38301, 38353, 127880, 128164, 132317; pins 173260-173342 | -700 over time | same | low to medium | M | TurnSolver_cpp_3-3; T12y-6 |
| 8 | Share the subset rules between the greedy solve and the enumerator. First lift the 420-line mana rescue out of the per-subset body (3rd pass) | TS 75268-75391, 105336-105468; also 74646-74816, 104158-104541; rescue 106392-106820 | up to -250, moves 430 | same | medium; rescue low | S, M, M-L; rescue M | TurnSolver_cpp_6-2, -8-7; T8x-3 |
| 9 | One body for the pasted search sequences: the inline breakpoint continuation (five copies) and the "apply, dedup, fight, search the tail, adopt" scorer (four copies) **(3rd pass)** | TS 92209, 93327, 93928, 94016, 94271; 151054-151249, 151753-151940, 152017-152079, 152141-152179 | -200 | same | low to medium | M each | T7x-5, T11x-3 |
| 10 | One body for casting and resolving a spell | AI 7607-8943; EH 336-1672; TS 90340-94700 | -2,100 | same, then may move | medium | L | exec_vs_rollout-2, -4, -6, ai_rest-6 |

**Next in line**

| # | What | Where | Lines | Play | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| 11 | Sub-decision axes: named filters, one expand helper, then one function per axis (was item 9) | TS 117247-127044 | -400, moves 9,000 | same | low to medium | M, then L | TurnSolver_cpp_9-4, -9-5, -9-11 |
| 12 | One table of activated abilities and their costs. It is now written three times in TS, with 32, 37 and 28 rows **(3rd pass)** | TS 7972, 40244, 59772, 7893-7895 | -70 to -120 | same | medium | M; the key change alone S | T1x-2, T3y-7, SpellEffects_h_4-7 |
| 13 | `BoundaryFan`: one counter type instead of seven hand-written ones, one probe guard, one struct for the pins **(3rd pass)** | TS 144399-145066, 145184-145375, 158876-158960 | -250 to -350 | same, then may move | medium | M to L | T10y-3 |
| 14 | One function for the land options a card gives. The hand copy and the library-top or exile copy disagree **(3rd pass)** | TS 130024-130128, 130155-130231; also 129800-129812, 129924-129943 | -80 | same, then may move | low | S-M | T9y-4 |

- **Item 12.** Key on the mode value instead of the row number; the "append LAST" rule then disappears. Keep the emitter's row order, because it is the
  order of the actions. Mark the modes that have their own emission blocks. Guard the enum with a count entry: it uses 56 of 64 bits, and
  the two assertions name single modes, so a mode past 63 would pass unseen.
  Today the first table never reports five modes (`TapSubtypeSteal`, `TransformSelf`, `SacNamedTutorPut`, `UntapLand`, `SacTutorTop`), so the
  "only new options" filter keeps too much. That is the safe direction; adding them is a separate change that may move play.
- **Item 13.** The counters differ in size reset, decline option and starting cover, so these must be parameters. Keep today's "last size" rule in the first step.
  Changing it is a bug fix and belongs in its own commit.
- **Item 14.** Every gap in the second copy is latent for current decks. The copies test in a different order, so step one is
  identical only if fetch, as-enters and shock cases are checked.

**What I re-checked**

| # | Seen in the code |
|---|---|
| 1 | Outside `DecisionProviders.cpp`, only GR names deck classes (four `dynamic_cast`s: 75, 107, 199, 209). Thirteen files include the header. |
| 2 | The block starts at 167521; the reported 167376 is inside a search memo function. `CheckLine` is called from four places, all in `main.cpp`. |
| 3 | `ValidateHeuristicArmNames` aborts when a slot has no name, and `BpEnumBuildKey` (TS 164587) compares the whole array for every key. Both must walk only used slots. |
| 4 | 77 `MTG_WF_*` and 10 `MTG_ORACLE_WF_*` names. The first block clones a plan with `tapmode_choice = 2`, so it is a search branch on payment. |
| 5 | Seven structs that hold a dead creature, in three files, with nearly the same fields. |
| 6 | Untap: 140 of 147 code lines match. End step: 29 of 34. Combat after the declaration: only 24 of 96, so it is the hardest. Exalted and firebreathing run in opposite orders (GE 2074 and 2078; TS 99669 and 99687). |
| 7 | The existing macro `SPSX_FIELDS` lacks `ascension_copy_count`, `browbeat_flip`, `kick_count` and `rec_s9d_seg`. |
| 8 | 44 of 61 code lines of the rule list match. I did not re-read the credit blocks. |
| 8, rescue | One lambda (106400) with four call sites: 106839, 106997, 107006, 107020. The comment above it says `MTG_EXEC_FEAS` is off by default; `EngineFlags.h:2088` reads it as on. |
| 9 | All five continuation copies run the same nine calls in the same order. Extra steps: a section label (two copies), the leftover merge, and an order scope. The Equipment copy calls `Finish` before the sink pop. The two small scorers match except for the dedup test and the probe counters. The breakpoint-wave copy lacks the `freshmode_choice` rule; that is harmless, because `best` starts at `max_turns + 1` and adoption is strict. |
| 10 | `CastSpellFromHand` has three production callers (AI 7459, 7535, 7555) and one in a function reported dead (7034). 28 test files name it. |
| 11 | 40 lines in 118965-122764 test the scry pin as part of a hand-written filter. I did not re-read the expand loops. |
| 12 | I recounted 32, 37 and 28 rows and 56 modes. The reports say the row order differs. **It does not:** shared rows are in the same order in all three tables. What differs is which rows exist, and so the row numbers. The second table has five modes the first lacks; the third lacks nine of the second's. |

## 3. Target structure

```
src/
  cards/      CardDatabase, CardAudits.cpp
  core/       GameState, GameEngine, GameLogger, Lever.h
    effects/  SpellEffects.h cut into ordered parts; cold resolvers in .cpp files
  policy/     DecisionProvider.h (interface), ProviderAccess.h (lookup and gates)
  ai/         Action.h, Plan.h, payment, combat, AIEngine
    levers/     one small header per area, LeverNames.cpp
    search/     TurnSolver, TurnSolverInternal.h, LineCheck, SearchDiagnostics,
                CollectActions, ApplyPlan, PlanAxes
    providers/  ProviderCommon, then one file per deck
  play/ cli/  the parts of main.cpp
  runner/ analyzer/
```

**Rules for the structure**
- Direction of includes: `core`, then `policy`, `ai`, `runner`, `analyzer`. `core` and `cards` still include each other
  (`CardDatabase.h` uses `core/Card.h`); that is harmless and can stay.
- Each rule has one body. Where two callers must differ, the difference is a named option, not a second copy.
- Deck policies stay separate. Share the scaffolding around your approved orders and buckets, never the rules themselves.
- **Not recommended:** many small interface classes (extra virtual calls), C++ modules, or a unity build (memory is the limit here).

### Where reviewers disagreed, and what I recommend

| Question | Recommendation |
|---|---|
| Which piece leaves `TurnSolver.cpp` first: exit reporters (TurnSolver_cpp_1-5), diagnostics (5-9) or the line checker (architecture-3)? | The line checker. It has the cleanest edge: nine imports, one export. Then the reporters and diagnostics together. |
| Move the reporters to an included `.inc` file? | No. It saves no compile time, and the flag registry and engine fingerprint do not read `.inc`. Use a `.cpp`. |
| Split a big function in place, or move it whole? | Remove settled switches and duplicates first. Then move it whole, then split it in its own file. Exceptions: the last four stages of `EnumeratePlansCoreOnBoard` can leave now, and so can its mana rescue (3rd pass), which is separate from the shared subset rules. |
| Replace long argument lists with a new `CastArgs` struct (style-4), or pass `Action` (TurnSolver_cpp_7-4)? | Pass `const Action&` and one mode argument. The 11 action calls differ in sacrifice, graveyard and restart arguments. |
| Make `GameState` inherit from new structs (runner_main-5, core_rest-9)? | For deck traits, no: its flags are packed by hand. Use a table of member pointers. For the pins, only if `sizeof(GameState)` does not change. |
| Move Worldfire payment rules behind a provider hook, or delete them? | Settle the searched payment variants first. A hook would only relocate a branch your ruling forbids. |
| Will four moves break the `core` and `ai` cycle (architecture-9)? | No. `SpellEffects.h` also needs about two dozen readers from `EngineFlags.h`. A fifth move is needed: a flags header in `core`. |

## 4. Ordered steps

Each step can stand alone. Stop after any step that costs speed.

| Step | What | Items | Needs first |
|---|---|---|---|
| 0 | Free the scripts from file paths; collect your decisions (section 6) | below | nothing |
| 1 | Cheap moves | 1, 2 and small exact duplicates (4.2) | a quiet window |
| 2 | Tests that compare the two worlds | exec_vs_rollout-10 (in the tests report) | nothing |
| 3 | Remove settled switches; Worldfire | 4 | your decisions |
| 4 | Lever blocks, `Action.h` and `Plan.h`, folder cycle | 3, architecture-8, -9 | step 1 |
| 5 | One rule, one body: deaths, turn boundary, field table, subset rules, search sequences, ability table, payment | 5, 6, 7, 8, 9, 12, 14, section 4.4 | step 2 |
| 6 | Provider files and header parts | architecture-5, -7 | step 4 |
| 7 | Spell casting and resolution | 10 | steps 2 and 5 |
| 8 | Move and split the big search functions | 11, 13, section 4.5 | steps 3 and 5 |

**Step 0 detail.** At least four checks read source files by path and would fail, or silently check less, after a move:
- `scripts/verify_deck.py:65-66`: the `viewer_wiring` gate reads only `src/main.cpp` and `tools/play/index.html`. It would fail for many decks
  if either file is split or a panel function is renamed. **The main.cpp half was not in any report.**
- `test/check_plan_sig_lockstep.py`, `scripts/provider_audit.py` and `scripts/deck_compare.py` read `TurnSolver.cpp` or `DecisionProviders.*`.

**How to prove a step.** For a header move, compare the SHA-256 of `mtg` before and after; an equal hash is likely but not certain, and a
different one must be explained. For a move between `.cpp` files, run full smoke and compare instruction counts with `MTG_PGO=0` on
both sides. Release has no cross-file optimisation, so a hot helper can lose inlining.

**How to spare other sessions.** Write each large move as a script that finds code by function name. A branch owner can then run the same
script on the branch instead of resolving conflicts by hand.

### 4.1 Worldfire: one plan for six reports

| Part | Where | Do this | Source |
|---|---|---|---|
| Readers | 77 names; 40 readers at TS 43724-43925 | Fold them into about five group switches, one per mechanism. Add the groups to `HeuristicArm.h`, since none can be set per job today. Same play, effort S-M. | flags_b-9, TurnSolver_cpp_4-1 |
| Searched payment variants | TS 117298-117747, 88243-88247 | State the need as payer input (colours to keep for visible later spells). Then drop the blocks one by one. | TurnSolver_cpp_9-1 |
| Payer and oracle rules | MP 14019-14777, 14788-15078, 18372-18545; MO 2780-2826, 5741-5953 | Move only the blocks with no searched variant behind them to one provider hook. Test each rule off later. | mana-2 |
| Prepay rules | TS 80597-80677 | Move three rules to a provider hook now (80 lines). A general rule can replace them later. | TurnSolver_cpp_6-1 |
| Cast-order shapes | TS 107528-108148 (21 switches, about 700 lines) | Use the existing `WantsCastOrderingSearch` and `CastOrderingCandidates` hooks. No new hook is needed. | TurnSolver_cpp_8-1 |

- **Little play is at stake in the records the checkers read.** One order switch moved the shipped average from 4.2066 to 4.2064. The others
  they read moved no win turn; their benefit was fewer payment-oracle reports, which will come back when the rules go.
- **Expect work on the order rule.** Broader versions were tried before and narrowed, because they added new oracle reports.
- `test/unit/test_worldfire.cpp` pins many of these rules and must be rewritten with them. Ask the owner of any active Worldfire work first.

### 4.2 Small exact duplicates: cheap, same play, low risk

| What | Where | Lines | Effort | Source |
|---|---|---|---|---|
| Duplicate-census block pasted twice in the hot loop (re-checked: 117 identical code lines) | TS 161118-161256, 161408-161546 | -115 | S | TurnSolver_cpp_12-3 |
| Breakpoint snapshot pasted twice (re-checked: 27 identical lines) | TS 98469-98495, 98516-98542, 97757-97800 | -25 to -45 | S | TurnSolver_cpp_7-5 |
| Skipped-candidate reset copied five times; two copies omit `g_bp_demoted_last` (re-checked). Then split the 1,200-line loop | TS 160566-161767 | small | S, then M | TurnSolver_cpp_12-2 |
| Copied blocks inside single functions. The route index needs its own variable, because the sign of `route_win_j` controls behaviour | TS 73813, 74544, 80988, 79126, 79148 | -100 | S | TurnSolver_cpp_6-9 |
| The 13-part order-search test, written twice | TS 17558-17571, 18004-18016 | -25, later -120 | S | TurnSolver_cpp_1-4 |
| Four scans of the same odometer | TS 33444-33582 | -50 | S | TurnSolver_cpp_3-10 |
| Four matchers in the line checker | TS 168384-168543 | -50 | S | TurnSolver_cpp_12-13 |
| The rule for which leaf a node uses, three times | TS 148385, 148484, 148827 | small | S | TurnSolver_cpp_11-14 |
| `CanAttackFull` and `HasHasteFromLords` | SE.h 11103-11148, 10904-10942 | -20 | S | SpellEffects_h_1-3 |
| `CrackleHitExtraTargets` repeats `CrackleApplyTargets` | SE.h 54892-54991 | -30 | S | SpellEffects_h_4-10 |
| Combo-off payability check. There are four copies, and the source may be tapped only on the trial copy | SE.h 43595, 43961, 44075, 44500 | -45, 3 flags | S | SpellEffects_h_3-2 |
| `EquipRouteApply` asks for the verdict twice | DP 62876-62903 | -6 | S | DecisionProviders_cpp_5-9 |
| "Count this cast": 10 sites, 7 with the full block. The pump-then-Swords redirect skips the count (3rd pass, SE.h 71163); Anti-Lifegain holds no card that counts spells, so it is latent | AI 8813; EH 1879; SE.h 20053, 31011, 34490, 34538; TS 91481, 94711; MP 10335, 10406 | -60 | S | exec_vs_rollout-11, S5y-7 |
| **Two groups found by several readers (3rd pass):** | | | | |
| "Is this permanent a mana source?", written about 36 times. About ten sites can call the existing `IsBaselineManaSource`; about 13 fit a new `IsLiveManaSource`; about 11 keep land and creature tests apart. 14 sites use the wide `IsLand()` form, which also counts fetch lands | SE.h 42322, 42814-43322, 53083, 59003, 59433, 59492, 59791, 70914; `SpellEffects.cpp:4054, 5687`; MP 1188, 2299; TS 10127, 25551 | -25 to -30 | M | S4y-4, S3y-5, S5x-8 |
| "Definition of this action, or look it up by name": one `ActionDef` helper beside `Action`, applied by script. `ActionCastDef` exists (`TurnSolver.h:1198`), and DP holds six private copies of it. Also item E16 of the inefficiency page | TS about 245 lines; DP 74 lines | 320 touched | S | T3x-6, T8y-11, D3y-6 |

**Small duplicates in TurnSolver.cpp (3rd pass).** All keep play the same, with low risk, unless the row says otherwise.

| What | Where | Lines | Effort | Source |
|---|---|---|---|---|
| "For each source this solve newly tapped", nine loops. Keep the small differences as conditions in the callback | TS 81366, 82188, 83066, 83266, 83397, 83494, 83552, 83643, 83740 | -45 | S | T6x-6, T6y-10 |
| Five filtered copies of the action list before the trailing pass: one predicate, land-search mask first | TS 98112-98163 | -30 | S | T7y-5 |
| Arming the deferred re-solve, 15 places. Site 93792 differs on purpose | TS 92191, 92415, 92923, 93773, 93792, 93864, 94004, 94297 and seven more | -25 | S, then M | T7x-6 |
| The copy a resolved spell leaves behind, nine times. Two of the switches must stay | TS 93289, 94469-94563 | -30 | S | T7x-9 |
| Ten hand-written skip endings (three differ) and three counter resets | TS 150553-150811, 151315, 151326, 151432, 151566 | -50 | S | T11x-4 |
| Completeness test, disagreement printout and store step in two caches. Needs a template or callbacks | TS 152361-152565, 152578 | under -60 | S-M | T11x-6 |
| Early-exit store and value record, three copies | TS 151679-151711 | -10 | S | T11x-9 |
| `ObservedResolutionContext` and `ObservedNativeBreakpointContext` share 79 of 85 code lines. Carry over the `g_line_opens_unseen` test | TS 137752-137950 | -80 | S | T10x-4 |
| Action interning in two list compactors. One starts from the existing pool, the other from empty; keep that explicit | TS 133678-133793 | -25 | S | T10x-8 |
| "Choose N bodies from classes" recursion, twice; delete the settled `MTG_STEAL_REC_PRUNE` | TS 47877-47913, 48023-48069 | -35 | S | T4x-8 |
| Two reveal-cost walks | TS 12398-12563 | -45 | S | T1y-7 |
| Metalcraft reducer scan, five loops. Share only the threshold helper; the artifact counts differ | TS 11049, 11225, 11803, 34007, 104474 | -30 | S | T1y-8 |
| Five "mask one field, find the base plan" loops and `EtbcFold::Build`. Keep the in-place masking | TS 37684-37793, 42520-42611, 42803-42842 | -110 | M | T3y-5 |
| Quake, Pyrohemia and replicate prunes. Their flags stay | TS 110849-111127 | -60 | S | T8y-5 |
| Same-turn cost reducers, four lists that have drifted. Latent today; the mana-gate pair also omits the Buyback and anvil discounts | TS 68783-69098, 71626; gains 68830, 69049 | -80 | M | T5y-3 |
| Rank, keep, plan-space and "never resolves" helpers | TS 67430-68028, 71638, 65998-66357 | -60 | S | T5y-6 |
| Dies-tuck and legend-keep passes. The helper must allow one twin as well as two | TS 64421-64531 | -35 | S | T5x-13 |
| Three passes that apply lead activations | TS 18433-18503 | -25 | S | T2x-10 |
| Equip dependency checks, four copies. Keep the slow one for verify mode | TS 34406-34423, 34501-34684 | -30 | S | T3x-7 |
| Stranded-attach clauses written for hand and for board | TS 29609-29741 | -15 | S | T3x-8 |
| "Cards another action names", collected four ways. The creature-Aura fold misses soulbond and blink pins (latent) | TS 32922, 33072, 33175, 33367 | -25 | S | T3x-5 |
| Idle base plan, built by four axes. The pass itself stays | TS 124162, 124225, 124378, 124567 | -20 | S | T9x-10 |
| Landfall target classes, counted twice | TS 120846-120882, 125368-125408 | -35 | S | T9y-10 |
| Four duplicated blocks: Aura host, planned Equip, restricted mana, find-permanent. Keep the listed differences as parameters | TS 23898-24333, 24783-24922, 25082-25134 | not totalled | M | T2y-5 |
| Leftovers: twin creature test, definition fill-in, `MTG_STRANDED_STATS` (50 lines, no reader outside the file) | TS 20691, 21478, 17759, 17982, 18051, 19832, 22159-22188 | -65 | S | T2x-12 |
| Unused parameter, a silently ignored limit, duplicated clause tests. Do **not** merge the two Surgical builds: candidates can be added between them | TS 30840, 31024, 31180, 31444, 31508 | small | S | T3x-11 |
| Spell draw, face damage, Remand log, first opposing creature. Draw-X does not log, so the helper needs an argument. **Two rare rule gaps:** modal draw from an empty library, and X-spell or modal damage not recorded as noncombat | TS 92246, 92286, 92425, 92536, 92750, 93203, 93697, 93709 | not totalled | S-M | T7x-10 |
| Six short blocks, and one branch that cannot run (`burst_left` is only 0 or -1) | TS 84119-84524, 84828, 85453, 86405, 86785, 86997 | small | S | T6y-10 |
| Seven groups of near-duplicates in the enumerator set-up | TS 101734, 102881, 103078, 105681-106303 | not totalled | S-M | T8x-9 |
| Leftovers and Garth blocks in the human walk; retire the adopted `MTG_GARTH_ORDERED` (also MP 5280 and five other TS sites) | TS 95721, 95785, 95869, 95941, 97741 | -35 | S | T7y-9 |
| Key mixes, scope tests, bool guards and scans in the boundary code. Two of the 13 scope tests differ | TS 140422-140518, 143860-144903 | small | S | T10y-10 |
| A cut-off test that is always true, with a wrong comment | TS 158918-158932 | small | S | T11y-13 |

**Small duplicates in SpellEffects.h (3rd pass).** Same terms.

| What | Where | Lines | Effort | Source |
|---|---|---|---|---|
| Five hand-written draws in attack triggers. They also miss the game log, so the play digests of those decks change once | SE.h 32181, 32202, 32231, 33007, 35954; helper 35797 | -30 | S | S3x-7 |
| Until-end-of-turn reset, three loops. The end-step copy misses three fields (latent) | SE.h 58241; GE 2371; TS 100142 | -25 | S | S4y-2 |
| Food, Clue, Blood and Treasure makers. Only Food honours token doubling. First step keeps the differences; the second may move play | SE.h 13405, 39654, 45140, 45164 | -45 | S | S4x-4 |
| Seven pairs: land-play draws, punishers, permanent damage, Swamp count, reveal walks, equip checks, prompts | SE.h 16285-16338, 16673, 16713, 18538, 18626, 19114, 20312, 21478, 21757, 22035, 22054, 22258 | under -110 | S-M | S2x-7 |
| Pinned-target and subtype loops in `PermAbilitySourceLive`; it also builds and orders a full list only to test for empty | SE.h 48545-49080; TS 8025, 40310 | -50 | S | S4y-5 |
| Tap, untap, label and pay-scope loops for convoke and madness. Extend `CreatureAbilityPayScope` (56454) | SE.h 30442-30643, 30902, 31043-31147 | -50 | S-M | S3x-10 |
| Fold targets into classes and order them, seven sites. The key and `mix_doom` stay as options | SE.h 25107, 25629, 14263, 26604, 45330, 65403, 71701 | under -70 | M | S2y-5 |
| Six "reveal until" walks. The two inline Treasure Hunt loops do not fit | SE.h 16284, 16307, 16338, 71957, 72219, 72241 | -30 | S | S5y-9 |
| Animate a land, scry watchers, attached Auras, one hand-written cost sum. The unpinned scry branch keeps pointers that could dangle (latent) | SE.h 71332, 71389, 72356, 72423-72490, 73042 | -40 | S | S5y-10 |
| Put-back view, look-owner scope, Elemental land, double lookups | SE.h 62423, 62662, 63559, 65025-65084, 71327, 71391 | -45 | S | S5x-10 |
| Colour switch, grant loading, colour lists, an unused parameter | SE.h 53024, 53113, 53160, 53177, 58355, 58728-58798 | -50 | S | S4y-10 |
| Random mixer (use `CoinFlipMix`; the coin flip keeps its own salt), reshuffle choice, four counter puts | SE.h 3352-3428, 4223, 5595, 5761-6091, 23020, 28292, 39681; `SpellEffects.cpp:725` | -45 | S | S1x-11 |
| Four identical two-letter pin parsers and two variants | SE.h 16744, 25682, 25768, 26356, 28609, 69546 | -35 | S | S2y-7 |
| Phenax mill repeats `MillPlayerLibrary`. The rad mill fires no graveyard trigger (latent) | SE.h 35268, 37248-37280 | -15 | S | S3x-9 |
| Two identical readiness functions, two ping tests, the champion test, name walks | SE.h 45373, 45409, 45901, 48237, 47980, 48006, 46873, 47893 | not totalled | S | S4x-11 |
| Two restricted-float tests that differ only in a site number | SE.h 58479, 58637-58672 | -12 | S | S4y-9 |
| Xenagos and Athreos target choice | SE.h 8512-8575 | -15 | S | S1y-9 |
| Five control changes clear different fields | SE.h 21061, 26100, 50301, 64577, 64598 | -15 | S | S2y-8 |
| `DiscardDamageTargetClasses`: keep its own key, add the pairing test and an early exit | SE.h 28582-28623 | -10 | S | S2y-6 |

### 4.3 Structure of headers and files

| What | Where | Lines | Play | Risk | Effort | Source |
|---|---|---|---|---|---|---|
| Move `Action` and `Plan` out of `TurnSolver.h`. `PhasePlan`, `ObservedContinuation` and `ObservedPhase` must go too, or `AIEngine.h` still needs the old header | `src/ai/TurnSolver.h:102, 1543, 1593`; `src/ai/AIEngine.h:438-445` | moves 2,100 | same | low | M | architecture-8 |
| Break the folder cycle (five moves, not four) | `UpkeepPriority.h:3`, `OpponentDeck.h:23`, `DamageEvents.h:63`, `GameLogger.h:3`, SE.h 31 | small | same | low | S each | architecture-9 |
| One file per deck. First a common file for about 120 shared helpers, then Cyclone, Maze's End, Shades, Blood Sun, Fungus and seven more | DP, first group about 16,000 lines | moves 16,000 | same | low to medium | M, then S per deck | architecture-5 |
| Cut `SpellEffects.h` into ordered parts; then move single-user functions, with their helpers, to their user | SE.h (73,845 lines) | moves all | same | low; many conflicts | M | architecture-7 |
| Move cold resolvers and diagnostics to `.cpp` | SE.h 62600-69994, 73535-73845 | moves 5,000 | same | low | M-L | SpellEffects_h_5-6 |
| Move the blink-loop and untap-loop executors | SE.h 44308-45133, 51268-52460, 56519-57890 | moves 3,400 | same | low to medium | M | SpellEffects_h_4-8 |
| Move the opponent's land turn and four other blocks | SE.h 80-1176, 1768-2395, 3758-4425, 6706-11150 | first: 660 | same | inlining | M | SpellEffects_h_1-19 |
| Move large bodies out of four other headers. `OpponentDeckPool.h` first, since it is only data | `OpponentDeckPool.h`, `LandSearch.h`, `DamageReflection.h`, `UpkeepPriority.h` | moves 4,000 | same | inlining | S, then M | core_rest-4 |
| Split `main.cpp` by mode; `Scenario` and `CastOrderReport` first. **Fix the `viewer_wiring` gate in the same commit** | `src/main.cpp` | moves 14,000 | same | low | M | runner_main-10 |
| Split `ManaOracle.cpp` into the tables that play uses and the audit. The viewer also calls the audit | MO | moves 8,000 | same | low | M | mana-10 |
| Move the payment memo and census (555 lines) and the walk cuts (535 lines) out of `TurnSolver.cpp` **(3rd pass)**. Keep the walk cuts in a header: a lost inline once cost 0.2% of instructions. Splitting `ComputeAvailableColors` gains little | TS 13018-13572, 11151-11685, 10111-10328 | moves 1,090 | same | low | M | T1y-12 |
| Move the 587-line viewer block out of `CapGroupsBySituationalRank`. Three viewer branches after it cannot run; delete them first **(3rd pass)** | TS 67316-67902; dead 67913, 67932, 67981-67993 | -25, moves 700 | same | low | S, then M | T5y-4 |
| Move `ShouldConsiderDig` to the Treasure Hunt provider. Fluctuator then tests two lands directly **(3rd pass)** | SE.h 61070-61120; DP 15847, 45647 | moves 51 | same | low | S | S5x-9 |
| Move Mill's Hedron Crab card list to its provider, and leave the block early when no Crab matters **(3rd pass)** | TS 120983-121137 | moves 90 | same | low | M; early exit S | T9x-4 |

### 4.4 One rule, one body

**Real game and rollout**

| What | Note | Lines | Play | Effort | Source |
|---|---|---|---|---|---|
| Untap, end step, opponent's turn, cleanup | Two or three helpers for untap, not one. The opponent's-turn copies also differ in response windows and logging | -260 | same | S, then M | exec_vs_rollout-8, TurnSolver_cpp_7-9 |
| Upkeep | Two differences to settle: the echo payment pre-check, and stopping when our own Shrine kills us. Wait for the Shrines branch | -120 | same; the fixes may move | M | exec_vs_rollout-7 |
| Combat after the declaration | Three real differences. Fix the exalted and firebreathing order first, alone | -100, not -200 | same, then may move | M | exec_vs_rollout-5 |
| Firebreathing decision | Do it together with combat | -35 | same | S | exec_vs_rollout-12 |
| Creature entry from a spell | Take the order of `apply_one` and the copy rule of `EffectHandler` | -110 | same for main-phase casts | M | exec_vs_rollout-4 |
| Spell resolution, effect by effect | No instant or sorcery sets two of the 45 effect parameters scanned, so the `else if` hazard is only for new cards | -700 | same, step by step | L | exec_vs_rollout-2 |
| `CastSpellFromHand` | Needs 28 test files moved first. Do it last | -1,300 | may move | L | ai_rest-6, exec_vs_rollout-6 |
| The 27 pins cleared at untap | Group them in a struct. Assigning `{}` can free vector storage that `clear()` keeps, on a hot path | small | same | M | core_rest-9 |
| Put a creature onto the battlefield **(3rd pass)** | Finale and `DeployCreatureFromHand` can use the shared put (SE.h 18789, 14 callers). It does not run the legend rule, so callers keep that. Two hand-built entrants skip the legend rule and the toughness check. SE.h 20279, 27720, 27885, 44558, 44678, 44786, 46900, 47017 | -85 | same for current lists | S-M | S4x-7, S2y-9 |
| Hand cycling, three copies **(3rd pass)** | Two copies do not skip staged cards (latent). TS 94926, 96243, 98879 | -80 | same, except that case | M | T7y-6 |

**Deaths and damage**

| What | Note | Lines | Play | Effort | Source |
|---|---|---|---|---|---|
| Leave and death helper (item 5) | First convert the sites that already fire all triggers. The shared code must keep watcher order, single or repeated passes, and the Unearth order as options. Same project as `rules.md` item 2 | -430 | same, then may move | M | SpellEffects_h_2-3, core_rest-7 |
| First small steps for it **(3rd pass)** | Toxic Deluge's sweep is the general death loop plus one watcher block (SE.h 46448-46503). Dragonstorm's self-bounce is an old copy of `ReturnPermanentToOwnersHand` (16402). Depleted lands and noncreature Sagas skip the sacrifice watchers and revolt (71061, 65004; latent). `SacrificeLandAt` has the same raw graveyard push, so do not use it as the model | -70 | same today | S each | S4x-8, S2x-4, S5x-5, S2x-14 |
| Damage or life loss to the opponent | About 48 copies in four files, `Combat.cpp` included. Two of the listed sites (34132, 39572) do not fit | -180 | same, then may move | M | SpellEffects_h_3-1, SpellEffects_h_1-8 |

**Search**

| What | Note | Lines | Play | Effort | Source |
|---|---|---|---|---|---|
| Subset facts and rules (item 8) | Start with the `any_*` scans and a `ClearPlanLand` helper. The checker found no unexplained difference in the rule list | -250 at most | same | S, M, M-L | TurnSolver_cpp_6-2, TurnSolver_cpp_8-7 |
| Vampires subset rules, fast and slow copy (TS 22782-23686) | A unit test already compares the copies. This was 29% of a Vampires game before its cache, so count instructions | -220 | same | M-L | TurnSolver_cpp_2-4 |
| Sacrifice rules, fast and slow copy (TS 27708-28620) | Retire `MTG_SAC_FODDER_RESERVE` first; the slow copy serves its off side | -350 | same | M | TurnSolver_cpp_2-5 |
| Eight executor crossing nodes (TS 145587-146500) and `BoundaryFan`'s ten bools (TS 144404) | Use bit flags, not a plain enum: TS 158990 sets two at once. This is part 1 of style-4 | -250 | same | M | TurnSolver_cpp_11-3, style-4 |
| Boundary pins copied by hand (TS 148157-148302) | One `BoundaryPins` struct, also used by the reset list and `RecordOnState` | small | same | M | TurnSolver_cpp_11-9 |
| Second-main search loop (TS 147505-148245) | Five copies, counting the single-main tail | not estimated | same | M | TurnSolver_cpp_11-4 |
| Main-1 and main-2 memo hosts (TS 132542-133053) | Carry each difference as a named trait | -150 | same | M | TurnSolver_cpp_10-1 |
| `SimulateToEnd` (TS 139520-140087) | Name the different "clean answer" tests. Do not merge them; they differ on purpose | moves 230 | same | M | TurnSolver_cpp_10-2 |
| Apply-then-score sequence, four copies (TS 161044-162337) | Joining them keeps play. Searching the missing boundary choices is a separate decision for you | -130 first | same; the fix may move | M | TurnSolver_cpp_12-10 |
| Seven "save best, try, restore" copies (TS 76603-77083) | Do **not** add the "missing" life test; our own death is already handled elsewhere | -90 | same | S-M | TurnSolver_cpp_6-3 |
| Search sequences (item 9) **(3rd pass)** | Continuation: one helper with an optional merge step; its scope must end after the pop and `Finish`. Scorer: first lift the win record (seven copies) and the adopt step (five), then merge the two small scorers, then the wave copy with its prefix cache outside. Using the twin dedup for the Revelation waves is a separate play change | -200 | same | M each | T7x-5, T11x-3 |
| Rows for the field table (item 7) **(3rd pass)** | One `POST_APPLY_PINS` list replaces about 14 hand-written places per pin. Start with the dump and difference reports; keep each key's own tag and order. Four class builders add different fields to `ActionFoldSig`: decide each field once. The Remand reset (24 fields) belongs beside the field declarations | -270 | same if key tags stay | M, M, S | T12y-6, T3x-4, T5x-9 |
| Per-game cache list **(3rd pass)** | One table for the members, swap, digest and per-game clear. First settle two caches that are cleared but not swapped: `atkrel::Memo` and `repeatabort::t_mem`. TS 173928-174076, 174292, 135712-135795 | -60 | same | S-M | T12y-7 |
| Duplicate-source rejection rule, fast and slow copy **(3rd pass)** | Share one lambda only. The slow loop is **not** a leftover: it runs for the first eight calls of every enumeration. TS 27202-27467 | not re-estimated | same | S | T2y-2 |
| Lazy plan lists: three ways to unpack **(3rd pass)** | Keep today's kind list, or cache admission changes. Replace the hard-coded 10 with a kind count. TS 6322-6372, 6480-6518, 6690-6712 | -40 | same | S-M | T1x-7 |
| Lazy plan lists: old exact-price code **(3rd pass)** | Delete the switch and the two old price functions. Leave the deep copies: `InternLast` and `copy_price_exact` also serve the shipped price. TS 131586, 132447-132526, 133621, 133830 | -60 | same | S | T10x-5 |
| Attack-trigger projections, five twins **(3rd pass)** | Awakener measures attackers after its trigger; Raubahn and Awakener already pass `live=false`. Add `RevealLogPause` to Bruna's swap and Primeval Titan's search first. TS 18358-18733 | -80 | same with one trigger live | M | T2x-6 |
| Label scoring loop, four copies **(3rd pass)** | Also remove the unsound `MTG_LABEL_LADDER=0`. Four test scripts set the flag. TS 158103-158357 | -100 | same | M | T11y-9 |

**Payment**

| What | Note | Lines | Play | Effort | Source |
|---|---|---|---|---|---|
| One payment snapshot | Needs a compact and a full mode, since some snapshots undo successful payments. The prepay copies differ on floating mana | -190 | same | M | mana-4, TurnSolver_cpp_6-4 |
| More sites for it **(3rd pass)** | TS 82527-82588, 82712, 82967-83023, 83088-83163, 83233. Options needed: floating mana and energy | -45 | same | S-M | T6x-9 |
| Line payment settings seeded by hand, six places **(3rd pass)** | TS 14324, 15459, 17717, 84625, 88265; `MainSetupPayment.h:27`. Do the shared seeding first. Letting `BpPrefixSnap` carry the same struct may move budgeted play | -40 | same, then may move | S-M | T6y-9 |
| Exact-cost sums **(3rd pass)** | The two joint payments share one bill builder; keep four switch differences as options. Three adders treat hybrid, snow and X pips differently, and the six-pip limit is documented as conservative. TS 24758, 25292, 28681, 85584, 85819, 86099. Do it with "Cast cost and cost scaling" below | -75 | same | S | T6y-8, T2y-6, T8x-9 |
| Same-line discounts **(3rd pass)** | Reducers use the action order, affinity uses `CastOrderRank`. The credits copy the enumerator's prices, so check the enumerator first. The effect on play is inferred, not shown. TS 80951-81044, 82384, 83134-83179 | -30 | may move | M | T6x-12 |
| "Available mana plus float" **(3rd pass)** | 44 copies, but 25 start from a per-call cache that saves 1-2% of a game. A plain helper would undo that, so convert only the other sites. TS 39755-40907 | well under -80 | same | S-M | T3y-6 |
| One pool of scratch boards | Start from `PayScratch` (TS 1531). Put the first review's "do not copy libraries" fix here | -60 | same | S | mana-6 |
| One struct for 14 line-context globals (`src/ai/ManaPayment.h:951, 1130-1470`) | Good preparation for the first review's shared payment step | -150 | same if partial bindings are kept | M | mana-8 |
| Payment walk of 860 lines (TS 15395-16254) | `fail_at` must survive; the EDF rule reads it | moves 700 | same | M | TurnSolver_cpp_2-9 |
| List of plays the walk can model, five copies | Classify each action once | -60 | same | S-M | TurnSolver_cpp_2-10 |
| Cast cost and cost scaling (TS 45413, 59416, 61741, 61764, 61820, 62842; SE.h 43779) | One function each. Adding or scaling costs drops hybrid pips in several copies | -150 | same; differences found are bugs | M | TurnSolver_cpp_4-11, TurnSolver_cpp_5-10 |
| Available-mana loop, three copies (TS 4083; MP 8732, 8776) | Needs more than three options; the attacker test must stay before graveyard fuel is spent | -70 | same | S-M | TurnSolver_cpp_1-11 |
| `PaymentDeferralDP` and `PaymentDamageFloor` (SE.h 70437-70756) | The copy was made for speed, so time the change | -85 | same | M | SpellEffects_h_5-7 |
| `SpendFloatingTowardCost`, 433 lines (SE.h 60045) | Every payment goes through it | -50 | same | M | SpellEffects_h_5-9 |
| The two largest payer functions (MP 1783-4649, 13998-15349) | Do this last. It is the hottest code in the engine | moves | same | L | mana-12 |

### 4.5 The big functions, after the removals

| Function | Size | First step | Risk | Effort | Source |
|---|---|---|---|---|---|
| `CollectActions` (TS 50581) | 16,063 | One shared context struct, then one block per action family. Emission order must not change. Both halves have named cuts | low per block | L | TurnSolver_cpp_4-8, TurnSolver_cpp_5-5, architecture-6 |
| Action set-up inside it | 160 sites, plus about 70 for abilities | `MakeHandCast`, `MakeSourceAction`, `MakeAbility`. About -600 lines | low | M | TurnSolver_cpp_4-9, TurnSolver_cpp_5-14 |
| `ApplyPlanDirectBody` (TS 87945) | 11,340 | Frame struct, then pass `Action`. Keep every scope object in the outer function; their order matters | medium | L | TurnSolver_cpp_7-4 |
| `AppendSubdecisionAxes` (TS 117247) | 9,798 | Named filters, expand helper, then one function per axis. The combat axes omit `tutor_choice` on purpose. Loam lacks the early exit of its twins | low to medium | L | TurnSolver_cpp_9-4, TurnSolver_cpp_9-5, TurnSolver_cpp_9-11 |
| `EnumeratePlansCoreOnBoard` (TS 104073) | 7,885 | Take out dedup, top-K, reports and order expansion (109680-111955). Leave the hot body until item 8 is done | low, then high | M, then L | TurnSolver_cpp_8-6 |
| `SolveUncachedBody`, `BatchPrepayMainCasts` (TS 74495, 80455) | 3,631 and 3,329 | After item 8 and the payment snapshot | medium | L | TurnSolver_cpp_6-5 |
| `CheckLineExact` (TS 168712) | 3,528 | One table for 36 verb lists; `sacout` keeps its own rule. Viewer only | low | M | TurnSolver_cpp_12-4 |
| `MainPreparationPlans` (TS 134344) | 1,031 | Take out the 190-line census dump. `StepOnce` fits three of the four sites | low | S, then L | TurnSolver_cpp_10-8 |
| `RunExhaustiveKeep` (EK 2061) | 5,003 | Move replay, bench and retention check (636 lines). Alias set-up and monitor run in normal generations, so move them separately | low | M | analyzer-11 |
| `TakeTurn`, `BottomCards` (AI 4611, 2790) | 2,073 and 824 | Take out the human segment and the depth-0 runner | medium | M-L | ai_rest-7 |
| `RunManifest` (BR 1486) | 1,715 | One record per game, one finish function. Keep `MTG_BATCH_STATE_DUMP` | low | M | runner_main-9 |

**Finer cuts from the third pass (3rd pass).** All keep play the same unless noted. Sizes marked "moves" are not savings.

| Function | Cut or shared helper | Lines | Risk | Effort | Source |
|---|---|---|---|---|---|
| `CollectActions`, hand loop (TS 50796-50853) | Costs are stamped in a destructor that can throw. Turn the loop body (about 240 `continue`s) into `EmitHandCasts` and stamp after the call | 60 touched | low to medium | M | T4x-5 |
| Same, cast branches (TS 51514-56008) | Build the base `Action` once per card and move cost and score out of the target loops. Four functions: X spells, tutors, solo tricks, riders. **Clone and Champion casts leave `is_noncreature` true**, which bills them to the wrong pool; no current deck is affected | not totalled | low | M | T4y-9 |
| Same, post-passes (TS 65061-66086) | About 14 passes share one shape. One mask of present parameters, `ReplaceWithVariants`, `EraseIndices`. Gain is less code, not time. Overlaps E14 of the inefficiency page | -120 | low | M | T5x-3 |
| Same, condemnation filter (TS 50987-51217) | 145 of 231 lines are tracing, and the trace copies of the gate already disagree with the real one. One function that returns a reason | -60, moves 170 | low; hot path | M | T4x-4 |
| `EvalCard` (TS 20904-21395) | Split along its early returns; one "attacks left" helper. Delete `MTG_EVAL_CAST_TOKENS` first | moves 490 | low | M | T2x-9 |
| `CollectActivationKeys` (TS 40120-40717) | Eight groups that share only `total_cache` | moves 600 | low | M | T3y-8 |
| `ApplyPlanDirectBody`, land drop (TS 88672-88936, 90176-90248) | `LandDropSpec` and `DeferredDrop` instead of 14 loose locals. A good first piece of the frame | -40 | low | M | T7x-7 |
| Same, `ActivatePermAbility` (TS 96750-97196) | Four parts. **Two calls still use `a.sac_source_id` instead of the resolved id** (96939, 97166); fix them on the way | not estimated | low | M | T7y-8 |
| `AppendSubdecisionAxes`, extort (TS 123527-124003) | Four functions. The third tutor test also accepts draws and loyalty abilities; keep that outside the helper. The split was not traced | -20, moves 450 | low | M | T9x-9 |
| Same, Athreos and Xenagos (TS 122124, 124396) | One helper. Pass whose creatures count and the phase test, or play changes | -55 | low | S | T9x-7 |
| `EnumeratePlansWithLandUncachedBody` (TS 129131-130950) | 1,820 lines, seven cuts. The cuts were not each checked for shared variables | moves 1,500 | low | M-L | T9y-6 |
| Same, checkland after a fetch (TS 130540-130620) | Mill-only card names and a second full enumeration. Use card parameters. Opening it to other decks may move play | moves 75 | medium | M | T9y-5 |
| `EnumerateMainPlans`, combo-off gate (TS 162858-163254, 97771-97787) | Move 400 lines out; one struct for the pins now copied by hand | -50 | low | M | T12x-7 |
| `BpDeriveContinuationList` (TS 165192-166058) | Derive, filter, rank, pack; merge the two filter loops | not estimated | low to medium | M | T12x-8 |
| `CheckLineExact`, questions (TS 169592-170543) | Move 950 lines out. Keep the signature strings exactly. Do it with TurnSolver_cpp_12-4. Viewer only | -60 | low | M | T12y-8 |
| Same, payment walks (TS 171280, 171628, 171658, 171784, 172057) | Four walks that disagree; one `LineWalk`. Some verdicts will change, which is the aim. The retry also ignores in-line reducers. The missing source tap alone is S. Viewer only | -150 | medium | M | T12y-3 |
| `BoardActivationIllegalReason` (TS 167862-168099) | A table for 13 identical tests. Viewer only | -90 | low | S | T12x-10 |
| `PositionedLandTwinIndex` (TS 172391-172425) | Leave it, or drop the filter at the cost of more plan applies. Do **not** use `Action::operator==`: true twins would stop folding. Viewer only | -35 | low | S | T12y-9 |
| `SolveWithLookahead`, `FullSearchLine` (TS 159269-159695, 155284-155333) | Six natural cuts. Check the clone-safety scripts first | moves | low | M | T11y-16 |
| `p18::Knobs` (TS 142336-142617) | Named presets instead of switches read from the deck path. Some tags collide: `_pcr` sets two unrelated switches. Sampled gate 3 ships on three decks and must stay. Also on the style page | not estimated | medium | M | T10y-4 |
| `ApplySacForMana` (SE.h 34891-35184) | Three abilities, three functions; one suspend-arrival loop. Lines 35017-35023 are the path without a human and must stay | under -40 | medium | M | S3x-14 |

**Diagnostics to take out of hot files.** All keep play the same; do them in one group after item 2:
TurnSolver_cpp_1-5 (reporters, TS 2425-3606), TurnSolver_cpp_5-9 (about 1,000 lines, TS 67031-70598), TurnSolver_cpp_11-8 (about 400 lines,
TS 148028-150950), TurnSolver_cpp_12-9 (300 lines, TS 159883-160180), TurnSolver_cpp_12-12 (200 lines of verifiers, TS 166438-166643),
TurnSolver_cpp_10-10 (four censuses, -100 lines, TS 144121-144306), and T11x-7 **(3rd pass)** (about 300 lines, TS 150379-153191). Efforts S to M each.
In that last group, `MTG_FORCE_T1_LAND` and the order oracle can probably be deleted, which would remove 80 to 120 lines. Move the `MTG_IDPROJ_TRACE` dump; do not delete it.

### 4.6 Cards, runner, viewer, scripts and tests

These touch the search little or not at all, so they can run beside the engine steps.

| What | Where | Lines | Play | Risk | Effort | Source |
|---|---|---|---|---|---|---|
| One table for deck traits. Three flags are already missing from the hand-written merge (re-checked): `deck_has_cant_lose_lock`, `deck_has_cumulative_upkeep_cost`, `deck_has_upkeep_exchange` | GR 1527-2768, 2825-2947 | not estimated | same | low to medium | M | runner_main-5 |
| Load card parameters from a table and refuse unknown keys. The gain is safety; the start-up saving was overstated | CD 1824-3685 | not estimated | same | low to medium | M | cards-3 |
| One `PlayHooks` object for 46 viewer chooser hooks. Adding the missing dredge hook is a separate viewer change | `src/core/GameLogger.h:1232-1602` | -250 | same | low to medium | M | core_rest-5 |
| Viewer: split `index.html` into plain scripts. **Change the `viewer_wiring` gate in the same commit** | `tools/play/index.html` | moves 8,700 | none | low | M | viewer-9 |
| Viewer: one table of decision types; shared card grid and multi-select panel. The gate also pins panel names in `DECISIONS.md` | `index.html:2707, 5270, 5464-7898` | -700 to -900 (unverified) | none | medium | M | viewer-4, viewer-7 |
| Move four live files out of `scripts/attic` (re-checked: `valueleaf.sh` runs them). Also fix the import path at `valueleaf.sh:1079`. Not while a value leaf runs | `scripts/attic`, `scripts/valueleaf.sh:1073-1301` | moves 3,170 | none | low | S | scripts_a-5 |
| Shared test fixture header. `Put` should return the card number, not a reference | `test/unit/*.cpp` | up to -12,200 (not recounted) | none | low | M | unit_tests-3 |
| One lever guard for the tests, instead of about 260 | about 152 test files | -1,750 | none | low | S, then by file | unit_tests-10 |

## 5. Provider code

Convert a deck when someone is already working on it. Keep the order of every ranked list.

| What | Where | Lines | Effort | Source |
|---|---|---|---|---|
| One shed-list builder for the discard functions. A shared helper already exists at DP 5008 and has about 20 callers; extend it | DP, 20 copies of the frame | -20 to -30 per deck | M | DecisionProviders_cpp_3-6, DecisionProviders_cpp_4-6, DecisionProviders_cpp_5-10, DecisionProviders_cpp_6-14 |
| Blood Sun: one census of board and hand | DP 85804-86997 | -90 | M | DecisionProviders_cpp_6-8 |
| Cyclone: one board question written seven ways. **Also a defect:** every Myriad Landscape test matches Scalding Tarn too | DP 50065-52364 | -70 | S-M | DecisionProviders_cpp_4-5 |
| Bounce rules: shared loop. It fits only Hinata and Landfall | DP 8312-8616 | -50 | M | DecisionProviders_cpp_1-8 |
| Fluctuator: two near-identical land checks | DP 45406-45604 | -45 | S | DecisionProviders_cpp_3-7 |
| Gods: ten flags declared twice, one copy already behind; retired dredge and Loam modes | DP 33282-33743 | -15 or more | S-M | DecisionProviders_cpp_3-8 |
| Prevent Damage: one mask with a bit per property. The role definitions differ on purpose, by your doctrine | DP 37630-38494 | not estimated | M | DecisionProviders_cpp_3-9 |
| Light-Paws Aura ranking: drop the retired modes. Two test scripts name mode 1 | DP 7176-7424 | -65 | S-M | DecisionProviders_cpp_1-5 |
| Goblins tutor ranking: six parts along its own section comments | DP 24487-25931 | moves | M | DecisionProviders_cpp_2-9 |
| EDF certificate, `RunSearchRec`, Alchemist `Dfs`. A slip in the certificate can lose a real win, so run `MTG_WINLESS_AUDIT` after | DP 62158-64101, 71489-71812 | moves | M | DecisionProviders_cpp_5-11 |
| Galadriel's scry rule: seven off arms wait on three questions to you | DP 12404-12708 | -60 to -100 | M | DecisionProviders_cpp_1-13 |
| **Third pass (3rd pass):** | | | | |
| Critter Lifegain and Lifegain Heliod discards: 163 of 193 significant lines match, in order. One shared ladder. Your rules live here, so compare the full shed order of both decks (medium risk) | DP 43305-43589, 80321-80624 | -150 | M | D6x-3 |
| Midrange Burn discard: each card's cost and damage is stated twice by name, with unexplained differences for Rift Bolt and Fireblast. One row per card | DP 80791-80990 | not estimated | S-M | D6x-6 |
| Attack hold: share the mana count (safe). A single "first reason" is **not** identical; return a set of reasons | DP 10253-10408, 10549-10763 | -40 | M | D1y-3 |
| Land discard for Landfall: four functions along its own comments **[unclear]**; the size and the double ordering were not re-measured | DP 8776-9167 | -30, moves 390 | M | D1x-6 |
| Bruna: shared Aura helpers, split the 328-line Wish rule, no vector per subset | DP 47161-48019 | -45 | M | D4x-7 |
| Worldfire: turn-mana count written three times. Share only the count; `OffersSuspend` also needs a finisher | DP 48590, 49029, 49586, 50042 | -25 | S | D4x-8 |
| Shared combo route code (`comboroute`): attempt loop written twice, plus four smaller pairs. The hand path restores only after the first attempt. Medium risk | DP 59342-59533, 60202-60463 | -60 | M | D4y-9 |
| Cheapest repeatable draw (adds sites to DecisionProviders_cpp_4-8), Living Wish test (nine), tutor ranking, strict pips. The copy at 57744 skips an unaffordable land, so sharing it may move Eldrazi play | DP 56416, 56500, 56670, 57380, 57397, 57744, 74128, 74197, 74802, 75413, 76198, 76214 | -45 or more | S | D4y-8, D5y-12 |
| Shadowborn tutor choice: one struct of board facts, four helpers | DP 82542-82766 | -40 | S | D6y-7 |
| Shadowborn Demon timing: take out the Jetmir test | DP 81920-82050 | -10 | S | D6x-9 |
| Kill Equipment, Speaker life gate (two copies), no-land fold, board counts, sacrifice class numbers | DP 77518-77921, 78224-78494, 81483-81753, 82052 | small | S | D6x-10 |
| Cantrips: `Retain` in five steps, with its score numbers in one table | DP 91053-91377 | moves 325 | M | D6y-10 |
| Cantrips: 75 lines, a board copy and fixed land names to score one Manamorphose. A clarity problem, not a speed one | DP 91199-91278 | -55 | M | D6y-3 |
| Selesnya and EDF discards: split along the numbered sections. A preference, not a defect | DP 72547-73193, 75554-76098 | moves | M | D5y-13 |
| Target-ranking frame, five copies, and "land in hand", 13 copies. Use a non-virtual helper, or a provider override could leak in | DP 5219, 6031-6212, 6855; SE.h 64254 | -70 | S-M | D1x-7 |
| Knight scan, Hinata test, Slivers value, Gamble move, land count, dig fold | DP 17417, 17888, 18291, 18613, 19169, 20601, 21159, 46524 | -50 | S | D2x-6 |
| Discard-statistics ending, legend test, Vampires tests, land-tutor test. Vampires keeps a running legend list, so the helper is not a plain swap there | DP 22663-24076, 26101-26535, 28342-28864 | -50 | S | D2y-10 |
| Distinct names, attachments, own-card scans, Vapors test, colour masks. DP 979 cannot use the shared helper unchanged | DP 29113, 32188, 32701, 35449, 35556, 36558-36618, 36941 | -50 or more | S | D3x-8 |
| Move one entry of an order (six sites); `CritPips` copies `ManaCostDevotionPips`; Fluctuator's chain sum, twice | DP 39712, 39732, 39778, 39856, 41795, 43040, 43123, 45717, 45757 | not totalled | S | D3y-6 |
| Colour bits, castability table, dead legends, source count, bit count. DP 12471 uses its own bit order | DP 46687-48107, 50638, 52695-53580 | small | S | D4x-9 |
| Extra Turns: a fixed damage unit, two tests written six times each, one board copy per Island | DP 9736-10181 | -20 | S | D1y-11 |
| Bounce filter keys, unused parameters, temporary Auras providers | DP 9417-9533, 10319-10366, 11137, 11955, 14822 | -50 | S | D1y-14 |
| Shrines order written twice, an unreachable Hydras loop, nine loop blocks, 110 lines of route counters. The LIFE label at 70786 differs, and the counter block also holds live constants | DP 66862-67149, 68552-68750, 70606-71066 | not totalled | S | D5x-9 |

## 6. Decisions only you can make

| # | Question | Recommendation | Source |
|---|---|---|---|
| 1 | Worldfire: may the searched payment variants go, if a few payment-oracle reports come back? | Yes. It follows your 2026-12-16 ruling, and no win turn moved in the records read | TurnSolver_cpp_9-1, mana-2 |
| 2 | `MTG_CAND_DEDUP`: turn it on? Held-out result: +1 turn over 3,120 games, 0 cells better, 1 worse; speed results conflict | Turn it on only if your "collapse wasted search" ruling outranks the +1 | TurnSolver_cpp_1-3 |
| 3 | The other finished measurements: Vampires free discard and land rules, Selesnya wave package, Kitty rules, `MTG_FOLD_LAND_ORDER`, `MTG_BP_NEW_ONLY_DEMOTE`, `MTG_METALCRAFT_EQUIP_HOIST` | Settle them in one sitting. The hoist is 2.78x faster in generation but makes labels worse by 1,307 turns in total | TurnSolver_cpp_1-3, flags_b-6 |
| 4 | Galadriel: the three open scry questions | Ask again with the recorded numbers | DecisionProviders_cpp_1-13 |
| 5 | Automatic picks in engine code (Garth, Jared, Bolas, Celes): which should be searched? | Move them to provider methods first. That alone does not satisfy the no-greedy rule | SpellEffects_h_2-13 |
| 6 | Boundary choices that group waves leave unsearched | Search them, after an A/B | TurnSolver_cpp_12-10 |
| 7 | `MTG_SLOW_GAME_MS=0` means opposite things in single and batch runs; two written rules conflict | Use the batch meaning everywhere | runner_main-8 |
| 8 | `auto_heuristics.py` adopts settings on its own, under your 2026-07-17 policy; the 2026-10-04 rule forbids it | Delete it | scripts_a-13 |
| 9 | May an equal binary hash replace smoke for a pure move? | Yes, for header moves only | architecture report, section 4 |
| 10 | Wanderwine Prophets' sacrifice order **(3rd pass)**. It is a card-name rule in the engine: Rishadan Dockhand and Tidal Warrior tie, and Seahunter is not listed. Is it your order? | Move it to the provider. Draft, first sacrificed to last, one per line: see below this table. Two more fixed rules to confirm: a lone Prophets always declines, and with other Merfolk it never does | S2y-2 |
| 11 | Knights and White Knights cast order **(3rd pass)**. Most creatures tie, so hand order decides. Drafts and questions Q109, Q111, Q121 and Q125 are already in `docs/design/cast-order-review-2026-10-14.md` | Answer those four; no new draft is needed. The notes call the Knights tie provably free, and in White Knights only Silverblade matters. Your 2026-12-26 rule still asks for distinct ranks | D2x-4 |

**Prophets draft for question 10.** It keeps today's ranks, splits the tie and adds Seahunter (SE.h 24334-24383, TS 125943, DP 1839):
1. token
2. Tidal Warrior
3. Rishadan Dockhand
4. Silvergill Douser
5. Stonybrook Banneret
6. Seahunter
7. Merfolk Sovereign
8. Svyelun
9. Emperor Mihail II
10. Wanderwine Prophets

**Work first, not questions yet:** `MTG_FETCH_RANK_PIPS` **(3rd pass, D1x-10)** is about 185 lines of your own rule (DP 6262-6446), off since November.
Two Creature Giving games still need a root cause. Finish it; do not delete it. `MTG_ROLLOUT_LAND_RANKER` (TurnSolver_cpp_7-11; old numbers, never worse on any deck) and
`MTG_RESCUE_TAP_SOURCE` need a new measurement. `MTG_UPKEEP_CALL` needs a viewer choice. `MTG_REAL_PAY_SCRIPT` needs a depth-0 fix.
The land-Aura switches need a measurement; their old blocker is gone.

## 7. The remaining items, so nothing is lost

All keep play the same unless noted.

**Search and payment**
- TurnSolver_cpp_1-12 (S): two devotion bounds, TS 9729-9880. The helper must return five per-colour fills. -35 lines.
- TurnSolver_cpp_2-14 (S each): small duplicates. The definition lookup is now a row in 4.2.
- TurnSolver_cpp_3-12 (M) **[unclear]**: shared statistics scaffold for eight folds. About -150 lines, an estimate.
- TurnSolver_cpp_3-14 (S-M): split `BuildSubsetFilterPre`, TS 31264. Few concrete cuts were named.
- TurnSolver_cpp_5-4 (M): retire `MTG_NO_FLOAT_LEFTOVER`. Twenty-one copied lines, and one unit test to edit.
- TurnSolver_cpp_5-7 (M): `EnumeratePlanPositions`, TS 70951. Share the carry step only; the rejection tests differ. -60 lines.
- TurnSolver_cpp_7-8 (S-M): reveal-and-free-cast, three blocks; the Cyclone walk stays apart. A new prompt could shift saved reference choices. -70 lines.
- TurnSolver_cpp_8-8 (S): eleven identical push blocks, TS 108071. Ten go with the Worldfire shapes.
- TurnSolver_cpp_11-12 (S): the "incomplete pass" rule, four copies. The two nodes without the scope explain why in comments.
- flags_a-7 (M): delete the environment-only escalation routes. Keep `FIT_GATE_LADDER` (your open question) and the single-pass block (at least ten sidecars use it).
- flags_a-13 (S-M): bake in fitted constants such as 17 `GOBLIN_*` numbers. Keep `BP_NSKIP_GLOBAL` and `BP_CONDEMN_ACTIVATION` mode 1.
- flags_b-8 (M): one `MTG_VERIFY` list instead of 57 separate switches, and remove 25 unused probes.

**Card effects (SE.h)**
- SpellEffects_h_2-8, SpellEffects_h_3-9, SpellEffects_h_4-12, SpellEffects_h_1-16 (S-M): one find-by-number helper for about 118 loops. Helpers already exist (64619, 220).
  Keep each site's controller check, and note that card number 0 is treated differently. SpellEffects_h_3-9 also reports a latent Dwynen count bug.
  More sites **(3rd pass)**: S3x-11 (SE.h 31242-38071), S5y-13 (SE.h 71215-73067), S4y-10 (seven loops from 48144 to 58377; not 58309), T2x-12, T2y-5
  and T3x-11 (47 loops in TS). Some of the loops do more than find, so check each. S3x-11 and S5y-13 also list subtype tests that miss
  animated lands, early strings, half event guards and card names in log labels. They were spot-checked, not fully checked.
- S2x-14 (S) **(3rd pass)**: more hand-written leave code, exiled cards dropped at SE.h 22147 and 22947, and `MTG_ETB_COLOR_STATS`. That last one is
  documented as proof that a feature runs, so removing it is a choice.
- SpellEffects_h_1-6 (M): `ComputeLordBonus`, one anthem pass and one subtype match. -150 lines.
- SpellEffects_h_1-7 (S, M): split `FireOnCastTriggers`. Do **not** give the Niv-Mizzet clause at 9647 a controller test.
- SpellEffects_h_1-9, SpellEffects_h_1-10 (S): second head's shuffle; fetch code in the replay path. The old path must stay: 39 references use it.
- SpellEffects_h_1-14, SpellEffects_h_1-15, SpellEffects_h_4-15 (S-M): shared human prompts. Keep every source string exactly as it is.
- SpellEffects_h_2-7, SpellEffects_h_2-11 (M): split the two enter-the-battlefield functions (1,638 and 811 lines).
- SpellEffects_h_2-9, TurnSolver_cpp_4-10 (M): read loyalty effects into an enum at load, CD 157 and 683 included. Changing the token estimates is separate and may move play.
- SpellEffects_h_2-12 (M): near-duplicate blocks, -250 lines at most; several pairs have real differences.
- SpellEffects_h_3-4 (M): Defense of the Heart. The "Legacy" function is the live path. -60 lines.
- SpellEffects_h_3-10, SpellEffects_h_3-14, SpellEffects_h_3-16, SpellEffects_h_3-17 (S-M): split four functions of 249 to 442 lines.
- SpellEffects_h_4-6 (M): split `ApplyPermAbility` (1,431 lines). `SacrificeSourceAsCost` must be extended first.
- SpellEffects_h_4-7 (S, M): one ability-cost table. It should also feed three tables in `TurnSolver.cpp`; see item 12.
- SpellEffects_h_4-13 (S each): small repeats. Leave out `PipsOf` (54426), which would start counting {C}.
- SpellEffects_h_4-14 (M): break up the tap-ahead and blink-loop functions, after their switches go.
- SpellEffects_h_5-8 (M): one permanent-identity hash. It may add options where an old key was incomplete.
- SpellEffects_h_5-10 (M): put-back ranking. The scored block has a second production caller (TS 38680), so it cannot become test-only.
- SpellEffects_h_5-11, SpellEffects_h_5-12 (S each): four small helpers and a few exact duplicates.
- core_rest-13 (S): repeated blocks in `EffectHandler.cpp`. Do them with item 10.

**Providers and cards**
- DecisionProviders_cpp_1-9 (S): exact duplicates. The Triple Triad helper fits three sites only; at DP 262 it would move play.
- DecisionProviders_cpp_2-12, DecisionProviders_cpp_4-8 (S): Treasure Hunt mana scan; three copies of the Eldrazi cheapest-draw scan.
- DecisionProviders_cpp_4-7 (S-M each): seven functions of 228 to 500 lines. Three of the suggested splits were not verified.
- DecisionProviders_cpp_6-10 (S): split Donate's `PutBackRanking`, and correct the design document, which wrongly says "Inert".
- ai_rest-9 (S, M): list hooks that nothing calls, and group the 573 hooks. Do not delete `BounceRule`; it is in use.
- unreferenced-14 (S): six hooks that no deck overrides, and nine unused default arguments.
- cards-8 (M): one `TokenSpec` for 22 token families. Keep the JSON keys.
- cards-9 (M): eight card audits into one table. The "First Strike" fix is separate and may move play for two cards' decks.
- cards-10 (M): split `LoadFromJson`. Do not reset the audit bytes of kicked faces, and do not use one `MakeFace` for every face.
- cards-13: mostly **advised against**. Several of these parameter merges would move play; rename at most.
- safety-10 (S): copy one colour list before its loop. It guards against future cards only.

**Runner, analyzer and flags**
- runner_main-8 (M): one real-game loop. Settle decision 7 first.
- runner_main-11, runner_main-12 (M): tables for the 16 replay rules and for command-line flags; one options struct for `RunClaudePlay` (part 3 of style-4).
- runner_main-13 (S): move only the four provider-scoped second-main rules. Moving the card-parameter rules would change other decks.
- analyzer-12, analyzer-13 (S-M): share rollout set-up; one worker helper. The `ParallelFor` in `AnalyzerEngine.cpp:88` is dead, so delete it.
- analyzer-14 (M): the flip-probability gate. One signature does not fit five of the sites, and the tie rule needs one choice.
- ai_rest-11 (S): the profile writer. Delete its unreachable keep-table branch (45 lines) and share the short head.
- style-10 (S): two macros for flag readers. The skill's `MTG_LEGACY_*` naming rule must change first.
- style-11 (M): a self-clearing `PerGame<T>` for new per-game state. Fixing a leak it finds may move play.
- style-12 (M): one printer for about 45 print-at-exit objects. Scripts parse some of the lines.

**Scripts and viewer**
- scripts_a-10 (S, M): the viewer decision audit misses 20 card parameters; add a static check of all cards.
- scripts_a-11 (M): one decklist reader, now nine. scripts_b-10 (M): one reader of `regression_cases.sh`; four A/B scripts crash on six-field rows.
- scripts_a-12, scripts_b-11 (M): one module for batch results and one loss value.
- scripts_a-16, scripts_b-14 (S-M): use the shared binary chooser in live scripts, and the CPU affinity count.
- scripts_b-12 (M): move the play client out of `test/combo_off_replay_hunt.py`. About seven live tools import it.
- viewer-3 (S, then M): add the kicked, adventure, face-down and evoke flags to the menu keys first; then send offers from the engine.
- viewer-8 (M): send prompt text from the engine. `source` must not change, because replay depends on it.
- viewer-10, viewer-12 (S-M): one `newState()`; one reader for engine output.
- viewer-15 (S): **a live bug.** The server reads 0 cards for Buyback, Donate and Modern Auras. Use the mulligan checker's reader.
- viewer-16 (M): rules knowledge in the page. Leave it until last.

## 8. Limits

- No build or timing was done. The compile-time gains come from a model of last month's commits: about 10.8 engine files rebuilt per commit
  today, and 7.4 after items 1 and 3.
- **Third pass:** 141 findings: 93 confirmed, 47 corrected (the corrections are in the rows), 1 unclear. Refuted ones were left out.
- I re-read code only for the top ten and the rows marked "re-checked". The rest relies on the reports and their checkers.
  Among the "next in line" items I re-checked only item 12 and the older evidence for item 11.
- Where a table says "not estimated", the report gave no usable figure, or I did not find one.
