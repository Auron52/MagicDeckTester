# Refactoring: target structure and ordered steps

Read-only review of the snapshot in `build/scratch/review2/tree`. Nothing was compiled, run or changed. This page joins the
refactoring findings of the area reports, applies the checkers' corrections, and settles the places where two reviewers disagreed.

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
- **[unclear]** marks the one item the checker could not settle. Every other item was confirmed or corrected.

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
   unit tests. The estimates overlap in places, so treat this as an order of magnitude.

## 2. The top ten (each re-checked in the code for this page)

| # | What | Where | Lines | Play | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| 1 | Split `DecisionProviders.h`: access functions in one header, deck classes in another | `src/ai/DecisionProviders.h:358, 7561`; GR 75 | moves 1,300 | same | low | S | architecture-1 |
| 2 | Move the viewer line checker to `LineCheck.cpp` | TS 167521-172239 | moves 4,700 | same | low | S | architecture-3 |
| 3 | Give each area its own lever block | `src/ai/HeuristicArm.h:32, 1302` | moves 2,500 | same | medium | M | architecture-2 |
| 4 | Replace the Worldfire single-board rules | TS 43720-43992, 80597-80677, 107528-108148, 117298-117747; MP 14019-15078 | -2,000 | may move (Worldfire) | medium | L | six reports, section 4.1 |
| 5 | One helper for "a permanent dies or leaves" | SE.h 23874, 25372, 38706, 46270, 46448; GE 2541; DR 272 | -430 | same, then may move | low, then medium | M | SpellEffects_h_2-3, core_rest-7 |
| 6 | Share the turn-boundary and combat code between the real game and the rollout | GE 378-672, 1348-1447, 1938-2438; TS 99554-100783 | -480 | same, then may move | low to medium | S to M each | exec_vs_rollout-5, -7, -8, TurnSolver_cpp_7-9 |
| 7 | One field table for `Plan` and `Action` | TS 16638, 36610, 36929, 37234, 37302, 38301, 38353, 127880, 128164, 132317 | -700 over time | same | low to medium | M | TurnSolver_cpp_3-3 |
| 8 | Share the subset rules between the greedy solve and the enumerator | TS 75268-75391, 105336-105468; also 74646-74816, 104158-104541 | up to -250 | same | medium | S, M, M-L | TurnSolver_cpp_6-2, -8-7 |
| 9 | Sub-decision axes: named filters, one expand helper, then one function per axis | TS 117247-127044 | -400, moves 9,000 | same | low to medium | M, then L | TurnSolver_cpp_9-4, -9-5, -9-11 |
| 10 | One body for casting and resolving a spell | AI 7607-8943; EH 336-1672; TS 90340-94700 | -2,100 | same, then may move | medium | L | exec_vs_rollout-2, -4, -6, ai_rest-6 |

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
| 9 | 40 lines in 118965-122764 test the scry pin as part of a hand-written filter. I did not re-read the expand loops. |
| 10 | `CastSpellFromHand` has three production callers (AI 7459, 7535, 7555) and one in a function reported dead (7034). 28 test files name it. |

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
| Split a big function in place, or move it whole? | Remove settled switches and duplicates first. Then move it whole, then split it in its own file. Exception: the last four stages of `EnumeratePlansCoreOnBoard` can leave now. |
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
| 5 | One rule, one body: deaths, turn boundary, field table, subset rules, payment | 5, 6, 7, 8, section 4.4 | step 2 |
| 6 | Provider files and header parts | architecture-5, -7 | step 4 |
| 7 | Spell casting and resolution | 10 | steps 2 and 5 |
| 8 | Move and split the big search functions | 9, section 4.5 | steps 3 and 5 |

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
| "Count this cast": 10 sites, 7 with the full block | AI 8813; EH 1879; SE.h 20053, 31011, 34490, 34538; TS 91481, 94711; MP 10335, 10406 | -60 | S | exec_vs_rollout-11 |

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

**Deaths and damage**

| What | Note | Lines | Play | Effort | Source |
|---|---|---|---|---|---|
| Leave and death helper (item 5) | First convert the sites that already fire all triggers. The shared code must keep watcher order, single or repeated passes, and the Unearth order as options. Same project as `rules.md` item 2 | -430 | same, then may move | M | SpellEffects_h_2-3, core_rest-7 |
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

**Payment**

| What | Note | Lines | Play | Effort | Source |
|---|---|---|---|---|---|
| One payment snapshot | Needs a compact and a full mode, since some snapshots undo successful payments. The prepay copies differ on floating mana | -190 | same | M | mana-4, TurnSolver_cpp_6-4 |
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

**Diagnostics to take out of hot files.** All keep play the same; do them in one group after item 2:
TurnSolver_cpp_1-5 (reporters, TS 2425-3606), TurnSolver_cpp_5-9 (about 1,000 lines, TS 67031-70598), TurnSolver_cpp_11-8 (about 400 lines,
TS 148028-150950), TurnSolver_cpp_12-9 (300 lines, TS 159883-160180), TurnSolver_cpp_12-12 (200 lines of verifiers, TS 166438-166643),
TurnSolver_cpp_10-10 (four censuses, -100 lines, TS 144121-144306). Efforts S to M each.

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

**Work first, not questions yet:** `MTG_ROLLOUT_LAND_RANKER` (TurnSolver_cpp_7-11; old numbers, never worse on any deck) and
`MTG_RESCUE_TAP_SOURCE` need a new measurement. `MTG_UPKEEP_CALL` needs a viewer choice. `MTG_REAL_PAY_SCRIPT` needs a depth-0 fix.
The land-Aura switches need a measurement; their old blocker is gone.

## 7. The remaining items, so nothing is lost

All keep play the same unless noted.

**Search and payment**
- TurnSolver_cpp_1-12 (S): two devotion bounds, TS 9729-9880. The helper must return five per-colour fills. -35 lines.
- TurnSolver_cpp_2-14 (S each): small duplicates; definition lookup alone is written 266 times in the file.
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
- SpellEffects_h_4-7 (S, M): one ability-cost table. It should also feed three tables in `TurnSolver.cpp`.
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
- I re-read code only for the top ten and the rows marked "re-checked". The rest relies on the reports and their checkers.
- Where a table says "not estimated", the report gave no usable figure, or I did not find one.
