# Target architecture: module graph, god headers, file layout, migration

Snapshot `build/scratch/review2/tree`. Read only: nothing was compiled, built or run. Every build-time effect below is therefore
**modelled**, not timed, except where a repo document is cited.

How the numbers were made:
- **Include graph:** every `#include "..."` under `src/` and `test/unit/` resolved, with transitive closures. 31 engine `.cpp`, 110 headers, 434 test `.cpp`.
- **Reach:** a brace scanner split the headers into 4,410 top-level entities (functions, types, variables). A name-based call graph then gives which `.cpp` files can reach each one. Comments and strings are stripped. Two entities with one name are merged, so reach is **over**-estimated: "one file reaches it" is safe, "all files reach it" is an upper bound. Macro bodies are not seen, so every item called dead was re-checked with a plain `grep -w`.
- **Churn:** `git log --since=2026-11-28 -- src` in the `shrines-rb` worktree: 575 commits, 557 of them touching a `.cpp` or `.h`. "Rebuilds" = engine `.cpp` files whose closure contains a file the commit touched.

---
## 1. The graph today

```
 analyzer (6 cpp) --> runner --> ai <==========> core --> cards
                                 |    (cycle)      ^
   main.cpp ---------------------+-----------------+
```

There is **no cycle between files** (0 found). There is a **cycle between folders**: `core` headers include `ai` headers.

| Upward edge | Why it exists |
|---|---|
| `core/SpellEffects.h:30-32` -> `ai/DecisionProviders.h`, `EngineFlags.h`, `HeuristicArm.h` | `ResolveProvider` (196 uses), unpruned gates, levers |
| `core/DamageEvents.h:63` -> `ai/DecisionProviders.h` | two `ResolveProvider(s).SelfDamageUseful` calls (:824, :1368) |
| `core/GameLogger.h:3` -> `ai/HeuristicArm.h` | three lever reads (:1722, :1745, :2123) |
| `core/OpponentDeck.h:23` -> `ai/EngineFlags.h` | one function, `FreeTurnHurdlesOn` (:453) |
| `core/FreeTurns.h:44` -> `ai/EngineFlags.h` | the same function (:460) and one lever |
| `core/UpkeepPriority.h:3-5` -> `ai/TurnSolver.h`, `AIEngine.h`, `ManaPayment.h` | it is really an `ai` file: holds a `TurnSolver::PreTap`, builds an `AIEngine` (:24, :542) |
| `core/GameEngine.cpp`, `EffectHandler.cpp`, `SpellEffects.cpp`, `FlagRegistry.cpp` -> `ai/*` | `.cpp` only, harmless for builds |

So `core` and `ai` are one module in practice. Three headers are also **fragments**: they need names declared earlier in `SpellEffects.h`, so they are included partway down it:
`DamageEvents.h` (:2466), `DamageReflection.h` (:46751), `LandSearch.h` (:69701).

### Which headers force the rebuilds

| Header | Lines | Commits in 30 days | Engine `.cpp` rebuilt | Tests reached | Product | Rebuilds this header alone caused |
|---|---|---|---|---|---|---|
| `ai/HeuristicArm.h` | 2,589 | 107 | 24 | 417 | 2,568 | **1,220** |
| `ai/DecisionProviders.h` | 7,838 | 111 | 18 | 383 | 1,998 | **355** |
| `core/SpellEffects.h` | 73,845 | 88 | 16 | 342 | 1,408 | **354** |
| `ai/DecisionProvider.h` | 6,360 | 60 | 18 | 383 | 1,080 | 20 |
| `cards/CardDatabase.h` | 6,985 | 39 | 25 | 421 | 975 | 141 |
| `ai/TurnSolver.h` | 5,520 | 32 | 20 | 347 | 640 | 188 |
| `core/GameState.h` | 2,816 | 23 | 22 | 419 | 506 | 22 |
| `ai/ManaPayment.h` | 1,852 | 29 | 11 | 149 | 319 | 101 |

The last column is what counts: rebuilds that would not have happened had that header been untouched in the commit. `GameState.h` and
`DecisionProvider.h` look bad by size but almost always change together with something else.

### What the two cheap steps buy (model)

| | Engine `.cpp` rebuilt per commit | Commits rebuilding 15 or more | Commits rebuilding `TurnSolver.cpp` |
|---|---|---|---|
| Today | 10.8 | 245 of 557 | 415 |
| + levers by area (architecture-2) | 8.8 | 204 | 392 |
| + provider header split (architecture-1) | **7.4** | **151** | **345** |
| Upper bound if `SpellEffects.h`, `TurnSolver.h`, `EngineFlags.h` never caused one | 5.9 | 103 | 332 |

`TurnSolver.cpp` itself is edited in 288 of the 557, so header work alone cannot fix the edit loop for it. That needs architecture-3 and -6.

---
## 2. Findings

### architecture-1. Split `DecisionProviders.h`: engine code needs its access functions, not its 92 classes
- **Where:** `src/ai/DecisionProviders.h` (7,838 lines; 6,035 are type bodies). Included directly by 13 files under `src/`.
- **Evidence:** I listed the names from this header that each engine file uses. Apart from `DecisionProviders.cpp`, the only file under `src/` that names a deck's class in code is `runner/GoldFishRunner.cpp` (four `dynamic_cast`s, :75, :107, :199, :209). Everything else uses about 15 functions: `ResolveProvider` (:7561), `SelectDecisionProvider`, `DecisionUnpruned`, `ProviderSecondMainLive`, `M2FixModeFor`, `RankedTutorCandidates` and similar. Yet 94 of the header's 111 commits last month changed only class bodies, and each rebuilt 18 engine files.
- **Change:** move everything except `class GenericProvider` onward into a new `ai/ProviderAccess.h`. `DecisionProviders.h` includes it and keeps the classes, so all existing includes still work. Then change the include to `ProviderAccess.h` in the engine files that name no class. The free declarations placed between classes move too (for example :3224-3230, :4326-4329, :5064-5107, :7797).
- **Gain:** a new hook override in one deck's class rebuilds 2 engine files, not 18.
- **Size:** about 1,300 lines moved, about 12 include lines changed. **Play:** byte-identical; `mtg` should have the same SHA-256. **Risk:** low, a missed name is a compile error. **Effort:** S.
- **Tests:** 254 of 434 test files name a concrete class, so they keep the full header.

### architecture-2. Give each area its own lever block; 101 of 107 lever commits need no header everyone includes
- **Where:** `src/ai/HeuristicArm.h:32` (enum) and `:1302` (names). Known from the first review (providers 7). New here: the evidence that the split works, and a design that keeps the hot read unchanged.
- **Evidence:** of 1,229 slots, 607 are named only in `DecisionProviders.cpp`, 306 only in `TurnSolver.cpp`, 28 only in `ManaPayment.cpp`; 14 are used in several files. Of last month's 107 commits here, 90 touched slots of a single `.cpp`, 11 slots of several `.cpp` files, 6 a slot read in a header.
- **Change:**
  1. `core/Lever.h`, almost never edited: `t_arm` with a **fixed capacity** (say 2,048), `Flag(int slot, bool)`, `Clear`, `Unset`, and the base offset of each block.
  2. `ai/levers/ProviderLevers.h`, `SearchLevers.h`, `PayLevers.h`, `CoreLevers.h`: one X-macro list each, starting at that block's base, with a `static_assert` that it fits.
  3. `ai/levers/LeverNames.cpp`: the only file that includes all four; it holds `Name` and `SlotOf`.
  4. Move it to `core/` so `GameLogger.h` and `SpellEffects.h` no longer point up into `ai`.
- **Traps:**
  - Five places walk the whole array: `TurnSolver.cpp:165296`, `:16739`, `ManaPayment.cpp:19117` (its comment says this was most of the digest's cost), `BatchRunner.cpp:1078`, `:2579`. With a fixed capacity they must walk only the used part of each block, or they get slower.
  - Slot order changes those hash values. Play is unchanged except through a 64-bit collision; the `hf=` field in `[statedump]` lines changes.
  - `cmake/FlagRegistry.cmake` finds names as quoted `"MTG_..."` literals in `.h/.hpp/.cpp/.inl`. The macro must take the quoted name, not build it with `#`, or the typo check loses it.
- **Gain:** the largest single item: 1,220 engine rebuilds a month upper bound; 10.8 -> 8.8 per commit in the model.
- **Size:** about 2,500 lines moved. **Play:** no change expected; not binary-identical. **Risk:** medium-low. **Effort:** M. **Conflicts:** every branch that adds a lever; see section 4.

### architecture-3. First cut of `TurnSolver.cpp`: the viewer line checker needs about ten helpers
- **Where:** `src/ai/TurnSolver.cpp:167376-172239`: `LineSummaryOfPlan`, `BoardActivationIllegalReason`, the `*Match` / `*Assign` helpers, `CheckLine`, `CheckPreTapsPositional`, `CheckLineExact` (3,528 lines on its own).
- **Evidence:** the first review's cold seam ran to the end of the file. That is the wrong cut: the test seams after :172240 use 270 file-local symbols. This block alone (4,864 lines, 21 definitions) uses **18 names** from the rest of the file, 8 of them accidental matches (`g`, `t`, `on`, `pool`, `catch`, ...), and exports **one** (`LineSummaryOfPlan`). The real imports are `AuraPlanHostBase`, `AuraPlanHostKeyOn`, `IsCreatureAuraCast`, `ComputeAvailableColors`, `EffectiveCost`, `FaceUpActionRealName`, `PermAbilityTapDebitOf`, `PlayLandByName`, `SubtractPoolClamped`; `TapForCostDirect` is already declared in `TurnSolver.h`.
- **Change:** move the block to `ai/search/LineCheck.cpp`. Declare those nine helpers in a small `ai/search/TurnSolverInternal.h` and drop `static` from them.
- **Gain:** a viewer-protocol edit no longer recompiles the 692 s file. It also creates the internal header later cuts need.
- **Size:** 4,900 lines moved, about 20 written. **Play:** none; `CheckLine` serves human play and has no caller in the search. **Risk:** low. Losing `static` can stop the compiler inlining a helper that had one caller, so compare instruction counts once. **Effort:** S.

### architecture-4. `CardDatabase.h` pulls the whole JSON library into almost every file for two declarations
- **Where:** `src/cards/CardDatabase.h:13`, used only at :6957-6958 (`BuildCardFromJson(const nlohmann::json&)`, `BuildParamsFromJson(const nlohmann::json&)`).
- **Evidence:** `grep nlohmann` in the header gives those three lines. 25 engine files and 421 tests include this header. Nine files that really use JSON include it themselves; `ExhaustiveKeep.cpp` gets it through `BucketPolicy.h`.
- **Change:** `#include <nlohmann/json_fwd.hpp>`, which v3.11.3 ships. Add the full include to `test/unit/test_placeholder_reads.cpp`, the one user found without its own.
- **Gain:** one of the largest third-party headers leaves every parse and the test precompiled header. This helps the roughly 20 small engine files and the tests, not `TurnSolver.cpp` (17 s parsing of 692 s, `compilation-profile-2026-11-30.md`).
- **Size:** 2 lines, plus any standard includes that arrived through it. **Play:** byte-identical. **Risk:** low, but watch the Windows build for missing standard headers. **Effort:** S.

### architecture-5. `DecisionProviders.cpp` splits far more easily than `TurnSolver.cpp`: 123 shared helpers in 91,553 lines
- **Where:** `src/ai/DecisionProviders.cpp`. The first review (providers 8) proposed new files for new decks only. The coupling count supports moving old ones too.
- **Evidence:** I took each class with the file-level helpers it reaches. **1,356** helpers (19,470 lines) are reached by one class only. Only **123** (1,934 lines) are reached by two or more. Another 495 (8,365 lines) are reached by no class; they are free functions for the engine and the deck routing.
- **Order, by private code and few shared helpers** (class + private helpers / shared helpers / other classes inside its line range):

| Provider | Lines | Shared | Foreign |
|---|---|---|---|
| Cyclone (50076-52666) | 2,351 | 6 | 0 |
| Maze's End (83433-85564) | 1,826 | 5 | 0 |
| Shades (29611-31653) | 1,749 | 4 | 0 |
| Blood Sun (85824-87543) | 1,726 | 3 | 0 |
| Fungus (65081-66512) | 1,365 | 1 | 0 |
| Treasure Hunt (15841-17378) | 1,253 | 4 | 0 |
| Fluctuator (45164-46494) | 1,098 | 3 | 0 |
| Stompy (54055-55230) | 1,043 | 2 | 0 |
| Bruna (47003-48235) | 1,024 | 4 | 0 |
| Dragonstorm (21655-22846) | 949 | 2 | 0 |
| Melira Pod (76102-77155) | 950 | 2 | 0 |
| Niv-Mizzet Combo (79102-79770) | 788 | 0 | 0 |

- **Change:** first move the 123 shared helpers to `ai/providers/ProviderCommon.{h,cpp}`, small ones `inline`. Then one file per deck, a few per landing. Leave scattered ones (Snow, Mirrorwing, Sea Creatures, Storage Lands: 37-62 foreign classes inside their range) until someone works on that deck.
- **Gain:** the twelve above take about 16,000 lines out. `build.sh:163` gives this file about 3 GB peak memory; pieces of a few thousand lines can compile side by side.
- **Play:** none intended, not binary-identical. **Risk:** a helper on a hot path may lose inlining (Release has no LTO; PGO does). A file-local `static` counter must not be duplicated. **Effort:** M for the common file, S per deck.

### architecture-6. The rest of `TurnSolver.cpp`: move four functions, not four regions
- **Evidence:** I counted file-local symbols crossing every 2,000th line. In the middle of the file (22,000-104,000) between 735 and 1,327 symbols defined above are used below. Region cuts therefore need a very large shared header. The first 40,000 lines alone export 1,210 symbols, 470 of them mutable variables. The file has 1,335 file-level variables (447 `thread_local`, 540 atomic).
- **But the four largest functions each export one name:**

| Function | Lines | Local symbols it uses |
|---|---|---|
| `CollectActions` (:50581) | 16,063 | 253 |
| `ApplyPlanDirectBody` (:87945) | 11,341 | 267 |
| `AppendSubdecisionAxes` (:117247) | 9,798 | 204 |
| `EnumeratePlansCoreOnBoard` (:104073) | 7,885 | 593 |

  Together 45,087 lines (26% of the file) using 1,090 distinct names: 734 functions, 270 variables, 85 types.
- **Change:** grow `TurnSolverInternal.h` with the functions, in this order: `CollectActions`, `ApplyPlanDirectBody`, `AppendSubdecisionAxes`. Reconsider before `EnumeratePlansCoreOnBoard`. Small helpers go in as `inline`; variables become `extern thread_local`, **with `constinit`**, because `HeuristicArm.h:2541` records that a dynamically initialised `thread_local` costs a guard call on every access.
- **Do first:** delete settled experiments (search 8). Every one removed is a symbol that need not cross.
- **Trap:** `axes_materialize(__LINE__)` (:122780 and 14 more) makes the object file change when lines shift, so binary comparison is no proof for this file.
- **Size:** 37,000 lines moved for three. **Play:** none intended. **Risk:** medium, search speed; compare instruction counts with `MTG_PGO=0` on both arms, stop if it costs. **Effort:** L.

### architecture-7. `SpellEffects.h`: cut it into ordered part files, then narrow who includes which
- **Evidence:** 1,949 inline functions, 54,480 lines of bodies. By how many engine files can reach them:

| Reached by | Functions | Lines |
|---|---|---|
| nothing in the engine | 26 | 174 |
| 1 file | 286 | 6,317 |
| 2 files | 588 | 18,636 |
| 3-10 files | 446 | 11,282 |
| 15-16 files | 612 | 18,327 |

  So **two thirds of the bodies serve ten files or fewer, but are parsed by sixteen.** The largest pairs are `TurnSolver` + `GameEngine` (8,459 lines) and `TurnSolver` + `EffectHandler` (3,758). At the other end, `KeepModelTrainer.cpp` includes 73,845 lines for `PlaceholderFeaturesOn` and `ZoneCardIf` (:149, :155), and `BatchRunner.cpp` for a few audit counters (:2054-2056).
- **A limit:** a core of 693 mutually connected entities (35,913 lines counting types; `FireOwnEtbTriggersBody`, `FireEtbWatchers`, `FireOnCastTriggers`, `ComputeLordBonus`, ...) cannot be separated by moving text.
- **Change, stage A (pure cut):** `core/effects/00_zone.h ... NN_ripple.h`, consecutive slices in today's order; `SpellEffects.h` becomes the list of includes. Slices of 3,000-5,000 lines at topic borders. The compiler sees the same text.
- **Stage B:** `KeepModelTrainer.cpp`, `BatchRunner.cpp`, `KeepModel.cpp` include only what they use. The two placeholder helpers go in a small `core/ZoneCard.h`.
- **Stage C:** move single-user functions into their user's `.cpp`. Of the 286, **164 (2,561 lines) appear in no other file and in no test**: 110 for `TurnSolver.cpp` (`PerformPodActivate` :31238, `SamePlanLandTapMirrorCredit` :53198, `ApplyGraveyardPlayAbility` :23365, `ApplyPersistLoop` :30328, `CounterHarvestSubsets` :72628), 12 for `DecisionProviders.cpp` (`ProjectEtbDestroyK` :33155), 15 for `SpellEffects.cpp`, 11 for `ManaPayment.cpp`, 5 for `Combat.cpp`. The function stays visible to its only caller, so no inlining is lost. This gets round the inlining limit that stopped backlog B4 item 2.
- **Do not** move two-file bodies out of line without measuring; that is the case B4 warned about.
- **Play:** A and C byte-identical in intent; A should give the same binary. **Risk:** A low; its cost is conflicts. **Effort:** A M, B S, C M.

### architecture-8. Take `Action` and `Plan` out of `TurnSolver.h`
- **Where:** `struct Action` (:102, 1,001 lines), `TurnSolver::Plan` (:1593-2570), `TurnSolver::PreTap` (:1543), then a 3,948-line class.
- **Evidence:** 20 engine files get `TurnSolver.h`. `Combat.cpp`, `LandPlay.cpp`, `EffectHandler.cpp`, `GoldFishRunner.cpp` and all five analyzer files never name `TurnSolver` in code, except one mention in `LandPlay.cpp`; they receive it through `AIEngine.h:9` or `ManaPayment.h:24`, whose own comment reads `// Action`. `AIEngine.h:233` and `ManaPayment.h` need only `Action`, `Plan` and `PreTap`. Of 344 static member functions, **215 are named only in `TurnSolver.cpp` and tests** (60 in no test), yet declaring one rebuilds 20 files.
- **Change:** (a) `ai/Action.h` with `Action`, `CastRiders`, `ContPins`; (b) `ai/Plan.h` with `Plan` and `PreTap` at namespace scope, and `using Plan = ::Plan;` in the class; (c) point `ManaPayment.h`, `AIEngine.h`, `ManaOracle.h` at them where that suffices; (d) declare the 60 truly internal helpers in `TurnSolverInternal.h` as they are touched.
- **Gain:** up to 188 rebuilds a month (table in section 1). **Size:** 2,100 lines moved. **Play:** none. **Risk:** low; `Plan` may use other nested types, which must move with it. **Effort:** M.

### architecture-9. Break the `core` -> `ai` cycle with four small moves
Do these after 1 and 2, which remove the heavy part.
1. `UpkeepPriority.h` -> `ai/` (675 lines; included by four `.cpp` files). A move.
2. `FreeTurnHurdlesOn` (`EngineFlags.h:61`) -> `core/`, so `OpponentDeck.h` and `FreeTurns.h` drop `EngineFlags.h` (3,791 lines, 227 flag readers).
3. `DamageEvents.h` needs only `ResolveProvider`: include `ProviderAccess.h`.
4. Put `DecisionProvider.h` and `ProviderAccess.h` in a `policy/` folder between `core` and `ai`. The interface already lives below the search in spirit: `core` asks it questions.

Then a 20-line check (no `core/*.h` including `ai/`) keeps it so. **Play:** none. **Effort:** S each.

### architecture-10. Some gates find code by file path and would fail, or pass wrongly, when code moves
Fix these in the same commit as the move, or before.

| Check | Depends on | When code moves |
|---|---|---|
| `test/check_plan_sig_lockstep.py:16` | both signature builders in `TurnSolver.cpp` | throws |
| `scripts/provider_audit.py:121` | `^class XProvider` in `DecisionProviders.h` | misses classes in other headers, **silently** |
| `scripts/deck_compare.py:1536` | card names in `DecisionProviders.cpp/.h` | fewer hits, **silently** |
| `scripts/deck_compare.py:565-570` | `RawAt` counts per file | refuses |
| `test/explain_game_selftest.py:60` | text of `src/main.cpp` | fails |
| `cmake/EngineFingerprint.cmake:25`, `FlagRegistry.cmake:31` | extensions `.h .hpp .cpp .inl` | recursive, so new folders are fine; **a `.inc` file would be in neither** |

- **Already broken:** `CARRY_RAWAT_SITES` says 3 sites in `TurnSolver.cpp`; `grep -c '\.RawAt('` gives 11 lines, and eight unlisted files under `src/` have calls (17 lines in `ManaOracle.cpp`, 14 in `DecisionProviders.cpp`). The index carry therefore always refuses: safe, but the saving is gone.
- **Change:** have the scripts read `src/ai/**` rather than one file. Never use `.inc` for a split. **Play:** none. **Effort:** S.

### architecture-11. Deletable now: 26 header functions nobody calls, and six switches that do nothing
Checked with `grep -w` over `src`, `test/unit`, `scripts`: the only hits are the definition, a forward declaration, comments, or another function in this list.

- **`SpellEffects.h`:** `EtbDestroyAnyLegal` (:24802, and :1600), `OilCountersOn` (:28671), `ApplyConvokeTaps` (:30484), `ConvokePipColorOf` (:30623), `TopLibraryMV` (:42367), `ExileTopLibrary` (:42378), `StageTopLibraryCard` (:42389), `UntapManaSources` (:42773), `StealSourceTapCount` (:45859), `ResolveSacNamedSourceId` (:48313), `BigFloatUsableNow` (:58593), `BigFloatMayBeUsable` (:58601), `DefaultSagaChapterTarget` (:64261).
- **Other `core`:** `HasTriadUpkeepSource` (`UpkeepPriority.h:577`), `TakeLandFromLibrary` (`LandSearch.h:703`), `EffectiveLandDefIf` (`LandAbilityLoss.h:48`), `CardOwnersHand` (`CardOrigins.h:16`), `ComboOffFinishActive` (`GameLogger.h:2077`).
- **`EngineFlags.h`:** `ExecSite8ContInlineOn` (:221), `DrawHeldDropReplayOn` (:1429), `M2FixpointEnabled` (:1958), `M2FixpointMode` (:1992), `M2FixpointCap` (:2001), `ExecPutDeferredEnabled` (:2399), `AcqDigEnabled` (:2572), `ExecCleanBpDeferredOn` (:3293).

About 185 lines. **Play:** byte-identical. **Effort:** S.

- **The flags matter more than the lines.** Those readers were the only ones for `MTG_EXEC_SITE8_CONT_INLINE`, `MTG_DRAW_HELD_DROP_REPLAY`, `MTG_EXEC_PUT_DEFERRED`, `MTG_EXEC_CLEAN_BP_DEFERRED`, `MTG_ACQ_DIG` and `MTG_M2_FIXPOINT_CAP`. Setting them changes nothing, yet the first five are documented as default ON. (`MTG_M2_FIXPOINT` itself is live, through `M2FixModeFor`, `DecisionProviders.h:7618`.) The first four are also job levers, so an A/B on them compares a build with itself (same fault as providers 6).
- **Before deleting:** `MTG_ACQ_DIG` is marked "ADOPTED default-on (USER, 2026-08-19)". I did not trace whether its behaviour was built in or lost when its caller went. Establish that first; if it was lost, the USER should know.
- **Stale comments:** about 30 name `ComboOffFinishActive()` as the live gate, and `TurnSolver.cpp:51722` and `:97837` say `ApplyConvokeTaps` does the tapping in both worlds.
- **Not dead:** `NoteHiddenEvent` (`LinePayProbe.h:55`) has no caller here but its comment says the control-mode branch uses it. `Profiler.h` functions are called through macros.
- **Test-only headers:** `DelayedGainResults.h`, `OrderedTutorChoices.h`, `OrderedTutorFrontier.h` (333 lines) are included only by two tests. I did not establish whether they await wiring; ask before deleting.

### architecture-12. The unit tests' precompiled header is rebuilt by 44% of commits
- **Where:** `CMakeLists.txt`, `MTG_TEST_PCH_HEADERS`: eight engine headers whose closure is 53 headers, 128,015 lines.
- **Evidence:** 246 of 557 commits touch that closure, and each invalidates all 433 test files (about 164 core-minutes in the 2026-11-30 profile). Without `HeuristicArm.h` and `DecisionProviders.h` it would be 152.
- **Change:** after 1 and 2, put `ProviderAccess.h` and `Lever.h` in the precompiled header and let the 254 tests that name a class include `DecisionProviders.h`. They would then parse 6,000 lines each, so time one build before keeping it.
- **Play:** none. **Risk:** clean builds could get slower. **Effort:** S. Matters mainly for Windows CI and the overnight tier.

---
## 3. Target layout

```
src/
  cards/      CardDatabase.h (json_fwd only)
  core/       GameState, Permanent, Library, Lever.h, ZoneCard.h, GameEngine, GameLogger
    effects/  00_zone.h ... NN_ripple.h; SpellEffects.h lists them in order
  policy/     DecisionProvider.h (interface), ProviderAccess.h (lookup, gates)
  ai/
    Action.h  Plan.h  ManaPayment  ManaOracle  Combat  LandPlay  AIEngine
    levers/     ProviderLevers.h SearchLevers.h PayLevers.h CoreLevers.h LeverNames.cpp
    search/     TurnSolver.{h,cpp}  TurnSolverInternal.h  LineCheck.cpp
                CollectActions.cpp  ApplyPlan.cpp  PlanAxes.cpp
    providers/  DecisionProviders.h  Routing.cpp  ProviderCommon.{h,cpp}  Cyclone.cpp  MazesEnd.cpp ...
  runner/  analyzer/
```
Allowed direction: `cards <- core <- policy <- ai <- runner <- analyzer`. The `.cpp` files in `core` that call the search stay as they are.

**Not recommended:** one interface class per subsystem, C++ modules, or a unity build. The first adds virtual calls to a compute-bound engine; the last raises peak memory, which is the limit here.

---
## 4. Migration

### Order

| Step | Item | Lines moved | Proof | Effort |
|---|---|---|---|---|
| 0 | 10: make the scripts independent of file paths | 0 | scripts' own tests | S |
| 1 | 4: `json_fwd` | 2 | same `mtg` SHA-256 | S |
| 2 | 1: `ProviderAccess.h` | 1,300 | same SHA-256 | S |
| 3 | 11: delete the 26 functions | -185 | same SHA-256 | S |
| 4 | 3: `LineCheck.cpp` | 4,900 | smoke, instruction count | S |
| 5 | 2: lever blocks | 2,500 | smoke, `--list-flags` equal | M |
| 6 | 8 and 9: `Action.h`, `Plan.h`, folder cycle | 3,000 | same SHA-256 expected | M |
| 7 | 7A, 7B: `SpellEffects.h` parts | 73,800 | same SHA-256 | M |
| 8 | 5: `ProviderCommon`, then decks in groups | 16,000+ | smoke | M |
| 9 | 7C: single-user functions to their user | 2,600 | smoke | M |
| 10 | 6: the big search functions, one per landing | 37,000 | smoke, instruction count | L |

Steps 1-4 are worth doing even if nothing else is. Stop after any step that costs speed.

### Proving a step
- **Pure moves (1-3, 6, 7):** build before and after with the same directory and flags, and compare the SHA-256 of `mtg`. The repo has already seen an unchanged-source rebuild give the same hash (`compilation-profile-2026-11-30.md`). Do not compare `mtg-analyze`: `ExhaustiveKeep.cpp` includes `engine_fp.h`, which changes with any source edit. A different hash is not proof of a play change, but must be explained.
- **Moves between `.cpp` files (4, 5, 8-10):** full smoke, plus a deterministic instruction count on fixed games.
- An equal hash is stronger evidence than smoke. Letting it replace smoke at landing would change the validation rule, so that is the **USER's** decision.

### Making it cheap for other sessions
A text move conflicts with every open branch that edited the moved lines. Do not ask people to resolve that by hand:
1. **Write each move as a script**, `scripts/refactor/<step>.py`, that finds code by **function name**, not line number, and is safe to run twice. Commit the script first, then the result of running it, alone.
2. **A branch owner then replays, not merges:** rebase onto the commit just before the move; for each branch commit, check out its tree, run the script, and commit that tree onto the moved history. Each new commit then holds only the branch's own change, in the new files. Ship this loop with the first script.
3. **Dry-run the script on every active branch's tip** beforehand, so failures surface before the landing.
4. One step per landing, announced, in a quiet window. Steps 5, 7 and 8 touch what everyone edits: `HeuristicArm.h` (107 commits a month), `SpellEffects.h` (88), `DecisionProviders.cpp` (171).

### Cost that is easy to miss
Every step changes the `HEAD:src` tree hash even when the binary does not change. That makes the PGO build stale and trips the freeze check of paused mulligan and value-leaf runs. **Do not land any of these while a generation is paused or running**, and group steps 1-3 in one landing.

### Memory on the 10 GB machine
`build.sh:163` puts the peaks at about 4 GB (`TurnSolver.cpp`) and 3 GB (`DecisionProviders.cpp`). Header steps do not lower them; only 4, 8 and 10 do. After step 8, check whether the staged build is still needed.

---
## 5. What is healthy
- No include cycles between files, and one consistent include style.
- `DecisionProvider` has out-of-line virtual functions, so GCC emits its table in one file; the 485 inline default bodies are not a build problem.
- `GameState.h` is a real hub but rarely the sole cause of a rebuild. Leave it.
- `PlanContext.h` deliberately avoids `Action` and says so. That is the pattern to copy.
- The analyzer's own headers are small and layered correctly.

## 6. Coverage
- **Computed over the whole snapshot:** include graph, reach, churn, seam counts, lever ownership.
- **Read closely:** `CMakeLists.txt`, `build.sh`, the two `cmake/` generators, `EnvFlags.h`, the framework part of `HeuristicArm.h`, the heads of the large headers, the first review's search, provider and tooling reports, and the compilation profile.
- **Skimmed:** backlog B1-B4; the bodies of the big functions (structure only).
- **Not reached:** `main.cpp` (14,501 lines) as a split candidate; `ManaPayment.cpp` / `ManaOracle.cpp` seams; `EngineFlags.h` by area; whether `Plan` needs other nested types to move with it.
- **Not verified by a build:** every gain in time or memory. Reach and seam counts match names, so treat them as good to roughly 5-10%, except where a list was checked by hand.
