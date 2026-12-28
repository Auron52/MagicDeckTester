# Check of SpellEffects_h_5.md

Read-only. `H` = src/core/SpellEffects.h in the snapshot. All 20 findings checked; nothing built or run.
Result: 9 confirmed, 11 corrected, 0 refuted outright.

- **1 corrected (defect real, scope smaller, already recorded).** The `false` argument, comment and Lotus patch are as described
  (H:65527-65534, 69665-69680). It is already an owed item: `docs/design/analysis-Selesnya Lifegain.md:300-303`, which names 4 Crop
  Rotation + 1 Azorius Chancery. I matched cards.json against the decklists in the shrines-rb worktree: Creature Giving is the ONLY list
  pairing a `tutor_land_to_battlefield` card with a land carrying `etb_bounce_land` / `etb_sacrifice_lands` / `hideaway_count` /
  `etb_lifegain`, and its menu offers only Orchard while one is in the library (H:69610 block). So the play effect is one deck, seldom.
  The caller list omits Manabond (H:67228), which correctly passes `false` and does a second pass (Genesis Wave, SpellEffects.cpp:1167,
  too). Do NOT make `true` the default: simultaneous puts and the payability base (TurnSolver.cpp:86191) must stay `false`, and
  `PerformFetch` (H:67640) and the Nissa Forest put (H:71436) have no second pass of their own (harmless for the pool's Forests).
  Moving Lotus Field into `true` also puts its sacrifice before landfall instead of after it.
- **2 corrected (clamp real, partly known, likeliest site is another one).** The 5-bit clamp (H:65744) is unreported; the hook reports
  only a 13th+ ordinal. The 32 cap is already disclosed for Burgeoning + Lotus (`blood-sun-pipeline.md:1384`), and
  `analysis-Panglacial Ramp.md:155` lists "crossing pin overflow in 2HG". The Maze menus are narrowed by
  `MazesEndProvider::TapTutorPutCandidates` (DecisionProviders.cpp:83471) and its entry-pin override (:83579), so they are not the likely
  case. The unbounded one is `LandSearch.h:1553`, whose width is the whole land-search pick list. Same silent clamp, missed by the report:
  `ConsumeUpkeepLandPin` (H:4838, 64 ranks) and the Demon digit (`std::min(kDemonPinMask + 1, ...)`, TurnSolver.cpp:122313, 122334).
  The loud-clamp step is right; whether any menu exceeds its width is still unproven.
- **3 confirmed.** H:68311-68319 counts attachments only; `FaRecipientClassKey` (H:68711) adds names. The Demon class list (H:68625) calls
  itself an identity fold on this key.
- **4 confirmed.** Exactly three hits of the logger-only guard, against `RevealVisible()` at every other reveal site; GameLogger.h:1096
  states the rule.
- **5 corrected (largely a repeat).** The token divergence between H:69247 and H:69520 is real, and both sites are new evidence. But first
  review rules 1 and 2 already name `PerformSacrificeCreatureCost` and propose the same `LeaveToGraveyard` helper; add these two sites to
  that item rather than opening another.
- **6 confirmed.** The `BounceKarooLand` stub precedent is at H:64160. `PerformUpkeepExchange` is listed under two target files (it lies
  inside the saga range).
- **7 confirmed.** I compared both bodies: filter, radix set-up, decode, DP and trace match. Real differences to keep: the deferral copies
  `prod`, bails at `bi >= 64`, records per-slot facts, and the floor has an extra island-type early return. The comment at H:70592 says the
  copy was deliberate for hot-path reasons, so the wall comparison is a condition, not an option.
- **8 corrected.** The eight comparisons exist, but "all build std::strings" is wrong: `SacLandTwins`, `same_class` (H:69472) and the
  Shrine fold compare fields, and put-back uses a uint64 key. `SacLandTwins` fails closed for the fields it lists, and
  `UpkeepFoldAttached` is a zero-attachment test, not an identity key. First review search 2 already covers hand-listed state keys and
  cites the `RemovalSelfTargetFoldKey` lines; one mechanism should serve both.
- **9 corrected.** Three `MTG_HOLD_C_FOR_PIPS` statics: yes. "Four orders each rebuild the same five-entry table": no. Only the loop
  (60362) and line (60403) branches do. 60430 re-sorts the line branch's table, the hand branch uses `PayHandColorOrder`, and
  `ConsumeFloatingAny` has one more table, not two. Expect nearer -40 to -60 lines than -100. "After finding 12" should read 13/14.
- **10 corrected.** `PutBackCandidates` has a second production caller: `pbfan::Build`, TurnSolver.cpp:38680, which reads the whole list in
  rank order for n <= 2. So its scored block cannot become test-only, or the fan's table would disagree with `PutBackPickAt`.
  "Any n > 2 (no card has one)" is indeed stale (H:49867 passes 3). Sharing the class builder and scorer is still sound.
- **11 confirmed.** Recounted 46 / 278 event guards and 5 / 74 half guards. `CountControlledWithParam` has two uses. I did not reproduce the
  15 / 37 struct count (a looser pattern gives 23 / 71, so it is not overstated).
- **12 confirmed.** The saga chooser and look-owner scope are exact duplicates; the land-sacrifice difference is the detach.
- **13 confirmed.** No hits in test/, scripts/ or tools/ for any of the seven. TAP_POWER_ORDER: "delete on user sign-off"
  (`antilife-main-phase-split.md:666-676`). Sites missed for FLOW_ORDER: the colour-order branch SpellEffects.cpp:6327-6345 and the
  `g_flow_order_live` test at :5489. LINE_C_HOLD is a per-job slot (HeuristicArm.h:165, 1436) and its comment says "kept as a lever for the
  library-route work", so asking first is right.
- **14 corrected.** `PAY_HAND_SURPLUS_FIRST` is NOT unused: `test/unit/test_hand_demand_pay.cpp:159` drives both arms through
  `heurarm::PAY_HAND_SURPLUS_FIRST`. That makes 21 and 12. The other 21 have no hit under test/, scripts/ or tools/, with or without the
  `MTG_` prefix, and all default ON. HEROISM_MAGNET_TRAIT, PENDING_FILTER_SLOT and UNTAP_LOOP_SURPLUS_GENERIC are per-job slots, so their
  enum and name rows go too; the last is also read at H:56681. `MTG_M2_RELEASE`'s comment says "revisit for 1v1": ask before deleting it.
  `PlanTraitsWanted()` is already constant true at defaults, because ACT_LINE_HOLD is on.
- **15 confirmed.** Word count over src, test and tools, comments stripped: of 392 inline names found in the region, only these two have no
  other use in src.
- **16 confirmed.** GCC 13 `stl_algo.h:5035-5038` builds a `_Temporary_buffer` for any non-empty range, so each call allocates. The line
  order is live in autonomous play (`MTG_AUTO_LINE_GENERIC` defaults ON), but only when the line owes coloured mana.
- **17 corrected.** `SacLandPayVictim` makes ONE lazy copy and re-ranks per land; it does not copy per land. `PaymentManaCovers` answers
  only "can this be paid", so it helps Gateway Plaza (65303), Maze payable (66568) and Treasure (67079). It is no substitute at the
  sacrifice ranking, saga trial, kinship menu or off-main win probe. The every-k put-back loop runs only if the default pick touches a
  planned card, and the rank cache (default ON) absorbs much of the repeat.
- **18 corrected.** The shift is real (`Library::erase`, Library.h:279, forwards to the vector), but `Library` has no range erase, and
  erase also maintains the known-position mask and the casting-top note. Use the O(1) cursor draw (`DrawTop`, Library.h:322) after checking
  that its bookkeeping matches, or add a member. The redundant `std::sort` at H:61651 is confirmed.
- **19 corrected.** All four sites exist. Caution on `source == "Brainstorm"`: Brainsurge also has `put_back_from_hand: 2`
  (cards.json:15999), so replacing the string by that parameter would extend the plan-keep rule to Brainsurge and move play. A dedicated
  flag is byte-identical. Whether Brainsurge should have the rule is a separate question.
- **20 confirmed.** Every listed comment was read. One nuance: LINE_C_HOLD and TAP_POWER_ORDER, further down from H:59135, are still OFF, so
  "every lever below it is now ON" is too strong; the header is stale all the same.
