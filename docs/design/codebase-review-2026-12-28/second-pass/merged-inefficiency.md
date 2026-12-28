# Inefficiency, merged and ranked by expected gain

Read-only review of the snapshot in `build/scratch/review2/tree`. Nothing was compiled, run or changed. This page joins the
inefficiency findings of the area reports and applies the checkers' corrections. Refuted claims are left out.

**How to read it**
- **Files:** TS = `src/ai/TurnSolver.cpp`, DP = `src/ai/DecisionProviders.cpp`, MP = `src/ai/ManaPayment.cpp`, MO = `src/ai/ManaOracle.cpp`,
  SE.h = `src/core/SpellEffects.h`. Other paths are written out.
- **Source:** report and item number. `cards-1` is item 1 of `out/cards.md`; the checker's note is in `out/cards.check.md`.
- **Play:** *no* = decisions and work units should stay identical. *yes* = budgeted play can move, so it needs an A/B and accepted ground truth.
- **Size:** lines touched, estimated. **Effort:** S = one small edit, M = several sites or careful checking, L = a project.
- **[R]** = I read the cited code again for this page. Everything else rests on the report and its checker.
- No finding is unchecked or unclear; every one has a checker's verdict.

## 1. Summary

1. **No engine saving here has been measured.** Expect a few percent in total, not a multiple. The reasons to act are that most
   edits are small, safe and independent.
2. **Best first edit: two lines.** Two "skip this block" flags are never cleared, so the skip does not work in any deck. One of them was
   added with a change that measured -14.7% on a Fungus replay. Part of that gain is probably being lost today (E1).
3. **The clearest engine patterns:** work repeated per plan or per subset although the board has not changed (E1, E3, E8), whole lists or
   boards copied for nothing (E2, E4, E5, E7), and checks meant to say "this deck has no such card" that are true for every deck (E6).
4. **The largest certain savings are outside the engine.** Unit tests: about 220 of 363 CPU-seconds can go with two small edits (D1, D2).
   Viewer: the deck list blocks the server for about 4.5 s per page load (D3).
5. **Eleven findings can change play, most of them in the search.** The biggest idea, keeping memos between deepening passes, is unsafe as first written.
   Measure before building any of it (section 5).
6. **Several well-known profile figures are out of date.** Section 8 lists the numbers and ideas not to reuse.

## 2. How to measure

| Method | Use it for | How |
|---|---|---|
| **A. Instruction count** | Any engine item marked play *no* | `./build.sh profile`, then callgrind with `--toggle-collect='GameEngine::RunGame*'`, `--threads 1`, fixed seed, before and after (`docs/design/perf-pass-2026-09-11.md`). Repeatable on a busy machine |
| **B. CPU time** | Items that save copying (E4, E5, E7) | Same games, both arms interleaved, quiet machine, `MTG_PGO=0` on both. Callgrind counts a bulk copy as about one instruction per byte and does not show cache misses |
| **C. Identity** | Every item marked play *no* | Smoke digests **and** work units unchanged. Units matter because budgeted search spends them |
| **D. Thread scaling** | Shared counters (E9) | One fixed batch at 1 and 12 threads, before and after, quiet machine |

Take one fresh profile first, on Shrines or Snow (payment), Buyback (plans), Fungus (wide boards) and one ordinary creature deck. It will reorder
the table below. Land the edits one at a time, or a small loss will hide behind a gain.

## 3. Engine: ranked

Play is *no* for every row unless it says otherwise.

| # | What | Where | Expected gain | Size | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| E1 [R] | Clear the `vial` and `mint` filter flags | TS:31284-31294 | Small in every deck, more on wide boards. Best return for the effort | 2 | Low | S | TurnSolver_cpp_3-2 |
| E2 [R] | Do not rebuild the action list when no burn or scry spell is in it | TS:66491-66504, 66547-66589 | Unmeasured. Paid on every action collection | 10 | Low | S | TurnSolver_cpp_5-1 |
| E3 [R] | Work out the board facts for `PlanOpensBreakpoint` once per list | TS:112805-113932 | Function was 3.9% of its own time on one Blood Sun game | 300 touched, -120 | Low | M | TurnSolver_cpp_8-3 |
| E4 [R] | Reuse one warm board per candidate in `SolveWithLookahead` | TS:161021 | Perhaps 1%, more on decks with many copies | 30-100 | Low | S-M | perf_hot-3 |
| E5 [R] | Payment source table: stop copying the whole board per mana face | MO:1391, 1730, 1764, 3769 | Payment-heavy decks only (Shrines, Triple) | 150 | Medium | M | perf_hot-4 |
| E6 [R] | Per-deck flags for the quest, hand, life and lord bonuses | SE.h:10219, 10266, 10318 | Up to about 1% on creature decks | 40 | Low | S | SpellEffects_h_1-1, perf_hot-1 |
| E7 [R] | Copy the graveyard for a payment only if Deathrite Shaman is around | MP:3935, 16531, 16664, 16745; 16730-16768 | Small, but paid on every payment in every deck | -30 | Low | S | mana-5 |
| E8 [R] | Build the payment memo's board key once per enumeration | TS:16716-16765, 16617-16630, 16688-16696 | At most a few percent. `BuildSimKey` was about 3% over all its callers | 40 | Medium | S-M | TurnSolver_cpp_2-7 |
| E9 [R in part] | Stop writing shared counters nobody asked for | See section 4 | Unknown. Worth it to rule out a cause of poor thread scaling | 35 | None | S | TurnSolver_cpp_1-6, TurnSolver_cpp_8-4, SpellEffects_h_1-5 |
| E10 [R] | Death triggers: hold pointers, not copies of the card's parameters | SE.h:19703 | Decks with "another X dies" cards only | 25 | Low | S | SpellEffects_h_2-4 |
| E11 [R] | Flashback price: pass the cost, do not copy the ~15 KB definition | MP:5141-5150 | Five cards: CMC Burn, Gods, Shades, Spirits | 5 | Low | S | cards-1 |
| E12 | Goblins tutor: resolve the candidates once | DP:24850-24879, 25576-25580, 25754-25795 | Goblins only. An older comment says it was eating search budget | 100, -50 | Low | S | DecisionProviders_cpp_2-2 |
| E13 | Fetch order: do not build a `CardParams`, do not rank twice | DP:2573-2622; `src/core/LandSearch.h:294, 307, 467` | Anti-Lifegain, Five Colour, Morph, ModernRwBurn | 25 | Low | S | DecisionProviders_cpp_1-1, cards-2 |
| E14 | More per-deck flags in action collection and the plan axes | TS:58557-59279, 50581, 119449-126955 | Under 1% likely; many small loops | 60 + 1-3 per block | Low | M | TurnSolver_cpp_5-11, TurnSolver_cpp_9-12, perf_hot-6 |
| E15 | Plan clones: append in place, with a reserve (84 sites) | TS:117247-127044 | Decks with large plan lists | 84 sites | Low-medium | M | TurnSolver_cpp_9-13 |
| E16 | Definition lookups: drop 70 needless `.str()` calls; one shared `DefOf` for 460 copies of the idiom | TS, DP, MP, `src/main.cpp` | Small; also tidier | 70, then 460 | Low | S | cards-7 |

E1 to E8, with D1 and D3 in section 6, are the ten I ranked highest.

## 4. Engine: notes on the ranked items

### E1. Two filter flags that never switch off
`BuildSubsetFilterPre` clears the struct with a positional list of 18 `false` values. `vial` and `mint` are the 19th and 20th fields, their default is
`true`, and the only assignments to them set `true` (TS:31305, 31380). So the Vial check (105482) and the Treasure blocks (75583, 105669) run for
every subset that reaches them, in every deck.
- **Why it may matter more than it looks.** `mint` was added on purpose. `docs/design/fungus-token-search-cost.md` measured -14.7% on one
  Fungus hand from that change plus a second one. Later work (TS:75141, 105146) made the expensive board scan run once per walk, so what is
  left is the walk over the selected cards. The old figure is an upper bound, not a forecast.
- **Change.** Add `p.vial = false; p.mint = false;`. Better, later: default every flag to `false` and set them all in one `ArmAll()` for the
  instrumented path, so an inserted field cannot repeat this.
- **Measure.** Method A on the Fungus hand in that document (`MTG_KEEP_REPLAY`), and on one deck without Treasures. Then C.

### E2. Action list rebuilt for spells the deck does not have
Every collection moves all actions (680 bytes each) into a new vector with no guard and no reserve, then swaps. The X-burn pass just
below does it correctly, with an `any_of` guard and a `reserve`. The scry pass reserves, but also has no guard. Six lines of `cards.json` mention
`cast_scry`; the report counts four cards with it.
- **Change.** Give both passes the X-burn shape. The scry guard must keep the Ring-tempt route (66566-66574). It can also skip the rebuild
  when `scry_single` is true, since then nothing is added.
- **Measure.** Method A on one deck with no burn. Look at `CollectActions` and `operator new`.

### E3. `PlanOpensBreakpoint` asks the board the same questions for every plan
It has 18 battlefield loops and 22 action loops. With default settings at least five of the battlefield scans run on most calls (112835, the
Aura, cast-subtype and creature watchers, and the Pod count). It is called per plan at 114097, 114981, 119341, 121465, 147166, 150198,
150204 and 150211, always with an unchanged board.
- **Change.** `BuildBpBoardFacts(state)` once per list, and a version of the function that reads it. Keep today's signature as a wrapper.
  One helper replaces the four copies of "is a watcher out, or does this plan cast one?".
- **Measure.** Method A on Blood Sun and one wide board. In a check run, compare the old and new masks for every plan.

### E4. A fresh board per candidate
`GameState copy = ... : state;` (161021) allocates every zone again for each candidate. `SimulateToEnd` takes the board by `&&` and works in place,
so a reused board keeps its memory. `PayScratch` (TS:1531) is the pattern; it measured -4.9% and -5.7% instructions on two EDF games at the payment
probe, while its comment calls the five older plan-loop sites worth nothing on that deck.
- **Convert 161021 only.** `FSLineWin` and `FSLineTail` main loops already reuse buffers. Of the report's other sites, 149490, 107287 and 108777
  are diagnostics, and 111489, 111534 and 111750 are human play.
- Merging `PayScratch`, `RampScratch` (MP:10744) and `OracleScratch` (MO:1343) is a tidy-up. Only the first carries the off switches.
- **Measure.** A and B on EDF and Buyback. `MTG_NO_STATE_REUSE=1` is not a fair "off" arm, because it also reverts older sites.

### E5. The payment source table
`BuildSources` calls the viewer's tap-menu builder for every untapped permanent (MO:1764). `MeasureFace` then copies the full state, libraries
included, once per face **per class** of source, not per permanent.
- **Change.** Do it with first-review `performance.md` item 1: one scratch board per call, libraries left out as `SnapCopy` does. A cheaper class
  key is possible, but today's key is built from the offer itself, so it needs a new key that covers everything the offer reads.
- Skipping the display `note` text saves little. Keep `why_not`: MO:1858 and 4475 search its text.
- **Risk.** A missed library read or an incomplete key is a real bug. Run old and new side by side first.
- **Measure.** Fresh profile of Shrines and of Triple's upkeep before starting. The quoted 22% is from before commit d4df47dea.

### E6. Bonus checks that are true for every deck
`HasQuestAnthem()` is computed over all of `cards.json`, so it is always true, and calls without a prepared list walk the battlefield. 54 of 64
mentions of `ComputeLordBonus(` pass no list. Only Angels, Fungus and Minotaur hold one of the three cards.
- **Change.** Add bitfields beside `deck_has_chosen_color_pump` (`src/core/GameState.h:1561`), default true, set in `GoldFishRunner.cpp`
  the way `deck_has_count_anthem` is (2122, 2501, 2842). The lord flag must use `IsLordPermanent`. The life flag matters least.
- **Also needed:** the size assert and field notes in `src/ai/Dominance.h`, and the wrong comments in `CardDatabase.h` and `CardDatabase.cpp`.
- **Caution.** An earlier, cheaper lord scan measured no improvement (`docs/design/fungus-list-revision-2026-09.md`).
- **Related:** `cards-5` reports the same always-true gate at `src/core/SpellEffects.cpp:7386`. Its `else` branch walks the board too, so look at both.
- **Measure.** Method A on two creature decks other than Fungus, which really plays the card.

### E7. The graveyard copied on every payment
The payer saves the whole graveyard before each payment so that Deathrite Shaman's tap can be undone. No other card needs it. `held_attempt` also takes a
snapshot that the inner call already takes and restores.
- **Change.** One per-payment or per-deck flag for the graveyard copy. In `held_attempt`, keep only `available`, except when
  `dmg_events_armed` is set, where `PainAwarePay` may restore a paid board between tries.
- The copy at MP:3935, paid by every payment, is the main gain. The often-quoted seven held attempts per payment is a ceiling.
- **Measure.** A and B on a deck with a full graveyard, with `MTG_PAY_SNAP_VERIFY` on in a check run.

### E8. The payment memo's key
`SpsCrossEnumMemo` builds `BuildSimKey`, `FsOrderSig` and a walk of both libraries on each call. Only the selected actions differ between subsets of
one enumeration. `WalkSame` also copies a whole `Action` when two are not equal.
- **Change.** Compute the board part once and pass it in, only from loops where the state is const. Keep the counter muting and the
  read-counter reset exactly as they are; the comment there records a game that moved without them.
- "Every subset" overstates it: cheaper tests run first. The board part is not contiguous in the hash, so key values will change; results will not.
- **Measure.** Profile Dragonstorm or Jumbo first. Use `MTG_SPS_XMEMO_VERIFY`, which must show 0 mismatches.

### E9. Shared counters written with statistics off
All worker threads write these process-wide counters. The link to the first review's open question (12 threads do about 2.5 times the work of
one) is a guess, but this is a cheap thing to rule out.

| Counters | Where |
|---|---|
| Plan-cache store and hit counts [R] | TS:4906-4908, 5029-5052 |
| Leaf counts [R] and ties | TS:9257-9262, 161728-161732 |
| Payment questions asked | TS:14228 |
| Breakpoint wave probe | TS:115008, 115424, 115430, 115451, 115456, 115495 |
| `selgate::g_refused` | TS:108537 |
| Prepay audit | SE.h:2177, 2188, 2202, 2215, 60140-60141, 60156-60157; TS:83459, 83472, 83605, 83621 |

`dupactfold::g_pushed` (TS:107520) is reached only under its verify flag, so leave it. Gate each group on its own print switch. The `[leaf-eval]`
line will then print only on request; no script reads it. `test_prepay_wild_true.cpp:397-399` needs a direct check. Measure with method D.

### E10 to E16, briefly
- **E10.** An early return must still run the graveyard-entry trigger and `ResolveAthreosDeath`. The seven repeated lookups are memoised; the copy is the cost.
- **E11.** Use the `alternate_base` argument that miracle and emerge already use. It is identical today because no deck holds both Ruby Medallion and a
  flashback card. If one ever does, the new form is the one that follows the rules. More callers: TS:40057, 40650.
- **E12.** Keep the empty "whiff" entry and the stable order.
- **E13.** A cached `CardParams` must be `thread_local` or built at load. A real memo key for these providers is a separate, riskier step.
- **E14.** Extend the 13 `deck_has_*` flags `CollectActions` already reads. Do not add a new mask: some blocks read the top of the library or the opponent's
  graveyard. Do not merge loops, which would reorder actions. The two Ring passes should be deleted with the unreachable route
  (TurnSolver_cpp_9 item 2), not given a flag.
- **E15.** The good form is at TS:118460-118475. Loops written `for (const Plan& p : all)` must become index loops first. Compare peak memory.
- **E16.** The one-line `.str()` deletions are mechanical. `DefOf` belongs in `TurnSolver.h` beside `Action`.

## 5. Search changes that can move play

Each needs an A/B on the decks that move. Sizing comes first, and is cheap.

| # | What | Where | Size it with | Size | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| P1 | Correct the duplicate census, which counts the same root on two passes as two states. Then decide whether to keep the root list between passes | TS:67068, 132552, 130970, 149737 | The corrected census | census small; carry 80-120 | None for the census; medium for the carry | S, then M | perf_algo-2 |
| P2 | Keep the greedy-solve and plan-list memos between passes of one decision | TS:149699-149700, 72824, 132586, 132876 | P1's census; then `MTG_SOLVE_MEMO_VERIFY` and `MTG_ENUM_MEMO_VERIFY` | ~40 | High as first written | M | perf_algo-1 |
| P3 | Nested `SolveWithLookahead`: stop after a next-turn win | TS:159700-162240 | `warm` in `MTG_NESTED_LA_STATS` | 10 | Low-medium | S | perf_algo-3 |
| P4 | Same solves with no budget: start at the last pass. Alternative to P3; keep one | TS:159699, 162230 | Same field. At depth 2 it skips only the cheap pass | 5 | Low-medium | S | perf_algo-4 |
| P5 | `FSLineWin`: keep group-wave lists between passes. Depends on P2 | TS:152000, 132554 | Group-wave probe counts per pass | 40 | Medium | M | perf_algo-5 |
| P6 | Charge or poll in five plan-probe loops that do neither | TS:126095, 126324, 126675, 126729, 126782, 126845 | Units and longest game on decks with those cards | after sharing one helper | Medium | S | TurnSolver_cpp_9-6 |
| P7 | Escalation scores the winner twice: skip it, or look at one more candidate | TS:162342-162373 | Five Colour, Anti-Lifegain | 6 | Low | S | TurnSolver_cpp_12-11 |
| P8 | Classify 14 plan pins the "axis variant" test does not know | TS:37302-37369 | Rollouts per inert variant | <20 | Medium | M | TurnSolver_cpp_3-13 |
| P9 | Make the round-win stop an engine rule instead of a two-provider hook | TS:159826-159840; `DecisionProvider.h:1858` | Extra-turn decks and Maze's End | 20 | Low | S | perf_algo-7 |
| P10 | Delete three action-record fields that are only written and compared [R] | `TurnSolver.h:1066, 1072, 1095` | Allocations and `sizeof(Action)` | 80 | Medium | M | unreferenced-1 |
| P11 | Counters as an array by type, not a list | `src/core/Permanent.h:56-156` | Memo hit rate, state copy bytes | more than 60 | Medium | M-L | core_rest-12 |

- **P1.** There is no evidence yet that root lists cost much; the quoted Hydras game was a different list. The census change itself cannot move play.
- **P2.** Four corrections to the first plan. (1) The equip-route memos (DP:62110, 62828) use the same counter and store answers cut
  by the budget, so they must stay per pass. (2) Plan-list hits do not save billed units. (3) Warm memos make a pass look cheap, and the start gate then
  admits passes it refuses today (TS:154374-154384). (4) The searched second-main memo stores cut results, so leave it out.
- **P3.** A deeper pass cannot win earlier, but it can today replace the win turn with a later one. So this is more than a tie change.
- **P4.** This is a structural exception to "no unbudgeted-only changes": under a budget the shallow pass is the fallback. Say so in the comment.
- **P6.** A sixth, the Ring-bearer loop, is unreachable. A stop also needs handling for unfinished plans, so the reflection-fan code cannot just be copied.
- **P7.** Skipping the winner without adding a candidate saves work and cannot change the pick. Looking at one more is the play change.
- **P8.** Seven of the 14 are covered by a combat-pin test elsewhere. Adding those to the skip test could drop distinct lines.
- **P10.** No engine code reads the fields by name, but the default `==` on `Action` and `Plan` compares them and drives real folds. Check that no such
  comparison sees a plan with filled records. `test_cyclone_remand_chain.cpp` reads one field. One more write is at TS:94970.
- **P11.** Twelve loops edit counts in place and three sites erase entries, so it is larger than it looks. Boards that miss the memo today may match.

## 6. Tests, builds, scripts and viewer

None of these can change play.

| # | What | Where | Expected gain | Size | Risk | Effort | Measure | Source |
|---|---|---|---|---|---|---|---|---|
| D1 [R] | Load `cards.json` once per test process | 443 calls in 415 files; `src/cards/CardDatabase.cpp:394` | 160-170 of 363 CPU-s per full run; also Windows CI | -2,700 | Low | S-M | Total CPU of one full unit run | unit_tests-2 |
| D2 [R] | Cut the 90-second test from six seeds to two | `test/unit/test_bottom_pref_order.cpp:87` | About 60 of 363 CPU-s; sets the shortest parallel run | 2 | Low | S | Same | unit_tests-5 |
| D3 [R] | Viewer: read `mana_clean.json` once per deck-list request | `tools/play/server.js:1136, 1174, 1609` | About 4.5 s of blocked server per page load (45 ms x ~100, busy machine) | 15 | Very low | S | Time one deck-list request | viewer-11 |
| D4 [R] | Give the shed census a budget | `scripts/analyze_deck.py:1066-1070` | Removes an unlimited depth-3 search of 40 games | 1 | Very low | S | Run time of that stage on a deck with no labelled discards | scripts_a-3 |
| D5 | Compile the 30 shared test files once | `CMakeLists.txt:767-770, 791-823, 836-854` | 19 core-minutes per full build of both programs | 25 | Build only | S | Build log | unit_tests-9 |
| D6 | Audit changed games in parallel | `test/audit_changed_games.py` | Up to about 10 minutes (reported, not re-verified) when many games moved | M | Low | M | Elapsed time on an old changed set | scripts_b-16 |
| D7 | Use the forward-declaration JSON header | `src/cards/CardDatabase.h:13` | Faster builds of 15 engine files and the tests | 2 | Low; watch Windows | S | Build times of those files | architecture-4 |
| D8 | Make the per-deck card cost audit offline | `scripts/audit_card_costs.py`, `test/regression.sh:357` | 0.5 s per card per check | 60 | Low | S | Run time of `verify_deck.py` | scripts_a-14 |
| D9 | Seven more slow tests; run the regression unit program in parallel | `test_keep_table.cpp:131`, `test_mana_oracle.cpp:337`, others | About 4-12 CPU-s each | small | Low | S | Unit test times | unit_tests-12 |
| D10 | Slim the tests' precompiled header | `CMakeLists.txt`, `MTG_TEST_PCH_HEADERS` | 246 of 557 commits rebuild all 433 files; 152 after | small | Clean builds may slow | S | Time one build before keeping it | architecture-12 |
| D11 | Stream the generator's raw table | `src/analyzer/ExhaustiveKeep.cpp:4018-4065, 1432-1526, 8132-8164` | Lower peak memory on large tables | M | Medium | M | Peak memory while writing | analyzer-19 |

- **D1.** One shared `EnsureCards()`. Keep the one test that loads a second, temporary file. The 15 `Register` calls already survive reloads.
- **D2.** Set the final count to `compared == 4`. **Do not delete the test or the old path.** The same switch moved a real game
  (`docs/design/analysis-Accomplished Alchemist.md`, lines 482-491), and that point is still open for you.
- **D6.** Keep a per-game limit. The present 90 s limit was added after a game hung.
- **D8 needs your decision.** You set the per-deck check plus the overnight sweep on 2026-12-04. The offline audit already covers every card with a cost;
  only the cascade test (six cards) would have to move.
- **D10.** Wait for architecture-1 and -2.
- **D11.** Write keys in the same sorted order (buckets, meta, sizes), or the byte check fails. Do not land it during a generation.

## 7. Small items

Play is *no* and effort is S unless noted. Do these when the code is open for another reason. Profile first if speed is the only motive.

**Search and enumeration**
- `TurnSolver_cpp_7-3` [R]: `apply_one` is copied into its own wrapper on every apply. Capture by reference (`[&]`), TS:95120-95121. One token.
- `perf_hot-7`: six `std::function` objects per apply (TS:89123-90367). A light function reference would do. At least one does not allocate, so expect little. ~40 lines.
- `TurnSolver_cpp_1-8`: the payment probe copies the selected actions needlessly (TS:14218-14227, 14289). Splitting the 391-line walk (13608-13998) is M; share the numbering helper with `mana.md` item 1.
- `TurnSolver_cpp_2-11`: cast-order sort calls the provider four times per comparison (TS:16933-16939), on memo misses only. Keep the `CastOrderNameTieLess` tie-break.
- `TurnSolver_cpp_3-8`: `MTG_SAC_COLOR_CAP` is read from the environment on every call (TS:43161). Make it static, or delete the lever.
- `TurnSolver_cpp_4-12`: string copies and twelve string sets while emitting actions (TS:47572, 47620, 51691-56144). The repeated board scan is at about 57465-57472.
- `TurnSolver_cpp_5-8`: two skips keep the digits of dropped lines, so a vector grows (TS:71468, 71476). Two lines.
- `TurnSolver_cpp_6-11`: whole `Action` copies in pair loops and about 14 separate candidate scans (TS:73287-73341, 73576, 74625-75102, 77668, 78204-78236). Smaller than first stated.
- `TurnSolver_cpp_7-13`: the attack-release memo keeps up to 2,048 boards per thread (TS:87538-87604). Memory is the reason to act. A hash index with the same order and capacity is safe; a smaller memo **can move budgeted play**.
- `TurnSolver_cpp_10-9`: an `AIEngine` and `GameEngine` are built per preparation step (TS:135046, 135104, 135218, 135361). The postponement replay already reuses one pair, which suggests it is safe. S-M; medium risk until checked.
- `TurnSolver_cpp_11-6`: `FsOrderSig` is computed up to four times per node (TS:149029, 149063, 149103, 149138). Keep it in a local. The full state key costs far more.
- `TurnSolver_cpp_12-15`: the Orchard setup check copies libraries and cards to compare them (TS:162582-162600). Hinata only. A new comparison must keep the library's visibility and known-card fields.
- `perf_hot-2`: cache the library digest (TS:136417-136420). Already proposed in `perf-pass-2026-09-11.md`; roughly 0.2-0.6%. A write through an earlier mutable reference could leave it stale, so it needs a verify mode. S-M.

**Payment and rules code**
- `mana-7` with `perf_hot-9`: one early test around the Worldfire blocks (MP:14019-14777) and a deck flag for the Orchard scan (MP:15351). Well under 0.5%, but easier to read. First confirm that only Worldfire sets the `t_wf_*` flags.
- `SpellEffects_h_5-16`: `std::stable_sort` on five elements allocates (SE.h:59934, 59960, 60370, 60412, 60433). Use an insertion sort.
- `SpellEffects_h_5-17`: test payability cheaply before copying the state (SE.h:64429, 65303, 66568, 67013, 67079). `PaymentManaCovers` can replace only the three pure payability probes. S-M.
- `SpellEffects_h_5-18`: repeated front erases on the library (SE.h:62213, 62331, 62504, 64202). `Library` has no range erase, so use its draw cursor or add one. The sort at 61651 is redundant.
- `SpellEffects_h_4-11`: allocations and whole-permanent copies in the untap loop (SE.h:57319-57369, 56939, 57279, 57518, 57541). Accomplished Alchemist only.
- `SpellEffects_h_3-11`: event text built with nobody listening (SE.h:32362, 32386, 32477-32487, 33041-33050, 38323-38359, 38438-38467, 32033-32057, 36638).
- `core_rest-6`: every priority-menu option carries a whole `Action` and stack entry (`src/core/UpkeepPriority.h:18-32`). The choice must keep the card number and trigger kind, and a unit test pins the current check. S, then M. Mostly Triple.

**Card data**
- `cards-2`: other definitions built during play: SE.h:5036, 9213, 31374, 44769, 50020; `src/core/EffectHandler.cpp:514`. Mostly one card each. A shared static definition must resolve `m_def` when it is created.
- `cards-6`: kicked, bestowed and face-down faces are found by building a string at 19 sites. Store pointers at load. Also removes a silent-typo risk. S-M.
- `cards-12`: the most-read `CardParams` fields span 39 cache lines. Load-time flags are cheap; change the layout only on a profile (L).
- `perf_hot-5`: shrink `Card` and `Permanent`. Shrink the stored cost only, not the arithmetic type, which could overflow. M; do it after the libraries stop being copied, and together with P11.
- `perf_hot-8`: cache token prototypes (SE.h:13105). 9 call sites. The key is costly and open-ended, so bound it. Token decks only.
- `perf_hot-10`: subtype ids instead of strings. Convert `mana_per_creature_subtype`, `reduces_spell_subtype` and the lord loops only. M.
- `perf_hot-12`: use `m_name_hash` at TS:40533 and DP:71428, 71444. Three lines. Leave the report's other sites alone.
- `perf_hot-11`: string keys in the mana oracle. No effect on search speed; useful only for a faster oracle gate. M.

**Providers**
- `DecisionProviders_cpp_1-4`: Boars reads the environment in its fetch hooks (DP:791, 807, 818, 827, 828; also 9808, 13838). Keep memo key bits 20 and 21. The tests set these with `setenv`, so move them to per-job slots first.
- `DecisionProviders_cpp_1-7`: Stuffy Doll copies the state for each offered Orchard tap (DP:4458-4531). A memo per menu and one shared helper are the real gains.
- `DecisionProviders_cpp_1-15`: `AllLegalFetchTargets` hashes strings (DP:2639-2658). Use the pointer test `GenericTutorList` has.
- `DecisionProviders_cpp_2-4`: Shades copies whole plans to compare them (DP:29909-30416). Blank each plan at most once.
- `DecisionProviders_cpp_2-8`: two Five Colour diagnostics read the environment on every call (DP:28179, 28232). A design document keeps them, so make them static and correct the "TEMPORARY" comments; do not delete.
- `DecisionProviders_cpp_3-10`: Shades makes up to four state copies per tutor (DP:30638, 30717, 30895, 31154). Compute the yield once per board, since two boards are involved. S-M.
- `DecisionProviders_cpp_3-11`: 182 card-name comparisons in three styles. A style item, not a speed one.
- `DecisionProviders_cpp_4-12`: string building in ranking code (DP:46541-46555, 50199, 51255-51262, 51885). No measurable gain expected.
- `DecisionProviders_cpp_5-7`: the equip-route sort rescans the board for each comparison, and the clock is read with tracing off (DP:62251-62260, 61893-61998, 62164-62167). The best of this group for Kitty Equipment.
- `DecisionProviders_cpp_5-8`: the Snow certificate walks the library by name (DP:64377-64487). It runs only at last-ply folds in label or unbudgeted search. S-M.
- `DecisionProviders_cpp_6-6`: `ElvesScalingAdmit` builds string keys (DP:87709-88039). Group by hash first, or every plan copy stays in memory at once. `MTG_ELVES_SCALING_CENSUS` must match.
- `DecisionProviders_cpp_6-12`: Elves cast order builds a diagnostic label every time (DP:88662-88865). Build it only when the probe is on.

## 8. Do not rely on these

| Claim | Why not |
|---|---|
| The quest and hand walks are 59% and 26% of the lord function | Fungus only, which plays the card, and measured before the prepared lists |
| Token name interning is 18.4% | Before prototypes were shared and interning got a per-thread memo |
| Map lookups are 75% of a Maze oracle decision | Already fixed; the integer form is on by default |
| `HumanPreTapOfferFor` is 22% of Triple's upkeep | Before commit d4df47dea |
| A string-literal overload would speed up name comparisons | GCC 13 already compares lengths first. An interned name compared by pointer would help |
| Replace name hashes with pointers | Addresses differ between runs, and one site is part of the search key |
| Group waves cost 12% and 9% | That is the whole phase, scoring included, not the repeated enumeration |

## 9. Suggested order

1. **Any quiet moment, outside the engine:** D3, D4, D2, D1, D5, D7.
2. **One fresh profile** per section 2, plus the census correction in P1.
3. **Small engine edits, one at a time:** E1, E2, E7, E9, E6, E11, then `TurnSolver_cpp_7-3`.
4. **Medium edits the profile supports:** E3, E4, E8, then E5 together with first-review `performance.md` item 1.
5. **Play changes last,** and only where the sizing step shows a cost.

E5, E7 and E8 touch payment code, so agree them with the payment work first. E15 and P10 touch code many branches edit.

## 10. What I checked

- **Read again for this page:** the code for the rows marked [R], and TS:95121. For E9 I read only the plan-cache and leaf counters.
- **Confirmed while reading, beyond the reports:** the link between E1 and the measured Fungus change, and the later fix that took part of that gain.
- **Not done:** no profile, no timing, no test. I did not reopen the code for the other rows in sections 5 to 7.
- `decks/` and `test/mana_clean.json` are not in the snapshot. Deck lists come from the checkers; the file size from the live checkout.
