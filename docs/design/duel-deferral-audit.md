# Duel deferral audit: goldfish deferrals that matter in 1v1 (EE vs the 16-deck gauntlet)

Status: AUDIT (2026-12-05). This was a read-only pass over `wip/duel-s1` at `bf993863d`: nothing was built or run.
**Round 2 (2026-12-06): `duel-audit-round2.md`** consolidates a second, deeper audit (65 findings R2-1..R2-65 and a
fix plan). Rows below that round 2 corrected or deepened carry a "(corrected / deepened in round 2, R2-n)" note.
The USER asked, verbatim: *"Have all of the deferred features of decks been addressed for 1v1 or is this still an
ongoing task?"*

**Answer: no, this is still ongoing.** Many cards were implemented against the passive goldfish opponent. A number of
their deferrals and folds are now live in the duel and are NOT modelled there. A few of them make a whole matchup
meaningless today: Mill's mill, Creature Giving's gifts, and the cross-side cast and tap punishers.

Sibling doc: `duel-provider.md` covers the PROVIDER side: inherited goldfish restrictions and orderings, and the design
of a 1v1 provider. This doc covers CARD MODELLING and the CHANNEL. Where a gap is a provider pick or prune, the row says
so and points there.

**Method.**
* Every card in the 17 mainboards was checked: 241 unique cards, the decklists in `decks/<Name>/`, and Mill at
  `decks/Mill/Mill.cod`, which is the path used by the exp6b manifest.
* Each card's `oracle_text` bracket notes and `parameters` were read from this worktree's `src/cards/data/cards.json`.
* Cards with no note but with opponent-facing text (counters, removal, mill, "each player", blocking keywords) were
  checked against their parameters and the code that reads them.
* Duel status was checked against `src/duel/DuelChannel.cpp`, `src/duel/DuelRunner.cpp`, `src/ai/Blocking.cpp`, and the
  provider hooks in `src/ai/DecisionProvider.h`.
* Card counts are mainboard copies.

## 0. How the duel carries the opponent (what decides "MODELLED")

The following was read from code. It decides most rows of the table.

* **Two states and a diff channel.** Each side keeps its own state, and the other side appears there as PROJECTIONS.
  Nonland projections are `def_absent`, so they have no triggered, activated or static abilities
  (`DuelChannel.cpp:71-98`).
  * Only these are baked onto a projection: P/T, flying, reach, trample, menace, first or double strike, deathtouch,
    lifelink, indestructible, hexproof, and shroud as hexproof (`:83-107`).
  * NOT carried: protection from colours, blocker restrictions ("can block only fliers"), granted hexproof that the
    owner's state does not compute, regeneration, umbra armor, and any static, triggered or replacement ability.
* **What crosses the channel** (`Diff`, `DuelChannel.cpp:140-187`):
  * life delta, poison;
  * a projection that left the battlefield, as Destroy, Exile or Bounce;
  * Tap.
* **What does not cross**, logged only as `unsupported` (`:163`, `:184`):
  * control change;
  * a permanent given to the other side (a gift);
  * counters and attachments.
  * A card tucked into a library is turned into an Exile, logged as `approximated` (`:179`).
* **A Life message is a raw delta.** It is applied as `me.life += amount` (`:199-200`). It is not a damage or lifegain
  event in the owner's state, so no replacement or watcher fires there.
* **Projections are rewritten before each turn.** `Project` removes every foreign permanent, and every projection card
  in the graveyard, hand or exile (`:118-130`). It then pushes fresh copies straight onto the battlefield (`:135`),
  without the enter cascade. Three consequences follow:
  * a gift token made in the other state lives at most until the next projection;
  * exile LINKED to an object ("until it leaves") loses its card;
  * no "whenever a creature enters" watcher ever sees an opposing permanent arrive.
* **The opponent's hidden zones are empty in each state.** The passive opponent's library and hand are cleared
  (`duel-s1-plan.md` 3.3). Its graveyard is not projected either. So mill, "reveal the top card", "exile the top N", and
  graveyard counts act on nothing.
* **Instant speed.** The non-active side has exactly two response windows:
  * Parallax Wave's fade counters at the opponent's combat (`DuelRunner.cpp:171-204`);
  * Force of Vigor in response to Unpredictable Cyclone's cycle (`:206`).

  There is no window in which the non-active side answers a CAST: no counterspell, and no instant-speed removal or
  sacrifice on the other player's turn.
* **Turns strictly alternate.** `RunDuelTurn` is one `RunTurn` (`GameEngine.cpp:169-178`), and nothing under
  `src/duel/` reads `pending_extra_turns` (grep). An extra turn is therefore not taken as a turn of its own before the
  other side's. What the leftover counter does in the next `RunTurn` was not traced.
* **Combat with blockers is real.** The defender's block is searched (`Blocking.cpp`). It reads evasion params and keywords
  of the side's OWN creatures:
  * trample (`Blocking.cpp:117`, `:643`);
  * fear (`:211`);
  * "can't be blocked by power <= 2" (`:214`);
  * landwalk against the defender's lands (`:59`);
  * protection from everything (`:69`);
  * regeneration and umbra armor (`:383`, `:477`).

  **So many card notes that say "trample / evasion is inert: no blocker path in Combat.cpp" are STALE for the duel.**
  Those keywords are modelled for the attacker's own creatures.

## 1. Table: cards with a 1v1-relevant gap

Key:
* **Status:** MODELLED / PARTIAL / NOT MODELLED, in the duel at `bf993863d`.
* **Impact:** the effect on the EE-vs-gauntlet win share. HIGH = it changes who wins in plausible games.
* **Bias:** the direction the gap moves EE's measured share today. "pro-EE" means the duel over-states EE.

| deck(s) | card (copies) | deferred / partial part (note quoted) | duel status | impact | bias | fix sketch |
|---|---|---|---|---|---|---|
| MIL | Hedron Crab (4), Ruin Crab (4), Fractured Sanity (4), Glimpse the Unthinkable (2), Archive Trap (4), Tasha's Hideous Laughter (4) | no note; params `landfall_mill_opponent`, `spell_mill_opponent`, `spell_exile_opponent_until_mv` act on the passive opponent's library | **MODELLED (E8, 14th agent)**: `DuelChannel.cpp` ReadsOpponentLibrary / HiddenLibrary (:96, :110), Project fills the library (the deck-out gate live), Diff (:270) sends Mill / ExileTop counts, Apply (:398) mills / exiles the owner's REAL top cards. Tasha (15th agent): the run is recorded against the projection (`SpellEffects.h` ResolveOpponentLibrarySpell, `GameState::duel_until_mv_runs`) and crosses as ExileUntilMv, repeated on the owner's REAL top cards (Apply :440); searches only ever see the determinised copy. Deck-out is decided on the owner's real library (`DuelRunner.cpp` y_lost). PARTIAL left: Archive Trap's free cost (opponent searched) not carried; order of mill vs Tasha within one turn is not kept | HIGH (the whole matchup: EE 100%) | pro-EE | A `Mill{n}` / `ExileTop{n}` message, plus the other side's library COUNT projected as placeholder cards. Tasha's needs the owner to resolve the MV walk in its own state. Archive Trap's free cost needs "the opponent searched this turn" carried. |
| MIL | Counterspell (4) | no note; `counters_target_spell_to_graveyard`; Mill's provider never casts it (`NeverCast`, `DecisionProviders.cpp:1605-1613`) | NOT MODELLED. No cast-response window, and never cast | HIGH | pro-EE | The cast-response window for the non-active side (engine-wide gap E2), then lift `NeverCast` in the duel provider. |
| MIL | Drown in the Loch (4) | no note; modal counter / destroy by the target controller's graveyard size; `NeverCast` | NOT MODELLED. No window, never cast, and EE's graveyard is not projected | HIGH | pro-EE | E2 + a graveyard count in `PublicView` + lift `NeverCast`. |
| MER | Vodalian Hexcatcher (4) | "PARTIAL, USER-APPROVED 2026-11-01: the sacrifice/counter ability is not modelled" (results 12, known limit 1) | NOT MODELLED. Every EE spell is noncreature | HIGH | pro-EE | E2 with a TAX counter (the payer chooses to pay {1}). Then the EE-side exception from the known limits: keep {1} up, or enter untapped, against an untapped Merfolk while a Hexcatcher is out. |
| BRN, MRW | Eidolon of the Great Revel (4 + 3) | `on_cast_trigger_max_mv 3` fires for its controller's casts only | **MODELLED (E3, 14th agent)**: a whitelisted projection keeps its definition (`DuelChannel.cpp:79` CrossSideCard), so FireOnCastTriggers deals the 2 to EE in EE's state | HIGH | pro-EE | A cross-side trigger whitelist (E3): the owner's public static or trigger is evaluated in the OTHER state, either as a def-present projection or by a channel counter (casts with MV <= 3 -> Life -2 each). |
| PD | Manabarbs (4) | "PARTIAL: 'a player' -- only OUR taps are modelled; the goldfish opponent never taps a land for mana" | **MODELLED (E3, 14th agent)**: def-present projection + `ArmCrossSide` (`DuelChannel.cpp:85`) arms the damage events in EE's state. Left: PD's Tamanoa / Purity gain on that damage (E9) | HIGH | pro-EE | E3: count EE's land taps for mana in EE's state while an opposing Manabarbs is projected. Each tap is 1 damage to EE. **(deepened in round 2, R2-25):** that understates it -- on PD's board each tap is also a Tamanoa gain (doubled per Rhox Faithmender) that Vito drains and Dina drains 1 per event: 2-4x the modelled clock. Needs E9 structured Life events. |
| PD | Spellshock (3) | "PARTIAL: 'a player' -- only OUR casts are modelled" | **MODELLED (E3, 14th agent)**, as Eidolon. Left: PD's lifegain on it (E9) | HIGH | pro-EE | E3, the same as Eidolon with no MV cap. |
| CG | Hunted Phantasm (4) | `etb_opp_creates_tokens 5` ("five real opponent 1/1 Goblin tokens ... so each drains per Suture Priest") | **MODELLED (E1, 14th agent)**: `DuelChannel.cpp:386` Diff sends a Gift per token; Apply (:416) creates it under the receiver through the enter cascade; it is projected back as the receiver's permanent | HIGH (results 3: "its gifted creatures never reach EE") | mixed (EE loses 5 chump blockers; CG loses its engine) | A `Gift{card}` message (E1): the token is created under the receiver's control in the receiver's state, through the enter cascade. |
| CG | Defense of the Heart (4) | `upkeep_sac_tutor_opp_min 3`: "if an opponent controls three or more creatures" | **MODELLED (E1, 14th agent)**: gifted tokens persist as EE's permanents and are projected back, so the count sees them | HIGH (with the gifts) | pro-EE | Fixed by E1. No card change. |
| CG | Varchild's War-Riders (4) | `cumulative_upkeep_opp_token`: "Have an opponent create a 1/1 red Survivor" | **MODELLED (E1, 14th agent)**, `DuelChannel.cpp:386`. **(deepened in round 2, R2-44, R2-54):** the upkeep is ALWAYS paid (one-option provider answer) and its age counters MORE-dominate, both goldfish premises that arm EE in a duel | MED | mixed | E1; then a searched pay-vs-sacrifice pin and `EqualRequired` age counters in the CG duel class. |
| CG | Forbidden Orchard (4) | "the Spirit trigger (taps_spawn_opp_token). Modelled per the deck's actual play" | **MODELLED (E1, 14th agent)**, `DuelChannel.cpp:386`. **(deepened in round 2, R2-43):** the gift fires every turn whether or not the Orchard is tapped, so CG cannot decline arming EE | MED | mixed | E1; then the trigger at the mana-tap site on a duel side. |
| CG | Suture Priest (4) | `opp_creature_enters_life_loss 1` | PARTIAL: gifted tokens now cross (E1) and drain on creation in CG's state; EE's OWN creatures entering are still unseen (E4) | MED | pro-EE | E1, plus an "entered since last projection" flag on new projections so enter watchers fire (E4). |
| AL | Reverent Silence (4, free) | "Destroy-all-enchantments includes your own Aria/Remedy -- the search avoids casting it when it would break the combo" | PARTIAL. The destroy reaches EE's projections, which are enchantments (and under Enchanted Evening every EE permanent is), and crosses as Destroy. But AL's search and leaf price only its own clock, so a wipe of EE's board is not valued; it is cast as a Remedy enabler. **(corrected in round 2, R2-46):** first and structurally, the FREE mode is never emitted without a live or in-hand Tainted Remedy (`TurnSolver.cpp:46280-46294`, `DecisionProviders.cpp:12324-12348`); only the {3}{G} hard cast remains | HIGH | pro-EE | A duel leaf or provider order that prices the opponent's key permanents (`duel-provider.md` B). Once E5 lands, under Enchanted Evening AL's own lands must also die to it in AL's state. |
| EE | Parallax Wave (4) | "on ANY leave route ... every linked card returns under its owner as a new object" | **MODELLED (E10, 14th agent)**: the owner holds the link (`DuelChannel.cpp:244` LinkOwnerExile; Exile messages carry the source); the card returns when the source leaves in either state (`SpellEffects.h:17458` projection leave hook; Diff Return / Apply :473; Project safety net :257); the combat window parks the exile linked on both sides (`DuelRunner.cpp:225`, :353). Left: the response leaf still prices a Wave exile as permanent removal | HIGH | pro-EE | An `ExileUntil{src}` message with a link kept in the OWNER's state. When the source leaves (in EE's state), the channel sends `Return{numbers}` and the owner re-enters them through the enter cascade. |
| EE | Oblivion Ring (1) | "LTB: on ANY leave ... returns" | **MODELLED (E10, 14th agent)**: the same link as the Wave | MED | pro-EE | The same ExileUntil / Return pair. |
| UC | Emrakul, the Aeons Torn (4) | "Cast trigger: cast_trigger_extra_turns 1"; annihilator 6 "oldest first (the opponent's choice, a fixed rule)"; "Protection from spells that are one or more colors: NOT modelled, PROVISIONAL inert" | **MODELLED (E11, 14th agent)**: the extra turn (`DuelRunner.cpp:1266`, :1488: the side's half-turn is queued again, the round not advanced). PARTIAL (annihilator: the attacker picks oldest-first projections, which cross as Destroy, not sacrifice). NOT MODELLED (protection: matters once Enchanted Evening makes Emrakul a Force of Vigor target) | HIGH | pro-EE | The driver runs `pending_extra_turns` as extra half-turns of the same side, with the channel in between. Annihilator becomes an EDICT message (E6) that the owner resolves by its own choice. Bake protection-from-colours onto projections, and read it at the targeting sites. **(deepened in round 2, R2-7, R2-8):** the oldest-first victims are EE's earliest lands and their mana Auras, and the trigger resolves before EE's only response window (the Wave). |
| UC | Remand (4) | "MODELLED as a SELF-TARGETED Remand"; "Instant timing collapses to the main phase" | NOT MODELLED against EE's spells | MED | pro-EE | E2. |
| SPI | Mausoleum Wanderer (4) | "PARTIAL, PROVISIONAL (user sign-off owed): the SACRIFICE/counter ability is not modelled" | NOT MODELLED. It hits Calming Verse, Idyllic Tutor and Force of Vigor | MED | pro-EE | E2 with a tax counter of X = power. |
| SPI | Drogskol Captain (4) | "PARTIAL, PROVISIONAL (user sign-off owed): the HEXPROOF grant is not modelled" | NOT MODELLED. Other Spirits are projected without hexproof, so EE's Wave (in the combat window too), O-Ring and Force of Vigor can target them | MED | pro-EE | Model the grant in the owner's state; the projection then bakes it (`DuelChannel.cpp:95`). |
| SPI | Skyclave Apparition (3) | target = `EtbOptionalExileTargetPick`, "a stated IDENTITY FOLD -- the opponent's largest body"; the leave trigger gives the owner an X/X token | PARTIAL. The exile crosses. The single autonomous pick is no longer an identity against EE's lock pieces (O-Ring, Wave, Opalescence, Presence are all MV <= 4). The leave token now crosses as a gift (E1, 14th agent) | MED | pro-EE | Search the target (one variant per legal target class; `duel-provider.md`). The leave token goes through E1. |
| STO | Terastodon (2; a Natural Order target) | "The passive opponent controls no noncreature permanents in this sim, so the live mode destroys OUR OWN"; param `etb_destroy_own_noncreature_max` | NOT MODELLED against EE: own permanents only. The Elephants for the destroyed permanents' controller are gifts | MED | pro-EE | A targeted "up to three noncreature permanents, either side" mode. The K heuristic stays a provider order (USER-owned, MTG_TERA_K). Elephants for EE go through E1. |
| UC | Toxic Deluge (2) | "Goldfish-inert (USER ruling 2026-10-27: 'I wouldn't cast Toxic Deluge ... fine to prune')" | NOT MODELLED (pruned) **and NOT IMPLEMENTED (corrected in round 2, R2-30):** the card has no pay-X-life cost and no -X/-X param; its own note says so | MED (EE's Opalescence army) | pro-EE | Implement the card first (mtg-rules skill), then a duel provider un-prunes it per USER ruling 2 (`duel-audit-round2.md`, WP13). ~~The sweep itself is a symmetric -X/-X that the engine already resolves.~~ |
| CL | Unexpectedly Absent (3) | "Pruned search: X=0 only ... and opponent-creature targets only" | **NOT MODELLED (corrected in round 2, R2-37): the autonomous search never casts it at all** (`OffersTuckRemovalCast` default false, USER doctrine 2026-08-14; `TurnSolver.cpp:45707-45716`). A tuck crosses as Exile ("approximated") | MED | pro-EE | The duel provider widens it to every opposing nonland permanent. A `Tuck{n, depth}` message is optional (LOW). |
| GNT | Inferno Titan (4) | "'Divided as you choose among one, two, or three targets' collapses to 3 at the opponent's face: PROVABLY OPTIMAL" (vs passive) | PARTIAL. Face only. Never kills EE's Opalescence bodies or blockers | MED | pro-EE | A divided-damage allocation over opposing creatures plus face, searched or provider-ordered (shares E7 with Fury). |
| DRG | Scourge of Valkas (4), Dragon Tempest (4) | "'any target' collapses to the opponent's face ... byte-identical vs a passive opponent" | PARTIAL. Face only | MED | pro-EE | A target axis (face or an opposing creature), as `SearchesFixedBurnTargets` does for spells. |
| 1DB, MRW, DRG, GNT | Lightning Bolt, Chain Lightning, Fireblast, Rift Bolt, Skewer the Critics, Lightning Helix, Boros Charm, Grim Lavamancer, Needle Drop | `SearchesFixedBurnTargets` is false except for Burn's MidrangeBurn provider (`DecisionProvider.h:310-314`, `DecisionProviders.h:1876`): "Any targets opponent face" | PARTIAL. Face only for these decks. **(corrected in round 2, R2-40):** decks/Burn routes to `BurnProvider`, not MidrangeBurn, so BRN's Lightning Bolt (4) and Shard Volley (4) are face-only too; Grim Lavamancer is NOT face-only (its ping is enumerated over creatures) but ignores opposing hexproof / shroud (R2-1) | MED | pro-EE | Turn the axis on in the duel provider for every deck, BRN included (`duel-provider.md`). |
| LFE | Fury (2) | `EtbDividedDamageAlloc`: "a stated DOMINANCE FOLD: no targets, because the goldfish opponent's creatures never block or attack" | PARTIAL. It deals 0 damage to EE's bodies | MED | pro-EE | E7: the fold is invalid when the opponent has a real board. Allocate over opposing creatures. |
| MER | Spreading Seas (2), Tide Shaper (4); with Lord of Atlantis / Master of the Pearl Trident islandwalk (4 + 4) | Seas `land_aura_can_target_opponent`, `land_aura_sets_island`; Tide Shaper `kicked_etb_target_land_island`; islandwalk "has no effect against the passive opponent" | PARTIAL. **(corrected in round 2, R2-20):** islandwalk IS live: in Merfolk's state the Aura / `islandize_target` keeps the projected land's number across projections, so the EE land stays an Island there and Merfolk's attacks and EE's searched blocks see it. What does not cross is EE's side: in EE's state the land keeps its types, colours and abilities, and an Enchant-Forest Aura (Utopia Sprawl) stays on it | MED | pro-EE (EE's mana) | An `Attach{aura, host}` message, or a land-type override message applied in EE's state only; sweep a Seas whose host is gone. |
| AL | Swords to Plowshares (3) | "The autonomous search is UNCHANGED and still declines to hand a passive opponent life" | PARTIAL. It exiles an EE creature only as Remedy damage | LOW | pro-EE | The duel provider allows it as plain removal. |
| BD | Creative Technique (4) | demonstrate: "OPPONENT COPY IMPLEMENTED ... when the opponent HAS a library (opponent_library_dealt ...)" | NOT MODELLED. EE's library is not in BD's state, so EE never gets its free spell. The copy yes/no is provider-owned "default copy" | LOW (EE ~0-2% vs BD) | anti-EE | E8: the owner resolves its copy in its own state (a `FreeWalk` message). Copy-or-not becomes a duel USER decision. |
| 1DB, BRN, MRW | Goblin Guide (12) | "implemented against the current passive opponent's library" | NOT MODELLED. EE never gets the land | LOW | anti-EE | E8: a `RevealTopLandToHand` message resolved in the owner's state. |
| UC | Ulamog, the Ceaseless Hunger (1) | attack: "defending player exiles the top twenty cards" (param `attack_exile_defender_top`) | **MODELLED (E8, 14th agent)**: the attack exile crosses as ExileTop. The cast trigger IS modelled (Exile, either side, searched) | LOW | pro-EE | E8, an `ExileTop{20}` message. |
| UC | Ulamog, the Infinite Gyre (1) | annihilator 4 "the opponent sacrifices oldest first, a fixed rule" | PARTIAL: oldest-first, crossing as Destroy | LOW | pro-EE | E6 (edict). |
| CL | Ranger-Captain of Eos (1) | "the effect ('opponents can't cast noncreature spells') is INERT" | NOT MODELLED. It needs a sacrifice at instant speed on EE's turn | LOW | pro-EE | E2 (a window at the start of EE's turn). |
| MER | Sink into Stupor (2) | "Merfolk search offers only the permanent mode" | PARTIAL. The permanent bounce crosses; the spell mode needs a window | LOW | pro-EE | E2. |
| MRW | Boros Charm (4) | modal; the indestructible mode is instant | PARTIAL. The face mode only. No instant indestructible in answer to Calming Verse | LOW | pro-EE | E2. |
| SPI | Spirit of the Labyrinth (1) | "Each player can't draw more than one card each turn", gated on `deck_has_draw_cap` | **MODELLED (E3, 14th agent)**: def-present projection; ArmCrossSide sets the draw cap in EE's state | LOW | pro-EE | E3: whitelist the draw cap as a cross-side static. |
| SPI | Shacklegeist (1) | "'can block only creatures with flying' is not modelled"; "'Tap two untapped Spirits ...: Tap target creature you don't control' is not modelled" | NOT MODELLED. The projection blocks ground creatures, and the tap ability is missing | LOW | anti-EE | A blocker-restriction bit on projections plus the ability (Tap already crosses). |
| STO | Hornet Queen (1) | "Token flying/deathtouch NOT modelled -- provably inert" | ~~NOT MODELLED. The four tokens are vanilla 1/1s~~ **MODELLED (corrected in round 2, R2-35):** `etb_created_token_keywords` [Flying, Deathtouch] gives the tokens both keywords (`SpellEffects.h:16167`), and the projection bakes them. The card's bracket note is stale | none | none | No duel work; fix the stale card note. |
| DRG | Glorybringer (2) | "PARTIAL: exert is not modelled, because NEVER exerting is the optimal line here" | NOT MODELLED. 4 damage to an EE body on every exerted attack | LOW | pro-EE | A searched exert choice at declare-attackers. |
| DRG | Inferno of the Star Mounts (3) | "'any target' collapses to the face" (the 20-damage trigger) | PARTIAL | LOW | none (face is right at 20) | None needed. |
| CG | Massacre Wurm (3) | "ETB -2/-2-until-EOT collapsed to 'destroy each opponent creature with toughness - damage <= 2'" | PARTIAL. Survivors keep their stats this turn. **(deepened in round 2, R2-26):** its death drain (`opp_dies_life_loss 2`) never fires for EE creatures that die on EE's own turn (the projection is `def_absent`) | LOW (ETB) / MED (drain) | pro-EE | A real -2/-2 until end of turn, which the projection bakes; the drain via the cross-side trigger whitelist. |
| AL | Fiery Justice (2) | "Divided damage modelled as 5 to the opponent's face" | PARTIAL | LOW | pro-EE | E7. |
| GNT | Tectonic Giant (2) | "'or becomes the target of a spell AN OPPONENT CONTROLS', is NOT implemented" | NOT MODELLED (EE's Force of Vigor can target it under Enchanted Evening) | LOW | pro-EE | Needs triggers on projections (E3). |
| CG, CL | Soul Warden (3 + 4), Essence Warden (4), Soul's Attendant (4) | "fires for every OTHER creature entering on EITHER side" | PARTIAL. EE's creatures never "enter" in the other state, and in EE's state these are `def_absent` | LOW | pro-EE | E4. |
| GNT | Hamletback Goliath (2) | "Whenever another creature enters" (either side) | PARTIAL, the same as the Wardens | LOW | pro-EE | E4. |
| MER | Cosi's Trickster (1) | "PARTIAL, USER-APPROVED: the passive opponent never shuffles" | NOT MODELLED. EE fetches and tutors | LOW | pro-EE | E3: carry a "shuffled this turn" count. |
| STO | Elderscale Wurm (1) | "The ONGOING damage-floor replacement is NOT modelled -- provably inert" | NOT MODELLED. Combat damage from EE crosses as a raw Life delta | LOW | anti-EE (STO dies too easily) | Model the replacement and route Life through it (E9). **DONE** (WP7, `wip/duel-wp7`: the owner's replay of a Damage event applies the floor; unit + STO A/B, duel-audit-round2.md section 5) |
| CL | lifelink blockers (Ocelot Pride, Serra Ascendant, Archangel of Thune) with Pridemate / Voice / Heliod / Archangel | lifelink "is a life-gain event" (goldfish: attacking only) | PARTIAL. Lifelink while blocking is resolved in EE's state and crosses as a raw Life delta, so CL's lifegain triggers do not fire | LOW | pro-EE | E9: Life messages carry event structure (damage vs gain, source). **DONE** (WP7, `wip/duel-wp7`: a blocker's lifelink gain crosses as a Gain event, replayed through CL's GainLife so Pridemate / Voice / Heliod / Archangel fire; unit + CL A/B, duel-audit-round2.md section 5) |
| DRG | Atsushi, the Blazing Sky (3) | "PARTIAL: the modal dies-trigger is NOT implemented because it is UNREACHABLE in this deck" | NOT MODELLED. It is now reachable (blocks, Calming Verse under Enchanted Evening) | LOW | pro-EE | Implement the dies modes (treasure / impulse), searched. |
| EE | Opalescence (4), Enchanted Evening (4) | "every battlefield permanent of BOTH sides" | PARTIAL. Correct in EE's state (Calming Verse wipes under EE; opposing lands become 0/0 and die, crossing as Destroy). NOT carried into the opponent's state: its enchantments are not creatures there, and under Enchanted Evening its own "destroy all enchantments" spares its own permanents (plan 3.2, "Cross-side statics: NOT YET"). **(deepened in round 2, R2-18):** the larger consequence is the LANDS: the opponent's land drop under the lock taps for mana all turn, fetches crack and MV-0 tokens live in its state | MED | mixed (mostly anti-EE) | E5: the cross-side statics whitelist (plan 6.3) applied in the opponent's state. |
| EE | Force of Vigor (4) | "the pitch ... in the opponent's end-step window ... is NOT MODELLED" | PARTIAL. Pitched or hard-cast ONLY in the Cyclone cycle window. Against AL's Tainted Remedy / Aria, PD's Manabarbs and DRG's Tempest it is sorcery speed on EE's own turn | MED | anti-EE | E2 (an end-step / cast window for EE), plus known limit 4 (mana held up). |
| MIL | Fatal Push (2) | `NeverCast` | NOT MODELLED. Never cast (EE has bodies only under Opalescence; revolt via a fetch) | LOW | pro-EE | Lift `NeverCast` in the duel provider. |
| MIL | Visions of Beyond (4), Surgical Extraction (3) | "If a graveyard has twenty or more"; "target card in a graveyard" | PARTIAL. EE's graveyard is not projected (Surgical can target only cards milled this turn). Its LIBRARY search crosses by name (15th agent: `DuelChannel.cpp:270` Diff ExileName, Apply :456 exiles the name from EE's REAL library and hand) | LOW | pro-EE | A graveyard count (and contents: it is public) in `PublicView`. |
| CL | Auriok Champion (3) | "Protection from black and from red is INERT" | NOT MODELLED. Never baked onto projections. **(deepened in round 2, R2-28):** its "whenever another creature enters, you may gain 1 life" also never sees EE's creatures (the E4 Warden class) | LOW (EE is G/W) | none vs EE (protection); pro-EE (the lifegain) | Bake protection-from-colours onto projections; E4 for the lifegain. |
| BD | Sakashima's Protege (2) | "PARTIAL: Flash is inert -- the engine models no priority window outside a main phase" | NOT MODELLED | LOW | none | E2. |

**Already modelled in the duel, despite the card note.** The note predates the duel or control-mode blocking:
* **Trample and evasion, read by `Blocking.cpp`:**
  * trample on Borderland Behemoth, Craterhoof Behemoth (the grant), Sunrise Sovereign (the grant), Annoyed Altisaur,
    Mossborn Hydra and Worldspine Wurm;
  * Brushfire Elemental's power-<=2 evasion;
  * Hunted Phantasm's "can't be blocked";
  * Merfolk islandwalk: an Island DOES exist in Merfolk's state once Seas / Tide Shaper hits an EE land (corrected in round 2, R2-20).
* **Flying and reach** on every flier and on Annoyed Altisaur: baked onto projections.
* **Hexproof and shroud:** Geist of Saint Traft's hexproof, Lightning Greaves' shroud, and Sterling Grove's shroud, all
  baked as hexproof (`DuelChannel.cpp:100-107`). (Round 2, R2-1 / R2-2: the bake is real, but several legacy target
  helpers never read it, and the Wave combat window misses shroud computed in the attacker's state.)
* **Cross-side life:**
  * Vexing Devil: the defender's choice (`SpellEffects.h` `DuelDefenderLetsDevilThrough`, results 12);
  * Aria of Flame, Invigorate, Skyshroud Cutter, Reverent Silence and Fiery Justice (the opponent's lifegain), with Tainted
    Remedy / Plague Drone turning it into loss in AL's state;
  * Dina and Vito, Rolling Earthquake, Pyrohemia and Boltwave: life deltas cross.
* **Destroy, exile and bounce of opposing permanents:**
  * Calming Verse, Foundation Breaker. ~~Fulminator Mage~~ (corrected in round 2, R2-38: its sacrifice is never offered, `SelfSacOutletUseful` ignores the land-destroy payload). White Orchid Phantom's destroy crosses, but EE's basic-land search is dropped (corrected in round 2, R2-21);
  * the Ulamogs' cast triggers;
  * Searing Blaze, Searing Blood (and its death trigger), Burn's searched burn targets. (Corrected in round 2: Blaze / Blood / Lavamancer can illegally target Grove-shrouded EE bodies, R2-1, and their creature pick is not searched, R2-39);
  * Pyroclasm;
  * Sink into Stupor (permanent mode).

  The target choice for some of these is still a single provider pick: Foundation Breaker's `EtbOptionalDestroyTargetPick`
  (`DecisionProvider.h:5047`) is a goldfish dominance fold. See `duel-provider.md`.

## 2. Notes that are irrelevant to 1v1 (goldfish bookkeeping, mana-ability details)

These need no duel work:
* **Land notes (~31 lands):**
  * fetch mechanics, pain-land self-damage, City of Brass, Dwarven Ruins, Haven of the Spirit Dragon's mana, Tree of
    Tales as an artifact. Self-damage already counts in the duel, because own life is real there;
  * Forbidden Orchard is the one exception: it is in the table.
* **Cascade and free casts:** cascade bottom order and the free-cast "may" (Annoyed Altisaur, Boarding Party, Call Forth
  the Tempest, Maelstrom Wanderer).
* **Library manipulation:** Brainstorm, Brainsurge, Ponder put-back and reorder; Long-Term Plans position; Curator of
  Mysteries' scry watcher.
* **Mana:** Seething Song ritual accounting, Smokebraider spend restriction, Fire Diamond / Mind Stone, Elvish Archdruid /
  Priest of Titania counts. EE has no Elves.
* **Tutors:** Giant Harbinger / Flamekin Harbinger "may" decline; Living Wish reveal / decline; Beseech the Queen;
  Worldly Tutor / Green Sun's Zenith / Sylvan Scrying.
* **Simultaneity and last-known information:** Metallic Mimic's simultaneous-enter ruling; Hamletback Goliath's
  last-known-information branch.
* **Type changes:** Heliod's "loses God" type-change halves; Daxos devotion; Voice of the Blessed thresholds.
* **Other:** Lingering Souls' d0 eval of tokens; Ocelot Pride's control-change resync; Tectonic Giant's "which exiled
  card to keep"; World War Hulk's non-cast put; Rolling Earthquake's horsemanship; Ajani's exile half (EE has no
  planeswalker-relevant targets: **corrected in round 2, R2-36** -- the 0 exiles every opposing creature, i.e. EE's Opalescence army, and the engine never enumerates it); Lord of Atlantis's bonus to OPPOSING Merfolk (EE has none); Fury's planeswalker targets
  and trigger order; Pyrohemia's instant timing (its damage crosses anyway: **corrected in round 2, R2-14** -- the timing itself is lost, i.e. killing attackers mid-combat); Phantasmal Image's target-sacrifice (EE's
  Wave and O-Ring exile it either way: **wrong since E10, corrected in round 2, R2-29** -- the linked exile now returns it).

## 3. Per-deck summary

| deck | gaps that move the matchup | verdict today |
|---|---|---|
| Mill | mill / exile-top not carried; Counterspell, Drown and Push never cast; EE's graveyard unseen | **matchup invalid** (EE 100% is a model artifact) |
| Creature Giving | gifts lost (Phantasm, War-Riders, Orchard), so Defense of the Heart and Suture Priest are starved | **matchup invalid** (results 3) |
| Prevent Damage | Manabarbs and Spellshock never punish EE | strongly pro-EE |
| Burn, Modern RW Burn | Eidolon never punishes EE; face-only burn (MRW); Goblin Guide's land not given | pro-EE, plus small anti-EE |
| 1 Drop Burn | face-only burn; Goblin Guide | mild |
| Unpredictable Cyclone | Emrakul's extra turn not taken; annihilator as destroy; Remand self-only; Toxic Deluge pruned | pro-EE |
| Merfolk | Hexcatcher's counter missing; Seas / Tide Shaper's land change never reaches EE's state (islandwalk itself IS live: corrected in round 2, R2-20) | pro-EE |
| Spirits | Drogskol hexproof missing (Wave / O-Ring targets); Wanderer's counter missing; Skyclave pick | pro-EE |
| Anti-Lifegain | Reverent Silence not valued as a wipe; Swords only as Remedy damage | pro-EE |
| Stompy | Terastodon cannot hit EE (Hornet Queen tokens are NOT vanilla: corrected in round 2, R2-35) | pro-EE |
| Giants | Inferno Titan face-only; Bolt face-only | mild pro-EE |
| Dragons | Scourge / Tempest / Bolt face-only; Glorybringer exert | mild pro-EE |
| Landfall Elementals | Fury deals no damage to EE's bodies | mild pro-EE |
| Critter Lifegain | Unexpectedly Absent never cast (corrected in round 2, R2-37); lifelink-on-block triggers; Ranger-Captain | mild pro-EE |
| Breaching Dragonstorm | demonstrate copy never reaches EE | negligible (EE ~0-2%) |
| Enchanted Evening (side A) | Wave / O-Ring exile never returns; opponent-side statics not carried; Force of Vigor only in the Cyclone window | strongly pro-EE (Wave) |

**Net:** the large majority of gaps over-state EE. The exp6b share (42.6-44.0% over 16 decks, results 10) is therefore an
upper bound until the HIGH rows are fixed. Mill (~6 pp of the equal-weight mean, at 100%) and Creature Giving are the
largest single contributions. This matters for the USER's anchor (> 50%, ~60%): **the remaining gap to it is larger than
the measured one, not smaller.**

## 4. Prioritised fix order (largest effect on the EE-vs-gauntlet share first)

1. **E1 Gift message** (`Gift{card}` created in the receiver's state through the enter cascade).
   * Fixes the Creature Giving matchup outright: Phantasm, War-Riders, Orchard and Defense of the Heart.
   * Later reused by the Skyclave leave token and Terastodon's Elephants.
   * Small and self-contained.
2. **E10 Wave / O-Ring linked exile** (`ExileUntil` + `Return`).
   * EE's main defensive tool is modelled as permanent removal today. Expect EE's share to FALL.
3. **E3 cross-side triggers and statics** (whitelist): Eidolon, Manabarbs, Spellshock, then Spirit of the Labyrinth and
   Cosi's Trickster.
   * Fixes the PD, Burn and Modern RW Burn matchups.
   * Simplest shape: the channel counts the active side's casts by MV and its land taps, and emits Life messages for
     each opposing punisher.
4. **Mill: E8 hidden-zone counts + mill / exile-top messages**, then Mill's provider lifts `NeverCast`
   (`duel-provider.md`).
   * Without the counterspells, Mill's clock alone turns the matchup from invalid to measurable.
   * The same messages serve Goblin Guide, the Ceaseless Hunger's attack, and Creative Technique's opponent copy.
5. **E2 cast-response window for the non-active side.** Then, in this order:
   * Counterspell and Drown;
   * Hexcatcher (tax counter);
   * the tax-counter exception on EE's side (enter untapped / keep {1});
   * Mausoleum Wanderer and Remand;
   * Force of Vigor's end-step pitch and mana held up;
   * Ranger-Captain, Boros Charm, Sink into Stupor's spell mode.

   This is the biggest build. It generalises the Cyclone cycle window (`DuelRunner.cpp:206`) to "a spell was cast".
6. **Extra turns in the driver (Emrakul).** Small. The UC matchup moves a lot.
7. **E7 and the provider target folds:**
   * Inferno Titan, Scourge / Tempest, Fury and Fiery Justice: divided or any-target damage over opposing creatures;
   * the fixed-burn axis for 1DB / MRW / DRG / GNT;
   * Terastodon's either-side mode;
   * Skyclave and Foundation Breaker picks searched;
   * Unexpectedly Absent widened;
   * Swords as removal;
   * Reverent Silence valued.

   These depend on the duel provider (`duel-provider.md` B). The Toxic Deluge un-prune and Terastodon's K order are USER
   decisions.
8. **E5 cross-side statics in the opponent's state** (Enchanted Evening, Opalescence), plan 6.3.
9. **Projection fidelity:**
   * Drogskol's hexproof grant (a card fix in the owner's state);
   * protection from colours;
   * blocker restrictions (Shacklegeist);
   * Hornet Queen token keywords;
   * Seas / Tide Shaper land-type messages;
   * E6 edicts (annihilator).
10. **E4 enter watchers across sides and E9 structured Life messages.** LOW each: Wardens, Hamletback, Suture Priest's
    remainder, Elderscale's floor, CL's lifelink-on-block triggers.

**Dependencies:**
* E1 before Defense of the Heart / Suture Priest can be judged.
* E8 before Mill's counters matter, since there is no Mill matchup without the mill.
* E2 before Hexcatcher, then the tax exception.
* The duel provider (B) before the target-fold rows.
* E10 before any EE-side Wave tuning.

**After each step, re-measure the paired duel. The pro-EE fixes (2, 3, 4, 5, 6) will lower EE's share. That is the
model getting truer, not a regression.**

## 5. Engine-wide gaps the table exposes

* **E1. No gift message.** A permanent created under the OTHER player's control is logged `unsupported`
  (`DuelChannel.cpp:184`) and erased at the next projection.
* **E2. No cast-response window for the non-active side.**
  * There is no counterspell model at all.
  * Only two windows exist: Wave at combat, and Force of Vigor vs a Cyclone cycle.
  * Instant-speed removal, sacrifices, flash creatures and tax counters on the other player's turn are all missing.
* **E3. Cross-side triggers and statics are not carried.** A nonland projection is `def_absent`, so the other side's
  "whenever a player casts / taps / draws / shuffles" abilities never see this side's actions.
* **E4. Projections never "enter".** No enter watcher fires for an opposing permanent (`DuelChannel.cpp:135`).
* **E5. EE-side statics are not carried into the opponent's state.** Enchanted Evening and Opalescence apply only in
  EE's state (plan 6.3, still owed).
* **E6. No edict or sacrifice-by-owner message.** Annihilator becomes an attacker-chosen Destroy.
* **E7. Goldfish target folds are invalid in a duel:** face-collapse of "any target", divided damage to face or to no
  one, single "identity fold" picks over opponent permanents, and the fixed-burn axis off. They were sound only because
  opposing creatures were worth 0. In a duel they are greedy picks inside the search window (CLAUDE.md, no-greedy rule)
  or completeness losses. The provider-side list is in `duel-provider.md`.
* **E8. The opponent's hidden and public zones are empty.**
  * The library is cleared and the graveyard is not projected.
  * Mill, exile-top, reveal-top, graveyard-count and demonstrate-copy effects act on nothing.
  * A library tuck is approximated as exile.
* **E9. A Life message is a raw delta.** No damage or lifegain event happens in the owner's state, so its replacements
  (Elderscale's floor) and lifegain watchers (Pridemate, Archangel) do not run on cross-side life changes.
* **E10. Linked exile ("until it leaves") is not linked across sides.** Parallax Wave and O-Ring exile permanently.
* **E11. The driver ignores extra turns.**
* **E12. Projection fidelity:**
  * protection from colours, blocker restrictions and granted abilities are not baked;
  * regeneration and umbra armor exist only in the owner's state. Blocks are scored in the attacker's state, but a
    Destroy is applied in the owner's state, which respects umbra armor (plan 3.4).

  The control-mode finding that umbra armor, regenerate and fear were treated as having no effect is FIXED for a side's
  own creatures (`Blocking.cpp:211`, `:383`, `:477`). No card in these 17 lists carries umbra armor, regenerate or fear,
  so this costs nothing here today.

**Counts (table rows):** HIGH 12, MED 18, LOW 26 (56 rows; some rows group several cards). Irrelevant: ~30 note groups (section 2), covering ~70 cards including
lands.
