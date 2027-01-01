# perf_hot: inefficiency on hot paths

Read-only review of the snapshot `/workspaces/MagicDeckTester/build/scratch/review2/tree`. All paths below are relative to it.
Nothing was built, run or measured. **Every gain below is an ESTIMATE** taken from profiles already in `docs/design` plus reading the code.
Counts come from greps and two small Python counters that skip comment-only lines; they are textual counts, not execution counts.

## What to do first

| Order | Finding | Why | Effort | Play |
|---|---|---|---|---|
| 1 | perf_hot-1 (card-database checks that never switch off) | one stamp per trait, affects every deck | S | identical |
| 2 | perf_hot-2 (library digest per search key) | contained in one class | S-M | identical |
| 3 | perf_hot-3 (fresh board copies per candidate) | the scratch class already exists | S-M | identical |
| 4 | perf_hot-4 (payment source table) | the largest gain, only for payment-heavy decks | M | identical |

Everything else is smaller, or is a wide edit better made while the repository is quiet.

**How to measure any of these.** Build `./build.sh profile`. Run callgrind with `--toggle-collect='GameEngine::RunGame*'`, `--threads 1`, on a fixed seed, before and after (method: `docs/design/perf-pass-2026-09-11.md`).
Instruction counts are repeatable on a busy box, but they under-count bulk copies (`rep movsb` is about 1 instruction per byte) and do not see cache misses. So perf_hot-2, -3 and -5 also need a CPU-time A/B on a quiet box, with `MTG_PGO=0` on both arms.
Identity check for all of them: smoke digests **and** work units both unchanged. Work units matter because budgeted search spends them; an optimisation must not change what `workctr` is charged.
Useful decks: Shrines and Snow (payment), Buyback and Vampires (keys, scans), Shades (plan application), Fungus (tokens, lords), Triple (upkeep).

**Relation to the first performance report.** Its 11 items are not repeated. perf_hot-3 and -4 are new sites of its general theme (state copies); perf_hot-5 adds to its item 9 (cold fields), on different structs.

---

## perf_hot-1. Lord-bonus passes guarded by checks that are true for every deck

- **Where:** `src/core/SpellEffects.h:10318` (quest anthem), `:10220` (hand-size anthem), `:10266` (life anthem), all in `ComputeLordBonus` (`:9886`). Predicates: `src/cards/CardDatabase.h:6903-6925`, computed at `src/cards/CardDatabase.cpp:1364-1405`.
- **Evidence:** `HasQuestAnthem()` and the two threshold values are computed over the whole of `cards.json`, which every run loads (`src/main.cpp:12135`, `:13750`). So `HasQuestAnthem()` is always true, and the quest pass walks the battlefield for every deck. The hand anthem walk runs whenever the hand is at or below the largest threshold in the database.
  The code already knows: `src/core/GameState.h:1257` and `:1389` and `SpellEffects.h:9799` say these predicates do not gate by deck. The comment in `CardDatabase.h` near `:6922` still implies that they do. `GameState` uses per-deck stamps (`deck_has_*`) for other traits, but a grep for `deck_has_(lord|quest|anthem|life_anthem|hand_anthem)` finds none for these.
  About 25 call sites pass no prefiltered lord list, so they also pay the main lord walk; examples are `SpellEffects.h:11519, 11537, 11610, 14599, 21433`, `src/core/Combat.cpp:25`, and `EvalCard` in `TurnSolver.cpp` near `:20960`.
- **Profile:** `ComputeLordBonus` is up to 3.4% (perf pass 2026-09-11) and 1.18% on Buyback against 0.23% on Hinata. On the worst Fungus cell, the quest and hand walks were 59% and 26% of its self time.
- **Change:** stamp `deck_has_lord`, `deck_has_quest_anthem`, `deck_has_hand_anthem` and `deck_has_life_anthem` in `GoldFishRunner::StampDeckTraits`, default **true** for unstamped boards. Test them before each pass. Correct the `CardDatabase.h` comment.
- **Size / risk:** about 40 lines. Byte-identical. The risk is a stamp that misses a source: include the sideboard, the opponent's list and cards that can become copies, as the existing stamps do.
- **Effort:** S. **Estimated gain:** 1-2% on creature decks, near 0 on others.

## perf_hot-2. Every search key re-hashes both whole libraries

- **Where:** `src/ai/TurnSolver.cpp:136417-136420`, inside `BuildSimKeyBase` (`:135916`).
- **Evidence:** the loop does `ldig = ldig * P + p.library.RawAt(li).m_name_hash` for every card of each library. `Card` is about 136 bytes, so ~110 cards touch about 15 KB, roughly 110 cache lines, per key. Between two keys the libraries have usually not changed, or have lost only their top card.
- **Profile:** `BuildSimKeyBase` is 2.9-3.9% on Buyback; the older `BuildSimKey` figure is 4-9%; Vampires 5.9%. The digest's share of that is not measured.
- **Change:** cache the digest in `Library` with a valid flag. Clear it where the class already clears its seal (25 `m_seal = 0` sites in `src/core/Library.h`), and copy it with the library. The key value stays the same, so memo hits and work units do too.
- **Size / risk:** about 50 lines, contained in one class. Byte-identical. The risk is a mutation path that skips the seal reset; add a debug check that recomputes and compares. `Library` grows past its 48-byte `static_assert` (`Library.h:585`), as do the size asserts in `src/ai/Dominance.h:250, 321, 776`.
- **Effort:** S-M. **Estimated gain:** 1-3%, probably under-reported by instruction counts because the cost is cache misses.

## perf_hot-3. Search candidate loops build a fresh board copy each time

- **Where:** the main one is `src/ai/TurnSolver.cpp:161021`, `GameState copy = cp_shared != nullptr ? *cp_shared : state;`, once per candidate in `SolveWithLookahead`. Others in the same file:
  - `SolveWithLookahead`: 159318, 162007, 162299
  - `FSLineWin`: 148914, 149490, 152033, 152146
  - `FSLineTail`: 146894, 146986, 147268, 148180, 148246
  - `SolveUncachedBody`: 76618, 76689, 76731, 76832, 77042, 77091
  - `EnumeratePlansCoreOnBoard`: 107287, 108606, 108757, 108777, 108816, 111489, 111534, 111750, 111867
- **Evidence:** 220 `GameState` copy declarations in `TurnSolver.cpp` (text count; many are cold). A fresh copy allocates every zone vector again. The library (~7-8 KB) and a 15-permanent battlefield (~5.5 KB) exceed the pool allocator's 512-byte limit (`PoolAllocator.cpp:54`), so they go to `malloc` each time.
  The fix already exists three times over: `PayScratch` (`TurnSolver.cpp:1531`), `RampScratch` (`ManaPayment.cpp:10744`) and `OracleScratch` (`ManaOracle.cpp:1343`) are the same idea, a per-thread stack of warm boards that keep their capacity. A comment near `TurnSolver.cpp:110535` records that pooling one enumeration board removed 839k allocations.
- **Profile:** state copies are 1.5-2.8% on Buyback and about 10% on EDF; `operator new` is 2.6-4.3%.
- **Change:** move one scratch class to a shared header, replace the three copies, then convert 161021 and the `FSLineWin` / `FSLineTail` sites. Convert the rest only if a profile shows them.
- **Size / risk:** about 100 lines for the header and the first sites. Byte-identical. Check each site for a board that is moved out or outlives its scope. Warm boards hold memory per depth and thread, so watch the resident-size gauge (first report item 7).
- **Effort:** S-M. **Estimated gain:** 1-3%, more on copy-heavy decks.

## perf_hot-4. The payment source table uses the viewer's menu builder and full board copies

- **Where:** `src/ai/ManaOracle.cpp:1730` (`BuildSources`), `:1764`, `:1391` (`MeasureFace`), `:3769` (`RefinePaymentImpl`, which calls it at `:3793`); `src/ai/ManaPayment.cpp:17366` (`HumanPreTapOfferFor`).
- **Evidence:** on each refine-memo miss, for every untapped permanent, `BuildSources`:
  1. calls `HumanPreTapOfferFor`, which builds strings and vectors for the viewer's tap menu. That includes display `note` text (`ManaPayment.cpp:17126, 17225, 17263, 17300, 17312`), which I found read only at `src/main.cpp:264` and `:6268`;
  2. builds a string class key and looks it up in a `std::map<std::string, size_t>`;
  3. for each face, `MeasureFace` copies the full `GameState`, both libraries included.

  The offer is computed before the class key, so ten identical Forests do step 1 ten times. `RefinePaymentImpl` also uses `std::set<int>` and a `std::map` keyed on a vector of pairs, and copies the board again per option considered.
- **Profile:** refine tables are 10-21% inclusive on Shrines. In Triple's upkeep profile `HumanPreTapOfferFor` alone is 22%.
- **Change, in this order:**
  a. skip the `note` text unless a human is playing;
  b. compute the class key first and reuse the result for identical permanents, but only if the key covers everything the offer reads;
  c. use one scratch per `BuildSources` call with the libraries left out, as `linepay::SnapCopy` does (`LinePayProbe.cpp:434`), computing anything that reads the library beforehand;
  d. replace the small sets and maps with sorted vectors.
- **Size / risk:** (a) about 15 lines; all four about 150. Intended byte-identical. (b) and (c) carry the risk: a permanent's tap can depend on its number, attachments or counters. Run old and new side by side in a check mode first.
- **Effort:** S for (a), M for the rest. **Estimated gain:** 3-8% on Shrines-like decks, more in Triple's upkeep, near 0 where refine rarely misses.

## perf_hot-5. `Card` and `Permanent` are wider than their contents need

- **Where:** `src/core/Card.h`; `Permanent` size assert in `src/ai/Dominance.h:250`.
- **Evidence:** `Permanent` is 368 bytes by `static_assert`; `Card` is about 136 (from the first report). By hand count, `ManaCost` is about 52 bytes of ints and pip arrays holding tiny values, and power and toughness are `optional<int>`, 16 bytes together. `CounterList` is about 60 bytes inline and usually empty. These bytes are copied for every card in both libraries on every state copy.
- **Change:** store pips and generic cost in 8 or 16 bits, and power/toughness as 16-bit values plus a flag. Leave `Permanent` for a second step.
- **Size / risk:** about 100-200 lines, plus accessors. Byte-identical if the hash folds the same widened values. Check the largest cost, X and token power that can reach a `Card`; keep it trivially copyable; update the size asserts.
- **Effort:** M. **Estimated gain:** `Card` to roughly 85-90 bytes, cutting a third of library copy bytes; 1-3% overall. perf_hot-2 and leaving libraries out of scratch boards (first report item 1) take part of the same gain, so measure after those.

## perf_hot-6. `CollectActions` scans the battlefield separately for each mechanic

- **Where:** `src/ai/TurnSolver.cpp:50581`, about 16,060 lines.
- **Evidence:** 144 battlefield loops, 160 `LookupCached` calls, 231 vector declarations, and 19 set or map declarations, 16 of them `unordered_set<std::string>` (for example 51691, 52958, 54412, 56144, 60468, 63364). 17 of the loops sit at the function's outermost block level; most of the rest are inside per-card or per-mechanic conditions, so 144 is not the per-call count.
  `CardParams` (`src/cards/CardDatabase.h:38-6332`) declares about 1,300 fields, so each mechanic's test tends to read a different cache line of a multi-kilobyte record.
- **Profile:** `CollectActions` self time is 2.8-4.6% on Buyback and 1-3.7% in the 2026-09-11 pass; it is 22% inside Triple's upkeep responses.
- **Change:** give each `CardDefinition` a bitmask of mechanic families, computed at load. On entry, OR the masks of your permanents, hand and graveyard, and skip a mechanic's block when its bit is absent. Start with the unconditional loops: 56263, 57733, 57869, 58557, 58674, 58988, 59386, 62070, 63120, 63318, 63358.
- **Size / risk:** about 20 lines of plumbing plus 1-3 per block, so it can land in pieces. Byte-identical if every mask is right. The risk is a block that also serves granted or copied abilities; add a check mode that runs a skipped block and asserts it adds nothing.
- **Effort:** M. **Estimated gain:** 1-3%.

## perf_hot-7. Each plan application builds six `std::function` closures

- **Where:** `src/ai/TurnSolver.cpp:89123, 89127, 89133, 89247, 90361, 90367`, in `ApplyPlanDirectBody` (`:87949`). Also `:105083` and `:105089` per enumeration, and recursive lambdas at `ManaOracle.cpp:2565, 2824, 2866, 3260, 3484`.
- **Evidence:** these are declared as `std::function` so they can call each other, then assigned `[&]` lambdas (90243, 94690, 94919, 95286, and just after 90367). A lambda capturing more than two references does not fit libstdc++'s 16-byte inline buffer, so each assignment allocates. I inferred the capture sizes from the code. `apply_one` takes about 25 parameters, including a `std::string` by value.
- **Profile:** plan application is 37-52% inclusive on Buyback and Shades; the closures' own share is not measured.
- **Change:** use a small non-owning `function_ref` type (the lambdas outlive every call), and pass the string by reference. A context struct with member functions is cleaner, but belongs with splitting the function up.
- **Size / risk:** about 40 lines. Byte-identical. A `function_ref` must point to a named lambda, never a temporary.
- **Effort:** S. **Estimated gain:** 0.5-1%.

## perf_hot-8. Token prototypes are rebuilt on every creation event

- **Where:** `src/core/SpellEffects.h:13105` (`BuildTokenProto`), about 35 call sites; `src/core/NameRegistry.cpp:19` (`Intern`).
- **Evidence:** each event builds a name with two `std::to_string` calls and concatenation, interns it (string hash and map lookup), hashes it again, interns each subtype and parses keyword strings. The inputs are nearly always the same few tokens. A comment there records interning at 18.4% inclusive on the worst Fungus cells before prototypes were shared within one event.
- **Profile:** Buyback shows string interning and hashing at about 5% in total, from all sources.
- **Change:** a small `thread_local` cache of finished prototypes, keyed on all the arguments.
- **Size / risk:** about 40 lines. Byte-identical. Confirm that callers write per-token state only to their own copy.
- **Effort:** S. **Estimated gain:** 1-3% on token decks, 0 elsewhere.

## perf_hot-9. Card names and provider names are compared as text, including in the payer

- **Where:** `src/core/NameRegistry.h:71`. Densest hot site: `TapForCostSharedBody`, `src/ai/ManaPayment.cpp:14000-15349`.
- **Evidence:** comparing an interned name with a literal runs a full string comparison. There are 518 `m_name ==/!= "literal"` lines and 196 `card_name ==/!= "literal"` lines in `src/ai` and `src/core`, but only 13 `static const InternedName`. `TapForCostSharedBody` alone has 113 such comparisons in 27 battlefield loops. There are also about 63 `strcmp(...Name(), "Deck")` tests (TurnSolver 27, ManaPayment 24, ManaOracle 10, SpellEffects.cpp 2).
- **Profile:** `TapForCostShared` is 18% inclusive on Shades and 31.7% on EDF. The share due to comparisons is not measured.
- **Change:** first, overload `operator==` for string literals so the length is known at compile time and checked first: one place, no call sites change. Second, put one early test around the Worldfire-specific blocks in the payer (from about `:14015` to `:15100`) so other decks skip them.
- **Design note:** card-name choices inside the engine's payer also sit badly with the rule that heuristics live in providers. Moving them there is a larger change that may move play.
- **Size / risk:** about 15 lines for the first two steps. Byte-identical.
- **Effort:** S. **Estimated gain:** 0.5-1.5% on payment-heavy decks.

## perf_hot-10. Subtypes are matched by string although integer ids exist

- **Where:** `src/core/SpellEffects.h:13766-13780` (`CardHasSubtype` and the existing `CardHasSubtypeId`).
- **Evidence:** 104 `CardHasSubtype(..., "literal")` calls, and 77 loops of the form `for (const std::string& x : ..._subtypes)`. `SubtypeRegistry::Id(string_view)` constructs a `std::string` and hashes it on each call, and it is called at run time at, for example, `ManaPayment.cpp:5314`, `TurnSolver.cpp:10483, 10663, 12993, 103517`, and `SpellEffects.h:4613, 8904, 14234, 15256, 42258`.
- **Change:** resolve subtype parameters to ids when cards load, as `land_search_subtype_id` already does (`CardDatabase.cpp:2739`), and use `static const` ids for literals. Do lord and enter-watcher filters first.
- **Size / risk:** 2-3 lines per parameter; can land in pieces. Byte-identical. Keep the "all nonbasic types" case, and register ids before the registry freezes.
- **Effort:** M. **Estimated gain:** 0.5-1% on tribal decks.

## perf_hot-11. Mana-oracle tables are keyed on concatenated strings

- **Where:** `src/ai/ManaOracle.cpp:1026` (`Resources`, returns `std::map<std::string, int>`), `:4574-4620` (`FrontKey`), `:4981` (`PayTableCtxHash`).
- **Evidence:** keys are built from `ToString()` and `std::to_string` pieces: 107 `std::to_string` lines in this file. A comment at `ParetoCovers` records map lookups at about 75% of one capped Maze decision. A numeric `ManaCostDigest` exists and `RefinePayment` already uses it.
- **Change:** use numeric digests for `FrontKey` and `PayTableCtxHash`, and a sorted vector of (id, count) for `Resources`.
- **Size / risk:** about 100 lines. Byte-identical if iteration order is preserved, since a `std::map` iterates in key order and that may break ties.
- **Not verified:** how much of this runs in normal play rather than in audit or check modes. Profile before starting.
- **Effort:** M. **Estimated gain:** unknown; potentially large on Maze, small elsewhere.

## perf_hot-12. Names that already carry a hash are hashed again

- **Where:** `src/ai/TurnSolver.cpp:37620-37650, 38803-38811, 40533, 88476, 117177, 136929`; `src/ai/DecisionProviders.cpp:71428, 71444`.
- **Evidence:** these use `std::hash<std::string>` or string sets on card names, while `Card` stores `m_name_hash` and the interned pointer is unique per name. `:88476` builds a set of cast names during plan application, when a breakpoint hand snapshot is wanted.
- **Change:** use the interned pointer for set membership.
- **Size / risk:** about 25 lines. Swapping the hash changes values, so where one is stored, logged or used for ordering, leave it alone.
- **Effort:** S. **Estimated gain:** under 0.5%. Do it when next editing these lines.

---

## Checked and not worth changing

- `LookupCached` is force-inlined and env flags are cached in statics.
- Event-log strings in `FireOwnEtbTriggersBody` are built only when a log sink is attached.
- The key builder's sort buffer is already reused, and `ParetoCovers`' merge walk is already tuned.
- `PlanCopySig`, `PlanDomKey`, `PlanActionKeys` and `BoardSignature` serve traces and censuses only.
- Autonomous plan de-duplication already uses `PlanSignatureFast` (`TurnSolver.cpp:102272`). The ~700-line legacy builder (from 109764) serves human play and is held in step by `test/check_plan_sig_lockstep.py`; that is a maintenance cost, not a speed one.
- About 100 provider hooks return vectors or strings by value. The measured ones are small (`SelectDigSource` 0.95% on one deck, `TutorCandidates` 0.26-0.75%) and an interface-wide change is not justified.

## Coverage

- **Read closely:** `BuildSimKeyBase`'s library digest, `ComputeLordBonus` and its guards, `BuildSources`, `MeasureFace`, `RefinePaymentImpl`, `BuildTokenProto`, the name registry, the three scratch classes, the closure declarations in `ApplyPlanDirectBody`, and the profile sections of the design docs cited above.
- **Skimmed or counted only:** the bodies of `CollectActions`, `AppendSubdecisionAxes`, `EnumeratePlansCoreOnBoard`, `ApplyPlanDirectBody`, `TapForCostSharedBody`, `FSLineWin`, `SolveWithLookahead`, and the end-of-turn crossing.
- **Not reached:** `DecisionProviders.cpp` beyond counts and a few sites, combat resolution, `GameEngine`, the generators, and most of `AppendSubdecisionAxes`' 268 vector declarations.
- **Not verified:** exact `sizeof(Card)` and `ManaCost`, lambda capture sizes, how often each listed site runs, and that each listed `ComputeLordBonus` caller is hot.
- **Line numbers** are for this snapshot and will drift.
- **Files created:** this report, and small helper files in `/tmp` (`ph.sh`, `cnt.py`, `fn.py`, `e`, `cp.txt`), which strictly exceeds the "only your report" limit. They can be deleted.
