# Review: src/core/SpellEffects.h, lines 1-14769

Read-only. No build, run or edit. Paths are in the snapshot; `:N` alone means `src/core/SpellEffects.h:N`.
READ = seen in the code. COUNTED = by the grep or script named. QUOTED = a measurement already recorded in the repo.
INFERRED = reasoned, not run.

## Shape of the range (COUNTED, brace-matching outline script)

- 14,769 lines: 4,847 comment lines, 460 blank, about 9,460 code.
- About 550 top-level blocks (functions, structs, counters). 47 are save/restore or script scopes (`*Scope`, `Scripted*`, ...).
- 109 `inline thread_local` variables, 48 environment-flag reads.
- 128 range loops over `battlefield`, 161 `LookupCached(` calls.
- Largest functions:

| Function | Lines | Of which comments |
|---|---|---|
| `FireOnCastTriggers` :9178 | 597 | 157 |
| `FireCreatureEnterWatchers` :11468 | 538 | 191 |
| `ComputeLordBonus` :9886 | 528 | 166 |
| `PerformTutorToBattlefield` :6305 | 395 | 123 |
| `FireLandfallTriggers` :14347 | 364 | 89 |
| `FireLifegainWatchers` :12770 | 231 | 65 |
| `CleanupDiscardRankingWithOrder` :707 | 162 | 50 |

Overall the code is careful: most shared effects have one implementation for both worlds, and most scans have a gate.
The problems are gates that do not gate, near-copies, and a few helpers that new code bypasses.

---

## Findings

### SpellEffects_h_1-1. The quest-counter anthem walk runs for every deck (its guard is always true)
- **Theme:** inefficiency. **Value:** high.
- **Evidence (READ):**
  - :10318 guards the pass with `CardDatabase::Instance().HasQuestAnthem()`. That is computed over all of `cards.json`
    (`CardDatabase.cpp:1397-1403`), which holds Beastmaster Ascension, so it is always true.
  - The file already says so: :9799 "HasQuestAnthem() is a DB-WIDE predicate ... so the quest walk runs on EVERY deck".
    `GameState.h:1257` says these predicates "DO NOT WORK". Only callers passing `controlled_anthem_idx` escape the walk.
  - COUNTED (argument-counting script over src/): of 64 textual occurrences of `ComputeLordBonus(` (definition included),
    54 have 3 or 5 arguments, so they pass no anthem list; 10 have 7 or 8.
  - The hand-size pass (:10219) runs in every deck once the hand is at 1 or 0 cards (the database maximum is Neheb's 1).
    The life pass (:10267) runs once life is 27 or more in a 20-life game.
  - QUOTED (:9802): on the worst Fungus keep cell the two walks were 59.1% and 25.6% of this function's own time. That was
    before the prefilter lists, and Fungus really plays the card.
  - COUNTED (cards.json): one card for each clause. In `decks/`, only Angels, Fungus and Minotaur (with their archived
    lists) hold one, out of 89 deck folders.
- **Change:** add `deck_has_quest_anthem`, `deck_has_hand_anthem` and `deck_has_life_anthem` to `GameState`, stamped in
  `GoldFishRunner.cpp` beside `chosen_color_pump` (:2066, :2408, :2836), default true, held open by Garth like the others.
  Test them first at :10219, :10266 and :10318. Then delete `HasQuestAnthem`. Keep the two numeric bounds as second tests.
- **Size:** about 25 lines added, 15 removed. **Play:** byte-identical if the stamp covers every zone the others cover.
- **Risk:** low; a missed stamp would drop an anthem. Copy the scan set of `deck_has_count_anthem`. The state-compare at
  `TurnSolver.cpp:138051` lists such flags too. **Effort:** S.
- The saving on ordinary decks is not measured. Take a profile before and after.

### SpellEffects_h_1-2. `LandfallTargetFoldKey` can call two different permanents identical
- **Theme:** bug (latent). **Value:** high.
- **Evidence:**
  - :14099-14107 promises "identical in all state" and "anything this does not recognise as plain returns false".
  - COUNTED: a script compared `Permanent`'s 82 parsed data members with the function body (:14112-14190). Not mentioned:
    `ring_bearer`, `ring_bearer_controller`, `ring_blocker_sacrifice_pending`, `temp_indestructible`, `islandize_target`,
    `animated_printed_types`, `mana_flex`, `controller_index`, and the attack-count bits (read through `AttacksThisTurn()`).
  - Harmless: `mana_flex` (documented scratch), `animated_printed_types` (animated bodies are refused), and
    `controller_index` where callers filter by controller.
  - Not harmless: the ring fields, `temp_indestructible` and `islandize_target`. A sister predicate,
    `TurnSolver.cpp:50000-50006`, refuses the ring fields and `temp_indestructible`, so the omission is not a policy.
  - The key is used far beyond landfall: 6 more call sites in this file (e.g. :25056, :45337, :65409) and 13 in
    `TurnSolver.cpp` (e.g. 22967, 47793, 60315, 120876).
- **Failure case:** two copies of a creature, one indestructible this turn or the Ring-bearer. The fold keeps the first and
  never offers the second as a target, at any budget. That breaks the completeness rule.
- **Live today? Possibly; no failing game was found or looked for by running.** Decks that can set these fields: Merfolk (4 Tide
  Shaper; two of them on the battlefield can hold different `islandize_target` links), Modern RW Burn (4 Boros Charm; a creature
  that arrives after it is not indestructible), Stuffy Doll (Loran's Escape) and Galadriel (Ring, but a legendary bearer).
  Whether a fold call site ever compares such a pair in those decks is not traced.
- **Change:** refuse when any of the four fields is set. Also replace the hand-written list of 12 counter fields
  (:14124-14127) with `ForEachDedicatedCounterField` (:5353), whose comment says to add a counter "HERE" so no reader misses
  it. Rename the function `PermanentIdentityFoldKey`: its name hides that it is general.
- **Size:** about 8 lines. **Play:** may move play only where such a state arises. **Risk:** low (it only refuses more).
- **Effort:** S. Add a unit test that sets each field in turn and expects no equal key.

### SpellEffects_h_1-3. `CanAttackFull` exists twice; the comment says one delegates to the other
- **Theme:** refactor. **Value:** medium.
- **Evidence (READ):** :11099 says "The three-argument form below delegates here with no prefilter". It does not. :11124-11148
  is a full second copy of :11103-11122, test for test. This is the attack-legality gate for both worlds: a new haste or
  "can't attack" rule added to one copy makes combat and the search disagree.
- **Change:** make the second body `return CanAttackFull(p, battlefield, controller_index, nullptr);` and move its two rules
  comments (animated lands, Tomb Raider) to the first. **Size:** about -20 lines. **Play:** byte-identical. **Risk:** none seen.
- **Effort:** S.
- **Same shape:** `HasHasteFromLords` has its match body twice (:10904-10919 and :10922-10942). Use the one-lambda form that
  `CreatureHasLifelink` (:7923-7973) uses. About -15 lines.

### SpellEffects_h_1-4. Two cast-trigger draws bypass `TrickDraw`, so the saved log misses them
- **Theme:** bug (logging only). **Value:** medium.
- **Evidence (READ):**
  - In `FireOnCastTriggers`, Leaf-Crowned Visionary (:9557-9563) and Sram / Kor Spiritdancer (:9674-9686) hand-write "draw, add
    to `cards_drawn_this_turn`, feed the viewer sink".
  - `TrickDraw` (:39164) does that and also calls `g_reveal_logger->LogDraw`. Its comment (:39178) says the missing log line
    once made `explain_game.py` blame a shuffle that never happened. These two copies still have that gap.
  - The same function already calls `TrickDraw` for Niv-Mizzet (:9650) and Enchantress's Presence (:9670).
- **Change:** both blocks become `TrickDraw(state, active, 1)`, keeping their non-empty-library tests. About -14 lines.
- **Play:** the same plays. The play digest folds log lines (:39184), so digests of decks with these cards would change once
  and need a ground-truth accept. **Risk:** low. **Effort:** S.
- COUNTED: `cards_drawn_this_turn += DrawIntoHand` occurs 7 times in the file and 9 in src/. Check the others the same way.

### SpellEffects_h_1-5. Audit counters nobody asked for are shared atomic writes on the payment path
- **Theme:** inefficiency. **Value:** medium.
- **Evidence (READ):**
  - Ten adjacent `inline std::atomic<long long>` counters (:2042-2051) probably share one or two cache lines.
  - They are printed only under `MTG_PREPAY_WILD_AUDIT` (:2061), but these writes do not test it:
    `TurnSolver.cpp:83459` (inside a per-unit loop), 83472, 83605 and 83621 (whole-turn prepay), and :2177, :2188, :2202,
    :2215 here. `PrepayWildTrack()`, which guards 83605, is true whenever the shipped lever is on.
  - Every worker thread therefore writes the same lines during prepays.
- **Why it matters:** the first review could not explain why 12 threads do about 2.5 times the work of one (its performance
  item 10). This is a cheap thing to rule out. INFERRED: I have no measure of its share.
- **Change:** gate each write on `PrepayWildAuditLevel() > 0`, as `ShedStats` does. `test_prepay_wild_true.cpp:397-399` reads
  `g_pwt_overflow` but expects no change, so it would pass emptily; give it a direct check.
- **Size:** about 8 lines. **Play:** byte-identical. **Risk:** none. **Effort:** S.
- The other counters in the range test their flag, except `g_enchant_retargets` (:8177) and `g_etbc_inert_verify_bad`
  (:11932), which fire only on a failure.

### SpellEffects_h_1-6. `ComputeLordBonus`: five copies of one anthem pass, and string compares for subtypes
- **Theme:** refactor and inefficiency. **Value:** medium.
- **Evidence (READ):**
  - Five blocks have the same skeleton (controller test, `def_absent`, lookup, own test, add, "list or whole board" loop):
    hand size :10219-10253, life :10266-10303, quest :10318-10336, chosen colour :10347-10366, creature count :10381-10411.
  - :10230-10245 and :10281-10295 are the same 9 code lines (clone script).
  - Both open-code the subtype match because `CardHasSubtype` is "defined further down this header" (:10235, :10286).
  - A sixth walk (:10190, `attack_count_team_power`) ignores the prefilter list.
- **COUNTED:** string loops over `m_subtypes`: 30 in the range, 41 in the file. The double loop "any of `subtypes_affected` in
  `m_subtypes`" is written 12 times in the range: :7954, :8022, :10077, :10126, :10238, :10288, :10474, :10693, :10722,
  :10912, :10935, :11242. Subtypes are already stored as interned ids, and `CardHasSubtypeId` (:13778) exists because string
  tests once cost 45% of a Fungus game (:13757).
- **Change, in order:**
  1. Move `CardHasSubtype` / `CardHasSubtypeId` to a small header near `Card.h`.
  2. Give `CardParams` an interned-id copy of `subtypes_affected`, filled at load.
  3. Add `bool LordScopeMatches(const CardParams&, const Card&, bool all_types)` and use it at the 12 sites.
  4. One `for_each_anthem(lambda)` helper inside the function replaces the five loops.
- **Size:** about -150 lines, touching some 15 functions. **Play:** byte-identical. **Risk:** low to medium: some sites test
  `all_creature_types` first, one requires a non-empty list, and Planar Nexus's all-nonbasic-land-types fallback is in
  `CardHasSubtype` but not in the loops. Convert one site at a time. **Effort:** M.

### SpellEffects_h_1-7. Split `FireOnCastTriggers`, and stop testing about 25 parameters on every permanent
- **Theme:** refactor and inefficiency. **Value:** medium.
- **Evidence (READ):**
  - One 436-line loop (:9252-9688) tests about 25 separate `CardParams` fields for each permanent on each cast, in the rollout
    too. `CardParams` spans `CardDatabase.h:38-6332`, so those fields are spread over many cache lines.
  - `FireCreatureEnterWatchers` had the same problem and fixed it with one derived byte (`enter_watcher`, :11603;
    `CardDatabase.h:6464` gives the reason). `landfall_watcher` (:14378) is a second example.
  - `continue` statements for one card's trigger (:9471, :9495, :9620) skip every later trigger on the same permanent. That is
    harmless while no card has two such clauses, and a trap for the next one.
  - Some clauses test `p.controller_index == active` and some do not: `multicolor_cast_damage_per_color` :9308,
    `colored_cast_lifegain` :9330, `verse_damage` :9359, the unpaid token clause :9459, `cast_trigger_instant_sorcery_draw`
    :9647, `draw_on_aura_cast` :9672. All are "whenever YOU cast". This is latent while the opponent has no such permanents.
- **Change:** (a) a derived `cast_watcher` bit on `CardDefinition` with `DefHasCastWatcher`, tested straight after the lookup;
  (b) one function per trigger family (damage, tokens, draws, counters); (c) the missing controller tests.
- **Size:** (a) about 40 lines; (b) moves about 450. **Play:** (a) and (b) byte-identical; (c) none expected.
- **Risk:** for (a), a clause missing from the disjunction switches a card off silently. Add a unit test that walks
  `cards.json`. **Effort:** S for (a) and (c), M for (b).

### SpellEffects_h_1-8. "Damage to the opponent's face" is hand-written at each site
- **Theme:** refactor. **Value:** medium.
- **Evidence (COUNTED):** `= -lifechange::ChangeNoEvents(state, 1 - ` occurs 6 times in the range, 19 in the file, 23 in src/.
  `opponent_lost_life_this_turn = true` occurs 14, 44 and 66 times. Five or six steps are repeated each time: read life, change
  life, record noncombat damage, set the flag, fire the loss watchers, emit the event.
- The copies differ (READ): Mana Cannons, Aria and Sentinel Tower call the watchers even for 0 (:9315, :9368, :9583) while others
  test first (:11839); some test `!g_tap_speculating` before emitting and some do not; the arrow is `->` at :9587 and a Unicode
  arrow elsewhere; `FirePayLifeDamageIfLethal` (:9154) emits before the watchers, others after.
- **Change:** `int DealFaceDamage(GameState&, int source_controller, int amount, FaceDamageOpts)` doing all steps in one order.
  Start with :9308, :9359 and :9576. **Size:** about -60 lines in the range.
- **Play:** byte-identical where the order is kept; viewer wording may change. **Risk:** low per site. **Effort:** M.

### SpellEffects_h_1-9. The second opponent head's shuffle is a private copy of an existing helper
- **Theme:** refactor. **Value:** medium.
- **Evidence (READ):** `ResolvePassiveOpponentLandTurn` :4218-4226 repeats `ShuffleOwnerHeadLibrary(state, 2)` (:3420-3431):
  same salt choice, same `0x2EAD3` constant, same ordinal bump. The copy also omits `RippleTraceNoteShuffle()`.
- The two heads' "play a land" blocks around it (:4179-4203 and :4209-4240) are the same code with other names.
- **Change:** call the helper (-8 lines). Then one lambda `resolve_play(play, head)` for both heads (about -25 more).
- **Play:** byte-identical; one diagnostic counter becomes right. **Risk:** low. **Effort:** S.

### SpellEffects_h_1-10. The replay-only land drop repeats the whole fetch section
- **Theme:** refactor. **Value:** medium.
- **Evidence (READ, clone script):** `PlayLeftmostLandFromLegacy` (:3982-4055) and `PlayLeftmostLandFrom` (:4061-4121) share the
  fetch cost and search code: :4029-4039 = :4095-4105 and :4041-4050 = :4107-4116.
- The legacy path must stay. COUNTED (grep over `references/`): 39 recorded games mention the opponent's lands but carry no
  `opponent_land_entry` stamp, and those replay through it (`main.cpp:7763`, `test/viewer_protocol_check.py:593`).
- **Change:** pull out `FetchTerms(def)` (typed or basic, and life cost) and `FindFetchTarget(library, def, basic)`; both call them.
- **Size:** about -30 lines. **Play:** byte-identical. **Risk:** low; replay those references. **Effort:** S.

### SpellEffects_h_1-11. Dead code and flags whose work is done
- **Theme:** dead-code. **Value:** medium. All byte-identical at default settings. Callers were counted over src/ and test/; flags
  were searched in src, test, scripts, tools, docs, `.claude` and `CLAUDE.md`.

| # | Item | Evidence | Action | Lines |
|---|---|---|---|---|
| a | `PlayableTopMerfolkNumber` :3054 and `MayCastTopMerfolk` :2946 | only `test_merfolk_turns.cpp:277-283` calls them; play uses `PlayableTopSpellNumber` :3102 | delete; point the test at the live function | 20 |
| b | `CreateTokenOnce` :13213 | only caller `test_landfall.cpp:362`; :31524 warns people not to call it | delete; test uses `CreateToken`; fix 5 comments naming it | 12 |
| c | `HasTokenDoubler` / `HasCounterDoubler` test at :13069 | always true; the comment above (:13056-13065) says so; the deck stamps on :13070 do the work | delete the test, both accessors, both fields | 15 + comments |
| d | `MTG_NO_ENTER_WATCHERS` :11473-11482 | cost bound that changes play; the bound is written up in `fungus-second-main-and-devour.md:599` | delete | 10 |
| e | `MTG_LEGACY_WHIFF_NO_SHUFFLE` :4431 | isolation lever; one doc | delete | 5 |
| f | `MTG_PROTECT_RETRACE` :561 | "restores the old blanket protection"; one doc (`th-d5-five-hour-game.md:172`, "Fixed") | delete | 4 |
| g | `MTG_LE_RANKED_PITCH` :1117 | "ADOPTED"; three probe scripts in `test/` still set it | delete with those scripts, if they are finished | 5 + 3 scripts |
| h | `MTG_LEGACY_SHROUD` :7841 | six reads: here, :27039, `main.cpp:4674` and 4770, `TurnSolver.cpp:3751`. It turns a rules fix off | delete everywhere | about 12 |
| i | `MTG_NO_FLOAT_FEEDS_FILTER` :321 | "ADOPTED 2026-08-27", 16,000 games, 6 better, 0 worse; three uses (:59499, :59647, :59704) | delete; keep 6 of the 40 comment lines | 40 |
| j | `MTG_LEGACY_CAST_TIER_ORDER` :332 | `ManaPayment.cpp:5211, 5223`, `TurnSolver.cpp:7384`; nothing sets it | delete | 12 |
| k | comment on `MTG_STABLE_SHUFFLE` :3371 | says it is "still honoured"; the name appears nowhere else in src, scripts, test or tools | delete two lines | 2 |

- **Risk:** low. For d-j, ask once whether an old A/B still needs the hatch.
- **Not listed on purpose:** `MTG_PLACEHOLDER_MANA` (:142) is off but waits on named work, and `MTG_HUMAN_ETB_COUNTER_PAY`
  (:11907) is off with "search side flagged for measured ..." in `analysis-Eldrazi Displacer Flicker.md:4137`. Both look
  like awaited decisions. **Effort:** S.

### SpellEffects_h_1-12. Settled default-ON levers read in one to three places
- **Theme:** dead-code. **Value:** medium. Adds an exact list to the first review's providers item 5.
- **Evidence (COUNTED, grep for each reader):**

| Reader | Where used | Tests naming the flag |
|---|---|---|
| `TapAheadEnergyCoverOn` :104 | :53733 | `test_edf_pay_rescue.cpp` |
| `PainlandTapAheadCastAutoOn` :112 | :54206 | `test_edf_pay_rescue.cpp` |
| `DomainSelfColorsOn` :119 | :59746 | none |
| `PlaceholderTectonicOn` :127 | :32833 | reader called in `test_placeholder_reads.cpp` |
| `PlaceholderEchoOn` :135 | `DecisionProviders.cpp:23825` | `test_placeholder_reads.cpp` |
| `PlaceholderSnowOn` :96 | `DecisionProviders.cpp:64294, 64621` | reader called in `test_placeholder_reads.cpp` |
| `CombatStableSourcesOn` :212 | `Combat.cpp:307, 588`, :33321 | `test_combat_stable_sources.cpp` |
| `TectonicPinFoldOn` :162, `FlingPinFoldOn` :171 | :32737, :27361, `TurnSolver.cpp:1023-1024, 119114, 119257` | `test_tectonic_axis.cpp` |
| `LackeyPinFoldOn` :180, `LackeyOrdinalsOn` :193 | `Combat.cpp:555`, :33373, `TurnSolver.cpp:1025, 121526` | `test_lackey_axis.cpp` |
| `ColossRespondOn` :11168 | :11188 | none |
| `LEGEND_SBA_FIRST` :12417 | in place | `test_critter_lifegain.cpp` |
| `LG_TARGET_COMBAT_POWER` :12463 | in place | none |

- `CombatStableSourcesOn`'s comment calls it "a rules fix, the slot exists for the paired A/B only", so it is the clearest case.
- **Change:** delete the reader, its flag slot and name in `HeuristicArm.h`, and the "off" half of its tests. About 8-15 lines
  each, some 150 in all. **Play:** byte-identical at defaults. **Risk:** low; removing slots edits `HeuristicArm.h`, which
  rebuilds nearly everything, so do them in one batch.
- Confirm in the deck documents that no open question still needs the off arm; I read the code comments only. **Effort:** M.

### SpellEffects_h_1-13. Two ways to put a +1/+1 counter; new code picks the undoubled one
- **Theme:** bug (latent). **Value:** medium.
- **Evidence (READ):**
  - `PutPlusCounters` (:5436) applies Doubling Season; `AddPlusCounters` (:5316) does not.
  - In `FireCreatureEnterWatchers` alone: evolve and Pelt Collector shift by hand (:11627, :11650), Surrak uses `PutPlusCounters`
    (:11663), while Youthful Valkyrie (:11737), Hamletback Goliath (:11802) and Emiel (:11952, a raw `counters.Add`) do not double.
    None of the lifegain watchers double (:12829, :12839, :12895, :12962).
  - The justifying comment (:5418-5430) is out of date. It says Doubling Season is the only doubler: `cards.json` has two counter
    doublers (Doubling Season, Primal Vigor) and Parallel Lives for tokens. It says three sites observe doubling:
    `PutPlusCounters(` alone now appears on 24 code lines.
- **Change:** use `PutPlusCounters` at every "put" site, and rename the raw one `AddPlusCountersNoDoubling`. COUNTED: 14 code
  lines name `AddPlusCounters(`, including its definition and the one inside `PutPlusCounters`.
- **Size:** about 12 lines. **Play:** identical for every deck without a counter doubler (`DoublerShift` returns 0 after its deck
  test). A deck with one may move, correctly. I did not cross-check which lists pair them.
- **Risk:** low; `AnnihilateCounters` must still follow where it does now. **Effort:** S.

### SpellEffects_h_1-14. "May pay on cast" prompt written three times
- **Theme:** refactor. **Value:** low.
- **Evidence (READ):** Mihail :9482-9495, Leaf-Crowned Visionary :9529-9546 and extort :9114-9128 share "copy the state, probe the
  payment, ask the dig chooser with one card, `== 0` means yes". Clone script: :9482-9490 = :9529-9541.
- **Change:** `bool AskOptionalPay(GameState&, int, const ManaCost&, const std::string& source, const Card&, bool default_pay)`.
  Keep each source string exactly: `tools/play/linebuild.js` and recorded games match on it.
- **Size:** about -25 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_1-15. `PerformTutorToBattlefield` mixes three human prompts with the rule
- **Theme:** refactor. **Value:** low.
- **Evidence (READ):** of 395 lines, about 185 are viewer prompts that are off in every search: the multi-pick (:6400-6472), the
  Chord re-ask (:6474-6564) and Bellower's re-ask (:6570-6588). What remains is short: choose names, remove, enter, shuffle.
  - The Dragon role ranking (:6416) is, by its own comment, duplicated from `DragonstormProvider`.
  - The multi-pick's default name is "Dragonstorm" (:6456, :6676) though Pod, Chord and Natural Order use it too.
- **Change:** move the prompts into `AskPutList(...)` in `SpellEffects.cpp` (cold, human play only). Expose the role rank from the
  provider. **Size:** moves about 185 lines out of a header that 362 files include. **Play:** byte-identical. **Risk:** low.
  **Effort:** M.

### SpellEffects_h_1-16. Landfall: four "find the watcher again" loops, one graveyard walk per land
- **Theme:** refactor. **Value:** low.
- **Evidence (READ):** `FireLandfallTriggers` finds its watcher at :14406-14410, then searches the board again for the same card
  number at :14565, :14588 and :14622. Every land entry also walks the whole graveyard for Bloodghast (:14390-14394).
- **Change:** one helper `Permanent* FindControlled(state, num, controller)`; `RefindPermanentByNumber` (:220) already does this and
  can take the hint `wi`. The caller already gates your own landfall on `deck_has_landfall`
  (:14811), so the graveyard walk costs only landfall decks and an opponent's land; gate it on a graveyard-watcher stamp too.
  Split the payload chain into one function per payload.
- **Size:** about -20 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_1-17. Comments that are wrong, or sit above the wrong function
- **Theme:** docs. **Value:** low, but they cost every later reader. All READ.

| Where | Problem |
|---|---|
| :3-9 | "included by 15 translation units". COUNTED: 362 files in src, test and tools contain the include |
| :340-345 | `LandsEdgeHeuristicFireCount` "shared by the real engine ... and the search's inline executor". Its only caller is `DecisionProviders.cpp:15868` |
| :200 | the decline lever is "Read by FireCombatDamageCheatIntoPlay". Only `TurnSolver.cpp:121527` calls `LackeyDeclineOn` |
| :2425-2432 | describes `OpponentGainsLife`, sits above `TapSpeculationScope`; the function is at :2468 |
| :2586-2596 | describes `TapDripLandsIfUseful` (:2678), sits above `DripManaWantedLaterThisTurn` |
| :2778-2780 | describes `ControlsSubtype` (:2858), sits above `LandTypeChangedToIsland` |
| :2009-2011 | the audit "DETECTOR" note sits above `PrepayWildLiteralOn`; it belongs at :2040 |
| :2133-2136 | describes `PrepayWildTrueLoad` (:2151), sits above `PwtDecodeSlots` |
| :9776-9807 | describes `ComputeLordBonus` (:9886), with four other functions in between |
| :9797, :10753 | "three conditional anthem" passes; there are five |
| `CardDatabase.h:6910`, `:6923` | "INT_MAX on every deck that carries no such card" and "False for every deck but Fungus"; both values cover the whole database (see 1-1) |

- **Change:** move or fix them. **Size:** about 60 lines moved. **Play:** none. **Risk:** none. **Effort:** S.
- Wider habit: many comments tell a change's history (dates, seeds, percentages). A third of the range is comment. A good rule:
  keep the reason and the rule in the header, and move measurements to the deck's document.

### SpellEffects_h_1-18. One template for the save/restore scopes
- **Theme:** style. **Value:** low.
- **Evidence (COUNTED):** 47 scope-like structs in the range and 278 `*Scope` types in src/. No shared template: grep for
  `struct Scoped` finds only `ScopedLookOwner`. At least a dozen here are exactly "save a thread_local, set it, restore it":
  :1569, :1809, :1856, :1873, :1908, :2079, :2089, :2252, :2437, :2647, :11303, :14089.
- They differ on copying. Some delete it (:1856, :2079); others allow it (:1569, :1873, :1908, :2089, :2437, :11303), and a copied
  scope would restore twice.
- **Change:** `template <class T> struct ScopedSet { T& r; T old; ... }`, non-copyable, with `using` names kept for the call sites.
- **Size:** about -80 lines here. **Play:** byte-identical. **Risk:** low. Leave alone the scopes whose exit has effects
  (:1204, :3455, :3492, :4547, :5296). **Effort:** S here.

### SpellEffects_h_1-19. Where this header can be cut
- **Theme:** refactor. **Value:** medium. Adds seams to the first review's structure item.
- **Evidence:** COUNTED: 46 "defined below / beside / further" notes in the range. They exist because one header holds everything
  in historical order. Blocks that could be lifted out:

| Block | Lines | New home |
|---|---|---|
| Lever readers and rank packing | :80-335 | `EffectLevers.h` |
| Shed statistics, discard ranking, cleanup shed, Land's Edge pitch | :338-1176 | `CleanupDiscard.h/.cpp` |
| Float records: kept {C}, wild record, flex labels, haste float | :1768-2395 | `FloatRecords.h` |
| Passive opponent's land turn, Archive Trap window, Surgical Extraction | :3758-4425 | `OpponentTurn.cpp`; runs at most once per turn or per resolution |
| Lord, anthem, haste, keyword and attack-legality queries | :6706-6890, :7299-8050, :9818-11150 | `BoardQueries.h` |

- **Change:** start with the opponent's turn: it is cold and about 660 lines. **Play:** byte-identical.
- **Risk:** inlining. The build has no cross-file optimisation outside PGO, so keep hot queries in headers (:6-9 states the rule).
  **Conflicts:** `shrines-analysis` edits this file; land it first. **Effort:** M for the first cut, L overall.

### SpellEffects_h_1-20. Small items
- **Theme:** style. **Value:** low. All byte-identical, effort S.
  1. `PerformEndStepNoCreatureSacrifice` (:13719) calls no sacrifice watcher and rebuilds detach by hand: one more site for the
     first review's rules item 2.
  2. `FindLifegainRemovalTarget` (:6934-6942) and `FindBurnKillTarget` (:7000-7008) build the same "opponent's creatures" list.
     Share `OpponentCreatureIndices`.
  3. `CreateTokenCopyOfCard` (:13447) has a mis-indented line, and repeats the token set-up of `CreateTokenFromProto` (:13188).
  4. `ResolveEnchantTarget` (:8134-8138) builds the full legal-target list for one membership test, then tests the target again
     at :8147 or :8169. A `IsLegalEnchantTarget` predicate would serve both.
  5. `PrefloatLandsAtTypeStaticsLock` (:1464-1475) repeats the scan of `TypeStaticsOnBattlefield` (:1394) only because that
     returns a flag, not a count, for Enchanted Evening. Make it a count.
  6. `CountAuraScaleUnits` (:7374) compares a string per aura per query. Parse it to an enum at load.
  7. `PermanentIsEnchantmentNow` (:7327) ignores its state argument and only calls `IsEnchantment()`. Inline it.

---

## Checked and found healthy
- `CleanupDiscardRankingWithOrder`: stack scratch, one lookup per card, total-order comparators, no ties.
- `CanTapNow`, `CreatureHasLifelink`, `CreatureHasVigilance`, `AuraBonusFor`, `EquipBonusFor`: good one-lambda shape with an
  optional prefilter list. Copy this shape elsewhere.
- `CreateTokens` / `BuildTokenProto`: the token card is built once per event.
- `FireCreatureEnterWatchers`: gated by a deck stamp and one derived byte.
- `FireLifegainWatchers`: the re-entrancy guard and "never add or remove a permanent" rule hold in the code I read.
- Names compared as string literals: only three in the range (:4249, :11471, :13271), each behind a deck stamp or a rare event.
- No function in the range has zero callers; the three that only tests reach are in 1-11.

## Suggested order
1-5 and 1-1 (speed, no play change), then 1-2 and 1-3 (safety), then 1-4 and 1-13 (each may need a ground-truth accept), then
the deletions 1-11 and 1-12 in one batch, then the refactors. All after `shrines-analysis` lands.

## Coverage
- **Outlined:** every top-level block, with size and use count (script).
- **Read closely:** :1-1180, :1960-2300, :2335-2880, :3858-4275, :6292-6700, :9178-9775, :9886-10413, :10749-10976, :11087-11150,
  :11468-12005, :12770-13000, :14112-14190, :14347-14756.
- **Read as code, most comments skipped:** :1183-1960, :2894-3135, :3640-3705, :7299-7660, :7915-8215, :8950-9176, :13180-13310,
  :13475-13745.
- **Outline and greps only:** most of :3140-3640, :4279-6290 (graveyard, look-top, suspend and face-down helpers), :6706-7290,
  :7660-7915, :8223-8950 (combat dig, proliferate, Incinerator, Chandra), :9818-9880, :10415-10700, :11150-11300,
  :12007-12770 (life-loss queue, legend-rule pins, Well of Lost Dreams), :13312-13470, :13800-14060, :14226-14343.
- **Limits:** counts come from text scripts, not a compiler. The clone script needed six identical lines, so looser near-copies
  are missed. Nothing was run, so speed claims are the repo's own figures or marked INFERRED.
