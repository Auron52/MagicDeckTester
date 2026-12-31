# TurnSolver.cpp 36720-43300: the stretches the first reviewer left at outline level

Read-only review of the snapshot. Nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` unless another file is named.
READ = seen in the code. COUNTED = a grep or an inline script. INFERRED = my reasoning, not run. Each finding ends with play, risk and effort.

**In short.** The fold proofs here are careful and I found no wrong fold. The costs are elsewhere: the breakpoint "site 9" gate repeats whole-board
work on every plan apply, one hash builds a text string for every action of every plan, and the same three or four blocks have been copied many times.
There is one place where a hand-written cost list can hide a line at any budget (finding 4).

## Findings

### TurnSolver_cpp_3y-1. The site-9 gate is evaluated up to three times on the same state in one apply (inefficiency)
- **Evidence (READ).** At the end of `ApplyPlanDirect` there are five separate `if` blocks: 98238, 98247, 98255, 98261 and 98265. Each ends in its own
  `TurnSolver::PostEntryActivationPending(state, pre_plan_keys)`. Between them only counters change, so every call returns the same answer.
- For a base plan in the search (no human, enumeration depth 0, no playout) the second block always calls it. The fourth calls it again when the
  apply hosts a node and site 9 is on. The first calls it as well when a wave-0 consumer is armed.
- Each call walks the whole battlefield through `CollectActivationKeys` (40120, about 600 lines), prices mana, and binary-searches each key. When
  nothing is new, which is the usual case, it cannot stop early.
- **Change.** One lazy local before the first block:
  `int s9 = -1; auto s9_open = [&]{ if (s9 < 0) { s9 = TurnSolver::PostEntryActivationPending(state, pre_plan_keys); } return s9 != 0; };`
  Use it in the five conditions, always as the last test. The calls after 98273 use a different key set (`s9_keys`) and a changed state: leave them.
- **Size** 7 lines. **Play:** identical. **Risk** very low. **Effort** S. The saving is unmeasured; it needs one profile of a node-hosting deck.

### TurnSolver_cpp_3y-2. Every untapped permanent scans the whole board for Phenax and for Kruphix, in every deck (inefficiency)
- **Evidence (READ).** `CollectActivationKeys` runs once per own permanent. 40128-40138 loops over the battlefield looking for
  `grants_tap_mill_toughness`; 40139-40149 loops again looking for `kruphix_banks_mana`. Both do a `LookupCached` per own permanent, and neither has a
  deck gate. With n own permanents that is up to 2n² lookups per call, and the function runs for the pre-plan snapshot and again for the gate.
- **COUNTED.** `grants_tap_mill_toughness` is set by one card (Phenax); `kruphix_banks_mana` by two (Kruphix, Horizon Stone).
- The same function also builds a 37-row table of `{mode, cost pointer}` for every permanent (40244-40291) and tests all rows, although most
  permanents, including every basic land, have none of those costs.
- **Change.** (a) Find the two sources once in each caller (40743, 40785, 40836) and pass two booleans, or add two `deck_has_*` bits beside `deck_has_draw_ping`
  (`src/core/GameState.h`:1525). (b) Compute a "has any site-9 ability" bit per card definition at load, and return early for a card without one. The bit
  must be derived from the same table and tests, or a new ability will be missed silently. Do (a) first; it is safe on its own.
- A new `GameState` bit also needs the size assert in `src/ai/Dominance.h`; passing booleans avoids that.
- **Size** (a) 15 lines, (b) 30. **Play:** identical. **Risk** (a) low, (b) medium. **Effort** S for (a). Unmeasured. It matters most on wide token boards.

### TurnSolver_cpp_3y-3. The plan hash builds a mana-cost string for every action (inefficiency)
- **Evidence (READ).** `PutBounceFold::MaskedHash` (37593) mixes `paycensus::ActSig(action)` for every action (37651). `ActSig` calls `CostSig` (13057), which
  does `std::hash<std::string>{}(c.ToString())`. `ManaCost::ToString` (`src/core/Card.h`:435) appends one text piece per pip.
- The seven flat mana fields are already mixed on the three lines above that one. The string only adds `has_x` and pip text.
- 37597-37607 also walks the same actions and mixes kind, name, `chosen_x` and `sac_source_id`, which `ActSig` mixes again. Only `hand_index` and `tutor_target` are new there.
- **Where it runs (COUNTED).** 11 call sites outside self-tests: the folds of finding 5 and `PbPrototypeHash` (132294), which the plan prototype store uses. The comment
  at 42458 gives lists of 475,000 plans. `ActSig` is also part of the payment memo's subset signature (16760).
- **Change.** In `CostSig`, replace the string with `has_x`, `x_pips`, `twobrid_count`, `phyrexian_count` and the hybrid pairs as integers. In `MaskedHash`,
  drop the four repeated fields from the first loop and add `hand_index` and `tutor_target` to the second.
- **Check first:** the plan folds confirm a hit with `Plan ==`, so there only bucket order can change. At 16760 the hash is part of a memo key with no
  such check, so the new form must separate everything the old one did. The integers above do.
- **Bucket order:** the folds take the first equal entry of `equal_range`. Two equal bases always share a bucket in insertion order, so the pick is the same (INFERRED).
- **Size** about 15 lines. **Play:** identical. **Risk** low. **Effort** S. Unmeasured; Triple Triad and any land-search deck will show it best.

### TurnSolver_cpp_3y-4. A hand-written cost list decides whether an untap refund is worth a re-plan, and it misses abilities (completeness)
- **Evidence (READ).** `UntapFloatSpendCap` (40088) returns the dearest thing floating mana could buy. If it returns 0 there is no key (40503), and once the
  float reaches the cap the key stops changing, so site 9 does not re-open. Its comment says it counts "a mana-costed ability of a permanent we control".
  It lists 12 cost fields (40106-40111).
- **Missing**, all priced elsewhere in the same file: `team_pump_cost`, `blink_cost`, `pod_activation_cost`, `sac_creature_cost`, `aura_swap_cost`, `self_haste_cost`,
  `firebreathing_cost`, `target_pump_cost`, `tap_target_pump_cost`, the three `figure_*` costs, `tap_sac_transform_cost`, `bronze_put_cost`, `sac_tutor_top_cost` and others.
- **A real deck has one.** `docs/design/analysis-Accomplished Alchemist.md`:84-85 lists 4 Crab Umbra, 4 Staff of Domination and 1 Ezuri, Renegade Leader. Ezuri's pump is
  `team_pump_cost {2}{G}{G}{G}` in cards.json.
- **What goes wrong (INFERRED).** Ezuri and an Umbra-enchanted Alchemist are out, the hand is empty and no Staff is out. The cap is 0, so a refund never re-opens
  the main. The ordinary pump key helps only the first time the pump becomes affordable; a second and third pump funded by more untaps do not appear as new.
  The provider's loop need (`ComputeUntapLoopNeed`) covers the known kills with Ezuri, which is why this has not shown up. The key was added so that
  a line the provider did not foresee is still findable (39871-39888), and for these abilities it is not.
- **A second limit, stated in the code (40083):** an {X} spell counts at X = 0, so the float for a bigger Stroke of Genius does not re-open the main either.
- **Reproduce.** A scenario with that board at `--depth 8 --budget-ms 0`, opponent life set so that exactly two pumps kill, provider need disabled or not matching.
- **Change.** One `ForEachManaActivationCost(const CardParams&, fn)` listing every activation cost, used here and in `S9SacManaDemand` (40806-40809), which repeats
  the same 12 fields. That second copy is harmless: the with-mana / without-mana comparison at 40812-40825 catches what the list misses.
- **Size** about 40 lines. **Play:** may move Accomplished Alchemist. More re-opens cost work, so test it as a play change. **Risk** medium. **Effort** M.

### TurnSolver_cpp_3y-5. Five copies of "mask one field, find the base plan" (refactor)
- **Evidence (READ).** The same loop is written at 37684-37717 (`BuildInPlanView`), 37754-37793 (`BuildMasked`), 42520-42552 (`EtbcFold::Build`), 42574-42611
  (`EtbcFold::BuildView`) and 42803-42842 (`SummitTwinFold::Build`). Each builds a multimap of bases by `MaskedHash`, clears one field, copies `bp_self` and `bp_wave0`
  from each candidate base, compares with `==`, restores, and fills `base_of` and `is_base`.
- They differ in four things: which plans are bases, which are variants, how the field is cleared, and whether a base must come earlier in the list (only Summit).
- `EtbcFold::Build` and `BuildView` are the same function for a vector and for a lazy view. `CandSeq` can already wrap a plain vector (used at 134011).
- **Change.** `template <class View, class IsBase, class IsVar, class Mask> void MatchBases(view, is_base, is_var, mask, bool earlier_only, out)`. Then delete `EtbcFold::Build`.
- **Cost to watch.** The vector forms mask in place; the view form copies the plan. Keep in-place masking for a plain vector, or check instruction counts on EldraziDisplacerFlicker.
- **Size** about -110 lines. **Play:** identical. The three folds have verify switches (`..._VERIFY`), which should read 0 mismatches. **Risk** low-medium. **Effort** M.
- `BuildInPlanView`'s first parameter (37668) is unnamed and unused; six callers pass it. Drop it.

### TurnSolver_cpp_3y-6. One line of mana pricing is copied 44 times (refactor)
- **Evidence (COUNTED).** `if (!FloatLeftoverManaEnabled())` appears 44 times in this file. The usual shape is: take `AvailableManaPool(state)`, then add `floating_mana` unless the
  pool already credits it. Nine are in this stretch: 39755, 40054, 40075, 40326, 40397, 40454, 40647, 40832, 40907.
- Forgetting the test counts floating mana twice; forgetting the add loses it. Both errors are silent.
- **Change.** `ManaPool SpendablePool(const GameState&)`, which does both. In `CollectActivationKeys` add `int ActTotal(state, int& cache)`: four blocks (40323, 40394, 40451, 40644) repeat
  the lazy total that `ActAffordable` (40072-40077) already has.
- **Size** about -80 lines over the file. **Play:** identical. **Risk** low; check that each of the 44 really has this shape before replacing it. **Effort** S here, M for the file.

### TurnSolver_cpp_3y-7. Three tables of the same activated abilities, already different (structure)
- **Evidence (COUNTED).** The mode-to-cost table exists at 7972 (`BpAvailablePermAbilityModes`, 32 rows), 40244 (`CollectActivationKeys`, 37 rows) and 59772 (`CollectActions`, 28 rows). Comments at
  7984 and 59794 say the order is the same in all three; it is not (40270 puts `TapTargetPump` before `PayCounterSelf`).
- The missing rows are handled in separate blocks. I found an emission for each of the nine modes absent from the third table, so nothing is lost today.
- `BpAvailablePermAbilityModes` never reports `TapSubtypeSteal`, `TransformSelf`, `SacNamedTutorPut` or `UntapLand` (COUNTED over 7967-8142). Under
  `MTG_BP_NEW_ONLY` (default on) such an activation always reads as "new" at a breakpoint (165470). That is the safe direction, but the filter then keeps continuations it means to drop.
- The rule "append LAST, slots are the table index" (repeated on about 15 rows) exists only because the key uses the row number (40330, 40341).
- **Change.** Key on the mode: `kActModeBase + static_cast<int>(mode)`. The enum stays under 64 (asserted at 7893), so it fits below 200. Keys never leave the
  process, so no stored data depends on them. Then one shared `constexpr` table of `{mode, CardParams member pointer}` for all three users; `SacLandSearch` (conditional) stays a special case.
- **Size** about -70 lines. **Play:** identical, if row order does not matter in the emitter. It does there (action order), so keep that table's order. **Risk** medium. **Effort** M. The key change alone is S.

### TurnSolver_cpp_3y-8. Splitting `CollectActivationKeys` (refactor)
- It is 598 lines (40120-40717), roughly half comment, and is a flat list of independent blocks. That makes it easy to split:
  1. granted abilities (40126-40149, finding 2);
  2. graveyard and hand puts: Pharika / Reaper, Bronze, Lavamancer, Lurrus (40170-40200, 40355-40372, 40639-40653);
  3. planeswalkers (40203-40239);
  4. the mode table (40241-40342);
  5. counter costs: fade, spore, quest, ballista, oil (40344-40402, 40584);
  6. mana growth: life yield, untappers, loop float, refund, scaled dorks (40404-40508, 40591, 40698);
  7. "tap or sacrifice N" (40519, 40671, 40710);
  8. pumps, blink, pod, sacrifice outlets (40538-40627).
- Only `total_cache` is shared. Each group can then be skipped by one test on the card definition, which is the safe way to reach finding 2(b).
- The comments hold good reasoning, but many are deck histories of 8-15 lines. Keep the key's meaning and the "why not per body" rule; move the rest to the deck documents.
- **Play:** identical (keys are sorted or tested one by one). **Risk** low. **Effort** M.

### TurnSolver_cpp_3y-9. The chosen-colour scan reads the whole library and is rebuilt per action (inefficiency)
- **Evidence (READ).** `ChosenFloatColorCandidates` (43079) looks up every card in hand, library, graveyard and battlefield, sorts, and returns a new `vector<string>`. Eight call sites use it
  (50034, 50537, 53331, 57855, 62320, 62384 through the turn-scoped form, 62597, 62729). The last four sit inside the per-source loop, so a board with several Utopia Mycons
  scans the library once or twice for each. The function's own comment (43125) says it runs "hundreds of thousands of times per game" on that deck.
- The two functions (43107-43152 and 43200-43227) share the pip scan, the filter and the sort; they differ only in reading the library.
- **Change.** Compute it once per `CollectActions` call (lazy local, as 50526 already does for Forbidden Orchard). Return letters in a small fixed array. One body with `bool with_library`.
- **Size** about -30 lines. **Play:** identical: the state is const during enumeration. **Risk** low. **Effort** S. This also removes the per-call `MTG_SAC_COLOR_CAP` read already reported.

### TurnSolver_cpp_3y-10. Comments that say the opposite of the code (docs)
| Where | Says | Code |
|---|---|---|
| 40751, 39895 | tokens have `m_number` 0 and "cannot be told apart", so they are excluded | tokens get a unique number (`src/core/SpellEffects.h`:13190), so they are included. 40263 depends on that (a Blood token made mid-plan) |
| 43189 | the turn-scoped colour fan is "a HEURISTIC narrowing at DEFAULT OFF" | default on since 2026-10-01 (43230, 43275) |
| 37855-37865 | describes the dig fold | the struct is 1,400 lines below (39268); the put-back fold's comment follows without a break |
| 39236 | "the post-apply key with every tap ... cleared" | sits above `BuildDedupKey`; the function is `PbPaymentBlindKey` (39260) |
| 43022-43034 | colour candidates | separated from its function by the `sacpoolprobe` namespace, so it reads as that namespace's comment |
| 36845 | "LOOK-TOP pins" | the next block folds `incinerator_targets`; look-top is at 36857 |
| 41640 | "the three monotonic counters" | lists four |
- 43230-43272 is 43 lines on one adoption, including advice about a generation that has finished. Two lines and a pointer to `sac-pool-colour-gate.md` are enough.
- **Size** about 90 comment lines. **Play:** none. **Effort** S. Fix 40751 first: it would lead someone to think token abilities cannot open the site.

### TurnSolver_cpp_3y-11. Switches here whose off side can go (dead code)
None is set by a file in `test/` or `scripts/` (COUNTED, both spellings). They fit batch 5 of the merged plan (settled, default on).
- **Off restores a known unsound result:** `MTG_TRUNC_COMPLETE` (42917, eight readers) and `MTG_GW_PARITY` (42925, three readers). The comments say the off side caches cut results as
  complete, or leaves plans out of the later waves. `MTG_DEV_SEQ_DIRTY_READ` (41412) is the same kind: off can hand a later decision a smaller tree's answer.
- **Off restores a refuted approximation:** `MTG_BP_ABILITY_DELTA` (39840). It keeps a second behaviour alive at 40614 and 40851.
- **Off only re-does work:** `MTG_BP_NODE_EMPTYSKIP` (39295), `MTG_ETBC_FOLD_VIEW` (42461, with the materialising branches at 150171 and 160271).
- **Measured to buy nothing:** `MTG_NO_BP_SEARCH_ROLLOUT` (42165): root-only "recovers NONE of the gain". `g_bp_root_enum` itself must stay; other code reads it. It falls under your open question on `MTG_NO_*` switches.
- **Keep:** `MTG_S9_MANA_ABILITY_SKIP`, `MTG_BP_UNTAP_FLOAT` and `MTG_SAC_POOL_TURN_COLOR` are recent or were your ruling. `MTG_PUTBACK_PRICE` (38591) is off and measured worse,
  but `niv-cantrip-branching.md`:101 and `cantrip-search-optimization.md`:532 still list it for a re-measure, and a unit test drives it. Close that question first; then about 60 lines go.
- **Size** about 80 lines. **Play:** identical at defaults. **Risk** low. **Effort** S each.

### TurnSolver_cpp_3y-12. Small items
1. `BpCandFingerprint` folds the land's source zone twice: `land_exile_number` at 36727 and 36795, `land_from_top` at 36728 and 36796. Delete one pair. It feeds only a default-off memo and diagnostics.
2. Duplicate helper: the "first put-back cast" loop at 38929-38936 is `pbxbase::FannedCast` (39204). Move that helper up and call it.
3. `PutBackFoldMemo` declares `state_for_provider` (39070) in the middle of the struct, 230 lines after its first use, with a comment that says the state is "not needed". Put it with the other members.
4. `PrePlanSnapshotKeys` (86588) returns the shared key vector by value, so sharing still copies it once per apply. Return a reference when shared.
5. The Lavamancer key (40363-40369) copies every graveyard name to a string vector, sorts it and hashes the characters, for each permanent with the ability. Summing a mixed `m_name_hash` per card gives an
   order-free signature with no allocation.
6. In `vampaxis`, `Cell::top` (38274) is raised together with `n` and never printed; two casts are doubled (38314; also 38814 in `LineHash`).
- **Play:** none, apart from possible hash collisions in item 5. **Effort** S each.

## Known patterns, new sites
- **Exit-printer structs of the same shape:** 37896, 38002, 38524, 38763, 39193, 39488, 41492, 42288, 43048 (nine).
- **Own verify or stats readers:** 38730, 38756, 39189, 41443, 42041, 42280, 42466, 42481, 42716. `EtbcFold::StatsOn` (42481) re-reads `MTG_ROLLOUT_STATS`, for which `s_rollout_stats` exists.
- **Hand-kept field lists:** `pbfoldx::CopyScratch` (38778, which `Plan` fields are scratch) and `MaskedHash` (37593). `PbPrototypeHash` (132294) shows the cost: fields missing from the hash produced
  buckets of 26,001 plans and games of over an hour. Add both to the planned field table.
- **`getenv` + `atoi`:** 38599.

## Healthy areas
- **The fold proofs.** I read the put-bounce, put-back (F3, F4), cross-base (F5), dig, ETB-counter, Summit, playout wave-0 and land-order folds against their stated conditions. Each declines only on positive
  evidence recorded in the same pass and has a verify mode. I found no missing condition.
- The land-order fold's "cut" signal (42237-42252) errs towards searching again, which is right.
- `SnowLookFoundPlayable` handles extra land drops: static ones are seeded into the same counter (`src/core/GameEngine.cpp`:551).
- Colour demand counts a hybrid pip as its first colour only (`src/core/Card.h`:257). That loses nothing, because that colour pays the pip.

## Coverage
The first reviewer left about 10,300 lines at outline level; the second half begins near 36700.
- **Read in full, with comments:** 36728-36905, 37390-38045, 38240-39623, 39660-40928, 41345-41725, 41870-42935, 43000-43300.
- **Read outside the range, in part:** 13040-13100, 7840-7900, 8012-8110, 86570-86592, 98205-98275, 113895-113912, 132285-132312, 150135-150175, 165440-165480, and the callers in finding 9.
- **Not read:** the bodies of `ApplyPlanDirect` and the search loops that host these folds, so I cannot confirm that each host leaves the records the comments promise.
- **Limits.** No timing was taken, so every speed claim is about work removed, not wall clock. The snapshot has no `decks/` folder; the Accomplished Alchemist list comes from its design document. Finding 4 was not run.
