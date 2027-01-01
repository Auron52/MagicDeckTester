# Check of perf_hot.md

Short names: TS = `src/ai/TurnSolver.cpp`, MP = `src/ai/ManaPayment.cpp`, MO = `src/ai/ManaOracle.cpp`, SE = `src/core/SpellEffects.h`.
READ = seen in the code or docs, COUNTED = grep. Nothing was built or run. All 12 items were checked.

**Overall.** The code facts mostly hold, but several gains rest on profiles taken before a fix that has since landed, and the
"what to do first" order should change. Every gain I give is an estimate too.

| Id | Verdict | Short reason |
|---|---|---|
| 1 | corrected | The guard is always true, as stated; the Fungus 59% / 26% figure predates the fix it led to |
| 2 | corrected | Sound idea, already proposed in the 2026-09-11 perf doc, whose numbers put it well under 1%; one hazard missed |
| 3 | corrected | 161021 is a real site; about seven listed sites are diagnostic or human-only, and the main line-search loop is already pooled |
| 4 | corrected | Per-face copies run once per class; the class key contains the offer; the 22% figure predates a fix; (c) overlaps the first review |
| 5 | corrected | Sizes hold; `Permanent` contains a `Card`, so it cannot wait for a second step |
| 6 | corrected | Counts and loops hold; per-deck stamps already do this job here |
| 7 | corrected | Six closures, but at least one does not allocate; the gain is probably below the range given |
| 8 | corrected | 9 direct call sites, not 35; the 18.4% was before two fixes; the cache key needs care |
| 9 | corrected | Step 1 gains nothing: the library already compares lengths first. Step 2 is small |
| 10 | corrected | Literal calls no longer allocate; several listed sites are cold |
| 11 | corrected | The 75% cost is already fixed; what remains is audit or once-per-real-main code |
| 12 | corrected | The proposed pointer swap is wrong; `m_name_hash` is an exact replacement at some sites |

**Suggested order instead:** 1, then 3 (site 161021 only), then 4 (b and c, together with first-review item 1). Leave 2, 7, 9 and 11
until a fresh profile shows them.

## perf_hot-1. Corrected (evidence and size)
- Confirmed, READ: `HasQuestAnthem()` is computed over all of `cards.json` (`CardDatabase.cpp`, the loop over `m_cards`), so it is true
  in every run. The comment on it ("False for every deck but Fungus") is wrong. COUNTED: far more than 25 calls pass no prefiltered list.
- The quest walk at 59% and hand walk at 26% are the measurement that led to `controlled_anthem_idx` and the `def_absent` skip (the comment
  above `ComputeLordBonus` says so). Callers with a list no longer pay it: `Combat.cpp:392, 651`, TS:46253, 46329.
- Caution: a cheaper lord scan was tried and "measured: no improvement" (`fungus-list-revision-2026-09.md`, point 3).
- The life pass is not always on: it also needs life at or above start plus the smallest threshold. It is the least useful stamp.
- A close precedent exists: `deck_has_count_anthem` (`GameState.h:460`) gates another pass of this function. Use bitfields beside
  `deck_has_chosen_color_pump : 1` (`GameState.h:1561`) and add the entry to the size ledger in `Dominance.h`.
- The lord stamp must use `IsLordPermanent` (SE, just above the function), not the template alone.
- Still the best first step. Expect up to about 1% on creature decks.

## perf_hot-2. Corrected (not new, smaller, one hazard missed)
- Confirmed, READ: the loop folds every live card of each library for each key.
- `perf-pass-2026-09-11.md` (after line 235) already proposes this: a rolling polynomial kept by `Library`, with a verify mode. It also gives the
  share the report calls unmeasured. On Fluctuator the TWO library passes are ~22M instructions of about 348M spent in keys: ~6%.
  With keys at 3-9% of a run, that is roughly 0.2-0.6%, not 1-3%. (Opponents now have real libraries, so it may be somewhat more.)
- The cache-miss argument is weak: a key is normally built on a board that was just copied, so its library is already in cache.
- **Missed hazard.** The seal is safe because `Seal()` has one controlled caller, where no mutable reference into the library is
  outstanding (the SEAL comment in `Library.h`). A digest filled in lazily at every key has no such guarantee: a reference taken before the key
  and written after it leaves a stale digest. The proposed debug check would catch this; the "clear where the seal clears" rule alone would not.
- Non-const reads (`front()`, `begin()`) also clear the seal, so the hit rate may be low.

## perf_hot-3. Corrected (site list)
- Confirmed: TS:161021 copies once per candidate. The board then goes to `SimulateToEnd(std::move(copy), ...)` (161665). That takes `GameState&&`
  and runs in place, so a pooled board keeps its buffers and the change works.
- **Already done, not mentioned:** `FSLineWin`'s main loop (150818, 151106), `FSLineTail` (147407, 147546, 148083) and part of
  `SolveWithLookahead` (158038-158230) use `LoadPlanState` into a reused buffer.
- **Drop from the list:**
  - diagnostic: 149490 (winless audit), 107287 ("Diagnostic path only"), 108777 (`EquipRouteTraceOn()`);
  - human play only: 111489, 111534, 111750.
- The `SolveUncachedBody` sites and 108606-108816 are checks of a projected win, not per-candidate loops. Convert them only on evidence.
- 159318 and 146894 are trials of one special chain, also not the general loop.
- The gain depends on the deck: the note at `PayScratch` records -4.9% and -5.7% instructions on two EDF games from the payment probe, and
  that the five older `LoadPlanState` sites were "worth nothing on this deck".
- Merging the three scratch classes: `PayScratch` also carries the `MTG_PAY_SCRATCH` / `MTG_NO_STATE_REUSE` switches; the other two do not.
  See `mana.check.md` item 6 (a sixth pool exists).

## perf_hot-4. Corrected (mechanism and evidence)
- Confirmed, READ: `BuildSources` calls `HumanPreTapOfferFor` for each untapped permanent, before the class key. The header comment at `ManaTapOfferFor`
  still says its callers are "viewer-only"; that is out of date and worth fixing.
- **Overstated:** a permanent whose key is already known does `continue` before any face is measured. So the board copies in `MeasureFace` are per
  face per CLASS, not per permanent. In the refine the board is also masked first: only the sources this payment tapped stay untapped.
- **(b) cannot be done as written.** The key is built FROM the offer (`free_faces`, `fed_faces`, the aura-face count). It needs a new, earlier key that
  covers everything the offer reads.
- **(a) is small.** `note` is set only for sacrifice, filter/fed, devotion or scaled sources and lands turned into Islands. Ten Forests build no note.
  `why_not` is also a string, but must stay: MO:1858 and MO:4475 search its text for "may be spent only". `SameOffer` (`LinePayProbe.cpp:1065`)
  compares `note`, so both sides must skip it alike.
- **(c)** overlaps first-review item 1, which names `MeasureFace` and `RefinePaymentImpl` and proposes the `SnapCopy` swap. Do them together.
- **Stale figure:** the 22% for `HumanPreTapOfferFor` is from 2026-12-18. Commit d4df47dea later removed a second spelling of every offer
  (`triple-tail-cost-20261220-claude.md`). Profile again before quoting it.
- The refine's 10-21% on Shrines is the whole refine, so 3-8% from these steps is optimistic without a new profile.

## perf_hot-5. Corrected (staging)
- Confirmed, READ: `Card` is 136 bytes (its own layout note), `Permanent` 368 (assert), `CounterList` 7 x 8 + 4 = 60.
- `Permanent` holds a `Card` by value. Shrinking `Card` changes `sizeof(Permanent)` and its assert at once, so there is no `Card`-only step.
- `Card` has a deliberate 64-byte hot block with the mana cost outside it. Keep that layout.
- `ManaCost` is also used for sums (`LineCastCostTotal`, `g_line_unpaid_cost`) and for X costs. Shrink the copy stored in `Card`, not the
  arithmetic type, or an 8-bit field can overflow silently. That adds a conversion at each read of `m_mana_cost`.
- Rank it last of the medium items. The first review's library work takes much of the same gain.

## perf_hot-6. Corrected (use what exists)
- Confirmed, COUNTED: 149 lines mention a `state.battlefield` loop in the function (the report says 144). All 11 loops listed as unconditional are
  battlefield scans whose first card test is a single parameter.
- `CollectActions` already skips blocks by per-deck stamps: 13 different `deck_has_*` names are read inside it. Extending those is
  simpler than a new mask, needs no per-call OR over three zones, and defaults to true on unstamped boards.
- The mask as described covers your permanents, hand and graveyard. Blocks here also read the top of the library and the opponent's
  graveyard (Pharika, 63318), so such a block cannot be skipped on that mask alone.
- `analysis-Buyback.md` calls this function "spread over many battlefield loops; no single hot line", and `LookupCached` is about 9 instructions.
  The gain may be under 1%.

## perf_hot-7. Corrected (size)
- Confirmed: six `std::function` objects in `ApplyPlanDirectBody`, and no `function_ref` type in `src`.
- Not every assignment allocates. `play_cont_land` captures two references (`cont_land`, `bp_play_and_record_land`): 16 bytes, which fits inline.
  `ds_on_push` (105089) is normally left empty.
- The other closures up to 512 bytes come from the thread's pool allocator, which is cheap. All `operator new` calls together are 2.6-4.3%,
  so 0.5-1% for these is unlikely. Treat it as tidying.
- The function type already takes `const std::string&`; only the lambda's own `tutor_target` parameter is by value.

## perf_hot-8. Corrected (counts and age)
- COUNTED: `BuildTokenProto` has 9 call sites (SE 7, DecisionProviders 2). About 30 lines call the `CreateToken` family.
- The 18.4% is from before prototypes AND `Intern` has since gained a per-thread memo, so a repeat takes no lock (`NameRegistry.cpp`).
- The cache is sound: per-token state is set in `CreateTokenFromProto` on a copy. But the key is two string vectors, two strings and P/T; hashing
  that costs part of what it saves, and X/X tokens make the key set open-ended. Bound it, or key on the source definition and P/T.
- Overlap: decks that make many tokens at once already share one prototype per event.

## perf_hot-9. Corrected (step 1 is refuted)
- **Step 1 gains nothing.** The claim is that a literal comparison "runs a full string comparison". The compiler here is GCC 13, whose
  `operator==(const basic_string&, const CharT*)` tests `size() == length(literal)` first (`/usr/include/c++/13/bits/basic_string.h:3727-3732`).
  The literal's length is a compile-time constant after inlining. A new overload would repeat that. (`mana.check.md` item 7 recommends this
  step first; that advice should be dropped too.)
- What could save something is a `static const InternedName` compared by pointer, which avoids reading the string at all.
- **Step 2:** the Worldfire blocks are already skipped by a provider-name or `t_wf_*` test at the head of each. Other decks never run their
  comparisons or battlefield loops, so the 113 comparisons in 27 loops are not their cost. One early test saves about a dozen short checks per payment:
  clearly under 0.5%. It is still worth doing for readability.
- Some blocks test only a `t_wf_*` flag, not the provider. Confirm those flags are set only by Worldfire before wrapping them.
- The design note (card-name choices in the payer belong in a provider) is right, and is covered in `mana.md` item 2.

## perf_hot-10. Corrected (which sites matter)
- Confirmed: `SubtypeRegistry::Id` builds a `std::string` and hashes it on each call.
- The `CardHasSubtype(..., "literal")` calls are cheap already: it takes a `string_view` for this reason (its comment gives the Fungus history), so nothing
  is allocated and lengths are compared first.
- Cold sites in the list: SE:15256 runs only with the human type chooser installed; SE:4613 only for the Karametra search; SE:14234 once per trigger.
- Sites worth converting: MP:5314, TS:12993, 103517 and SE:42258 (all the same parameter, `mana_per_creature_subtype`), TS:10663
  (`reduces_spell_subtype`), and the lord loops over `subtypes_affected`.
- `HasId` keeps the "all nonbasic types" case, so that risk is handled. The real trap is a `static const` id read before the database is loaded.

## perf_hot-11. Corrected (mostly done already)
- The 75% figure is history. `ParetoCovers` was first rewritten as a merge walk, then replaced by `ParetoCoversFast` over interned integer ids
  (`MTG_ORACLE_PARETO_FAST`, default ON). The comment the report cites describes the state before that.
- The open question can be answered. `FrontKey` is called only in `Realize`, and `PayTableCtxHash` only for the table memo there. `Realize` serves
  the audit (`MTG_MANA_ORACLE`, default OFF), the viewer's line audit, and `PlanPaymentScript`, which `TakeTurn` calls for a real main phase only.
  None of it runs per search node.
- In normal search `Resources` is only the fallback of `CoversBoards` (MO:1168), whose fast path avoids the tables.
- So: low priority, no effect on search speed. Useful only to make the oracle gate faster.

## perf_hot-12. Corrected (wrong replacement)
- TS:88476 is a vector of hashes, not a set, and is read later as hashes (`CantripOrderScope`). A pointer cannot replace it.
- Pointers must not be mixed into these hashes: addresses differ between runs. TS:37620 and 38803 hash plan fields that are plain `std::string`
  (`land_to_play`, `fetch_target`) with no stored hash. TS:136929 is part of the search key, so its value must not change.
- **The easy, exact version was missed.** `Card::m_name_hash` IS `std::hash<std::string>` of the name (`Card::RehashName`). Where a `Card` is in hand,
  use it and get the same value: TS:40533 and `DecisionProviders.cpp:71428, 71444`. About 3 lines, byte-identical.
- The rest of the item can be dropped.

## Not checked
- The line-by-line counts for names and subtypes were re-counted only roughly: my counts of `m_name` and `card_name` literal lines
  (491 and 178, against 518 and 196) differ because I skipped comment lines.
- Lambda capture sizes other than `play_cont_land`, and how often each site runs.
