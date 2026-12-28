# Checker's notes on SpellEffects_h_5x and SpellEffects_h_5y

I read the cited code, its callers and guards, `cards.json`, the current decklists and `out/merged-*.md`. Nothing was built or run.
`H` = `src/core/SpellEffects.h`, `SE` = `src/core/SpellEffects.cpp`, `TS` = `src/ai/TurnSolver.cpp`, `EH` = `src/core/EffectHandler.cpp`,
`AI` = `src/ai/AIEngine.cpp`, `DP` = `src/ai/DecisionProviders.cpp`, `MP` = `src/ai/ManaPayment.cpp`.

**Result.** No finding is refuted. 15 stand and 10 need a correction. The corrections that change what you would do:

1. **5y-3** says three menus rely on the fold key. There are 12 call sites, so the missing fields matter more than the report says.
2. **5y-6** has a simpler fix: sweep once at the shared checkpoint after a resolution, not at each detach.
3. **5x-4 and 5y-7** are the same finding. The helper they propose is already in `merged-refactor.md` (line 157). Only the redirect site is new.
4. **5x-2** changes what the index-carry instrument records, unless the new function records the same reads.
5. **5x-5** uses `SacrificeLandAt` as the good example, but that function also skips the owner helper.

## SpellEffects_h_5x

| Finding | Verdict | Evidence |
|---|---|---|
| 5x-1 World War Hulk III | Confirmed | H:64987-64988 uses `EffectivePower` (`Permanent.h:1114`: printed, temporary, counters). Stompy Surprise is the only list with the card, with 4 Archdruids and 16 cheap Elves |
| 5x-2 Library front inserts | Corrected | See below |
| 5x-3 Lens scan | Corrected | See below |
| 5x-4 Redirect skips the cast count | Corrected | Missing count confirmed. Helper already reported |
| 5x-5 Hand-written leave paths | Corrected | See below |
| 5x-6 Controller not passed | Confirmed | H:67289 and 65682. `SurveilTop` (H:64175) has no player argument. The two surveil lands are in Sea Creatures and Treasure Hunt, which have no Burgeoning, so it is latent |
| 5x-7 Reveal lands and staged cards | Confirmed | H:60522 has no `m_is_staged` test; H:60496 has. No list holds both a reveal land and an exile-to-play card |
| 5x-8 Mana-source test, 11 copies | Confirmed | My own pattern found the same 11 lines. 59433 excludes the two restricted kinds and 59492 does not |
| 5x-9 `ShouldConsiderDig` | Confirmed | The only calls to the global function are DP:15847 and 45647. Fluctuator holds none of the cards behind the other exits |
| 5x-10 Small duplicates | Confirmed | See the note on TS:120346 below |
| 5x-11 Comments | Confirmed | All five read. The "protection" sentence is contradicted at H:71208 |

**5x-1, extra.** A saved Stompy Surprise reference that reaches chapter III on an Elf may replay differently. Replay them with the change.

**5x-2.**
- The cost is real: `erase(begin())` and `insert(begin())` both shift the vector (`Library.h`), and only `DrawTop` moves the cursor.
- The front-erase half is already in `merged-inefficiency.md:248`. The insert half and `PushTop` are new.
- One condition is missing. The current calls use the non-const `begin()`, which records a whole-library read for the index carry (`IndexCarry.h:123`).
  A `PushTop` without it makes that instrument less cautious. The carry is off by default, so normal play is the same. Record the
  same read, or justify the exemption in writing as `RawAt` requires.
- The reported gain is not measured. Medium is the most I would give it.

**5x-3.** The title is too wide. `LensBonusCount` returns at once for a nonland, and the exit of `AddSourceToPool` skips it when nothing was produced or
no permanent was given. So it is a scan per *land* source, and each step is one empty-string test on most boards. The missing deck gate is real and the change is
sound. Extra Turns and Firebreathing are the only lists with the card. Expect a small gain: low to medium. The same goes for the filter quota note.

**5x-4 (same as 5y-7).** The redirect at H:71163-71175 does not touch `spells_cast_this_turn` or `mv_cast_this_turn`, while `apply_one` does (TS:91481).
- Reach checked: the lists with a card that counts spells are Accomplished Alchemist, Breaching Dragonstorm and Cipher. Anti-Lifegain has none, so no changed game is expected.
- `NoteSpellCast` is already proposed as exec_vs_rollout-11, "Count this cast". Add this site to that item and do not count the lines twice.
- 5x says six sites in `src/core`; 5y says ten in the engine. Both are right for their scope.

**5x-5.** The skipped sacrifice watchers and revolt flag are confirmed, and so is "latent": no list pairs the cards.
- `SacrificeLandAt` also pushes to `players[owner_index].graveyard` directly (H:67806). Copying it would not fix that part.
- The list of raw owner pushes is incomplete. It should add H:34334, 36762, 67780, 67806; TS:96275, 98912; AI:7123; DP:43627. I did not judge each.
- `SacrificeDepletedLands` does sweep Auras, so an Aura on the land is handled. Only the link fields are not cleared.

**5x-10, extra.** TS:120346 and `AIEngine.cpp:2520` do restore the same variable. The second also saves `g_reorder_draw_after`, so it cannot use `ScopedLookOwner` alone.

## SpellEffects_h_5y

| Finding | Verdict | Evidence |
|---|---|---|
| 5y-1 Aura host key, two rules | Confirmed | H:72959 `CombatPowerOf`, 72961 `CombatDamageOf`. TS:24272 passes the memo, H:73113 does not. Walls is the only list with a toughness-damage card and has no Aura |
| 5y-2 Swords' life gain | Confirmed | See below |
| 5y-3 Fold key fields | Corrected | See below |
| 5y-4 Remand with one cast left | Confirmed | H:72321 against 72341; EH:1884 takes the last cast; MP:10339 does not refuse. No list has both cards |
| 5y-5 Free-cast target rule | Corrected | Defect confirmed, both halves. Two lists hold these cards, Black Drain and Mill, not four |
| 5y-6 Auras left until combat | Corrected | Defect confirmed, fix simplified. See below |
| 5y-7 Redirect bookkeeping | Corrected | Duplicate of 5x-4. Its open question is answered above |
| 5y-8 Dead destroy half | Confirmed | See below |
| 5y-9 Reveal-until walks | Confirmed | See below |
| 5y-10 Smaller duplicates | Confirmed | See below |
| 5y-11 Ripple take cap | Corrected | See below |
| 5y-12 Names copied for a log | Confirmed | See below |
| 5y-13 New sites of known patterns | Confirmed | Sampled only: 71215, 71630, 73067, 72475, 73175 and the name labels |
| 5y-14 Comments | Corrected | See below |

**5y-2.** The human case is wider than Equipment: Angels has Lyra Dawnbringer, and White Knights has Benalish Marshal and Knight Exemplar.
A knight with one lord out gives too little life. Autonomous play is expected to be the same: it targets only opponent creatures.
Replay the saved references of those decks, because a changed life total can break one.

**5y-3.** The missing fields are confirmed: `temp_indestructible`, `islandize_target`, and the three Ring fields.
- The key has 12 call sites, not three: H:34426, 64637, 64681, 72636; SE:3216; TS:30545, 30561, 50206, 55481, 55535, 55990, 65521. They cover the sacrifice
  edict, Donate, the upkeep exchange, targeted destroy, Lens, Walk the Aeons, Innocent Blood and the equip folds.
- I checked the lists that can set the fields. Stuffy Doll, Modern RW Burn, Merfolk, Cantrips and Galadriel use none of these menus.
  Merfolk Turns has Tidal Warrior and Lightning Greaves, but the marked permanent there is a land, not an equip host. So it is still latent.
- `merged-bugs.md` section 4 records the same missing fields in a different key (H:14112). Fix both with one shared field list and one test.

**5y-6.** `ReturnPermanentToOwnersHand`, the exile route and the tuck route clear the link, and no sweep follows until combat or the next turn. The delay is documented as deliberate at
H:38494-38499, because an erase inside a loop that holds indices is a known crash class.
- Better place for the fix: `LegendRuleSbaCheckpoint` (H:38908). It already runs after each resolution in both worlds, where no index is held.
  Today its Aura sweep runs only for decks with type statics (H:38902).
- That one line covers every detach route, not only these three. So it can move play in any Aura deck and needs an A/B.
- Combat always sees a correct board. Only main-phase reads are affected.

**5y-8.** All nine `removal` cards were re-listed. Swords and Path have `damage` 1; the two bounce/tuck cards are handled by their callers; the other five
return at H:72708. The kicked Bloodchief's Thirst sets `destroy_target` (`CardDatabase.cpp:1099`), so it returns too. The code after that point never sees `damage <= 0`.
The abort for an unknown removal card is the most useful part of the change.

**5y-9.** The two burn functions share an identical loop. The six walks differ in where misses go: exile, bottom or a returned list.
The two inline Treasure Hunt loops put each card in hand as they go, so they do not fit `WalkTop` as described; leave them out. About -30 lines is more realistic than -45.

**5y-10, extra.** The unpinned branch at H:72477-72490 keeps pointers into the battlefield while `ScryTop` runs. A scry watcher
that puts a land onto the battlefield (Galadriel) can move that storage, and the pointer then dangles. No list holds both cards. It is a reason to do this item, beyond tidiness.

**5y-11.** The enumerator emits only -1 (TS:48351), and the upkeep twin does set the script's field (H:73817, 73822). Two more places write the action's field into a key:
TS:102423 and TS:110135. Also change TS:91843 and 92133, and `test_shadowborn_int5.cpp` as well as `_int3`.

**5y-12.** `EmitReveal` does nothing without a logger or sink. I also read EH:2442, H:32262, TS:91537, 91638 and 91712: none has a guard at the call.
TS:93318 is already guarded by `g_apply_logger`, so drop it from the list; that site is not wasted work in search.
For the Cyclone walk, the names are also read by the chooser at TS:94794, as the report says.

**5y-14.** The misplaced blocks, 71252 and 72952 are confirmed. "H:73256: see finding 11" is right in substance: the comment is wrong only about the upkeep twin.
The rename to `TargetedDestroyLegal` touches tests and other files, so it is more than a comment edit.

## Order I would use
1. One commit, no current deck expected to move: 5y-1, 5y-3, 5y-4, 5y-5, 5y-8, each with a unit test.
2. Separate play changes: 5x-1 (Stompy Surprise), 5y-2 (human play), then 5y-6 with an A/B on the Aura decks.
3. Tidying and speed: 5x-3 with item E6, 5y-12, 5x-2 with a measurement, then the duplicates.

## Limits
- Line savings, gains and "play" are judgements from reading.
- Not opened: the three provider lines beyond their own expression (DP:5601, 33918, 68241 do use `CombatPowerOf`), most of the find-by-number
  sites in 5y-13, and the remaining callers of the raw owner pushes.
- Deck checks used the current lists only, not archived versions or sideboards apart from the main files.
