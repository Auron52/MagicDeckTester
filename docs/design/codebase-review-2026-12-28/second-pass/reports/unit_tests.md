# Unit tests (`test/unit`)

Size: 434 `.cpp` files and 2 headers, 212,300 lines, 5,619 test cases, about 34,300 `CHECK`/`REQUIRE` statements.
CMake lists every file except `cantrips_main.cpp` once in `mtg-test`; nothing in the folder is unbuilt.

**Overall.** The tests themselves are good: no duplicate names, no duplicate bodies, no always-true assertions found, and very few
near-copies. The problems are around them:
1. 22 tests that report green never run their checks.
2. The same helper code is written out hundreds of times.
3. Half the run time is re-reading `cards.json`; a quarter is one test.
4. State left by one test can reach the next.

**How the numbers were made.** "Counted" means a script over the snapshot (function bodies compared after removing comments and
renaming local variables; test bodies found by brace matching). "Measured" means existing logs: test times from
`build/wt/sl-integrate/scratch/unit_par/808788` (2026-12-05, 4,665 cases, 12-thread box under load), compile times from
`build/wt/panglacial-next/.ninja_log` (2026-12-27). Nothing was built or run. No item below changes play unless it says so.

| # | Item | Value | Effort | Lines |
|---|---|---|---|---|
| 1 | 22 tests never run their checks | high | S | ~10 |
| 2 | Load `cards.json` once per process | high | S-M | -2,700 |
| 3 | One shared fixture header | high | M, by file | -9,000 to -12,000 |
| 4 | Reset engine state before every test | high | S | +30 |
| 5 | Shorten or drop the 90-second test | high | S | ~5 to -30 |
| 6 | Tests that pin switched-off levers | medium | S-M each | -500 now, up to ~10,000 touched |
| 7 | Generator and batch runner have no unit tests | medium | M | + |
| 8 | 75 shipped cards and 62 parameters no test names | medium | M | + |
| 9 | Share objects between test programs | medium | S | ~25 |
| 10 | One lever guard instead of 261 | medium | S, then by file | -1,500 |
| 11 | Remove 36 early exits in `test_worldfire.cpp` | medium | S | -40 |
| 12 | Seven more slow tests | low | S | ~20 |
| 13 | Seam header and unused test hooks | low | S | -80 |
| 14 | File names, grouping, stale text | low | S | small |

---

### unit_tests-1. 22 tests report green without running their checks
**Theme:** bug (tests). **Value:** high.

**(a) Three Worldfire tests look up the wrong default.** They exit unless `EnvOn("MTG_WF_...")` is true, with no second argument, so
an unset flag reads as off. The engine reads the same flags with default ON.

| Test | Flag | Engine default |
|---|---|---|
| `test_worldfire.cpp:669` (exit at 671) | `MTG_WF_BRAINSTORM_BLUE_BANK` | `true`, `TurnSolver.cpp:43831` |
| `test_worldfire.cpp:699` (exit at 701) | `MTG_WF_BRAINSTORM_BLUE_BANK` | `true`, same |
| `test_worldfire.cpp:729` (exit at 731) | `MTG_WF_PONDER_BAZAAR_BANK` | `true`, `TurnSolver.cpp:43836` |

Measured: they took 6, 4 and 4 microseconds in the logged run. So shipped, default-on behaviour looks covered and is not. I compared
every `EnvOn` default in `test/unit` with `src`: these three are the only mismatches.

**(b) 18 viewer tests need `MTG_HUMAN_PLAY=1`, which no automatic run sets.** `HumanPlayActive()` caches the variable once per process
(`GameLogger.h:1638`). `grep HUMAN_PLAY` finds nothing in `CMakeLists.txt`, `.github/`, `test/regression.sh`, `scripts/unit_par.sh`
or `test/lib`. The design notes show it was run by hand on touched files. About 890 lines and 230 assertions:
`test_cantrips.cpp:121,171,234`; `test_triad_permissions.cpp:2704,2744,2764,3011`; `test_extra_turns_big_spells.cpp:207,293,360,454`;
`test_free_cast_sources.cpp:900,1002`; `test_manual_tap_sources.cpp:1605,1653`; `test_beasts_cards.cpp:2962`;
`test_gods_dredge.cpp:386`; `test_midrange_burn_spells.cpp:945`. (360 and 900 make a few checks before exiting.)

**(c) `test_gods_dredge.cpp:25`** exits unless `MTG_GODS_WINLESS_REACH5` is set. That lever is a diagnostic, "not adopted"
(`docs/design/analysis-gods.md:399`). Delete the test with the lever (`DecisionProviders.cpp:33256` and the block after it).

**Change.**
- (a) Remove the three exit lines. Expect that one may fail: they may not have run since the defaults changed.
- (b) Put the 18 in `TEST_SUITE("human-play")`, add a second `add_test(NAME unit-human COMMAND mtg-test -ts=human-play)` with
  `ENVIRONMENT MTG_HUMAN_PLAY=1`, and the same short second call in `regression.sh` (8 of the 18 are in the regression program).
- Replace a silent `return` with a message, so a skipped test is visible.

**Risk:** none to play; some of the 21 may be red when first run. **Effort:** S.

### unit_tests-2. `cards.json` is parsed about 415 times per full run
**Theme:** inefficiency. **Value:** high.

**Evidence.** 443 `LoadFromJson(` calls in 415 test files, nearly all behind a `static bool` private to that file. The function has no
"already loaded" check: it re-reads and re-parses the 1.6 MB file each time (`CardDatabase.cpp:394-405`).
Measured: the first case each file ran in a process took 0.41 s (median); every other case 0.00009 s. Those 421 first cases cost
**182 of 363 CPU-seconds**. A few of them are also genuinely slow tests, so the saving is nearer 160-170 s. Windows CI runs
the same program on one core (`ctest`, `build.yml`).

**Change.** One function in the shared header (item 3):
```cpp
inline void EnsureCards()   // C++17 inline: one static for the whole program
{
    static const bool ok = [] { CardDatabase::Instance().LoadFromJson(
        ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); return true; }();
    REQUIRE(ok);
}
```
Replace the bodies first, keeping each file's own name for the function; that is mechanical. At least 298 of these functions are the
same three-line text in three layouts.

**Risk:** low. Six files call `Register` to add fixture cards (15 calls); they use invented names, and with one load those
definitions stay in place instead of being mixed with later reloads. Check any test that relies on a reload restoring a real card; I
found none. **Effort:** S for the speed, M for tidying all files. **Lines:** about -2,700.

### unit_tests-3. A shared fixture header would remove 9,000 to 12,000 lines
**Theme:** refactor. **Value:** high.

**Evidence (counted).** The files define 4,257 helper functions, 37,600 lines. 311 groups are the same function apart from its name and
local variable names; keeping one of each removes **12,200 lines**, before merging helpers that differ only slightly. Many
carry a file suffix (`DefBs`, `PutGal`, `FindAp`) although each already sits in an anonymous namespace.

| Shared helper | Same-text copies found | Notes |
|---|---|---|
| `EnsureCards()` | 298 | item 2 |
| `Def(name)` | 251 | with and without the load; `std::string` or `const char*` |
| `MakeCard(name, number)` | ~200 | `HandCard`, `Card5`, `C`, `CardN` |
| `Placeholder(name, number)` | ~55 | a card with a name only (`Ph`, 42 copies) |
| `Put(state, name, number, {opts})` | 350 functions push to the battlefield | see below |
| `Hand` / `Lib` / `Grave` | 137 for the hand alone | |
| `ByNumber`, `IndexOf`, `OnBoard`, `CountNamed`, `InHand`, `InGraveyard` | ~250 | `FindNum` alone has 71 |
| `ResolveAll(state)` | 70 | some copies skip an unknown card silently, others fail |
| `CastAction`, `PlanCasts(plan, name)` | ~30 exact, more near | |
| `CheckPermutation`, `UntappedLands`, `PlusCounters` | 20 / 8 / 8 | |
| `Fresh(turn)` | 33 files, 19 variants | |

**The copies also differ in ways that matter.** Of the 350 functions that push permanents, 143 let the caller set `entered_this_turn`
and 15 never set the owner. `Fresh` variants disagree on phase, on `life = 20` against `StartingLife()`, and on whether the land drop
is used. A reader cannot tell which differences are intended.

**Proposed `test/unit/fixture.h`** (inline functions; add it to the precompiled header):
```cpp
namespace fx {
struct PutOpts { bool sick=false, tapped=false; int controller=0, attached_to=-1; };
const CardDefinition& Def(std::string_view);
Card       MakeCard(std::string_view, int number);
Permanent& Put(GameState&, std::string_view, int number, PutOpts = {});
GameState  Main1(int turn, const DecisionProvider* = nullptr);   // phase, life and land drop always set
void       ResolveAll(GameState&);                               // fails on an unknown card
}
```
Its header comment should say that `Put` places a permanent without running enter triggers, and name the engine call to use when
the trigger is what is being tested.

**How to do it.** Add the header; require it for new files; convert existing files only when they are edited or in batches of
about 20. A new deck's tests are where most copies are born, so mention the header in the `analyze-deck` skill.

**Risk:** a converted board could differ in a field; compare assertion counts and results before and after each batch. Watch
`Permanent&` returned from `push_back`: it dangles after the next `Put` (at least 15 copies return one today), so prefer returning the card
number. **Effort:** M overall, S per batch.

### unit_tests-4. Engine state left by one test can reach the next
**Theme:** bug (tests). **Value:** high.

**Evidence.**
- `AIEngine`'s constructor sets the per-thread `g_searched_play` and nothing restores it (`AIEngine.cpp:1434`,
  `SpellEffects.h:6118`). 385 test cases construct an `AIEngine`. `TurnSolver.cpp` names the flag on 34 lines.
- 816 cases call `EnumerateMainPlans`; up to **668 of them, in 170 files**, do not show the flag being set. (Upper bound: some may set
  it in a helper.) Those see whatever the previous case left.
- `unit_par.sh` splits the cases into ranges by core count, so which test runs before which depends on the machine, and CI runs
  them in one sequence.
- Levers: 151 cases in 67 files set `heurarm::t_arm` and put it back by hand (439 assignments) with no guard object. If a `REQUIRE`
  between the two fails, the lever stays changed for every later test, and one failure looks like many. I read the candidates that
  seemed never to restore; all do on the passing path.
- `grep REGISTER_LISTENER` finds nothing: there is no central reset.

**Change.** A doctest listener in the file that holds `main`:
```cpp
void test_case_start(const doctest::TestCaseData&) override
{ heurarm::Clear(); TurnSolver::SetSearchedPlay(false); gamesetup::t_setup = {}; TurnSolver::ClearPerGameCaches(); }
```
Extend it to the global viewer choosers (`g_play_*_chooser`), which 42 guard objects set. Then a test that needs searched play has
to say so.

**Risk:** some tests may turn out to pass only because of an earlier one. That is the point, but allow time for it. To find them,
compare a normal run with `mtg-test --order-by=rand --rand-seed=N`. **Effort:** S for the listener.

### unit_tests-5. One test is a quarter of the whole run
**Theme:** inefficiency. **Value:** high.

`test_bottom_pref_order.cpp:87` took **90 of 363 CPU-seconds**, and is the floor on a parallel run's elapsed time. It plays 24
full keep rollouts to show that `MTG_BOTTOM_PREF_ORDER` (default ON, `AIEngine.cpp:1946`) changes nothing. The test above it (from
line 57) already checks the property that makes this true, for every subset of 40 opening hands.

**Change.** Use two seeds instead of six (about -60 s) and set the final `compared` count to match. Better, if the lever is retired as
settled, delete this test and the old path with it. **Risk:** less end-to-end coverage of a settled optimisation. **Effort:** S.

### unit_tests-6. Tests that pin levers which ship switched off
**Theme:** dead-code. **Value:** medium.

**Evidence (counted).** 326 of the 1,229 lever slots default to off. Tests name 138 of those, in 303 cases, about 10,200 lines.
This is not 10,200 deletable lines: many use the lever to test shipped behaviour, or wait for the USER. By status:

| Group | Tests | Status |
|---|---|---|
| **Older Accomplished Alchemist cast orders** | `test_accomplished_alchemist.cpp:3501, 3539, 3571, 3621, 3704, 3744, 3920, 3977, 3998, 4046, 4097`, about 525 lines, plus the guard structs from 3452, 3688, 3882 | **Deletable with the levers.** The USER adopted V2 on 2026-11-19 (`DecisionProviders.cpp:69667`), and it overrides them. Keep one short "generic tiers with V2 off" case if that switch stays |
| Weather flex | same file, `:4236-4350` and `:4509` | Same family, but 4236 and 4509 test payment that V2 may share. Read before deleting |
| Older Snow scry variants | `test_snow_scry.cpp`, 8 cases, 105 lines | The adopted rule is `MTG_SNOW_SCRY_USER` (`snow-scry.md:155`). Keep whatever covers that rule |
| `MTG_PB_STRAND_FOLD` | `test_cyclone_sound_folds.cpp:350`, 32 lines | Measured not exact, listed for the USER as Cyclone Q54. Ask first |
| `MTG_BP_PARTITION_CANTRIP` | 10 cases in `test_passive_bp_records.cpp` and `test_observed_continuation.cpp`, 255 lines | Superseded, but some cases set it only as a control. Read each |
| Blood Sun Grim levers | 11 cases in `test_bloodsun_perf.cpp`, 250 lines | **Waits for the USER** (`blood-sun-pipeline.md:2266`) |
| Cyclone cantrip, keep and put-back proposals; Galadriel scry; Vampires orders | ~1,000 lines | **Wait for the USER** |
| `MTG_WISH_FULL_WIDTH`, `MTG_ARMORY_FULL_WIDTH`, `MTG_BOTTOM_BLIND_ROLLOUTS`, `MTG_CONFOUND_BOTTOM3` | ~860 lines | **Keep.** Controls and measuring tools |

**Also:** the titles at 4391 ("Cast order V2 (DEFAULT OFF)"), and `PROPOSED` at 3501-3744, are wrong or out of date.

**Suggestion for later:** when a lever loses, delete its tests in the commit that records the verdict. The provider and flag reports
of this review decide which levers go; each of those deletions should start with `grep <SLOT> test/unit`.

**Risk:** none for play if the lever is already overridden. **Effort:** S for the Alchemist group, together with its levers.

### unit_tests-7. The table generator and batch runner have no unit tests
**Theme:** tests-tooling. **Value:** medium.

**Evidence.** No file in `test/unit` includes the headers of `ExhaustiveKeep.cpp` (8,166 lines), `BatchRunner.cpp` (3,200),
`KeepModelTrainer.cpp` (1,285), `AnalyzerEngine.cpp` (441), `EquivalenceDiscovery.cpp` (300) or `MemBudget.cpp` (281). `grep` for
`PlayIdentityAllows`, `Journal`/`journal`, `BatchRunner` and `ExhaustiveKeepGen` in `test/unit` finds nothing.
What exists: `test_keep_table.cpp` (reading tables), `test_batch_partial.cpp` (one record format), and two shell checks
(`batch_resume_check.sh`, `batch_shared_abandon_check.sh`).

This is the code whose resume check once destroyed a 5.6-million-record journal. The rule is a chain of comparisons and is easy to
test once it is a function on its own.

**Change, in this order.**
1. Resume check: move "header against request gives resume, or refuse and name the field" into a pure function; one case per field
   (K, R, bucket and deck fingerprints, seed, depth, play identity).
2. A rejected journal is renamed, never truncated. Use a temporary folder.
3. Batch manifest reading: an unknown flag name must be an error, and one job's levers must not reach the next.

**Risk:** the extraction touches generator code; do it when no generation is running and check that a resume still works.
**Effort:** M.

### unit_tests-8. 75 cards in shipped decks and 62 card parameters are never named in a unit test
**Theme:** tests-tooling. **Value:** medium.

**Evidence (counted).** `cards.json` holds 1,122 cards; 89 never appear as a quoted name in `test/unit`, and 75 of those are in a
current decklist. 62 of 1,293 parameters belong only to such cards and are not named either. A card can still be played in a test
through its decklist, and all these decks have tier games; what is missing is a check of the rule itself. The gaps sit in a few
older decks:

| Deck | Untested rules worth a case (parameter) |
|---|---|
| Mirrorwing Dragon | Gold Rush, Fists of Flame, Fortifying Draught, Ancestral Anger (`pump_per_treasure_power`, `pump_per_cards_drawn_power`, `pump_per_life_gained_power`, `gy_self_power_bonus`), Frontline Heroism (`frontline_copy_tokens`) |
| Treefolk | Dungrove Elder, Dauntless Dourbark (`pt_equals_forests_*`), Scurry Oak (`evolve`, `counter_put_creates_squirrel`), Wickerbough Elder, Great Oak Guardian, Leaf-Crowned Elder (`upkeep_kinship_free_play`) |
| CMC Burn | Blast of Genius, Calibrated Blast, Kaboom! (`damage_reveal_nonland_*`), Shadow of Mortality, Earthquake Dragon (cost reductions) |
| Buyback | Capsize, Spell Burst, Memory Crystal, Semblance Anvil (`buyback_cost`, `reduces_buyback_generic`, `anvil_*`) |
| Zombies, Minotaur | Death Baron, Cemetery Reaper; Sethron, Fanatic of Mogis, Slaughter-Priest of Mogis |
| Coin Flip, others | Stitch in Time, Chance Encounter, Yusri; Emeria, the Sky Ruin; Rimescale Dragon; Boros Charm |

`CmcBurnProvider`, `MirrorwingProvider` and `TreefolkProvider` are also named by no test (nor is `CreaturelessBurnProvider`), apart
from the deck routing table.

**Change.** One `test_<deck>_cards.cpp` for each of the first four decks, about 25 cases in all, each run through both
`EffectHandler::Resolve` and `ApplyPlan`. Start with Mirrorwing and Treefolk, which have the most rules that count something.
**Risk:** none; a bug found this way would move play when fixed. **Effort:** M.

### unit_tests-9. Compile time: share objects between the test programs
**Theme:** inefficiency. **Value:** medium.

**Measured.** 428 files took 217 core-minutes, 55 minutes elapsed, with other load on the box. The 30 files of `mtg-regression-test`
are compiled a second time for that program: 19 core-minutes plus another 20 s precompiled header. The object folder is 990 MB.

| File size | Files | Core-min | Average |
|---|---|---|---|
| under 150 lines | 62 | 15 | 14.5 s |
| 150-300 | 111 | 43 | 23 s |
| 300-600 | 162 | 91 | 34 s |
| 600 and up | 93 | 69 | 44 s |

**Change.**
1. Compile the 30 shared files once, in an `OBJECT` library with the common options, precompiled header and job limit, and use
   `$<TARGET_OBJECTS:...>` in both programs. This also fixes the missing job limit (first review, tooling 4), by construction.
2. `mtg-cantrips-test` (`CMakeLists.txt:767`) gets neither the precompiled header nor `-O1`, nor the job limit. Replace it with a general
   focused program: `-DMTG_TEST_FOCUS="test_a.cpp;test_b.cpp"`. Agents now link single files by hand for this.
3. For that, `main` needs its own file. It sits in `test_mana_payment.cpp`, which is why that file must skip the precompiled header
   (`CMakeLists.txt:846`). `cantrips_main.cpp` is already the file needed: rename it `unit_main.cpp`. The listener of item 4 goes there.

Merging small files saves little: the fastest took about 7 s, so folding the 62 smallest into 8 saves at most 6-7 core-minutes, and
makes each edit rebuild more. Not recommended. **Risk:** build only. **Effort:** S.

### unit_tests-10. One lever guard instead of 261
**Theme:** refactor. **Value:** medium.

**Counted.** 261 structs in 154 files save a `heurarm` slot, set it and restore it: 1,751 lines (`ArmScope`, `Arm`, `ArmPin`,
`Restore`, `V2OffAa`, ...). 384 further statements write `t_arm[...] = -1`, which resets to "unset" instead of to the previous value;
`vamp_rules_off.h` does the same. Another 22 structs do it for life totals, 17 for searched play and 42 for viewer choosers.

**Change.** In the shared header:
```cpp
struct ArmScope {                       // ArmScope a{{heurarm::X, 1}, {heurarm::Y, 0}};
    heurarm::Arm saved = heurarm::t_arm;
    ArmScope(std::initializer_list<std::pair<heurarm::Slot, int>> v)
    { for (auto [s, on] : v) { heurarm::t_arm[s] = static_cast<std::int8_t>(on); } }
    ~ArmScope() { heurarm::t_arm = saved; }
    ArmScope(const ArmScope&) = delete;
};
```
plus `SearchedScope`, `LifeScope` and `ChooserScope<T>`. Do it with item 3. After item 4 the danger is gone and this is tidying.
**Risk:** low. **Effort:** S to add, then by file.

### unit_tests-11. `test_worldfire.cpp`: remove the 36 early exits
**Theme:** style. **Value:** medium.

36 of its 60 cases start with `if (!EnvOn("MTG_WF_...", ...)) { return; }`. Three were wrong (item 1). The rest copy the engine's
default by hand, so if a default is turned off, its test silently stops checking and stays green. `test_boars_decimator.cpp:204, 251`,
`test_brainstorm.cpp:431` and `test_mill_rules.cpp:857` have the same shape.

**Change.** Delete the guards: a test of default-on behaviour should fail if the default changes. These flags are read from the
environment, not from a lever slot, so a test cannot switch them on for itself. If a lever is ever run with `=0` against the unit
suite, a visible message is enough. **Risk:** none to play. **Effort:** S. **Lines:** about -40.

### unit_tests-12. Seven more slow tests
**Theme:** inefficiency. **Value:** low.

Measured CPU-seconds, same run. After items 2 and 5 these are about half of what is left.

| Time | Test | Suggestion |
|---|---|---|
| 12.1 | `test_keep_table.cpp:131`, disk against memory | use one small table |
| 10.7 | `test_mana_oracle.cpp:337`, checker leaves caches alone | audit about 20 entries of the menu, not all |
| 8.2 | `test_auras_cast_order.cpp:185`, hand order | runs 60 of 720 orders; 12 are enough |
| 6.9 | `test_dup_action_fold.cpp:120` | smaller board |
| 6.2 + 6.1 | `test_cyclone_sound_folds.cpp`, F3 and F5 | smaller library or fewer hands |
| 4.5 | attack projection, F3c lord stack | leave |

The regression program's 30 files cost about 39 CPU-seconds, and `regression.sh` runs them on one core. It could use
`scripts/unit_par.sh`, as the overnight tier does. **Effort:** S.

### unit_tests-13. Seam header and unused hooks
**Theme:** dead-code. **Value:** low.

- `MtgTestSeam::BpResolves` (`mtg_test_seam.h:171`) has no user, and the counter `AIEngine::m_bp_resolves` (`AIEngine.h:371`) is never
  incremented. Delete both.
- `TurnSolver::RolloutNestAdjustForTest` (`TurnSolver.cpp:5070`, `TurnSolver.h:3711`) has no caller. Delete.
  `FaceUpSearchedFrameUnpinnedForTest` and `RevelationRoundWinStopsForTest` also have none; the engine reports of this review
  cover them. The first counts something that must stay 0, so asserting it is better than deleting it.
- Six seam functions (`CastBrowbeatFlipFromHand`, `CastFaceDownFromHand`, `CastEvokeFromHand`, `CastEmergeFromHand`,
  `CastWithDiesTuck`, `CastWithDrawTarget`) repeat one 22-argument call to `CastSpellFromHand` and differ in one or two riders.
  Replace with one `CastWith(engine, state, card, mana, CastOpts)`, about -50 lines and one place to edit when the signature changes.
- `UpkeepStep` (line 24) and `GeUpkeepStep` do the same thing. Keep one.

**Risk:** none. **Effort:** S.

### unit_tests-14. File names, grouping and out-of-date text
**Theme:** docs. **Value:** low.

- **Names record the work order, not the subject:** `test_mazes_end_p5d6`, `_p7d`, `_f1`, `_i3` (16 `mazes` files), `test_shadowborn_int1`
  to `int9`, `test_boars_i5b`, `test_bloodsun_step5`, `_step7`. The header comments explain them well; a file listing does not. Rename
  when a file is next edited, for example `p7d` to `test_mazes_end_winless_certificate.cpp`.
- **Shared engine tests hidden in deck files:** the all-decks routing table is in `test_pirates_provider.cpp:221`; the Five Colour and
  generic fetch ranking tests are in `test_boars_fetch_rank.cpp`; Hinata, Stuffy Doll and Dragonstorm tests share the
  5,716-line `test_rfx_pipeline.cpp`. Move the routing table first, to `test_provider_routing.cpp`.
- **Flat list of 433 names in `CMakeLists.txt:331-763`,** in no order. Sort it, or move it to `test/unit/CMakeLists.txt`; an unsorted list
  that everyone appends to is a steady source of rebase conflicts.
- **"377-source" and "six-source"** are out of date (now 433 and 30). The first review lists the `CLAUDE.md` lines; the same text is
  also at `CMakeLists.txt:789`, `test/regression.sh:386` and `.claude/skills/regression-testing.md:47`.

**Risk:** none. **Effort:** S.

---

## Healthy; no action needed
- **No clashes between files:** no struct name is defined twice outside an anonymous namespace.
- **Little overlap between tests:** no two bodies are equal. Ignoring card names and numbers, 24 groups share a shape (31 cases, 364
  lines), nearly all discard-rule cases that check different cards. 42 pairs share ten or more consecutive lines; the longest
  is `test_cantrips.cpp:2725` and `:2835` (33 lines).
- **Assertions are real:** 82 cases have none directly, and all call a helper that has them.
- The `-O1` setting, the precompiled header and the memory-based job limit are well judged.

## Coverage of this review
- **Whole folder, by script:** helper copies, guards, assertions, early exits, `EnvOn` defaults against `src`, lever slots,
  cards and parameters named, test times, compile times.
- **Read closely:** `mtg_test_seam.h`, `vamp_rules_off.h`, the unit parts of `CMakeLists.txt` and `regression.sh`, `unit_par.sh`, and
  the tests named in items 1, 4, 5 and 12.
- **Skimmed:** the Alchemist cast-order tests, and parts of about 20 other files.
- **Not reached:** whether each test's expected value is right under the rules; most of the 303 cases in item 6, whose status was
  traced only for the groups listed; the scenario corpus and the Python and Node checks outside `test/unit`.
- **Limits:** test times are from 2026-12-05, on a loaded box, and about 950 cases have been added since. The counts of
  copies come from pattern matching and are good to a few percent. The parameter list was compared with decklists in the
  `shrines-rb` worktree, because the snapshot has no `decks/`.
