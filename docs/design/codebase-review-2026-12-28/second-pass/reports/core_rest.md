# core_rest: src/core (except SpellEffects.h) and src/deck

Read-only review of the snapshot. READ = seen in the code. COUNTED = a grep or script over the snapshot (comments stripped unless stated).
INFERRED = reasoned, not run. Nothing was built or run. Short names: `GS` = `src/core/GameState.h`, `GL` = `src/core/GameLogger.h`,
`EH` = `src/core/EffectHandler.cpp`, `GE` = `src/core/GameEngine.cpp`, `SE` = `src/core/SpellEffects.h`.

Already covered by sibling reports, so only cross-referenced here: the two spell resolvers, the turn-boundary copies and the dead field
`marked_for_destruction` (exec_vs_rollout 2, 4-9), the `StampDeckTraits` table (runner_main-5), narrowing `Card` and `ManaCost` (perf_hot-5).

## Do first

Items 1, 2, 3, 6 and 8 are small and need no measurement. Item 4 (splitting headers) helps compile time most. Item 5 is the largest reduction in hand-kept lists.

## Findings

### core_rest-1. A text deck's `SB: 3 Card` line is dropped, and every later main-deck line goes to the sideboard (bug, high)
- **READ** `src/deck/DeckLoader.cpp:63`: a line starting with `sb:` sets `in_sideboard = true` and then does `continue`. The card on that line is never
  added. `SB: 3 Name` is a common export form. The flag is never cleared, so main-deck lines after it land in the sideboard.
- **READ** `scripts/analyze_deck.py:163-184` says it mirrors the C++ loader "exactly" so that they "never disagree". It does not: it strips `SB:` and
  counts the card. So the coverage check sees a sideboard that the engine silently lacks.
- **Also READ** in the same function: a line with no count becomes one copy of a card with that name (Python skips it), so an Arena-style `Deck`
  header line becomes a card called "Deck". A zero or negative count adds nothing and gives no error.
- **Reach.** COUNTED: no committed `.txt` list has an `SB:` line or one of the Arena headers (`Deck`, `Commander`, `Companion`, `About`) (searched in the
  shrines-rb worktree, as `decks/` is not in the snapshot). It affects lists a user brings in.
- **Change.** For `sb:` with text after it, strip the prefix and add that one card to the sideboard, without changing the section. Skip known header words. Throw on a
  count below 1, naming the line. Give the Python side the same rules and add a unit test with one shared sample list.
- **Size** about 20 lines. **Play:** byte-identical for committed lists. **Risk** low. **Effort** S.

### core_rest-2. `StackEntry::cast_with_flashback` is read in four places and set nowhere (dead code, medium)
- **COUNTED** grep `-w cast_with_flashback` over `src` and `test/unit`: declaration `GS:167`; reads EH:287, EH:322, EH:751, `CardOrigins.h:69`. No assignment, and no test sets it.
- **What it disables.** EH:287 ("exile instead of graveyard") and EH:751 (Increasing Ambition's two-card search) cannot run. The live flashback path is in the
  applier: `TurnSolver.cpp:93751` calls the same `PerformTutorCountFromGraveyard`.
- **Change.** Delete the field and the EH:287 and EH:751 branches, drop the test from EH:322 and the emit in `CardOrigins.h:69`. If a flashback spell is ever cast through the
  real stack, it must set the exile rule again; until then the field suggests a rule that is not enforced.
- **Check first:** a **copy** of a graveyard-cast spell resolves through `EffectHandler` (TurnSolver.cpp:92114). READ: `MoveToGraveyard` returns at once
  for a copy, so exile is right; a copied Increasing Ambition would find one card, as it does today.
- **Size** about 10 lines. **Play:** byte-identical, except that the stack hash loses a constant term. **Risk** low. **Effort** S.

### core_rest-3. The stack-entry hash is a hand-written field list, and it already misses one (bug, latent, medium)
- **READ** `FoldOwnedStackEntry` (`CardOrigins.h:40-93`) lists about 50 fields by hand. It folds `soulfire_own_targets` but not `soulfire_targets`
  (`GS:184`), the actual declared targets, which EH:1136 passes to the resolution. COUNTED: `soulfire_targets` does not occur in `CardOrigins.h`.
- **Effect.** Two states with the same Soulfire Eruption on the stack and the same number of own targets, but different targets, get the same key. The key is
  used by the search (`TurnSolver.cpp:131645`, `135933`, `173834`), `Dominance.h:1042` and `DecisionProviders.cpp:58249`.
- **Reach.** INFERRED rare: it needs a search key built while that spell is still on the stack (an owned-priority window). I did not trace a deck that does it.
- **Change.** (a) Fold the vector when it is present, as the last two fields do, so other keys stay the same. (b) Stop the next omission: decompose the struct with a
  structured binding inside the fold (`const auto& [type, source, ...] = entry;`). Adding a member then fails to compile until someone lists it. This needs no size
  assert and also catches fields that land in padding, which the `Dominance.h` size check cannot. The same trick suits `ExilePlayPermission`, `Target` and
  `PendingRingTemptation`; it extends rules.md item 4(b).
- **Size** (a) 2 lines, (b) about 15. **Play:** (a) may move only a deck with Soulfire Eruption in such a window. **Risk** low. **Effort** S.

### core_rest-4. Move about 4,000 lines of function bodies and data out of headers (refactor, high)
- **COUNTED** by resolving `#include` lines: 31 source files and 434 unit-test files. Share of them that parse each header:

| Header | Lines | src | tests | What to move |
|---|---|---|---|---|
| `OpponentDeckPool.h` | 1,064 | 21 | 407 | the fifty-deck table; included only by `OpponentDeck.h` |
| `LandSearch.h` | 1,807 | 16 | 342 | `PerformLandSearch` (309 lines), `PerformExileLibraryLands` (147), 13 more of 25 lines or longer |
| `DamageReflection.h` | 2,219 | 16 | 342 | nearly all: `ApplyOne` (200), `AddPullRider` (174), `AddShieldRider` (116) have no caller outside the header |
| `DamageEvents.h` | 1,654 | 16 | 342 | `PainAwarePay` (295, a template: see below), `FlushDamageEvents` (104), `DealDamageEvent` (69) |
| `UpkeepPriority.h` | 675 | 4 | 4 | `CollectUpkeepResponses` (280), `ApplyUpkeepResponseStep` (87) |
| `Ring.h`, `CardOrigins.h`, `HandEntry.h` | 1,040 | 16 | 342-344 | bodies over 25 lines (about 440 lines) |

- **These headers cannot stand alone.** `SE` includes `DamageEvents.h` at line 2466, `DamageReflection.h` at 46751, `LandSearch.h` at 69701 and `Ring.h` at 73845, each placed after the functions it needs.
  READ: `DamageEvents.h` says "INCLUDED ONLY FROM SpellEffects.h, after ...", and `LandSearch.h` and `Ring.h` include no project header at all. Moving an unrelated function in `SE` can break them.
- **Change, one file per landing:** `OpponentDeckPool.cpp` first (pure data behind one accessor), then `DamageReflection.cpp`, `LandSearch.cpp`, `UpkeepPriority.cpp`. Each `.cpp` includes `SpellEffects.h`;
  the header keeps types and declarations. Keep small predicates inline, and keep template bodies in the header.
- **Gain.** INFERRED: editing damage reflection or a land search today rebuilds 16 engine files and up to 342 test files; after the split, one. The parsing saved per file is modest beside `SE` itself (73,845 lines).
- **Play:** byte-identical. **Risk:** lost inlining. The candidates are large functions, and PGO+LTO can inline across files, but Release cannot; time one reflection deck and one fetch-land deck before and after.
  Avoid moving `PayDmgCap` checks, which the payer reads per node. **Effort** S for the pool, M for each of the others.

### core_rest-5. One object for the 46 viewer choosers instead of five hand-kept lists (refactor, high)
- **COUNTED** in `GL`: 46 `extern thread_local ...Chooser*` hooks. Each is repeated in `AllPlayHooksNull` (`GL:1232`), as a `RevealLogPause` member, and in its save, null and restore lists (`GL:1282-1483`), as well as its
  definition in `GameLogger.cpp` (45 there). `ComboOffApplyPause` (`GL:1509-1602`) repeats 39 of them again with members named `c0`, `c1`, ....
- **Why it matters.** Forgetting one line lets a human prompt fire inside the search. A script confirms all 46 are in both main lists today, so there is no live bug.
- **`ComboOffApplyPause` leaves out 7:** cast order, face up, upkeep response, end-of-turn put, attackers, dredge, attack defender. Its comment (from about `GL:1498`) says a verified combo-off "asks nothing". Dredge is the one worth
  checking, since a go-off can draw cards. The others look like combat or upkeep prompts (INFERRED).
- **Change.** `struct PlayHooks { TopChooser* top = nullptr; ... ; bool operator==(const PlayHooks&) const = default; };` and `extern thread_local PlayHooks g_play;`.
  `RevealLogPause` becomes save, `g_play = {}`, restore. `AllPlayHooksNull` becomes `g_play == PlayHooks{}`. `ComboOffApplyPause` does the same, then puts back the output sinks. Rename call sites by script (`g_play_top_chooser` to `g_play.top`).
- Then split `GL` (2,154 lines, 1,113 of them comments): the logger class is lines 25-303; the rest is viewer hooks, replay switches and payment-audit counters. Three headers: `GameLogger.h`, `PlayHooks.h`, `PayAudit.h`.
- **Size** about 330 lines become about 80; roughly 270 mechanical renames. **Play:** byte-identical; keep the `g_play_hooks_installed` fast path. **Risk** low-medium (viewer): run the viewer protocol check. **Effort** M.

### core_rest-6. Priority menus carry a whole `Action` and `StackEntry` per option (inefficiency, medium)
- **READ** `UpkeepResponseChoice` (`UpkeepPriority.h:18-32`) holds an `Action` (680 bytes per performance.md item 8), a `StackEntry` (a `Card`, two vectors, two strings and about ten optionals: around 500 bytes by hand count) and a pre-tap. A `Pass` or mana option costs the same.
- **It has already hurt.** The comment above `ApplyDrawnUpkeepResponse` (`UpkeepPriority.h:483-494`) records one Triple game spending 1,432 s in the kernel because these vectors exceeded 8 MiB and their pages were freed and faulted
  back each time. The fix removed one re-collection per child. `ApplyUpkeepResponsePrefix` (`:466`) still rebuilds the whole menu for every step of a saved script, to check that `menu[rank] == choice`.
- **Change.** (a) Drop `attack_trigger`: COUNTED, it is only a copy of `state.waiting_declared_attack_triggers[waiting_trigger_index]` (`:92`), checked and pushed at `:377-379`. Read it from the state there and in the viewer's menu output (`main.cpp:6191-6198`, `6382-6390`). The check that the entry is unchanged becomes a
  check on its card number and kind; `TurnSolver.cpp:173834` folds it into a key and must read it from the state too. (b) Hold the `Action` through `std::shared_ptr<const Action>`, null for options that have none.
- **Size** (a) about 25 lines, (b) about 40. **Play:** byte-identical. **Risk** low for (a), medium for (b) (equality must compare contents). **Effort** S, then M.
- **Naming.** These types now also serve declare-attackers, main-phase and spell-resolution windows, not only upkeep. COUNTED: 369 `UpkeepResponse*` uses in `src`. `PriorityChoice` and `PriorityScript` would say what they are; do it by script in a quiet week.

### core_rest-7. Six versions of "creatures that should be dead, die", with small differences (refactor and latent bug, high)
- **READ side by side.** exec_vs_rollout-9 pairs two of them; the full set is:

| Function | Opponent-death watchers | Death-counter record | Owner's graveyard | Auras on the dead creature |
|---|---|---|---|---|
| `GameEngine::CheckStateBasedActions` GE:2527 | not called | yes | by player only | left attached |
| `SbaKillDeadCreatures` SE:46268 | not called | yes | second head too | left attached |
| `CounterPingKillAt` SE:46237 | not called | yes | second head too | left attached |
| `SweepZeroToughnessSba` SE:23872 | called | yes | second head too | left attached |
| `dmgrx::SbaPass` DamageReflection.h:270 | called | **no** (`TotalCountersOn`) | by player only | cleared, then swept |

  The sixth is the loop inside `ResolveAllCreaturesMinusX` (SE:46448). It calls the watchers (before the other death triggers), records the counters, uses the owner's graveyard and leaves Auras attached. COUNTED: five definitions of that eight-field struct.
- **What the gaps do.**
  - "Not called" means Massacre Wurm's "that player loses 2" is skipped for an opponent's creature that dies this way. The comment in `SweepZeroToughnessSba` says every other death site calls it. Three do not.
  - `TotalCountersOn` instead of `DyingCountersTotal` (SE:5404) skips recording the counters of a card with `dies_put_counters_on_own_creature_shuffle_self`, so in a damage-reflection deck its death trigger would have no record to read.
  - Both are INFERRED latent: I did not find a suite deck that joins the two cards needed.
- **Change.** One `struct DeadCreature` with a factory `CaptureDeath(const Permanent&)`, and one `FinishDeaths(state, died, unearthed, why)` that detaches, logs, fires `OnCreatureDies` and then `FireOppCreatureDies`. The callers keep only their own choice
  of who dies. This is the first concrete step of rules.md item 2 (`LeaveToGraveyard`). Put the shared code in with today's differences as flags, then remove the flags one at a time.
- **Size** about 130 lines removed. **Play:** the first step is byte-identical; each flag removed may move a Massacre Wurm or reflection deck. **Risk** low, then medium. **Effort** M.

### core_rest-8. Deletable items with no production caller (dead code, medium)
COUNTED by a word grep over `src`, `test`, `scripts`, `tools`. All byte-identical unless noted.

| Item | Where | Evidence | Lines |
|---|---|---|---|
| `DelayedGainResults.h` (whole file) | `src/core/` | included only by `test_searing_legacy_deaths.cpp`; added by the 2026-12-19 Triple squash (`711237fcd`) | 132 + its tests |
| `OrderedTutorFrontier.h`, `OrderedTutorChoices.h` | `src/core/` | included only by `test_ordered_tutor.cpp`; same squash. The live code uses `OrderedTutorPackages.h` | 201 + its tests |
| `CardOwnersHand` | `CardOrigins.h:16` | no use | 5 |
| `HasTriadUpkeepSource` | `UpkeepPriority.h:577` | no use | about 10 |
| `EffectiveLandDefIf` | `LandAbilityLoss.h:48` | no use | 3 |
| `TakeLandFromLibrary` | `LandSearch.h:703` | named only in a comment (`:729`) | about 20 |
| `Tier2Overflow::Bytes_` | `Tier2Overflow.h:161` | no use | 1 |
| `ExpireExilePlayPermissions` | `TriadPermissions.h:57` | one unit test only | 4 |
| `GameState::consecutive_passes` | `GS:550` | never assigned; read by `Dominance.h:1063`, two dumps in `TurnSolver.cpp` and `DecisionProviders.cpp:58221` | 5 |
| `GameState::priority_player_index` | `GS:505` | only ever set to 0 (`GoldFishRunner.cpp:3047`, `main.cpp:12271`) | 7 |
| `observes_opponent_top` | `CardOrigins.h:160` | starts true, only ever set to true, so the test at `:219` always passes | 4 |
| Counter overflow path | `Permanent.h:56, 88-95, 135-156` | storage is one entry per type and a `static_assert` covers the enum. Also delete the check at `test/regression.sh:867` and the test lines | about 40 |

- For the first two rows, ask the Triple owner whether they were scaffolding for unfinished work. A test-only file is dead unless a plan names it; COUNTED: nothing else in the snapshot, `docs/` included, names any of the three headers.
- `priority_player_index` and `consecutive_passes` are folded in `Dominance.h`, so its signatures change value but not meaning. The control-mode branch (`docs/design/control-scoring-mode.md`) may want both: check there first.
- **Keep:** `RingCanBeBlockedBy` and `RingBecameBlocked` (`Ring.h:100-107`). Only tests call them, but the comment says they are the hook for a future blocking host. Keep `Step::DeclareBlockers` for the same reason.
- `IndexCarry.h` `at_turn_start` and `BeginTurn()` have no caller, but `docs/design/index-carry-screening.md:308` lists them as pending. Not dead yet.
- **Effort** S.

### core_rest-9. Group the searched pins in `GameState` (refactor, medium)
- **COUNTED.** `GameState` is 2,064 bytes (`Dominance.h:776`). It declares 49 `scripted_*` pins across about 1,900 lines. 27 are cleared at untap by name, in both `GE:478-672` and `TurnSolver.cpp:100312-100501`; the two lists agree exactly today.
- The other 22 are cleared elsewhere: echo, upkeep tutor, horn, suspend, dredge, Klothys, Keranos, face up, crossing lands, shrine crossing, discard, Vial, saga and similar. Nothing in the declaration says which group a pin belongs to.
- **Change.** `struct TurnPins { ... };` for the 27 and `struct BoundaryPins { ... };` for those consumed by an upkeep or end step. Let `GameState` inherit from both, so every `state.scripted_x` still compiles. The untap reset becomes `static_cast<TurnPins&>(state) = {};`.
  Use the same base-class approach as runner_main-5's `DeckTraits`.
- **Gain.** A new pin is reset in both worlds as soon as it is declared in the right group. About 45 lines go. It also gives the keys one object to fold.
- **Care.** Grouping changes padding: the fields are hand-placed into holes, and the size is asserted. Order members by size inside each struct and re-measure. Defaults must equal the reset values; most are -1, and the vectors and the Mihail record clear to empty.
- **Play:** byte-identical. **Risk** low. **Effort** M. Land it in a quiet week: any branch that adds a pin will conflict.

### core_rest-10. Prevent Damage's payment policy: 13 settled switches in one header (dead code, medium)
- **COUNTED** in `DamageEvents.h`: `MTG_PD_` `FLOAT_FLUSH` (416), `PAIN_PAY` (669), `LINE_OK_EXACT` (694), `BATCH_TIMING` (716), `BATCH_BARBS` (724), `DEFER_C_GENERIC` (740), `PAIN_DEFER` (960), `DEFER_LINE` (978), `USEFUL_LINE_OK` (994),
  `HARM_LINE_REPAIR` (1010), `LINE_HOLD_SEARCH` (1032), `FLOAT_LINE_REPAIR` (1042), `NONEXACT_LINE_FALLBACK` (1616). All default ON. No script uses any `MTG_PD_` flag; only five unit-test files do.
- Each comment calls the off side the old behaviour, usually with the seed it got wrong. They are adopted fixes, not open questions, and their combinations are not tested.
- **Change.** Delete the switches, their `HeuristicArm` ids and the off branches in one landing, along with test cases that pin the off side. **Keep** `g_play_legacy_pain_pay`: references recorded before pain deferral replay with it (`main.cpp:14073`).
  Keep the `MTG_PD_PAY_STATS` and `MTG_DMG_EVENT_VERIFY` diagnostics. This is a ready batch for providers.md item 5.
- Then move the payment policy (about lines 600-1640) into `PainAwarePayment.h`. It is a payer policy for one deck family, while the first 600 lines are the general damage-event model that every deck compiles.
- **Size** about 90 lines of code and 13 lever ids. **Play:** byte-identical. **Risk** low. **Effort** S for the switches, M for the move.

### core_rest-11. `SpellEffects.cpp` payment and cache switches, sorted (dead code, medium)
READ from the comments; COUNTED for users in `src`, `test`, `scripts`, `tools`, `docs`.

| Switch | Line | State | Advice |
|---|---|---|---|
| `MTG_NO_COLOR_COLLAPSE` | 5532 | off; "byte-identical either way" | delete, keep the collapse |
| `MTG_NO_TAP_DUP_COLLAPSE` | 5203 | off; turns off an adopted fold | delete |
| `MTG_FLOW_PRUNE_MEMO_GATED` | 5462 | off; brings back a measured defect | delete |
| `MTG_MANA_CACHE_BF_GATE` | 7877 | off; the old 64-permanent gate; used nowhere else | delete with its uses at 7916, 8157, 8387 |
| `MTG_MANA_CACHE_SRC128` | 7879 | on; kept "for A/B checks" of the old limit | delete |
| `MTG_LEGACY_MANA_CACHE_ACROSS_GAMES` | 7556 | off; restores results that depended on batch order | delete |
| `MTG_COIN_TREASURE_CAP_OLD` | 4849 | **on**, despite the name | make permanent and drop the name |
| `MTG_TAP_SCALED_LAST`, `MTG_TAP_TRIM` | 5052, 8170 | off | **keep for now**: `docs/design/analysis-Stompy Surprise.md` (line 552) records -0.158 turns in training and -0.043 held out for a group of levers that includes these two, and says to re-measure on the adopted leaf before deciding |
| `MTG_MANA_CACHE_X_TRAITS`, `_X_PAYCTX` | 7499-7500 | off | **not dead**: see below |

- **An open item that has gone quiet.** The comment at 7493-7498 (2026-11-03) records 40 cache hits in one Niv-Mizzet Combo game whose mana **colours** differ from a fresh solve; either of the last two switches removes them.
  `docs/design/budget-rebalance-checkpoint.md:112` lists it as "user's call": no work-unit effect was measured, and the key cost falls on the hottest path. I found no recorded answer. This one is a decision for the user, not a cleanup. Cheaper middle way: fold the context only for calls that return leftover colours.
- **Size** about 60 lines removed. **Play:** the deletions are byte-identical at defaults. **Risk** low. **Effort** S.

### core_rest-12. `CounterList` as an array indexed by type (inefficiency and simplification, medium)
- **READ** `Permanent.h:58-133`: seven `{type, count}` pairs plus a length, 60 bytes, with at most one entry per type. `operator==` compares in insertion order, so two boards holding the same counters added in a different order are unequal. `KeyFragment()` exists to avoid
  that by walking types in order, and builds a `std::string` to do it. COUNTED: 27 uses of `KeyFragment()` in `src` and `test`.
- **Change.** `std::int16_t m_count[7]` plus a "present" bitmask: 16 bytes. `Add` is one addition, equality ignores order, and a numeric hash replaces the string in keys that allow it. Provide a small iterator that yields `{type, count}` so range loops keep working. The class comment says the enum has five
  values; it has seven.
- **Second step.** Twelve or so counters are separate `int` fields (`charge`, `verse`, `lore`, `storage`, `ice`, `age`, `spore`, `fade`, `quest`, `hone`, `time`, `loyalty`; `Permanent.h:935-1031`), while `oil` is already `int16_t`. Making them 16-bit saves about 24 bytes. Together roughly 65 of `Permanent`'s 368 bytes.
- This is the "second step" that perf_hot-5 leaves open, so measure them together. Counts must be capped: check infinite-loop decks (Melira Pod) before choosing 16 bits.
- **Play:** may move play slightly, because boards that used to miss the memo will now match; treat as a play change. If the iterator yields type order instead of insertion order, check any loop that stops early. **Size** about 60 lines simpler. **Risk** medium. **Effort** M.

### core_rest-13. Repeated blocks in `EffectHandler.cpp` (refactor, low)
- **COUNTED** the "which player does this target" block (rider, then the first player target): 6 copies of its first line, five of them inside `ResolveImpl` (598 lines, EH:468-1065). Use `int TargetPlayerOf(const StackEntry&)`.
- **READ** "find the permanent that just entered by number and act": in `EnterBattlefield` for the enter triggers, face up and evoke (EH:221, 256, 269). One local helper; `BattlefieldIndexOfNumber` serves where only the number is compared.
- **READ** the draw-and-log block is written twice inside `ResolveDirectDamage` (EH:1155 and EH:1364). Add one `DrawForSpell(state, entry, n)`.
- **READ** a bounce spell whose target is gone goes to `players[controller].graveyard` directly (EH:637), while the "awaken" twin just below uses `EnterCardOwnersGraveyard`. The direct push skips the owner rule and any graveyard-entry hook. Use the helper.
- Only worth doing as part of exec_vs_rollout-2, which restructures the same function. **Size** about 60 lines. **Play:** byte-identical, except EH:637 for a borrowed card. **Effort** S.

### core_rest-14. `PermAbilityTaps` is a 35-term "is none of these" test (style, low)
- **READ** `Permanent.h:478-513`. A new ability mode that does not tap must be added by hand; if forgotten it silently counts as tapping its source.
- **Change.** A `switch` with no `default`, returning true or false per mode. `-Wswitch` then names any mode left out. Several other properties of a mode are answered the same way elsewhere (SpellEffects_h_4-7 proposes a table for costs); this could be a column of that table.
- **Size** about 35 lines rewritten. **Play:** byte-identical. **Risk** none. **Effort** S.

### core_rest-15. Shorten the state headers' history comments (docs, low)
- **COUNTED** comment-only lines: `GameState.h` 1,904 of 2,817, `Permanent.h` 781 of 1,141, `GameLogger.h` 1,113 of 2,155. `Dominance.h` has about 450 lines of size history between its `Player` and `GameState` asserts.
- Much of it records where a field was tucked into padding and what the size was on a given date ("832 -> 832"). It matters only until the next change, and hides the few facts a reader needs: who writes the field, when it resets, and whether it is in the keys.
- **Change.** One line per field in a fixed form (`set by / reset at / keyed?`), with longer stories moved to a `docs/design/state-fields.md`. Do it group by group while moving fields for item 9 and runner_main-5, not as a separate sweep. Keep user rulings quoted where they are.
- **Play:** none. **Effort** M, spread out.

## Suggested order
1. 1, 2, 3(a) and the safe rows of 8 and 11.
2. 4, starting with `OpponentDeckPool`, then 5.
3. In a quiet week: 9 with runner_main-5, 7 with rules.md items 1-2, 13 with exec_vs_rollout-2.
4. 10, 6, 12 when payment, priority windows or state size are next being worked on.

## Checked and healthy
- The 27 turn-scoped pins are reset identically in the real game and the rollout.
- All 46 chooser hooks are present in both the "nothing installed" test and the search pause.
- `lifechange` (`LifeChanges.h`) is a clean single place for life totals and locks. `FreeTurns.h`, `Player.h` and `DeckLoader.cpp` (apart from item 1) are small and clear.
- `GameState` and its parts use defaulted equality throughout, so no field can be forgotten there.
- Counters, delayed deaths and card origins each have one shared fold function that both keys call.

## Coverage
- **Read closely:** `GameState.h` (all code, comments where needed), `Permanent.h`, `Player.h`, `CardOrigins.h`, `LifeChanges.h`, `TriadPermissions.h` (most), `DeckLoader.cpp`; `GameEngine.cpp` untap, combat, stack and state-based sections;
  `EffectHandler.cpp` 40-1000, 1091-1378, 1820-1900.
- **Skimmed:** `DamageEvents.h` 60-420 and 660-1060, `DamageReflection.h` 20-330, `UpkeepPriority.h` 1-500, `GameLogger.h` declarations and the pause structs, `SpellEffects.cpp` switches only.
- **By script only:** every other `src/core` header (function lists, callers, include counts, switches), and field read and write counts for the four state structs. The script matches by name, so a field sharing its name with another could hide a dead one.
- **Not reached:** the bodies in `SpellEffects.cpp` (tutors, attach triggers, the 1,899-line tap backtracker, the mana cache), `LandSearch.h`, `HandEntry.h`, `OpponentDeck.h`, `FreeTurns.h`, `RevelationPackages.h`, `MemBudget.cpp`, `PoolAllocator.cpp`,
  `HeuristicDefaults.h`, `Library.h` and `Card.h`; the upkeep-response half of `GameEngine.cpp` (837-1320); `EffectHandler.cpp` 1390-1820 and 1900-2628.
