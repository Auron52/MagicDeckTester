# SpellEffects.h, second half of what SpellEffects_h_5 did not read: 71400-72540 and 72625-73535

Read-only; nothing built or run. `H` = `src/core/SpellEffects.h`, `TS` = `src/ai/TurnSolver.cpp`, paths relative to the snapshot.
Decklists were read in the `shrines-rb` worktree (`decks/` is not in the snapshot). "Play" is a judgement from reading, not a measurement.

**Overall.** The stretch is mostly healthy. Both worlds call one body for removal, bounce, free cast and hideaway, folds state their premise, and
errors in a plan resolve to nothing instead of to a wrong target. No default-off lever is defined here. No large cut is available: about 80
lines can go. The most useful items are one missed edit (1), one rules slip (2) and one incomplete fold key (3).

---

## A. Behaviour defects

### SpellEffects_h_5y-1. The Aura host key uses two different damage rules in one comparison
- **Where:** `AuraHostKeyCreatureSwing`, H:72955-72963. Without the memo it returns `CombatPowerOf` (72959); with the memo it returns
  `CombatDamageOf` (72961). The comment at 72952 says the memo is byte-identical.
- **Cause:** commit `084db53d0` (Walls, 2026-12-01) changed the memo line to the toughness-aware function and missed the line two above it.
- **Effect when a creature assigns damage by toughness (Assault Formation, Arcades):** the plan ranking (TS:24272, passes the memo) and the
  resolution fallback (`AuraCastHostByRank`, H:73113, no memo) can choose different hosts. Inside one key, the unmodified board (73001, memo) is
  also compared with the gather boards (73021, no memo) in different units. The header above claims the two worlds cannot disagree.
- **Reach today: none.** Walls is the only list with such a card and it has no Aura. It becomes live with the first Aura in such a deck.
- **Change:** `CombatDamageOf` on 72959. **Lines:** 1. **Play:** same for every current deck. **Risk:** very low. **Effort:** S. Add one unit case
  that builds the key with and without the memo on a board with Assault Formation.
- **Same expression with `CombatPowerOf` elsewhere, not examined:** `src/ai/DecisionProviders.cpp`:5601, 33918, 68241. Check each when making this edit.

### SpellEffects_h_5y-2. Swords to Plowshares gives life equal to a power that ignores Equipment, Auras and lords
- **Where:** `ResolveCreatureRemovalAt`, H:72714 (`target.EffectivePower()`), used at 72737-72740.
- **Read:** `Permanent::EffectivePower` (`src/core/Permanent.h`:1114) is printed power, temporary bonus and counters only. The comment at H:72499-72505, in the
  same region, says never to use it for "power", after a claude-play sweep read a 13/13 as a 1/1. The default-target choice was fixed; the lifegain was not.
- **Reach:** autonomous Swords targets only the opponent's creatures (H:6928), which rarely carry bonuses. A human may target an own creature
  (`allow_self_target`), and Angels, White Knights and Martyr Lifegain run Swords, so there the life total can be wrong.
- **Change:** `std::max(0, CombatPowerOf(target, state))`, read before the erase as now. **Lines:** 1. **Play:** autonomous play probably the same; may move where
  the opponent's creature has a static bonus. **Risk:** low. **Effort:** S, with a unit test on an equipped creature.

### SpellEffects_h_5y-3. `RemovalSelfTargetFoldKey` says it holds every permanent field; three state fields are missing
- **Where:** H:72548-72619; the claim is at 72539. I compared it by script with the 82 data members of `Permanent`.
- **Missing:** `temp_indestructible` (Boros Charm), `islandize_target` (Tide Shaper's link to a land), and the Ring group (`ring_bearer`,
  `ring_bearer_controller`, `ring_blocker_sacrifice_pending`). `mana_flex` is also absent, correctly: it is payment scratch. The attack bits are read through `AttacksThisTurn`.
- **Also:** the back-reference scan (72607) tests `paired_with`, `linked_exile_number` and `created_by_number`, not `islandize_target`, so a land named by a Tide Shaper is not marked unique.
- **Why it matters:** three menus rely on it as an exact identity: Path's self-target, Sin's counter harvest (H:72636) and `ProliferateMenu`
  (`src/core/SpellEffects.cpp`:3216). Equal keys hide the second permanent at every budget. The duplicate-legend test at H:12326 already checks the Ring fields, so they were added to some comparisons and not to this one.
- **Reach today:** I found no list that pairs one of these fields with one of the three menus, so this is latent.
- **Change:** add the fields as gated parts, like `oil_counters` at 72588; remove the leftover `add(0)` (72581). Then add the field-coverage test proposed in SpellEffects_h_5-8, which would have caught it.
- **Lines:** about 6. **Play:** same for current decks. **Risk:** very low (a wider key only costs a duplicate option). **Effort:** S.

### SpellEffects_h_5y-4. Remand on a free cast is offered when only one cast is left
- **Where:** `CycleFreeCastRemand`, H:72321, refuses only `casts_remaining_this_turn == 0`. The hit and the Remand are two casts.
- **Read:** the chain version is right: it needs three (H:72341). In the executor `PushFreeCast` takes the last cast (`src/core/EffectHandler.cpp`:1884), then
  `CastAndResolveRemand` only decrements when the count is above zero (`src/ai/ManaPayment.cpp`:10339), so an illegal second cast goes through.
- **Reach today: none.** The budget comes from Irencrag Feat (Dragonstorm, Hinata, Storage Lands, Worldfire); the Remand route needs Unpredictable Cyclone.
- **Change:** `casts_remaining_this_turn >= 0 && < 2`, as in the chain. **Lines:** 1. **Play:** same for current decks. **Risk:** very low. **Effort:** S.

### SpellEffects_h_5y-5. The free-cast legality test does not use the destroy family's own target rule
- **Where:** `FreeCastHasLegalTargets`, H:71831-71890.
- **Read:** (a) Go for the Throat, Doom Blade, Fatal Push and Bloodchief's Thirst fall to `case Targeting::Creature` (71870), which accepts any targetable creature. Their real rule is
  `MillRemovalTargetLegal` (H:71278: nonartifact, nonblack, mana-value cap, planeswalkers). (b) Drown in the Loch always returns false at 71838, because it carries the counter
  parameter, though its destroy mode may have a target. `CastableOnItsOwn` (71495) has the exception; this function does not. The comment at 71261-71265 says every such site reads one predicate.
- **Reach today: none.** The four lists with these cards (Black Drain, Mill and similar) have no free-cast walk.
- **Change:** before line 71838, `if (IsTargetedDestroy(pp)) { return MillRemovalTargetIndex(s, controller, d, 0) >= 0; }`. **Lines:** 1-2. **Play:** same today. **Risk:** very low. **Effort:** S.

### SpellEffects_h_5y-6. Three bounce and removal paths detach Auras but leave them on the battlefield until combat
- **Where:** `ResolveCreatureRemovalAt` (exile route, H:72726-72730), `BounceOpponentNonlandAt` (71601), and the tuck branch (`src/core/EffectHandler.cpp`:1447-1451).
- **Read:** the shared bounce body says the caller must sweep once after its last bounce (H:71544-71547). The Whelming Wave and Hullbreaker callers do (71634, 71761). The two callers of
  `BounceOpponentNonlandAt` (`EffectHandler.cpp`:1421, TS:93473) do not. The delay is disclosed at H:38494-38499, so this is a timing approximation, not a missing rule.
- **Effect:** during that main phase the Aura still counts as an enchantment and is not in the graveyard. Path to Exile in Modern Auras is the list to look at. The sweep at the start of combat repairs it.
- **Change:** call `SweepOrphanedAuras(state)` after the detach in the two removal routes, and in `BounceOpponentNonlandAt`. In `EffectHandler` the loop holds target indices, so sweep after the loop, and do the same in the rollout.
- **Lines:** about 4. **Play:** may move play, only with an Aura on the removed permanent. **Risk:** low-medium (index shift). **Effort:** S.

### SpellEffects_h_5y-7. The pump-then-Swords redirect skips the normal cast bookkeeping
- **Where:** `TryPumpThenSwordsRedirect`, H:71163-71175.
- **Read:** it fires cast triggers and prowess but does not add to `spells_cast_this_turn` or `mv_cast_this_turn`, or use a limited cast. `CastAndResolveRemand` calls exactly this
  "the per-cast block every cast runs" (`src/ai/ManaPayment.cpp`:10334-10339). The comment at H:71131 calls the redirect value-identical to the normal automatic cast, which goes through `apply_one` (TS:96358) and does count.
- **Reach:** both worlds share the body, so they agree. Only a card that counts spells would see it; I did not check Anti-Lifegain for one.
- **Change:** one `NoteSpellCast(state, def)` helper for the hand-written block (ten `++...spells_cast_this_turn` sites: H:20053, 31011, 34496, 34553; `ManaPayment.cpp`:10335, 10406; `EffectHandler.cpp`:1879; `AIEngine.cpp`:8813; TS:91481, 94711), and call it here.
- **Lines:** about -15. **Play:** the extraction is the same; the added call may move play only with a spell counter. **Risk:** low. **Effort:** S-M.

---

## B. Dead code and duplicates

### SpellEffects_h_5y-8. The "destroyed, not exiled" half of `ResolveCreatureRemovalAt` cannot run
- **Where:** H:72716-72721, 72723, 72731, 72735-72736.
- **Read:** I listed all nine `removal` cards in `cards.json`. Swords and Path have `damage` 1 and are exiled. Unexpectedly Absent and Sink into Stupor are handled by their callers. The other five are all
  `IsTargetedDestroy` and return at 72708; the kicked Bloodchief's Thirst built at load (`src/cards/CardDatabase.cpp`:1095-1101) is too. So nothing reaches the later code with `damage <= 0`. It was the old destroy branch, replaced on 2026-12-04. Unit tests reach the function only with cards that return early.
- **Change:** delete `unearth_exile`, the graveyard line and the death-damage call; exile unconditionally. Give "exile" its own parameter instead of `damage > 0`, which currently means "exile" for removal cards. At minimum, abort if a removal card is neither exile nor targeted destroy, so a new card cannot be exiled silently.
- **Lines:** about -10. **Play:** same. **Risk:** low. **Effort:** S.

### SpellEffects_h_5y-9. One "reveal until" walk is written six times
- **Where:** in this stretch `WalkExileUntilSharedType` (71957), `RevealNonlandMvAndBottomRandom` (72219), `RevealNonlandMvAndBottomChosen` (72241); earlier `WalkExileUntilNonland` (16284), `WalkCascadeExile` (16307), `WalkRevealUntilNonland` (16338). Two more are inline: TS:93305 and `EffectHandler.cpp`:1644.
- **Read:** all draw from the top, look up the definition, test, and keep the rest. 72224-72232 and 72246-72254 are the same nine lines, twice.
- **Change:** `template <class Stop> WalkTop(Player&, Stop, std::vector<Card>& rest)` returning the hit. Each caller keeps its own rule for where the rest goes, which is the real difference.
- **Lines:** about -45. **Play:** same. **Risk:** low. **Effort:** S. Start with the two burn functions.

### SpellEffects_h_5y-10. Smaller duplicates
- **Animate a land:** `ResolveAwakenLand` (71332-71338) and `ResolveUntapLandAnimate` (71389-71397) both add the type, set 0/0, add Elemental, add keywords, add counters. One `AnimateLandAsElemental(p, keywords)`; keep the order of counters each has now. About -8.
- **Watcher scans:** `DiscardScryTriggers` (72423), `DiscardScryTriggersAllOne` (72436) and the lambda at 72480 walk the same permanents with the same test. One function returning the scry amounts serves all three, removes the pointers held into the battlefield across `ScryTop`, and lets the unused `n` in the unpinned branch go. About -20.
- **Attached-Aura walks:** 73042-73054 and 73062-73074 in `AuraHostBoardKey` are the same nested loop with a different score. About -10.
- **Mana sum:** 72356-72358 writes out `AddManaCost`, which is declared at H:8949 and which the executor uses to charge the same two costs (`src/ai/AIEngine.cpp`:7234). Using it keeps offer and payment equal if that function later learns hybrid pips.
- **Lines:** about -40 in total. **Play:** same. **Risk:** very low. **Effort:** S.

### SpellEffects_h_5y-11. The ripple "take cap" is no longer searched, but is still carried through the search
- **Where:** `StampRippleScript` H:73472-73497, `RippleTakeDecision` 73612-73617; the field on `Action` and the recorded cast (`src/ai/TurnSolver.h`:1017, 1336, 1406), the key at TS:26460, the field list at TS:16638, TS:48428, `src/ai/AIEngine.cpp`:8861.
- **Read:** the header says -1 is the only value the enumerator emits (H:73256; TS:48351). The user pruned the Apostle decline on 2026-11-03. The upkeep twin does still set it (H:73817, 73822), so "only ever hand-built" is not exact.
- **Change:** drop it from `Action`, the record, the key and the stamp; keep `RippleScript::take_cap` for the upkeep twin. The hand-built cases in `test_shadowborn_int3.cpp` (for example line 267) must set the script directly.
- **Lines:** about -15. **Play:** same. **Risk:** low; removing a field from the key changes its text, not its classes. **Effort:** S.
- **For information, not a deletion:** Shadowborn Apostle is the only list with ripple and its provider fixes every answer, so the reveal, decline, tutor and victim menus (H:73282-73300, 73579-73586, 73637-73640, 73666-73674 and most of `EmitRipplePins`) run only in the `MTG_UNPRUNED` audit and in tests (TS:48230-48235 says so). They are the engine's complete form of the choice. Keep them unless you decide that audit is no longer needed.

---

## C. Inefficiency

### SpellEffects_h_5y-12. Card names are copied for a log that the search never writes
- **Where:** `WalkExileUntilSharedType` H:71964-71965 (every Cyclone walk), `RippleResolveTrigger` H:73754-73776 (every ripple trigger).
- **Read:** both build name and number vectors each time. `EmitReveal` drops them when no logger or sink is set (`src/core/GameLogger.cpp`:542), which is the case in search. "Shadowborn Apostle" and most names here are longer than 15 characters, so each copy allocates. The neighbour `EmitBottomedBurnReveal` (72206) shows the right form.
- **Other calls with no visible guard within 30 lines (script count, not opened one by one):** H:32262; `EffectHandler.cpp`:2442, 2515, 2594; TS:91537, 91604, 91638, 91712, 93318. I read TS:91604 and 93318: no guard there.
- **Change:** build them only when `RevealVisible()`. In the Cyclone walk also when `g_play_free_cast_chooser` is set, because the human prompt reads the names (TS:94799).
- **Lines:** about 10. **Play:** same. **Risk:** very low. **Effort:** S. Gain unmeasured; it can only show in Cyclone, Shadowborn, Breaching Dragonstorm and Treasure Hunt.

### SpellEffects_h_5y-13. New sites of known patterns
- **Find a permanent by number (merged refactor list, about 118 loops):** H:71215, 71303, 71315, 71367, 71630, 71758, 71784, 71819, 72093, 72148, 72160, 72283, 73047, 73067.
- **Front erase of the library in a loop (SpellEffects_h_5-18):** H:72072-72073 (hideaway), 72475.
- **Card names in engine code (SpellEffects_h_5-19):** log labels only, so harmless to play: "Nissa +1" 71401, "Nissa -8 Forest search" 71439, "Calibrated Blast" 72233, "Kaboom!" 72255 and 72261, "Curator of Mysteries (scry 1)" 72472. Pass the source's name.
- **Event sink tested without the speculation test (SpellEffects_h_5-11):** H:73175.
- **Card edited on the battlefield keeps its edits elsewhere:** the comments at H:71324 and 71360 say an awakened or Nissa-animated land is a plain land in every other zone. `RevealedCard` (H:5961) returns the edited card for these, as its own comment admits for Figure of Destiny. Neither list (Extra Turns, Hydras) has an obvious way to bounce such a land, so fix it with that recorded item.

---

## D. Comments

### SpellEffects_h_5y-14. Comments attached to the wrong code or out of date
- H:71460-71483, the full rules text for `FreeCastHasLegalTargets`, sits 370 lines above it (71831), on top of the Remand section. Move it.
- H:71179-71194 describes `ResolveCreatureRemovalAt`, which is 1,500 lines below (72689, "see the block above"). Move it.
- H:71252 "Protection is not modelled anywhere in the engine": `protection_from_everything` is tested at 71208 and `SpellTargetBlockedByProtection` exists at 22305. State instead that this function leaves protection to the caller. (The copy at 7865 is reported elsewhere.)
- H:71492-71494 lists direct readers of `CastableOnItsOwn`; since Black Drain they all go through `CastableOnItsOwnHere` (TS:20729).
- H:72200-72202 describes `RevealNonlandMvAndBottomRandom` but sits on the log helper above it.
- H:72538 "(CollectActions)" names one user of the fold key; there are three (finding 3).
- H:72952 "byte-identical": false until finding 1 is fixed. H:73256: see finding 11.
- `MillRemovalTargetLegal` and `MillRemovalTargetIndex` serve every targeted destroy spell, not Mill. Rename to `TargetedDestroyLegal` and `TargetedDestroyIndex`.
- **Play:** none. **Effort:** S. Do these with the next edit in this file, since any edit here makes other sessions rebuild.

---

## Healthy, leave alone
`BounceTriggerLegal` to `DrainPendingEtbBounces` (71696-71829); `BottomInRandomOrder` (71983); hideaway (72010-72167); `CounterHarvestSubsets` (72628, no truncation); `TapPainSourcesIfUseful` (72783, with its searched pin); the Aura key's tie order, apart from finding 1; the F1/F2 ripple argument.
Kaboom!'s bottom order is reveal order in autonomous play, disclosed in `docs/design/analysis-CMC Burn.md`:19.

## Suggested order
1. Findings 1, 3, 4, 5 and 8 in one small commit with unit tests: no current deck should move.
2. Finding 12, then 9 and 10.
3. Findings 2, 6 and 7 as separate play changes.
4. Finding 11 with other Shadowborn work; 14 along with any of these.

## Coverage
- **How I split it.** The earlier report's unread or skimmed stretches are, in order: 59420-59600, 60488-61285, 62420-62690, 63530-63600, 64960-65100, 67260-67430, 68620-68700, 71060-72540, 72625-73535, about 4,100 lines. The second half by count starts near 71400.
- **Read in full:** 71060-73845. That includes 71060-71400 (the colleague's side of the line), 72540-72625 and 73535-73845, which the earlier reviewer had read; findings 3, 7, 11 and 12 touch those.
- **Read for context only:** the callers named above in `TurnSolver.cpp`, `AIEngine.cpp`, `EffectHandler.cpp` and `ManaPayment.cpp`.
- **Not done:** nothing was run, so no gain or play effect is measured. "Reach today: none" rests on decklist names matched to `cards.json` parameters. The three provider lines in finding 1 and the unguarded call sites in finding 12 beyond TS:91604 and 93318 were not opened.
