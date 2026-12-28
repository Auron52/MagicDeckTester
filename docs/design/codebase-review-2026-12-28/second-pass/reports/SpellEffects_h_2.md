# SpellEffects.h lines 14770-29538: card effects (second fifth of the header)

Read-only review of the snapshot. Nothing was built or run. All counts come from regex scans of the snapshot (`src`, `test`, `tools`,
`scripts`) made for this review; comments were stripped where that matters. `decks/` is not in the snapshot, so I could not check which
decks reach a given path. "Byte-identical" means expected from reading, still to be proven by smoke.
Line numbers are `src/core/SpellEffects.h` unless another file is named.

**Shape of the region.** 14,769 lines: about 3,900 comment lines, 350 blank, and about 420 top-level items. Four functions hold 3,581 lines:
`FireOwnEtbTriggersBody` (16814, 1,638), `ApplyLoyaltyAbility` (20333, 848), `FireEtbWatchers` (15054, 811) and `OnCreatureDies` (19673, 284).
It has 36 `state.battlefield.erase` calls in 29 functions, 172 range-for battlefield scans, 84 indexed ones, and 155 `LookupCached` calls.

**Overall.** There is very little dead code: a caller count over every function found one with no caller. The cost is duplication. "A permanent
leaves the battlefield" is written out by hand in most of those 29 functions, and the copies have drifted into real rule differences.

## A. Highest value

### SpellEffects_h_2-1. Destroyed noncreature permanents skip their leave triggers on four paths (bug)
The shared cascade is `DestroyRemoveTogether` (25383) + `DestroyFireTogether` (25419). For a noncreature it sets
`permanent_left_under_control_this_turn`, then runs `FireGraveyardEntryTriggers`, `FireLeftToGraveyardReturn` (Rancor),
`FireLeavesBattlefieldTriggers`, the pending death damage, the three board refreshes and `SweepOrphanedAuras`. Four older paths erase by hand:

| Path | What its noncreature branch does | Missing |
|---|---|---|
| `ResolveEtbDestroyMandatory`, 24929-24933 (artifact / enchantment / land ETB) | Rancor return, death damage | leave triggers, graveyard-entry triggers, revolt flag, refreshes, orphaned Auras |
| `ResolveOptionalDestroyArtifactEnchantment`, 26186 | death damage only | all of the above and the Rancor return |
| `ResolveEtbDestroyNonbasicLandOptional`, 26990 | death damage only | same |
| Loyalty `destroy_own_noncreature`, 21022-21033 | death damage only; clears `equipped_to` but not `aura_attached_to` | same |

- **Consequence (from reading):** destroying an Oblivion Ring through the first two paths never returns the exiled card, because
  `ReturnExiledUntilLeaves` is called from `FireLeavesBattlefieldTriggers` (18990). A destroyed devotion permanent does not refresh devotion there.
- The comment at 24921-24923, "nothing in the engine reads one leaving", is out of date for the same reason.
- **Change:** have each path pick its target, then call the shared pair, as `ResolveCreatureRemovalAt` (72702-72708) already does. Its
  comment records the same correction, made there on 2026-12-04.
- **Size:** about -100 lines. **May move play.** Risk medium: smoke, then an A/B on the decks that move. Effort M.

### SpellEffects_h_2-2. Opponent creatures killed by three effects do not "die" (bug)
`OnCreatureDies` is what sets `creature_died_this_turn`, fires leave triggers and refreshes the board. These opponent-creature kills skip it:
- 17714-17728 (team debuff ETB) and 17872-17889 (each-opponent ping ETB): only `FireOppCreatureDies` and the death damage.
- 20120-20144 (Garth's Terror copy, erase at 20141): not even `FireOppCreatureDies`, so an "opponent's creature dies" drain misses it.
- `PerformMvCastDamageOppCreatures` (16450, erase at 16474) has the same call profile as the first two: no `OnCreatureDies`.

None of these functions clears `equipped_to` / `aura_attached_to` for the dead creature. The lethality tests differ too: 17719 and 17877 use
`EffectiveToughness()`, while 24700 and 27119 use `LethalToughness(q, state)`; 17875 tests only `IsCreature()`, while 17717 also accepts `is_animated`.
- **Change:** move these onto the helper in finding 3. **May move play** where an opponent has creatures. Risk medium. Effort S once 3 exists.

### SpellEffects_h_2-3. One "permanent leaves" helper to replace the hand-written copies (refactor)
What I counted in the region:
- **Six local structs with the same fields** (card, controller, token, -1/-1 count, total counters, owner, death damage): `Dead` 23874,
  `SweptDeath` 24681, `Gone` 25460, `DividedDeath` 27111, `DevourDeath` 27488, `Body` 29165. `DestroyedTogether` (25372) is the seventh.
- **The same snapshot taken as loose locals 8 times:** 24142, 24568, 24896, 25302, 26158, 26957, 29249, 29330.
- **23 detach loops** (`if (q.equipped_to == n) { q.equipped_to = 0; }`), 44 in the whole header. Most also clear `aura_attached_to`;
  21029 and 23890 do not.
- **10 copies of the refresh trio** (`RefreshDevotionCreatures`, `RefreshTypeStatics`, `RefreshReconfigureCreatures`), 12 in the header.

**Change:** promote `DestroyedTogether` to a shared `DepartedPermanent` and add:
```
DepartedPermanent SnapshotDeparting(const Permanent&);
void DetachFrom(GameState&, int number);
void RefreshBoardAfterLeave(GameState&);
void FireDeath(GameState&, const DepartedPermanent&, int cause_controller);  // OnCreatureDies + FireOppCreatureDies
```
Convert in two passes. First the sites whose deaths already run `OnCreatureDies`: 24552, 24672, 25290, 25458 and 27111-27141, keeping each site's own token and
`FireOppCreatureDies` behaviour (byte-identical). Then the sites in
findings 1 and 2 (play change). About -300 lines. Risk low for the first pass. Effort M.

### SpellEffects_h_2-4. `OnCreatureDies` copies whole `CardParams` objects and repeats one lookup 7 times (inefficiency)
- 19703: `std::vector<CardParams> reactions;` then `reactions.push_back(wp)`. `CardParams` runs from `CardDatabase.h:38` to `6332` and has
  about 299 `std::string` / `vector` / `optional` member declarations, so each matching watcher copies all of them on every death, rollouts included.
  It is the only `std::vector<CardParams>` in `src`.
- `LookupCached(dead_card)` is called 7 times in the function, once per block.
- **Change:** `std::vector<const CardParams*>`, or a small inline array. The definitions are database-owned: 19971-19990 already relies on that ("DB cache ptr
  stays valid"). Look up `dd` once at the top and return early when neither the dead card nor any watcher has a relevant param.
- About 25 lines. **Byte-identical.** Risk low. Effort S. The gain is unmeasured; expect it on decks with subtype death-watchers.

### SpellEffects_h_2-5. Human play cannot choose an enchantment for a "creature or an enchantment" outlet (bug)
- `CanonicalSacVictim` (23596) takes `allow_enchantment`, and Slaughter-Priest of Mogis sets `sac_outlet_allows_enchantment` in cards.json.
- `ChooseSacOutletVictimIndex` (29008) has no such argument: 29018 drops everything that is not a creature. Its caller at 29744 passes
  `sac_outlet_self_only` and `sac_outlet_excludes_self`, but not the enchantment flag.
- **Consequence:** the viewer never offers an enchantment. Worse, with exactly one legal creature 29027 returns it as "forced", so a line whose
  victim was an enchantment sacrifices the creature instead.
- **Change:** add the parameter and share one eligibility predicate with `CanonicalSacVictim`. About 10 lines. Autonomous play is unchanged, because
  29013 returns -1 without a chooser. Replay the references that use this card. Risk low. Effort S.

### SpellEffects_h_2-6. Two linked-exile markers use the same number range (latent bug)
- `kMerfolkChampionExileBase` (18960) and `kSkyclaveExileBase` (26207) are both `-0x20000000`, with the same width and the same
  `2 * source + owner` encoding. The comment at 26337-26340 says every marker's range is disjoint, "the champions'" included. That is true of
  `kChampionExileBase` (`-0x30000000`), not of the Merfolk one.
- The returns also compare the source's number, so a wrong return needs one source number to match both. The unqualified reader is
  `TurnSolver.cpp:125902`, which then checks `champion_merfolk`. I therefore found no wrong play today, only a trap.
- **Change:** put all bases in one enum or table with a `static_assert` that they do not overlap, and give the Merfolk one its own range. Better,
  fold the parallel encode/decode sets (18960-18967, 26207-26214, 26343-26350, and `kChampionExileBase` near 45275) into one
  `LinkedExile{kind, source, owner}` helper. About -25 lines. No play change expected. Risk low. Effort S.

## B. Structure

### SpellEffects_h_2-7. Split `FireOwnEtbTriggersBody` (16814-18451, 1,638 lines)
It is a flat run of `if (p.<param>)` blocks, and every entering permanent with a definition tests all of them. Most blocks are self-contained, so
they can move out unchanged. Largest first: Terastodon destroy 17456-17586; imprints 18244-18399; Guild Summit 17033-17129; Ghalta put 17267-17342;
Voracious Hydra 17142-17204; Celes rummage 18076-18139; Treasurify 18153-18197.
- **Then:** compute one `has_own_etb` bit per definition at card load and return early when it is clear. The daybound call (16821) and the null check
  must stay ahead of that return.
- **Byte-identical.** Risk: a param missing from the bit silently disables a card, so derive the bit from the same list that drives the calls, and
  unit-test it over all of cards.json. Effort M.

### SpellEffects_h_2-8. Entered-permanent index: one existing helper replaces 8 loops, and some blocks never re-find
- `entered_index = -1; for (...) ...` appears at 16843, 17988, 18025, 18060, 18213 and 18234, with the same loop on `slot` at 17317 and 17326.
  `BattlefieldIndexOfNumber` (64619) already does this but is declared 50,000 lines later.
- Several blocks that can erase permanents do not re-find: Terastodon 17486-17586, `ResolveEtbDestroyMandatory` (18006),
  `ResolveEtbDestroyNonbasicLandOptional` (18038). This is safe only while no card combines them with a later block that reads `entered_index`.
- **Change:** move the helper near the top of the header, and carry the card number through the function, resolving the index at each use. About -50
  lines. Byte-identical for today's cards. Note that some loops also match on controller, so keep that check. Risk low. Effort S.

### SpellEffects_h_2-9. Loyalty abilities are dispatched by comparing strings
`ApplyLoyaltyAbility` (20333-21180) is one if/else chain on `ab.effect == "..."`. That comparison appears 72 times in this header, 52 in
`TurnSolver.cpp`, 8 in `DecisionProviders.cpp` and 5 in `GoldFishRunner.cpp`. A misspelled effect in cards.json does nothing, silently.
- **Change:** parse `effect` into an enum at load, failing on an unknown name; `switch` on it; one function per effect. Keep the string for
  `LoyaltyAbilityText` (20167). About 140 comparison sites. **Byte-identical.** Risk low. Effort M.

### SpellEffects_h_2-10. Pump modes are bare numbers
`ApplyActivatePump` (28796) branches on `mode == 1, 2, 3, 4, 6, 7, 8`; mode 2 is the final `else`, so any unknown number becomes a team pump.
`kHumanTeamPumpMode = 9` (28714) is the only named one.
- **Change:** an `enum class PumpMode` and a `switch` with no default. The comparisons are spread over `TurnSolver.cpp`, `ManaPayment.cpp`,
  `DecisionProviders.cpp`, `AIEngine.cpp` and `main.cpp`. My grep for `mode == N` also matches unrelated modes, so I have no exact count.
- The mode 2 and mode 4 bodies (28946-28967 and 28854-28864) are the same team-pump loop and can share a helper.
- Byte-identical. Risk low. Effort M.

### SpellEffects_h_2-11. Split `FireEtbWatchers` (15054-15864, 811 lines)
- **Natural pieces:** as-enters counters 15085-15196; creature-type choice 15242-15298; subtype counters 15327-15388; soulbond 15480-15636 (157 lines
  with two large lambdas); Equipment 15669-15755; token and ping steps 15802-15863.
- **The same 3-line "already applied" test** on `g_enters_with_preapplied` is written four times (15098, 15120, 15139, 15173). Make it one local bool.
- **Board scans not behind a deck bit:** flying haste (15447, flying creatures only), the token-maker step (15808, every nontoken creature), and
  for player 1 soulbond (15487). Neighbours such as 15327, 15771 and 15838 already use one. Adding `deck_has_*` bits follows the existing pattern.
- Byte-identical. Risk low-medium: the order of the steps is a rules decision, so move code without reordering. Effort M.

### SpellEffects_h_2-12. Near-duplicate blocks to merge

| Blocks | What differs |
|---|---|
| 18293-18333 (Isochron Scepter) and 18336-18398 (Semblance Anvil) | eligibility test, target field, Anvil's by-name fallback |
| 17505-17530 and 17556-17576 (Terastodon) | the first is a dry run of the second; choose the victims once, then destroy them |
| Graveyard "by number, else newest by name" search: 19486-19490, 19651-19655, 19829-19833, 19859-19863 | nothing; name-only versions at 19745 (shuffle into library) and 19799 (persist) |
| 17604-17627 and 17637-17654 (tokens per land / per devotion) | the count and the event text |
| Optional-target prompt through `g_play_dig_chooser`: 26136-26148, 26244-26255, 26448-26460, 26936-26948 | the label only |
| "Find the default's position in the legal list, ask, map back": about a dozen sites, e.g. 15585-15595, 15729-15739, 18171-18180, 18422-18442, 20383-20398, 24221-24229, 29028-29033 | which chooser is called |
| `SweepDeadFadeTokens` 29244-29275 and `DestroyTokensCreatedBy` 29326-29358 | the death test, and when sources are gathered |

About -250 lines in total. Byte-identical if the name-only graveyard searches stay name-only. Risk low. Effort M; each row stands alone.

## C. Rules and consistency

### SpellEffects_h_2-13. Automatic picks inside engine code
CLAUDE.md puts heuristics in a `DecisionProvider`. These picks are made directly in the resolver:
- Garth's Regrowth copy: highest mana value card in the graveyard (20104-20118), commented "AUTO-RESOLVED pick, disclosed".
- Garth's Terror copy: highest power opponent creature (20120-20132).
- Loyalty `counters_up_to_two`: most colours first (20913-20929). `regrow_multicolored`: highest mana value (20936-20944).
- Loyalty `destroy_own_noncreature`: the first opponent noncreature permanent, else token, then land, then other (20980-21011).
- Loyalty `steal_creature` with no searched target: highest power (21045-21048).
- Celes's rummage: discard every land beyond two (18085).

They are disclosed in comments, but the search cannot find the alternatives at any budget. **Change:** first move each pick unchanged into a base
provider method (byte-identical). Branching on them is then a play change, and which ones to open is the USER's call. Effort S for the move, M to search.

### SpellEffects_h_2-14. "Is this a token?" is answered four ways
- `is_token` alone, e.g. 24900, 26162, 26964, 27124.
- `is_token || (Legacy origin && number >= kFirstOppSpawnNumber)`: 25307, 25405, 26494 and `ReturnPermanentToOwnersHand` (71558).
- `is_token || number >= kFirstOppSpawnNumber`, with no origin test: 26659.
- `Card::IsTokenCard()` (`Card.h:612`), by origin and number.

`GameState.h:548` says a scheduled opponent spawn is a token without `is_token` set, so the first form, where it guards the graveyard push (26174, 26978, 27124), files a destroyed spawn as a card.
Opponent deck cards number from 100000 (`OpponentDeck.h:97`), below the spawn range, so the missing origin test at 26659 looks harmless.
- **Change:** one `CeasesToExistOffBattlefield(const Permanent&)`, used everywhere. It adds evidence to item 1 of the first rules report
  (tokens left in graveyards) and belongs in the same change. **May move play.** Effort S.

### SpellEffects_h_2-15. Raw +1/+1 counter additions bypass the counter doubler
Raw adds at 15417 (graveyard-enter team counters), 20926 (`counters_up_to_two`, which also skips `AnnihilateCounters`), 22158
(`ApplyGraveyardExileGrow`) and 27898 (look-at-top put). 15387 uses `AddPlusCounters`, which also does not double.
- This is a documented choice: 5422-5430 says no shipped deck pairs Doubling Season with another counter source, and that a future deck must convert
  its site. The code elsewhere already uses `PutPlusCounters` for new sites.
- **Change:** convert the five now. Byte-identical without a doubler, and it removes a rule people must remember. About 10 lines. Risk low. Effort S.

### SpellEffects_h_2-16. Event logging is guarded two ways
116 sites test `g_play_event_sink && !g_tap_speculating`; 10 test only `g_play_event_sink`: 15854, 16421, 17781, 17800, 17830, 17856, 18840, 19904,
23066, 27475 (269 and 65 in the whole header). I did not establish whether any of the 10 can run during tap speculation; if one can, it logs a phantom event.
- **Change:** one `PlayEventsLive()` predicate. Viewer text only, no play change. Effort S.

## D. Small deletions and comment fixes

### SpellEffects_h_2-17. Leftovers (byte-identical, effort S together)
1. `OilCountersOn` (28671-28676) has no caller: its name appears once in `src`, `test`, `scripts` and `tools`. Delete 6 lines and fix the comment at
   28669-28670, which describes it.
2. `self_number` in the Guild Summit block (17035) is used only by `(void)self_number;` (17108). Delete both.
3. `k_before` (20093) is never read. Delete.
4. `(void)source_id;` at 29034 is unreachable, after a `return`, and the parameter is used. Delete.
5. `(void)controller;` at 24680: the parameter is used at 24726. Delete.
6. `[[maybe_unused]]` on `before` at 18121 and 20956: both are read by the draw-sink loop. Drop the attribute.
7. Mis-indented `is_token = true;` after an inserted `m_origin_head` line, at 20075 and 20424.

### SpellEffects_h_2-18. Misplaced or outdated comments
1. 18698-18708 describes the death-watcher hook (`OnCreatureDies`, 19673) but sits above `FireSacrificeWatchers`, 960 lines earlier.
2. The description of `CanonicalSacVictim` (23547-23556) is separated from the function (23596) by the probe namespace.
3. 29004-29007 says "TOKENS all carry m_number 0". Tokens now get unique numbers (`state.next_token_number++`, 20070 and 20419), counting up from 1000
   (`Card::kFirstTokenNumber`, `Card.h:611`).
4. 24921-24923: see finding 1. 26337-26340: see finding 6.
5. `HeuristicArm.h:239` calls `SAC_FODDER_SAME_LINE` "default OFF"; `EngineFlags.h:1852-1883` says adopted and default ON.

Documentation only. Effort S.

### SpellEffects_h_2-19. Levers read in this region

| Flag | Line | Status found | Advice |
|---|---|---|---|
| `MTG_SAC_VICTIM_DOOMED`, `MTG_SAC_VICTIM_ENGINE` | 23457, 23462 | Off. `fungus-sac-victim-heuristic.md` section 5: flat over 9,600 games; the first costs +0.54% units; "Do not spend more games on these". But they encode the USER's own rule and are kept on purpose | **Ask the USER** before deleting |
| `MTG_SAC_VICTIM_PROBE` | 23568-23594, 23612-23684 | Diagnostic for those two; its question is answered | Goes with them. All three: about 120 lines here, plus the `doomed_creators` argument passed through the provider and payer |
| `MTG_LORD_LEAVE_SBA`, `MTG_FADE_FODDER_LIVE` | 23863, 23750 | On; rules fixes citing a USER ruling of 2026-11-13 | Retire the off side |
| `MTG_XBURN_TARGET_SETS` | 22729 | On; no test or script in the snapshot sets it | Retire the off side; keep the human-play route |
| `MTG_LEGACY_SHROUD` | 27039, 7841, `main.cpp:4674`, `4770` | Off; restores a known rules error | Delete at all four sites |
| `MTG_ETB_COLOR_LOCK` | 16582 | On; the comment names it as the control for two scenario fixtures | Keep unless those fixtures get another control |
| `MTG_ETB_COLOR_STATS`, `MTG_PD_STATS`, `MTG_DEVOUR_TRACE` | 16598, 24754, 27561 | Diagnostics | Low value either way |
| `MTG_NONCLEANUP_SHED_WORST` | 28102 | Test-only bound, cited by several design docs | Keep |

Defaults stay as they are, so retiring an off side is byte-identical. Effort S each. "No test sets it" is from a grep of `src docs test scripts tools`.

## Suggested order
1. Findings 17 and 18, then 4: small and byte-identical.
2. The first pass of finding 3, with 8 and 6.
3. Findings 1, 2 and 14 as one play-changing batch, together with the token-in-graveyard item of the first review.
4. Findings 5 and 16 with other viewer work.
5. The splits (7, 9, 10, 11, 12) once nobody else is editing this header.

## Coverage
- **Outlined:** every top-level item in the range, with size and name count.
- **Code read closely** (comments mostly by first line only): 15054-15864, 16814-18451, 18789-19108, 19168-19343, 19549-19956, 19971-20147, 20333-21231,
  22722-22822, 23440-24104, 24122-24268, 24466-24735, 24864-24935, 25290-25574, 25585-25603, 25705-25754, 26124-26319, 26406-26565, 26650-26691,
  26908-27141, 28796-29034, 29131-29358.
- **Outline, grep hits or fragments only:** 14770-15053, 15866-16813, 18453-18660, 19351-19548, 20167-20332, 21234-22721 (Equipment, Auras, fixed burn),
  22839-23439 (graveyard abilities), 24271-24465 (Merfolk champion, Prophets, pitch), 24936-25289, 25619-25704, 25767-26123, 26698-26907,
  27150-28795 (graveyard returns, fling, devour, reveal/look, discard), 29387-29538.
- **Not done:** no history or blame lookups, no deck reachability (`decks/` is absent), no measurement of any speed claim.
