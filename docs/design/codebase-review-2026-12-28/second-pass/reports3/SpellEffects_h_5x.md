# SpellEffects.h 59077-73845, second pass: first half of the code the first reviewer did not read

Read-only review of the snapshot. Nothing was built, run or measured. `H` = `src/core/SpellEffects.h`, `SE` = `src/core/SpellEffects.cpp`,
`TS` = `src/ai/TurnSolver.cpp`, `MP` = `src/ai/ManaPayment.cpp`, `EH` = `src/core/EffectHandler.cpp`.
Card and deck facts come from `src/cards/data/cards.json` in the snapshot and the decklists in the shrines-rb worktree.
"Same play" and "moves play" are judgements from reading.

**Overall.** About 2,150 lines read; 675 are comment-only (counted). Most of this stretch is healthy: small single-purpose resolvers shared by
executor and rollout. One rules bug reaches a current deck (item 1). Two changes save work in most games (items 2 and 3). The rest is tidying or latent.

| # | What | Play | Effort | Value |
|---|---|---|---|---|
| 1 | World War Hulk III doubles the wrong power on Elves | moves, one deck | S | high |
| 2 | Putting looked-at cards back shifts the whole library per card | same | S-M | medium |
| 3 | Extraplanar Lens scan runs per mana source in every deck | same | S | medium |
| 4 | Pump-then-Swords skips the cast bookkeeping it says it does | none seen today | S | medium |
| 5 | Depleted lands and noncreature Sagas leave by hand-written paths | none today | S | medium |
| 6 | Two land-entry steps ignore the land's controller | none today | S | low |
| 7 | Reveal lands count exiled cards as cards in hand | none today | S | low |
| 8 | One mana-source test written out 11 times | same | S-M | medium |
| 9 | Treasure Hunt's dig rule lives in the engine header | same | S | low |
| 10 | Small exact duplicates | same | S | low |
| 11 | Comments that are wrong or in the wrong place | same | S | low |

---

## Behaviour

### SpellEffects_h_5x-1. World War Hulk chapter III doubles a creature's power without its lord bonus
- **Where:** H:64977-64988, in `FireSagaChapter`: `tgt.temp_power_bonus += std::max(0, tgt.EffectivePower())`, same for toughness.
- **Read:** the comment says `EffectivePower` "already include[s] counters and any earlier bonus, so this doubles the CURRENT value".
  `Permanent::EffectivePower` (`src/core/Permanent.h:1114`) is printed power, temporary bonus and counters only. Lords, Auras, Equipment and
  computed power are missing. `CombatPowerOf` (H:37119) adds them, and the note above `RemovalHumanDefaultTarget` (H:72495-72505) records
  the same mistake being fixed elsewhere.
- **Reach:** real. Stompy Surprise is the only deck with the card. It plays 2 World War Hulk and 4 Elvish Archdruid ("Other Elf creatures you control get
  +1/+1"), with 16 one-mana or Priest Elves. Example: a Llanowar Elves with two Archdruids has 3 power. Chapter III should make it 6; the engine makes it 4.
  It matters only when the target is an Elf, so on boards without a large creature.
- **Change:** double `CombatPowerOf(tgt, state)`. For toughness, add the `.second` of `ComputeLordBonus`, `AuraBonusFor` and `EquipBonusFor`.
  Read both values before writing either. The candidate ranking at H:64254 has the same `EffectivePower` key; it is only the branch order and the
  no-plan default, so change it in a separate step.
- **Lines:** about 6. **Play:** moves play in Stompy Surprise only. **Risk:** low. **Effort:** S, plus a unit test with two Archdruids.
- **Not checked:** whether a damage projection for the next turn repeats the short count.

### SpellEffects_h_5x-4. Pump-then-Swords is not the "FULL alt-cost cast" its comment describes
- **Where:** `TryPumpThenSwordsRedirect`, H:71139-71177; the claim is at H:71131-71134 ("value-identical to the normal safe-alt auto-fire").
- **Read:** it erases Invigorate from the hand, applies the life gain, fires cast triggers and prowess, pumps, and pushes the card to the graveyard.
  The normal auto-fire (TS:96343-96364) goes through `apply_one`, which also adds to `spells_cast_this_turn` and `mv_cast_this_turn` (TS:91481-91482).
  The redirect adds to neither, and it emits no play event for the cast.
- **Reach:** only Anti-Lifegain holds this pair (4 Invigorate, 3 Swords). I saw no card in that list that counts spells, so I expect no changed game.
  `src/ai/Dominance.h:1130` does fold the count into its key; the redirect is the same function in both worlds, so they still agree.
- **Change:** move the counting done at TS:91481 into one `NoteSpellCast(state, def)` and call it here too. Six
  hand-written increments exist in `src/core` alone (EH:1879; H:20053, 31011, 34496, 34553, 67557), so the helper has customers.
- **Lines:** about +3 here. **Play:** none expected; confirm with an Anti-Lifegain smoke. **Risk:** low. **Effort:** S.

### SpellEffects_h_5x-5. Two more hand-written "permanent leaves" paths
- **Where:** `SacrificeDepletedLands` H:71061-71097 and the noncreature branch of `SacrificeSagaAt` H:65004-65009.
- **Read:** compared with the shared `SacrificeLandAt` (H:67793) and `SacrificePermanentAt` (H:24122):
  - neither calls `FireSacrificeWatchers`; the Saga one says so, the land one does not;
  - neither sets `permanent_left_under_control_this_turn` (revolt);
  - the land path pushes to `players[owner_index].graveyard` directly, without `CardOwnersGraveyard` or `RevealedCard`;
  - the Saga path detaches nothing.
- **Reach:** latent. The only sacrifice watcher is Slaughter-Priest (Minotaur) and the only revolt card is Fatal Push (Mill). Neither list has a
  depletion land, Gemstone Mine or a Saga.
- **Change:** have both use the leave-the-battlefield helper already proposed in `merged-bugs.md` (ranks 11-12). Keep the batch order in the
  land version: all lands leave, then one Aura sweep, then triggers.
- **More sites of the raw owner push** (`players[...owner_index].graveyard.push_back`, counted by script): H:7165, 22269, 36647, 71085; SE:2113;
  `src/core/GameEngine.cpp:2599`; `src/core/DamageReflection.h:285`.
- **Lines:** about -15. **Play:** none today. **Risk:** low. **Effort:** S once the helper exists.

### SpellEffects_h_5x-6. Two entry steps use the active player instead of the land's controller
- **Where and what:**
  - `ResolveOneLookTop(state, controller, ...)`, H:67289-67290: calls `EnterLand` without the controller argument. Its twin `FireScryWatchers`
    passes it (H:67404-67405).
  - `EnterLand`, H:65681-65682: scry uses `ScryTopForPlayer(..., ctrl)`, but surveil on the next line uses `SurveilTop(state, n)`, which has no player.
    `DeferredLandLooks::Run` (H:65567-65574) has the same gap for both.
- **Reach:** latent. The engine keeps our seat active during the opponent's turn, so the two players are the same in current games.
- **Change:** pass the controller in the first; give `SurveilTop` and the deferred record a player. **Lines:** about 8. **Play:** none today.
  **Risk:** very low. **Effort:** S.

### SpellEffects_h_5x-7. Reveal lands accept exiled cards as cards in hand
- **Where:** `LandCanReveal`, H:60522-60536.
- **Read:** cards that are exiled but playable sit in `hand` with `m_is_staged` set. `CanRevealForAdditionalCost`, 30 lines above, skips
  them (H:60496). `LandCanReveal` does not, so an exiled Mountain would let Frostboil Snarl enter untapped.
- **Reach:** latent. The four reveal lands are in Treasure Hunt, Mirrorwing Dragon, Soldiers and Colossus Hammer; none of the five cards with an
  impulse or staging parameter (Apex of Power, Rundvelt Hordemaster, Tectonic Giant, Light Up the Stage) is in those lists.
- **Change:** skip `c.m_is_staged`, and use `CardHasSubtype` instead of the hand-written string loops (also at H:60688-60691 for check lands).
  `SelectDigSource` (H:61133) and `HasAnyDigSource` (H:61164) have the same gap for cycling, which is also done from hand.
- **Lines:** about 5. **Play:** none today. **Risk:** very low. **Effort:** S.

---

## Work that can be skipped

### SpellEffects_h_5x-2. Putting looked-at cards back shifts the library once per card
- **Where:** `ApplyTopDisposition` H:61200 and 61214, and `LookTopExileReorder`'s tail H:62463-62464: each kept card is
  `library.insert(library.begin(), ...)`. The removal loops before them (H:62213, 62331, 62462, 62504, 64202) are already reported.
- **Read:** `Library` keeps a top cursor so that a draw is O(1); its header records the old front erase at about 7.6% of a search game
  (`src/core/Library.h:11-13`). Looks still pay it both ways. Scry 1 that keeps its card moves about 50 cards of 128 bytes down, then up again, to
  change nothing. All looks go through this function (H:62214, 62332, 62505, 64203, 72476).
- **Change:** add `Library::PushTop(Card&&)`. When the cursor is above 0 it steps back one slot and writes there; otherwise it falls back to `insert`.
  It must repeat `insert`'s bookkeeping at index 0: `m_seal`, `NoteCastingTopChange`, `KnownInsert(0, n)`. Pair it with a matching "take top n" that
  repeats `erase`'s bookkeeping, including `m_bottom_placed`. After such a removal there is always room, so no shift happens.
- **Other front inserts that could use it:** H:19513, 63500; SE:660, 675, 8648; EH:1445; TS:93524; `src/core/CastAnnouncement.h:157`.
- **Lines:** about +25, -10. **Play:** same. **Risk:** low-medium: the known-position mask is in keys, so test it against the old pair.
  **Effort:** S-M. **Measure** on Galadriel, Cantrips and Treasure Hunt before claiming a gain.

### SpellEffects_h_5x-3. Every mana source is checked for Extraplanar Lens, in every deck
- **Where:** `LensBonusCount`, H:59573-59584. It walks the whole battlefield for one land.
- **Callers, all per source:** the exit of `AddSourceToPool` (H:59626), the payment bounds (H:70186, 70209), MP:691, 938, SE:4385, 5978, 6465, 7254.
  A pool over 10 lands on a 20-permanent board is 200 permanent reads for a card that only Extra Turns and Firebreathing play.
- **Read:** the land-Aura code beside it has the gate this lacks: `if (!state.deck_has_land_aura) { return 0; }` (H:41990).
- **Change:** add `deck_has_lens` next to `deck_has_land_aura` (`src/core/GameState.h:1445`), default true, set the same way in `GoldFishRunner.cpp`,
  and return 0 first. This is the same recipe, and the same size assert in `Dominance.h`, as item E6 of `merged-inefficiency.md`; do them together.
- **Smaller, same place:** `AnyColorFilterHasFedSlot` (H:59519-59547) recomputes the board quota for every any-colour filter, and twice for a pending one.
  It returns early for other cards, so it matters only for Fluctuator, Maze's End, Galadriel and Snow. A quota computed once per pool would do.
- **Lines:** about 8. **Play:** same. **Risk:** low. **Effort:** S. Not measured.

---

## Structure

### SpellEffects_h_5x-8. The test "is this permanent a mana source" is written out 11 times
- **Where** (regex count of `BasicLand || (ManaDork && CanTapNow) || ... mana_rock`): H:42322, 59003, 59433, 59492, 70914; SE:4054, 5687;
  MP:1188, 2299; TS:10127, 25551.
- **Read:** at H:59003, 59433 and 59492 the next line is the same `GraveyardFuelLive` test. H:59433 then drops creature-only and big-spell-only
  mana, because it cannot pay a filter's {1}; H:59492 answers the same question ("can this feed a filter") and does not. No current
  list was checked for a wrong answer.
- **Change:** `IsUntappedBaseSource(state, p, def)` for the shared core. Keep each site's extra conditions visible beside the call. Then
  decide on purpose whether `AnyColorFilterFedSlots` should exclude the two restricted kinds, as a separate play change.
- **Lines:** about -25. **Play:** same for the extraction. **Risk:** low. **Effort:** S-M, compare wall time.

### SpellEffects_h_5x-9. `ShouldConsiderDig` is Treasure Hunt's heuristic in the engine header
- **Where:** H:61070-61120, 51 lines naming Land's Edge, Throes of Chaos and Treasure Hunt.
- **Read:** `GenericProvider` refuses to use it and says why: "it is Treasure Hunt's gate" (`DecisionProviders.cpp:2710`). Its callers are
  `TreasureHuntProvider` (15847) and `FluctuatorProvider` (45647), whose comment says that for that deck it "reduces to its two-land floor".
- **Change:** move the body into `TreasureHuntProvider`; Fluctuator tests `lands_controlled >= 2` directly.
- **Lines:** moves 51. **Play:** same. **Risk:** very low. **Effort:** S.
- **Related, no action needed now:** `ReanimateTargetIndex` (H:60787) picks the biggest creature in the engine. Its comment is right that Fluctuator
  has one legal target; a second deck with Unearth would need a searched choice. Mirri's Guile's order (H:62478) is unsearched too, and
  `docs/design/searched-echo.md:187` already records that no current deck holds it.

### SpellEffects_h_5x-10. Small exact duplicates
- `ScorePutBackCandidate` and `PlanOfPutBackCandidate` (H:62662-62690) build the same `TopDispositionView`. One `PutBackView(...)`. About -10.
- `OppScope` (H:62423-62428) repeats `ScopedLookOwner` (H:61229). The first review named a different copy (`LibraryOwnerScope`, H:62238). Two more scopes
  restore the same variable: `src/ai/AIEngine.cpp:2520`, TS:120346. About -12.
- `ResolveAwakenLand` (H:71327) and `ResolveUntapLandAnimate` (H:71391-71396) both write "becomes a 0/0 Elemental creature with haste". One
  `MakeElementalLand(p)`. Keep each caller's order of counters and types. About -6.
- `HornTakeFoldHolds` (H:63559) looks up every card's definition twice, in `audited` and then for `put_return_src`. Pass the definition. About -4.
- Saga code finds a permanent by number four times (H:65025, 65039, 65068, 65084); `BattlefieldIndexOfNumber`
  (H:64619) is 400 lines above. New sites for the known item. About -15.
- **Play:** same. **Risk:** very low. **Effort:** S in total.

### SpellEffects_h_5x-11. Comments that are wrong or in the wrong place
- H:59570-59572 describes `yield_override`, a parameter of `AddSourceToPool` (H:59601). It sits on `LensBonusCount`, which has no such parameter.
- H:71252: "Protection is not modelled anywhere in the engine". `RemovalOwnTargetLegal`, 45 lines above, tests `protection_from_everything`, as do
  H:15904, 21870 and 25070. H:7865 repeats the claim. Say "only protection from everything, and not here".
- H:64982-64983: "already include counters and any earlier bonus, so this doubles the CURRENT value": see item 1.
- H:71131: "FULL alt-cost Invigorate cast": see item 4.
- H:67392 and 67398: `FireScryWatchers` writes "Galadriel of Lothlorien" into its prompt and reveal text. Use the watcher's own name.
- **Play:** same. **Effort:** S.

---

## Looks dead, is not
- `IsSaturatedCyclingReducer` (H:60985) runs only under `MTG_NO_REDUNDANT_REDUCER`, default off. That lever is an open question to you:
  `docs/design/fluctuator-cast-order-2026-10-14.md:502` and `cast-order-review-2026-10-14.md:207` ("not answered"). Keep it until you decide.
  The comments at H:60968-60984 and TS:50876 read as if it were always on; they should name the lever.

## Checked and healthy
- The land-entry predicates (H:60510-60760): one predicate prices and performs the drop, legality comes before the provider hook, and the controller is explicit.
- Cycling costs (H:60880-60955): mana and life halves are asked and paid by the same pair of functions.
- The look-top queue (H:67300-67370), the Saga queue's re-find by number, and Nissa's pre-tap fold (H:71350-71400) state their reasons and match the code.
- The Forgotten Ancient proof notes (H:68655-68705) are long, but each fold names its premise.

## Coverage
**Not read closely by the first reviewer, in file order (lines):** 59420-59600 (180), 60480-60760 (280, skimmed), 60760-61285 (525), 62420-62690 (270),
63530-63600 (70), 64960-65100 (140), 67260-67430 (170), 68620-68700 (80), 71060-71130 (70, skimmed), 71130-72540 (1,410), 72625-73535 (910).
Total about 4,100.
- **Read in full (first half, about 2,050 lines, plus overlap):** 59405-59690, 60478-61290, 62418-62695, 63525-63604, 64955-65105, 67255-67435,
  68618-68705, 71055-71480.
- **Left to the colleague:** from the free-cast legality test (H:71460) to 72540, and 72625-73535. One thing seen in passing there: Swords' rider
  reads `EffectivePower` (H:72714), the same reader as item 1.
- **Read outside the range only to check a claim:** `EnterLand`, `SacrificeLandAt`, `SacrificePermanentAt`, `FireSagaChapter`, `Library.h`,
  TS:96332-96364, 50180-50212, 91470-91485.
- **Not verified:** anything needing a build, a profile or a game. The first report mentions gaps "where output was cut" without giving lines, so I could not
  cover those. Line savings are estimates.
