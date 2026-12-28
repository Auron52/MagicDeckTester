# src/ai/* except TurnSolver.cpp, DecisionProviders.cpp and the payment files

Read-only. Line numbers are the snapshot's. Paths are under `src/ai/` unless given. Nothing was compiled or run.
READ = seen in the code. COUNTED = whole-word grep over `src` and `test/unit`, comment lines removed.
"No use" means the only match is the definition.

**Main result.** Commit `1d53c873c` (2026-12-23, "One applier") made the live game apply plans through the search's applier and
deleted the executor's own cast loops. The callers went; much of what they called stayed: provider rules, default-ON switches,
counters and a test hook. Items 1-4 are that leftover, and item 1 may have changed Treasure Hunt's depth-0 play.

---

### ai_rest-1. Four provider hooks lost their only caller; one may be a lost Treasure Hunt rule (bug, high)
- **Evidence (COUNTED).** No call in `src` or `test/unit`, only the base declaration, the overrides and comments:

| Hook | Base | Override (DecisionProviders.cpp) | Last caller, at `1d53c873c^` |
|---|---|---|---|
| `HeldDropOpensDrawContinuation` | DecisionProvider.h:2928 | Burn, 19392 | AIEngine.cpp:7765 |
| `PostDrawKeepLandName` (pure virtual) | :2950 | Generic 9611, Treasure Hunt 17118 | :8182 |
| `HoldDeferredDropForLethal` | :3450 | Treasure Hunt 17141 | :8179, :10602 |
| `HoldDeferredDropForFurtherDig` | :3464 | Treasure Hunt 17180 | :8183 |

- **What replaced them (READ).** AIEngine.cpp:6638-6673: the depth-0 runner asks for a second `TakeTurn` pass whenever a drop was
  held, and that pass plays a land. It does not ask the hooks. `PostDrawKeepLandName` is partly covered, because
  `GreedyLandRank` ranks Reliquary Tower first (LandPlay.cpp:558-577). `HoldDeferredDropForFurtherDig` is partly covered if
  `LandDropAfterDrawEngine` answers true again. I found nothing that covers `HoldDeferredDropForLethal` (keep the land that is the
  last point of Land's Edge ammunition).
- **Not known.** No game was replayed. The commit's evidence is at d5, plus a Treasure Hunt A/B under `MTG_NC_SEARCH`. All four
  hooks served the depth-0 runner or the executor's own breakpoint code, so the searched depths should not have lost them.
- **Change.** First replay the cited game (`th-lands-edge-lethal-shortfall.md`: seed 1 gi0, T3 against T4) at d0. If the kill
  slips, restore the lethal hold in the second-pass request. Then delete whichever hooks are not needed, with their switches
  `MTG_NO_LE_HOLD_LETHAL` and `MTG_NO_TH_HOLD_FOR_DIG`. These are deck rules: tell the USER which are dropped.
- **Size** about 170 lines with comments. **Play:** restoring may move Treasure Hunt / Burn d0; deleting is byte-identical.
  **Risk** low. **Effort** S.

### ai_rest-2. Ten switch readers that nothing calls: setting the switch changes nothing (dead-code, high)
An A/B on any of these compares a build with itself. This is the same defect as providers.md item 6, in a new set.

| Reader | Where | Switch | Documented default |
|---|---|---|---|
| `ExecSite8ContInlineOn` | EngineFlags.h:221 | `MTG_EXEC_SITE8_CONT_INLINE` | ON |
| `DrawHeldDropReplayOn` | :1429 | `MTG_DRAW_HELD_DROP_REPLAY` | ON |
| `M2FixpointMode` | :1992 | (`M2FixModeFor` is the live resolver) | |
| `M2FixpointCap` | :2001 | `MTG_M2_FIXPOINT_CAP` | 2 |
| `ExecPutDeferredEnabled` | :2399 | `MTG_EXEC_PUT_DEFERRED` | ON |
| `AcqDigEnabled` | :2572 | `MTG_ACQ_DIG` | ON |
| `ExecCleanBpDeferredOn` | :3293 | `MTG_EXEC_CLEAN_BP_DEFERRED` | ON |
| `ExecFailedCastNoResolve` | AIEngine.cpp:596 | `MTG_EXEC_FAILED_CAST_NO_RESOLVE` | OFF |
| `BpResolveLandEnabled` | AIEngine.cpp:774 | `MTG_BP_RESOLVE_LAND` | ON |
| `ChooserOn` | AIEngine.cpp:2442 | `MTG_SEARCH_BLIND_CHOOSER` | ON |
| `BpNameOf` (helper, no switch) | AIEngine.cpp:3981 | | |

- **Checked.** At `1d53c873c^` the four `Exec*` readers and the drop, dig and land readers all had callers in AIEngine.cpp and none in
  TurnSolver.cpp or `src/core`. `M2FixpointMode` was already unused. `ChooserOn`, `M2FixpointCap` and `BpNameOf` were not traced back.
- **Change.** Delete the functions, their `HeuristicArm.h` slots (enum and name string together) and the comments that
  still describe them as live, for example DecisionProvider.h:2169 and TurnSolver.cpp:137696, which name `M2FixpointMode`.
  Removing a slot makes an old manifest that names it an unknown flag, which is the useful outcome.
- **Before deleting,** confirm the applier has the ON behaviour of each default-ON row. `MTG_EXEC_PUT_DEFERRED` is marked
  "pending the USER" (EngineFlags.h, above :2399): report it as overtaken rather than dropping it silently.
- **Size** about 150-200 lines, mostly comments. **Play:** byte-identical. **Risk** low. **Effort** S.

### ai_rest-3. A test arm and an engine counter for a removed path (tests-tooling, medium)
- **Evidence.** `m_bp_resolves` (AIEngine.h:371) is never incremented: COUNTED, its only other mention is
  `test/unit/mtg_test_seam.h:171` (`BpResolves`), which no test calls. `test_dragonstorm_ritual_order.cpp:98,105` still sets
  `EXEC_FAILED_CAST_NO_RESOLVE`, which nothing reads, so that part of the test cannot fail for the reason it names.
- `m_cast_riders` (AIEngine.h:492) is similar: production never reads or writes it. Only the test seam does (nine places), while
  comments in GameState.h:224, TurnSolver.h:733 and :1225 and TurnSolver.cpp:88635 describe it as the executor's live route.
- **Change.** Delete the counter, the accessor and the arm. Let the seam pass a `CastRiders` value directly, then delete the member.
  Restate test 3 as "an unpaid Apex opens no breakpoint" on the applier.
- **Size** about 40 lines. **Play:** byte-identical. **Risk** low. **Effort** S.

### ai_rest-4. The "is the executor greedy?" report now prints fixed zeros (dead-code, high)
- **Evidence (COUNTED).** `RecordReSolvePins` (AIEngine.cpp:852), `RecordReSolveRealized` (861-922) and `RecordBpCause` (930) have
  no call. Their only helpers are `CarriesPostApplyPin` (827) and `PaymentPairDiffers` (850). `g_bp_searched` is never written.
  The one live call is `execgreedy::Record(m_lookahead_depth, m_in_rollout)` at 6619; it runs only at depth 0, so `g_bp` stays zero.
- **Why it matters.** `MTG_M2_YIELD_STATS` prints `MISMATCH=0`, `UNREALIZED=0` and `breakpoint-fallback=0`, and the comments say
  those "must read zero". They now read zero whatever happens. CLAUDE.md records an earlier month lost to an instrument
  that was not counting.
- **Change.** Delete about 125 lines: the three functions, two helpers, six counters and their printed fields. Keep the per-depth
  count. This also removes a hand-written list of about 45 plan pins (with `militia_pride_pay_choice` listed twice, 838 and 846).
- **Play:** byte-identical. **Risk** low. **Effort** S.

### ai_rest-5. `Dominance.h` is a shelved feature that still costs upkeep on every card batch (dead-code, high; USER's decision)
- **New evidence for TurnSolver_cpp_10-7, which did not size this file.** 1,964 lines, 1,191 of them comment-only (COUNTED).
  Its header (lines 6-23) says "NOT ADOPTED (user decision, 2026-08-15). BOTH FLAGS DEFAULT OFF; this file is DORMANT".
- **Upkeep.** `git log` shows **180 commits** touching it since 2026-08-16, 25 of them since 2026-11-28. `Build` (1019-1962) is a
  942-line hand-written list of state fields, and each new field must be classified there.
- **What is live.** `Build`, `Covers` and `DomSnap` are used in production only by TurnSolver.cpp's switched-off prune and census.
  `ModelFeatureMask` (811) is called by AIEngine.cpp:1547 and 2696, but it fills `m_model_feat_mask`, whose readers are
  `ModelReadsFeature` in this file and one diagnostic (TurnSolver.cpp:138098). Eleven unit-test files refer to the namespace.
- **Worth keeping.** The size asserts (250-321, 776) catch a grown struct. They would serve better beside the live state keys,
  as the field-against-key check search.md item 2 asks for.
- **One tag used for two things.** `0x1A65000000` starts the Well fold (1263, xor with the word) and the Prophets fold (1268).
  Harmless while off; give one a new tag if the file stays.
- **Question for the USER:** delete it (Five Colour's 1.59x exists only at unlimited budget), or keep paying for it? I recommend
  deleting it and moving the asserts.
- **Size** about 1,900 lines here, 300+ in TurnSolver.cpp, plus tests. **Play:** byte-identical at the defaults. **Risk** low.
  **Effort** M.

### ai_rest-6. Two complete "cast a spell" bodies remain (refactor, high)
- **Evidence (READ, COUNTED).** `CastSpellFromHand` (AIEngine.cpp:7607-8943, about 1,330 lines, 22 parameters) survived the
  one-applier change. Production reaches it by four routes: `CastUpkeepTutor` (7459), `CastOwnedSpell` (7535, for priority casts and
  `CastMainSpell`), `CastMiracleFromHand` (7555) and the test-only dig (7034). `CastMainSpell` is also called by the applier
  (TurnSolver.cpp:95224). Every other cast goes through `apply_one`, whose comments still say "executor twin: CastSpellFromHand"
  (TurnSolver.cpp:91255-91257).
- **Why.** A new cast rider must still be written twice, and the second copy runs rarely, so a miss is found late. 28 unit-test
  files (48 mentions) call it directly, so some card tests exercise the rare body and not the one games use.
- **Change, in order.** (a) Point card tests at the applier, one file at a time. (b) Have the three production routes build an
  `Action` and cast through the shared body. (c) Delete the old body. As a first step, replace the 22 positional parameters
  with the `Action` that `CastOwnedSpell` already holds.
- **Size** about 1,300 lines removed at the end. **Play:** may move play in decks with instants, miracle or upkeep tutors.
  **Risk** medium. **Effort** L.

### ai_rest-7. Split `TakeTurn` (2,073 lines) and `BottomCards` (824) (refactor, medium)
- **Evidence.** Sizes by brace matching: AIEngine.cpp:4611-6685 and 2790-3614. `TakeTurn` holds the human-play loop, the fold-land
  decision, the full-depth solve, the committed-line replay, the depth-0 runner and trace printing.
- **Change.** Move out, in this order: (1) the human/viewer segment, including the COMBO OFF apply (around 5520-5580); (2) the
  depth-0 runner with its second-pass rules (6610-6675), as `RunDepthZeroMain`; (3) the pre-combat land block (5968-6050);
  (4) the `MTG_FD_TRACE` text. In `BottomCards`, move the roughly 20 setting reads (2815-3039) into one `BottomEvalConfig`.
- **Size** about 1,500 lines moved. **Play:** byte-identical if only moved. **Risk** medium: the lambdas share many locals. **Effort** M-L.

### ai_rest-8. Old-behaviour switches in AIEngine.cpp whose losing side can go (dead-code, medium)
References searched in `scripts test tools .claude docs CLAUDE.md`. None of these is set by a script or test.

| Switch | Line | Evidence |
|---|---|---|
| `MTG_LEGACY_2ND_MAIN_LAND` | 6038 | Restores a land drop the comment says broke lockstep (gi141); two design docs only |
| `MTG_LEGACY_M2_KILL_UNSTAGED` | 3880 | "attribution only: it re-opens the lockstep hole" |
| `MTG_LEGACY_ROLLOUT_KEEP_CACHE_CARRY` | 2772 | Restores a cross-game leak; "A/B only" |
| `MTG_FD_ALWAYS_RESEARCH` | 6301 | One design doc |
| `MTG_BOTTOM_POST_CLEAR` | 1680 | `=0` restores a cache carry between trial games and the real game |

- **Do not delete:** `MTG_DISCARD_NODE=0` and the searched discard under it (9086-9170). It looks retired, but
  `scripts/analyze_deck.py:1182` runs it for the discard analysis. `MTG_LEGACY_SEARCH` is still used by three test scripts, and
  `MTG_CONFOUND_BOTTOM3` by a unit test. `MTG_EXEC_DROP_REPLAN` (4751, off) has no verdict in its comment; look in
  `greedy-continuation-deletion-route.md` and `auras-put-in-hand-turn-loss.md` first.
- **Size** about 60 lines. **Play:** byte-identical at the defaults. **Risk** low. **Effort** S.

### ai_rest-9. `DecisionProvider.h`: 573 virtual hooks in one class (refactor, medium)
- **Evidence (COUNTED by script; it can miss unusual spellings).** 573 virtual functions. 312 have exactly one override. About 86 have none,
  for example `TreasurifyTarget` (703), `JitteSpendCount` (1539), `CipherHost` (2796), `FaMoveDefaultIndex` (5591).
- **Why.** A hook without an override is a shared default rule written as a virtual. It suggests a per-deck choice where none exists.
  Those defaults are also heuristics that apply to every deck, which is easy to miss.
- **Change.** Do not remove them in bulk. (1) Mark the 86 in one section, "shared default, no deck overrides", or make them plain
  functions in the provider layer. (2) Group the rest by moment (land drop, cast order, targets, combat, cleanup, upkeep) in
  separate base headers. (3) Add a small script that lists hooks with no caller; it would have caught item 1.
- Also delete `enum BounceRule` and `kBounceRuleCount` (5142-5144): COUNTED, no use.
- **Play:** byte-identical. **Risk** low. **Effort** S for the script, M for the grouping.

### ai_rest-10. Most of the shared headers is history (docs, medium)
- **Evidence (COUNTED, comment-only lines).**

| Header | Lines | Comment-only |
|---|---|---|
| DecisionProvider.h | 6,360 | 4,229 (66%) |
| DecisionProviders.h | 7,838 | 4,485 (57%) |
| TurnSolver.h | 5,520 | 3,755 (68%) |
| EngineFlags.h | 3,791 | 2,271 (60%) |
| AIEngine.h | 810 | 468 (58%) |

- About 340 source and test files include TurnSolver.h directly, so a comment edit there rebuilds most of the unit target.
- **Stale after the one-applier change.** Many comments still send the reader to `resolve_draw_breakpoint`, `replay_recorded` and
  `cast_by_name` in AIEngine: for example DecisionProvider.h:2922-2927, AIEngine.h:369, ManaPayment.h:1330,
  ManaPayment.h:1452 ("Both apply worlds call it") and EngineFlags.h:746.
- **Change.** Keep the rule, the reason and a doc link; move seeds, dates and A/B numbers to `docs/design`. Start with the stale
  executor references, which mislead. Do it per header, in a quiet period, as one commit each.
- **Play:** byte-identical. **Risk** none beyond merge conflicts. **Effort** M.

### ai_rest-11. The profile is written by two routes with a copied field list (refactor, medium)
- **Evidence (READ).** `SaveDeckProfile` (MulliganProfileIO.h:805-891) uses `DeckProfileToJson` for small profiles and its own
  streamed writer for profiles with a keep table. The streamed writer repeats the leaf depths, card scores, keep model and the keep table's
  header and per-entry shape by hand; its comments say it "matches" the other route.
- **Failure.** A field added to one route is lost when the other saves the profile, silently, during a generation or merge.
- **Change.** One `ProfileHeadToJson` for everything except the entries, and one function for the keep-table header, used by both.
- **Size** about 40 lines removed. **Play:** none; the written JSON should be compared. **Risk** low. **Effort** S.

### ai_rest-12. Small items (low)
- `MulliganProfile::FallbackTakeAt` (MulliganProfile.h:373): no use; TurnSolver.cpp:156013 describes its own copy as mirroring it. Delete.
- `EvalModelToJsonObj` (MulliganProfileIO.h:1166): called only by `test_placeholder_reads.cpp`. Move it to the test or label it.
- `turncensus::kSitePodBp` (TurnCensus.h): no use. Delete.
- `SearchesWalkerCastActivation` (DecisionProvider.h:2846) calls `EnvOn` on every query, against the project's cached-read pattern;
  its caller is in action collection (TurnSolver.cpp:56018). Cache it in a static.
- `PlanOpensBreakpointForTest` is called by the depth-0 runner (AIEngine.cpp:5869). Rename it: production depends on it.
- `LinePayProbe.h:55 NoteHiddenEvent` also has no caller, but its comment says it is for the control-mode branch. **Keep.**
- Already reported in TurnSolver_cpp_7-2, not repeated: `UseSurplusLandAbilities`, `PerformDig`, `PerformDigFull`, the land-draw
  census, `ExecBindContinuationLine`. One addition: `MTG_DIG_DRAWN_LAND_D0` (7059, "MEASURED WORSE") lives only in that code.
- **Play:** byte-identical. **Effort** S.

---

## Healthy, or left alone
- `KeepHand` (1743-1917): clear order of table, model, static rules. The `keep_model` path looks old, but three committed
  profiles carry one (Anti-Lifegain, Burn, Hinata), and it still answers for hands the table does not cover. Keep.
- `TrySecondMainStrandedKill` scans every plan and takes a verified kill: consistent with the no-greedy rule.
- `HeuristicArm.h`: 1,228 slots; only the three already in providers.md item 6 are never mentioned outside the header. The slots in item 2 have a reader, but the
  reader is dead, so a check on slots alone misses them.
- `Combat.cpp`, `LandPlay.cpp`, `KeepModel.cpp`: few switches (one each in the first two). I saw no dead function in them.

## Coverage
- **Read closely:** the parts of AIEngine.cpp cited above, the provider hooks in item 1, Dominance.h's header and start of `Build`,
  `KeepHand`, `ChooseDiscard`, the profile writer.
- **By script and spot reads:** all function names in the assigned files (callers), environment reads in AIEngine, Combat, LandPlay,
  KeepModel, KeepTable, MulliganProfile(IO), Dominance, SearchBudget and the two main headers; all virtual hooks; all lever slots.
- **Not reached:** the bodies of Combat.cpp, LandPlay.cpp, KeepModel.cpp and KeepTable.h; most of `BottomCards`, `TakeTurn` and
  `CastSpellFromHand`; TranspositionTable.h, SearchBudget.h, PlanContext, the meters and ProviderHeuristicRequired; rules
  correctness; any timing. Payment headers were only searched for unused names.
- The snapshot has no `decks/` folder, so profile facts come from the `shrines-rb` worktree's HEAD.
