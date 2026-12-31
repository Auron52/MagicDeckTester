# SpellEffects.h 14770-29538: the stretches the first reviewer skipped, first half

Read-only review of the snapshot; nothing was built or run. Line numbers are `src/core/SpellEffects.h` unless another file is named (TS = `src/ai/TurnSolver.cpp`).
Deck names come from the current `decks/` folder, archived lists skipped. "Same play" is from reading, still to be proven by smoke.

**Overall.** About 3,810 lines read: opponent-damage policies, equipment, fixed-burn targeting, copy effects, reveal walks, graveyard abilities.
They are in better shape than the big functions around them. I found no dead function, and no wrong play that I can show in a shipped deck.
The value is in one unsearched choice (1), two loops that every deck pays for (2, 3), drifted copies (4, 5, 7) and comments that sit above the wrong function (8).

## A. Most valuable

### SpellEffects_h_2x-1. Aether Vial puts Phantasmal Image without searching what it copies (completeness)
- **Evidence.** Casting Phantasmal Image makes one plan per creature it could copy, plus a decline (TS 53974-54005). The Aether Vial put calls
  `ChooseCopyEntrantIndex(state, active, 0, *copt)` (TS 89047) with the literal 0, "no pin". The helper then takes the front of the provider's list (16545-16556).
- `MerfolkProvider::CopyCreatureCandidates` (`DecisionProviders.cpp` 39361) only orders that list; its comment says "Every target remains search-visible". That holds
  for the cast, not for the Vial. `docs/design/analysis-Merfolk.md:90` records the behaviour: "automatic play uses the Merfolk lord preference". Merfolk runs both cards.
- **Why it matters.** Project rule: a host that takes a provider's top candidate because it did not branch is a greedy pick, and no budget can find the other copies
  (copying the second lord, or declining).
- **Change.** Carry the copy target on the Vial action and pass it at TS 89047 and in the executor's Vial put. Emit one Vial variant per candidate, in the provider's order.
  About 30 lines. **May move play** (Merfolk). Risk low-medium. Effort M.
- **Related, smaller.** With pin 0 and no provider list, the fallback is "highest power" (16538-16544), written in the engine. Sakashima's Protege uses it for a source cast earlier
  in the same plan. Breaching Dragonstorm has no power, so the fallback never prefers it over a creature. The re-solve after a breakpoint can still find that line
  (TS 94666 describes one). Move the fallback into the base provider with item 1.

### SpellEffects_h_2x-2. Every creature death pays for Athreos (inefficiency)
- **Evidence.** `OnCreatureDies` ends in `ResolveAthreosDeath` on both exits (19876, 19955). For a nontoken creature it always searches up to two graveyards (19363-19368), then
  looks up every permanent on the board (19391-19395). There is no deck flag. Only Gods and Accomplished Alchemist run an Athreos.
- **Change.** Add `deck_has_athreos`, stamped with the other flags in `GoldFishRunner.cpp` (default true, and `garth ||` like its neighbours at 2447-2450). Keep the coin-mark erase
  ahead of the test, or test `athreos_coin_ids.empty()` as well. Return before the searches when the flag is clear. The Exile twin (19419) already leaves early on an empty mark list.
- About 8 lines. Same play. Risk low. Effort S. The gain is unmeasured; it should show most where many creatures die in rollouts.

### SpellEffects_h_2x-3. "Is metalcraft on?" is asked of the whole board for every equip price (inefficiency)
- **Evidence.** `EquipCostGenericNow` (21338) starts with `MetalcraftEquipZeroLive` (21292), a full board walk with a card lookup per permanent. Only Puresteel Paladin (Kitty Equipment) can make it true.
  The neighbours `deck_has_reconfigure` and `deck_has_first_equip_waiver` are gated; this is not. The cost is asked at nine places in `TurnSolver.cpp` (8587, 56732, 57000, 57009, 57395, 57485,
  57540, 57565, 57621), several of them once per equipment and host, one pair (57000 / 57009) inside a pairwise loop. Ten decks run Lightning Greaves alone.
- **Change.** Add `deck_has_metalcraft_equip` and test it first in `MetalcraftEquipZeroLive`. For Kitty Equipment, compute the answer once per enumeration and pass it in.
- About 8 lines for the flag. Same play. Risk low. Effort S. Unmeasured.
- **Same shape, smaller:** `AttachSpellCastLegal` (21884) tries every permanent as the Equipment and rescans the board in each pair, so it is cubic. Skip non-Equipment in the outer loop (Magnetic Theft only).
  `ActiveHornCount` and `UntappedHowlingMineCount` (16660, 16698) scan per land played and per draw step for every deck; only Extra Turns has the cards.

### SpellEffects_h_2x-4. The Dragonstorm bounce is an old copy of the shared bounce (refactor, latent rules gap)
- **Evidence.** `DrainPendingSelfBounces` (16408-16436) returns the permanent by hand. `ReturnPermanentToOwnersHand` (71553-71601) does the same job and also reverts a copy to its printed card, stops a token
  going to hand, detaches Equipment and Auras, fires leave triggers and refreshes devotion, types and reconfigure. The comment at 16403-16407 says a copied card returns as the wrong card; `copy_printed_name`
  has since been added and the shared helper uses it, so that gap is already solved there.
- **Reach.** Latent: the only deck with the card, Breaching Dragonstorm, has no Dragon.
- **Change.** Find the slot by number and controller, then call the shared helper. Pass an empty source name and keep this site's own event text. About -12 lines and a 5-line comment.
  No play change today. Risk low (`test_breaching_clauses.cpp` covers it). Effort S.

### SpellEffects_h_2x-5. Grim Lavamancer may target a creature with shroud or hexproof (bug, human play)
- **Evidence.** The action list accepts any creature or planeswalker (TS 58571-58573), and so does the check before payment (22890-22896). Neither asks `BurnPermanentTargetLegal` (22315), the predicate the fixed-burn code
  uses. `DealPermanentAbilityDamage` (22258-22281) does not check either.
- **Reach.** In autonomous play both decks (1 Drop Burn, Midrange Burn) restrict the ping to the opponent, so only the viewer and unpruned audits reach it, and only against such a creature.
- **Also here.** The viewer prompt always preselects the opponent (22858), ignoring the target the plan carried.
- **Change.** Use `BurnPermanentTargetLegal` at both places, and build the default from `target` as `DealPermanentAbilityDamage` does (22227-22233). About 6 lines. No autonomous change. Risk low. Effort S.

## B. Structure and correctness traps

### SpellEffects_h_2x-6. `AttachHostClassKey` forgets state, and one caller relies on it alone (fold key)
- **Evidence.** The key (21923-21942) holds name, can-attack, tapped, five temporary flags, power/toughness bonuses, counters and worn gear. It omits `damage`, `temp_indestructible`, `exile_at_end`, `sac_at_end_step`,
  `destroy_at_end_if_attacked`, `is_animated`, `is_token`, `chosen_subtype_id`, `copy_printed_name`, `paired_with` and `ring_bearer`; worn gear is listed without its tapped state.
- The equip fold does not trust it: `EquipHostFoldKey` (TS 30543) adds `RemovalSelfTargetFoldKey`, the content hash and damage. Raubahn's attack attach uses the bare key for a searched list
  (`SpellEffects.cpp` 2361 and 2369), so two attackers that differ only in a missing field become one option. The Magnetic Theft use (TS 47375) folds in human play only.
- **Reach.** Only Colossus Hammer runs Raubahn. I did not find a board in that list where a missing field matters.
- **Change.** Append `RemovalSelfTargetFoldKey` in the Raubahn caller, as the equip fold does. That key also names attachments, so it may split a few classes that fold today: more options, never fewer. About 3 lines.
  Risk low. Effort S.

### SpellEffects_h_2x-7. Near-duplicate blocks

| Blocks | What differs | Change |
|---|---|---|
| `DrawForPlayedLand` 16673-16696 and `DrawHowlingMineCards` 16713-16736 | nothing: 24 identical lines | one `DrawTriggeredCards(state, player, n, logger)`; -24 lines |
| `ResolveVexingDevilEtb` 18538-18568 and `ResolveDamageInsteadOfDraw` 18626-18650 | event words; the Devil also excludes itself and is sacrificed. The Devil rewrites the threshold (18530) that `BrowbeatTakeThreshold` (18605) already gives | share the threshold and a "take the damage and log it" helper; -15 |
| Damage to a permanent: 22258-22281 and the damage-event version 8718-8738 | shroud/hexproof test, how a dead walker leaves | one `DamagePermanent(...)` that reports whether it died; -15 |
| `CountControlledSwamps` 20312 and `CountControlledLandsWithSubtype` 19114 | nothing but the literal "Swamp" | call the general one; -6 |
| Three reveal walks: 16285, 16308, 16338 | where the misses go, and cascade's value limit | one walk with a stop test that returns the misses; -25. Keep the bottoming order |
| `CanAttachEquip` 21478 and the checks in `ApplyEquip` 21757-21785 | nothing | `ApplyEquip` calls the predicate first. The comment at 21470 already promises "one predicate"; -15 |
| Two board prompts in `ResolveAttachTargetEquipment` 22035-22052 and 22054-22072 | the label and the legality test | one local lambda; -12 |

About -110 lines. Same play. Risk low; each row stands alone. Effort S each, M together.

### SpellEffects_h_2x-8. Function comments that now sit above a different function (style)
New functions were inserted between a comment and the code it describes. In file order:

| Comment | Describes | Now sits above |
|---|---|---|
| 15866-15872 | `FireOwnEtbTriggers` (18661) and its `chosen_tutor` | `PerformMuxusReveal` declaration |
| 16264-16275 | `FireOwnEtbTriggersBody` (16814) | the Breaching Dragonstorm walks |
| 19345-19350 | the `dwatch` argument of `OnCreatureDies` (19673) | `ResolveAthreosDeath`, which has no such argument |
| 20149-20158 | `ApplyLoyaltyAbility` (20333) | `LoyaltyAbilityText` |
| 21234-21238 | `ApplyEquip` (21753) | `CountControlledArtifacts` |
| 21253-21258 | `EquipCostGenericNow` (21338) | `EquipTargetColorCount` |
| 21379-21389 | `StoriedWaivedCost` (21416) | `FirstEquipWaiverOnBattlefield` |
| 21644-21675 | `RefreshReconfigureCreatures` (21697) | `RefreshOppLifeHaste` |
| 22121-22128 | `ApplyGraveyardExileAbility` (22923) | `ApplyGraveyardExileGrow` |

- **Outdated content.** 20153 says nothing but a loyalty cost ever kills a walker; `DealPermanentAbilityDamage` can (22262-22273). 20156 and 20157 still call Oko's Elk an auto-pick and a searched choice in
  consecutive sentences. 22134-22135 says nothing reads exile, while Scepter, Athreos and Cavern code do (16809, 19441, 15007).
- `SacrificePermanentAt` is forward-declared twice (18521, 21468); drop the second.
- **Change.** Move nine blocks and fix three. About 75 comment lines move. No play change. Effort S.

### SpellEffects_h_2x-9. Deathrite Shaman exiles the first matching card, without a choice
- **Evidence.** `ApplyGraveyardExileAbility` (22941-22965) takes the oldest instant or sorcery (or creature) and calls it "fungible" (22126). The action carries no card (TS 58601-58664). Scavenging Ooze, for the same kind of
  cost, is searched by name (22133).
- **Today.** In the only deck, Five Colour, the drain is safe: Unite the Coalition is its only instant or sorcery. The life mode is human-only (TS 58646-58648) and there the choice is real: exiling Progenitus or Cosmic Spider-Man
  decides what Jared Carthalion's -6 can return. The viewer never asks.
- **Change.** Prompt for the card in human play through the existing graveyard chooser when the matches have different names. If a deck adds a second instant or sorcery, put the name on the action as Ooze does.
  About 15 lines. No autonomous change. Old saved games may meet a new prompt, so the default must be today's pick. Effort S-M.

### SpellEffects_h_2x-10. Opponent spawns are recognised by a bare number and a name suffix
- 22512: `p.card.m_number < 500000 || !name.ends_with(" Creature")`. The number is `GameState::kFirstOppSpawnNumber` (`GameState.h:548`). The suffix decides whether the passive-target prune runs, so renaming a spawn silently turns the
  prune off. It also copies the name into a `std::string` for each creature.
- **Change.** Use the constant, and put the "plain spawned body" test in one predicate beside it. 4 lines. Same play. Risk low. Effort S.

## C. Small items (effort S each)

### SpellEffects_h_2x-11. A walker killed by damage takes a shorter path than one killed by its cost
22267-22271 pushes to `players[owner].graveyard` and erases. The loyalty-cost path (21163-21177) uses `CardOwnersGraveyard`, the unearth replacement, pending death damage and three refreshes. Devotion is not refreshed on the damage
path. A walker that is also a creature (Gideon animated) loses loyalty but takes no marked damage (22262 returns first; CR 120.3 asks for both). Reach: our own burn at our own walker, which the burn decks prune. New site for the shared leave helper
(merged-refactor item 5).

### SpellEffects_h_2x-12. The Vexing Devil message can state the wrong reason (viewer)
The decision counts staged cards (`HeldCardCount`, 18529), but the message tests `hand.empty()` (18550). With only a staged card held, it says "with our hand empty -- it would be lethal". Use the same `holding` value, as Browbeat does (18634).

### SpellEffects_h_2x-13. `ScepterImprintedCard` copies a whole card to answer yes or no
16806 returns `std::optional<Card>` by value. 48526 and 68805 use only `.has_value()`; the TS callers at 47100 and 124979 run in enumeration. Return `const Card*`, and let 49383, 72045 and 72121 copy where exile is changed afterwards.
About 12 lines. Same play. Risk low: check each caller that erases from exile.

### SpellEffects_h_2x-14. More sites of known patterns
- Event guard without the speculation test (SpellEffects_h_2-16): 16421, 16480 (both already listed for the region); no new site in these stretches.
- Hand-written leave code (SpellEffects_h_2-3): 16428-16431, 22269-22270, 23097-23117 (Haunted Fengraf's sacrifice, though `SacrificePermanentAt` exists and the branch above, 23059, uses it).
- Exiled cards dropped instead of moved to `state.exile`: 22147 (Ooze) and 22947 (Deathrite); `ApplyGraveyardDamageAbility` (22904) does move them. Card totals are off by one each time. No current reader cares.
- `MTG_ETB_COLOR_STATS` (16586-16610, writers 16934 and 65230): named only in `analysis-Snow.md`; it answered its question. About 28 lines if diagnostics are being cleared.

## Healthy, leave alone
Counter harvest (14815-14989), Cavern type choice (14991-15052), devotion (16076-16182), type statics (16184-16262), the opponent-damage policies (18453-18652; they follow recorded USER rulings), the random graveyard pick (22991-23025),
fixed-burn pins (22285-22711) and `FreeAttachableEquipment` (21544-21642; its shroud test is in its caller at TS 57675).
I checked that `DealEachOpponentAbilityDamage` marks "dealt damage this turn": it does, through `RecordNoncombatDamageToPlayer` (8656).

## Suggested order
1. 8, 10, 12 and the exact rows of 7: small, same play.
2. 2 and 3 together: both add deck flags. Measure units and time once.
3. 4 and 11 with the shared leave helper. 5 and 9 with other viewer work.
4. 1 as its own play change, tested on Merfolk.

## Coverage
- **Skipped by the first reviewer:** 7,632 lines in 24 stretches. First half taken here, about 3,820 lines.
- **Read in full:** 14770-15053, 15865-16813, 18452-18788, 19109-19167, 19344-19548, 19957-19970, 20148-20332, 21232-22721, 22823-23122.
- **Left to my colleague:** 23123-23439 and the later stretches (24105, 24269, 24736, 24936, 25575, 25604, 25755, 26320, 26566, 26692, 27142, 29035, 29359 onward).
- **Not done:** no timing, no history lookups, no replay of a line. The executor's own Aether Vial code was not read for finding 1; its behaviour is taken from the comment at TS 89043 and the Merfolk document.
