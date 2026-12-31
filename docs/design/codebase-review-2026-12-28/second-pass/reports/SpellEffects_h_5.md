# SpellEffects.h, lines 59077-73845 (payment orders, land entry, look/put-back, sagas, shrines, upkeep and crossing triggers, sacrifice costs, payment bounds, ripple)

Read-only review of the snapshot. Nothing was built or run. All paths are relative to the snapshot root; `H` = `src/core/SpellEffects.h`.
"Byte-identical" and "may move play" below are judgements from reading, not measurements.

**Shape of the region.** 14,769 lines, 516 definitions/declarations (script count, comments stripped). 3,945 lines (27%) are comment-only.
Largest bodies: `SpendFloatingTowardCost` H:60045 (433 lines), `ResolvePutBackFromHand` H:63278 (242), the `tapstats` namespace H:69762 (233),
`PerformUpkeepShrines` H:66060 (182), `PutBackPickAt` H:62927 (181), `AddSourceToPool` H:59601 (172), `PerformUpkeepHornReveal` H:63602 (156),
`PaymentDamageFloor` H:70437 (154), `PaymentDeferralDP` H:70603 (154), `PutBackCandidates` H:62697 (142).
About 30 of the large bodies have one or two callers, so there is no inlining reason for them to be in a header.

**Healthy, leave alone.** The single-resolver design shared by executor and rollout; the folds that state their premise next to the code
(idle-trigger fold, shock-pay dominance H:60600, off-main win dominance); the Shrine pin codec, which aborts instead of guessing; the
`MazeOffMain*` group; the payment bounds H:70160-70430, whose over-count contract is clear.

---

## A. Behaviour defects

### SpellEffects_h_5-1. A Crop-Rotated bounce land enters without its bounce (disclosed in a comment, still live)
- **Where:** comment H:65527-65534; the call `EnterLand(state, *def, lc.m_number, false, true, ...)` in `PerformLandTutorToBattlefield`, H:69665-69666; the special-case patch H:69669-69680.
- **Read:** the comment says passing `resolve_full_etb=true` "would FIX a genuine bug (`Creature Giving` runs Crop Rotation AND Azorius Chancery, so a Crop-Rotated Karoo currently enters without bouncing -- a free Karoo)". The argument is still `false`. Since then a 10-line patch re-runs only Lotus Field's trigger after the put, because that trigger was missed for the same reason. `ResolveLandEnterEtbExtras` (H:65490) handles the bounce, Lotus Field, hideaway and lifegain, so hideaway and land lifegain are also skipped on this route.
- **Change:** pass `true`, delete the Lotus patch. Then audit the other callers passing `false` (H:67640 `PerformFetch`, H:71436, `src/core/LandSearch.h:998`, `src/core/SpellEffects.cpp:1167`, `src/ai/TurnSolver.cpp:86191`) for their own second pass, and make `true` the default if all have one.
- **Lines:** about -10. **Play:** moves play for decks with a land tutor and such a land. Rules correction, so accept through the normal play-change flow. **Risk:** low-medium (the order of the trigger relative to the shuffle needs a rules check). **Effort:** S-M.
- Not checked: the decklists (`decks/` is not in the snapshot).

### SpellEffects_h_5-2. The crossing-land pin silently drops options; the Shrine pin beside it aborts for the same condition
- **Where:** `TakeCrossingLandRank` H:65741-65759: `width = std::min(width, kCrossingLandPinMask + 1)` (5 bits, so 32), with no report. An ordinal past `kCrossingLandMaxOrdinals` only calls an optional hook. The Shrine comment H:65765-65771 says its own pin "is never clamped ... because a silent front-pick there would be a greedy decision inside the window", and it has a mixed-radix wide form.
- **Users (`grep "TakeCrossingLandRank("`):** H:66692, 66730, 66852, 67180, 67211 and `src/core/LandSearch.h:1548, 1551, 1553`.
- **Same pattern, same region:** Herald's Horn pin (H:63540, 40 ordinals) falls back to the default when out of bits; the Demon pin (H:68602-68610) holds 2 ordinals and 16 ranks; the fading/move menu packs its own mixed radix on the Horn pin. That is about five hand-made int64 encodings.
- **Why it matters:** an option past rank 31 cannot be found at any budget, which breaks the completeness rule.
- **Change:** first make the clamp loud (abort or counter), which shows whether it ever fires. Then move all five onto one mixed-radix codec, taken from `PackShrinePin`.
- **Lines:** touches about 150, removes about 60. **Play:** none where nothing was truncated. **Risk:** low for the loud clamp, medium for the codec (pins are in state keys and recordings). **Effort:** S, then M.
- Not proven: that a menu wider than 32 occurs. Burgeoning's menu is distinct land names in hand times entry pins, so normally small; the Maze menus list library targets and are the likelier case.

### SpellEffects_h_5-3. `SacReadinessBaseKey` folds creatures by the NUMBER of attachments, not which ones
- **Where:** H:68300-68319 (`key += "|a" + std::to_string(attached)`). Used for sacrifice-victim classes and as the base of the Demon trigger classes.
- **Read:** the fold is presented as an identity fold. Two otherwise equal creatures, one with a good Aura and one with a bad Aura or an opponent's, share a key, so only one is offered as a victim. The later `FaRecipientClassKey` (H:68711) reuses this key and has to add attachment names; `RemovalSelfTargetFoldKey` (H:72548) lists attachments by name, counters, tapped state and controller. Damage and end-of-turn exile/sacrifice riders are also missing here.
- **Change:** add the attachment content (at least name, kind, controller) and the end-of-turn riders. Better, do it as part of finding 8.
- **Lines:** about 10. **Play:** may move play, only by adding options, only on boards where equal bodies carry different attachments. **Risk:** low. **Effort:** S.

### SpellEffects_h_5-4. Surveil results do not reach the play viewer's history (three copies of a stale guard)
- **Where:** `SurveilTop` H:64184; also H:42695 and `src/core/SpellEffects.cpp:3496` (outside the region). These are the only three hits of `grep "capture *= *(g_reveal_logger"`.
- **Read:** each guards on `g_reveal_logger != nullptr`. `src/core/GameLogger.h:1096-1100` says every reveal site must use `RevealVisible()`, since `--claude-play` attaches no GameLogger and a logger-only guard "silently dropped every reveal in the very mode a human is watching". Scry (H:62179) and reorder (H:62281) use it.
- **Change:** `const bool capture = RevealVisible();` at the three sites. **Lines:** 3. **Play:** byte-identical. **Risk:** very low. **Effort:** S.

### SpellEffects_h_5-5. Two "destroy a creature" tails have diverged on tokens
- **Where:** `PerformEndStepMorbidDestroy` H:69232-69257 and `PerformUpkeepDestroyLeastPower` H:69504-69530. Third variant: `PerformSacrificeCreatureCost` H:68565-68584.
- **Read:** the first two are the same block of about 25 lines (capture last-known info, event, unearth replacement, graveyard, erase, detach, `OnCreatureDies`, `FireOppCreatureDies`). The second guards the graveyard push with `if (!was_token)`; the first and third do not, so there a token's card goes to a graveyard. The general token-in-graveyard problem is in the first review; the new evidence is these copies, which show how it spreads.
- **Change:** one `DestroyPermanentAt(state, idx, cause)` plus `SacrificeCreatureAt`, both on one "leave to graveyard" body with the token test. `grep "OnCreatureDies("` shows 26 calls in H alone, each with a hand-written last-known-info capture, so the helper has many further customers.
- **Lines:** about -40 here, several hundred header-wide. **Play:** the pure extraction is byte-identical if each site's token behaviour is kept; correcting the token push may move play. Do it as two commits. **Risk:** medium (iteration indices). **Effort:** S here, L header-wide.

---

## B. Duplication and structure

### SpellEffects_h_5-6. Move the cold resolvers and diagnostics out of the header
- **Evidence:** callers were counted by script. The precedent exists: `BounceKarooLand` (H:64160) and `ResolveExpressiveIteration` are already stubs reading "body in SpellEffects.cpp".
- **Suggested files:**
  - `UpkeepTriggers.cpp`: `PerformUpkeepHornReveal` 63602, `PerformUpkeepExchange` 64712, `PerformUpkeepMoveSelfCounters` 68940, `PerformUpkeepDestroyLeastPower` 69444, the Demon group 68587-69260.
  - `ShrineEffects.cpp`: `PerformUpkeepShrines` 66060, `ResolveShrineLoot` 66273, `PerformFirstMainShrines` 66374. Do this after the current Shrines work lands.
  - `CrossingEffects.cpp`: `MazeOffMain*` 66494-66740, `ResolveBurgeoningTriggers` 66791, `TryOffMainAltWinActivation` 66938, `PerformEndStepManabond` 67135, `LibrarySearchCasts` 67479.
  - `SagaEffects.cpp`: 64216-64990. `PutBack.cpp`: 62600-63530.
  - `Ripple.cpp`: `RippleRevealDecision` 73535 to `ResolveSuspendRipple`.
  - `PaymentBounds.cpp`: the two DPs of finding 7.
  - `TapStats.cpp`: 69762-69994, and `bouncestats` 63959-64016.
- **Lines:** about 5,000 leave the header, none deleted. **Play:** byte-identical, but check wall time for anything called from the payment path; keep the small hot predicates inline. **Risk:** low, mostly declaration order. **Effort:** M-L, one file per commit.

### SpellEffects_h_5-7. `PaymentDeferralDP` is a second copy of `PaymentDamageFloor`
- **Where:** H:70437-70590 and H:70603-70756, 154 lines each.
- **Read:** the source filter (the long `pp.mana_rock || IsPaySacSource ... return` list), the mixed-radix setup with its 4096 cap, digit decode, the DP loop and the back-trace are the same code with `int` replaced by `long long`. The comment says the copy was made so that the hot floor stays untouched and the board model matches "source for source". Nothing enforces that: a new mana-source parameter must be added to both lists by hand.
- **Change:** share (a) `IsSimplePaymentSource(...)` returning skip / not-simple / ok, and (b) `template <class Cost> RunDemandDP(...)`. A template instantiated for `int` leaves the hot path's arithmetic as it is.
- **Lines:** about -85. **Play:** byte-identical. **Risk:** low-medium; hot path, so compare wall time. **Effort:** M.

### SpellEffects_h_5-8. At least eight hand-written "are these two permanents the same" keys
- **Where:** `SacLandTwins` 67673, `SacReadinessBaseKey` 68300, `FaRecipientClassKey` 68711, `UpkeepFoldAttached` 69099, the `same_class` test in `PerformUpkeepDestroyLeastPower` (from 69444), the Shrine target fold (about 65920, compares whole permanents with the number zeroed), the put-back class key (H:62697-63236), `RemovalSelfTargetFoldKey` 72548.
- **Read:** each lists a different subset of `Permanent` fields. `RemovalSelfTargetFoldKey` is the complete one, and shows the cost: over 30 flags packed by hand, and every new field must be remembered there. Finding 3 is what happens when one is forgotten. All build `std::string`s inside enumeration.
- **Change:** one `PermanentIdentity` hash next to `struct Permanent`, with a mask of deliberately ignored aspects (number, tapped, sickness), so a use says what it ignores instead of what it remembers. Add a unit test that changes each field in turn and expects the key to change.
- **Lines:** about -120. **Play:** byte-identical where the old key was complete; may add options where not. **Risk:** medium. **Effort:** M.

### SpellEffects_h_5-9. Split `SpendFloatingTowardCost` (433 lines)
- **Where:** H:60045-60477. Statics for `MTG_HOLD_C_FOR_PIPS` are declared three times (60177, 60274, 60321) for the same hold-colourless expression. Four generic-spend orders each rebuild the same five-entry {colour, surplus} table (60362-60374, 60403-60416, 60430-60440, from 60447); `ConsumeFloatingAny` (59937-59986) has two more.
- **Change:** extract `MatchRestrictedWild` (60092-60168) and `DeferHeldGenerics` (60169-60215); make one `GenericSpendOrder(policy)` returning the ordered colours; compute the hold-colourless answer once.
- **Lines:** about -100. **Play:** byte-identical if tie order is kept. **Risk:** medium, every payment goes through it. **Effort:** M. Do it after finding 12, which removes several branches first.

### SpellEffects_h_5-10. The put-back code writes its class ranking three times
- **Where:** H:62697-63236. Class building and provider ranking at 62703-62728, 62868-62895 with 62943-62965, and 63172-63190; per-card default at 62768-62790 and 63192-63214; scoring and admission at 62811-62838 and 63001-63045.
- **Read:** production reaches the reference `PutBackCandidates` only from `ResolvePutBackFromHand` when n > 2 (H:63308-63327); the other use is as a test oracle. The comment "Any n > 2 (no card has one)" (H:62856) contradicts that branch.
- **Change:** share `BuildPutBackClasses` and `ScorePutBack`. If n > 2 with at most two eligible cards is sent to `PutBackPickAt`, the reference's scored block becomes test-only and can move to test code; verify that with the existing rank-for-rank test in `test_brainstorm.cpp`.
- **Lines:** about -90. **Play:** byte-identical. **Risk:** low, good tests. **Effort:** M.

### SpellEffects_h_5-11. Four small helpers would remove most of the boilerplate
Counts are for the region / the whole header.
- **Scoped set-and-restore:** 15 / 37 single-field RAII structs (296 lines in the header), e.g. H:59168, 61229, 61439, 61465, 61490, 61502, 61583, 62027, 62608, 63790, 63896, 64055, 65116, 65127, 67429. No generic one exists in `src`. A `ScopedSet<T>` replaces them, about -200 lines.
- **Human pick:** 9 / 14 copies of "find the default's option index", then chooser, then bounds check. One `AskIndex(chooser, legal, default)`.
- **Event guard:** `g_play_event_sink && !g_tap_speculating` appears 46 / 278 times, plus 5 / 74 with only the first half, which should be checked for events emitted while speculating. A general form already exists under a Shrine name, `ShrineEventOn()` (H:65914). Rename and use it.
- **Look reveal:** the block that fills numbers, names, kept and bottomed is repeated at 62179, 62281, 62453, 62492 and 64184. One `EmitLookReveal`, which would also have prevented finding 4.
- Also: 56 header functions (703 lines) are "scan my permanents, test one parameter"; `CountControlledWithParam` (H:66456) is the generic version, with two uses.
- **Play:** byte-identical. **Risk:** low. **Effort:** M in total, S each.

### SpellEffects_h_5-12. Smaller exact duplicates
- `ChooseSagaChapterTargetIndex` (H:64306-64330) repeats `ChooseSagaChapterTargetFrom` (64288-64304) after building its list; call it instead. About -14, byte-identical, S.
- `PerformSacrificeLandCost`'s tail (H:67770-67785) open-codes `SacrificeLandAt` (67793-67812) without detaching attachments. `SweepOrphanedAuras` (H:38503) later catches an Aura whose host number is gone, so this is a duplicate and a timing gap rather than a proven misplay. Call the helper; about -13; near byte-identical; S.
- `LibraryOwnerScope`, local to `ReorderTopOrShuffle` (H:62233), repeats `ScopedLookOwner` (61229). S.
- The `TopDispositionView` fill appears twice inside `ScoredReorderCandidates` (about 61752 and 61830). S.

---

## C. Dead code and settled levers

### SpellEffects_h_5-13. Default-off levers: five that look finished, one that is the user's
`grep -r` over the whole snapshot finds these names only in `src/` and `docs/design/`; none in `test/`, `scripts/` or `tools/`.

| Lever | Where | Evidence | Verdict |
|---|---|---|---|
| `MTG_TAP_POWER_ORDER` | H:59362-59380, `SpellEffects.cpp:5077-5095` | `docs/design/antilife-main-phase-split.md` (about 645-675) records it rejected, "delete on user sign-off" | ask, then delete, about 38 lines |
| `MTG_FLOW_ORDER`, `MTG_FLOW_SCARCITY` | H:70049-70080, `SpellEffects.cpp:3797, 4400-4550 (parts), 5010-5030` | own comment: refused on held-out seeds, +0.0412 and +0.0140 turns; refuted again in `snow-payment-solver-cost.md`; the comment keeps it as "cheap to re-test" | ask, then delete, about 90 lines |
| `MTG_TAP_COLOR_PROBE` | H:70025-70028, `SpellEffects.cpp:5249` | a probe for a gate that has since been adopted ON | delete, about 10 lines |
| `MTG_TAP_MEMO_BF_GATE` | H:70030-70041, `SpellEffects.cpp:4913, 5297, 6063` | restores an old memo limit; stated byte-identical both ways | delete, about 20 lines |
| `MTG_LINE_C_HOLD` | H:59241-59270, `ManaPayment.cpp:15802-15830, 16715`, `TurnSolver.cpp:81683` | measured worse; `ACT_LINE_HOLD` generalises it | confirm, then delete, about 80 lines. Keep `PlanTraits::act_c_pips`: `DecisionProviders.cpp:11513` also reads it |
| `MTG_SAC_SPARE_ATTACKERS` | H:68209-68240 | measured near zero, but `cast-order-rankings.md:1142` calls it correct by the USER's ruling | **not an agent's delete**; ask the user to adopt or drop |

**Play:** byte-identical, since all are off by default. **Risk:** low. **Effort:** S each.

### SpellEffects_h_5-14. Default-on levers whose off side nobody uses
33 adopted levers were checked by name. These 22 appear in no file under `test/`, `scripts/` or `tools/`, so the off arm has no standing user:
`M2_RELEASE` 59146, `PUMP_TARGET_HOLD` 59159, `ONESHOT_RESERVE` 59190, `HEROISM_MAGNET_TRAIT`, `SCARCE_COLOR_HOLD` 59239, `TAP_ATTACKER_RUNG` 59358, `NO_FILTER_C_FIRST` 59097, `NO_ATTACKER_RESERVE` 59109, `NO_DORK_RESERVE` 59130, `NO_TAP_SPARE_CREATURES` 59406, `PENDING_FILTER_SLOT` 59525, `HOLD_C_FOR_PIPS` (three statics), `UNTAP_LOOP_SURPLUS_GENERIC` 60358, `LINE_SURPLUS_GENERIC` 60389, `LINE_DEMAND_FALLBACK_ABUNDANT` 60430, `PAY_HAND_SURPLUS_FIRST` 60443, `PLAN_PUTBACK_KEEP` 62533, `OVERLORD_VICTIM_FOLD` 69063, `NO_MAXMANA_GATE` 69999, `TAP_COLOR_GATE` 70011, `NO_FLOW_PRUNE` 70047, `CANTRIP_RANK_CACHE` 61343.
- Eleven more are named in tests, so the test must go with them: `SCALER_PLAN_BIAS`, `ACT_LINE_HOLD`, `NO_DEPLETION_TAP_ORDER`, `PAY_LINE_GENERIC_ORDER`, `PAY_LINE_TAP_COLOR`, `LINE_SURPLUS_KEEP_DEMAND`, `MAZE_OFFMAIN_RESPOND`, `MAZE_OFFMAIN_BANK`, `BURGEONING_IDLE_FOLD`, `MAZE_HEAP_STRICT` (its comment says user sign-off is pending, so leave it), `TAP_BUNDLE_EXACT`.
- **Change:** fix the winners on and delete the readers. `PlanTraitsWanted()` (H:59325) then becomes constant true, provided `MTG_M2_PAYLOAD_RESERVE` is also settled, and its callers simplify. This is the general "retire settled levers" advice of the first review; the new part is this checked list.
- **Lines:** about -250 with comments. **Play:** byte-identical at defaults. **Risk:** low; check the evidence document of each first. **Effort:** M as one batch.

### SpellEffects_h_5-15. Functions with no production caller
- `DefaultSagaChapterTarget` (H:64261-64265): no call anywhere, only comments (H:64229, 64270, `src/ai/TurnSolver.h:2360`). Delete, reword the comments.
- `ResolveNextTurnUpkeepDraws` (H:62393-62400): six calls, all in `test/unit/test_cantrips.cpp` (327, 329, 381, 385, 500, 2423). The comment says it is for tests. Move it to test support, or have the tests use the queued route that games use.
- **Lines:** -13. **Play:** byte-identical. **Effort:** S. By the script count these are the only two in the region.

---

## D. Inefficiency

### SpellEffects_h_5-16. `std::stable_sort` on five-element arrays in the payment path
- **Where:** H:59934, 59960, 60370, 60412, 60433. `ConsumeFloatingAny` (59960) runs per generic unit paid.
- **Read:** libstdc++'s `stable_sort` asks for a temporary heap buffer even for tiny ranges (general library knowledge, not measured here).
- **Change:** a small insertion-sort helper for `T[5]`: same stable order, no allocation. **Lines:** about 15. **Play:** byte-identical. **Risk:** very low. **Effort:** S. Measure before claiming a gain.

### SpellEffects_h_5-17. Whole-`GameState` copies and per-permanent strings where a cheap test would do first
- State copies used as probes: the ranking of a sacrifice land's payment (`SacLandPayVictim`, H:68134-68190) copies the state and re-ranks for each untapped land; others are at H:64429 (saga trial), 65303 (Gateway Plaza), 66568 (Maze payable), 67013 (off-main win), 67079 (Treasure), 63660 (kinship tutor). Ask `PaymentManaCovers` (H:70956) first: it is a proof of "cannot pay" and costs a short battlefield walk.
- `FaGreatestPowerReaderReachable` (H:68734-68792) scans hand, graveyard and the whole library for every menu built; the library's names could be summarised once per deck.
- `ResolvePutBackFromHand` (H:63285-63304) calls `PutBackPickAt(k)` for every k, and each call rebuilds classes, ranking and scores.
- `TopDispositionCandidates` (H:61883) resolves the provider three times and builds name vectors per candidate.
- **Play:** byte-identical. **Risk:** low. **Effort:** S-M each. No profile was taken, so rank these by one first.

### SpellEffects_h_5-18. Small waste
- `for (...look...) library.erase(library.begin())` at H:62213, 62331, 62504, 64202 shifts the library `look` times. Use one range erase.
- `std::sort(sub...)` at H:61651 sorts a list built in ascending order. Delete.
- **Play:** byte-identical. **Effort:** S.

---

## E. Conventions and comments

### SpellEffects_h_5-19. Card names decide behaviour in engine code
- `ResolveDonate`, H:64805-64807: ranks targets by `m_name == "Abyssal Persecutor"` and `"Illusions of Grandeur"` for the human's default. Belongs in a provider hook.
- `ResolvePutBackFromHand`, H:63287: `source == "Brainstorm"` turns on a behaviour from a display string. Pass a flag or a parameter.
- `PerformUpkeepExchange`, H:64712-64780: hard-codes "Puca's Mischief" throughout, including a database lookup at 64731, although `sources` holds the real permanent and is then discarded with `(void)src` (H:64724). A second card with this parameter would show the wrong name. Use the source's own card.
- `CardHasSubtype(card, "Shrine")` by string at H:65841 and 65981; `GateSubtypeId()` (H:60558) shows the interned form.
- **Play:** byte-identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_5-20. Comments that are wrong or attached to the wrong function
- H:59135 "All DEFAULT OFF (=1 enables) while the bundle is measured": every lever below it is now default ON.
- H:66920-66922 "NOT modelled ... a NON-winning off-main activation": `MazeOffMainBank` (H:66711) now does this.
- H:62856 "no card has one": see finding 10.
- H:67829 "taken from g_scripted_bounce_choice-free ordering below": garbled.
- H:65686 "Unreachable in this deck (no fetchlands)": a statement about one deck inside a shared function.
- H:69534-69543: the Crop Rotation comment sits above the Archdruid's Charm helpers, 20 lines before its function, and still describes an Orchard on-entry hook that is now `LegacyOrchardReplayTap`.
- The 12-line comment for `UntappedManaUpperBound` ("UPPER bound on the TOTAL mana ...") sits above `PaymentDamageLowerBound` (H:70353); its function is at H:70869, 500 lines later.
- H:59409-59418 describes `AddSourceToPool` (59601) but sits on `HasUntappedRampFeeder`.
- H:65708-65719 describes look-top resolution (67256) but heads the crossing-land section.
- H:62348-62356 describes `HumanLookTargetPlayer` (62402) but runs into the next-turn draw code.
- Beyond these, much of the 27% comment share is dated measurement history (H:70049-70078 is typical). Keep the rule and one link; move the history to `docs/design/`.
- **Play:** byte-identical. **Risk:** none. **Effort:** S for the list, M for the history.

---

## Suggested order
1. No-risk small items: 4, 15, 18, 20, and the first item of 12.
2. Levers: 13 (after the user's answers), then 14.
3. Rules fixes, each its own play change: 1, 3, 5, and the loud clamp of 2.
4. Structure: 11, 7, 8, 9, 10, then the file moves in 6.

## Coverage
- **Outlined in full:** every definition in 59077-73845, with size and caller count.
- **Read closely, with a few gaps where output was cut:** 59077-59420, 59600-60480, 61285-62420, 62690-63530, 63602-64960, 65100-67260, 67430-68620, 68700-70120, most of 70130-71060, 72540-72625, 73535-73845.
- **Skimmed or read in part:** 60488-60760, 71060-71130.
- **Not read, outline only:** 59420-59600, 60760-61285, 62420-62690, 63530-63600, 64960-65100, 67260-67430, 68620-68700, 71130-72540 (removal, bounce, hideaway, Cyclone), 72625-73535 (counter harvest, pain taps, Aura host keys, Fiery Gambit, start of Ripple). Expect more of the same patterns there.
- **Not verified:** anything needing a build, profile or game; decklists; the evidence document behind each lever of finding 14; whether a crossing menu ever exceeds 32 options. Line numbers marked "about" may be off by a few lines, and line savings are estimates.
