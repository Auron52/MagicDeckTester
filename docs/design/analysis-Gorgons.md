# Analysis ledger: Gorgons (1v1 B/G/u deathtouch-Gorgon control)

Branch `wip/ctl-gorgons` (base `origin/feature/control-mode` 964e04b20). Deck: `decks/Gorgons/Gorgons.cod` (copied from
`wip/new-decks-20261228`). Research drafts: `logs/control-decks/Gorgons/*.json`, `README-gorgons.md`,
`draft-index-gorgons.json` (index rows in the `draft-index.json` shape). USER questions: section "Gorgons" in
`docs/design/control-decks-user-questions.md`.

**Status (2026-12-28):** all ten missing cards implemented. Code + 74 unit tests are written and **syntax-checked
only**. USER direction 2026-12-28: no per-agent builds or games; the parent builds, unit-tests and plays ONE combined
branch at the end. Nothing below has been compiled into a binary, unit-tested or played. "Deferred validation" lists
what that run still has to do.

## Stage 1: coverage

60 cards. Already in cards.json at 964e04b20: Exploration, Urza's Incubator, Dimir Aqueduct, Forest, Terramorphic
Expanse, Birds of Paradise, Swamp, Utopia Sprawl, Island, Kodama's Reach, Overgrown Tomb. Missing (10): Damia Sage of
Stone, Reaper of the Wilds, Sisters of Stone Death, Visara the Dreadful, Xathrid Gorgon, Vraska the Unseen, Gaze of
Granite, Hythonia the Cruel, Keepsake Gorgon, Pharika's Mender. Oracle text was fetched from Scryfall on 2026-12-28 (one
`/cards/collection` POST). Copy: `build/scratch/gorgons/scryfall.json`.

Urza's Incubator is generic. It picks the controller's dominant creature subtype (`DominantCreatureSubtypeId`). Here
that is **Gorgon**: 21 of the deck's 24 creatures; the rest are Bird x3, and Damia is also a Wizard. Question GOR-6.

## Stage 2a: research (4 Opus agents, drafts in `logs/control-decks/Gorgons/`)

| Card | Tier | Mechanic |
|---|---|---|
| Keepsake Gorgon | 3 | MONSTROSITY (new, shared core); "becomes monstrous" trigger: destroy target non-Gorgon creature an opponent controls |
| Hythonia the Cruel | 3 | Monstrosity 3; trigger: destroy all non-Gorgon creatures (both sides) |
| Xathrid Gorgon | 3 | petrification: defender + colorless artifact (layer 4/5) + activated abilities can't be activated (mana abilities included), permanent |
| Visara the Dreadful | 2 | tap: destroy target creature, can't be regenerated (tap-ability family with no discard) |
| Vraska the Unseen | 3 | +1 until-your-next-turn combat-damage deterrent; -3 destroy target nonland permanent; -7 Assassin tokens (lose the game) |
| Gaze of Granite | 2 | X sorcery: destroy each nonland permanent with MV <= X |
| Sisters of Stone Death | 3 | targeted block requirement (CR 509.1c), exile a combat partner, return a card exiled WITH THIS (linked exile) |
| Damia, Sage of Stone | 2 | skip draw step; intervening-if upkeep draw up to seven |
| Reaper of the Wilds | 3 | whenever another creature dies scry 1 (both sides, death batches, duel crossing); {B} deathtouch EOT; {1}{G} hexproof EOT |
| Pharika's Mender | 2 | ETB optional regrowth of a creature OR enchantment card (Witness route + type filter + searched decline) |

## Stage 2b: implementation (4 parallel implementers + merge + review)

| Commit | What |
|---|---|
| 4dc3105b8 | decklist; own `GorgonsProvider` + `GorgonsDuel` (empty); routing; `CtlDecks` row + embedded list in `test_ctl_routing.cpp` |
| aed21b27d | monstrosity core: `PermAbilityMode::Monstrosity`, `Permanent::monstrous`, `ResolveMonstrosity`, `DestroyTargetSpec{opponent_only, non_subtype}`, duel off-turn + our after-blockers options, viewer |
| 44f21ee5e | Visara (`TapDiscardAbilityParam::discard=false`, effect `destroy_target_creature`), Vraska (+1 `walker_dmg_destroys`, -3 destroy-target route, -7 `1/1 Assassin Token` + `combat_damage_to_player_loses_game`, `DefenderLeaf` scores `won_by_effect`), Gaze (`destroy_each_nonland_mv_le_x`, X 0..max + cheapest-X-per-destroy-set fold) |
| d2396e9be | Pharika's Mender (`etb_return_gy_types` / `etb_return_gy_optional`), Damia (`skip_draw_step`, `upkeep_draw_to_hand_size`) |
| 52fc54826, 9e1bc73b8 | Reaper: `any_other_creature_dies_scry` (look-back over death batches), `temp_deathtouch`, hexproof answer (vs targeted burn / Lavamancer / Wave exile, with CR 608.2b re-check on resolution), duel `MsgKind::DeathScry`, blind upkeep resolution of replayed scries |
| 7115f5f85 | Xathrid: `PermAbilityMode::TapPetrify`, `petrified` + 2-bit counter, `Card::kTsPetrified`, `kActStaticPetrify`, `MsgKind::Petrify` |
| 24bec0fa0 | Sisters: `TargetMustBlockSelf` / `ReturnExiledWithSelf`, `must_block_source`, `RequirementsObeyed` (generalises `LureObeyed`), `kExiledWithBase`, `kStealFromExile`, `ActiveCombatPartnerExiles` |
| e2fd269f9 | merge fix-ups (trick-target key letter collision "D" -> "K"; Vraska bit in `RemovalSelfTargetFoldKey`) |
| 002860158 | adversarial rules review: CR 602.5 activation guard on active-side Visara/Monstrosity duel options; Sisters link clear reads the real def (Humility) |

Final values: PermAbilityMode tail `... StoneBrainExtirpate, Monstrosity, TapPetrify, TargetMustBlockSelf,
ReturnExiledWithSelf`. ActKey `190/197/198/199`. MsgKind `Petrify, DeathScry` appended. Duel wire version 9.
`sizeof(Permanent)` 344, unchanged; 1 free bit is left in the run after `monstrous`.

**Unit tests (74 cases, unrun):** `test_gorgons_monstrosity.cpp` 11, `test_gorgons_visara_vraska_gaze.cpp` 15,
`test_gorgons_mender_damia.cpp` 12, `test_gorgons_reaper.cpp` 16, `test_gorgons_petrify.cpp` 10,
`test_gorgons_sisters.cpp` 10, plus the Gorgons rows in `test_ctl_routing.cpp`. Wire-version pins in `test_w3_cc.cpp` and
`test_w3_zn.cpp` were relaxed to `>= 6`.

**PROVISIONAL deferrals (bracket-noted in cards.json; need USER sign-off, GOR-9):**
- Reaper: hexproof is not offered in response to the opponent's ACTIVATED abilities on its own turn. The duel has no
  priority window after an activated ability for any card (gap G1).
- Visara and Xathrid: our own creatures are not offered as off-turn targets.
- Xathrid: under Humility the granted defender is always lost, whatever the timestamps; proliferate does not add
  petrification counters; an already petrified creature is not re-offered (only the counter total would change).
- Gaze: the X fold is exact only for the board at cast time.
- Keepsake: the target is fixed when the ability is activated, not when the trigger goes on the stack.
- Hythonia: the tap-doomed-sources-first variants exist only in our main phases, not in the duel off-turn options.
- Sisters: {G} is activated in main 1, not at beginning of combat. A token, Image copy or lent card exiled through the
  responder path is not linked. With more than 10 candidate blockers no {B}{G} subset is offered.

**Routing:** `ControlDeckProvider` returns `g_gorgons` when the list holds any of Hythonia the Cruel, Keepsake Gorgon,
Sisters of Stone Death, Damia Sage of Stone, Reaper of the Wilds, Pharika's Mender. No other list under `decks/` holds any
of them; `wip/new-decks-20261228`'s Gods matched only on "Pharika, God of Affliction", a different card. The deck is in
`CtlDecks`, so the cut-one-card and no-other-deck routing tests cover it. Basics vs a nonbasic punisher (USER ruling)
comes from `DuelBase::GreedyLandHonoursOffer` (`punishes_nonbasics`), inherited unchanged.

## Deck plan

Ramp into deathtouch Gorgons whose activated and triggered abilities are the removal. Then grind with Damia refills,
Mender regrowth and Vraska.
- **Mana (23 lands + 10 accelerants):** 8 Forest, 5 Swamp, 1 Island, 4 Overgrown Tomb, 2 Dimir Aqueduct, 3 Terramorphic;
  3 Birds, 3 Utopia Sprawl, 4 Kodama's Reach, 1 Exploration (with Aqueduct: replay the bounced land), 2 Incubator
  (-{2} on every Gorgon: Reaper 2, Mender/Keepsake 3, Visara/Hythonia/Xathrid 4, Damia 5, Sisters 6). Blue appears only on
  Island, Aqueduct and Birds/Sprawl, for Damia's {U}. Visara needs {B}{B}{B}.
- **Early wall (T3-T4):** Reaper 4/5 (deathtouch on {B}, hexproof on {1}{G}); Keepsake 2/5 deathtouch. Deathtouch
  blockers blunt Stompy, Merfolk and Swiftspear.
- **Removal:** Keepsake monstrosity ({5}{B}{B}, instant speed); Visara tap-kill every turn; Vraska -3 (any nonland
  permanent, the only answer to enchantments/artifacts besides Gaze); Xathrid petrify (shuts off mana dorks, lords,
  Lavamancer); Sisters exile; Hythonia monstrous = one-sided wrath (the Gorgons survive); Gaze of Granite at small X
  (elves and merfolk at X=1-2, EE's 1-drops) without losing the 4+ MV Gorgons.
- **Card advantage:** Damia (skip draw, refill to seven: huge after dumping a hand); Mender returns a dead Gorgon or a
  Sprawl/Exploration; Reaper scries on every death.
- **Finish:** fat deathtouch beaters, Visara in the air, Vraska -7 Assassins.

## Matchups (reasoning; unmeasured, the parent's pooled run will measure)

- **Enchanted Evening** (Opalescence, Parallax Wave, Enchanted Evening, Calming Verse, Force of Vigor, Sterling Grove):
  their threats are animated enchantments (P/T = MV). Under Opalescence they are non-Gorgon CREATURES, so Hythonia's
  wipe, Keepsake's trigger, Visara and Gaze all hit them. Vraska -3 and Gaze hit an unanimated Opalescence or Wave
  directly. Risks: Parallax Wave exiles our blockers or attackers. Wave can answer Keepsake's trigger, which is why the
  trigger has a priority point. Calming Verse and Force of Vigor kill our Sprawl, Exploration and Incubator. Under
  EE + Opalescence our own lands are animated too, so Hythonia's wipe also destroys them: a searched trade-off.
  Expected: favourable once a Hythonia or Vraska resolves; the main loss route is Wave tempo plus a big Opalescence
  board before T6.
- **Stompy Surprise** (elves, Priest/Archdruid, Natural Order, Craterhoof, Hornet Queen, Terastodon, Ghalta, Worldspine):
  deathtouch blockers trade with any fatty. Gaze X=1 wipes every elf; Hythonia wipes everything but our Gorgons;
  Visara handles one fatty a turn. Danger: a Craterhoof alpha strike (trample, +X/+X) through a thin board; Hornet
  Queen's deathtouch flyers trade with our Gorgons; Terastodon hits our lands. Expected: even to favourable; it turns
  on whether we stabilise before a T4-T5 Natural Order.
- **Merfolk** (lords with islandwalk, Hexcatcher, Sink into Stupor, Phantasmal Image, Spreading Seas / Tide Shaper,
  Aether Vial): Lord of Atlantis gives islandwalk. We play 1 Island, and Spreading Seas or Tide Shaper turn any of our
  lands into one, which makes their team unblockable: a real engine-relevant risk (gap E7, GOR-10). Hexcatcher
  counters our noncreature spells (Gaze, Kodama's Reach, Exploration, Incubator) unless we pay {1}. It cannot hit
  creature spells or abilities. Image copies our Gorgons. Sink into Stupor bounces Vraska or a monstrous Gorgon, which
  loses its counters. Gaze X=2 sweeps their lords. Expected: even; islandwalk plus a fast lord curve is the loss route.
- **Unpredictable Cyclone** (cycling into free Emrakul / Ulamog, Remand, Toxic Deluge, Brainstorm): Emrakul has
  protection from colored SPELLS only, so Visara's ability, Keepsake's trigger, Hythonia's trigger and Vraska -3 can
  all target or destroy it. Its shuffle trigger brings it back later, but annihilator 6 on its first attack is
  devastating. Toxic Deluge kills our board, Remand stalls our 6-8 drops. Expected: unfavourable unless an untapped
  Visara is out before the first Emrakul attack. Their non-Emrakul threats (Curator, Architects) die to every answer.
- **Midrange Burn** (Bolt, Chain, Searing Blaze, Price of Progress, Swiftspear, Chandra, Lavamancer, Fireblast):
  Reaper 4/5 and Keepsake 2/5 survive Bolt, Reaper hexproof answers a targeted burn spell, and deathtouch blockers
  stop Swiftspear. We gain no life. Price of Progress punishes our 4 Tombs and 2 Aqueducts (Terramorphic sacrifices
  itself). The inherited basics-vs-punisher rule helps here. Chandra needs Vraska -3, Gaze or an attack. Expected:
  even; we lose when burn to the face outraces our slow ramp.

## Engine gaps found (not fixed here unless stated)

- **E1 (G1, duel-wide):** there is no opponent priority after an ACTIVATED ability on the active side's turn.
  Monstrosity's trigger has its own priority point; everything else is unanswerable on our turn. The opponent cannot
  respond to Visara's tap-kill, and Reaper's hexproof cannot answer the opponent's own-turn activations.
- **E2:** the duel defender model foresees none of our instant-speed combat tricks after blocks. It attacks into an
  untapped Reaper with {B} open, a blocking Sisters (which exiles the attacker) and Keepsake monstrosity on blocks,
  without anticipating them. Deathtouch on a printed blocker IS valued (projection plus the combat simulation).
- **E3:** planeswalker defence. With `MTG_DUEL_PW_LEAF` off (USER-owned), our block search gives Vraska's loyalty no
  value, so it never blocks to protect her. With `MTG_WALKER_CAST_ACTIVATE` off, the cast-turn +1 is not searched in
  main 1 (GOR-7).
- **E4:** Reaper's in-search scry uses the established scry heuristic and is not branched; real-game and blind
  upkeep scries use the chooser. This matches every other scry in the engine.
- **E5 (CPU, all decks):** the Reaper watcher in `OnCreatureDies` has no deck gate. Every creature death looks up each
  permanent's definition. Results do not change, but creature-heavy goldfish decks pay a small cost. Follow-up: gate it on
  a per-game "a Reaper exists" flag.
- **E6 (duel, other decks):** EE's Parallax Wave exile (`ActiveWaveSeq`) and the responder's burn now re-check the
  target on resolution (CR 608.2b). This is correct, but it can move EE / Burn duel games where a target gains hexproof
  or leaves in response. `DuelChannel::Project` drops a Wave-linked exile card still on the other battlefield, and the
  result code returns on a loss to an effect. `DefenderLeaf` now scores `won_by_effect` as the defender losing, which
  also affects Atemsis duels.
- **E7:** we do not model islandwalk-aware deckbuilding (fetching Swamp/Forest over the Island versus Merfolk). The
  existing fetch and land-drop search choose the land; no rule prefers non-Islands. A candidate provider order
  (GOR-10).
- **E8:** the Vraska -7 tests do not cover an Assassin hitting a planeswalker, which must NOT make a player lose.

## Deferred validation (for the parent's one combined run)

1. Build the combined branch and run the full unit suite, including the 74 Gorgons cases, `test_ctl_routing`, and
   `test_duel_provider` (registered duel classes == providers).
2. `python3 scripts/audit_card_costs.py` (network; rc 2 = rate-limited, re-run) and `python3 scripts/audit_card_fields.py
   --update`, then commit `src/cards/data/scryfall_reference.json`. Also `scripts/audit_viewer_decisions.py "decks/Gorgons"
   --no-sweep`.
3. Goldfish byte-identity, old vs new binary: **Accomplished Alchemist** and **Prevent Damage** (Witness return route
   shared with Mender), **Madness** (tap-ability rows shared with Visara), **Artifact Destruction** (type-statics refresh
   shared with Xathrid), **Stompy Surprise** (creature deaths / OnCreatureDies, deathtouch). Expect identical.
4. Duel sanity: Gorgons vs EE, Stompy, Merfolk, Cyclone and Midrange Burn, 2 games each with the new cards cast. Read
   the logs for: monstrosity activation and trigger target, Hythonia's wipe sparing Gorgons, Visara kills, Vraska
   +1/-3/-7, Gaze's X choice, Damia's skipped draw + refill, Mender's return/decline, Reaper scry/deathtouch/hexproof,
   Sisters lure/exile/return, Xathrid petrify.
5. Duel drift check for E6: a few EE and Midrange Burn duels, old vs new binary, judging any change by inference.
