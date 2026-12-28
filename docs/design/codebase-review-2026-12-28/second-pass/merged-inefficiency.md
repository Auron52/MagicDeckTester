# Inefficiency, merged and ranked by expected gain

Read-only review of the snapshot in `build/scratch/review2/tree`. Nothing was compiled, run or changed. This page joins the
inefficiency findings of the area reports and applies the checkers' corrections. Refuted claims are left out. A third pass read code the
second had not; its 101 findings for this theme are merged in and marked **(3rd pass)**.

**How to read it**
- **Files:** TS = `src/ai/TurnSolver.cpp`, DP = `src/ai/DecisionProviders.cpp`, MP = `src/ai/ManaPayment.cpp`, MO = `src/ai/ManaOracle.cpp`,
  SE.h = `src/core/SpellEffects.h`. Other paths are written out.
- **Source:** report and item number. `cards-1` is item 1 of `out/cards.md`; the checker's note is in `out/cards.check.md`.
  Numbers with an x or y (`TurnSolver_cpp_5x-2`) are third pass: item 2 of `out3/TurnSolver_cpp_5x.md`, checked in `out3/TurnSolver_cpp_5.check.md`.
- **Row numbers** (E1, P3 and so on) are names, not ranks, so older references still work. In section 3 the order of the rows is the ranking; sections 5 and 6 are not strictly ranked.
- **Play:** *no* = decisions and work units should stay identical. *yes* = budgeted play can move, so it needs an A/B and accepted ground truth.
- **Size:** lines touched, estimated. **Effort:** S = one small edit, M = several sites or careful checking, L = a project.
- **[R]** = I read the cited code again for this page. Everything else rests on the report and its checker.
- Every finding has a checker's verdict. Where the checker left part of a claim open, the entry says **unverified**.

## 1. Summary

1. **No engine saving here has been measured.** Expect a few percent in total, not a multiple. The reasons to act are that most
   edits are small, safe and independent.
2. **Best first edit: two lines.** Two "skip this block" flags are never cleared, so the skip does not work in any deck. One of them was
   added with a change that measured -14.7% on a Fungus replay. Part of that gain is probably being lost today (E1).
3. **Three more small edits now sit beside it (3rd pass).** Every action list copies every action before testing it (E17). The Land's Edge
   block runs its full test on every plan of every deck, though only Treasure Hunt has the card (E18). One gate at the end of each
   simulated plan is asked again on the same board (E19). All three are 4 to 25 lines and cannot change play.
4. **The clearest engine patterns:** work repeated per plan or per subset although the board has not changed (E1, E3, E8, E19, E24-E28), whole lists
   or boards copied for nothing (E2, E4, E5, E7, E17), and checks that should say "this deck has no such card" but are missing or true for every deck
   (E6, E14, E18, E20). The third pass found mostly new sites of these three, not new patterns. Fix each pattern once, for all its sites.
5. **The largest certain savings are outside the engine.** Unit tests: about 220 of 363 CPU-seconds can go with two small edits (D1, D2).
   Viewer: the deck list blocks the server for about 4.5 s per page load (D3).
6. **Section 5 holds the changes that can move play:** 11 from the second pass and 10 from the third. The new ones are mostly identical choices
   offered several times, which your collapse rule favours removing. The biggest idea, keeping memos between deepening passes, is unsafe as first written.
7. **Several well-known profile figures are out of date.** Section 8 lists the numbers and ideas not to reuse.

## 2. How to measure

| Method | Use it for | How |
|---|---|---|
| **A. Instruction count** | Any engine item marked play *no* | `./build.sh profile`, then callgrind with `--toggle-collect='GameEngine::RunGame*'`, `--threads 1`, fixed seed, before and after (`docs/design/perf-pass-2026-09-11.md`). Repeatable on a busy machine |
| **B. CPU time** | Items that save copying (E4, E5, E7) | Same games, both arms interleaved, quiet machine, `MTG_PGO=0` on both. Callgrind counts a bulk copy as about one instruction per byte and does not show cache misses |
| **C. Identity** | Every item marked play *no* | Smoke digests **and** work units unchanged. Units matter because budgeted search spends them |
| **D. Thread scaling** | Shared counters (E9) | One fixed batch at 1 and 12 threads, before and after, quiet machine |

Take one fresh profile first, on Shrines or Snow (payment), Buyback (plans), Fungus (wide boards), Triple Triad (plan hashing) and one ordinary creature deck. It will reorder
the table below. Land the edits one at a time, or a small loss will hide behind a gain.

## 3. Engine: ranked

Play is *no* for every row unless it says otherwise.

| # | What | Where | Expected gain | Size | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| E1 [R] | Clear the `vial` and `mint` filter flags | TS:31284-31294 | Small in every deck, more on wide boards. Best return for the effort | 2 | Low | S | TurnSolver_cpp_3-2 |
| E17 [R] | (3rd pass) Test the action before copying it, in the noncreature-convoke pass | TS:65591; same order at 64925 | Paid for every action of every collection, in every deck | 4 | None | S | TurnSolver_cpp_5x-2 |
| E2 [R] | Do not rebuild the action list when no burn or scry spell is in it | TS:66491-66504, 66547-66589 | Unmeasured. Paid on every action collection | 10 | Low | S | TurnSolver_cpp_5-1 |
| E18 [R] | (3rd pass) Gate the Land's Edge block on the deck flag that already exists | TS:121405-121481 | One `PlanOpensBreakpoint` per base plan, in every deck but one | 4 | Very low | S | TurnSolver_cpp_9x-2 |
| E3 [R] | Work out the board facts for `PlanOpensBreakpoint` once per list | TS:112805-113932 | Function was 3.9% of its own time on one Blood Sun game | 300 touched, -120 | Low | M | TurnSolver_cpp_8-3, 8y-6 (3rd pass) |
| E19 [R] | (3rd pass) Site-9 gate: ask it once per apply, and stop the two whole-board loops inside it | TS:98238-98266; 40128-40149 | Paid on most search applies; more on wide boards | 7 + 15 | Low | S | TurnSolver_cpp_3y-1, 3y-2 |
| E6 [R] | Per-deck flags for the quest, hand, life and lord bonuses | SE.h:10219, 10266, 10318 | Up to about 1% on creature decks | 40 | Low | S | SpellEffects_h_1-1, perf_hot-1 |
| E20 [R in part] | (3rd pass) Deck flags for rules helpers that walk the board for one or two decks' cards | See section 4 | Many small walks per plan, combat, death and turn. Do with E6 | ~120 | Low, one trap | S-M | SpellEffects_h_1x-1, 1y-2, 2x-2, 2x-3, 3x-4, 4x-1, 4y-1, 5x-3; TurnSolver_cpp_1y-4 |
| E4 [R] | Reuse one warm board per candidate in `SolveWithLookahead` | TS:161021 | Perhaps 1%, more on decks with many copies | 30-100 | Low | S-M | perf_hot-3 |
| E21 [R] | (3rd pass) Plan hash: stop building a mana-cost string for every action | TS:13065, 37593-37653 | Decks with very large plan lists (Triple Triad, land search) | 1, then 10 | Low | S | TurnSolver_cpp_3y-3 |
| E7 [R] | Copy the graveyard for a payment only if Deathrite Shaman is around | MP:3935, 16531, 16664, 16745; 16730-16768 | Small, but paid on every payment in every deck | -30 | Low | S | mana-5 |
| E22 [R] | (3rd pass) Search key: hash each library once, not twice | TS:136417-136432 | Every search key. The nearby caching idea was put at 0.2-0.6% | 10 | Low | S | TurnSolver_cpp_10x-3 |
| E5 [R] | Payment source table: stop copying the whole board per mana face | MO:1391, 1730, 1764, 3769 | Payment-heavy decks only (Shrines, Triple) | 150 | Medium | M | perf_hot-4 |
| E8 [R] | Build the payment memo's board key once per enumeration | TS:16716-16765, 16617-16630, 16688-16696 | At most a few percent. `BuildSimKey` was about 3% over all its callers | 40 | Medium | S-M | TurnSolver_cpp_2-7 |
| E27 [R] | (3rd pass) Payment memo: a local array of 14 in place of a heap vector | TS:13349-13419, 13504-13544 | One allocation per question; 6.24 million calls of one probe in a 24-opener run | 15, then -45 | Low | S | TurnSolver_cpp_1y-5 |
| E24 [R in part] | (3rd pass) Mana rescue: build the board facts once per enumeration | TS:106400-106820, 103495-103904 | Beasts and Shrines; over 110,000 rescue walks in one Beasts bench | 120 | Low | M | TurnSolver_cpp_8x-1 |
| E9 [R in part] | Stop writing shared counters nobody asked for | See section 4 | Unknown. Worth it to rule out a cause of poor thread scaling | 45 | None | S | TurnSolver_cpp_1-6, TurnSolver_cpp_8-4, SpellEffects_h_1-5, 3x-5; TurnSolver_cpp_10y-9 (3rd pass) |
| E23 | (3rd pass) Per-card mask of abilities, so a plain land is not tested against 32-37 costs | TS:7967-8142, 40902-40927, 40244-40342 | One small loop beside it once cost 1.03% of a generation run | 30-60 | Medium: a missed ability is silent | S-M | TurnSolver_cpp_1x-3, 3y-2 |
| E30 [R] | (3rd pass) Depth-first walk: add up the cost before writing the selection | TS:11575-11596 | Low-mana boards with several independent actions | 12 | Low | S | TurnSolver_cpp_1y-6 |
| E29 [R] | (3rd pass) Legend rule: test for a duplicate before building the lists | SE.h:38607-38676, 38753 | Decks with legendary permanents, at every combat | 5 | Low | S | SpellEffects_h_3y-3 |
| E10 [R] | Death triggers: hold pointers, not copies of the card's parameters | SE.h:19703 | Decks with "another X dies" cards only | 25 | Low | S | SpellEffects_h_2-4 |
| E26 [R] | (3rd pass) Plan sort: work out one key per plan before sorting | TS:130645-130658, 130724-130785 | Only on value ties where both plans play a land; more while a combo hold is live | 30 | Low | S | TurnSolver_cpp_9y-2 |
| E28 | (3rd pass) EDF: find the flicker loop once per subset, and leave early when there cannot be one | TS:76256, 76283; DP:73692-73860, 56505-56528, 56763, 56787, 56977-56993, 57609 | EDF only. The same shape was about 23% of one Maze's End game | 90 | Low-medium | S, then M | DecisionProviders_cpp_5y-4, 4y-5 |
| E25 | (3rd pass) Late-bound Auras: sort the hosts once per enumeration | TS:102790-103048 | Aura decks. One Alchemist game made 434,001 bindings | 100, -30 | Low | S-M | TurnSolver_cpp_8x-2 |
| E11 [R] | Flashback price: pass the cost, do not copy the ~15 KB definition | MP:5141-5150 | Five cards: CMC Burn, Gods, Shades, Spirits | 5 | Low | S | cards-1 |
| E31 | (3rd pass) Library: put looked-at cards back on top without moving the whole library | SE.h:61200, 61214, 62464 and eight more | Decks that scry and look (Galadriel, Cantrips, Treasure Hunt) | 25 | Low-medium | S-M | SpellEffects_h_5x-2, 5-18 |
| E12 | Goblins tutor: resolve the candidates once | DP:24850-24879, 25576-25580, 25754-25795 | Goblins only. An older comment says it was eating search budget | 100, -50 | Low | S | DecisionProviders_cpp_2-2 |
| E13 | Fetch order: do not build a `CardParams`, do not rank twice | DP:2573-2622; `src/core/LandSearch.h:294, 307, 467` | Anti-Lifegain, Five Colour, Morph, ModernRwBurn | 25 | Low | S | DecisionProviders_cpp_1-1, cards-2; DecisionProviders_cpp_1y-10, 2y-3 (3rd pass) |
| E32 | (3rd pass) Attack re-projection: skip it with no attackers, then reuse boards | TS:19907, 20091-20094, 20186, 19314 and six more copies | Goblins, Five Colour; Goblins already defers many of these actions | 30 | Low | S | TurnSolver_cpp_2x-7 |
| E14 | More per-deck flags in action collection and the plan axes | TS:58557-59279, 50581, 119449-126955 | Under 1% likely; many small loops | 60 + 1-3 per block | Low | M | TurnSolver_cpp_5-11, TurnSolver_cpp_9-12, perf_hot-6; TurnSolver_cpp_9x-3 (3rd pass) |
| E15 | Plan clones: append in place, with a reserve (84 sites) | TS:117247-127044 | Decks with large plan lists | 84 sites | Low-medium | M | TurnSolver_cpp_9-13 |
| E16 | Definition lookups: drop 70 needless `.str()` calls; one shared `DefOf` for 460 copies of the idiom | TS, DP, MP, `src/main.cpp` | Small; also tidier | 70, then 460 | Low | S | cards-7 |
| E33 | (3rd pass) Exact run ordering for lazy lists: time it, then adopt it or delete it | TS:6557-6667 | Unknown. The scan it was built to avoid is now a binary search | -20 | Low | S | TurnSolver_cpp_1x-4 |
| E34 | (3rd pass) Value-row labeller: stop once the position is certain to be dropped | TS:158034, 158087, 158115, 158150, 158224, 158294 | Value-leaf labelling only. How often it applies is unknown | 10 | Low | S | TurnSolver_cpp_11y-7 |
| E35 | (3rd pass) Reshuffle search: stop scoring a plan that can no longer win | TS:158499-158583 | `MTG_NC_SEARCH` only (default off), where single games took 1 to 7 hours | 40 | Low-medium | S-M | TurnSolver_cpp_11y-3 |

The first eight rows (E1, E17, E2, E18, E3, E19, E6, E20), with D1 and D3 in section 6, are the ten I ranked highest. E4, E5, E7 and E8 drop out of the
top ten: nothing against them was found, but the new items are cheaper to do and reach more decks. The order rests on reading, not timing.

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
Every collection moves all actions (about 680 bytes each, but see E17) into a new vector with no guard and no reserve, then swaps. The X-burn pass just
below does it correctly, with an `any_of` guard and a `reserve`. The scry pass reserves, but also has no guard. Six lines of `cards.json` mention
`cast_scry`; the report counts four cards with it.
- **Change.** Give both passes the X-burn shape. The scry guard must keep the Ring-tempt route (66566-66574). It can also skip the rebuild
  when `scry_single` is true, since then nothing is added.
- **Measure.** Method A on one deck with no burn. Look at `CollectActions` and `operator new`.

### E17. Every action copied before it is tested (3rd pass)
`const Action base = actions[i];` (65591) is the first statement of a loop over all actions, and nothing guards the loop. The next line rejects almost
every one, because few cards are noncreature spells with convoke. `Action` holds a vector and a shared pointer, so the copy is more than a block move.
- **Change.** `const Action& cand = actions[i];`, test `cand`, then `const Action base = cand;`. The copy is still needed after the test, because
  `push_back` can move the list. TS:64925 has the same order behind a deck flag; fix it in the same edit.
- **Size of `Action` is unverified.** This page says 680 bytes, `TurnSolver.h:506` says 480 and `Tier1Ledger.h:112` says 544. It does not affect the advice.
- **Measure.** Method A together with E2, on the same deck.

### E18. Land's Edge, asked of every plan of every deck (3rd pass)
The block scans the battlefield and the hand. Then, for each base plan, it calls `PlanOpensBreakpoint` before the test that rejects the plan. Only its library
walk reads `deck_has_discard_land_damage`. The comment there explains that the hand loop stays ungated because it counts lands, but nothing outside the
block uses that count.
- **Change.** Add the flag to the outer `if`. For Treasure Hunt itself, call `PlanOpensBreakpoint` only when `le_reachable` is true or `L == 0`.
- **Why it is safe.** The flag covers the mainboard and sideboard, is widened for the opponent's cards (`GoldFishRunner.cpp:1842, 2854`) and defaults to true.
- **Do it before E3.** It removes one of the E3 call sites from every other deck, and one unconditional shared counter write (121478).

### E3. `PlanOpensBreakpoint` asks the board the same questions for every plan
It has 18 battlefield loops and 22 action loops. With default settings at least five of the battlefield scans run on most calls (112835, the
Aura, cast-subtype and creature watchers, and the Pod count). It is called per plan at 114097, 114981, 119341, 121465, 147166, 150198,
150204 and 150211, always with an unchanged board.
- **Change.** `BuildBpBoardFacts(state)` once per list, and a version of the function that reads it. Keep today's signature as a wrapper.
  One helper replaces the four copies of "is a watcher out, or does this plan cast one?".
- **Measure.** Method A on Blood Sun and one wide board. In a check run, compare the old and new masks for every plan.
- **More for the same edit (3rd pass, TurnSolver_cpp_8y-6).** `BpDigFanoutForPlan` (113981-114055) asks three board questions per plan (113990, 114019, 114022). It has a third
  caller at 88126, so keep a plain version. The site-9 scans for life-gain sources (113729), Westvale Abbey (113813) and Pharika (113923), and the top-cast
  permission (113588), belong in the same facts. Separate one-line fix: use `cand_mv[independent[b]]` at 109409.

### E19. The site-9 gate, asked up to three times on one board (3rd pass)
Near the end of `ApplyPlanDirect`, five `if` blocks each end in `PostEntryActivationPending(state, pre_plan_keys)` (98240, 98250, 98255, 98263, 98266). Only counters change between
them. The checker found that at most three run for one plan. When nothing is new, the usual case, each call walks the whole board.
- **Change 1 (7 lines).** One lazy local, used as the last test in all five. Leave the calls after 98273 alone: they use other keys and a changed board.
- **Change 2 (15 lines).** Inside, `CollectActivationKeys` scans the whole board again for each untapped permanent: once for Kruphix (or Horizon Stone), and for creatures once
  more for Phenax. Find both sources once in each caller and pass two booleans. That needs no new `GameState` field.
- **Expect** a small gain except on wide boards: each lookup is a cached pointer read. The per-card ability mask is E23.
- **Measure.** Method A on Fungus and on one deck whose applies host nodes. Then C.

### E4. A fresh board per candidate
`GameState copy = ... : state;` (161021) allocates every zone again for each candidate. `SimulateToEnd` takes the board by `&&` and works in place,
so a reused board keeps its memory. `PayScratch` (TS:1531) is the pattern; it measured -4.9% and -5.7% instructions on two EDF games at the payment
probe, while its comment calls the five older plan-loop sites worth nothing on that deck.
- **Convert 161021 only.** `FSLineWin` and `FSLineTail` main loops already reuse buffers. Of the report's other sites, 149490, 107287 and 108777
  are diagnostics, and 111489, 111534 and 111750 are human play.
- Merging `PayScratch`, `RampScratch` (MP:10744) and `OracleScratch` (MO:1343) is a tidy-up. Only the first carries the off switches.
- **Measure.** A and B on EDF and Buyback. `MTG_NO_STATE_REUSE=1` is not a fair "off" arm, because it also reverts older sites.

### E21. A mana-cost string built for every hash (3rd pass)
`CostSig` ends by hashing `c.ToString()` (13065). That string holds only `{X}` and the flat pips, and the flat pips are already mixed as integers on the three lines above it.
- **Change.** Replace the string with `c.has_x`. I checked that this separates exactly the costs it separates today. That matters because the payment memo uses the
  hash as its key (16760). The report also proposes mixing the hybrid and Phyrexian pips, which is stricter; treat that as a separate step.
- **Then.** `MaskedHash` mixes kind, name, X and sacrifice source, and `ActSig` mixes them again. Drop them from the first loop, but keep `hand_index` and `tutor_target`.
- Hash values change, results do not: the plan folds confirm every hit with `==`. **Measure** on Triple Triad.

### E22. Both libraries hashed twice in every search key (3rd pass)
The first loop makes one ordered hash of the library. The second folds the same names in the same order, and it runs unless `MTG_NO_SEARCH_SHUFFLE` is set. The
opponent's library is usually empty, so the cost is mostly one library.
- **Change.** Accumulate two 64-bit values in the first loop, fold both, and delete the second. This keeps the 128-bit strength and needs no cache, so
  do it before the digest cache (`perf_hot-2`, section 7). Keep the `RawAt` reads and their comments.
- **Measure.** Method A, then C: every key value changes, but which boards are equal should not.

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

### E20. Rules helpers with no deck flag (3rd pass)
The same recipe as E6. Each helper below walks the board, or more, in every deck. Their neighbours already return at once on a `deck_has_*` flag.

| Helper | Where | Runs | Who needs it |
|---|---|---|---|
| Top-of-library cast check [R] | SE.h:3068, 3082, 3102; also 2946, 2979 | per plan, per cast, per enumeration | Merfolk Turns, Triple Triad |
| Tap-ping finish and end-step sweep [R] | SE.h:48083, 48093 | after each combat, each end step | Boars, Creature Burn |
| Attack projection for Xenagos, Ardenn and put-from-hand attackers [R in part] | TS:18825-18842; SE.h:8587 | each projection, two walks | few decks |
| The same cards at combat and end step; attack life loss | SE.h:8507, 8546, 11227 | each combat, each end step | few decks |
| Athreos on a creature's death [R] | SE.h:19351-19409 | each nontoken creature death: graveyards, then the board | Gods, Accomplished Alchemist |
| Metalcraft equip price [R] | SE.h:21292 | nine callers in TS, some per host | Kitty Equipment |
| Upkeep helpers, about twelve | SE.h:35739, 35834, 35896, 36064, 36209, 36284, 36901, 37352, 5638, 39805, 63762, 68940 | each simulated turn | one card each |
| Extraplanar Lens [R] | SE.h:59573 | per land source, in every pool | Extra Turns, Firebreathing |
| Nykthos, life-gain mana, Three Tree City | TS:9564, 12954-12961, 12986-13000 | each subset in the supply gate | few decks |

- **Order.** Start with the top-of-library check and the supply gate, the two on the hottest paths. Two comments (TS:88509, 90474) say the first costs "one bool test". That
  is true only of its land twin. The Lens walk is cheap per step, so it comes last.
- **Trap 1.** A new flag needs three places in `GoldFishRunner.cpp`: the scan, the `garth ||` case, and the hand-written merge near 2844-2875. Missing the merge loses the card silently.
- **Trap 2.** Default every flag to true. Unit tests and scenarios build boards that nobody stamps. Do not reuse `deck_has_tap_ping`: it leaves out Zhur-Taa Druid and defaults to false.
- **Trap 3.** `src/ai/Dominance.h` asserts the size of `GameState` and lists every field.
- **Same edit.** One flag, `deck_has_upkeep_param`, serves all twelve upkeep helpers. In the supply gate, also list the Woodland Bellower targets once per enumeration (TS:9588): today that reads
  the library up to twice per Bellower cast. The Beasts notes put it at about 0.5% and left it unbuilt as too small alone.
- **Smaller, same shape.** `ActiveHornCount` and `UntappedHowlingMineCount` (SE.h:16660, 16698); `AttachSpellCastLegal` is cubic (SE.h:21884), Magnetic Theft only.
- **Measure.** Method A on two decks that hold none of these cards, with all the flags in one change.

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
| Id-hint lookups [R] (3rd pass); the `[id-hint-game]` exit line also has no flag | TS:142880, 142886, 142892; 142865-142873 |
| Echo census (3rd pass); copy the gate its twin has at SE.h:36484-36489 | SE.h:36255-36266; `src/ai/AIEngine.cpp:2253` |
| Prepay audit | SE.h:2177, 2188, 2202, 2215, 60140-60141, 60156-60157; TS:83459, 83472, 83605, 83621 |

`dupactfold::g_pushed` (TS:107520) is reached only under its verify flag, so leave it. Gate each group on its own print switch. The `[leaf-eval]`
line will then print only on request; no script reads it. `test_prepay_wild_true.cpp:397-399` needs a direct check. Measure with method D.

Weaker third-pass sites, worth taking only in the same edit: TS:140398, 145095 and 143396-143412. They count rare events or run in one deck.

### E10 to E16, briefly
- **E10.** An early return must still run the graveyard-entry trigger and `ResolveAthreosDeath`. The seven repeated lookups are memoised; the copy is the cost.
- **E11.** Use the `alternate_base` argument that miracle and emerge already use. It is identical today because no deck holds both Ruby Medallion and a
  flashback card. If one ever does, the new form is the one that follows the rules. More callers: TS:40057, 40650.
- **E12.** Keep the empty "whiff" entry and the stable order.
- **E13.** A cached `CardParams` must be `thread_local` or built at load. A real memo key for these providers is a separate, riskier step. (3rd pass) Two additions. Five Colour's
  fetch test (DP:27691-27862) works out all six colours and every subset's credit, though the ranking reads only colours a fetch can supply: pass in a mask, but compute
  all six for the `MTG_FETCHRANK` and `MTG_FETCHKEY` prints. Anti-Lifegain (DP:13470) copies a colour vector per land, and its `n_black_src` and `n_white_src` duplicate `src_cnt`.
- **E14.** Extend the 13 `deck_has_*` flags `CollectActions` already reads. Do not add a new mask: some blocks read the top of the library or the opponent's
  graveyard. Do not merge loops, which would reorder actions. The two Ring passes should be deleted with the unreachable route
  (TurnSolver_cpp_9 item 2), not given a flag. (3rd pass) Ten more axes for the same treatment: TS:121522 (Goblin Lackey), 121902 (World War Hulk, Kiora), 122124 (Athreos), 123062 and
  123127 (Emperor Mihail II), 123191 (Leaf-Crowned Visionary), 124034 (Well of Lost Dreams), 124181 (Militia's Pride), 124256 (Ilharg), 124396 (Xenagos). The report proposed a new mask;
  the checker prefers extending the flags, as here. Athreos and Xenagos can also arrive through Replenish.
- **E15.** The good form is at TS:118460-118475. Loops written `for (const Plan& p : all)` must become index loops first. Compare peak memory.
- **E16.** The one-line `.str()` deletions are mechanical. `DefOf` belongs in `TurnSolver.h` beside `Action`.

### E23 to E35, briefly (all 3rd pass)
- **E23.** Derive the mask from the same table the emitter uses. The ability list is written three times today, so join those first (TurnSolver_cpp_1x-2). Build the mana pool only
  when a permanent has a mask bit.
- **E24.** Build the facts on the first refused subset, so other decks pay nothing. `AuraLineRefused` is also called at TS:16827, outside any enumeration, so the facts must be optional.
  The `_VERIFY` flags catch only wrong refusals, not a ceiling that became too loose: compare old and new answers directly. First step: pass the caller's `pool` to the Aura bound.
- **E25.** The first legal host in the sorted list gives today's pick. The sort must be stable. A host with no definition has rank 0 and is not a mana creature. Keep the full
  walk for hosts with their own Aura bonus and for Bruna. Run `MTG_AURA_LATE_BIND_VERIFY=1` once.
- **E26.** The checker lowered this from high to medium, because the lookups run only on value ties. `MTG_PLAN_SORT_BY_INDEX_VERIFY` checks the order.
- **E27.** Safe because longer questions leave at 13349. `AuraHoldProbe` already does it (13481). The statistics line comparing the two id lists needs a small rewrite. The second
  step joins two copies of the same hash table.
- **E28.** Do the early return first: with no outlet or untapper among the casts, the board scan has already said no. The greedy walk may pass a board with Orchard taps applied, so key any kept
  facts on that board. Three debug prints (DP:62973, 73377, 73546) show sinks without a loop and will change.
- **E29.** Keep the reset of `g_legend_keep_asked` on the early exit. The lists are built only when we control a legendary permanent, so most decks gain nothing.
- **E30.** Summing the cost in the loop before writing `sel` is enough. `PlainWalkSequenceForTest` already checks the walk.
- **E31.** `PushTop` must repeat what `insert` records at index 0, including the whole-library read that the index carry counts. Other sites: SE.h:19513, 63500;
  `SpellEffects.cpp:660, 675, 8648`; `EffectHandler.cpp:1445`; TS:93524; `CastAnnouncement.h:157`.
- **E32.** The sacrifice loop at 19907 lacks the `pending_atk > 0` test its neighbours have. Start with that. The boards are the E4 pattern.
- **E33.** `MTG_PB_LAZY_RUN_ORDER` is off with no measurement or reason on record. Time one Triple Triad or Niv-Mizzet game. Either way two flags and one copy go.
- **E34.** Test the unit ceiling and the truncation count in one small lambda used by all six loops. The split between the two drop counters may shift; the rows kept should not.
- **E35.** Loop over plans outside and samples inside. A plan's best possible total is its running total plus the current turn for each remaining sample, and the land tempo bonus must be
  in that bound. Check by comparing the chosen plan on a fixed set of games. No shipped deck plays this mode.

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
| P12 [R] | (3rd pass) Klothys: one branch per (player, card name, colour), not per graveyard card | SE.h:35970-36051 | Modes before and after on Gods | 15 | Low | S | SpellEffects_h_3x-1 |
| P13 | (3rd pass) Free-cast slots are walked as if they differed: with 5 cards and 5 slots, 1,546 assignments for 32 real sets | TS:63756-63774, 27341-27378, 66796 | Positions walked on Five Colour and Coin Flip | 20 | Low | S | TurnSolver_cpp_5x-5 |
| P14 | (3rd pass) Miracle choice: cross once when no miracle was offered | TS:144440, 144659, 144778; `src/core/GameEngine.cpp:1285-1328` | Crossings on Extra Turns | 15 | Low | S | TurnSolver_cpp_10y-5 |
| P15 | (3rd pass) Finale of Devastation: below X = 10, offer a creature only at X equal to its mana value | TS:51663-51708 | Variants on Jumbo Cactuar: roughly 30 against 3 or 4 | 5 | Low | S | TurnSolver_cpp_4y-3 |
| P16 | (3rd pass) "Only new options at a breakpoint": 11 kinds of activation always read as new | TS:7967-8142, 40902, 165654 | `kept_act` in the `bp_newonly` statistics line | 5-10 per kind | Medium | S per kind | TurnSolver_cpp_1x-1 |
| P17 | (3rd pass) Morph end-step menu: offer each pair of Den Protector targets once | SE.h:37714-37733 | Menu width on Morph | 20 | Low | S | SpellEffects_h_3x-2 |
| P18 | (3rd pass) Seven fans that offer identical objects | TS:53739, 53977, 55052, 55161-55201, 55387, 55677 | Variants before and after | small each | Low | S each | TurnSolver_cpp_4y-8 |
| P19 | (3rd pass) Identical Forbidden Orchards walked as different ones: 15 boards where 4 would do | TS:74118-74184 | Prefix boards on the four Orchard decks | 15 | Medium | M | TurnSolver_cpp_6x-8 |
| P20 | (3rd pass) Action fold confuses hand slot 5 with permanent number 5 | TS:26582, 26645, 26653-26705 | `g_fold_drop_src`; all source drops were 0.29% on Snow | 8 | Low | S | TurnSolver_cpp_2y-1 |
| P21 | (3rd pass) Pharika and Cemetery Reaper offer equal graveyard cards separately | TS:63318-63348 | Zombies action counts | more than 6 | Medium | M | TurnSolver_cpp_5x-12 |

- **P1.** There is no evidence yet that root lists cost much; the quoted Hydras game was a different list. The census change itself cannot move play.
- **P2.** Four corrections to the first plan. (1) The equip-route memos (DP:62110, 62828) use the same counter and store answers cut
  by the budget, so they must stay per pass. (2) Plan-list hits do not save billed units. (3) Warm memos make a pass look cheap, and the start gate then
  admits passes it refuses today (TS:154374-154384). (4) The searched second-main memo stores cut results, so leave it out.
- **P3.** A deeper pass cannot win earlier, but it can today replace the win turn with a later one. So this is more than a tie change.
- **P4.** This is a structural exception to "no unbudgeted-only changes": under a budget the shallow pass is the fallback. Say so in the comment.
- **P6.** A sixth, the Ring-bearer loop, is unreachable. A stop also needs handling for unfinished plans, so the reflection-fan code cannot just be copied.
  (3rd pass, `TurnSolver_cpp_9x-12`, `TurnSolver_cpp_9y-9`) Four more loops for the same helper: Well of Lost Dreams (124085-124103, Clerics, also in continuations), the land-position probe (130424-130456), held-fetch crack-first
  (127397-127453) and Karoo-first (129767-129814). The cost of the Karoo loop is unverified.
- **P7.** Skipping the winner without adding a candidate saves work and cannot change the pick. Looking at one more is the play change.
- **P8.** Seven of the 14 are covered by a combat-pin test elsewhere. Adding those to the skip test could drop distinct lines.
- **P10.** No engine code reads the fields by name, but the default `==` on `Action` and `Plan` compares them and drives real folds. Check that no such
  comparison sees a plan with filled records. `test_cyclone_remand_chain.cpp` reads one field. One more write is at TS:94970.
- **P11.** Twelve loops edit counts in place and three sites erase entries, so it is larger than it looks. Boards that miss the memo today may match.

**P12 to P21 (3rd pass).** Except P16, each removes identical or dominated choices, so every distinct line stays findable. Play can move only because budget is freed or ranks shift. Under your
collapse rule they need no speed gain to be worth doing, only a proof and the usual ground-truth check.
- **P12.** Gods runs four Golgari Grave-Troll and four Stinkweed Imp, so equal branches are real. First copy wins. Build the text labels only for the human. Whether the
  search tables already absorb the duplicates is **unverified**. The red or green choice is a branch on mana; that is a separate question under your 2026-12-16 rule.
- **P13.** Adding the rule only beside 27355 would do nothing: by default the function leaves earlier, through `DupCompactReject` (27341). Put it in both paths, for odometer selections only.
  Duplicate plans are already merged later, so the saving is positions walked and plans built.
- **P14.** With no offer the pin is not cleared, so the two results get different keys. Clear it in the same change.
- **P15.** Finale's extra effect starts at X = 10, so keep the full list from there. Offer "find nothing" only at X = 0. The provider already allows only three of Jumbo's five creatures.
- **P16.** It errs on the safe side today: work is repeated, no line is lost. A bit set too freely **would** lose a line, so each kind needs its own test. Skip any kind whose `kept_act` is
  near zero. Two (the Vampires steal and Westvale's transform) are recorded as deliberate. The two face-up flips are also affected.
- **P17.** One part cannot change play and can land alone: skip a subset whose shorter payment already failed (SE.h:37659-37666, one line). Also measure the menu rebuild per rank (37813-37821).
- **P18.** Fleshbag Marauder, Boros Charm, clones, Expropriate, awaken and Surgical Extraction. Fold with the full key plus the controller. Awaken needs the bounce-land exclusion of
  `FoldInterchangeableAuraHosts`. Dropping our own face from Boros Charm is a prune and belongs in the provider. Whether later passes already merge these is **unverified**.
- **P19.** The same walk serves the search (112133). The proof must cover provider rules that read a source's number. The report's early test for "no Orchard" saves almost nothing.
- **P20.** Give hand slots their own number range through one helper. Keep each site's own rule for actions that carry both numbers.
- **P21.** One card per name is **wrong** for the Reaper: two Reapers would both point at the same copy, and the line that exiles two would be lost. Tag equal copies instead.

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
- `TurnSolver_cpp_5x-7` (3rd pass): `MTG_SPORE_K_DUMP` is read from the environment for every spore source (TS:61217; also 55264). Make both static, one word each. If the histogram goes, edit `docs/design/fade-k-axis-landmarks.md:179, 240`.
- `TurnSolver_cpp_1-8`: the payment probe copies the selected actions needlessly (TS:14218-14227, 14289). Splitting the 391-line walk (13608-13998) is M; share the numbering helper with `mana.md` item 1.
- `TurnSolver_cpp_2-11`: cast-order sort calls the provider four times per comparison (TS:16933-16939), on memo misses only. Keep the `CastOrderNameTieLess` tie-break.
- `TurnSolver_cpp_3-8`: `MTG_SAC_COLOR_CAP` is read from the environment on every call (TS:43161). Make it static, or delete the lever. (3rd pass, `TurnSolver_cpp_3y-9`) The function around it, `ChosenFloatColorCandidates`, looks up every card in the library at eight call sites, four of them per source. Compute it once per collection and merge its near-copy (43200-43227). About -30 lines.
- `TurnSolver_cpp_4-12`: string copies and twelve string sets while emitting actions (TS:47572, 47620, 51691-56144). The repeated board scan is at about 57465-57472.
- `TurnSolver_cpp_5-8`: two skips keep the digits of dropped lines, so a vector grows (TS:71468, 71476). Two lines.
- `TurnSolver_cpp_6-11`: whole `Action` copies in pair loops and about 14 separate candidate scans (TS:73287-73341, 73576, 74625-75102, 77668, 78204-78236). Smaller than first stated.
- `TurnSolver_cpp_7-13`: the attack-release memo keeps up to 2,048 boards per thread (TS:87538-87604). Memory is the reason to act. A hash index with the same order and capacity is safe; a smaller memo **can move budgeted play**.
- `TurnSolver_cpp_10-9`: an `AIEngine` and `GameEngine` are built per preparation step (TS:135046, 135104, 135218, 135361). The postponement replay already reuses one pair, which suggests it is safe. S-M; medium risk until checked.
- `TurnSolver_cpp_11-6`: `FsOrderSig` is computed up to four times per node (TS:149029, 149063, 149103, 149138). Keep it in a local. The full state key costs far more.
- `TurnSolver_cpp_12-15`: the Orchard setup check copies libraries and cards to compare them (TS:162582-162600). Hinata only. A new comparison must keep the library's visibility and known-card fields.
- `perf_hot-2`: cache the library digest (TS:136417-136420). Do E22 first. Already proposed in `perf-pass-2026-09-11.md`; roughly 0.2-0.6%. A write through an earlier mutable reference could leave it stale, so it needs a verify mode. S-M.

**Search and enumeration, 3rd pass**
- `TurnSolver_cpp_9y-7`: the land-search pin fan looks up Karametra and scans for her on every plan, though only Gods plays her (TS:124915-125199). Hoist the count and copy it per plan, because the loop changes it. Return cached lists by reference, delete the unused `tw` widths and the dead `upkeep_tutor_due` gate (124612-124628). ~60 lines.
- `TurnSolver_cpp_5x-8`: one full state copy per lord in hand to price one Saproling Burst count (TS:61513-61548). Test the two cheap facts first. 8 lines.
- `TurnSolver_cpp_4y-4`: Tooth and Nail builds a few hundred candidate sets as strings with no cost test first (TS:54812-54878). Remove duplicate names, then ask the provider about the library pair before adding hands. A cost test needs a true upper bound on mana. S-M.
- `TurnSolver_cpp_3x-1`: Morph copies the board and pays for every subset with a same-turn flip (TS:29208-29245). Keep a small table from combined cost to answer. 20 lines.
- `TurnSolver_cpp_4x-7`: the madness convoke check rebuilds board facts for each marked subset (TS:49298-49453, Vampires). Two Orchard helpers copy whole actions per subset (50256-50264, 50334-50353; Hinata, Stuffy Doll). M.
- `TurnSolver_cpp_6x-7`: Orchard lines are fully built before they are compared (TS:74346, 74395, 74456-74460). Compare the value first; the helper must copy the prefix sum and the idle rule at 74268. Gain probably small.
- `TurnSolver_cpp_9y-8`: `PreferMillFetchHold` copies each plan and rebuilds a hand map for each key (TS:127464-127550). Mill only. 30 lines.
- `TurnSolver_cpp_6y-5`: the whole-turn prepay runs in a probe and again for real (TS:85948-85975, 98041-98045). Two gates and the payment cache already absorb part. Measure the share on Maze's End before restructuring; the 16.1 s to 7.2 s figure belongs to a different repeat, already removed. M, medium risk.
- `TurnSolver_cpp_6y-6`: the unpayable prune rebuilds board facts and finds the same land three times for each plan (TS:86052-86098, 86184, 86224-86234). It also builds a `GameState` that only a test hook uses. 30 lines.
- `TurnSolver_cpp_6y-7`: small allocations on each apply (TS:83989-83995, 86588-86603, 86494-86507). Two shared key lists are copied where a reference would do.
- `TurnSolver_cpp_12x-9`: the new-cards filter rescans the hand for every plan (TS:165451-165467, 165534-165695). Cache the slot per land name and stop once `uses_new` is known. 20 lines.
- `TurnSolver_cpp_12x-5`: every breakpoint key compares the 1.2 KB switch table (TS:164579-164601). The better target is the mixing loop at MP:19117-19121. The table has many direct writers, so keeping a hash beside it is M and medium risk. Profile first.
- `TurnSolver_cpp_10x-6`: the search key scans the hand up to three times per player and folds game-wide coin and phasing state twice (TS:136175, 136221, 136316, 136331-136352). New flags must default to yes.
- `TurnSolver_cpp_10y-7`: hint entries are stored at unlimited budget, where they are never read (TS:141874-141876). Do **not** test `Unlimited()` alone: it is also true for sub-budgets inside a budgeted search. ~15 lines.
- `TurnSolver_cpp_10y-8`: four maps in the line cache are not counted against the memory pool (TS:140966-140973, 149417-149429). Charging them **can move play** when the pool is full. Measure their growth first.
- `TurnSolver_cpp_2x-11`: the payable-order search asks `GrowingLandOrder` twice on the same inputs (TS:18041, 18022). Give the new "already asked" argument a default, because there are other callers.
- `TurnSolver_cpp_8x-7`: the {X} waste rule is asked again after it already said no (TS:107124). One line; keep the verify term. Hydras and Lifegain Heliod.
- `TurnSolver_cpp_7x-11`: nine separate scans of the plan's actions start every apply (TS:88262-88281). Count first; plans are short. M.
- `TurnSolver_cpp_8x-12`: a `std::function` wraps the hot subset body though it is assigned once (TS:105083, 105140, 105151). 4 lines, very small gain.
- `TurnSolver_cpp_2y-10`: seven small repeats in the mana and Aura-host helpers (TS:24404-24406, 24611-24617, 24669-24709, 24887, 25035, 28772-28777), plus an unused parameter at 24343.
- `TurnSolver_cpp_4y-11`: small repeated scans and string keys per trick (TS:54166, 54230, 54532, 54665, 52200-52205).
- `TurnSolver_cpp_6x-11`: the hold ladder retries holds that contain a failed one. The gain is close to nil, because it goes from large to small and failures are cached. Keep only the change to use `push` at TS:81869-81872.
- **Fixed limits met on the way.** These concern completeness, not speed. Replicate 8 (55868), human X 20 (51837), combat landfall classes 4 (125431), Khalni cracks 3 (125319), crack subsets up to 6 activations (124836). The scry limit of 126 (54466) cannot bind today, since the largest scry is 2. Sources: `TurnSolver_cpp_4y-11`, `TurnSolver_cpp_9y-9`. The second also lists three hand-written "base plan" filters (124632, 125594, 125652). The look-top one misses six choice fields; whether any deck mixes them is **unverified**.

**Payment and rules code**
- `mana-7` with `perf_hot-9`: one early test around the Worldfire blocks (MP:14019-14777) and a deck flag for the Orchard scan (MP:15351). Well under 0.5%, but easier to read. First confirm that only Worldfire sets the `t_wf_*` flags.
- `SpellEffects_h_5-16`: `std::stable_sort` on five elements allocates (SE.h:59934, 59960, 60370, 60412, 60433). Use an insertion sort.
- `SpellEffects_h_5-17`: test payability cheaply before copying the state (SE.h:64429, 65303, 66568, 67013, 67079). `PaymentManaCovers` can replace only the three pure payability probes. S-M.
- `SpellEffects_h_5-18`: repeated front erases on the library (SE.h:62213, 62331, 62504, 64202). `Library` has no range erase, so use its draw cursor or add one. The sort at 61651 is redundant. The put-back half is E31 (3rd pass).
- `SpellEffects_h_4-11`: allocations and whole-permanent copies in the untap loop (SE.h:57319-57369, 56939, 57279, 57518, 57541). Accomplished Alchemist only.
- `SpellEffects_h_3-11`: event text built with nobody listening (SE.h:32362, 32386, 32477-32487, 33041-33050, 38323-38359, 38438-38467, 32033-32057, 36638).
  - More sites (3rd pass, `SpellEffects_h_2y-14`, `5y-12`): SE.h:22906, 23099, 23161, 26707, 26854, 27397, 27446, 27626, 28333, 32262, 71964-71965, 73754-73776; `src/core/EffectHandler.cpp:2442`; TS:91537, 91604, 91638, 91712. Two also feed a human prompt (27397 and the Cyclone walk), so build those for the chooser too.
- `core_rest-6`: every priority-menu option carries a whole `Action` and stack entry (`src/core/UpkeepPriority.h:18-32`). The choice must keep the card number and trigger kind, and a unit test pins the current check. S, then M. Mostly Triple.

**Payment and rules code, 3rd pass**
- `SpellEffects_h_1x-4`: convoke re-reads the board's haste sources for each creature that entered this turn (SE.h:6211-6235). Gather them once and test power first. 4 lines. Token decks with convoke.
- `SpellEffects_h_3y-11`: land-mana bonuses walk the board twice where once would do, copy host lists, and repeat the land-Aura loop four times (SE.h:41484-42039). Accomplished Alchemist, Hydras, Panglacial Ramp. About -50 lines. A const reference needs storage when no memo is bound, so a total-only reader is simpler. M.
- `SpellEffects_h_4x-3`: the steal resolver recomputes full identity keys for every slot (SE.h:45760-45833). `ResolveTapSacBodies` (45926) shows the right form. The second copy (TS:19806-19830) skips a missing slot and omits the subtype test, so a shared picker must allow for both. Vampires. S-M.
- `SpellEffects_h_3x-3`: madness tries every way to pay, then takes the first (SE.h:30909-30941, 31074). Stop early through a parameter used only at 31074, because TS:49111 needs the full list. Mainly Markov Baron.
- `SpellEffects_h_1x-3`: token loops that could use the bulk `CreateTokens` call. **Low, not medium:** the two sites the report ranked first make one token each. Real ones: Krenko (SE.h:19989), Hunted Phantasm (17694), Hornet Queen and Siege-Gang (17592), Terastodon (17581), Utvara (31501), two sorceries (5815).
- `SpellEffects_h_1y-10`: Well of Lost Dreams makes about eight state copies per probed life gain (SE.h:12641-12720). Limit the search by available mana, if that bound can never be too low. Clerics.
- `SpellEffects_h_2x-13`: `ScepterImprintedCard` copies a whole card, sometimes only to answer yes or no (SE.h:16806). Return a pointer, but 72121 and 49383 must keep a copy. Three callers missing from the report: `src/main.cpp:307, 1411` and SE.h:68779.
- `SpellEffects_h_1x-10`: Life from the Loam builds card sets as text and parses them back (SE.h:5445, 5477, 5504, 4362; DP:33550). One parser in place of three. Gods. About -40 lines.
- `SpellEffects_h_1x-6`: each untap effect builds a list for a counter only the mana oracle reads (SE.h:1736, 42786, 43067, 52575). 10 lines.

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
  - Same pattern in Maze's End (3rd pass, `DecisionProviders_cpp_6y-4`): the key builder is written twice (DP:85337-85349, 85441-85453) and one runs for every plan. First step: return before building any key when no admitted plan has a Maze's End fetch. Keep the exact comparison on a hit. One helper can serve both decks.
- `DecisionProviders_cpp_6-12`: Elves cast order builds a diagnostic label every time (DP:88662-88865). Build it only when the probe is on.

**Providers, 3rd pass** (one deck each)
- `DecisionProviders_cpp_5x-3`: Shrines cast dominance recomputes board, mana and hand facts for every plan (DP:67070-67171, called at TS:128694-128719). Build them once per list and keep them no longer than the list. S-M. The best of this group for Shrines.
- `DecisionProviders_cpp_2y-2`: Creature Giving's Orchard filter rebuilds and string-compares the board once per tap (DP:26606-26769). The answer is the same for every Orchard, so compute it once per action list. That is the main gain, not reordering its tests. ~60 lines.
- `DecisionProviders_cpp_2y-4`: Walls repeats the same subset search for every mana source (DP:29356-29408). First step: pass `HasteSources` in at 29318, 4 lines. A shared answer must be recomputed after each tap. M, medium risk.
- `DecisionProviders_cpp_4x-6`: Pirates' curve plan tries every assignment and tests it only at the end (DP:46919-46952). Five to seven castable threats is usual (1,024 to 16,384 leaves); eight gives 65,536. Cut branches that overspend or cannot beat the best. Keep the order and the strict `>`.
- `DecisionProviders_cpp_3y-3`: Fluctuator copies the board and pays, even when the result cannot change the order (DP:45204-45279). Return early unless the set holds a slot 1-2 card **and** a slot 3-5 card. 6 lines. It may free billed units, so budgeted games **can shift**.
- `DecisionProviders_cpp_1y-5`: Bruna's `HoldForCombatAuraSwap` solves the same subset problem for each mana creature (DP:10421-10506). One result per attack declaration is sound. S-M.
- `DecisionProviders_cpp_5x-4`: the Alchemist combo rule redoes subset cost and payment for each loop option (DP:70691-70834). Build the table once. The combined deploy check depends on the option and must stay inside.
- `DecisionProviders_cpp_6y-5`: Maze's End tutor menu ranks inside the sort comparison and searches for Talon Gates twice (DP:83328-83336, 83371-83382, 83412-83425, 83440-83467, 83510). About -30 lines.
- `DecisionProviders_cpp_5y-5`: EDF's Aura-range search builds orders already known to fail (DP:75081-75133). It saves building at most a quarter of the orders and no payment walks. 8 lines.
- `DecisionProviders_cpp_2x-5`: Treasure Hunt counts lands on top of the library before looking at the plan (DP:17231-17378). The count stops at the first nonland, so the gain is small. 6 lines.
- `DecisionProviders_cpp_2x-10`: Hinata's tutor ranking and untap choices repeat scans for each candidate (DP:21406-21412, 21131-21235, 21052-21070). ~30 lines.
- `DecisionProviders_cpp_5x-6`: the Cultivate and Kodama's Reach fold copies every plan before hashing (DP:67966-68025). Hash first and copy only on a possible pair.
- `DecisionProviders_cpp_5x-8`: Green Stompy scans every zone at each Utopia Sprawl choice (DP:68096-68118). Same cure as the Snow certificate above.
- `DecisionProviders_cpp_3x-9`: one Walls Zenith call walks the library up to three times (DP:32258-32459). The report said five.
- `DecisionProviders_cpp_1x-8`: the second-legend check reads every zone before looking for a copy on the board (DP:4934-4948). The two board loops differ (4938 also needs `PermanentIsLegendary`), so do not simply merge them. Keep Mana.
- `DecisionProviders_cpp_1y-4`: the end-step hold check is written twice and also run to feed a counter (DP:10644-10684). -7 lines.
- `DecisionProviders_cpp_3y-8`: string sets in `TrickTargetCandidates`, a board scan for each Critter rank, two mana pools for each Angels second-main action (DP:41392-41507, 42008-42038, 43219-43228).
- `DecisionProviders_cpp_4y-11`: a whole-state copy per tutor cast (DP:58891), two uncached environment reads (55251, 55357), hand and untap sets rebuilt on each blink (59816-59817, 59920-59932). Using `hand_idx` at 58823-58836 can change which copy leaves the hand, so treat that one as a **play change**. Several smaller rows were only confirmed to exist.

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
| (3rd pass) EDF's 337 million candidate orders are the saving in `DecisionProviders_cpp_5y-5` | Measured with the prefix rule already on. At most a quarter of the building goes, and no payment walk |
| (3rd pass) Finale offers 90 variants instead of 15; Tooth and Nail builds 1,900 pairs | Jumbo has 5 distinct creatures. About 30 against 3 or 4, and a few hundred |
| (3rd pass) Every uncached `EnvOn` call builds a string | The string is built only when the variable is set. The usual cost is one `getenv` |

## 9. Suggested order

1. **Any quiet moment, outside the engine:** D3, D4, D2, D1, D5, D7.
2. **One fresh profile** per section 2, plus the census correction in P1.
3. **Small engine edits, one at a time:** E1, E17, E2, E18, E19, E7, E9, E22, E21, E27, E29, E30, E11, then `TurnSolver_cpp_7-3` and `TurnSolver_cpp_5x-7`.
4. **The deck flags together:** E6, E20 and the E14 sites. They share the stamping code, the size assert and one identity check.
5. **Medium edits the profile supports:** E3, E4, E8, E24, E23, then E5 together with first-review `performance.md` item 1.
6. **Sound folds:** P12, P13, P14, P15, P17. Then P16, only for the kinds the statistics show.
7. **Other play changes last,** and only where the sizing step shows a cost.

E5, E7, E8, E24 and E27 touch payment code, so agree them with the payment work first. E15 and P10 touch code many branches edit.

## 10. What I checked

- **Read again for this page:** the code for the rows marked [R], and TS:95121. For E9 I read only the plan-cache, leaf and id-hint counters.
- **Confirmed while reading, beyond the reports:** the link between E1 and the measured Fungus change, and the later fix that took part of that gain.
- **Third pass.** I read the code for every new row in the top ten (E17, E18, E19, E20) and for E21, E22, E26, E27, E29, E30 and P12. In E20 I read the helpers marked [R], not every caller.
  In E24 I read only the haste and lands scans. Beyond the reports: `has_x` alone keeps the E21 hash exact, and the three recorded sizes of `Action` disagree.
- **Counts.** The third pass gave 101 findings, one of them reported twice (SpellEffects_h_4x-1 and 4y-1). All are placed: 19 new engine rows, 10 new play rows, additions to existing
  rows, and the "3rd pass" lists in section 7. None was dropped. Where a checker lowered a rating, the lower one is used.
- **Not done:** no profile, no timing, no test. I did not reopen the code for the other rows in sections 3 to 7.
- `decks/` and `test/mana_clean.json` are not in the snapshot. Deck lists come from the checkers; the file size from the live checkout.
