# DecisionProviders.cpp, lines 45777-61035 (Fluctuator to the Eldrazi Displacer combo route)

Read-only review of the snapshot. Nothing was built or run. Line numbers are `src/ai/DecisionProviders.cpp` unless another file is named.
READ = read in the code or docs. COUNTED = grep or script. INFERRED = reasoning, not reproduced by a run.

**Overall.** The range is dense but mostly sound. It is 15,259 lines, 4,084 of them comment lines (COUNTED). A script looking for runs of 8 or more
identical code lines, comparing this range with the whole file, reported 9 matches, none longer than 12 lines. So the repetition is in
*shape*, not copied text. The gains are: experiments that already have a recorded verdict, one small set of repeated board scans, the
Eldrazi route's proof scaffolding, and very long functions.

**Outline**

| Lines | Block |
|---|---|
| 45781-46500 | Fluctuator: second-threat test, payable memo, dig choice, discard |
| 46500-46985 | Dragons dig hooks; Pirates dig, cast order, discard |
| 46990-48270 | Bruna: lethal cut, cast order (off), Glittering Wish and Open the Armory rules, discard |
| 48273-48525 | Dragons discard; Giants levers |
| 48569-48985 | Worldfire tutor needs; Enchanted Evening prune (`eeprune`) |
| 48988-50050 | Worldfire: Bolt hold, keep ranking (500 lines), cantrip rules, storage lands |
| 50060-52665 | Unpredictable Cyclone (about 2,600 lines) |
| 52668-52935 | Landfall Elementals fetch and Harbinger rules |
| 52941-54400 | Discards: Giants, Sea Creatures, Snow, Stompy |
| 54405-55240 | Stompy: tutor, extra lethal, cast order |
| 55246-55395 | Five Colour modal split |
| 55398-56125 | Kitty Equipment: order, tutor rank, group cap, discard |
| 56128-57920 | Eldrazi Displacer: loop recognition and iteration sizing |
| 57923-61035 | Eldrazi Displacer: combo route simulator, memo, pre-gate |

---

## DecisionProviders_cpp_4-1. Delete the Cyclone drafted cast order: the USER closed it on 2026-11-17
- **Theme / value:** dead code / high
- **Evidence (READ):** `docs/design/cyclone-cast-order.md:79`: "CLOSED as superseded (USER 2026-11-17, "Sounds good"): the drafted order is not
  adopted (measured worse at d3, clairvoyance), draw turns are search-ordered". The code is all still here, default off, and its header (51604-51607) still says "the USER adopts".
- **What goes**
  - `CycloneCastOrderOn` / `CycloneOrderDrawTurnsOn`, 51604-51617
  - `CycloneCastOrderRankOf` and its comment, 51619-51646
  - the seven-line `CYCLONE_CO_REV` macro block, six measurement handles, 51648-51658
  - the off branches in `CastOrderRank` (51659), `CastOrderTierName` (51671), `CastOrderTotalByName` (51690), `OrderOpaqueCastsByRank` (51696),
    `WantsCastOrderingSearch` (51700), `CastOrderingCandidates` (51702-51746), `CastOrderFallbackRanks` (51758). Each override then only repeats its base, so the overrides
    and their declarations in `DecisionProviders.h` can go too (`DecisionProvider.h:2067, 2101, 4553` return false; confirm no class in between overrides them).
  - eight slots in `src/ai/HeuristicArm.h` (`CYCLONE_CAST_ORDER`, `CYCLONE_ORDER_DRAW_TURNS`, six `CYCLONE_CO_*`) and their names
  - the matching cases in `test/unit/test_cyclone_cast_order.cpp`. That file also tests the cycle order (item 3), so do not delete it whole.
- **Size:** about 165 lines here, plus header and tests. No script or tool names the slots (COUNTED: grep of `scripts test tools` finds only that unit test).
- **Play:** byte-identical. **Risk:** low. The ruling is recorded under judgement call B but its text covers the whole order; ledger items Q63 and Q64, which still call adoption open, date from 2026-10-29 and should be marked closed. The note keeps one idea ("if the cast order is ever revisited, B should be hand-conditional"); it is already in the design doc. **Effort:** S.

## DecisionProviders_cpp_4-2. Eldrazi route: eight VERIFY modes that nothing runs, and ten "old path" switches
- **Theme / value:** dead code / high
- **Evidence (COUNTED):** the route has ten exact, default-on accelerations, each with a `=0` path that restores the slower code: `LAZY_LOG` (58049), `NARROW_UNDO` (58339),
  `CAST_UNDO` (58353), `PERIODIC` (59690), `REPEAT_PREDICT` (60154), `AURA_TWIN` (60179), `RUN_ORIGIN` (60309), `APPLY_REUSE` (60706), `APPLY_TAKE` (60732), `PREGATE` (60797).
  Eight have a `_VERIFY` mode with its own counters and an exit-time printer struct: 58355, 59693, 60157, 60182, 60312, 60709, 60735, 60800.
  `grep -rl` for these names over `test scripts docs src` returns only `DecisionProviders.cpp`. 64 lines between 58330 and 61035 mention verify.
- **Why it matters:** the comments describe each as byte-identical and proven. The proof modes are now neither run by a test nor documented, but they weigh on the code they check:
  `LogWanted()` (58052) must know about two of them, `Ctx` carries `periodic_pred` for one (58084), and `Loop` (59973) wraps `LoopBody` partly for the same reason.
- **Change, pick one**
  1. Preferred: a small unit test that plays a few saved Eldrazi boards with all eight verify modes on and expects zero mismatches. Replace the eight printer structs
     with one `VerifyCounter{name, checked, bad}` helper. Then delete the ten `=0` paths, because the verify modes compute the slow answer themselves.
  2. Or delete the verify modes and the `=0` paths together.
- **Size:** (1) roughly 100 lines net; (2) roughly 250-300. These are estimates; I did not read every branch.
- **Play:** byte-identical. **Risk:** low to medium. For `NARROW_UNDO`, `CAST_UNDO` and `RUN_ORIGIN`, keep the full-copy path if the verify mode uses it. **Effort:** M.

## DecisionProviders_cpp_4-3. Other settled experiments to delete, with their recorded verdicts
- **Theme / value:** dead code / high
- All are default off, so removing the off branch is byte-identical. Remove the `HeuristicArm.h` slot and name with each. The env-only ones have no slot.

| Lever | Where | Recorded verdict | Note |
|---|---|---|---|
| `MTG_WORLDFIRE_BOLT_RACE` | 49005-49016, calls at 49020, 49026 | "measured net worse -> OFF" (`worldfire-analysis-checkpoint.md:123`); an agent proposal | env only |
| `MTG_WORLDFIRE_BAZAAR_T1` | 49266-49274 | same net as the shipped rule (`analysis-Worldfire.md:392`) | keep the USER-confirmed constant 2 |
| `MTG_WORLDFIRE_PREORDAIN_AGGR_DIG_BLUE` | 49826 | same net as shipped (`analysis-Worldfire.md:391`) | |
| `MTG_KE_GROUP_CAP` | 55472-55502, 55575-55579 | "NOT a tail fix": +0.0000 at two seeds, one game 9.9x worse (`analysis-Kitty Equipment.md:1231`) | also a width cap, which the USER has ruled out |
| `MTG_LFE_HARBINGER_CHAIN` | 52904-52905 and its uses | "no better, more work" (`lfe-narrowing-rules.md:45`) | |
| `MTG_LFE_HARB_FURY_SOULSTOKE` | 52914, 52932 | "measured 0 / -1" (`lfe-narrowing-rules.md:46`) | |
| `MTG_CYCLONE_PUTBACK_USABLE` | 50763-50771, 51197-51210, 51468 | +0.015 / +0.045, "ships DEFAULT OFF (the agent's call on an agent-proposed fix)" (ledger Q44) | **`CycUsableBeforeRedraw` must stay**: `CycJunkPick` calls it at 52009. Test cases at `test_cyclone_cantrip_order.cpp:486-540` go |
| `MTG_CYCLONE_PB_PLAIN_RANK` | 50798-50804, 51953, 51972 | "measurement handle" (ledger line 1821) | removes a branch around the core-set code; one use in `test_cyclone_cantrip_plans.cpp:197` |
| `MTG_NO_ELDRAZI_GOFF` | 57802 | kill switch, slower when set (`analysis-Eldrazi Displacer Flicker.md:262`) | |

- `MTG_EDF_LIB_ROUTE` (56654, 56668) is also measured negative twice (5.72 -> 5.92 and 5.24 -> 5.38, `edf-shortfall-classification.md:179`). The Combo Off button uses the same code through
  `for_combo_off`, so only the autonomous flag can go, not the route. `TurnSolver.cpp:143231` mentions the related flag in a comment.
- **Size:** about 120-150 lines here. **Play:** byte-identical. **Risk:** low; an old saved manifest naming a removed slot will throw, which is the wanted behaviour. **Effort:** S each.

**Do not delete without asking.** Off, but the USER's to settle. One question covering all of them would unlock more deletions:

| Lever | Lines | State found |
|---|---|---|
| `MTG_BRUNA_ORDER` | 47008-47055 | Neutral; agent recommended keeping generic; `cast-order-review-2026-10-14.md:492` says no USER ruling is recorded |
| `MTG_EE_GROVE_PRELOCK` | 48838-48880 | USER: "We can leave it off for now" (`enchanted-evening-parked.md:216`): keep |
| `MTG_STOMPY_NO_TARGET_RANK` | 54877 | Built as the USER asked, moved no measured game, "the USER's to adopt or drop" |
| `MTG_EDF_TUTOR_LIBRARY_FIRST` | 57959-57965 | Reverses a USER-approved order |
| `MTG_CYCLONE_CYCLE_ORDER` modes 1, 2 | 50116-50184, 50210-50227, 50257-50275 | Mode 1 accepted in words, measured as adding nothing; mode 2 never measured. About 110 lines |
| `MTG_CYCLONE_KEEP_AMEND`, `_KEEP_MYRIAD` | 50805-50815, 50940-50976, 51006-51104 | Ledger QP3 "Adopt? The USER's call". About 110 lines inside `CycloneGoOff` |
| `MTG_CYCLONE_LTP_SONG`, `_LTP_ULAMOG`, `_CANTRIP_SITUATIONAL`, `_PUTBACK_RULE`, `_PUTBACK_SINGLE`, `_PONDER_KEEPSHUFFLE`, `_REMAND_INERT`, `_PONDER_FIRST_T2(_HAND)`, `_BUCKET_KEEPNEED`, `_DISCARD_*` | 50335-50372, 50435, 50728, 51523-51537, 52274-52291 | USER ideas or proposals; I found no later ruling in the documents I searched |
| `MTG_KE_TUTOR_RANK` | 55513 onward | Lost games; the doc's next step is to fix the ranking, not drop it |

`MTG_WISH_FULL_WIDTH` and `MTG_ARMORY_FULL_WIDTH` (47117, 47125) are deliberate control arms with unit tests. Keep them.

## DecisionProviders_cpp_4-4. The route memo's board key leaves out inputs that the route's own exact signature has
- **Theme / value:** possible bug / medium
- **Evidence (READ):** `BoardKey` (60537-60606) keys the trial verdict cached in `EdfComboRouteTrial` (61240). The memo is a map from a 64-bit hash to an int, with no comparison of
  the full state on a hit. The same file has `RouteSig` (58192), an exhaustive signature, used with an exact compare by the apply cache (60768). `BoardKey` omits, among others:
  - `floating_mana.wild_c` (and `wild_phantom`), and `floating_creature_mana`; `RouteSig` has all pools at 58238 and `PeriodicNominator` has the first two at 59711-59712
  - `entered_this_turn` (`RouteSig` 58285), which decides whether a creature may tap
  - permanent counters (58303-58313)
  - library cards below the top 8, although the route can tutor from the library
- The float is also packed as `white + 31*blue + 961*black` (60603), so 31 white and 1 blue give the same number. This deck banks tens of mana.
- The comments at 60572-60581 record that this happened once already, with `equipped_to`.
- **Effect:** a board could get another board's yes/no verdict. INFERRED: I have no example, and many of these fields rarely differ alone within one turn.
- **Change:** first measure. In the diagnostic mode, store `RouteSig` beside the verdict and count hits whose signatures differ. If any appear, add the missing fields and mix the colours one by one.
  Keying on `RouteSig` outright is safest but costs more per lookup.
- **Size:** about 15 lines. **Play:** may move Eldrazi play, and only by correcting it. **Risk:** more misses, so more trials; check units. **Effort:** S to measure, S to fix.
- Same family, smaller: `FluctKeepPayable` (45848-45850) keys on seven mana fields but not `wild_c` or `floating_creature_mana`. Nothing I read shows Fluctuator producing either.

## DecisionProviders_cpp_4-5. Cyclone: one board question written seven ways
- **Theme / value:** refactor / medium
- **Evidence (READ):** "do I control an Unpredictable Cyclone?" is answered by `CycloneReplacerOut` (50065), `CycloneCyclingLive` (50415, the same function under another name), and by hand in
  `CycloneGoOff` (50908), `CycloneCyclerRuleApply` (51228-51234), `CycAvailableKnown` (51792-51797), `ScryKeepOnTop` (51901-51907) and `CycloneBucketRankOf` (52364). The parameter
  `cycle_draw_exile_shared_type_freecast` appears on 27 lines between 50060 and 52700 (COUNTED).
- **They disagree on one detail:** the two helpers do not skip `def_absent` permanents; the five inline scans do.
- **More of the same**
  - The spare-{U} test: `CycloneCuratorSpare` (50091-50114) says it is shared "so the two cannot drift", yet `CycleSeedAdmitOut` repeats it at 51854-51869 with the plan's spend subtracted.
    Give the helper `plan_mana` and `plan_blue` arguments defaulting to 0.
  - "Known on top" is scanned at 51244-51249 and again at 51804-51810.
  - `is_free` / `is_mana` lambdas (51223-51226) repeat `CycIsFreeCycler` / `CycIsCreatureCycler` (50828-50830).
  - `is_fetch` / `is_myriad` lambdas (51980-51981) repeat `CycIsFetch` / `CycIsMyriad` (52301-52303). `CycIsMyriad` also requires `land_search_count > 0`; check that this is always true first.
  - `CycIsDig` (52300) only renames `CycIsSelection`, and `CycIsLtp` (52299) only wraps a test.
  - `CycNeedOfNew` is declared again at 50882, 25 lines after its definition.
  - The need tiers are written twice, for a hand card (51123-51130) and a new card (50857-50874).
  - `CycloneCycleOrderKey` ends a branch with `if (replacer) { return 4; } return 4;` (50158-50159).
- **Change:** move the predicates to the top of the Cyclone section, add `ControlsReplacer`, `ReplacerKnownOnTop` and the widened spare test, and use them everywhere.
- **Size:** removes about 70 lines, touches about 120. **Play:** byte-identical provided the `def_absent` handling is chosen deliberately (skipping it is what the majority does). **Risk:** low. **Effort:** S-M.

## DecisionProviders_cpp_4-6. Nine discard functions, about 2,600 lines, share a frame but no code
- **Theme / value:** refactor / medium
- **Evidence (COUNTED, function sizes):** Sea 53397 (435 lines), Kitty 55706 (392), Giants 52941 (363), Stompy 54055 (323), Pirates 46667 (315), Fluctuator 46178 (314), Bruna 47982 (251),
  Dragons 48273 (164), Snow 53871 (136). Those I opened start with the same steps (flag, fallback to generic, empty-hand fallback, `def_of`, `mv_of`, `is_land`) and
  end with the same shed-list builder: `listed` + `shed` + `put`, usually with `put_unkept` (lambda names COUNTED in Pirates, Bruna, Dragons, Giants, Snow), then `CleanupDiscardRankingWithOrder`.
  Pirates and Bruna also carry identical `colour_bit` lambdas (46687, 47994) and identical `popcount` lambdas (46835, 48111).
- **Change:** a small `HandView` (cached definition per card, mana value, is-land, staged) and a `ShedList` (`Put`, `PutUnkept`, `Finish`), plus one file-level `ColourBit` and `PopCount`.
  Convert one deck as a pilot. **Keep each deck's bucket logic separate**: these are USER-approved policies and must not be merged into one parameterised rule.
- **Side benefit:** the definition lookup happens once per card rather than in every lambda call. I have no profile of this, so I claim no speed gain.
- **Size:** about 15-25 lines saved per deck; the gain is mostly readability. **Play:** byte-identical. **Risk:** low if the order of `put` calls is untouched. **Effort:** M.

## DecisionProviders_cpp_4-7. Functions too long to follow, with seams
- **Theme / value:** refactor / medium
- **Evidence (COUNTED)** and suggested splits:

| Function | Lines | Split |
|---|---|---|
| `WorldfireKeepRank::Of` (49275) | 500 | By stage; I outlined this one but did not read its body, so pick the seams when editing |
| `BrunaWishCandidates` (47448) | 325 | Same caveat |
| `PregateRefuses` (60941) | 295 | Same caveat |
| `FlickerGoOffCount` (57512) | 287 | One helper per finishing route: the Gorge (57526-57578), the two sinks without {T} (57580 onward), the hand and draw-land routes |
| `ScanHandSinks` (56463) | 281 | Extract the draw-price scan (item 8), then the library route after 56647 |
| `CycloneGoOff` (50898) | 271 | Board and hand census; mana projection (`avail_at`); keep needs; the `aux` export (51151-51166) |
| `CycloneBucketRankOf` (52346) | 228 | Already sectioned by comments: classify, dig (52434), payload (52476), lands (52501), known top (52557) |

- `CycloneGoOff` also exports 16 values through the integer array `aux[]` with an enum (50852). A small struct would let the compiler check names, but the array is part of the shared `CantripReadiness`, so treat that as optional.
- **Play:** byte-identical. **Risk:** low per extraction. **Effort:** S-M each. Do items 1 and 3 first: they shorten several of these.

## DecisionProviders_cpp_4-8. The cheapest-draw scan is copied inside the Eldrazi sizing code
- **Theme / value:** refactor / medium
- **Evidence (COUNTED and READ):** 56511-56523 and 57380-57392 are the same 12 code lines: the cheapest repeatable draw, with an Investigate priced as its activation plus 2 for the Clue. The comment on each
  says it is "priced exactly as" another place, so drift is a recognised danger.
- **Change:** `static int CheapestRepeatableDrawMv(const GameState&, int controller)`, returning 0 for none. The first comment points to a third pricing in the library route; check whether it fits too.
- **Size:** about -15 lines. **Play:** byte-identical. **Risk:** very low. **Effort:** S.
- Same kind, smaller: `GrovePrelockException` (48844) and `SecondOpalExtension` (48864) share an 8-line board scan and read the same flag separately. One helper returning "Evening out / Opalescence out / Opalescence in hand" serves both.
- Same kind: `CycloneProvider::PutBackRanking` (52652-52665) matches 10 lines of another provider's at 90878. A shared "complete this ranking with the unlisted cards" helper would cover both.

## DecisionProviders_cpp_4-9. Print-only route diagnostics duplicate the state hashes
- **Theme / value:** dead code / medium
- **Evidence (READ):** `MTG_EDF_ROUTE_DIAG` (57977) appears in no other file (COUNTED). It keeps `BoardKeyDrop` (60610-60638, a second copy of `BoardKey` with one group dropped), `KdMemo` and
  `KeyDiagRecord` (60640 onward), `DiagLoopHash` (59771-59795, a wider copy of `PeriodicNominator`), `LoopTimed` (59991), `Ctx::exit_why`, about nine counter arrays and a report printer (60655).
- **The copy has already drifted:** `BoardKeyDrop` lacks the lever bits, `opponent_decked`, `bonus_land_drops_this_turn` and the foreign land-Aura block that `BoardKey` has. Its "which field causes misses" answer is therefore no longer about the real key.
- **Change:** delete the diagnostic, or drive it from `BoardKey(s, me, drop_group)`. If item 4 is measured first, reuse this slot for that and remove the rest.
- **Size:** about 150 lines (estimate). **Play:** byte-identical. **Risk:** none to play. **Effort:** S.

## DecisionProviders_cpp_4-10. Four iteration-cap settings read by hand, with an outdated comment
- **Theme / value:** style / low
- **Evidence (READ):** `MTG_EDF_MAX_ITER` (57091), `MTG_COMBO_OFF_ITER_HARD` (57180), `MTG_COMBO_OFF_ITER_FLOOR` (57189) and `MTG_COMBO_OFF_MAX_ITER` (57201) use `getenv` + `atoi`, while the rest of the range uses `EnvInt`.
  The comment at 57098 says `MTG_COMBO_OFF_MAX_ITER` has "default 400; `=0` or `=60` restores the shared ceiling". The code treats 0 or unset as "no constant cap" (57202) and then uses 2000 (57215-57216). A later paragraph of the same block (57153) corrects this, so a reader who stops at the top is misled.
- **Change:** use `EnvInt` (keeping the `k > 0` guard), and replace the opening sentence with what 0 does today.
- **Size:** about -12 lines. **Play:** byte-identical: `EnvInt` treats an empty value as unset, as these do. **Effort:** S.

## DecisionProviders_cpp_4-11. Comments that no longer match the shipped state
- **Theme / value:** docs / low
- 50722-50724: the section is titled "CANTRIP PROPOSALS ... DEFAULT OFF". True of the three levers under it, but the plan-level cuts a few lines later (50777-50797) are on. Say which are which.
- `docs/design/analysis-Unpredictable Cyclone.md` QP2, QP4 and QP5 still say `PB_PLANS`, `PONDER_PLANS` and `SEED_PLANS` are off; the code has all three on (50785, 50790, 50795).
- 52316-52317: `MTG_CYCLONE_BUCKET_DISCARD` is on, "PENDING the USER's adoption -- drop this commit to keep it OFF". `bruna-state-2026-10-06.md:152` says the same of `MTG_BRUNA_BUCKET_DISCARD` ("shipped ON but only PROPOSED").
  Discard buckets are USER-owned. I did not find a later ruling, but did not search exhaustively. **Worth asking the USER about both.**
- 55503-55512: `MTG_KE_TUTOR_ALL` is described at length but has been removed. The record belongs in the Kitty design doc.
- The nine discard functions and the Stompy, Bruna and route code carry 20-60 line histories above or below the code. Where a design doc holds the same history, keep the rule and one link. 27% of the range is comment lines (COUNTED).

## DecisionProviders_cpp_4-12. Small string and allocation costs
- **Theme / value:** inefficiency / low
- `CountPiratesRevealFodder` (46541, 46547, 46555) copies two strings per call and builds a string per matching card to compare names, inside a cast-order rank. Compare the interned `m_name` values directly and keep a pointer to the subtype.
- `SearchedCycleSources` (50199) and `CycleSeedAdmissionSets` (51885) build a string per card to remove duplicates; compare `m_name` first and convert only what is returned.
- `CycloneCyclerRuleApply` looks definitions up by name inside a sort comparator (51255-51262). Compute the key once per name.
- `EnchantedEvening`, Worldfire and Cyclone helpers rescan the battlefield for each question. 99 `for (const Permanent& x : s.battlefield)` loops are in this range (COUNTED). Item 5 removes the worst cluster.
- **Play:** byte-identical. **Risk:** low. **Effort:** S. No measurement ties these to a visible cost, so fix them when the code is open for another reason.

---

## Healthy areas
- No large copied blocks: 9 matches of 8 or more lines, the longest 12.
- Card names in logic are rare. A grep for name-to-literal comparisons found one (52929), in the Landfall Harbinger tutor rule, which also names Fury and Incandescent Soulstoke (52932-52934). Elsewhere the rules I read use card parameters.
- Flags follow the `EnvOn` convention with the default stated beside the read.
- I spot-checked 35 helpers for callers and found none unused.
- The route's exact signature and its periodic-state proof are careful work. Items 2, 4 and 9 concern what surrounds them.

## Suggested order
1. Items 1 and 3 (deletions with a recorded verdict).
2. One question to the USER covering the "do not delete" table and the two discard rules in item 11.
3. Item 4's measurement, then items 9 and 2.
4. Items 5 and 8, then splits (7) and the discard frame (6) as those decks are next edited.

## Coverage
- **Outlined:** every column-0 function in the range, with sizes for the 22 largest and a caller spot-check on 35 helpers. Caller counts were not taken for every function.
- **Read closely:** Cyclone 50060-50460, 50722-51285, 51556-52060 and 52272-52665, with long comments shortened; route helpers 57957-58115, 58734-58800, 59595-59800, 60529-60650 and 60704-60812.
- **Read in part:** Fluctuator 45777-45900; Pirates 46500-46560; Bruna 46990-47160; Enchanted Evening 48838-48882; Sea discard to 53552; Snow discard to 53935; iteration sizing 57085-57250 and 57512-57631.
- **Not read beyond the outline and flag list:** the bodies of the Worldfire keep ranking and cantrip rules, the Bruna wish rule and discard, the Giants, Stompy, Kitty and Dragons discards, the Stompy tutor and order,
  the Five Colour split, `ScanHandSinks`, `RouteSig` in full, `DeployPiecesBody`, `LoopBody`, `Run` and `PregateRefuses`. Findings there may remain.
- Line totals marked "about" are estimates from the ranges given.
