# Wild Pair deck -- combo core research (Wild Pair, Phyrexian Dreadnought; Enlightened Tutor / Sterling Grove / Lotus Bloom feed)

Read-only research against worktree `.claude/worktrees/wildpair-20261225-claude` (HEAD 14d7dac3d). No builds, no engine runs.
All line numbers are hints in that tree. Oracle text: `research/oracle.txt` only.

Deck (from `decks/Wild Pair/Wild Pair.cod`): 4 Wild Pair, 4 Phyrexian Dreadnought, 4 Hunted Horror, 4 Rhonas, 2 Ashen Rider,
1 each Griselbrand / Iona / Gisela / Arbiter / Serra's Emissary / Elderscale Wurm, 4 Enlightened Tutor, 1 Sterling Grove,
4 Lotus Bloom, lands (incl. Rushwood Grove x4, Hollow Trees x2, Subterranean Hangar x3 storage lands).

P+T classes (printed, oracle.txt): **24** = Dreadnought (only). **14** = Hunted Horror, Griselbrand, Iona, Serra's Emissary,
Elderscale Wurm. **10** = Rhonas (legendary, x4), Ashen Rider, Gisela (legendary), Arbiter. So Wild Pair off a cast
Dreadnought can only find Dreadnought; off a 14 one of five names; off a 10 one of four names (a second Rhonas/Gisela is a
legend-rule duplicate).

---------------------------------------------------------------------------------------------------------------------
## Q1. Existing machinery

### Enter cascades (shared by both worlds)
* `SpellEffects.h:1301-1328` documents THE TWO ENTER CASCADES: `FireEtbWatchers` (OTHER permanents watching an entry) then
  `FireOwnEtbTriggers` (the entrant's own "When this enters"). Every put/cast site calls both, in that order.
* `FireEtbWatchers` definition `SpellEffects.h:14979` (~1.7K lines, deck-stamp gated blocks). `FireOwnEtbTriggers`
  wrapper `SpellEffects.h:18586` (body `FireOwnEtbTriggersBody` 16739); champion / Vexing Devil / Fleshbag "sacrifice ...
  unless"-style own triggers are resolved in the wrapper after the body (18612-18617).
* **Executor cast resolution:** `EffectHandler::EnterBattlefield` `EffectHandler.cpp:86`. Pushes the permanent (213),
  `FireEtbWatchers` (226), then RE-FINDS the entrant by `m_number` and calls `FireOwnEtbTriggers` only if it is still on
  the battlefield (235-243). `entry.cast_from_hand` is in scope.
* **Rollout cast resolution:** `TurnSolver.cpp` apply_one creature branch: push 89496, `FireEtbWatchers` 89520, re-find +
  `FireOwnEtbTriggers` 89531-89540. Noncreature branch 90748/90799. Local `cast_from_hand` computed at 88096
  (`!from_top && !from_exile && !cast_card->m_is_staged`).
* **Non-cast puts:** `PutCreatureCardOntoBattlefield` `SpellEffects.h:20204` (Garruk -3/-7 emblem): push, FireEtbWatchers,
  FireOwnEtbTriggers, legend rule, zero-toughness sweep. Also `PerformTutorToBattlefield` 6298 (Pod/Chord/Natural Order,
  `require_mv`), Vial puts (AIEngine.cpp:6207 / TurnSolver.cpp:86007).
* Fixed trigger order = **watchers first, then the entrant's own ETB**, all resolved immediately and depth-first. A
  trigger created during a resolution (a put creature's own ETB) resolves before the outer cascade continues = exactly
  the LIFO stack for triggers created mid-resolution. There is no general trigger-ORDER model; specific order choices are
  modelled ad hoc as pins (Flamekin Harbinger vs Risen Reef look-top ORDER entries, `Plan::look_top_pins`, DECISIONS.md
  row "dig (reuse: TRIGGER ORDER, CR 603.3b)"), or folded with a written commutation/dominance argument (cast triggers:
  `SpellEffects.h:9675-9686`, Cinder Pyromancer / extort / Garruk emblem "the fixed order is an identity").

### Closest precedent for Wild Pair: Garruk, Caller of Beasts' -7 emblem
`SpellEffects.h:25796-25897` (`GarrukEmblemTutorSpec`, `GarrukEmblemCandidates`, `ResolveCreatureCastTutorEmblem`):
"Whenever you cast a creature spell, you may search your library for a creature card, put it onto the battlefield, then
shuffle." Pick SEARCHED on the IN-PLAN land-search pin stream (`ConsumeScriptedLandSearchPin`, 4650; "the Karametra
shape"): pin -1 = provider front rank 0; 0..kLandSearchPinMask-1 = rank r of distinct library creature names AT RESOLUTION
(clamped to last, "a duplicate, never a whiff"); `kLandSearchPinMask` = DECLINE (no search, no shuffle). Human play:
`g_play_tutor_chooser` over every distinct name + fail-to-find (human-only, PROVISIONAL), -1 = decline. Put via
`PutCreatureCardOntoBattlefield`, then `ShuffleAfterSearch`. Fan sizing: `TurnSolver.cpp:120509-120580` (one ordinal per
creature `CastFromHand` while the emblem is held; values = every rank + decline).
Difference for Wild Pair: it is an ENTER trigger (resolves after the creature is on the battlefield, not before the spell),
has an intervening "if you cast it from your hand", and a total-P+T filter.

### Other machinery
* No existing "whenever a creature enters ... search for a creature" watcher. Pod (`Birthing Pod` cards.json 8724,
  `PerformPodActivate`, plan variant per (victim, fetch) + "(no fetch)") and Chord (`tutor_to_battlefield_single` +
  `tutor_mv_max_is_x`) are activations/spells, not triggers. Elvish Harbinger is tutor_to_top ETB.
* Cast-provenance: `StackEntry::cast_from_hand` `GameState.h:211` (Apex of Power gate). **It defaults TRUE** and only
  impulse/staged/top/exile hand casts stamp it (AIEngine.cpp:12433; rollout 87629/88096). Free casts
  (`EffectHandler.cpp:1785-1803`, cascade/ripple/readiness) and graveyard casts (`AIEngine.cpp:6803-6809`,
  flashback/escape) leave it TRUE unless the card has rebound. Rollout: graveyard casts need `&& !from_graveyard`
  (91081 does exactly that); `cascade_hit_free` (87601) casts likely also keep `cast_from_hand` true. **So the flag is
  not a faithful "cast from hand" today.** Irrelevant for THIS deck (every creature cast is from hand; Lotus Bloom's
  off-suspend cast is not a creature; Griselbrand draws to hand), but Wild Pair's reader must not rely on it unfixed.
* On-cast triggers: `FireOnCastTriggers` `SpellEffects.h:9144`, every cast site in both worlds. Not the right hook for
  Wild Pair (it is an enters trigger), but the right place to see "a spell was cast".
* Tutor filters: `TutorNumericFilterOk` `SpellEffects.h:3247` (tutor_max_mv, `tutor_exact_mv` -- "only ever set on
  ApplyTransmute's synthesized params", max toughness/power, required subtype, nonlegendary). Applied at every tutor
  filter site incl. `GenericTutorList` (`DecisionProviders.cpp:2438`) and `TutorPutTargetMatches` (3289).
  `CardMatchesTypeName("Artifact")` = `HasType(Artifact)` (3182) -> artifact creatures match.
* Shuffle: `ShuffleAfterSearch` `SpellEffects.h:3377`: CRN reshuffle `Library::ShuffleByKey(seed)` keyed on
  (game_seed, shuffle ordinal, salt, card m_number); search evaluation uses `shuffle_salt_search` vs executor
  `shuffle_salt` (equal by default -> lockstep; `g_shuffle_eval` decoupling instrument). `WhiffShuffle` 4425.
* Sacrifice: `SacrificePermanentAt` 24047 (single, shared chokepoint: owner's gy, attachments off,
  `FireSacrificeWatchers`, `OnCreatureDies`, lord SBA). Simultaneous removal-then-deaths: devour
  `ApplyDevourAsEnters` 27540 + `FireDeferredDevourDeaths` (DevourDeath records), `DestroyRemoveTogether/FireTogether`
  25300ff. Victim folds: `SacReadinessBaseKey` / `SacReadinessVictimReps` 66852-66900 (IDENTITY fold = Birthing Pod
  death-equivalence key + attachments; READINESS dominance).
* Subset choice at an enter: Sin's counter harvest (`ApplyCounterHarvestAsEnters` 14836, `CounterHarvestPinScope`,
  "@H<n>,<n>" cast pin, provider `CounterHarvestDefault` for non-cast routes, human `g_play_dragon_chooser` multi-pick).
  Its pin rides the CAST only -- a put (Wild Pair's fetched Dreadnought!) takes the provider default, which would be an
  in-window greedy for Dreadnought. The right precedent for a choice inside a cast OR put cascade is the **Prophets
  champion per-event ordinal stream** (`Plan::champion_pins`, `ConsumeProphetsChampionPin` 16710, fan
  `TurnSolver.cpp:121438-121528`: "Each event gets its own ordinal", rank values, decline, width upper bound from the
  provider, clamp + post-apply dedup) and champion's own "sacrifice it unless" resolver `ResolveChampionEtb` (~44990;
  `if (ci < 0) return;` when the champion already left; unpinned census hook `g_champion_unpinned_hook`).
* Second main: `GoldFishRunner::DeckUsesSecondMain` `GoldFishRunner.cpp:59`; devour precedent ~169-189
  (`MTG_FUNGUS_M2_DEVOUR`: "devour and lose those attacks or do not devour"), Pod 151-159.

---------------------------------------------------------------------------------------------------------------------
## Q2. Wild Pair -- faithful design

### Resolution site (both worlds, one function)
New `ResolveWildPairTriggers(GameState&, int controller, int entrant_number)` in SpellEffects.h (beside the Garruk emblem),
called at the two CAST-enter sites **between `FireEtbWatchers` and the entrant re-find for `FireOwnEtbTriggers`**:
* executor `EffectHandler::EnterBattlefield` after line 226, gated `entry.cast_from_hand` (after the free/graveyard fix);
* rollout apply_one creature branch after 89521 (and the noncreature branch after 90748, gated on the entrant now being a
  creature -- an animated enchantment/artifact spell is "a creature enters"), gated on the shared cast-from-hand
  predicate.
Why not inside `FireEtbWatchers`: (1) it has no cast provenance; (2) **stale index hazard** -- Wild Pair's put can lead
(via Dreadnought #2's own trigger) to the entrant being sacrificed, erasing from `state.battlefield`, and every watcher
block after it in FireEtbWatchers indexes `state.battlefield[entered_index]`. Placing it after the watchers (re-find by
m_number afterwards, which both sites already do) avoids both. Order among simultaneous watchers = controller's choice;
no other creature-enter watcher in this deck -> identity.

Body:
1. Snapshot X = live P + live T of the entrant (`CombatPowerOf` + `LethalToughness`, SpellEffects.h 36860/36917 -- the
   "as it exists on the battlefield" ruling; counters, pumps, lords, Auras included).
2. Count Wild Pairs the controller controls NOW (each triggers; snapshot the count -- a WP that leaves mid-cascade still
   resolves its trigger; none can leave in this deck).
3. For each instance: consume one ordinal (`ConsumeScriptedLandSearchPin`, Garruk shape). Re-read X if the entrant is
   still on the battlefield, else use the snapshot (LKI ruling). Decline pin -> event, no shuffle. Else candidates =
   `RankedTutorCandidates(provider, state, me, spec)` with a synthesized spec {tutor_types Creature,
   tutor_to_battlefield_single, tutor_optional, tutor_shuffle_after, NEW `tutor_exact_total_pt = X`} deduped by name
   (identity fold: two copies of one card are one choice). Rank r clamped to last. Remove from library,
   `PutCreatureCardOntoBattlefield(..., "Wild Pair", ...)` (FireEtbWatchers + FireOwnEtbTriggers + legend rule), then
   `ShuffleAfterSearch`, inside `SearchPutTriggerScope`. The put is NOT a cast -> it can never retrigger Wild Pair (no
   loop) and no cast trigger fires.
4. Library card P/T = PRINTED (no continuous effect applies in a library; the Triskelion ruling): the new conjunct in
   `TutorNumericFilterOk` reads `card.m_power + card.m_toughness` of the DEFINITION card; a card without P/T fails.
5. Intervening-if: checked at trigger (the gate) and resolution (cannot change).
6. Human play: `g_play_tutor_chooser` (source "Wild Pair"), choices = every distinct legal name + fail-to-find; -1 =
   decline. **Bucket A** (the Garruk emblem `tutor_etb` row, DECISIONS.md:269).

### Search enumeration
Reuse the in-plan land-search stream exactly like the emblem (TurnSolver.cpp ~120535): per base plan, ordinals =
sum over its creature `CastFromHand` actions of (Wild Pairs on the battlefield at the node + Wild Pairs cast earlier in
the plan); values = ranks 0..(max distinct names over the X classes the plan can produce, from the library) - 1, plus
`kLandSearchPinMask` (decline). Over-sizing is harmless (clamp + post-apply dedup). Gate on Wild Pair presence (node or
plan) so nothing fans otherwise. Mid-turn draws (Griselbrand) re-solve through existing breakpoints. The deck stamp that
arms the land-search fan (`deck_has_land_search`, GoldFishRunner.cpp:2370) must include the new param (the emblem's
route). Fail-to-find (search, put nothing, shuffle): human-only, the Chord / Sterling Grove / Garruk convention
[PROVISIONAL] -- differs from decline only by a shuffle the search evaluates under its own salt.

### Shuffle / clairvoyance
`ShuffleAfterSearch` CRN keyed shuffle; executor and search lockstep by default. Decline = no shuffle (a real, distinct
outcome, which is why the decline is searched).

### Instant-speed response clause [inert/PROVISIONAL]
The ruling that P/T "might have been affected while the triggered ability was on the stack" -> Rhonas's {2}{G} pump in
response could turn a 10 into 12/14 (two pumps on a 5/5 = 14 -> Griselbrand etc. for 6 extra mana). The engine has no
priority window between trigger and resolution. Deferral PROVISIONAL (USER): six mana to convert a 10-class fetch into a
14-class fetch is never better than casting the 14 directly in this deck... (NOT proven inert -- state honestly as a
modelled-out response window; a bracket note.)

---------------------------------------------------------------------------------------------------------------------
## Q3. Phyrexian Dreadnought

### Trigger
New own-ETB param `etb_sacrifice_unless_sac_total_power: 12`, resolved in the `FireOwnEtbTriggers` wrapper (18586) after
the body, beside champion/Vexing Devil/Fleshbag (same placement reasons: out of the body's early returns). Every entry
route (cast, Wild Pair put, Vial, Pod...) reaches it -- essential, because the key line's choice is made by the PUT
Dreadnought.

Resolver `ResolveSacUnlessTotalPowerEtb(state, controller, entrant_number, threshold)`:
* Entrant gone -> return (both enter sites already skip FireOwnEtbTriggers when the entrant left; ruling "may still choose
  either": sacrificing others for a gone Dreadnought is strictly dominated, so skipping = the dominant choice).
* Menu (computed AT RESOLUTION): option "sacrifice it" (always legal; forced when no subset reaches 12) + the
  keep-subsets: subsets S of OTHER creatures we control with sum `CombatPowerOf` >= threshold (Dreadnought itself never
  in S -- including it is identical to "sacrifice it"). Rhonas is a legal victim (indestructible does not stop sacrifice).
* Pick: one ordinal per resolution from a NEW per-event stream (Prophets champion shape, `Plan::<name>_pins`;
  -1/past-end = provider front; k = menu[min(k,size-1)]). Unpinned inside the search window must be counted (census
  hook like `g_champion_unpinned_hook`) so the no-greedy audit sees it.
* Apply simultaneously (ruling): remove every victim first (devour Phase 2 shape, DevourDeath records, owner's gy,
  unearth replacement, attachments off), `FireSacrificeWatchers` per victim, then the deaths (`FireDeferredDevourDeaths`
  shape) -- so Ashen Rider's dies trigger resolves after all sacrifices. "Sacrifice it" -> `SacrificePermanentAt`.
* Human play: **Bucket A** reuse of the `dragon` multi-pick (Sin's harvest, `g_play_dragon_chooser`): every own creature,
  provider pick preselected; a reply whose total power < 12 (or empty) = "sacrifice Dreadnought" (narrated). Alternative:
  devour's one-at-a-time `sacrifice` prompts (DECISIONS.md:144) -- worse fit (no count to iterate).

### Folds (classification)
* IDENTITY fold (sound, ON): victims compared by `SacReadinessBaseKey` (name, MV, effective P/T, counters, token,
  animation, attachments) + readiness (tapped, entered_this_turn); two subsets equal up to relabelling = one option.
* READINESS dominance (sound, ON; the `SacReadinessVictimReps` argument): within one base identity sacrifice the weak copy
  first. Post-combat (main 2) readiness no longer matters this turn and copies equalise at untap -> stronger fold there.
* MINIMALITY (sound ONLY conditionally): a superset of a feasible subset differs only by extra bodies dying. Dominated
  iff every extra victim's death is unobservable. In this deck: no sacrifice watchers, no morbid/gy-count readers, no
  reanimation; the ONLY dies trigger is **Ashen Rider's "exile target permanent"**. So: offer inclusion-minimal subsets,
  PLUS minimal subsets augmented by Ashen Rider copies (a "free exile"), unless the Ashen Rider topic proves that exile
  inert vs the passive opponent (Centaur tokens never block per the passive-opponent model -- see Forbidden Orchard's
  oracle bracket "The passive opponent does not block"). Implement as a predicate `DeathIsUnobservable(victim)` so the
  fold stays sound for any future card. Provider pruning beyond this = lossy, default OFF, USER decision.
* Menu size: powers here are 12/7/5 (plus pumps); a board of <= 8 creatures has a handful of minimal subsets.

### Trigger ordering with Wild Pair -- the engine's fixed order is a SOUND ORDER FOLD for this deck
Cast Dreadnought #1 with Wild Pair out: WP's trigger and #1's own trigger are simultaneous (CR 603.3b, we order them).
Engine order (watchers -> Wild Pair resolves FIRST, then own ETB):
WP fetches #2 -> #2 enters (put, no WP) -> #2's trigger resolves immediately (LIFO-correct): sacrifice #1 (power 12) ->
back in #1's cascade, #1 is gone -> its trigger is skipped (= "choose either, nothing happens"). Net: one 12/12 trample
for {1}, library -1 Dreadnought, shuffled. Exactly the good line.
Proof the reverse order (own ETB first) never does better: let A = WP-first, B = own-first.
B's outcomes: (b1) #1 sacrificed, then WP (LKI 24) fetches #2, #2 keeps by sacrificing other-set S2 or dies; (b2) #1 kept
via other-set S1, WP fetches #2, #2 keeps via S2 (may include #1) or dies. A reproduces each with at most the same
sacrifices: b1 -> A: #2's trigger sacrifices #1, #1's trigger skipped (keeps S2 alive: strictly better or equal);
b2 -> A: #2's trigger takes S2' = S1 or #1, #1's trigger takes S2 (relabelling #1<->#2, identical cards); any b2 with #1
in S2 maps to "sacrifice #1 at #2's trigger" keeping S1. A's option set covers B's up to relabelling. The library search
does not depend on the sacrifices (no gy/count reader; the fetch reads the entrant's P+T only). Other own-ETB creatures in
the deck commute with the WP fetch (Hunted Horror's opponent tokens, Ashen Rider's exile, Arbiter's life set,
Elderscale's life floor; Iona/Emissary choices are as-enters replacements, not triggers). So the fixed order is an
identity/dominance fold, default ON, recorded with this proof in the code comment (deck-scoped: a future list with an
own-ETB that changes the entrant's P/T or reads the library would need re-proof).
Multiple Wild Pairs: each resolves in turn; the nested put's own trigger always resolves before the next WP trigger --
the real stack order. The second WP uses LKI 24 if #1 was sacrificed -> fetches #3, whose trigger needs 12 power again.
Human play: the order prompt is NOT offered [PROVISIONAL, USER]: it is dominated (above); offering it would need the
Wild Pair trigger deferred past FireOwnEtbTriggers (the Flamekin/Reef `look_top` ORDER precedent shows the shape).

### Lone Dreadnought
Without Wild Pair: keep only by sacrificing >= 12 power of others (Hunted Horror 7 + Rhonas 5; two Horrors; Griselbrand +
Rhonas...). Main-2 matters (below). Casting a Dreadnought that must die and no WP will see it is weakly dominated by
holding it (no cast-count / gy readers; cleanup discard can bin it equally) -- a SOUND provider prune candidate, but it
must be evaluated in plan order (fodder or WP cast earlier in the same plan), so `PlanListAdmit`-level, not
`OffersCastNow`. Optional; low value (one extra variant).

---------------------------------------------------------------------------------------------------------------------
## Q4. Enlightened Tutor / Sterling Grove / Lotus Bloom (already implemented)
* Enlightened Tutor cards.json 2969: `tutor_to_top`, `tutor_types [Artifact, Enchantment]`. Targets here: Wild Pair, Lotus
  Bloom, Phyrexian Dreadnought (artifact creature -> matches, `CardMatchesTypeName` 3182), Sterling Grove.
  `GenericProvider::TutorCandidates` (`DecisionProviders.cpp:2457`) = every distinct legal library name (GenericTutorList
  2406). The searched tutor axis scores every name (no width, DecisionProvider.h:4048). Upkeep window (before the draw)
  = `GameEngine::UpkeepTutorOptions`, searched both worlds (per Sterling Grove's oracle bracket).
* Sterling Grove cards.json 20929: `sac_tutor_top_cost {1}`, `sac_tutor_top_types [Enchantment]` -> finds Wild Pair (the
  only other enchantment). Main-phase activation (variant per candidate) + upkeep window. Its shroud on our other
  enchantments is inert here (nothing of ours targets an enchantment; Ashen Rider's exile is "target permanent" and would
  never want our Wild Pair).
* Lotus Bloom cards.json 3499: suspend 3 -> arrives T+3, cast off suspend (not from hand, not a creature -> no WP
  trigger), sac-for-mana on demand (3 of one colour) via the payer. Feeds Wild Pair's {4}{G}{G}.
* **ROUTING HAZARD (must fix before any of this is searched right):** `DetectDecisionProvider`
  (`DecisionProviders.cpp:~39690-41047`) would route this deck to **StorageLandsProvider** (`storage_lands` = a GREEN
  storage land -- Rushwood Grove / Hollow Trees, 40124; returns at ~40841, before `enchanted_evening` (Sterling Grove's
  `grants_other_enchantments_shroud`, 40126) and long before `anti` (Enlightened Tutor's `tutor_to_top`, 40728)).
  StorageLandsProvider carries the Drop of Honey prune, the 5i discard buckets and `StorageAmount::PlanExact`. The deck
  needs its own `WildPairProvider` (DeckProvider derivation) with a signature from the two NEW params
  (Wild Pair's + Dreadnought's), routed ABOVE `storage_lands`. Storage activation amount (All vs PlanExact) is a per-deck
  USER rule -- question for the user (default: the generic All).

## Q5. Non-hand creature casts in this deck
None. Griselbrand draws to hand (later casts are from hand). Lotus Bloom's off-suspend cast is an artifact. No cascade,
flashback, escape, Vial, or "cast from exile" cards. So the cast-from-hand gate is always true for this deck's creature
casts; it must still be faithful for other decks (Gap 1).

## Q6. Second main (2c-bis) -- YES, for Dreadnought
* Post-combat Dreadnought: attack with Hunted Horror + Rhonas (or any fodder), then in main 2 cast Dreadnought and
  sacrifice the creatures that already dealt damage. Pre-combat the same cast costs those attacks (Dreadnought is
  summoning sick). The devour shape exactly -> add the new param to `DeckUsesSecondMain` (GoldFishRunner.cpp ~169-189
  precedent). Also Wild Pair: a pre-combat cast creature/fetch can ENABLE Rhonas's attack (needs another power >= 4
  creature), so main 1 matters too; both mains are real.
* Main-1 vs main-2 placement of Dreadnought is a USER-owned decision if any restriction is proposed (CLAUDE.md); default:
  search both, no restriction.

## Q7. What the deck's DecisionProvider should own
| Decision | Engine part (sound, default ON) | Provider part |
|---|---|---|
| Wild Pair fetch target | name dedup (identity); decline always offered; rank clamp | ORDER of TutorCandidates for the WP spec (front = leaf/horizon default, e.g. Dreadnought for 24, the best 14 first). Optional LOSSY prune: drop a duplicate legend (Rhonas/Gisela already out) -- default OFF, USER |
| Dreadnought sacrifice set | identity+readiness fold; minimality with the `DeathIsUnobservable` guard (Ashen Rider kept unless proven inert) | ORDER of the menu (front = horizon default, e.g. least attack value lost); any further restriction LOSSY, OFF, USER |
| Trigger order WP vs own ETB | fixed watchers-first = proven dominance fold | none |
| Enlightened Tutor / Grove target | every legal name | ordering only (generic = library order) |
| Dreadnought cast that must die | -- | optional SOUND plan-level prune (PlanListAdmit), ON if added |
| Main-2 placement | both mains searched | any restriction = USER decision |
Human play must bypass every provider restriction (unpruned).

---------------------------------------------------------------------------------------------------------------------
## cards.json drafts (edit textually; never json.dumps)

### Wild Pair (Tier 3: new trigger + search axis)
```json
  {
   "name": "Wild Pair",
   "mana_cost": "{4}{G}{G}",
   "types": [
    "Enchantment"
   ],
   "subtypes": [],
   "keywords": [],
   "oracle_text": "Whenever a creature enters, if you cast it from your hand, you may search your library for a creature card with the same total power and toughness, put it onto the battlefield, then shuffle. [CAST-FROM-HAND ENTER TRIGGER (cast_creature_enter_tutor_same_total_pt): resolved by ResolveWildPairTriggers at the two CAST-enter sites (EffectHandler::EnterBattlefield / apply_one), after the other enter watchers and before the entrant's own ETB, once per Wild Pair we control; a creature put onto the battlefield (by Wild Pair itself, Pod, Vial) or cast from anywhere but the hand does not trigger it. X = the entrant's live power + toughness as it exists on the battlefield (last-known if it has left). The search is SEARCHED on the in-plan land-search pin stream (the Garruk emblem shape): every distinct library creature name whose PRINTED power + toughness equals X (copies fold), and the DECLINE (no search, no shuffle); the found card is PUT (not cast: no retrigger), full enter cascade and legend rule, then the library is shuffled. ORDER vs the entrant's own enter trigger: Wild Pair resolves first -- a proven dominance fold for this list (cast Phyrexian Dreadnought: Wild Pair puts a second, whose trigger sacrifices the first). [PROVISIONAL: the fail-to-find (search, find nothing, shuffle) is offered to the human only, the Garruk emblem / Chord convention.] [PROVISIONAL: no priority window between the trigger and its resolution, so a Rhonas pump in response cannot change X.] Human play: the tutor dialog (every legal name, fail-to-find, decline).]",
   "template": "custom",
   "parameters": {
    "cast_creature_enter_tutor_same_total_pt": true
   }
  },
```

### Phyrexian Dreadnought (Tier 3: new own-ETB with a searched subset choice)
```json
  {
   "name": "Phyrexian Dreadnought",
   "mana_cost": "{1}",
   "types": [
    "Artifact",
    "Creature"
   ],
   "subtypes": [
    "Phyrexian",
    "Dreadnought"
   ],
   "keywords": [
    "Trample"
   ],
   "power": 12,
   "toughness": 12,
   "oracle_text": "Trample\nWhen this creature enters, sacrifice it unless you sacrifice any number of creatures with total power 12 or greater. [Trample recorded on the card (inert: the passive opponent never blocks). ENTER TRIGGER (etb_sacrifice_unless_sac_total_power 12), resolved in FireOwnEtbTriggers on EVERY entry route (a cast, a Wild Pair put), both worlds. The choice is made on RESOLUTION and is SEARCHED on its own per-event ordinal stream (the Wanderwine Prophets champion shape): 'sacrifice it' (forced when no set reaches 12) or a set of OTHER creatures we control whose summed power (CombatPowerOf) is 12 or more -- Rhonas included (indestructible does not stop a sacrifice). The sacrifices are simultaneous: every victim leaves, then the death triggers resolve (Ashen Rider's exile). Sound folds: identical bodies in the same readiness state are one option; a superset of a working set is offered only when an added victim's death is observable (Ashen Rider). If Dreadnought has already left when the trigger resolves (sacrificed to a second Dreadnought's trigger) nothing further is sacrificed -- the dominant choice of the either-option ruling. Second main enabled: attack, then sacrifice the attackers to a post-combat Dreadnought. Human play: a multi-pick over our creatures; fewer than 12 power = sacrifice Dreadnought.]",
   "template": "custom",
   "parameters": {
    "etb_sacrifice_unless_sac_total_power": 12
   }
  },
```
(Param names are proposals; check `CardDatabase.h` parse code for the JSON-key conventions when implementing.)

---------------------------------------------------------------------------------------------------------------------
## C++ change list
| # | File / site | What | World |
|---|---|---|---|
| 1 | `CardDatabase.h` CardParams + parser | `cast_creature_enter_tutor_same_total_pt` (bool), `etb_sacrifice_unless_sac_total_power` (int), `tutor_exact_total_pt` (int, synthesized-spec only, -1 default) | -- |
| 2 | `SpellEffects.h:3247` `TutorNumericFilterOk` | conjunct: `tutor_exact_total_pt >= 0` -> printed P+T must equal it (no P/T = fail) | both |
| 3 | `SpellEffects.h` near 25844 | `WildPairTutorSpec(X)`, `WildPairCandidates(state, me, X)`, `ResolveWildPairTriggers(state, me, entrant_number)` (Garruk emblem body + X filter + LKI snapshot + per-instance ordinal) | both |
| 4 | `EffectHandler.cpp:226` / `TurnSolver.cpp:89521` (+90748 if the entrant is a creature) | call (3) gated on cast-from-hand | executor / rollout |
| 5 | `EffectHandler.cpp:1785-1803`, `AIEngine.cpp:6803-6809`, rollout `cascade_hit_free` / `from_graveyard` | make cast provenance faithful: one shared predicate (e.g. on `CastAnnouncement::Zone`) and `cast_from_hand=false` on free and graveyard casts (moves Apex-of-Power-cascaded play if any deck has it: a rules fix, accept GT) | both |
| 6 | `SpellEffects.h` FireOwnEtbTriggers wrapper 18586 | `ResolveSacUnlessTotalPowerEtb` (menu, folds, pin, simultaneous sacrifice, human multi-pick, unpinned census) | both |
| 7 | `TurnSolver.h` Plan + `TurnSolver.cpp` | new per-event pin vector (Prophets `champion_pins` template: plan hash 35826/37474, SamePlan 70876, IsApplyEmptyPlan 36293, axis variant 36372, census/dedup keys, ContPins carry, scoped installer like `ScriptedProphetsChampion` 85181, fan ~121438) | rollout (search) + executor plan apply |
| 8 | `TurnSolver.cpp` ~120509 | land-search in-plan fan: Wild Pair ordinals (count WPs on board + cast earlier in plan, per creature cast) | search |
| 9 | `GoldFishRunner.cpp` ~2370 / 59 | deck stamps (`deck_has_land_search` via the WP param; a `deck_has_sac_power_etb` stamp); `DeckUsesSecondMain` += Dreadnought param | setup |
| 10 | `DecisionProviders.h/.cpp` | `WildPairProvider : DeckProvider`, signature on the two new params, routed ABOVE `storage_lands` (~40841); TutorCandidates ordering for the WP spec; Dreadnought menu ORDER hook (new virtual, default = engine order) | provider |
| 11 | `main.cpp` emitters / `tools/play/DECISIONS.md` / `audit_viewer_decisions.py` MANIFEST | rows: Wild Pair -> `tutor` (reuse), Dreadnought -> `dragon` multi-pick (reuse) | viewer |
| 12 | (optional) projections | the this-turn lethal / Rhonas-attack projections do not credit a Wild Pair put enabling Rhonas; ordering-only, note as known projection gap | search ordering |
