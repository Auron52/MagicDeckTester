# SpellEffects.h 14770-29538: second half of the stretches the first review did not read

Read-only. Nothing built or run. Lines are `src/core/SpellEffects.h` unless another file is named. Decklists were checked in
`shrines-rb/decks` (current lists only). "Same play" means expected from reading, still to be shown by smoke.

**Overall.** This half (22,823 on: graveyard abilities, Prophets, cast triggers, optional destroy, Parallax Wave, devour, reveal and
put, Lodge, discard, madness, pump liveness) is mostly healthy. I found no dead function beyond the known `OilCountersOn`, and no
never-enabled branch. The two findings that matter for play are searched decisions that stop short (1, 2). The rest is one viewer
text bug, small rule gaps no shipped list reaches, and repeated blocks.

## A. Worth doing first

### SpellEffects_h_2y-1. A second attacking Surtland Flinger is never searched, and it never declines (bug, no-greedy rule)
- **Read.** `FireAttackSacFlingImpl` clears the pin on the first fling (27406). A second source then reads -1 and takes
  `cands.front()` (27430). The plan axis fans one source only: `TurnSolver.cpp:119125` breaks at the first Flinger, and 119220 stores one card number.
- **Effect.** With two Flingers attacking, the second one always sacrifices the top-ranked body, even when its net damage is 0
  (`net = dmg - pw` for an attacking non-Giant, 27326). No budget can find "decline" or another victim. The pin follows attack order,
  so the search cannot choose which Flinger gets the free choice either.
- **Reach.** Giants holds two copies. `TurnSolver.cpp:119112` says this is "NOT covered (disclosed)", and names the no-greedy rule
  as the reason the first Flinger was fixed. I did not count how often two attack together.
- **Change.** Copy the Prophets shape in the same state: `scripted_prophets_sac` is a vector with a cursor (24384-24390). Make the fling
  pin a vector, one entry per declared Flinger in attack order, and fan the second entry only on plans where two can attack. The first victim may
  be the second Flinger, so an entry whose source has gone must be skipped, not consumed by the next one.
- **Touches** `GameState.h:2127`, the folds that read it (`Dominance.h:1145`, `DecisionProviders.cpp:58257`, `TurnSolver.cpp` 36815, 131537,
  131761, 138136, 140155), the pin writers and about 80 lines in all. **May move play** in Giants. Risk medium. Effort M.

### SpellEffects_h_2y-2. The Prophets sacrifice order is a heuristic in core, keyed on card names, with ties and one unlisted card (refactor, and a question)
- **Read.** `ProphetsSacrificePriority` (24334-24346) compares eight card names. `ResolveProphetsCombatDamage` (24374) applies it behind a
  global switch, for any deck. `MerfolkTurnsProvider::ProphetsSacrificeHeuristicEnabled` only returns that same switch, so the provider owns nothing.
- **Ties.** Rishadan Dockhand and Tidal Warrior both rank 10. Seahunter (4 copies) is not listed and falls to the default 35. Ties go to
  battlefield order. This is the shape the 2026-12-26 rule forbids ("one item per line", no ties, no unlisted cards).
- **Not an orphan.** With the switch on, `TurnSolver.cpp:125943` skips the victim fan, so this order IS the decision.
- **Change.** Move it to a provider method, `ProphetsVictimOrder(state, legal)`, with a distinct rank for every Merfolk in the list and a
  unit test that says so. The existing test is `test_merfolk_turns.cpp:1236`. Moving it is the same play; breaking the ties may move play.
- **Question for the USER:** is this your order? I found no design document that states it (`analysis-Merfolk-Turns.md` does not). A
  full draft to react to, sacrifice first to last: token, Tidal Warrior, Rishadan Dockhand, Silvergill Douser, Stonybrook Banneret,
  Seahunter, Merfolk Sovereign, Svyelun, Emperor Mihail II, Wanderwine Prophets. It keeps today's ranks and only splits the tie.
- About 30 lines. Risk low. Effort S.

### SpellEffects_h_2y-3. Turntimber Symbiosis shows garbled arrows in the viewer (bug, text only)
- **Checked in the bytes.** 27877 and 27878 hold a doubly encoded arrow (`C3 A2 C2 86 C2 92`) before "battlefield" and "bottom of library".
  Every neighbour writes `\xE2\x86\x92`, for example 27718. It is the only such place in this header; the one other in `src` is
  `TurnSolver.cpp:167716`, already reported as TurnSolver_cpp_12x-11.
- **Also:** 27880 prints the fixed text "Turntimber Symbiosis (look)" although the function receives `source_name`.
- **Change.** Three string edits. No play change. Fix with the TurnSolver one, and add a check that rejects the byte pair `C3 A2` in `src`. Effort S.

### SpellEffects_h_2y-4. `ApplyGraveyardReturnAbility` pays the same sacrifice cost three ways (bug, latent)
| Branch | Lines | Sacrifice watchers and the "a permanent left" flag | Attachments cleared | Re-finds the card |
|---|---|---|---|---|
| Earthquake Dragon land | 23040-23071 | yes, through `SacrificePermanentAt` | yes | yes |
| At random (Haunted Fengraf) | 23094-23140 | yes, by hand | yes, by hand | not needed |
| Named (Haven of the Spirit Dragon) | 23162-23178 | **no** | **no** | yes |

- The comment at 23089 says a sacrifice cost is a sacrifice (CR 701.17), but only two branches do it. Haven is in Dragons, which has no reader
  of either fact today, so this is latent.
- 23066 also tests only `g_play_event_sink`, not `!g_tap_speculating`, and prints the caller's `target_name` instead of the card's own name.
- **Change.** Call `SacrificePermanentAt` in all three. The first branch already uses it for a land. Unearth is handled there too.
- About -35 lines. Same play for current lists. Risk low. Effort S.

## B. Structure

### SpellEffects_h_2y-5. One helper for "fold the targets into classes, then order them" (refactor)
- **Full form, twice:** 25107-25150 (`CastTriggerTargetClasses`) and 25629-25656 (`DestroyUpToArtEnchOptions`). Both build classes and keys,
  collect the first member of each, ask the provider, then rebuild the list and keep it only if the size matches.
- **Short form, one member per class, five times:** 14263-14279, 26604-26618, 45330-45344, 65403-65417, 71701-71716.
- **Change.** `FoldTargets(state, legal, key_fn)` returning classes, and `OrderClasses(classes, provider_call)`. The short form is the first
  member of each class.
- **Keep as options:** which key (`LandfallTargetFoldKey` or the one that adds the controller), `mix_doom`, and "never fold the source"
  (26612). `TurnSolver.cpp` has more `LandfallTargetLinks` callers (54388, 60305, 60410, 60639, 66019, 120867, 125389); I did not read those.
- About -70 lines here. Same play. Risk low. Effort M.

### SpellEffects_h_2y-6. `DiscardDamageTargetClasses` is a separate, hand-made fold (refactor, small)
- 28582-28605 compares whole `Permanent` objects with a zeroed card number, instead of the shared key. It walks the board once per candidate
  to look for attachments (28593) and copies each `Permanent`.
- It does not test `paired_with` from the other side, which `LandfallTargetLinks` does. No Shrines card pairs, so there is no wrong fold today.
- Its stated dominance, "losing our own never gains" (28580), is false for a creature whose death pays. That is also latent in Shrines.
- `DiscardDamageLive` (28622) builds the full target list only to test that it is not empty.
- **Change.** Use the shared key plus the extra "cannot attack" rule; add an early-exit test for "any target". -10 lines. Risk low. Effort S.

### SpellEffects_h_2y-7. Four identical pin parsers (refactor)
- 16744 ("VF"), 25768 ("DA"), 26356 ("OR") and 69546 ("AX") are the same ten lines with another two-letter prefix. 25682 ("FV") is the
  same with commas. 28609 uses `atoi` after "@@".
- **Change.** `int PinNumber(std::string_view pin, std::string_view prefix)`; each named function becomes one line. Keep "ORN", which must still read as 0.
- About -35 lines. Same play. Risk low. Effort S.

### SpellEffects_h_2y-8. Five control changes that clear different fields (refactor; one is a small gap)

| Site | Ring fields | `skip_next_untap` | Attack-member flag |
|---|---|---|---|
| Bolas -2, 21061 | yes | no | yes |
| Expropriate, 26100 | **no** | **no** | yes |
| Captivating Vampire, 50301 | yes | no | yes |
| `GainControlOfPermanent`, 64577 | yes | yes | yes |
| `ChangeControlOfPermanent`, 64598 | yes | yes | yes |

- The comment at 64574 explains why `skip_next_untap` must be cleared: it would otherwise freeze the permanent in our untap step.
- **Change.** One silent `SetController(state, permanent, who)` that clears all three. Each caller keeps its own untap, event text and
  summoning-sickness rule; `ChangeControlOfPermanent` marks sickness only for the active player on purpose.
- About -15 lines. Same play while no opponent permanent carries those fields. Risk low. Effort S.

### SpellEffects_h_2y-9. Creature puts end differently (refactor)
- `PutCreatureCardOntoBattlefield` (20279) finishes with the legend rule and a zero-toughness sweep. `ApplyRevealTopDeploy` (27720-27733) and
  `PerformLookTopPutCreature` (27885-27906) build the same `Permanent` by hand and do neither. `PutCardOntoBattlefield` (18789) also does neither.
- The end-of-turn check (`GameEngine.cpp:1813`, `TurnSolver.cpp:99345`) catches a duplicate legend later. Stompy Surprise has one legendary
  creature, in one copy, so nothing moves today.
- **Change.** Split "build, push, fire the enter triggers" into one function with a small options struct (counters, tapped, counter bonus,
  pinned enter choice), and let the two functions above call it. Keep `kEtbKxHeuristic` for them; 20305 passes no such value.
- About -25 lines. Risk low. Effort S to M. This is a small first step towards one enter helper for the 20 or so hand-built entrants in the header.

## C. Small rule gaps and hot-path text

### SpellEffects_h_2y-10. Devour fires the sacrifice watchers once for any number of victims (bug, latent)
- `ApplyDevourAsEnters` calls `FireSacrificeWatchers` once (27658). The contract at 18715 says "ONCE PER SACRIFICED PERMANENT". The
  shared destroy code does loop (25489, 25493).
- It also erases victims (27638) without clearing `equipped_to` or `aura_attached_to` on what was attached.
- Only Mycoloth has devour and only Fungus plays it; Slaughter-Priest is only in Minotaur. Latent.
- **Change.** Loop the call and detach. 6 lines. Same play today. Effort S. Do it with the shared "permanent leaves" helper.

### SpellEffects_h_2y-11. Grim Lavamancer's target test ignores shroud and hexproof (bug, viewer only in practice)
- 22894 accepts any creature or planeswalker, and the enumerator does the same (`TurnSolver.cpp:58571`). `BurnPermanentTargetLegal` (22315)
  is the right test and is used by the X burn at 22829.
- Autonomous play in both burn decks is limited to the opponent's face by the provider, so only a person can meet this.
- **Change.** Call that function at both places. 2 lines. Effort S.

### SpellEffects_h_2y-12. `SacOutletEatHasValue` claims to be complete and is not (bug, latent)
- 29465-29470 says a missed death effect "is the only error that could hide a line, so every death-side mechanism ... is admitted".
- `OnCreatureDies` and `FireLeavesBattlefieldTriggers` also read these, which it does not test: `dies_trigger_copy_self_token`,
  `dies_return_as_noncreature_enchantment`, `dies_put_counters_on_own_creature_shuffle_self`, `dies_to_library_position`,
  `ltb_damage_any`, `ltb_controller_loses_life`, `ltb_exiled_owner_illusion_token`, `graveyard_replace_shuffle_library`.
  `DeathOfWouldPay` (29427) has the same gap for the `dies_` ones.
- The only sacrifice-for-mana outlets are Skirk Prospector (Goblins) and Utopia Mycon (Fungus). Neither deck has such a card, so nothing is hidden today.
- The "does its death pay" test is written out three times: 29427, 29518 and 29540.
- **Change.** One `DeathPaysItself(const CardParams&)` used by all three, plus a unit test over cards.json that lists every `dies_` and
  `ltb_` parameter and fails on one the function does not know. +15 / -15 lines. Same play. Effort S.

### SpellEffects_h_2y-13. The upkeep Call of the Wild test undercounts what activating buys (note for adoption)
- 27788-27795 refuses when the creature costs no more than the activation, because "the draw step hands it over for free". But putting the
  card into play also means the draw step draws a different card, so activating is worth one extra card. The refusal is a heuristic, not a dominance.
- It sits in core and is applied before the provider is asked (`ActivateRevealTopAtUpkeep`), so no provider can allow the line.
- `MTG_UPKEEP_CALL` is off and is known to wait for a viewer choice. Fix this with that work: move the cost test into the provider hook. 5 lines. Effort S.

### SpellEffects_h_2y-14. More event text built with nobody listening (inefficiency; new sites of SpellEffects_h_3-11)
22906-22909 (with a board scan), 23099, 23161-23181, 26707, 26854, 27397 and 27446, 27626-27631 (a vector of strings per devour), 28333-28343
(joined names on every forced discard). Build them inside the `g_play_event_sink` test. Same play. The gain is unmeasured and probably small. Effort S.

## D. Comments and compact lists

### SpellEffects_h_2y-15. Descriptions that sit above another function (docs)
| Comment | Describes | Sits above |
|---|---|---|
| 29061-29076 | `SweepDeadFadeTokens` (about 29240) | the mass-death section and `MassDeathBodiesAreUnobservable` |
| 29360-29367 | `DeathOfWouldPay` (29416) | `DrainPerDeathOfSubtype` (29387) |
| 28043-28052 | `ChooseNonCleanupDiscardIndex` (28080) | `NonCleanupDiscardContext` (28057) |
| 27507-27521 | `ChooseDevourVictimIndices` (27548) | `DevourRankOrder` (27531) |

- 29100-29123 lists condition (d) in 17 lines and then says "(d) IS GONE". Keep the rule (the dying set is decided once) and move the
  history to `sba-precedes-triggers-in-mass-death.md`, which already exists. About -20 lines.
- 27757-27762 says `turn_number`; the code compares `TurnSeq()` (27770). They differ in an extra turn.
- Effort S. No play change.

### SpellEffects_h_2y-16. New sites of known patterns (one list)
- **Find a permanent by number:** 17 more hand loops: 22846, 22930, 23078, 23255, 23374, 24307, 26704, 27926, 27954, 28003, 28009, 28634, 28658, 28687, 28723, 28740, 28756.
  The last six are liveness tests with the same first two lines (ours, right number, look up the definition); one
  `FindOwn(state, controller, number)` returning a pointer and its definition would remove about 30 lines.
- **`1 + bonus_land_drops_this_turn` written out** instead of `Player::LandDropsAvailable()`: 19228, 23398; `DecisionProviders.cpp` 33238,
  63372, 63638, 70579; `TurnSolver.cpp` 39752, 58764, 141598. Nine sites. Same play, effort S.
- **Automatic picks in core** (known item SpellEffects_h_2-13): Deathrite exiles the first matching graveyard card (22941); Lodge untaps the
  highest-yield Elf (27959; the target question is already in `lodge-untap-target-choice.md`); Turntimber falls back to the highest mana
  value (27832); self-Thoughtseize falls back to the first nonland card (28430); an unpinned Prophets champion takes the first Merfolk on the battlefield (24301).
- **Sink-only event tests:** 23066 (see 4), 27275, 27475.
- **The same hash finisher written by hand:** 23020-23022 and 28292-28294, besides 5596 and `SpellEffects.cpp:726`. A shared `SeededPick(state, tag, extra, n)`
  must keep each constant, or random draws change.

## Healthy, leave alone
- The cast-trigger option walk (25038-25189): exact counting, clamped ranks, no width limit.
- `PerformWaveOpalSweep` (26793) and `WaveSelfTargetEnablers`: match the rulings quoted above them. The 64-cycle guard is far above any real board.
- The madness and discard hook (28195-28277), forced discards (28328), `GyCastOptionsNow` (23298), the pump liveness predicates (28629-28760).
- `DiscardCardFromHand` being the one route for discards: worth keeping as the model for "one rule, one body".

## Suggested order
1. Items 3, 11, 15 and the land-drop list: text and one-line fixes.
2. Items 4, 7, 8, 10, 12: small, same play for current lists.
3. Item 1 as its own play change with a Giants A/B. Item 2 after the USER answers.
4. Items 5, 6, 9 with the larger header split.

## Coverage
- **How I split it.** The first review's unread stretches total about 7,180 lines. The second half by line count starts near 22,823.
- **Read in full, code and comments:** 22823-23439, 24271-24465, 24936-25289, 25575-25584, 25604-25704, 25755-26123, 26320-26405, 26566-26649,
  26692-26907, 27142-28795, 29035-29130, 29359-29550. That is about 3,970 lines, 1,119 of them comment lines.
- **Read for context only:** 14099-14194, 18698-18850, 18990-19015, 19673-19760, 20279-20309, 24104-24268; the matching enumerators in
  `TurnSolver.cpp` at 7204-7300, 58555-58660 and 119100-119235; `AIEngine.cpp:2296-2335`.
- **Left to the colleague:** 14770-15053, 15866-16813, 18453-18788, 19109-19167, 19351-19548, 20167-20332, 21234-22721.
- **Not done:** no measurement of any speed claim; no count of how often two Flingers attack; no history lookup beyond the commit that added the Prophets order (`c1cd34bb4`, 2026-11-15).
