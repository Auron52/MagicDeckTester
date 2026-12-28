# Review: src/core/SpellEffects.h, the first half of what SpellEffects_h_4 did not read

Read-only. Nothing was compiled or run. Line numbers are `src/core/SpellEffects.h` in the snapshot unless another file is named.
"Read" = I read the code. "Counted" = a search over the snapshot. Deck facts come from `.claude/worktrees/shrines-rb/decks` (88 folders).

**Read in full:** 44552-44850, 45134-47037, 47437-48517 (3,284 lines): Clue and Blood tokens, Champion, steal bodies, sacrifice-to-transform,
targeted pump, counter pings, death passes, Toxic Deluge, Delve, fight, graveyard returns, the Heliod loop, tap pingers, Browbeat flip,
Shadowborn Apostle, Heap Gate, Assault Formation, Tree of Redemption.

**Overall:** this stretch is healthy. The comments state their soundness arguments, pins are restored on every path, stale pins do nothing
instead of substituting, and no unreachable branch or rejected switch was found. The one switch read here (`MTG_TOXIC_DELUGE_X_FOLD`,
46509) is a sound fold, on by default, and a unit test drives both sides: keep it. No finding below is shown to change a game of a current deck.

## Findings

### SpellEffects_h_4x-1. Every deck pays two board walks per turn for one card's ping
- **Theme:** inefficiency. **Value:** medium. Not profiled.
- **Read:** `PingDorkFinish` (48093) and `PingDorkEndSweep` (48083, through `TapReadyPingDorks` 48052) have no deck flag. Their only gate is
  life totals, and for the first one human play. Both walk the whole battlefield. Each own untapped creature is tested by `PingDorkReady` and then by
  `TapPingerReady` (47980, 48006), and each of those looks up the card definition again.
- **Call sites:** both worlds, after combat and at the end step: `GameEngine.cpp:2168, 2237`; `TurnSolver.cpp:99738, 99972` (the
  rollout's per-turn path), plus 87719-87720. The twin beside it, `CounterPingFinish` (47941), starts with `if (!state.deck_has_counter_ping ...) return`.
- **Reach, counted:** the tapped-for-mana ping is only on Zhur-Taa Druid (Boars). The tap pingers are only in Creature Burn. The other decks get nothing from the walk.
- **Change:** `deck_has_tap_ping` exists (`GameState.h:2370`, set at `GoldFishRunner.cpp:2468`) but does not cover the Druid. Add
  `deck_has_ping_dork` for `tap_mana_damage_each_opponent > 0`, stamped in the same places, and return at the top of both functions when neither is set.
  Do not reuse `deck_has_tap_ping` for the Druid: it also turns on the Browbeat variants and extra state-key fields.
- **Size:** about 10 lines. **Play:** byte-identical if stamped correctly. **Risk:** low. Hand-built test and scenario states must also get the
  flag, so give it the same default and stamping route as `deck_has_counter_ping`. **Effort:** S.

### SpellEffects_h_4x-2. The Browbeat flip is still described by a half that was removed, including in the text the human sees
- **Theme:** docs, with one visible label. **Value:** medium.
- **Read:** `BrowbeatFlipPrePings` (48172) now does one thing: it *withdraws* earlier pings so that the opponent takes the damage. Its comment (48166-48171)
  says the other half, "ping first so the opponent declines", is gone since 2026-11-22 and cannot work. The post-pass comment at
  `TurnSolver.cpp:64760-64762` agrees.
- **Still describing the old behaviour:**
  - `main.cpp:1665`, the option label: "(pre-ping: flip the opponent's take/decline)", and its comment at 1663-1664. A second label, also
    starting "pre-ping:", is at `TurnSolver.cpp:170264`.
  - `TurnSolver.h:638-641`: "fire the fewest tap pings to make it decline, or withdraw ...".
  - `CardDatabase.h:2009` and `main.cpp:3893`: "pre-ping sub-decision / variant".
- **Change:** rename to `BrowbeatWithdrawPings`; change both labels to the meaning "(hold Cinder Pyromancer's response pings: the opponent takes the damage)"; correct the
  comments. `test_life_changes.cpp:527, 534` call the function by name, and `test_creature_burn_batch2.cpp:8` names it in a comment.
- **Size:** about 20 lines. **Play:** none. Before changing the label, check that no saved reference or script matches the old text.
  **Risk:** low. **Effort:** S.

### SpellEffects_h_4x-3. The steal's body resolver recomputes full identity keys for every slot
- **Theme:** inefficiency and refactor. **Value:** medium for Vampires, none elsewhere. Not profiled.
- **Read:** `ResolveStealBodies` (45790-45833) serves up to five slots. For an attack-body slot it computes, for each legal body,
  `StealBodyIsFree` (can it attack) and `StealAttackBodyKey` (45760). That key copies a whole `Permanent` and calls `LandfallTargetFoldKey` without its `linked`
  list, so each key also walks the board to look for attachments. The cost is slots x bodies x board. It runs in the liveness check (48692) and again at the payment (49034).
- **The good form is 90 lines below:** `ResolveTapSacBodies` (45926) computes each body's key once and then only compares.
- **Same missing `linked` list:** 45775, 45916, and through them the loops at `TurnSolver.cpp:19826, 47846, 48001`.
  `ChampionVariantTargets` (45330-45337) does it right with `LandfallTargetLinks`.
- **A second copy of the attack-body rule:** `TurnSolver.cpp:19806-19830` re-implements "lowest-numbered untapped body of the class, not already taken" and says "as
  `ResolveStealBodies` takes them". It differs in one way: it skips a missing slot, where the resolver gives up.
- **Change:** in `ResolveStealBodies`, build the links once, fill `free[]` and `key[]` per body on first use, and pick from those. Give both key functions an optional
  `links` argument and pass it from the three TurnSolver loops. Then let the TurnSolver projection share the picking code, keeping its skip.
- **Size:** about 50 lines touched. **Play:** byte-identical. **Risk:** low; tests exist for Vampires. **Effort:** S-M.

### SpellEffects_h_4x-4. Four token makers are near-copies, and only one honours token doubling
- **Theme:** refactor, with a latent rules bug. **Value:** medium.
- **Read:** `CreateClueTokens` 45140-45158 and `CreateBloodTokens` 45164-45182 are the same 18 lines except for the name and subtype. `CreateFoodTokens`
  13405-13426 and `CreateTreasureTokens` 39654-39673 are the same block again. They have drifted apart:

| Function | Doubling (`DoublerShift`) | Enter watchers (`FireEtbWatchers`) |
|---|---|---|
| Food | yes | yes |
| Clue, Blood | **no** | yes |
| Treasure | **no** | **no** |

- **Rules:** Doubling Season and Parallel Lives double any token. **Reach:** counted, those two cards are only in Fungus, so I know of no game that is wrong.
  I did not search for a deck with Treasures and an artifact-enters watcher.
- **Change:** one `CreateArtifactTokens(state, controller, n, name, subtype, ...)` that builds the card once and copies it, as `BuildTokenProto`
  (about 13092-13110) already does for creature tokens. First step: keep today's differences as flags. Second step: remove the flags and test as a play change.
- **Also:** the line `token.is_token = true;` has the wrong indentation at six sites in the header (13447, 20424, 31449, 39668, 45154, 45178), plus the Food copy near 13423.
- **Size:** about 45 lines removed. **Play:** first step byte-identical; second step can only move a deck with a doubler or a watcher. **Risk:** low.
  `TurnSolver.cpp` calls the Treasure maker on scratch boards at five places (13804, 13951, 15487, 15551, 16164), so doubling there must match the real game. **Effort:** S.

### SpellEffects_h_4x-5. A destroy effect that claims to be Acidic Slime's has drifted from it
- **Theme:** bug, latent. **Value:** low to medium.
- **Read:** `ResolveCounterDestroyArtEnch` (Steelbane Hydra, Migloz, Wickerbough Elder), tail 47539-47569, against `ResolveEtbDestroyMandatory` 24893-24933. The
  comment at 47493 says "The destroy is Acidic Slime's". Three differences:
  - Acidic Slime's version calls `FireLeftToGraveyardReturn` for a noncreature, which is Rancor's return to hand. This one does not.
  - This one keeps a token out of the graveyard; the other pushes it there.
  - Neither calls `FireLeavesBattlefieldTriggers` (18990) for a noncreature. That function returns an Oblivion Ring's card, destroys Saproling Burst's
    tokens, charges Illusions of Grandeur's 20 life and ends Exploration's extra land drop.
- **Reach:** the three cards are in Hydras, Beasts and Treefolk. I saw no Rancor, Exploration or exile-until-leaves card in those lists.
- **Change:** one `DestroyPermanentAt(state, index, cause)` used by both. The earlier proposal SpellEffects_h_5-5 names other callers for the same helper; add these two.
- **Size:** about 30 lines removed here. **Play:** byte-identical for current lists, inferred from the list check. **Risk:** low. **Effort:** S.

### SpellEffects_h_4x-6. The counter ping is offered for a payoff the engine then does not pay
- **Theme:** bug, latent. **Value:** low. It adds a consequence to core_rest-7.
- **Read:** `CollectCounterPingOffers` (47872-47890) offers a kill on an opponent's creature only when that death pays, that is when we hold a Massacre Wurm effect
  (`opp_dies_life_loss`). The kill goes through `CounterPingKillAt` (47643, 46237), which calls `OnCreatureDies` but not `FireOppCreatureDies`. Only `FireOppCreatureDies`
  applies that life loss (counted: 12029-12030 is the only place that subtracts it). So the search would spend counters for nothing.
  A fight (`ResolveFight` 46637, Contested Cliffs) misses it in the same way through `SbaKillDeadCreatures`.
- **Reach:** Massacre Wurm is in Black Drain and Creature Giving; Walking Ballista only in Lifegain Heliod Combo; Contested Cliffs only in Beasts. No list has both.
- **Change:** when core_rest-7's shared death pass is built, make `CounterPingKillAt` and `SbaKillDeadCreatures` call the watcher, and add one unit test: Ballista plus
  Wurm, kill an opponent's 1/1, expect 2 life lost.
- **Size:** 2 call sites, one test. **Play:** none for current lists. **Risk:** low. **Effort:** S.

### SpellEffects_h_4x-7. Three put-onto-battlefield bodies written by hand
- **Theme:** refactor. **Value:** medium: a new "enters with" rule must be added to each.
- **Read:** `DeployCreatureFromHand` 44558-44569, Tooth and Nail 44678-44698 and Finale's graveyard branch 44786-44796 build the permanent, push it and fire the two enter cascades
  themselves. `PutCardOntoBattlefield` (18789) exists for this and also applies `enters_tapped`.
- **Counted:** 11 lines in this header fire `FireOwnEtbTriggers(..., kEtbKxHeuristic)`: 17333, 18848 (the shared helper), 23416, 27733, 27906, 31037, 31453, 34719, 44568, 44697, 44795.
- **Finale's graveyard branch has drifted:** the other graveyard returns I checked (14706, 18924, 18944, 19804, 19839, 19869, 23953, 46909, 47026) run under `GraveyardEnterScope`,
  which Celes's trigger reads. Finale's does not, and it does not call `DrainPendingZeroToughness`. Finale is only in Jumbo Cactuar and Celes only in Melira Pod: latent.
- **Two more twins:** `ResolveGyReanimate` 46900-46916 and `ReturnGraveyardCardAttacking` 47017-47035 repeat the same steps: find by number, erase, put, legend rule,
  drain. One `ReturnFromGraveyard(state, controller, number, source, options)` serves both and Finale.
- **Change:** use the shared put for Finale and `DeployCreatureFromHand`. Leave Tooth and Nail's two-step order (both enter, then the triggers) and split the
  shared put into "place" and "fire" so it can use the first half. `PutCardOntoBattlefield` also prints a "returned to the battlefield" line in human play, so add a text argument.
- **Size:** about 60 lines removed. **Play:** same for current lists; only the viewer's history text could change. **Risk:** low. **Effort:** S-M.

### SpellEffects_h_4x-8. Toxic Deluge's sweep is a copy of the general death pass
- **Theme:** refactor. **Value:** medium. It makes core_rest-7's sixth version precise.
- **Read:** `ResolveAllCreaturesMinusX` 46448-46503 against `SbaKillDeadCreatures` 46270-46308. The collect, erase, unearth and detach steps are the same 25 lines. The only difference is
  that Deluge calls `FireOppCreatureDies` for every death, with a look-back list, before the other death triggers.
- **Change:** give `SbaKillDeadCreatures` a `bool opp_death_watch = false` and move the block 46474-46495 behind it. Deluge then becomes the shrink loop plus one call. The event
  order in the viewer differs slightly (Deluge prints all the deaths first), so keep that under the same flag.
- **Size:** about 40 lines removed. **Play:** byte-identical. **Risk:** low; `test_black_drain_deluge.cpp` covers Deluge. **Effort:** S. It is a small first step for core_rest-7 and gives item 6 its switch.

### SpellEffects_h_4x-9. Three doc comments sit above the wrong function
- **Theme:** docs. **Value:** low to medium: a reader gets the wrong contract.
- **Read:** new code was inserted between a comment and its function.
  - 47450-47456 describes `ResolveCounterPing` (47572), but the Steelbane Hydra block of 114 lines now stands between them.
  - 48405-48409 describes `PermAbilitySourceLive` (48518), but the Assault Formation and Tree of Redemption code stands between them, about 108 lines.
  - 45306-45310 describes `ChampionVariantTargets` (45321), but reads as the start of `ChampionAdmitted`'s comment (45311).
- **Change:** move each comment to its function. **Size:** 16 lines moved. **Play:** none. **Risk:** none. **Effort:** S.

### SpellEffects_h_4x-10. Thunderkin Awakener's option list is silently cut at 16
- **Theme:** bug, latent. **Value:** low. **Inferred, not shown.**
- **Read:** the search pins which graveyard card returns with 4 bits per trigger (`kAttackReanimatePinBits`, 46954). `TurnSolver.cpp:119746` therefore sets `max_rank = 16`, and
  `EnumerateReanimateCodes` (116255) takes `min(options, 16)`. `AttackReanimateOptions` (46996-47008) turns a champion in the graveyard into one option per
  distinct body it could exile, plus the decline. A wide board of different Elementals and several other names in the graveyard can pass 16. The options after that cannot be found at any budget.
- **Unlike other limits here,** the comment (46937-46944) explains what happens to a rank past the list but not that the list itself is cut.
- **Change:** first add a counter or a `TRACE` when `opts.size() > max_rank`, and run Red Elementals once. If it ever fires, use 5 or 6 bits (the 7-trigger limit then
  becomes 6 or 5 in a 32-bit pin) or a 64-bit pin. Otherwise state the limit in the comment.
- **Size:** 3 lines for the counter. **Play:** none until widened. **Risk:** low. **Effort:** S.

### SpellEffects_h_4x-11. Small duplicates
- **Theme:** refactor. **Value:** low each. All byte-identical, effort S.

| What | Where | Change |
|---|---|---|
| `TapSacReadiness` and `SacNamedReadiness` have the same body | 45901, 48237 | keep one, `BodyReadiness` |
| `PingDorkReady` and `TapPingerReady` differ in one parameter | 47980-47988, 48006-48014 | one function with a pointer to the parameter; do it with item 1 |
| "Is this card a body for the champion" test | 45373-45376, 45409-45411 | one predicate; the first also excludes lands |
| `GyReanimateCandidateNames` walks the graveyard again for each candidate's name | 46873-46885 | keep names while collecting |
| `CounterPingAnyOffer` builds the whole offer list to test for "any" | 47893-47898 | stop at the first offer |
| Unused parameters kept alive with `(void)` | `ResolveAllCreaturesMinusX` 46431, `CounterDestroyTargetLegal` 47464 | drop them at the next edit |

## New sites of patterns already reported
- **Find a permanent by number and controller** (SpellEffects_h_4-12): 45457, 45817, 46167, 47499, 47575, 47662, 47776, 47906, 47953. Also graveyard by number: 46902, 47019.
- **Single-value set-and-restore structs** (SpellEffects_h_5's `ScopedSet`): 45221, 45841, 46018, 46671, 47441, 48332. By script, 69 structs in the header have the
  saved-value shape, 588 lines; 57 of them hold nine lines or less.
- **Fold keys that forget a field** (`temp_indestructible`, ring fields): `TapSacBaseKey` 45910 inherits the gap from `LandfallTargetFoldKey`, like `StealAttackBodyKey` does.
- **Kept alive only by tests:** `SeahunterLibraryCandidate` 46084 (`unreferenced.md`). The comment at 46095 still points at it.
- **Animated lands:** `CounterPingSbaDead` 46229 returns false for them, while the fight (46683) and the Deluge shrink (46436) accept them, and Finale's team pump
  (44806) skips them. `GameEngine::CheckStateBasedActions` has the same limit, so the two worlds agree. The two lists I found with Mutavault (Kithkin, Slivers) hold none of these cards.

## Suggested order
1. Items 1, 2 and 9: small, certain, no play change.
2. Item 8, then item 6 with its test, as the start of core_rest-7.
3. Items 3, 4 (first step), 5, 7 and 11.
4. Item 10: count first, decide after.

## Coverage
- **How I chose:** the unread or skimmed stretches in the first report's coverage section add up to about 5,800 lines. The first half ends near line 48130; I went on to
  48517 to finish that block.
- **Read line by line:** 44552-44850, 45134-47037, 47437-48517.
- **Read for comparison:** 11998-12056, 13066-13083, 13405-13426, 14099-14203, 18661-18690, 18789-18850, 18990-19060, 19673-19755, 24885-24935, 39654-39673;
  `GameEngine.cpp` 2527-2622; `TurnSolver.cpp` 19800-19845, 47825-47870, 51465-51500, 64748-64775, 116215-116268, 119735-119824;
  `DecisionProviders.cpp` 3560-3630.
- **Left to the colleague:** 48518-48855, 48863-49362, 50833-50967, 52813-52995, 53000-53440, 58120-58560, 58560-58660, 58670-58995, 59000-59076.
- **Checked by search:** for the functions and constants defined in the three stretches, use counts in `src`, `test`, `scripts`, `tools`, `docs` and `cards.json`. Three have no
  engine caller: `StealSourceTapCount` and `ResolveSacNamedSourceId` (already in SpellEffects_h_4-1) and `SeahunterLibraryCandidate` (above).
- **Not checked:** any timing; whether item 10's limit is ever reached; which decks combine Treasures with artifact-enters watchers.
