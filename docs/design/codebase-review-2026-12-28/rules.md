# Review: RULES ENGINE (snapshot review-1227, 4df8cc9d7)

Analysis only. No build, game run or edit was made. READ = seen in the code. MEASURED = a number already recorded in
the repo. INFERRED = reasoned, not run. Line numbers are the snapshot's.

## Ranked recommendations

### 1. Dead tokens stay in graveyards and are used as cards
- **Kind:** bug (CR 111.7, 704.5d), plus some wasted state.
- **Evidence (READ):**
  - These push the dead permanent's card with no token test: `SacrificePermanentAt` (`src/core/SpellEffects.h:24080`),
    `ResolveEachPlayerSacrificeCreatureEtb` (Fleshbag, ~24155), `PerformSacrificeCreatureCost` (Culling the Weak,
    ~67527), `GameEngine::CheckStateBasedActions` (`GameEngine.cpp:2551`).
  - The code admits it at `SpellEffects.h:13505-13525`: "a genuine CR 111.7 modelling bug ... NOT fixed here", because
    graveyard size is a feature of the mid-game model (`KeepModel.cpp:401`).
  - Only three readers filter tokens (`SpellEffects.h:4453`, `13540`, `46602`). `Player.h:53` still says a token
    "never reaches this vector".
- **Paths that reach it:**
  - **Zombies:** sacrifice a Zombie token to Culling the Weak or Fleshbag Marauder. It then sits in the graveyard as a
    creature. Cemetery Reaper's menu (`TurnSolver.cpp:62769`) and resolver (`ApplyPharikaExile`,
    `SpellEffects.h:13258`) test only `IsCreature()`, so it can be exiled for a new 2/2. The deck runs 4 Reaper, 1
    Culling, 1 Fleshbag.
  - **Melira Pod:** a token sacrificed to Carrion Feeder or Birthing Pod is offered to Scavenging Ooze
    (`TurnSolver.cpp:62796`) for a counter and 1 life. Voice of Resurgence's Elemental token is also a legal
    Reveillark return (`PerformReturnFromGraveyardToBattlefield`, `SpellEffects.h:18790`).
  - `GraveyardCreatureCount` (5515) and the threshold test (48372) also count tokens.
  - I looked for a later sweep that would remove them and found none.
- **Cost today:** illegal lines are searchable, playable and shown to a human. MEASURED: 9 token cards in graveyards over
  40 Fungus games (`docs/design/mycotyrant-scope.md` section 2). MEASURED: one winless certificate was declined 7,656
  times because of a Saproling in the graveyard (`fungus-token-search-cost.md`, ~705; worked around at that reader).
  How often Zombies or Melira Pod win by it is not measured.
- **Change:** test `is_token` where a permanent is put into a graveyard, never at the readers. Dies triggers still fire.
  Then delete the reader filters.
- **Benefit:** correct rules; smaller graveyards to copy and hash; states differing only in dead tokens merge.
- **Risk:** changes play and ground truth on token decks. The mid-game model saw inflated sizes, so decks using that
  feature need an A/B. A deck that gets slower from losing an illegal line is a correct result.
- **Effort:** M. Do it through item 2's helper.
- **Verify:** unit test per path above (dies trigger fires, graveyard unchanged); grep that no direct push remains; A/B
  on the token decks; smoke and regression accept.
- **Conflicts:** shrines-analysis changes `SpellEffects.h` (about 865 lines); land after it.

### 2. One helper for "a permanent leaves the battlefield for the graveyard"
- **Kind:** simplification and safety.
- **Evidence (READ):** a scan found 68 places that hand-write erase plus graveyard push (heuristic scan, so
  approximate). Each must remember up to seven duties: token, unearth, owner's graveyard, detach, sacrifice watchers,
  dies triggers, lord toughness sweep. Partial helpers exist (`SacrificePermanentAt`, `DestroyRemoveTogether` 25322,
  `SacrificeTogether` 25393). Sites that miss a duty:
  - `DestroyLargestOppCreature` (37224): no detach, no `OnCreatureDies`.
  - Non-creature branch of `ApplySacForMana` (~34940): no `FireSacrificeWatchers`, though that function's own comment
    (~18655) says Lotus Bloom calls it.
  - Horizon-land draw: `AIEngine.cpp:6882` and two applier copies (`TurnSolver.cpp:95353`, `97990`): same.
  - Saga sacrifice: same, disclosed at `SpellEffects.h:64633`.
  - Echo sacrifice, written twice (`AIEngine.cpp:2249`, `TurnSolver.cpp` ~99784): no watcher, no equipment detach.
  - Planeswalker death (22184): no detach.
- **Cost today:** I found no suite deck where these gaps change a game; they are latent. The class has bitten before:
  the comments at 24060 and 71645 describe two such bugs that shipped.
- **Change:** `LeaveToGraveyard(state, indices, reason)`, with reason = sacrificed, destroyed, state-based or legend,
  doing every duty in one order and taking a batch for simultaneous deaths. Convert in groups, with a source check in
  the regression unit target that bans direct pushes elsewhere.
- **Benefit:** a new removal, sacrifice or dies-trigger card needs one call. Items 1 and 2 are one project.
- **Risk:** trigger order can change where sites differ today. Convert the matching sites first (byte-identical), then
  the differing ones one at a time.
- **Effort:** L in total; each group is S.
- **Verify:** smoke byte-identical per matching group; unit tests for each gap listed.
- **Conflicts:** shrines-analysis (`SpellEffects.h`).

### 3. Share the turn-boundary and attack-trigger sequences between the real game and the rollout
- **Kind:** simplification and safety.
- **Evidence (READ):** the main phase has one applier now, but the rest of the turn is still written twice.
  - End step, cleanup, untap, upkeep, draw: `GameEngine.cpp` against `TurnSolver.cpp:99011-99857`. The shared-helper
    calls match. The two differ in logging, prompts, the inline echo and Vial code, win checks, and where
    `RefreshRepeatingUpkeepObligations` sits (harmless).
  - Untap resets: about 60 assignments copied by hand (`GameEngine.cpp:460-655`, `TurnSolver.cpp` ~99350-99545).
  - Combat: about 40 identical attack-trigger calls (`GameEngine.cpp:1755-2140`, `TurnSolver.cpp:98532-98836`).
- **What is new:** `code-pruning-and-refactor-backlog.md` (C1 unit 7) left the combat sequences apart because the two
  ordered them differently. A mechanical comparison shows they now match, so that reason has gone.
- **Cost today:** every upkeep, end-step or attack card needs two edits, and a missed one makes the search plan a
  different game from the one played.
- **Change:** `ResetForNewTurn`, `RunUpkeepTriggers`, `RunEndStepTriggers`, `RunAttackTriggers`, each taking a small hook
  object for logging, prompts and stack resolution. Start with the untap resets, the easiest.
- **Risk:** intended to be byte-identical. The rollout is hot, so hooks must be templates, not `std::function`.
- **Effort:** S for resets, M for the rest.
- **Verify:** smoke byte-identical; wall time per game unchanged.
- **Conflicts:** shrines-analysis adds `PerformUpkeepShrines` to both copies. Land after it.

### 4. Search key omits Garth's used names; no check stops the next omission
- **Kind:** bug (small) and safety.
- **Evidence (READ):** `Permanent::garth_chosen_mask` lasts all game and decides which names Garth may still copy
  (`SpellEffects.h:19979`). It is in the permanent class hash (`TurnSolver.cpp:784`), the equality test (84241),
  another key (130003) and `Dominance.h:1763`, but not in `BuildSimKeyBase` (134005-135068). The breakpoint and dedup
  keys build on that one, and I found no separate fold in them.
- **Path:** Five Colour. Two states equal in all else but with different used names share a memo entry, so one gets the
  other's result. This needs the used spell to leave no other trace, so I expect it to be rare (INFERRED).
- **Same class, already recorded:** the comments in that function list earlier holes found one by one (storage counters,
  loyalty, Nykthos Paragon). Ancient Cornucopia's used flag is disclosed there as omitted and harmless.
- **Change:** (a) fold the mask when non-zero, as neighbouring fields do. (b) Keep one field list for `Permanent`,
  `Player` and `GameState`, each marked "keyed" or "not keyed because ...", with a build error on an unlisted field.
  `Dominance.h:389` already has a size tripwire, but a field placed in padding does not trip it (396 records one).
- **Risk:** (a) can move only a deck with Garth. (b) is byte-identical.
- **Effort:** S for (a), M for (b).
- **Verify:** unit test that two boards differing only in the mask get different keys; a debug run comparing
  `boardid::BoardsEqual` on key hits.
- **Conflicts:** shrines-analysis edits the keys; (a) is one line.

### 5. The card loader ignores misspelled parameters
- **Kind:** safety and process.
- **Evidence (READ):** `BuildParamsFromJson` reads each key with `params.value(name, default)`
  (`CardDatabase.cpp:1810` on). A key nobody reads is dropped silently. I found a check for unknown keyword names (1556)
  and for one string value (2117), but none for unknown keys, there or in `audit_card_fields.py` / `verify_deck.py`.
- **State today:** clean. My scan found all 1,277 parameter keys used by the 1,101 cards are read.
- **Cost today:** none now. A typo in a new card would play as a card without the ability, with no error.
- **Change:** an offline check that every key in `cards.json` appears in the loader, run by `verify_deck.py`. It should
  also list parameters parsed but never read elsewhere, against an allow-list of the known-inert ones (below).
- **Risk:** none to play. **Effort:** S.
- **Verify:** add a misspelled key in a temporary copy and see it fail.
- **Conflicts:** none. Shrines' new parameters would be covered.

Recorded-inert parameters for that allow-list, all documented as having no effect against a passive opponent:
`attack_may_pay_tap_permanents`, `attack_trigger_impulse_playable`, `cast_trigger_team_pump_trample`,
`cast_trigger_untap_pump_grants_trample`, `destroy_target_creature`, `grants_temp_hexproof`, `iroas_combat_guard`,
`resolve_team_pump_trample`.

### 6. Derive "our own life can kill us" from the card data
- **Kind:** safety. The global version is a USER decision (see below).
- **Evidence (READ):** `own_death_live` is set from a hand-kept list of about 15 parameters
  (`GoldFishRunner.cpp:2500-2607`). A new self-damage card must be added there. The Honden of Infinite Rage bug now
  being fixed is this class.
- **Cost today:** on an unlisted deck, a turn in which we die and then win counts as a win, because `PlayOutFrom`
  (`GameEngine.cpp`, ~258) checks our win before our loss. How often this happens is not measured.
- **Change:** tag parameters that make us lose or pay life, and have a check report any deck that holds one while
  unarmed. Reporting only; it changes no play.
- **Risk:** none for the report. **Effort:** S.
- **Verify:** the report should name decks such as Burn (Eidolon of the Great Revel) and Gods (Mogis, City of Brass).
- **Conflicts:** shrines-analysis edits the same stamp.

### 7. Guard the "static toughness is never negative" assumption
- **Kind:** safety.
- **Evidence (READ):** `CheckStateBasedActions` (`GameEngine.cpp` ~2500) relies on static toughness bonuses never
  being negative. No current card breaks this; the existing -X/-X effects are activations or one-shot.
- **Cost today:** none. The first static -1/-1 card would leave 0-toughness creatures alive.
- **Change:** have the loader refuse a negative static toughness value, with a message naming that function.
- **Risk:** none. **Effort:** S. **Verify:** unit test. **Conflicts:** none.

### 8. Correct stale comments and remove unused parameters
- **Kind:** simplification.
- **Evidence (READ):** `Player.h:48-56` is wrong about tokens. The hybrid-cost parser says no other card has a {2/X} pip,
  but Flame Javelin does, and its TODO at `CardDatabase.cpp:1582` is done. No card was found using
  `dies_impulse_requires_type`, `equip_scale_tough_per_equipment`, `hand_size_anthem_tough`,
  `landfall_token_keywords`, `scales_per_matching`, `splice_cost`, `bounce_all_creatures`,
  `etb_target_creature_pump_toughness`, `ripple`. Some may be nested keys, so check each before deleting.
- **Benefit:** the `Player.h` comment misleads anyone counting graveyard cards.
- **Risk:** none if each is checked. **Effort:** S. **Verify:** build and smoke. **Conflicts:** shrines-analysis
  touches the loader.

## Suggested order
After shrines-analysis lands: 5, 7 and 4(a); then 1 with 2; then 3; then 4(b). Items 6 and 8 fit anywhere.

## For the USER to consider
- **Own death as a rule for every deck.** Still open as D5 in `docs/design/analysis-Prevent Damage.md` (1464), "measure
  over all tiers before deciding". The switch `MTG_OWN_DEATH_ALL` exists, and I found no recorded result. This is not
  yet a question: someone has to run the measurement first.

## Checked and found sound (READ)
- Hybrid, two-or-colour, Phyrexian and snow cost parsing; devotion with hybrid costs.
- Card parameters against rules text: numbers compared across all cards, no mismatch found. Differences were symbol
  counts and loyalty costs. This compares numbers, not meaning.
- Legend rule, destroy cascades, Massacre Wurm, Toxic Deluge, unearth replacement, fetch-land sacrifice trigger,
  madness at cleanup, control-changed creatures going to their owner's graveyard.
- Damage and end-of-turn resets match between the real game and the rollout.

## Limits
- **Mana payment was barely reviewed.** I read its plan and searched the code, but did not trace the payer. The active
  plan (`docs/design/line-payer-plan-2026-12-24.md`, branch `wip/line-payer-20261224`) already covers its two main
  weaknesses: each cast is paid without seeing the rest of the line, and about 15 places decide payability separately.
  I have nothing to add, and this is not a clean bill of health.
- `EffectHandler` and the rollout's `apply_one` still resolve spells separately. I did not compare them card by card.
- No finding was reproduced by running a game.
