# Analysis ledger: Indestructible Control (1v1 W/U/r prison-control)

The USER's list (added 2026-12-28 on `wip/new-decks-20261228`), worked on `wip/ctl-indestructible` (worktree
`.claude/worktrees/indestructible`; agent tag `indestructible`). Duel-only by the X-2 ruling (control decks stay out of
goldfish; like every other control deck it has no goldfish suite rows and no `modes.json` marker).

**The list (60):** 3 Elspeth, Sun's Champion; 3 Tezzeret, Betrayer of Flesh; 4 Boros Signet; 2 Coldsteel Heart;
4 Talisman of Creativity; 1 Sol Ring; 4 Memory Lapse; 2 Force Spike; 2 Spell Pierce; 3 Austere Command; 1 Farewell;
4 Supreme Verdict; 2 Armageddon; 4 Ruination; 4 Darksteel Citadel; 8 Island; 5 Plains; 2 Razortide Bridge;
2 Rustvale Bridge.

**The idea (verified against the list):** 21 lands + 11 rocks = 32 mana sources. 8 of the lands (4 Citadel, 4 Bridges)
are INDESTRUCTIBLE artifact lands and all 11 rocks are non-lands, so 19 of the 32 sources survive its own Armageddon and
all 19 + the 13 basics survive its own Ruination (our nonbasics are all indestructible). The wipes are therefore
asymmetric: Ruination is one-sided (only the opponent's nonbasics die), Armageddon leaves us ~40% of our mana base plus
every rock in play. Supreme Verdict / Austere Command (creatures modes) / Farewell clear the board; the counters are all
cheap soft counters (tempo, best early). Win conditions: Elspeth (+1 three Soldiers a turn; -3 kills power >= 4) and
Tezzeret (-2 makes a 4/4 out of an artifact -- on a Darksteel Citadel or a Bridge that is a 4/4 INDESTRUCTIBLE land
creature that survives our own Verdict, Austere Command and Elspeth -3; +1 loots; -6 emblem draws per artifact tap).

## Stage 1: coverage (2026-12-28)

Missing at `feature/control-mode` 964e04b20: Tezzeret, Betrayer of Flesh; Boros Signet; Talisman of Creativity;
Force Spike; Spell Pierce; Austere Command; Armageddon; Darksteel Citadel; Razortide Bridge; Rustvale Bridge. Present:
Elspeth, Coldsteel Heart, Sol Ring, Memory Lapse, Farewell, Supreme Verdict, Ruination, the basics.

## Stage 2: research drafts + implementation (2026-12-28; ALL UNBUILT by USER direction, see Stage 5)

Drafts: `logs/control-decks/Indestructible Control/*.json` (one per card, research-brief format) and
`draft-index-entries.json` (entries for the integrator's `draft-index.json`). Oracle text from Scryfall.

| Card | Tier | Model | Commit |
|---|---|---|---|
| Tezzeret, Betrayer of Flesh | 3 | +1: real draw 2, then a SEARCHED discard over {one artifact card} U {any two cards} (one ActivateLoyalty per candidate rank, identical copies folded, provider orders only); -2: permanent base-4/4 artifact-creature animation (layers 4 + 7b through the P15 refresh; Vehicle keeps printed P/T; an artifact land stays a land and is summoning-sick by control), target SEARCHED per identity class, no zero-target action; -6: per-player emblem drawing per artifact tapped in a committed payment, on attack, and (review fix) on the destroy-all pre-float. Static NOT modelled (IC-8). | 3b9fee6a2 (sub-agent; cherry-picked from `wip/ctl-indestructible-tez` 7db685fea), review fixes cd2ad4f8e |
| Boros Signet | 1 | Izzet Signet's ramp_filter rock, produces R W | 49540ba73 |
| Talisman of Creativity | 1 | mana_rock + tap_self_damage 1 + produces U R C (painland model; PainForTap is source-generic) | 49540ba73 |
| Force Spike | 1 | counter_unless_pays 1, goldfish_inert | 49540ba73 |
| Spell Pierce | 1 | the IDENTICAL entry `wip/ctl-delver` adds (same insertion point, before Jwari Disruption) | 49540ba73 |
| Armageddon | 1 | P2 destroy_all_types [Land] (DF/DN pre-float axis for free) | 49540ba73 |
| Austere Command | 2 | four new ModalModes (DestroyAllArtifacts / Enchantments / CreaturesMvLe3 / CreaturesMvGe4), choose exactly 2 -> 6 searched plans; printed-order P2 destroys; P2's FLOAT/NO-FLOAT axis read off the plan; sweeper readers updated | 49540ba73 |
| Darksteel Citadel | 1 | Artifact Land + printed Indestructible, produces C | 49540ba73 |
| Razortide / Rustvale Bridge | 1 | as Citadel, produces W U / R W, enters tapped | 49540ba73 |

mtg-rules review (by reading; an independent read-only reviewer agent traced every hunk and test): no compile errors,
no failing assertions and no lockstep breaks found. Its rules findings were fixed (emblem draws on pre-float taps;
Tezzeret's animation re-adds the Artifact type) or are recorded as gaps below. Its +1-width note: the fan width is
sized from the hand plus the top `amount` library cards, an upper bound because the activation trails the plan's casts
and a cast only removes hand cards; a plan that ADDS a hand card before the activation (none in this list) could make a
rank unreachable -- recorded (IC-G6).

## Stage 2b: routing (2026-12-28)

`IndestructibleControlProvider` (empty DeckProvider derivation, the Generic surface until the USER rules) +
`IndestructibleControlDuel` (skeleton DuelBase). Signature: Tezzeret, Betrayer of Flesh / Austere Command / Darksteel
Citadel -- in no other list under `decks/` (grep, including every list on `wip/new-decks-20261228`). Checked BEFORE Red
Land Destruction in `ControlDeckProvider`, because the list holds Ruination (RLD's signature) and would otherwise ride
`RedLandDestructionProvider` (the trap that made Windows CI red on 2026-12-27). `test_ctl_routing.cpp`: the embedded
60-card list + the CtlDecks row (cut-one-signature test covers all three terms); `test_indestructible_control.cpp`
also pins the file's routing and that Red Land Destruction still routes to its own provider. Delver Counterspell's
routing inserts at the top of the same function; mine sits just above the RLD line, so the two merge without overlap.

## Stage 3: provider design drafts (USER-owned; NOT adopted -- every item is a QUESTION, defaults in force)

Written as questions in `docs/design/control-decks-user-questions.md`, section "Indestructible Control" (IC-0 .. IC-9).
Summary:
- **IC-0 cast order** (full list, one per position): rocks (Sol Ring, Boros Signet, Talisman, Coldsteel Heart) ->
  Armageddon -> Ruination -> Supreme Verdict -> Austere Command -> Farewell -> Tezzeret cast -> Tezzeret ability ->
  Elspeth cast -> Elspeth ability; counters response-only. Spine: rocks before the land wipe (their mana survives; the
  wipe's FLOAT pays the walkers -- the BC-2 Jokulhaups precedent), wipes before walkers (Elspeth's tokens made after a
  Verdict live).
- **IC-1 main 1 vs main 2** (X-1): wipes and walkers in main 2 unless the line attacks this turn (a Tezzeret 4/4 on a
  Citadel held since the turn began attacks at once; Verdict before our own attack never helps us).
- **IC-2 discard buckets** (USER doctrine), **IC-3 mulligan via buckets**, **IC-4 Austere Command mode ORDER** (ordering
  only, per opponent), **IC-5 Armageddon premise-checked prune** (default OFF, a lossy prune needing data + the USER),
  **IC-6 basics vs Burn against our own Armageddon**, **IC-7 counters per opponent (ordering)**, **IC-8 Tezzeret's
  static**, **IC-9 Tezzeret -2 on opposing artifacts in the duel**.

### Deck plan (inference; what the search should find, not a rule)

- **Turns 1-3:** land, Force Spike / Spell Pierce up on the opponent's turns 1-3 (both die fast: a tax of 1-2 is real
  only while the opponent taps out); rock on turn 2 (Signet or Talisman; Sol Ring turn 1). Memory Lapse from turn 2.
- **Turn 3-4 (4 mana via a rock):** Tezzeret (-2 on a Citadel held since the turn began: an immediate 4/4 indestructible
  attacker) or Supreme Verdict against a developed creature board, or hold up Memory Lapse + Spike.
- **Armageddon timing:** when (a) our surviving mana (rocks in play + indestructible lands, counting the FLOAT this turn)
  covers our next threat and is at least the opponent's surviving mana (their mana creatures and rocks survive too), and
  (b) we have a clock on board or castable within a turn after the wipe (a Tezzeret 4/4 or Elspeth). Best right after a
  creature wipe against Stompy (its 12 mana elves survive Armageddon alone), and early against Cyclone (a ramp/combo
  deck) and Enchanted Evening (Utopia Sprawl / Wild Growth ride the lands). Usually NOT against Midrange Burn (their
  1-mana burn still casts off one topdecked land; our life is the resource).
- **Ruination:** one-sided (our nonbasics are indestructible). Merfolk (14 of 19 lands nonbasic), Cyclone (~13 of 21),
  Enchanted Evening (13 of 23, the fetches uncracked) -- a top play on turn 4. Dead against Stompy (13 Forests, all
  basic) and nearly dead against Burn (4 Fiery Islet).
- **Sweepers:** Supreme Verdict (uncounterable) for plain creature boards; Austere Command for the mode pair the board
  calls for (creatures <=3 + creatures >=4 = a Wrath that spares our rocks; enchantments + creatures against EE;
  artifacts against Aether Vial / Sol Ring while ours are few); Farewell for exile (Ulamog, Worldspine Wurm, Emrakul's
  shuffle does not matter, Parallax Wave).
- **Tezzeret vs our own sweepers:** animate a Citadel / Bridge (indestructible) rather than a rock before a Verdict or an
  Elspeth -3. A 4/4 Signet dies to both.

## Stage 4: matchup reasoning vs the small set (inference; no games -- Stage 5)

| Opponent | Their plan | Our key cards | Expectation / risks |
|---|---|---|---|
| Enchanted Evening | Enchanted Evening + Opalescence beats; Parallax Wave; Calming Verse / Force of Vigor kill our rocks (under EE every permanent is an enchantment: Calming Verse destroys ALL our permanents; indestructible lands stay) | Spell Pierce / Memory Lapse / Force Spike on Enchanted Evening / Opalescence; Ruination (13 nonbasics); Armageddon (their Sprawl / Growth mana dies with the lands); Austere enchantments + creatures; Farewell | Favourable if a counter meets their 4-drop; their Force of Vigor / Verse wreck our rocks. Engine: Austere is now a mass threat for EE's Parallax Wave saves (MassThreat). |
| Stompy Surprise | 12 mana elves -> Natural Order (Craterhoof / Worldspine Wurm / Hornet Queen / Terastodon), Ghalta, World War Hulk | Verdict / Austere (both creature modes); Spell Pierce / Force Spike on Natural Order (sorcery); Memory Lapse on the fatty; Elspeth -3; Farewell on Worldspine (destroy makes 3 Wurm tokens) | Armageddon alone is weak (elves survive); wipe + Armageddon is a lock. Ruination dead. Terastodon destroys our rocks (Citadel survives). Risk: Hornet Queen's deathtouch flyers vs Elspeth tokens. |
| Merfolk | Aether Vial, lords (islandwalk -- we run 8 Islands), Hexcatcher, Spreading Seas, Sink into Stupor | Ruination (14 of 19 lands); Verdict / Austere <=3 (every Merfolk is MV <= 3) + artifacts (Vial); Spell Pierce on Vial / Seas | Favourable: one sweeper + Ruination. Islandwalk makes Elspeth's chump blockers irrelevant. Spreading Seas on a Citadel makes it an Island (U instead of C; still indestructible). Hexcatcher taxes our spells (Memory Lapse back). |
| Unpredictable Cyclone | Cyclone into Emrakul / Ulamog; Remand; Brainstorm / Ponder; Seething Song; Toxic Deluge | Spell Pierce / Force Spike / Memory Lapse on Cyclone (4 mana) and Seething Song; Austere enchantments (Cyclone); Ruination (~13 nonbasics) + Armageddon vs a ramp deck; Farewell (Ulamog is indestructible -- only exile answers it) | Favourable if the land wipes land early; Emrakul can't be countered (Verdict kills it; it shuffles back). Remand fights our 6-drops. |
| Midrange Burn | 1-mana burn, Swiftspear, Chandra, Fireblast, Price of Progress | Force Spike / Spell Pierce on burn; Verdict / Austere on Swiftspear / Incinerator; Memory Lapse on Chandra | Unfavourable: we are slow, Talisman pings us, Price of Progress counts our 8 nonbasics (IC-6). Armageddon stops Fireblast (needs Mountains) and Chandra but not topdecked 1-drops. |

## Engine gaps found (for the parent / integrator; none blocks)

- **IC-G1 Tezzeret's static unmodelled** (the first artifact activation each turn costs {2} less): with Boros Signet out,
  one free {1} a turn. IC-8 asks whether to build it (a once-per-turn generic reduction inside the shared payer).
- **IC-G2 a lock is not a win at the horizon.** Duel manifests run `max_turns` 15; a game this deck has locked
  (opponent landless after Armageddon, our slow clock) that has not killed by then scores as a non-win under the win%
  objective, and the search cannot tell "locked, wins on turn 17" from "losing". Relevant to every prison deck; flagged,
  no change made.
- **IC-G3 the land wipe's value lives in the forecast.** Our own post-wipe development is in our real state; the
  opponent's lost development is seen only through W3-LDF's land counterfactual (forecast re-played without the removed
  lands; needs `develop_alt` on -- it is on in the census manifests). Its horizon is the forecast's length, so a wipe whose
  payoff is several turns out is under-valued at a shallow lookahead. Worth watching in the first duel logs (does the
  search ever cast Armageddon? when?).
- **IC-G4 Tezzeret -2 cannot target an opposing artifact in the duel** (Karn's precedent: control/projection of an
  opposing permanent's animation is not carried). Real lines lost: animate Stompy's Sol Ring / Merfolk's Aether Vial,
  then Verdict kills it. IC-9.
- **IC-G5 Tezzeret's emblem misses non-payment taps** (a non-mana {T} cost, an opponent's tap effect, a viewer manual
  pre-tap); attack draws land at combat damage. Disclosed in the card note.
- **IC-G6 Tezzeret +1 fan width** is sized off hand + the top `amount` library cards: exact for this list (nothing adds a
  hand card before the activation), an under-bound if a future list casts a cantrip earlier in the same plan.
- **IC-G7 ModalDefaultPlan** (an UNPINNED modal cast: a free recast route) picks the first mask -- for Austere that is
  Artifacts + Enchantments, the worst pair for this deck. In-window and playout casts choose among the 6 emitted plans,
  so it matters only on unpinned routes; a provider modal-plan ORDER hook does not exist yet (IC-4 would need it).
- **IC-G8 Farewell is not in `IsCreatureSweeper`** (pre-existing; the opponent profile ignores Boros Control's / Reduce
  Cost Sorceries' Farewell as a creature sweeper). Left alone: fixing it moves other decks' duels; flagged for its own A/B.
- **IC-G9 Tezzeret emblem controller in instant-speed payments**: the emblem's payer is `state.active_player_index`
  (Deeproot Pilgrimage's contract). If a duel responder's payment (Force Spike / Memory Lapse on the opponent's turn)
  runs with the active index on the opponent, its artifact taps draw nothing. Not verified (no build); low impact.

## Stage 5: validation (DEFERRED to the parent's combined branch, USER 2026-12-28)

USER direction 2026-12-28: no per-agent builds or games; the parent builds and validates ONE combined branch. Owed:
1. Build + full unit suite: `test_indestructible_control.cpp` (13 cases), `test_tezzeret_betrayer_of_flesh.cpp` (13),
   `test_ctl_routing.cpp` (the new row). Watch for the Spell Pierce duplicate with `wip/ctl-delver` (one cards.json
   block; its three TEST_CASEs appear in both branches' files -- legal in doctest, drop one set).
2. `scripts/audit_viewer_decisions.py` (Tezzeret's new loyalty effects and the Austere modal decisions; no new
   cards.json param keys were added by the nine data cards -- `modal_destroy_all` is derived, never a JSON key).
3. Goldfish byte-identity spot-check on 2 suite decks sharing touched code (ModalSpell.h / the #DV post-pass / the
   destroy-all prefloat / TapForCostShared's emblem hook): e.g. a Farewell deck (Reduce Cost Sorceries is duel-only --
   use a goldfish suite deck with a modal card or a destroy-all, e.g. one with Cryptic Command / Archmage's Charm) and
   any deck with mana rocks.
4. Duel sanity: this deck vs EE, Stompy, Merfolk, Cyclone, Midrange Burn (a few seeds each), then READ the logs for:
   Austere's chosen pair vs the board; Armageddon/Ruination timing and that Citadel/Bridges/rocks survive; DF/DN;
   Tezzeret -2 target (a Citadel before a Verdict) and +1 discard; Force Spike / Spell Pierce taxes; Talisman pain.
   The deck has no `profile.json` (like the other new control decks); the parent's manifest decides.
