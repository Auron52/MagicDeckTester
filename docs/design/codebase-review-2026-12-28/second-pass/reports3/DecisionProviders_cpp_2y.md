# DecisionProviders.cpp, 15259-30517: the unread stretches, second half

Read-only review of the snapshot. A bare number is a line in `src/ai/DecisionProviders.cpp`; other files are named.
**READ** = I read the code. **COUNTED** = a script counted it. **INFERRED** = reasoning only. Nothing was built or run.
Decks covered: Dragonstorm (from its discard rule), Breaching Dragonstorm, Storage Lands, Goblins (all but the tutor ranking), Creature Giving,
Five Colour, Vampires, Spirits, Walls, and the start and end of Shades.

## Overall

This stretch is in better shape than the rest of the file: few dead branches, no unused function met, reasons written down.
The best items are one of your rulings that never takes effect (1), and repeated work in three hooks (2, 3, 4). No finding here was profiled.

## Findings

### DecisionProviders_cpp_2y-1. Your Five Colour "ideal slot, else in front" rule is written but never runs
- **Theme** bug. **Value** high. **Effort** S to wire, plus an A/B. **Play** changes Five Colour.
- **Where** 27411-27423 (`FiveColourProvider::CastOrderFallbackRanks`), described as working at 27384-27394; the gate is `src/ai/ManaPayment.cpp:8572`.
- **Evidence (READ)** `ApplyCastOrderRangeLadder` returns at once unless `MTG_ORDER_RANGE` is set (default off) or the provider overrides
  `OrderOpaqueCastsByRank`. `FiveColourProvider` does not override it, and its parent answers false. So the two-rung list {ideal, 9} is never walked
  in play. Only the order display in `src/main.cpp:13575` reads it.
- **Effect** With Lightning Greaves live and fewer than five colours, Bloom Tender or Faeburrow stays in the late slot even when the turn can be paid only
  with it in front. `docs/design/cast-order-drafts-2026-10-14/FiveColour.md`, section 4 item 1, has a probe board: no turn-4 win at depth 8 with
  unlimited budget by default, and a turn-4 win with `MTG_ORDER_RANGE=1`. I did not re-run it.
- **Change** Enter the ladder whenever a cast in the plan has a non-empty fallback list. `docs/design/cast-order-review-2026-10-14.md` calls
  this "G6" and says Mirrorwing is unchanged. Two cautions:
  - Cyclone also has fallback lists, and its comment (51757) relies on the present gate. A shared fix must exclude Cyclone or be measured there too.
  - Do not simply override `OrderOpaqueCastsByRank` for Five Colour: that also re-sorts sets that hold a draw.
- **Already known to the project, still open.** The October review reported it and asked you as **Q99** (line 693 of that file; recommended answer "yes").
  Its status note of 2026-10-17 says unmarked questions are open, and Q99 is not marked answered. It is repeated here because the code is still unwired and
  its comment says it works. Recommendation: answer Q99 "yes", wire it, then run a held-out Five Colour A/B.

### DecisionProviders_cpp_2y-2. The Creature Giving Orchard filter does its most expensive check first, once per tap
- **Theme** inefficiency. **Value** medium. **Effort** S. **Play** byte-identical.
- **Where** 26687-26769 (`CollectedActionAllowed`), 26606-26666 (`CgResponseNativeBoard`).
- **Evidence (READ)** For every pre-cast Orchard tap in the action list (`TurnSolver.cpp:50570`, `63813`) it:
  - rebuilds an expected copy of every permanent and compares it. An opposing token costs up to three string joins, then a fresh `BuildTokenProto`. This
    deck gives the opponent tokens on purpose, so the board is full of them;
  - compares each card in hand, library and graveyard with a 23-name list by string (26703-26708).
  - Only then come the cheap tests: Priest drain is lethal (26735), Warden life (26741), and a sweep or land tutor in hand (26742-26762).
- **Why the order is free to change** Every early exit returns `true` and none has a side effect. `false` needs all tests to pass.
- **Change**
  1. Run the cheap tests first.
  2. The answer does not depend on which Orchard is tapped, so compute it once per action list. That needs a small hook (a per-list prepare step).
  3. Compare card identity (`InternedName` or the definition pointer) instead of strings, and build each of the three token shapes once.
- About 60 lines touched. The name list is also written twice (26608-26612, 26697-26702); keep one list plus the three extra names.
- **Risk** low. **Verify** Creature Giving smoke, byte-identical.

### DecisionProviders_cpp_2y-3. Five Colour's fetch test works out answers nobody reads
- **Theme** inefficiency. **Value** medium. **Effort** S. **Play** byte-identical.
- **Where** 27691-27862 (`FiveColourRule6Steps`), called at 28047-28051.
- **Evidence (READ)** It builds up to 1,023 card subsets. For each it computes two credit variants up front (27790-27796), and each variant allocates a
  vector. `payable` allocates two more per call (27817-27819). It then answers for all six colours. The caller only ORs the answers into `any_unlocks`,
  and the ranking reads that only for colours an available fetch target makes (28099-28103). So this work is wasted:
  - colours that are already true;
  - colours no candidate land makes. Colourless is one, and any colour the fetched land types cannot supply;
  - credits for subsets the "largest first" loops never reach.
- **Change** Pass in a mask of the colours still needed and return at once if it is empty. Compute a subset's credit when first asked. Use fixed arrays of
  ten for `early`, `sel` and `odo` (the hand is already capped at ten at 27721). About 25 lines.
- **Side effect** The `MTG_FETCHRANK` "unlock=" print would show only the needed colours. Compute all six when that diagnostic is on.
- **Related** The known item "do not rank twice" (merged E13) doubles this cost.
- **Not measured** Most hands have few spells, so the usual saving may be small. Large hands are the slow case.

### DecisionProviders_cpp_2y-4. Walls works out the same payment choice again for every source
- **Theme** inefficiency. **Value** medium. **Effort** M. **Play** byte-identical if done as below.
- **Where** 29356-29408 (`WallsProvider::ManaSourceHoldValue`), called per source at `src/ai/ManaPayment.cpp:2975` and `src/ai/TurnSolver.cpp:19722`.
- **Evidence (READ)** Each call finds Assault Formation, builds the list of untapped mana creatures with their attack loss, then tries every subset
  (up to 4,096 for 12 creatures). None of that depends on which source is asked about; only the last lookup does (29403-29406).
  `WallsAttackLoss` (29318) also calls `CanAttackFull` without the shared `HasteSources`, which other loops here pass in ("once, not per q", 26909).
- **Change** Compute `{creature number, loss, in chosen subset}` once per selection pass, and let each source look itself up. Recompute after each tap,
  because the untapped set and the remaining need change. As a first step, pass `HasteSources` in: about 4 lines.
- **Same pattern, smaller** `FiveColourProvider::ShouldAttackWith` (26904-26952) re-adds the whole team's power for each mana creature, and usually builds two mana pools as well.
- **Risk** medium: a stale cache would change payments. Keep it inside one pass.

### DecisionProviders_cpp_2y-5. Deathrite Shaman stays home for a life gain the search never offers
- **Theme** bug. **Value** medium. **Effort** S. **Play** can change Five Colour.
- **Where** 26894-26896 and 26942 in `FiveColourProvider::ShouldAttackWith`.
- **Evidence (READ)** With a creature card in our graveyard, Deathrite does not attack, "because" it can gain 2 life. The search dropped that action on 2026-08-15
  (`MTG_SKIP_INERT_LIFEGAIN`, default on, `TurnSolver.cpp:58620-58647`): life gain does nothing against a passive opponent. So 1 damage a turn is given
  up for nothing whenever no other reason to hold applies. The only release is `MTG_DORK_ATK_PROVIDER_HOLD`, which is off by default (`EngineFlags.h:2487`).
- **Change** Remove the life-gain clause in both places. The land-mana test below it and the drain clause stay.
- **How often (INFERRED)** Rare: a creature must be in our own graveyard. In this deck that mostly means a cleanup discard.
- **Also there** The drain clause (26940) holds Deathrite without checking that {B} can be paid. That is a judgement call, so raise it separately.
- **Verify** One unit test (creature in graveyard, no castable card: attacks), then a held-out Five Colour A/B.

### DecisionProviders_cpp_2y-6. Three levers whose question has been answered, and old Five Colour branches
- **Theme** dead-code. **Value** medium. **Effort** S. **Play** byte-identical at defaults.

| Item | Lines | Why it can go | Also touch |
|---|---|---|---|
| `MTG_FIVECOLOUR_TRIOME_BESIDE` | 27638-27653, 27864-27879, 28167-28175 | You chose the alternative on 2026-11-21 ("Rule6 looks good to me."). Commit 53edc02f6 records "RULE6 chosen over TRIOME_BESIDE" | Slot; `DecisionProviders.h:2777-2784`; `test_boars_fetch_rank.cpp` |
| `MTG_STORAGELANDS_DROP_LAST` | 23285-23290, 23374-23394 | The staged alternative to the hard prune you chose on 2026-11-29. It is read only with your prune switched off | Slot; `DecisionProviders.h:6645-6668`; one test at `test_storage_lands_policy.cpp:153` |
| `MTG_GOBLIN_ECHO_DRAW_LAND` | 23832-23834, 23836, 23855-23862 | Off. Measured 1 slower, 0 faster (`placeholder-card-reads.md:67`). Echo is searched now, so it could only change an order | Slot; no test uses it |
| `DropThresholds()` | 23292-23299 | Returns a default struct since its two variants were deleted | Use the struct's constants |

- This **corrects the earlier report**, which lists `TRIOME_BESIDE` as waiting for you. The code comment (27643), `DecisionProviders.h:2777`, `HeuristicArm.h:1071` and the top of
  `fetch-tapped-typed-land.md` still say "pending" and need the same correction. One caution: the commit says "stays OFF", not "delete", so mention the deletion when it is done.
- **Settled on-switches with no test or script user (COUNTED):** `MTG_5C_ORDER` (26973), `MTG_5C_PHASE` (26981), `MTG_5C_CONDEMN` (27485), `MTG_5C_BUCKET_DISCARD` (27119, 27134),
  `MTG_CG_ORDER` (26414), `MTG_ORCHARD_BEFORE_FETCH` (26459). These are new sites for the open question about off-switches of adopted changes. Fixing them on also removes the old
  phase rules at 27560-27574, a second identical return at 26443, and the guards in six functions. About 45 lines.
- In total roughly 130 lines here, plus slots and tests (my estimate).

### DecisionProviders_cpp_2y-7. `MTG_FETCHKEY` names the wrong deciding rule
- **Theme** bug (diagnostic). **Value** medium. **Effort** S. **Play** none.
- **Where** 28184-28191 against the real order at 28152-28156.
- **Evidence (READ)** The ranking compares `enables_now`, then `untapped`, then `accel_new`, `spell_new`, `breadth`, `soft_new`, `depth`, `colours`. The diagnostic still
  tests `untapped` sixth. When the untapped rule decides and a lower rule also differs, it reports the lower rule. `docs/design/fivecolour-fetch-ranking.md:202` keeps this
  diagnostic permanently, so its numbers will be believed.
- **Change** Derive the name from `rank_of` itself: one array of eight names, first index that differs. That replaces about 25 lines with 8 and cannot drift again.
  Do it together with the known item that makes the two flags cached.
- **Same drift in comments** The header at 26836-26855 gives the pre-August order without `enables_now`, and says a `FetchSearchCap (2)` limits the search. That function no longer exists
  (COUNTED: one stale list in `DecisionProvider.h:45` besides this); the search takes one pick (27872). 28140-28142 and 27928-27930 describe levers that are gone.

### DecisionProviders_cpp_2y-8. Changing one card silently switches off the Creature Giving fold
- **Theme** tests-tooling. **Value** medium. **Effort** S. **Play** none for the shipped list.
- **Where** 26697-26708; also 26608, 26784-26789 and 26554-26571.
- **Evidence (READ)** The Orchard filter works only if every card in hand, library and graveyard is on a hard-coded list. I compared that list with the current
  `Creature Giving.cod`: they match. Any new card turns the filter off for that list, with no message.
- **Why it matters** In a deck-screening run the arm with the new card searches a larger action list at the same budget than the arm without it. That
  is a hidden cost on one side of the comparison (INFERRED; not measured).
- **Change** Keep the strictness, since the proof is card by card. Add a unit test that the shipped list is covered, and have `deck_compare.py --preflight` warn when an arm of this deck
  holds a card outside the list. Finding 2's single list makes both easy.

### DecisionProviders_cpp_2y-9. Two suspend-timing slips in discard rules
- **Theme** bug. **Value** low. **Effort** S. **Play** very rare changes.
- **Storage Lands, 23487:** compares `arrive_turn` with `turn_number + 1 + k`. `arrive_turn` is stamped with `TurnSeq()` (`SpellEffects.h:34794`), which also counts extra turns, and
  this deck plays Emrakul. After an extra turn a suspended Lotus Bloom looks one turn later than it is, so "late" can be misjudged. Use `s.TurnSeq()`, as every other reader I found does.
- **Dragonstorm, 22633-22639:** does not skip `arrive_turn < 0` (exiled for good, never arrives). Such a Bloom would count as ready mana. The other readers skip it.
  Reaching that state needs casting to be barred at the upkeep, so it is a consistency fix.

### DecisionProviders_cpp_2y-10. Repeated blocks in this stretch
- **Theme** refactor. **Value** low. **Effort** S. **Play** byte-identical.

| Block | Lines | Use instead |
|---|---|---|
| Discard-statistics ending | 22838-22845, 23226-23233, 23674-23678 | `CleanupDiscardRankingCounted` (5008). New sites of a known item; check that the plain and the generic ranking agree for these decks |
| "Is this legend already in play or earlier in hand?" | 22663-22674, 23018-23029, 24076-24090, 28864-28883 | One helper. The file has 18 `bool dup = false` loops (COUNTED); not all are this test |
| Vampires predicates written out again | 28342 and 28521 (watcher), 28539 (lord) | `VampIsEnterWatcher` (28632) and `VampIsStaticLord` (28627). Move those two above 28316 |
| "Does this tutor find a land?" | 26101-26103, 26504-26506, 26535-26537 | One helper |
| Bucket on/off check in both halves | 27119 and 27134 | Goes with finding 6 |

- About 50 lines saved. `VampFreeDiscards` and `OffersLandDeferral` have two similar `is_outlet` tests (28368, 28483), but the second also counts Voldaren Estate. Keep both and say why.

### DecisionProviders_cpp_2y-11. Discard orders that fall back to hand order
- **Theme** style (your "no ties" rule of 2026-12-26). **Value** low. **Effort** S once you give the orders. **Play** changes, rarely.
- New sites of a known pattern. These rules predate yours, so each needs a full list from you:
  - **Creature Giving**, 26152-26173: the four shock lands tie, Windswept Heath ties with Misty Rainforest, and equal colour gain ties too.
  - **Five Colour**, 27293-27316 and 27351: extra lands and plain mana creatures are kept in hand order. Every land in this deck competes there.
  - **Dragonstorm**, 22692-22701: Mercadian Bazaar ties with Dwarven Hold.
- The cast-order ties of Creature Giving and Five Colour were examined in the October drafts and judged harmless, so I do not list them as defects.
- Good models: Breaching Dragonstorm (23105-23131) and Vampires (28975-28984) end on the card name.

### DecisionProviders_cpp_2y-12. Comments that are out of date or in the wrong place
- **Theme** docs. **Value** low. **Effort** S. **Play** none.

| Where | It says | Fact |
|---|---|---|
| 26410, `DecisionProviders.h:2707` | `MTG_CG_ORDER` default off pending measurement | On since 2026-08-19 (26416-26420) |
| 26970-26971 | Both Five Colour levers default off | Both on (26978, 26987) |
| 27457 | Condemning "ADOPTION PENDING" | Adopted 2026-08-20 (27474) |
| 23269, `DecisionProviders.h:6646` | Threshold variants `_LOOSE` and `_STRICT` exist | Deleted 2026-12-05 (23295) |
| 29029-29034 | Spirits: "Deliberately no ranking" | Your fetch rule of 2026-11-13 ranks and narrows (29035 on). Say it describes `=0` |
| 27384-27394 | The ladder walks the dork to the front | It never runs (finding 1) |
| 29489-29498 | The second-Assault-Formation proof | Its code is at 31655-31690, 2,160 lines later. Move the block there |

## Healthy, leave alone
- **Breaching Dragonstorm, Vampires, Goblins and Storage Lands discard rules.** Long (up to 490 lines), but one straight pass each: census, sort the hand into groups, keep ladder, shed order.
  I found no unreachable branch. Do not split them before the shared discard builder exists.
- **Goblins `PayEchoToKeep`** reads both forms of a staged card, and its comment names the game that required it.
- **Spirits fetch rule:** one reader feeds both the order and its memo key, so the key cannot forget an input.
- **Shades folds up to 29762:** each has a stated proof and is bypassed in human play. The four plan folds after that are the earlier reviewer's.
- **Not dead, waiting for you:** `MTG_VAMP_FREE_DISCARD_V2`, `_DEAD`, `MTG_VAMP_ALWAYS_LAND`, `_FODDER`, `MTG_VAMPIRES_ORDER`, `MTG_VAMPIRES_BUCKET_DISCARD`, `MTG_SHADES_WIPE_NEVER`.
  `vampires-search-cost-2.md:724` reports 11 faster and 0 slower for V2 with both always-land levers, so that one is worth deciding.

## Coverage
- **How I split the work.** From the earlier coverage section I listed the stretches not read closely: about 11,000 lines. The second half starts near 22,590.
- **Read in full:** 22560-24500, 25932-29762 and 30440-30517, about 5,850 lines (1,462 of them comment lines, COUNTED).
- **Read outside my range, to check claims:** the cast-order ladder in `ManaPayment.cpp`, the Deathrite block and the two filter calls in `TurnSolver.cpp`, `BuildTokenProto`, suspend stamping, the Walls fold at 31655-31690.
- **Not read:** 15259-22559 (my colleague's half), the Goblins tutor ranking 24500-25931 and the Shades folds 29764-30439 (read by the earlier reviewer).
- **Not checked:** speed (nothing profiled), how often findings 1, 5 and 9 occur in real games, and whether each caller of `AttackWith` passes a permanent from the state it also passes.
  `WallsProvider::ShouldAttackWith` relies on that at 29484 (it subtracts pointers); the callers I looked at do.
