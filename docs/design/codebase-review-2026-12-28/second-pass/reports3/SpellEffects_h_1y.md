# Second look: src/core/SpellEffects.h, second half of the stretches not read closely before

Read-only. Nothing was built or run. `:N` = `src/core/SpellEffects.h:N` in the snapshot. TS = `src/ai/TurnSolver.cpp`,
GR = `src/runner/GoldFishRunner.cpp`, UP = `src/core/UpkeepPriority.h`.
READ = seen in the code. COUNTED = by grep or script. INFERRED = reasoned, not run.

**In short:** no wrong play was found in a current deck. The first item to take is 1y-1: a fold that says it "fails closed" but
ignores over 20 state fields, and is now also used for Ring-bearers. Next is 1y-2, a cheap speed fix in the attack projection.
Most of the rest protects future decks or tidies.

---

### SpellEffects_h_1y-1. `LegendCopiesInterchangeable` calls copies identical without looking at over 20 fields
- **Theme:** bug (latent). **Value:** medium.
- **Evidence:**
  - The comment (:12303-12307) says: every copy is "field-identical apart from its card number and battlefield slot ... Fail closed".
  - COUNTED: a script compared `Permanent`'s data members with the body (:12308-12352). Fields that carry game state and are never read:
    `quest_counters`, `lore_counters`, `time_counters`, `age_counters`, `ice_counters`, `spore_counters`, `fade_counters`,
    `hone_counters`, `garth_chosen_mask`, `storied_draw_used_this_turn`, `lifegain_counters_used_this_turn`,
    `colored_cast_lifegain_used_this_turn`, `landfall_resolved_once/twice`, `unearthed`, `etb_tap_pending`, `echo_resolved`,
    `enduring_noncreature`, `cond_haste`, `islandize_target`, `lens_imprinted_land`, `temp_base_set`, `owner_index`.
  - The list has already missed one: `oil_counters` was added afterwards for Migloz (:12343).
  - It is no longer only about legends. UP:221-240 uses it to fold Ring-bearer candidates, default on. That one drops a searched
    option, so a missed field hides a line at any budget.
  - The other uses: the human legend-rule prompt (:12383) and the upkeep legend-keep probe (:12364).
- **Failure case:** two Garth One-Eyes, one with three modes already used. The function says "same", so the human is not asked, and in a
  covered upkeep the search is not told there is a choice. INFERRED.
- **Live today?** Not found. Five Colour holds one Garth and Kitty Equipment one Kíli. The only Ring deck is Cantrips, whose creatures
  (Guttersnipe, Talrand, Drakes) set none of these fields.
- **Change:** one shared "same apart from its number" comparison. TS:85079-85145 already compares nearly every field one by one. Move that
  field comparison next to `Permanent`, call it from here, then keep the two extra tests (nothing attached; the Shrine age rule).
  While moving it, add `temp_indestructible` and `temp_base_set`: I do not see them in TS:85099-85145.
- **Careful:** this function also refuses fields that are equal but set (damage, pumps). Keep refusing, or decide field by field.
  The comment at TS:49930 relies on "every field LegendCopiesInterchangeable compares"; update it.
- **Size:** about 40 lines replaced by 10. **Play:** can only ask or branch more. **Risk:** low. **Effort:** S. Add a test that sets each
  field in turn. It is the same defect as SpellEffects_h_1-2 (`LandfallTargetFoldKey`); do both with one helper and one test.

### SpellEffects_h_1y-2. The attack projection starts with two whole-board walks for abilities few decks have
- **Theme:** inefficiency. **Value:** medium (share of run time not measured).
- **Evidence (READ):**
  - `PendingAttackDamage` (TS:18825-18842) walks the battlefield with a card lookup per permanent, looking for Xenagos and "put a creature
    from hand" attackers. Then it calls `HasBeginCombatAttachSource` (:8587), which walks it again for Ardenn. No deck stamp guards either.
  - Its own comment (:8584) says "a deck without one pays a scan". COUNTED: 17 lines of `TurnSolver.cpp` name
    `PendingAttackDamage(`; it runs during search.
  - The same missing stamp costs one walk per combat and one per end step, in both worlds: `FireXenagosCombat` (:8507; TS:99356,
    `GameEngine.cpp:1833`) and `PerformAthreosCoinEndStep` (:8546; TS:99973, `GameEngine.cpp:2240`).
  - `CountAttackTriggerLifeLoss` (:11227) walks the board once more in each projection and each combat (TS:18947, `Combat.cpp:490, 771`).
- **Change:** two stamps on `GameState`, set like `deck_has_equip_ds_grant` (GR:2094, 2451, 2866; default true, held open by Garth):
  `deck_has_begin_combat_source` (Xenagos, Ardenn, put-from-hand attackers) and `deck_has_attack_life_loss`. Test Athreos under its own
  bit. `deck_has_turn_gods` does **not** cover Xenagos or Athreos (GR:2160-2162), so it cannot be reused as it is.
- **Careful:** `Dominance.h:776` asserts the size of `GameState`. Use the existing flag bits and add the "deck constant" line there.
- **Size:** about 25 lines. **Play:** byte-identical if the stamps scan the same zones as the others. **Risk:** low. **Effort:** S.

### SpellEffects_h_1y-3. Shroud is checked by hand in three places, and the hand copies miss two sources of shroud
- **Theme:** bug (latent) and refactor. **Value:** medium.
- **Evidence (READ):**
  - `CreatureHasShroud` (:7796) knows three sources: the printed keyword (added for Wall of Denial, 2026-12-01), Lightning Greaves, and
    Sterling Grove's grant.
  - `ResolveLandfallTargetCounters` (:14235-14244) copies only the Greaves part. Its comment still calls that "the predicate's own test".
    So Phylath or Scythecat Cub could put counters on a creature with printed shroud.
  - TS:31021-31035 and TS:31515-31530 are the same Greaves-only walk. They were written by hand because calling the function per
    creature is a walk per creature (the comment at TS:31492 gives the measurement: +0.39% and +0.65% on Kitty).
  - COUNTED: 49 lines in `src/` name `CreatureHasShroud(` or `PermanentHasShroud(`. No deck stamp covers the Greaves walk (:7802).
- **Live today?** No. Only Walls holds a printed-shroud creature, and it has no Equipment and no landfall targeting. Twelve lists hold
  Lightning Greaves (COUNTED), so all other decks pay the walk for nothing.
- **Change:** (1) stamp `deck_has_equip_shroud` and test it before the loop at :7802. (2) Add
  `GatherShroudedHosts(state, controller, out)` returning (host, Greaves) pairs, and use it at the three hand copies. (3) At :14253 also
  test the printed keyword and `EnchantmentShroudFromGrant`.
- **Also:** `PermanentHasShroud` (:7820) asks about Sterling Grove twice for a creature, since `CreatureHasShroud` already ends with it.
- **Size:** about -25 lines. **Play:** byte-identical for current decks. **Risk:** low. **Effort:** S.

### SpellEffects_h_1y-4. Seven more draws that never reach the saved log
- **Theme:** bug (logging only). **Value:** medium. New sites of SpellEffects_h_1-4, which asked for the others to be checked.
- **Evidence (READ):** each site calls `DrawIntoHand`, counts the cards, feeds the viewer, and never calls `LogDraw`. I also searched
  12 lines before to 45 lines after each; none has one.

| Site | Card or effect |
|---|---|
| :12745 | Well of Lost Dreams |
| :17114 | Guild Summit's Gate taps |
| :18124 | "discard any number, then draw" on entering |
| :20096 | the X-draw branch of a Garth copy |
| :20959 | draw one and make two Treasures |
| `EffectHandler.cpp:944` and TS:93714 | modal draws, one in each world |

- **Second gap, a small rules bug at :17114 (Guild Summit):** `TrickDraw` (:39164) also records a loss when the library is too short. Here the
  number drawn is limited only by untapped Gates (:17048-17065), and `HandEntry.h` never sets `player_lost_on_draw` (COUNTED: no hit).
  So tapping more Gates than there are cards in the library does not lose the game. The other sites stop at an empty library.
- **Change:** call `TrickDraw(state, player, n)` where the draws are one batch. At :12745 pass the drawn number on to
  `cards_drawn_in_combat`, so `TrickDraw` should return it. Where a loop stops at an empty library, keep the limit on purpose.
- **Size:** about -45 lines. **Play:** same plays, except that a deck-out at :17114 now counts. The digest of affected decks changes once and needs
  a ground-truth accept. **Risk:** low. **Effort:** S.

### SpellEffects_h_1y-5. Target choices with fixed limits: lines past the limit cannot be found at any budget
- **Theme:** bug (completeness). **Value:** medium. The code discloses most of these. The limit of 4 at TS:120912 is
  already in `TurnSolver_cpp_9x.md`; the other rows are new.
- **Evidence (READ):**

| Limit | Where | What is lost |
|---|---|---|
| One rank for every landfall target of the turn | :14023-14055 | "first trigger on A, second on B" cannot be expressed unless the ranks happen to shift |
| At most 4 ranks for that choice | TS:120912 | the fifth distinct target and later |
| 3 dig triggers, 15 ranks | :8335-8336 | a fourth trigger, or a 16th match, takes the provider's first |
| 3 proliferate triggers, 31 menu entries | :8371-8372 | six or more independent permanents give 64 subsets; 33 are never tried |
| 27 combinations in all | TS:119956 (dig), TS:120206 (proliferate) | later triggers take the default |

- **Who is affected?** COUNTED: Beasts holds one Garruk's Harbinger and one Bloated Contaminator, so three triggers are enough unless copies
  appear. The proliferate menu only fans when the provider's shortcut declines. The landfall row matters most: Phylath
  is in Landfall, and one plan can hold several land entries.
- **Change:** start with the landfall choice. Use one rank per trigger in resolution order, as the Incinerator pins do (:8698-8705), with a
  probe to learn the widths; replace the 4 with the real class count. For the packed pins, count how often a limit is hit before
  widening them.
- **Play:** can change Landfall. Test at depth 8 with no budget limit as well as an A/B. **Risk:** medium (more branching). **Effort:** M.

### SpellEffects_h_1y-6. Nykthos Paragon: two comments say the greedy choice is by design; the tracker says it is owed
- **Theme:** docs. **Value:** medium, because the wrong comment tells the next agent to leave it.
- **Evidence (READ):** :12496 and `DecisionProvider.h:2816-2818` say the choice is "deliberately NOT" searched.
  `ProviderHeuristicRequired.cpp:51-55` and `docs/design/provider-heuristic-required.md:60, 96-110` say "NOT YET SEARCHED (owed)",
  with a finished branch `backup/2026-11-20/provreg` and an A/B that was prepared but not run. The project rule (no greedy pick inside the
  search window) sides with the tracker.
- :12487-12491 also records the known loss: a one-life land spends every use before a big life gain.
- **Change:** replace both comments with "not searched yet, see provider-heuristic-required.md". Run the prepared A/B when the machine is
  free; the branch is over a month old and will need a rebase first.
- **Size:** about 12 comment lines. **Play:** none for the comments. **Risk:** none. **Effort:** S.

### SpellEffects_h_1y-7. The Incinerator trigger has its own creature-death loop, and it can read past the board
- **Theme:** bug (latent). **Value:** medium.
- **Evidence (READ):**
  - `FlushIncineratorDamageTriggers` (:8680-8686) counts `i` down from the old board size and kills with `CounterPingKillAt` as it goes.
  - That function (:46237) removes the creature **and** runs its death triggers (`OnCreatureDies`). If a trigger removes a second
    permanent, the next `state.battlefield[i]` can be past the end.
  - The other callers do not have this problem: :46323 and :47643 stop after one kill.
  - It also kills one at a time, while the rules make these deaths simultaneous, and it misses creatures at 0 toughness.
  - `SbaKillDeadCreatures` (:46268) already does the whole job safely, "exactly what that pass kills".
- **Live today?** Unlikely. Only Midrange Burn holds the card (two copies). I did not trace whether a creature there can remove another when it dies.
- **Change:** replace the loop with `SbaKillDeadCreatures(state, "...")`, keeping the depth counter around it. It tests
  `card.IsCreature()` only, so an animated land needs a look: this loop does include animated permanents.
- The player check at :8693 uses `life <= 0`, while :8755 uses `SelfHasLostUnderModel`. Use one rule.
- **Size:** -6 lines. **Play:** identical except in those rare cases. **Risk:** low. **Effort:** S.

### SpellEffects_h_1y-8. Finished diagnostics in hot functions
- **Theme:** dead-code. **Value:** medium. None of these is in the merged deletion plan.

| Item | Lines | Evidence | Action |
|---|---|---|---|
| `MTG_HASTE_TAP_STATS` (:11000-11019, 11037-11045) | 27 | The question it answered is settled in two documents (`fivecolour-search-cost.md:409`, `analysis-Bruna.md:1535`). No script or test sets it. It sits inside `CanTapNow` | delete |
| `MTG_TOKEN_STATS` (:11398-11466 and 7 use sites: 11483, 13182, 13197, 15198, 55352, 55503, 70873) | about 90 | One document (`fungus-second-main-and-devour.md:518`). No script or test sets it | delete, or keep only the token count if Fungus work continues |
| `g_soulbond_decline_applied` (:15580) and `g_soulbond_decline_twins` (TS:127245, 127257) | 6 | Shared counters written on every apply or fan although only `MTG_SOULBOND_DECLINE_AUDIT` prints them. New sites of the merged item E9 | test the flag first, or delete the audit |

- `g_cast_trigger_mana_spent_probe` (:8914) looks dead but is not only a test hook: TS:64300-64306 saves and restores it so tests stay
  right. Leave it.
- **Play:** byte-identical. **Risk:** none. **Effort:** S. The comment at :42870 names `MTG_HASTE_TAP_STATS`; fix it too.

### SpellEffects_h_1y-9. Xenagos and Athreos: the same 25 lines twice, with one real difference
- **Theme:** refactor. **Value:** low.
- **Evidence (READ):** `FireXenagosCombat` :8512-8537 and `PerformAthreosCoinEndStep` :8552-8575 share: find the source, list legal other
  creatures, clamp a rank, ask the board-click chooser with the same clamp, take the answer. The Athreos list also accepts the
  opponent's creatures and refuses their hexproof.
- COUNTED: `g_play_loyalty_chooser` is called at 32 places in the file, most with this "legal list, default, bounds check" shape.
- **Change:** `int AskBoardTarget(state, controller, source, prompt, legal, default_rank)` for the last part, used here first. Clamp a negative
  rank there too: `std::min(rank, size - 1)` lets -1 through as an index. No provider returns -1 today.
- **Size:** about -15 lines here; more if the others follow. **Play:** byte-identical. **Risk:** low. **Effort:** S here, M for all.

### SpellEffects_h_1y-10. Well of Lost Dreams copies the whole game state many times per life gain
- **Theme:** inefficiency. **Value:** low (one deck, one copy: Clerics).
- **Evidence (READ):** `WellMaxAffordableX` (:12641) finds the largest payable X by copying `GameState` and paying, once per halving step.
  - The plan probe calls it with a limit of 255 (:12686): about eight full copies per life gain, though the board rarely makes 20 mana.
  - In the playout, :12711-12716 runs it, then tries each amount from the top down, and `PayDrawPlayoutSpare` pays again on a copy.
  - In human play the affordable amount is worked out again at :12720.
- **Change:** start from `min(cap, UntappedManaUpperBound + floating mana)` and pass the first answer on. Check first that the bound can
  never be too low; a low bound would hide a payment.
- **Size:** about 6 lines. **Play:** byte-identical if the bound is sound. **Risk:** low. **Effort:** S.

### SpellEffects_h_1y-11. Comments that are wrong or sit above the wrong function
- **Theme:** docs. **Value:** low. All READ. New rows for the table in SpellEffects_h_1-17.

| Where | Problem |
|---|---|
| :8642-8650 | describes `FireOnCastTriggers` (:9178), sits above `RecordNoncombatDamageToPlayer` |
| :9808-9814 | describes `IsLordPermanent` (:9854), sits above `ControlsAtLeastNArtifacts` |
| :10978-10999 | describes `CanTapNow` (:11023), sits above the haste statistics |
| :13085-13086 | describes the single-token function, sits above `TokenProto` |
| :13905-13924 | describes `FireEtbWatchers`, sits above `PendingSelfBounce` |
| :14712-14713 | describes `OnLandEntered` (:14790), sits above `FireOtherSubtypeEnterDraws` |
| :7131-7133 | says the real engine (`AIEngine`) also calls the auto-fire rule. COUNTED: the only engine call is TS:96350 |
| :7789-7790 | "no card in the pool has the printed keyword"; ten lines later the code tests it for Wall of Denial |
| :7865-7866 | "Protection is not modelled anywhere in the engine". `SpellTargetBlockedByProtection` (:22311) models protection from coloured spells. The conclusion (no clause needed for a non-targeting attach) still holds |
| :11273 | "this 15-TU header"; the first review counted 362 files |
| :13061 | "all 387 cards"; COUNTED 1,122 now |
| :13888-13891 | "THE SINGLE HOTTEST SITE ... on EVERY permanent entering". :15838 now returns first unless the deck has a dragon ping |
| :11407, :11417 | count and name "CreateTokenOnce"; the counter is in `CreateTokenFromProto` |

- :8783 declares `RecordNoncombatDamageToPlayer` again, 130 lines after its definition. Delete the line.
- **Play:** none. **Risk:** none. **Effort:** S.

### SpellEffects_h_1y-12. Small items
- **Theme:** style. **Value:** low. Effort S each. Play is byte-identical for current decks.
  1. `JitteDamageMath` (:7774, 7779, 7785) adds a literal 2 per hit, though the card field `equip_combat_damage_charges` holds that
     number. A card with another value would be played as if it said 2. Pass the field.
  2. `ResolveChandraExileCast` (:8845) has a literal 2 damage in the same way.
  3. `HasDoubleStrikeFromLords` (:10467-10482) ignores `lord_excludes_self` and `affects_all_creatures`; its first-strike and deathtouch
     twins (:10688-10696, :10719-10726) honour both. COUNTED: the two cards that use it need neither. The shared
     `LordScopeMatches` proposed in SpellEffects_h_1-6 fixes all three.
  4. Two more hand-written subtype loops for that item: `KeywordGrantReaches` (:7899) and `LifegainCounterSubtypeOk` (:12562).
  5. `LegendRuleLoser` (:12425-12436) walks the board twice with the same test. Collect the list once, return if shorter than two.
  6. `BuildTokenProto` (:13150-13165) drops a keyword it does not know without a word. COUNTED: every token keyword in `cards.json` is known today.
     A load-time check would keep it so.
  7. `CreateFoodTokens` (:13405) builds the same token, name lookup included, once per token. Build one and copy it. Lines :13421 and :13447
     are mis-indented.
  8. `ApplyPharikaExile` (:13312) handles two different cards through a `reaper` flag, and the name mentions only one.
  9. `DestroyAllEnchantments` (:7148) puts a destroyed enchantment **creature** in the graveyard without its death triggers. Only Reverent Silence
     in Anti-Lifegain uses it, and that list has no enchantment creature.
  10. `DominantCreatureSubtypeId`'s comment (:13789) says the answer never changes in a game. The tally (:13821-13838) leaves out exiled
      cards, so exiling creature cards can change it. Fix the words, or count exile.

---

## Checked and found healthy
- `ResolveExileAllAndSetLife` (Worldfire, :7215), `ApplyPendingEtbTaps`, `TapTokenSourceLive`, `PayCostFromFloat`: one body for both worlds, clear order.
- `FireOppLifeLossWatchers` / `DrainOppLossGains` / `GainLife` (:12106-12178): the queue is drained by the outermost call only, copies each
  entry before use, stops at 0 life and clears itself on an exception.
- The combat pin packing (:8337-8401): the two halves shift and merge without touching each other.
- `CreatureHasDoubleStrike`, `CreatureHasFirstStrike`, `CountAnthemGrantsKeyword`: one answer for every caller, with an optional prefilter list.
- Token names: I looked for two different tokens that would get the same generated name in one deck. The pairs found differ
  at most in a missing colour, and none differ in P/T or subtype.
- `CreateTokens`, `LandfallTokenFloorNow`, `OnLandEntered`: once per event, deck-gated where it matters.
- `LegendKeepPick`: the search's pin, the turn's pin, the provider, then the human, in a clear order.

## Suggested order
1y-2 and 1y-8 first (speed and deletion, no play change). Then 1y-1 together with SpellEffects_h_1-2, then 1y-3 and 1y-7. 1y-4 needs one
ground-truth accept, so take it with SpellEffects_h_1-4. 1y-6 is a comment fix now and an A/B later. 1y-5 is the only one that needs real work.

## Coverage
- **How the split was made:** the first review's unread list is about 5,900 lines. The first half ends near :7130, where my colleague's report covers.
- **Read in full (3,729 lines):** :7107-7300, :7655-7915, :8217-8955, :9808-9886, :10413-10749, :10977-11087, :11150-11468,
  :12005-12770, :13000-13182, :13309-13475, :13745-14112, :14190-14347, :14710-14769. This includes small gaps between
  stretches that the first review's list did not name.
- **Read in part outside the range, to check a claim:** TS:18815-18842, 85070-85145, 96325-96362, 119925-120075; UP:212-245;
  :46225-46310; GR:2134-2163.
- **Not done:** the bodies in `SpellEffects.cpp` that this range only declares (:8256-8640), and the Gods and Paragon A/B histories.
- **Limits:** counts come from text searches. Nothing was run, so no speed share is measured and "live today" means "no list was found
  that pairs these cards".
