# Control decks: integration plan (16 new 1v1 decks, 175 missing cards)

2026-12-24, planner pass over the 174 research drafts. Inputs: `logs/control-decks/draft-index.json` (compact index),
the drafts `logs/control-decks/<Deck>/<card>.json` (cited below as `<Deck>/<slug>`), `control-decks-checkpoint.md`,
`duel-control-response-architecture.md` (stages R0-R10), `duel-hold-vs-deploy.md` (H0-H6),
`analysis-Counterspells.md` (WP-C1..C9), `logs/control-decks/USER-RULINGS.md`, `logs/control-decks/scryfall-check.md`.

USER goal (verbatim): *"The goal of course is to separate any parts that are easily separable from the list. The
integration part is going to be difficult no matter what, but I figure we can at least get some parts done ahead of
time."* So this plan is organised by SEPARATION. Each wave can start without waiting on the hard shared and duel work
that comes after it.

**Corrections to the inputs.**
* `decks/` holds **16** new decks, not 18. The 16 are Counterspells, Atemsis, Boros Control, Crucible, Swamps, Isochron,
  Madness, Blue Lifegain, Artifact Destruction, Red Land Destruction, Arcane, Grandeur, Humility, Pinger, Reduce Cost
  Sorceries and Wizards.
* Re-running the name check against `cards.json` gives **175** unique missing cards: the 174 drafted ones plus
  **Ancestral Vision** (Blue Lifegain, 2 copies). Ancestral Vision is missing from `cards.json` and from
  `coverage-batch2.txt`, and nobody researched it (see W0b).

Wave key: **W0** data only, no rebuild. **I1** the integrator already running on `wip/counterspells-cards`.
**W1-n** self-contained C++ build batches. **Pn** shared Wave-2 packages. **W3** duel architecture.

---

## 1. Summary per deck

"GF-complete" means every card in the list is fully modelled in goldfish. "Duel-complete" means the deck also plays its
real game in the 1v1 duel.

| Deck | Missing | W0 / W0b / W0c | I1 | W1 | W2 | W3-only | GF-complete after | Duel-complete after | Note |
|---|---|---|---|---|---|---|---|---|---|
| Counterspells | 12 | 0 | 6 | 0 | 6 (P4 x3, P5 x2, P8) | 0 | P4 + P5 + P8 | R3-R8 + H3-H6 | goldfish is mostly inert (counters); duel-first deck |
| Atemsis | 16 | 1 + 1 (Jwari, W0c) | 3 | 5 | 5 (P4 x2, P5 x3) | 1 (Teferi) | W3 (Teferi) | R5-R8, H6, §6 flash | |
| Boros Control | 11 | 1 | 0 | 2 | 8 (P2 x4, P3, P11, P13/P12, P2+P4) | 0 | P2, P3, P4, P11, P12/13 | walkers, LD-F, windows | |
| Crucible | 16 | 1 + 1 (Azusa, W0b) | 0 | 3 | 10 (P1 x4, P6 x2, P15 x2, P20 x2) | 1 (Maze of Ith) | W3 (Maze) | LD-F, discard hidden info, Maze windows | cast order owed (USER-owned) |
| Swamps | 14 | 1 (Cottage, W0c) | 0 | 8 | 5 (P20 x4, Korlash P10+P9) | 0 | P20, P9, P10 | walkers, discard hidden info | |
| Isochron | 7 | 1 | 0 | 3 | 3 (P13/P12, P11, P4+P9) | 0 | P4, P9, P11, P12, P13 | R5 counter wars, Chant lock on the wire | |
| Madness | 9 | 0 | 0 | 2 | 7 (P18) | 0 | P18 (+P5, P12) | madness AfterCast routing, Jaya windows | |
| Blue Lifegain | 17 | 3 + 1 (Ancestral Vision, W0b) | 0 | 5 | 8 (P17, P14) | 0 | P17 (+P14, P2) | Foil counters, upkeep windows | |
| Artifact Destruction | 21 | 1 | 0 | 5 | 15 (P1 x9, P15 x3, P16 x2, P13) | 0 | P1, P15, P16, P13 | DestroyOptions off-turn, Karn on the wire | goldfish has no opposing artifacts: duel-only (Q2) |
| Red Land Destruction | 9 | 0 | 0 | 1 | 8 (P1 x6, P2, P12) | 0 | P1, P2, P12 | **LD-F forecast fix** + walkers | LD has zero duel value until LD-F |
| Arcane | 12 | 4 | 0 | 3 | 5 (P19 x4, P19+P12) | 0 | P19 (+P1, P12) | ArcaneOptions, end-step instants | |
| Grandeur | 14 | 2 | 0 | 2 | 10 (P7 x6, P8 x2, P10, P11) | 0 | P3 -> P7, P8, P10, P11 | opponent graveyard on the wire | |
| Humility | 7 | 1 | 0 | 1 | 5 (P15 x2, P14 x3) | 0 | P14, P15, P16 | player-aura on the wire | goldfish meaning unclear (Q2) |
| **Pinger** | 8 | 2 + 1 (Razorfin, W0b) | 0 | 5 | 0 | 0 | **W1-2 (+E1, E2)** | PG4 ping responder menu | **first fully separable deck** |
| Reduce Cost Sorceries | 11 | 1 | 0 | 4 | 6 (P13, P2+P4, P20 x3, P4) | 0 | P2, P4, P13, P20 | discard hidden info | |
| **Wizards** | 14 | 0 | 0 | 14 | 0 | 0 | **W1-1** | §6 flash windows, ward, Patron tax | **second fully separable deck** |

Unique cards by wave: **W0 17** (12 clean + 3 W0b + 2 W0c), **I1 6**, **W1 60**, **W2 90**, **W3-only 2**.
Pinger and Wizards become goldfish-complete with **no** Wave-2 dependency. Every other deck needs at least one P-package.

---

## 2. Wave 0: DATA ONLY (no rebuild)

`cards.json` is read at RUNTIME, so these cards need no build. A card belongs here only if every clause that affects a
game is covered by existing params.

### W0a: clean, land now

| Card (decks) | Copies the shape of | Draft | Traps / checks |
|---|---|---|---|
| Ketria Triome (AD, Arcane) | Zagoth Triome / Xander's Lounge | AD/ketria-triome | printed basic types (fetchable), `enters_tapped`, `cycling_cost {3}`. In the duel, end-step cycling exists only on `wip/duel-stage3-final` (OwnActionOptions) |
| Raugrin Triome (Isochron) | Zagoth Triome | Isochron/raugrin-triome | same |
| Indatha Triome (Crucible, Grandeur, Humility, RCS) | Zagoth Triome | Crucible/indatha-triome | same. The draft's "main-phase cycling only" duel note is stale (see the Ketria draft) |
| Crumbling Necropolis (Pinger) | Seaside Citadel / Mystic Monastery | Pinger/crumbling-necropolis | tapped tri-land |
| Rugged Prairie (Boros) | Cascade Bluffs / Fire-Lit Thicket / Graven Cairns | Boros Control/rugged-prairie | `is_filter` must be set, or it becomes a free dual. `produces` R+W |
| Dimir Aqueduct (BL, Grandeur, Pinger) | Azorius Chancery / Golgari Rot Farm (Karoo) | Blue Lifegain/dimir-aqueduct | E12 (bounce before landfall) is inert here: none of these decks has a landfall card |
| Fabricate (BL) | Steelshaper's Gift / Open the Armory, `tutor_types [Artifact]` (Enlightened Tutor's type branch) | Blue Lifegain/fabricate | |
| Trinket Mage (BL) | Ranger-Captain of Eos (ETB tutor, `tutor_max_mv 1`) + `tutor_optional` | Blue Lifegain/trinket-mage | the decline arm also skips the shuffle |
| Eerie Procession (Arcane) | Open the Armory, `tutor_types ["Arcane"]` (subtype scan) | Arcane/eerie-procession | splice-host role waits for P19 (fine). The reveal is not marked public to the duel (E27, in our favour) |
| Kodama's Reach (Arcane) | Cultivate (exact params) + `subtypes ["Arcane"]` | Arcane/kodamas-reach | Arcane subtype is inert until P19 (allowed for data) |
| Reach Through Mists (Arcane) | `draw_spell draw 1` + `subtypes ["Arcane"]` (Desperate Ritual proves Arcane on an Instant) | Arcane/reach-through-mists | audit `IsPlainCantripDef` folds when P19 lands |
| Slip Through Space (Atemsis) | Expedite / Impolite Entrance (`solo_target_trick` + `cast_draw 1`) + Fists of Flame's `trick_grants_evasion ["Unblockable"]`; Devoid = `"colors": []` (Eldrazi Displacer) | Atemsis/slip-through-space | verify the loader accepts `Unblockable` in `trick_grants_evasion` |

### W0b: the data is complete; correctness depends on an engine item

| Card | Shape | Dependency |
|---|---|---|
| Razorfin Hunter (Pinger) | Vulshok Sorcerer without haste (`tap_ping_damage 1`, `tap_ping_target any`) | E1: the ping target is not searched (face only). This is the same defect as Vulshok Sorcerer, so it is not a partial card. Validate with W1-2 |
| Azusa, Lost but Seeking (Crucible) | Exploration's `static_extra_land_drops: 2` | E13: re-arm cap. Inert at 5 drops or fewer; Azusa + Icetill + Gitrog reach 6-9 (Crucible/azusa-lost-but-seeking) |
| Ancestral Vision (BL) | Profane Tutor / Lotus Bloom shape: `mana_cost ""`, `suspend_time_counters 4`, `suspend_cost {U}`, `draw_spell draw 3` | **No draft exists.** It needs a one-card research check first: (a) the "suspend && MV 0" hard-cast skip covers it; (b) a suspend cast resolves a `draw_spell` template (Rift Bolt proves `direct_damage`, Profane Tutor proves `custom`); (c) "target player" in the duel |

### W0c: data once I1 lands

| Card | Rides on |
|---|---|
| Witch's Cottage (Swamps) | Mystic Sanctuary's `checkland_min_count` + `etb_untapped_recur_to_top_types` (I1). Keep it TYPE-generic; do not build a second mechanism (Swamps/witchs-cottage) |
| Jwari Disruption (Atemsis) | Miscalculation's `counter_unless_pays` / `CtrKind::Tax` (I1), with N = 1 read from the param, not hard-coded 2. Uses the existing MDFC synthesis (Legion Leadership). Verify only (Atemsis/jwari-disruption) |

**These look like data but are NOT** (each has an uncovered clause, so landing it as data would be a partial
implementation):
* Evermind: `mana_cost ""` reads as {0} and would be a free draw-1 instant everywhere (Arcane/evermind). It goes to P19.
* Sea Gate Oracle: the human dig chooser accepts "take nothing", and there is no any-card filter. W1-1.
* Faerie Seer and Serum Visionary: `etb_scry` fires only for lands. W1-1.
* Glacial Ray: the splice clause is missing. P19.
* Gorgon's Head: needs Basilisk Collar's PG1/PG5. W1-2.
* Smash: needs the P1 route. Drop "can't be regenerated" (Scryfall).
* Murmuring Bosk: needs a new param plus the Treefolk-reveal clause (Scryfall). W1-4.
* Unburial Rites: P7.
* Dismiss and Sapphire Medallion: the duel menus ignore the draw and the reduction. That is in I1.

**W0 validation** (no build; run the existing `build/Release/mtg` with the W0 tree as CWD; harness binaries read the
CWD's `cards.json`):
1. Run `scripts/analyze_deck.py --coverage-only` per affected deck. The card must drop off the missing list.
2. Run `scripts/audit_card_fields.py` and `scripts/audit_card_costs.py`. Add a `scripts/control_card_class.py` row
   per card (triomes and filters = land, tutors, cantrip).
3. Run the existing card-data unit tests.
4. Probe lists under `logs/control-decks/probe/` (never `decks/`, under the screening rule). Each probe list mixes
   implemented cards with the W0 cards. Play a few goldfish games, plus duels against the small set (EE, Stompy
   Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn) in both seats. Put all of it in ONE pooled `mtg --batch`
   through `scripts/box_lane.sh --slots 2`.
5. Run one smoke byte-identity run on the existing decks, under BOX.lock. New entries should move nothing.

---

## 3. Wave 1: SELF-CONTAINED C++ build batches

These cards need new code that no other deck's card depends on (or only cards in the same batch). Each batch is one
integrator and one build, and its code area is disjoint from the other batches. Every new param is gated on the new
cards, so existing decks must stay byte-identical (smoke identity). An engine fix that touches the same code rides in
the same BUILD as a **separate commit**, validated as a play change (section 4). "cpp items" = the drafts'
`cpp_changes` entries (shared items are counted in more than one draft).

| Batch | Code area | Cards (handler each needs) | Fixes riding along | cpp items |
|---|---|---|---|---|
| **W1-1 Wizards + typecycling + bounce** | FireOwnEtbTriggers, ETB pin sites, cycle sites, `ReturnPermanentToOwnersHand` | Faerie Seer and Serum Visionary (nonland `etb_scry` firing site + cast/Vial scry pin); Sage of Epityr (`etb_self_reorder` through ChooseTopDisposition); Sea Gate Oracle ("Card" filter + `etb_dig_mandatory`); Aether Channeler (3-mode modal ETB, generalising Trufflesnout's `etb_modal_*`); Naban (`etb_trigger_doubler_subtype` + per-instance ETB pins); Archmage of Echoes (on-cast token copy through CreateTokenCopyOfCard; **USER ruling:** the Wizards provider keeps the card over the token on a legend-rule choice, and the engine still offers both); Thassa's Oracle (devotion + alt win); Triskaidekaphile; Harbinger of the Seas (global nonbasic -> Island via LandTypeChangedToIsland); Azami and Patron Wizard (`tap_subtype_*` cost shape from Captivating Vampire; Patron = a new tax-counter source in WP10d); Step Through and Vedalken AEthermage (two-target bounce, Sliver bounce, **wizardcycling**); Lórien Revealed (`landcycling_subtype` -> the existing land search); Boomerang (`bounce_target_permanent`); Karakas (`tap_bounce_legendary_creature`) | E5 Vial ETB pins, E6 Preordain scry twin (verify first), E7 cycling route searched | 88 |
| **W1-2 Pinger + walker effects** | ping / equipment damage path; loyalty effects (ApplyLoyaltyAbility, TurnSolver loyalty enumeration) | Basilisk Collar and Gorgon's Head (PG1: sourced ability damage keeps equipment keywords; PG5: `equip_grants_deathtouch`); Goblin Sharpshooter (untap-step skip flag, **later reused by Dance of the Dead**; creature-dies self-untap); Chandra's Spitfire (`opp_noncombat_damage_self_pump_power`); Master of Cruelties (attack-alone restriction, unblocked set-life trigger); Razorfin (W0b data); Ajani Vengeant, Sorin the Mirthless, Ob Nixilis Reignited (incl. the -8 opponent emblem, live in goldfish because our draws trigger it), Narset (opponent-only draw cap + -2 dig) | E1 ping target searched (PG2), E2 Curiosity on pings, PG3 ping-fold re-scope | 61 |
| **W1-3 spell resolvers** | SpellEffects resolvers, Fatal Push family, dig on cast | Flow of Knowledge (`draw_per_controlled_land_subtype` + existing post-draw discard); Silundi Vision and Peer Through Depths (`cast_dig_count/types` look-take dig on an instant/sorcery; Silundi's MDFC exists); Consuming Corruption (land-subtype X + lifegain); Ire of Kaminari (`damage_equals_graveyard_subtype`); Go for the Throat and Rend Flesh (restriction params on the Fatal Push / Drown family); Mutilate (symmetric -N/-N until EOT); Imperial Recruiter (`tutor_max_power`); Pack Hunt (multi-tutor by name); Creeping Renaissance (type chosen on resolution + existing flashback); Debt to the Deathless (`drain_x_each_opponent_multiplier`, searched X); Increasing Ambition; Timely Reinforcements; Approach of the Second Sun | E8 Skred target searched, E9 caster index in amount readers, E15 dies triggers for Fatal Push / Swords / Path | 84 |
| **W1-4 permanents, statics, triggers, copy** | statics/CDA, single-trigger upkeep sites, enter-as-copy | Nightmare (`pt_equals_lands_you_control_subtype`); Lashwrithe (living weapon + Phyrexian equip + the same CDA); Phyrexian Arena (single upkeep trigger, no ordering partner in Swamps); Assemble the Legion (upkeep accumulator params); Squee (upkeep return from graveyard); Shrine of Burning Rage (counter triggers + sac ability); Alhammarret's Archive (`draw_doubler`; `lifegain_multiplier` exists); Aetherflux Reservoir (storm lifegain watcher + pay-50 ability damage); Tormod's Crypt (Jirina's exile-graveyard resolution as an ability); Ratchet Bomb (charge counters exist); Atemsis, All-Seeing (ZoneManaValue for split and MDFC hand MV + reveal alt-loss); Field of the Dead (`landfall_if_distinct_land_names`); Thalia and The Gitrog Monster; Murmuring Bosk (`tap_painless_produces` + Treefolk reveal gate, per Scryfall); Copy Artifact and Sculpting Steel (`enter_as_copy_of_types`, a generalisation of Phantasmal Image) | E3 copy pick searched, E24 copy layer-4 leak, E12 landfall census timing, E13 drop re-arm cap (for Azusa), E22 age counters | 104 |
| **W1-5 counter follow-ups (after I1)** | OpponentResponses counter kinds | Muddle the Mixture (`counter_target_spell_types`; transmute exists); Foil (pitch alt cost on I1's FoW route); Academy Ruins (graveyard -> top helper from I1's Sanctuary); Jwari and Witch's Cottage validated here (W0c) | E25 answered spell X = 0 | 22 |

Sequence: W1-1 to W1-4 are serial in ONE integration worktree, so each build is incremental. W1-5 follows I1.
Validation per batch:
* units fail-without / pass-with, from the drafts' `tests`;
* goldfish identity on existing decks (gate I) and duel default identity (gate D);
* coverage-only clean;
* `scripts/audit_viewer_decisions.py` for the new decisions;
* probe-list goldfish games, plus duels against the small set in both seats;
* for Pinger and Wizards (complete after W1): the full Stage-3+ analyze-deck route, suite gate first.

---

## 4. Separable ENGINE FIXES track (existing bugs found by the research)

Every fix below moves play in decks that already have ground truth (GT) in the regression suite. So each fix is its
own commit, validated as a play change:
* unit fail-without / pass-with;
* smoke byte-identity for the decks it must not touch;
* smoke and regression GT accepted for the decks it moves (overnight GT is left to the periodic run);
* every slower game recovered at `--depth 8 --budget-ms 0`.

For the no-greedy items (priority), the adoption bar also applies: each deck's aggregate must be net <= 0 on a
held-out sample. Duel-only moves get a paired duel A/B on the small set. Rows are in priority order.

| ID | Defect | No-greedy? | Existing decks affected (suite = has GT) | Source | Rides in |
|---|---|---|---|---|---|
| E1 | Tap-pinger ping is not a searched action: the folds ping the face (PingDorkEndSweep / PingDorkFinish), and the duel PingOptions covers only Pyrohemia / Lavamancer | **YES** | Creature Burn (Vulshok Sorcerer, suite); duel: Midrange Burn, 1 Drop Burn (Lavamancer) | Pinger/razorfin-hunter (PG2/PG4) | W1-2 |
| E2 | `ResolveTapPing` never fires Curiosity, and `DealPermanentAbilityDamage` ignores a source's equipment keywords (deathtouch / lifelink on pings) | no (correctness) | NivMizzetCombo (Curiosity; inert today, its only host is Niv); Pinger (15 hosts) | Pinger/basilisk-collar | W1-2 |
| E3 | Unpinned enter-as-copy (`copy_target == 0`) resolves to the highest-EffectivePower creature | **YES** | Merfolk (Phantasmal Image, suite + small set), Breaching Dragonstorm (Sakashima's Protege) | AD/copy-artifact | W1-4 |
| E4 | Fulminator Mage / Acidic Slime land target = `EtbDestroyTargetPick` ("PROVISIONAL, not searched", SpellEffects.h ~27583); Foundation Breaker / Curious Farm Animals' optional destroy is a provider pick in the duel | **YES** | Landfall Elementals (Fulminator, Foundation Breaker), Prevent Damage (Acidic Slime), Martyr Lifegain (Farm Animals) | code comment; AD/ancient-grudge, AD/sylvok-replica | P1 (shares NonbasicLandTargetLegal) |
| E5 | A Vial put, or a window's real application of an ETB-choice creature, resolves the provider default (EtbModalDefault, heuristic scry / reorder) | **YES** | 13 Vial decks in the suite (Goblins, Kithkin, Knights, Landfall Elementals, Merfolk, Merfolk Turns, Minotaur, Pirates, Slivers, Soldiers, Spirits, Vampires, White Knights); audit which hold ETB-choice creatures | Wizards/aether-channeler, Wizards/sage-of-epityr, Wizards/faerie-seer | W1-1 |
| E7 | Cycling decks not opted into `CyclesAreSearched` take the legacy heuristic dig gate inside the window | **YES** (see Q20) | every existing cycling deck the DecisionProvider.h comment lists (Cyclone et al.) | Atemsis/lorien-revealed | W1-1 |
| E8 | Creature-only burn (Skred) target is a heuristic pick | **YES** | Snow (suite) | checkpoint | W1-3 |
| E10 | PushFreeCast picks free-cast burn targets itself | **YES** | audit every free-cast route with a targeted spell | checkpoint; Boros Control/isochron-scepter | P13 |
| E31 | `ReanimateTargetIndex` picks the highest MV (Unearth) | **YES** (inert today: one eligible name) | Fluctuator | Grandeur/reanimate | P7 |
| E6 | Preordain's DrawSpell `cast_scry` has no plan-level twin, so the look is greedy in-window (draft says "appears"; verify first) | **YES** if confirmed | Hinata, NivMizzetCombo, Worldfire | Wizards/sage-of-epityr | W1-1 |
| E30 | X spells default to max X as a single choice in the window (verify which routes do this) | **YES** if confirmed | audit decks with X spells | RCS/debt-to-the-deathless | W1-3 |
| E11 | Toxic Deluge `goldfish_inert` also gates `CastableOnItsOwn`, which the duel shares, so Deluge is uncastable in duels (DuelProviders.cpp ~91). Check against the USER-ruled `DUEL_DELUGE_*` levers on the duel tip | no (correctness) | **Unpredictable Cyclone (small set)**; new: Crucible, RCS, Swamps | Boros Control/wrath-of-god | **standalone, early** (small-set impact), then the mechanism is reused by P2 |
| E9 | `CreatureBurnDamage` / Skred amount reads `active_player_index`, so an off-turn cast counts the wrong player's permanents ("Swamp-count on the opponent's turn") | no | Snow (duel) | Arcane/ire-of-kaminari, Swamps/consuming-corruption | W1-3 |
| E15 | `ResolveCreatureRemovalAt` (Fatal Push / Drown / Swords / Path) skips OnCreatureDies / LTB triggers | no | Mill, Angels, Anti-Lifegain, Martyr Lifegain, White Knights, Colossus Hammer | Crucible/maelstrom-pulse | W1-3 |
| E12 | Karoo bounce returns a land before landfall reads the census; a fetch played and cracked misses the name count (Scute Swarm count too) | no | Landfall, Landfall Elementals (Gruul Turf + landfall) | Crucible/field-of-the-dead | W1-4 |
| E20 | Countered duel responses still apply their effects (Remand draw, end-step Brainstorm, flash creature; D1 / WP-C3 / R0) | no | Cyclone, Hinata, NivMizzetCombo, Merfolk (duel) | architecture §1.3 | **I1 (in flight)** |
| E18 | The Ranger-Captain cast lock is a 99-mana tax that free casts bypass | no | Critter Lifegain, Lifegain Heliod Combo, Martyr Lifegain, Soldiers (duel) | Boros Control/orims-chant | P11 |
| E17 | Kami of False Hope ignores "can't be prevented" | no | Martyr Lifegain | checkpoint | standalone (tiny) |
| E19 | Kicked faces report the kicked MV | no | audit kicker decks | checkpoint | P11 / standalone |
| E16 | Regeneration exists only in combat, and only for the active player | no (missing capability) | decks with regenerators (Dimir House Guard, Krosan Warchief / Ezuri) | Isochron/dawn-charm, Swamps/korlash | P9 |
| E13 | The land-drop re-arm loop is capped at 4 passes unless Fastbond, so the 6th+ drop is unfindable | completeness | Blood Sun, EE, Maze's End (inert at 5 drops or fewer) | Crucible/azusa-lost-but-seeking | W1-4 |
| E14 | The position key omits graveyard land names (unsound once graveyard lands are playable) | soundness | none until Crucible | checkpoint | P6 |
| E21 | Tooth and Nail adds its entwine surcharge after reductions, so it overcharges once a reducer exceeds the printed generic | no | Jumbo Cactuar (inert without a reducer) | RCS/promise-of-power | P4 |
| E22 | Cumulative upkeep `age_counters` use a bare ++ (Doubling Season is ignored) | no | Fungus if it ever holds an age-counter card (inert today) | Boros Control/assemble-the-legion | W1-4 |
| E23 | Kaldring's `ApplyGraveyardPlayAbility` bypasses LandPlay (no landfall) | no | Snow (inert) | Crucible/icetill-explorer | P6 |
| E24 | An enter-as-copy copies the source's type-static grants (`m_ts_mask`) | no | Merfolk Image under EE / Opalescence (duel) | AD/copy-artifact, AD/liquimetal-coating | W1-4 |
| E25 | AnswerOptions takes the answered spell's X as 0 | no | duel only | Counterspells/spell-snare | W1-5 |
| E26 | The destroying side believes an umbra-armoured creature died until the next Project | no | Auras (duel pool) | Boros Control/wrath-of-god | W3 |
| E27 | Revealed tutor finds enter hand as plain tutors (not public to the duel NC model) | no (in our favour) | every revealing tutor (duel) | Isochron/muddle-the-mixture, Arcane/eerie-procession | W3 |
| E28 | Ward is an inert tag (targeting never pays) | no | Kitesail Larcenist, Moonrage Brute, Raubahn, Neverwinter Hydra, Koma, Summon: Leviathan (duel) | Crucible/maelstrom-pulse | W3 |

---

## 5. Wave 2: SHARED MECHANIC PACKAGES (dependency DAG)

Several drafts proposed the same package under different names. Each package below gets ONE design, from the draft
named in its row.

```
I1 (R0,R1,R2) ──> P13 imprint+cost-reducers ──> P12 spell copy ──> P19 splice ──┐
      │                                            ▲      ▲                       │
      └──> P4 modal (R6) ──> P5 graveyard casts ───┼──────┼─> P18 madness ◄───────┘ (Rings, Chandra -7)
P1 typed destroy ────────────────────────────────── ┘ (Spree)   (Wear Away)
P2 destroy-all ──> P17 upkeep order + extra step <── P14 player-aura ──> (Splendor) <── P15 layers ──> P16 ActivationBlocked
P3 central LoseLife ──> P7 reanimation (+ W1-2 "doesn't untap" flag)
P9 regeneration ──> P10 grandeur (Korlash);  P11 cast-lock ──> P10 (Oriss)
P6 graveyard land play;  P8 opponent-choice packages;  P20 opponent discard   (roots, independent)
```

Roots that can start right after W1 are P1, P2, P3, P6, P8, P9, P11, P15 and P20. P4 and P13 need I1.

| Pkg | Design (chosen draft; merged names) | Unblocks | Prereqs | Size (cards / cpp items) | Validation beyond the standard gates |
|---|---|---|---|---|---|
| **P1 typed destroy-target route** | AD/ancient-grudge (DestroyTargetSpec, generalising Force of Vigor's machinery + "did it resolve" signal). Merges stone-rain's `destroy_target_types` / TypedDestroyTargetLegal, maelstrom-pulse's `destroy_target_nonland_permanent` (+ same-name all), abrupt-decay's `destroy_target_max_mv`. Riders: draw (Smash; no regen clause per Scryfall), damage (Molten Rain, Roiling Terrain), `no_regenerate` (Pillage), mana buyback destination (Shattering Pulse; generalise Walk the Aeons' IsWalkBuyback), flashback target fan (Ancient Grudge), adventure target gate + CR 715.4 staging (Embereth), land abilities `SacDestroyLand` (Strip Mine, Wasteland), activations (Gorilla Shaman, Sylvok Replica), combat triggers (Trygon Predator, Deus of Calamity, Sword of Sinew and Steel) | 18 cards: AD x9, RLD x6, Crucible x4 | none (E4 rides in) | 18 / 128 (largest; split it into two builds: spells first, then abilities and triggers) | probe-list duels vs EE (the only small-set deck with targets for land and artifact removal); LD duel VALUE waits for LD-F (W3) |
| **P2 destroy-all / sweepers** | Boros Control/wrath-of-god (ResolveDestroyAll over DestroyRemoveTogether / DestroyFireTogether). ONE param: `destroy_all_types` (DoJ's key). Absorbs jokulhaups' `destroy_all_of_types` and ruination's `destroy_all_type_mask` + nonbasic qualifier. Elspeth -3 (power >= 4), Porphyry Nodes (least power). "Never cast in goldfish" WITHOUT `goldfish_inert` (E11's mechanism) | Wrath, DoJ, Jokulhaups, Ruination, Elspeth, Farewell (with P4); Porphyry (P17) | none | 6 / 40 | indestructible interaction units (Everybody Lives!, Boros Charm) |
| **P3 central LoseLife / GainLife** | Grandeur/reanimate's helper (one SbaCheckpoint, a `lifeloss` play event) replacing ~92 raw sites over time; "can't lose life / can't lose or win this turn" flags | Everybody Lives!; recommended for Reanimate, Thoughtseize, Sorin, Ob, One Ring, Aetherflux, Promise | none | 1 / 13 (+ the helper) | byte identity (it is a refactor) on smoke before the first consumer |
| **P4 modal mode-mask (= R6)** | the architecture doc §8 (data `modal_modes`, EnumerateModalPlans, ResolveModalSpell, the sound folds of §8.3 default ON); card source Counterspells/sublime-epiphany. Entwine as a synthesized face (RCS/promise-of-power); Tooth and Nail migrates (E21). Dawn Charm's "counter target spell that targets you" kind | Cryptic, Archmage's Charm, Sublime, Dawn Charm (+P9), Promise of Power, Farewell (+P2) | I1 (R0 Option fields) | 5 / 40 | executor == rollout on every variant; duel AB on Counterspells |
| **P5 graveyard casts (= R7 + C7)** | Counterspells/snapcaster-mage (flashback GRANT, exile by cast mode at ~11 sites), Counterspells/torrential-gearhulk (free recast + ExileIfGraveyard), Atemsis/treasure-cruise (`delve`, one cost helper shared with Dig), Atemsis/commit-memory (aftermath). Flashback/buyback/replicate casts must fan modes and targets (today the Lurrus route builds a bare action) | Snapcaster, Gearhulk, Treasure Cruise, Dig, Commit // Memory; Chandra Ablaze -7 (P18); Unburial Rites (P7) | P4, I1 | 5 / 47 | no default mode on any graveyard cast (unit) |
| **P6 graveyard land play** | Crucible/crucible-of-worlds (land-drop source zone threaded through ~160 sites; `play_lands_from_graveyard`). Do NOT reuse Kaldring's path (E23). E14 position key, E13 cap | Crucible of Worlds, Icetill Explorer | none (the Strip Mine loop wants P1) | 2 / 25 (heavy plumbing) | **3x Hinata cost gate** for Crucible (Crucible + Azusa + fetches) |
| **P7 reanimation** | Grandeur/reanimate (owns the shared graveyard-reanimate design: searched target over either graveyard, reanimation Aura, `reanimate_any_graveyard`). Library -> graveyard tutor (Buried Alive), multi graveyard -> hand (Soul of Innistrad). E31 (Unearth) | Reanimate, Animate Dead, Dance of the Dead, Unburial Rites (+P5 flashback fan), Buried Alive, Soul of Innistrad | P3; W1-2's "doesn't untap" flag (Dance) | 6 / 28 | |
| **P8 opponent-choice packages** | Grandeur/intuition (RevelationPackages generalised, ResolvePackageWithOpponentChoice); FoF's opponent-separated piles share the module (Counterspells/fact-or-fiction) | Intuition, Gifts Ungiven, Fact or Fiction (goldfish and passive split; the duel split is R8) | none | 3 / 16 | |
| **P9 regeneration shield** | Isochron/dawn-charm + Swamps/korlash (a shield state consumed at the destroy and lethal-damage chokepoints, both players, outside combat; "can't be regenerated" readers in P1/P2) | Korlash (P10), Dawn Charm (P4), the existing regenerators (E16) | none | 0 own cards / ~10 | play change for the existing regenerator decks (GT) |
| **P10 grandeur** | Grandeur/linessa-zephyr-mage (PermAbilityMode::Grandeur, PayGrandeurCost) | Linessa, Oriss (+P11), Korlash (+P9) | P9, P11 | 2 / 16 | |
| **P11 cast-lock** | Boros Control/orims-chant (one `CastLocked` predicate, all-spells lock both sides, the free-cast gap closed = E18, turn-scoped no-attack) | Orim's Chant, Oriss | none (kicker exists) | 2 / 17 | Teferi's timing lock reuses it (W3) |
| **P12 spell copy** | AD/shattering-spree for "copy a spell, new targets" (Creative Technique's `StackEntry::is_copy`; replicate on a spell, reusing Hatchery Sliver's `replicate_count`); Boros Control/isochron-scepter for "cast a copy" (`cast_copy`, fires cast triggers). One StackEntry flag set, two rules concepts (CR 707.10 vs 707.12) | Shattering Spree (+P1), Isochron Scepter (+P13), Pyromancer Ascension (P19), Jaya, Fiery Negotiator -8, Rings of Brighthearth (ability copy, P18) | P1, P13 | 1 own / 7 + Scepter/Spree items | |
| **P13 imprint + cost-reducer unification** | Boros Control/isochron-scepter (per-permanent imprint field, Extraplanar Lens precedent); RCS/semblance-anvil (the reducer predicate open-coded at ~25 sites becomes one walk, built on I1's caster-aware `EffectiveSpellCostFor`). E10 rides in | Isochron Scepter, Semblance Anvil | I1 (R1) | 2 / 17 + 25 sites | identity for every existing reducer deck (smoke) |
| **P14 player-enchanting Auras** | Humility/curse-of-deaths-hold (Aura with Enchant player: attachment, SBA, wire) | Curse of Death's Hold, Curse of Misfortunes (searched upkeep put), Overwhelming Splendor (+P15, P16), Paradox Haze (P17) | none | 3 / 16 | |
| **P15 layers 4 / 6 / 7b** | Humility/humility (layer-6 ability loss + 7b set, folded into RefreshTypeStatics); AD/liquimetal-coating (`kTsAddedArtifact`, targeted until-EOT layer-4 grant). Living Plane adds land summoning sickness; Urborg / Yavimaya type-granting lands; Mycosynth Lattice. E24 | Humility, Living Plane, Mycosynth Lattice, Liquimetal Coating, Liquimetal Torque, Urborg, Yavimaya; Karn's +1 | none | 7 / 45 | duel AB vs EE (Opalescence, Enchanted Evening interplay) |
| **P16 single ActivationBlocked check** | AD/pithing-needle (searched name choice + one predicate at every activation site, mana abilities NOT exempt for Karn) | Pithing Needle, Karn (+P15), Overwhelming Splendor | P15 (Karn) | 2 / 16 | |
| **P17 upkeep trigger order + extra upkeep** | Blue Lifegain/venser-s-journal (CR 603.3b searched order; a fixed order is a sound fold except when Well of Lost Dreams is out) + Blue Lifegain/paradox-haze (additional upkeep STEP, per-step pins) | Ivory Tower, Venser's Journal, Land Tax (upkeep land search), The One Ring, Well of Lost Dreams, Scroll Rack, Porphyry Nodes (+P2), Paradox Haze (+P14) | P2, P14 | 8 / 48 | per-step pin unit (an unpinned second step is an in-window greedy) |
| **P18 madness instants + discard outlets** | Madness/fiery-temper (CastFromMadness instant branch, searched divided damage from Violent Eruption, duel AfterCast routing gated on the duel hook) | Fiery Temper, Violent Eruption, Jaya Ballard (three {T}+discard modes), Plargg // Augusta (MDFC creature back face), Monument to Endurance, Chandra Ablaze (+P5 for -7), Rings of Brighthearth (+P12) | P5, P12 | 7 / 45 | census of Jaya's fan early (mode x target x discard x madness x Rings) |
| **P19 splice** | Arcane/glacial-ray (SplicePack on Action / StackEntry, ResolveSplicedParts with 608.2b, a price via ChargeDecisionUnits, Desperate Ritual byte-identical); Evermind's `no_mana_cost` absorbs the Profane Tutor / Lotus Bloom skip; Psychic Puppetry's tap-or-untap resolver | Glacial Ray, Psychic Puppetry, Evermind, Wear Away (+P1), Pyromancer Ascension (+P12) | P1, P12 | 5 / 34 | Dragonstorm identity |
| **P20 opponent discard** | Swamps/hymn-to-tourach (random, chance node) + Swamps/thoughtseize (reveal, caster's pick; IoK = MV filter). Goldfish uses the passive opponent's dealt hand (core/OpponentDeck.h) | Hymn, Mind Twist, Thoughtseize, Inquisition, Syphon Mind | none (duel hidden info is W3) | 5 / 34 | free-turn fairness (Q6) |

Not separate packages:
* Ward has no goldfish consumer, so it moves to W3.
* Naban's ETB doubling and typecycling sit in W1-1 (only Wizards / Atemsis consume them; param-gated).

---

## 6. Wave 3: DUEL ARCHITECTURE

| Item | Architecture stage | Cards / decks that need it |
|---|---|---|
| Countered-response effects, caster-aware cost, R2 counters | R0, R1, R2 (= I1) | every counter deck |
| Counter wars, re-priority, stacking | R3, R3b, R4 (split `window_x_op`), R5 (uncap) | Counterspells, Atemsis, Isochron, AD (Muddle), BL (Foil), Wizards (Patron Wizard); U2 tax prune |
| Modal duel menus | R6 (ModalOptions, windows) | Cryptic, Charm, Sublime, Dawn Charm |
| Graveyard-source responses, flashback answers | R7 | Snapcaster, Gearhulk, Ancient Grudge flashback at instant speed, Unburial Rites |
| FoF split, steal, counter ability | R8 (C8 steal, C9) | FoF, Archmage's Charm steal mode (also fixes Kiora / Vampire / Bolas duels), Sublime |
| Viewer decisions | R9, R9b | every new human decision (`audit_viewer_decisions.py`) |
| **End-step own-instant window** (draw-go) | §5; OwnActionOptions exists on `wip/duel-stage3-final` (cycling at the end step) | FoF, Charm, Cryptic, Dig, Flow, Silundi, Peer, Reach, Eerie, Glacial Ray, Ire; EOT cycling (Triomes, Lórien, Miscalculation) |
| Flash creatures / composite casts | §6 | Snapcaster, Gearhulk, Teferi's grant (Atemsis), Vedalken AEthermage |
| Off-turn instant removal / activations | §9 "other response sites" + `duel-stack-priority.md` S4 | GftT, Rend Flesh, Decay, Consuming Corruption, Smash, Boomerang, Psychic Puppetry; ArtifactHateOptions (Gorilla Shaman, Ratchet Bomb, Tormod's Crypt, Torque); Jaya Task Mage; **PG4 ping responder menu** (Razorfin, Sharpshooter); Maze of Ith (AfterAttackers + own-turn post-blocks); Karakas |
| Hold vs deploy | H0-H6 | every instant-heavy deck; H6 = Counterspells |
| **LD-F: land destruction forecast** (ForecastAlt skips lands, DefenderLeaf prices creatures only, so LD scores as "we lost a land") | new; one fix for all LD, in DuelRunner `ForecastAlt` (Crucible/strip-mine) | Strip Mine, Wasteland, Stone Rain, Molten Rain, Pillage, Roiling Terrain, Ruination, Jokulhaups, Deus, Ajani -7, Thalia and The Gitrog (enter tapped), Harbinger |
| **Attackable planeswalkers + loyalty across the channel** | lives on `wip/duel-midburn-integrated` (c112ce19c, 90e560156, 3d5f4bc6b, 4ebf5a399; 58 patches not in `wip/duel-stage3-final`); `MTG_DUEL_PW_LEAF` stays off (USER call) | Ajani, Elspeth, Sorin, Ob Nixilis, Narset, Chandra Ablaze, Jaya FN, Karn |
| **Opponent graveyard / hand / emblems / player-auras on the wire** | new wire verbs (`DuelWire` / `DuelChannel`) | Farewell graveyard mode, Tormod's Crypt, Reanimate (either graveyard), Hymn / Thoughtseize / Mind Twist / Syphon (hand count + random discard over the real hand + chance node over samples), Atemsis reveal, Narset cap (MsgKind::Wheel), Ob -8 emblem, Curses / Paradox Haze attachment, Orim's Chant / Teferi lock |
| Trigger response windows | `duel-stack-priority.md` S1 / G2 / G3 | Sublime counter-ability, Tormod's Crypt vs graveyard triggers, Atemsis trigger |
| Active-side priority in its own combat | S4 / G6 | Abrupt Decay, Maze own-turn (Q19) |
| Ward, umbra projection, reveal publicity | E28, E26, E27 | Archmage of Echoes; Auras; revealing tutors |

---

## 7. Branching and validation route

* **Base:** the combined duel tip. It is `wip/duel-stage3-final` (2fb1076b4, also I1's base) plus the walker commits on
  `wip/duel-midburn-integrated` (58 patches it lacks). Both are 98+ commits ahead of `feature/control-mode`. The parent
  or the duel owner names the exact combined commit; every wave branches from it.
* **One integration branch per wave:** `wip/ctl-w0-data`, `wip/ctl-w1`, `wip/ctl-w2-<pkg>`, `wip/ctl-w3-<stage>`, in
  ONE worktree under `.claude/worktrees/ctl-int`. Integrators run SERIALLY: each takes the previous branch tip.
  * There are **no per-deck worktrees.** `cards.json` is one file, and SpellEffects.h / TurnSolver.cpp are shared by
    every batch, so per-deck branches would conflict on every landing.
  * A fresh worktree is a ~551-target full rebuild (hours on 2 cores). Reuse the same worktree's build directory so
    builds are incremental.
  * Build under `scripts/box_lane.sh --slots 2`. When BOX.lock is free, run a full-core build as the one big job
    instead.
* **W0 vs I1:** both add `cards.json` entries. Land W0 after I1, or rebase W0 onto I1. Data entries are independent
  objects, so resolving the conflicts by hand is mechanical.
* **Order:**
  1. I1 (running).
  2. W0a + W0b, with an Ancestral Vision research check first.
  3. E11 standalone (it moves the small set).
  4. W1-1 -> W1-2 -> W1-3 -> W1-4.
  5. W0c + W1-5 after I1.
  6. Then, by section 1's GF column (cheapest decks first): P1 / P2 / P3 / P9 / P11 roots -> P4 -> P5 / P13 -> P12 ->
     P18 / P19, and P6 / P7 / P8 / P14 / P15 / P16 / P17 / P20 alongside.
  7. W3 per the architecture docs' own order (R3 needs `nck`; H0-H4 before S1/S2 unless the USER says otherwise).
* **Per-deck readiness:** when a deck's last card lands, run the analyze-deck route from Stage 3 (play validation,
  claude-play sweep fanned out as the repo rule says, USER references). For goldfish decks, the suite gate (3x Hinata)
  comes before any mulligan or value-leaf work.
* **Duel census as regression (proposal for the USER, Q1):**
  * Several of these decks are duel-only (Q2). They cannot get goldfish GT, and the suite gate never sees them.
  * Proposal: a standing **duel census tier**. Each duel-only deck plays every small-set deck in both seats on fixed
    seeds, in ONE pooled `mtg --batch`.
  * Fingerprint: per pairing, wins and average game length, plus a plan-signature digest. It is accepted like GT
    (an accept flow, never hand-edited) and built on `scripts/verify_duel_small_set_census.py`.
  * Cost is capped like the 3x rule, with a duel yardstick (e.g. EE vs Stompy).
  * It REPLACES goldfish GT for duel-only decks, and duel-moving fixes (E11, E20, R-stages) are judged on it.
  * Default until you answer: duel A/Bs per change on the small set (today's practice), no standing tier.

---

## 8. Open USER questions (deduplicated; defaults taken; nothing waits on them)

These exclude everything a rule or a recorded ruling settles. Settled items:
* sound folds are ON (Squee's "may", Chandra -7 "cast all", Jokulhaups float all-or-none, Atemsis reveal decline);
* searched choices are not questions (the Scepter imprint set, Commit's goldfish self-target);
* the Wizards legend rule (USER ruling);
* cast orders: agent drafts one per deck and the USER reviews (10-14 ruling); still owed for all 16, Counterspells and
  Crucible first.

**Q1. A standing duel census tier** (section 7) for duel-only decks, replacing goldfish GT.
* Default: no tier; per-change duel A/Bs.

**Q2. Which new decks are duel-only** (a goldfish-disabled `decks/<Name>/<Name>.modes.json` marker, the EE precedent)?
* Candidates:
  * Artifact Destruction: the goldfish opponent has no artifacts, so every removal spell can only hit our own
    permanents.
  * Counterspells: the counters are inert in goldfish.
  * Humility: a lock deck with no goldfish win path (Living Plane's 1/1 lands only).
  * Red Land Destruction: its LD is pointless in goldfish, though Bolt / Chandra / Deus do win.
  * Isochron: the Chant lock is inert in goldfish.
* Default: all stay goldfish-enabled until their analysis; AD, Counterspells and Humility are proposed duel-only.

**Q3. Build out-of-combat regeneration (P9) now?**
* Korlash needs it in the duel (it blocks and faces sweepers). Dawn Charm's mode 2 needs it, and Pillage, Wrath and
  Jokulhaups' "can't be regenerated" read it.
* The alternative is a USER-owned card deferral of Dawn Charm mode 2 (the Isochron list has no creatures, so it only
  ever helps the opponent).
* Default: build P9.

**Q4. Karn, the Great Creator -2 and the sideboard.** The AD `.cod` side zone holds 10 artifacts: 2 Mycosynth
Lattice, Sword, Needle, Ratchet Bomb, Scepter, Tormod's Crypt, 2 Sculpting Steel, Sylvok Replica.
* Is it Karn's wish toolbox, reachable in every game? Or a real games-2/3 sideboard?
* Default: the wish toolbox, each card a singleton (the Living Wish precedent).

**Q5. Discard buckets (USER-owned) for Atemsis:**
* should Commit // Memory be a PREFERRED discard for Flow of Knowledge / the Atemsis loot (it enables Memory from the
  graveyard)?
* should cleanup / loot discard keep mana-value class diversity for Atemsis's six-MV reveal (duplicates of an MV
  first)?
* Default: no special bucket; the searched discard fan decides.

**Q6. Goldfish fairness for discard locks.**
* When Thoughtseize / IoK / Hymn / Mind Twist / Syphon Mind strip the passive opponent's last nonland card, should the
  free-turn lock be vetoed when the stripped hand held a castable permanent (as Sire of Insanity is,
  `MTG_FREE_TURN_SIRE_FAIR`)?
* Should one-for-one discard put a deck in the lock trait (`DeckMayLockOpponent`)?
* Default: veto ON, trait IN.

**Q7. Swamps' duel mulligan policy.** A goldfish-generated keep table / value leaf scores Hymn and Mind Twist as
blanks.
* Default: no keep-table generation for Swamps until you decide the policy (e.g. duel-generated or hand-written).

**Q8. Plargg // Augusta.** Augusta needs {W}, and the only white source is a Monument Treasure. Do you ever cast
Augusta?
* Default: the back face is modelled and offered.

**Q9. Torrential Gearhulk:** do you ever flash it in without the recast?
* Both options are offered either way; the answer only informs a later provider ORDER.

**Q10. Cryptic Command's "counter target spell" aimed at our OWN spell** (ledger Q2) is currently OMITTED.
* Under the 2026-12-22 prune rule, a line-removing prune needs data plus your agreement, so the rule-consistent default
  is to OFFER it.
* Recommend: offer it, and measure an omit lever later if the census shows waste. Current default: omit (provisional).

**Q11. Archmage's Charm's draw mode on the opponent** (ledger Q3) is offered only when it decks them. This ties to the
still-open Stroke of Genius question.
* Humans see both.
* Default: as Stroke.

**Q12. Fact or Fiction split model** (U4 / ledger Q4).
* Inside searches, the opponent's split is a choice node admitted by wave. When it is not admitted, the default is
  "public card values, minimise the better pile".
* Alternatives: the best card alone; the exact worst case (~16x cost).
* Default: the rule above.

**Q13. PROVISIONAL partials until trigger / activation priority points exist (S1 / G1):**
* Sublime Epiphany's "counter target activated ability" exists only at the Cyclone cycling site;
* Tormod's Crypt cannot answer a graveyard trigger (Emrakul shuffle, Snapcaster ETB).
* Sign-off for bracket notes? Default: PROVISIONAL bracket notes.

**Q14. The tax-counter prune once counter wars exist** (U2 / ledger Q1).
* Today a tax counter is offered only when the payer cannot pay. The Jwari / Miscalculation drafts would extend it to
  hand-cast tax counters.
* It is lossy in a counter war (Miscalculation to drain, then Counterspell).
* Recommend: delete it in R5. Default: it stays (it is yours), and R5's A/B reports what it costs.

**Q15. Split route for counter wars (U1):**
* (a) keep the exchange in the responder's process (~1 week);
* (b) the S3 wire first (2+ weeks, blocks R5).
* Default: (a).

**Q16. OwnerChoose choices into the exchange (U3; R9b)** moves Cyclone, Snow and Mill duel play.
* Default: after R5, with its own A/B.

**Q17. Hold-vs-deploy within-turn anticipation (hold Q1):**
* (a) accept it and report pass-then-counter frequency;
* (b) forbid "pass now, counter later in the same turn" in the prediction.
* Default: (a).

**Q18. Order of the big duel items (hold Q2):** H0-H4 before the stack work S1/S2.
* Default: yes.

**Q19. Active-side priority in its own combat** (Abrupt Decay mid-combat; Maze of Ith on our own turn). Is it in
scope now?
* Default: recorded as a known gap (S4 / G6).

**Q20. The cycling opt-in.**
* `DecisionProvider.h` records "opt the other cycling decks into `CyclesAreSearched`" as an open USER question.
* The 2026-09-30 no-greedy rule appears to settle it: the legacy loop is a greedy in-window dig (E7).
* Default: the new decks are searched, and E7 converts the existing decks as a validated play change. Confirm, or say if
  you want the existing decks left as they are.

**Proposed prunes: not questions yet, because they need data first.** Each is default OFF, needs a held-out A/B plus a
d8 b0 / DPE check, then your agreement:
* goldfish NeverCast for sweepers: Wrath, DoJ, Jokulhaups, Farewell (Boros drafts);
* Farewell P1;
* Consuming Corruption own-target / NeverCast;
* Ob Nixilis -3 own targets;
* Atemsis flash only at AfterAttackers / EndStep under Teferi;
* delve lands-first;
* Silundi Vision decline-reveal not offered in the duel (an information-hiding line);
* Pack Hunt P2 / P3;
* Gifts Ungiven size-0;
* Cryptic own-basic bounce;
* Sublime P1;
* Crucible "replay a fetch only if a drop remains";
* Jaya Task Mage target / discard narrowing.

**For your review (ORDER only; nothing removed):**
* Witch's Cottage target order: Korlash > Nightmare > decline;
* Crucible LD target order under small budgets: colour source > utility lands > untapped first.

## Addendum 2026-12-24 (parent): engine-fix items found during W1-1
| ID | Defect | No-greedy? | Moves | Found by |
|---|---|---|---|---|
| E32 | Kitesail Larcenist's Vial put still takes the provider's treasure-target pick (the same in-window greedy pick shape E5 removed for ETB choices) | **YES** | Pirates | W1-1 |
| E33 | Duel: the passive-opponent bounce fold also applies in duels, so Brinelin / Hullbreaker (Sea Creatures) can never bounce an opposing permanent there (W1-1 re-gated the lift to Aether Channeler only) | completeness | Sea Creatures duels | W1-1 |
| E5b | A Vial put inside a DUEL response window still resolves the provider default for an ETB look/dig | **YES** | Vial decks in duels | W1-1 |
