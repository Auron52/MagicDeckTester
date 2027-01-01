# Robustness review: undefined behaviour, caches, silent fallbacks, races

Paths are relative to the snapshot. `DP` = `src/ai/DecisionProviders.cpp`, `TS` = `src/ai/TurnSolver.cpp`,
`MP` = `src/ai/ManaPayment.cpp`, `SE` = `src/core/SpellEffects.cpp` (`SE.h` = the header).
Everything is argued from reading and grepping. Nothing was built or run, so no finding has a reproduced failing game.
"Inferred" marks a step I did not trace to the end.

**Overall.** The code is healthier than its size suggests: no NDEBUG-only checks, locked shared containers, and
scripted scans for references into growing vectors found no real case. The problems cluster in two patterns:
a 64-slot mask that some readers do not guard, and errors that end in a fallback or an anonymous crash.

## safety-1. Reservation masks alias on boards with more than 64 permanents (bug, high)

- **Evidence (READ).** `reserved_mask` holds one bit per battlefield index. Nine readers do not guard an index of 64 or more:
  - plain `1ull << i` or `>> i` (undefined behaviour; x86 takes the count mod 64): `SE:5219`, `5265`, `5618`, `5669`, `7272`, and `SE.h:70890`;
  - explicit `& 63`, which aliases by construction: `SE:4863`, `4878`, `5348`.
- Sibling readers are guarded: `SE:3975`, `4052` (its comment names the UB and treats 64+ as unreserved), `SE.h:41349`, `55707`, `70473`, `70623`, `MP:1757`, `2265`, `2297`, `2684`.
- Most mask *builders* return 0 on a board over 64 (`MP:1168`, `10033`, `10480`, `15817`). These still build a nonzero mask on a wide board:
  - `SelfTapSourceHoldBit` (`src/ai/ManaPayment.h:68-79`), used through `dmgev::PayHoldScope` at `TS:97377` and nine `MP` sites (13377 to 15259). Its gate at `TS:97377`, `MTG_RESTRICTED_MANA_RANK`, defaults ON;
  - `MP:4514` (`untouched`, merged at 4561), `MP:16345`, `MP:16852`, and `FbBankedSourceMask` (`src/ai/Combat.cpp:850`).
- `SE:7682` ORs the hold into every backtracker attempt.
- **Failure.** Holding the source at slot 6 also holds slot 70. The hold covers the unrestricted retry too, so a payable cost can read unpayable. `SE.h:70890` is used as an upper bound that proves unpayability, so there the error is in the unsafe direction.
- **Reach.** `docs/design/fungus-list-revision-2026-09.md:352-354` records boards of 364 permanents, and lists this as an unfixed 30-minute item. The new evidence here is the list of live readers and builders.
- **Change.** One helper, `SourceHeld(mask, i)` = `i < 64 && ((mask >> i) & 1)`, at the nine readers, and no raw shifts of this mask elsewhere.
- **Size:** about 12 lines. **Play:** identical at 64 permanents or fewer; may move play on wide boards. **Risk:** low; slots past 63 become unreservable, as in the guarded siblings. **Effort:** S.

## safety-2. The Coin Flip route memo outlives the game, ignores job flags, and stores verdicts from cut games (bug, high)

- **Evidence (READ).** `coinroute::t_memo` (`DP:36394-36429`) is a 32-entry thread_local ring, keyed on `BoardHash` + `BoardsEqual` + `me`.
  - Neither `TurnSolver::ClearPerGameCaches` (`TS:135712-135795`), `RouteMemosObserverSwap` (about `DP:72155`) nor the observer stash (about `TS:173915-174060`) mentions `coinroute` (grep of those bodies).
  - A miss runs `ApplyPlan` / `CollectActionsForRoute`, which add to `workctr::t_priced`. The priced decision ceiling reads that count (`src/ai/DecisionWorkMeter.h:51,135`; on by default). A hit adds nothing.
  - The key omits the per-job flag set (`heurarm`).
  - It stores without checking `gamework::Abandoned()`. The equip and aura routes do check (`DP:62862`, `71878`).
- **Failure.** `BoardsEqual` includes the game seed, so this needs the same seed twice on one worker: depth cells, A/B arms, or mulligan trials. Then:
  1. a decision's priced work depends on what the worker played earlier, so the ceiling can fall in a different place;
  2. two arms differing in a payment or apply flag share one verdict;
  3. a "no" from an abandoned game can be reused.
- The authors fixed the same count leak for Fluctuator (comment at `DP:45808-45835`).
- The memo's soundness comment covers the *answer*, not the work count. `DecisionProviders_cpp_3.md` calls the key sound, which is right for a single game under a single flag set.
- **Limit on impact today.** `DecisionProviders_cpp_3.md` also reports that the land half of this route never fires, which narrows what a stale verdict can change until that is fixed.
- **Change.** Clear the ring per game, stash it in the observer swap, and skip the store when abandoned.
- **Follow-up.** The clear list and the observer stash are two hand-kept lists, and a missed entry already moved play once (2026-12-09, per the comment there). A small registry that each per-game memo joins would stop them diverging. `t_elves_short_memo` and the EDF `BoardKey` memo are reported in the other `DecisionProviders` parts.
- **To check (inferred).** Route memos test `v.cut || Abandoned()`, while the enumeration caches also refuse to store when `decisionwork::PricedExceeded()` (`TS:132815`, `133015`). I did not prove that `v.cut` covers a trial interrupted by the priced ceiling.
- **Size:** about 8 lines; registry about 60. **Play:** may move Coin Flip games that used a stale count or verdict. **Risk:** low. **Effort:** S (registry M).

## safety-3. An exception in one worker kills the whole batch and does not name the game (tests-tooling, high)

- **Evidence (READ).** `grep 'throw std::'`: 81 lines in `src/ai`, 29 in `src/core`, 39 in `src/cards`. Many are invariant checks reachable in play (`TS:133067`, `134641`, `135228`, `135349`; `src/core/GameEngine.cpp:1456`, `1861`; `Library.h:331`).
  - `grep 'catch'` in `src/runner` finds no handler, and `set_terminate` appears nowhere in `src`.
  - The worker bodies call `RunGame` unprotected: `src/runner/BatchRunner.cpp:2701`, `src/runner/GoldFishRunner.cpp:1335`.
- **Failure.** One bad game ends in `std::terminate`: games in flight are lost and stderr shows only the exception text, with no deck, seed or game index. On an overnight run that is an expensive way to learn little. I did not check how much a batch checkpoint recovers.
- **Change.** Catch around `RunGame`, print the message with a repro line in the existing SLOW-GAME format (job and game index are already set at `BatchRunner.cpp:2697`), and end nonzero. Keep the checks fatal to the run's verdict; do not turn them into a lost game. The analyzer pools have the same shape (`AnalyzerEngine.cpp:94,161`; `EquivalenceDiscovery.cpp:136`; `ExhaustiveKeep.cpp:829,3621,5900`; `KeepModelTrainer.cpp:83`).
- **Size:** 15 to 30 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

## safety-4. A present but unreadable profile or sidecar silently changes the deck's configuration (bug, medium)

- **Evidence (READ),** `src/ai/MulliganProfileIO.h`: a parse failure leaves the default `MulliganProfile` (795), empty keep constraints (343), no eval model (1279), or no value model and no `value_play` (1446; the message omits the path). Line 938 is an empty `catch (...) {}`. Unknown colour strings are dropped without a message (256, 663).
- **Failure.** A truncated sidecar makes the deck play at other settings, with one stderr line and exit status 0. In a pooled run that result looks valid. The project already treats the similar cases as fatal: a missing keep table throws (`BatchRunner.cpp:470-477`) and `src/core/OutputHealth.h` exits 5.
- **Change.** For batch and generation runs, make "file exists but does not parse" fatal or exit 5, and always print the path.
- **Size:** about 15 lines. **Play:** byte-identical on healthy files. **Risk:** low. **Effort:** S.

## safety-5. Flags read during static initialisation ignore `heuristic_defaults.env` (bug, medium)

- **Evidence (READ).** `ApplyHeuristicDefaults()` runs inside `main` (`src/main.cpp:13757`, commented "BEFORE anything reads a toggle"; `src/analyzer/main.cpp:990`). A grep for namespace-scope constants initialised from `EnvOn`, `EnvInt` or `getenv` finds 59, which are read before `main`. Examples: `src/ai/AIEngine.cpp:201,580,760,781,788`; `TS:1473,3743,4079,21854,42936,68110,78743,115935`; `DP:57802,57846`; `MP:389,434`; `SE.h:70040`.
- **Failure.** Adding one of these names to the defaults file prints it as applied and does nothing. The three names in the file today are function-local statics, so **nothing is wrong now**. The same 59 cannot serve as per-job arms. Malformed lines in the file are also skipped silently (`HeuristicDefaults.h`, about line 190).
- **Change.** Make the play-affecting ones function-local statics, or have the generated flag registry mark namespace-scope flags so `ApplyHeuristicDefaults` rejects them. Rejecting is the smaller step.
- **Size:** about 20 lines to reject, about 120 to convert. **Play:** byte-identical. **Risk:** a function-local static adds a guard check on hot paths. **Effort:** S / M.

## safety-6. Unknown mana symbols and surplus hybrid pips cost nothing (bug, medium)

- **Evidence (READ).** `src/cards/CardDatabase.cpp:1719-1723` sends any unrecognised symbol to `stoi` with `catch (...) {}`, adding 0. The comment at 1623-1627 says `{S}` was once counted as nothing this way. Phyrexian pips past 2 (1669) and twobrid pips past 3 (1645) lose their metadata; hybrid pips past 6 fall through to their first colour.
- **Failure.** A new card with such a symbol is too cheap, with no message. The current card file uses only handled symbols, so this is a trap for the next card.
- **Change.** A strict mode for `cards.json` loading that throws with the card name and symbol. `ParseManaCostText` shares the parser and must keep ignoring `{T}`, `{Q}` and `{E}`.
- **Size:** about 10 lines. **Play:** byte-identical for current cards. **Risk:** low. **Effort:** S.

## safety-7. Above 64 mana sources the payment backtracker rebuilds buffers its parent is iterating (bug, medium)

- **Evidence (READ).** `SE:4768` sets `top_level = (fail_memo == nullptr)`. The memo is not installed when there are more than 64 candidate sources (`SE:4912`), so every recursive call believes it is top level. Each then rewrites the thread_local `s_src_cands_buf`, `s_pd_cand_buf` (5172), `s_dup_of_buf` (5200) and `s_colcap_src_buf` (5248) while the caller loops over them at 5664. The comment at 4782-4791 says this cannot happen.
- **Failure.** The caller's list can change length or order mid-loop, so sources can be skipped or repeated. The caller copies its element before recursing, so I found **no direct dangling read**. Each level also uses about 15 KB of stack; a comment near 4842 records an overflow on 2026-12-10.
- The hazard is noted as unchanged in `docs/design/analysis-Coin Flip.md`. Source caps exist only for granted tokens and Coin Flip Treasures, the latter by provider-name string (4838).
- **Change.** Decide buffer ownership from `src_cands == nullptr`, separately from whether the memo is installed. A wider memo key is the larger alternative.
- **Size:** about 15 lines. **Play:** may move play above 64 sources only. **Risk:** medium; unmemoised search there is already slow, so measure. **Effort:** M.

## safety-8. The target-set menu is empty at 31 or 32 legal targets (bug, medium)

- **Evidence (READ).** `EnumerateTargetSets` loops `for (int mask = 1; mask < (1 << n) && opts.size() < 256; ++mask)` (`src/main.cpp:4830`). The comment above it knows about "the width of the int mask (31)", but the fix covers only `cap <= 2`. Spells with three or more targets still take the mask walk; callers are at 9887 and 11510.
- **Failure.** On x86, n = 31 makes the bound negative and n = 32 makes it 1, so no option is offered. At n = 33 only the first target is. Below that, the 256 cap means targets past about the eighth never appear once small sets fill it. This affects the viewer and scripted play, not the search. I did not trace what the callers do with an empty menu.
- **Change.** Enumerate by set size (all singles, then pairs, and so on). Recorded games store option indices, so keep today's order for boards where the menu is complete.
- **Size:** about 25 lines. **Play:** search unchanged; viewer menus change on wide boards. **Risk:** reference replay, hence the ordering condition. **Effort:** S.

## safety-9. Broad catches turn engine errors into ordinary answers (bug, medium)

- **Evidence (READ).** `grep 'catch ('` in `src`: 80 lines. The ones that hide something:
  - `src/main.cpp:8952`: an exception in a value sample becomes `max_turns + 1`, a loss, with no message. That feeds training data;
  - `src/main.cpp:7505,7523,7549,7600,7618,7647,11676`: malformed pin tokens are skipped, so scripted play replays a different line;
  - `src/ai/AIEngine.cpp:5861`: `catch (...) { return false; }` in the playback probe;
  - `src/ai/LinePayProbe.cpp:706,785,1681,1686,1729,2711,2724,3051` and `TS:84464`: a logic error or `bad_alloc` reads as unpayable. Some are counted; none is reported by default.
- **Change.** Catch only the expected control-flow types, or log the first occurrence per process with its repro. Reject malformed pins.
- **Size:** about 30 lines. **Play:** byte-identical unless an error is being swallowed today, which is worth knowing. **Risk:** low. **Effort:** S.

## safety-10. Colour lists are returned as references to reused thread_local buffers (refactor, low)

- **Evidence (READ).** `EffectiveProduces` and its helpers (`SE.h:55007-55115`, `56302-56410`, `58809-58822`) return references that are "valid until the next call", by comment only. A scan of range-fors and held references gave two candidates. `SE:8293` is safe by its own guards.
- The other is a real overlap: `DP:11768` holds `prod`, calls `EffectiveProduces` for every other source at 11823, then reads `prod.size()` at 11842. If both sources use the same helper buffer, `prod` now describes the other source. That is harmless for helpers depending only on the state, and wrong for those depending on the card (`GraveyardLegendColors`, `ControlledSubtypeColors`, `EnergySpentColors`).
- The block is gated by `ScarceColorHoldEnabled()` (default ON, `SE.h:59237`) and a mid-turn-cast plan. I did not confirm that a current deck reaches the case.
- `LandSearchMemoSlot` (`LandSearch.h:433-491`) has a similar contract, and `GameEngine.cpp:1186-1212` holds its result across provider calls. I found no actual clobber.
- **Change.** Copy `prod` before the loop now; later, return a 6-bit colour mask or a small value type.
- **Size:** 1 line; the type change is about 150. **Play:** the copy may move play only where the overlap occurs. **Risk:** low. **Effort:** S / M.

## safety-11. Numeric settings accept garbage (style, low)

- **Evidence (READ).** `EnvInt` is `atoi` (`src/core/EnvFlags.h:53-58`), with 272 `EnvInt("...")` occurrences. `on` or a typo reads as 0, which for many knobs means off or unlimited; `30s` reads as 30. Command-line `std::stoi` accepts `200x` (`src/main.cpp:14090-14203`, `src/analyzer/main.cpp:1018-1023`).
- **Change.** Parse the whole string in `EnvInt` and exit with the name and value on failure. `TurnSolver_cpp_3.md` separately asks for hex support; do both together.
- **Size:** about 10 lines. **Play:** byte-identical for valid values. **Risk:** a script passing a sloppy value starts failing, which is the point. **Effort:** S.

## safety-12. Small unbounded shifts and narrow counters (bug, low)

- `EotFaceUpMenuFlips` (`SE.h:37649-37669`) allocates and loops over `1 << k` for `k` face-down candidates with no cap. Memory runs out well before the shift is undefined.
- `SE.h:13396` uses `1 << shift` for stacked doublers, unclamped.
- `state.cast_untap_refunds` is 8-bit and wraps at 256 (`SE.h:25276`); `TS:40591` tests it against 0.
- `gy_cast_source_id` is 16-bit (`TS:56210`, `91882`) while token numbers start near 100000. It is safe only while the source is a deck card.
- **Change.** Bound or clamp each; widen the last field. The face-down menu should be generated lazily rather than capped, since a cap would hide lines.
- **Size:** about 15 lines. **Play:** byte-identical on ordinary boards. **Risk:** low. **Effort:** S.
- Other int-mask shifts in `TS` (71214, 71368, 71437, 75395) belong to the `TurnSolver` parts and are not repeated.

## Healthy areas

- **NDEBUG.** `grep 'assert('` in `src` finds no uses. Checks are deliberate throws or aborts.
- **Shared mutable containers.** Every non-atomic static container I checked is mutex-guarded (for example `TS:874,1871,8896,38516,107112,120814`; `MulliganProfileIO.h:1127`; `KeepTable.h:715`; `SubtypeRegistry.h:133`; `AIEngine.cpp:1335-1374`). I did not confirm the lock on the diagnostic census maps at `TS:159923-159953`.
- **References into growing vectors.** Three scripted scans gave one or two hits, all false positives (`EffectHandler.cpp:2344`, `MP:12104`, `TS:168678`).
- **Pointer-keyed caches.** The four `CardDefinition*` memos (`DP:63084,64380,64877,67184`) are safe because the card database does not move during play. `TS:134511` uses `weak_ptr` against address reuse.
- **Others read and sound:** the pool allocator's static-init gate, index carry, and the name registry memo.

## Coverage

- **Read closely:** cache clearing and the observer stash, reservation-mask builders and readers, the payment backtracker's buffer handling, mana-cost parsing, profile and sidecar loading, worker loops, env and defaults loading.
- **Skimmed:** the route code in `DP`, `LinePayProbe.cpp`, `ManaOracle`, shift expressions in `TS` (from grep output).
- **Not reached:** `ExhaustiveKeep` and journal error handling, `KeepModelTrainer`, `OpponentDeck`, value-model per-thread state, checkpoint recovery, viewer JavaScript, scripts, and most of the 1,480 non-comment `thread_local` lines individually.
- **Scan limits:** the reference scans are textual. They do not follow lambdas or callbacks. The sub-scan for `Permanent*` parameters returned nothing but had no positive control, so treat it as not covered (start with `EffectHandler.cpp:1080`, which passes `&battlefield.back()` to `PerformEtbDig`).
