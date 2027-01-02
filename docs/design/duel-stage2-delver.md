# Delver Counterspell: duel stage 1 -> 2 (cards, pairings, provider, code, review prep)

Stage-2 idea agent `delver` (brief `logs/duel/ideas/STAGE2-BRIEF.md`, which points to `IDEAS-BRIEF.md` and the
next-set proposal `docs/design/duel-next-set-proposal.md` on `wip/idea-nextset` 04a4204993). Branch
`wip/idea-s2-delver`, cut from `wip/ctl-int13ke` (9e201dfc89). **Inference only:** no build and no game. The only run
was a `g++ -fsyntax-only` of the three touched files through `scripts/box_lane.sh` (1 slot). Code refs are to
int13ke.

Earlier work this builds on, already inside int13ke: `wip/ctl-delver` (f28979901 cards + routing, ledger
`docs/design/analysis-Delver Counterspell.md` with drafts DC-0..DC-9). The whole W3 response stack (the exchange, the
split wire, the modal cards, hold-vs-deploy) landed after that ledger was written, so several of its "engine needs"
are now built. Section 6 says exactly which.

"The set" below means the combined 10: EE, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn (MBurn),
plus the proposed Delver Counterspell, 8 Rack, Dragonstorm, Mill and White Knights.

## 0. Summary

* **The counter-war engine is mostly built on int13ke.** The exchange is live and uncapped for engine sides (R3, R5),
  and so are the split wire (R4), the modal cards (R6), the FoF opponent split (R8, with one named deferral), the
  viewer prompts (R9) and the resolution choices inside the exchange (R9b). Hold-vs-deploy H0-H5 is built; its
  playout parts are default-OFF levers waiting for an A/B. Full map in section 6.
* **The biggest Delver gap was Torrential Gearhulk.** The duel never offered it at instant speed:
  `PutUnsupported` refused the recorded graveyard recast, so the card could only be cast in our own main phase, where
  a counter recast has no target. That is the deck's signature play. **Coded here (C1):** the flash at the
  opponent's after-cast, after-attackers and end-step windows, with every recast choice as its own searched option.
  It is behind `MTG_DUEL_GEARHULK_FLASH` (default OFF), with a unit test.
* **Three more built-but-closed gaps hit this deck.** (1) Sublime Epiphany's "counter target activated or triggered
  ability" never opened: `opresp::TriggerWindowKinds` returned 0 for every list. **Coded (C3, default ON):** the
  trigger points open only for a responder holding a castable Sublime; none of the current five decks holds one.
  (2) Cryptic Command and Sublime Epiphany were missing from exchange levels 3 and deeper. **Coded (C2, default
  ON):** `ExchangeModalCounters`. (3) The tax-answer prune (USER-owned U2 / R-2) still limits Spell Pierce as the
  active side's answer.
* **R7-lite coded too (C4, default OFF):** the Gearhulk's recast as its own follow-up object, so the other side can
  answer it separately.
* **Provider:** a stub today. Section 4 gives the design: six USER-owned drafts (DC-0..DC-6, defaults in force) plus
  one ORDER coded here (DC-3, Mystic Sanctuary's top-set order with an unflipped Delver; `MTG_DELVER_SANCTUARY_ORDER`,
  default OFF).
* **All three top items are now coded** (C2, C3, C4; section 5). Next (section 7): build and run the unit tests on the
  combined branch, then the Delver sanity games with the C1 + C4 levers on.

## 1. Card table (cards.json at int13ke; oracle and params read from the file, not memory)

Status: **modelled** / **partial** / **missing** / **wrong**. "Opponent must model" is what the OTHER deck's forecast,
provider or search needs to know about this card.

| Card (copies) | Duel behaviour goldfish never exercised | Opponent must model | Status | Code |
|---|---|---|---|---|
| Delver of Secrets (4) | Upkeep reveal: an instant/sorcery top is revealed and becomes PUBLIC (the opponent's NC model learns our next draw). A 1/1 that flips into a 3/2 flier, a removal target (Bolt, Push, Dismember, Darkblast, StP). Blocks elves and Swiftspear when unflipped. | The revealed card (`m_public_known` + known top); flip odds in forecasts (our library is sampled); a flier in its block search. | **partial**: the reveal is an engine FOLD (DC-7): a non-instant top is never revealed, an instant top always is. That is lossy in the duel, because the reveal leaks information. Default kept pending the USER. | `SpellEffects.h` PerformUpkeepRevealTransform; `test_delver_of_secrets.cpp` |
| Insectile Aberration (back) | 3/2 flier; races Merfolk / Stompy in the air. | Flier evasion; MV reads 0 on the battlefield (should be 1, CR 712.8e). Only an MV-exact reader cares, and none is in the set of 10: Fatal Push's "MV 2 or less" holds for both values. | **partial** (MV gap, inert in the set) | ledger DC-9(b) |
| Baral, Chief of Compliance (2) | Discounts instants and sorceries, including on the opponent's turn (held counters priced with it). Counter-loot when our counter lands, as a follow-up choice (decline first, then draw plus a searched discard). 1/3 blocker. | The discount when it predicts our counter mana: only our public board, fine. A Baral trigger is a `Triggered` object it could answer with Sublime (no deck in the set does). | **modelled** (duel); goldfish loot deferred (DC-8). The hold model and the window leaf do not project the loot (a "may"). | `DuelExchange.cpp:797` CounterLootFollowUps; `OpponentResponses.cpp:5332`; `test_baral.cpp` |
| Spell Pierce (2) | Tax counter on a NONCREATURE spell: excellent against EE, Cyclone (the Cyclone itself), 8 Rack discard, Dragonstorm rituals and Mill spells; dead against creature spells (Stompy, Merfolk, White Knights creatures). | The opponent's tax payment is a searched choice node (`duel_tax_pay`, exchange 3.5). | **partial**: as the ACTIVE side's answer it is offered only when the responder cannot pay (USER-owned prune, `OpponentResponses.cpp:5481` / `:2559`). Lossy in a counter war (U2). As the responder, modelled. | `CtrKind::Tax` |
| Counterspell (4) | Hard counter at the opponent's after-cast window and as our own turn's answer; every exchange level. | Our open UU: the opponent's own-turn search is response-blind (G9 / S7), so it casts into it. | **modelled** | `CounterOptions`, `ExchangeMenu` |
| Memory Lapse (4) | Counter to the library top, public and known to both sides. It buys a turn (they redraw it). | The known top in its NC model; its redraw. | **modelled** (C2). The hold walk reads the H5 counter counterfactual (the forecast replayed with the card on top). | `CtrKind::LibraryTop`; `DuelHold.cpp` |
| Dismiss (4) | Hard counter + draw on resolution (no draw if the opponent's answer counters Dismiss). | Nothing special. | **modelled** (`resolve_own`, R0) | `CounterOptions` |
| Cryptic Command (4) | Modal: counter + draw / bounce / tap-all. Tap-all at the opponent's beginning of combat is a fog; bounce an attacker or a lord. Opponent's turn: AfterCast, DrawStep, BeginCombat, AfterAttackers, AfterBlockers, EndStep. | Its combat-trick use (`TricksOf` counts it). | **partial**: modelled at levels 1-2 (responder menu and active answer); **missing at exchange level >= 3** (`ExchangeMenu` skips modal counters). The "counter our own spell" mode is omitted (ledger Q2). | `ModalOptions` `:3840`, `ModalAnswerOptions` `:4041`, `ExchangeMenu` `:5436` |
| Sublime Epiphany (2) | Modal 1-5: counter spell, **counter ability**, bounce nonland, token-copy our creature (a Gearhulk copy re-triggers its recast), target player draws. | Its counter-ability mode against Craterhoof's ETB, Hedron Crab landfall, cycling, Vial. | **partial**: counter-spell, bounce and draw are modelled. **Counter-ability is missing everywhere**: `TriggerWindowKinds` returns 0, and there are no G1 points for activations. The token copy's enter trigger takes the default. | `ModalOptions` `s1_trigger`; `TriggerResponses.inc:18` |
| Torrential Gearhulk (4) | **Flash** 5/6 at the opponent's end step / after attackers / in response to its spell, recasting a graveyard instant for free: Counterspell at the spell on the stack, or Cryptic tap + draw at the end step. The recast is exiled. | A flash blocker; a 5/6 that appears at its end step; a counter it did not see in our hand. | **Was missing** (`PutUnsupported`). **Coded here (C1), default OFF.** A collapsed composite with stated partials (section 5). Own-turn cast: modelled (P5, the #GH pin). | `OpponentResponses.cpp` GearhulkFlashOptions (new) |
| Fact or Fiction (4) | End-step draw-go. The OPPONENT separates the piles. | Its separator decision (it is the opponent's own choice). | **partial**: the end-step cast is built (W3-EOT P8). When WE cast it at the opponent's end step, the opponent's split is still P8's static prediction, not its searched decision (NAMED DEFERRAL FOF-RESPONDER-CAST, `DuelModal.inc`). When the active side casts FoF, the real separator is searched (W3-MODAL R8). | `OwnInstantWindow.inc:181/:250` |
| Mystic Sanctuary (4) | Enters untapped with 3+ other Islands; puts an instant on top (known to both players). A known Delver flip. A nonbasic: Price of Progress counts it. | The known top in its NC model; Price of Progress. | **modelled** (searched top-set pin). DC-3 order coded here (default OFF). | `RecurToTopPinsFor`; DelverCounterspellDuel |
| Sapphire Medallion (2) | Discounts our blue spells on the opponent's turn too. A Force of Vigor / Dismember-free artifact target. | The discount (public). | **modelled** (WP-C1 `EffectiveSpellCostFor`) | `ManaPayment.cpp` |
| Island (20) | Basic: no Price of Progress damage. Islandwalk target: Merfolk's lords make their creatures unblockable for us. | Islandwalk in its attack and block reads. | **modelled** (landwalk in `Blocking.cpp`) | |

## 2. Pairing table (the 9 opponents in the combined 10)

"Engine" = whether the interaction is handled on int13ke. **Bold** = a gap that can decide a game.

| Opponent | Interactions that matter | Engine |
|---|---|---|
| **Enchanted Evening** | Counter Opalescence / Enchanted Evening / Parallax Wave / Presence (all noncreature: Spell Pierce live). EE's pitched Force of Vigor at instant speed against Medallion and Gearhulk (an artifact creature). Wave exiles Delver / Gearhulk. EE + Opalescence makes our Islands 0/0. Cryptic / Sublime bounce of the Wave (its exiled creatures return). EE's USER-ruled "overload the counters, Presence early" plan. | Counters: yes. FoV pitch as a response to our stuff on its turn and to our spells on our turn: yes (FovCounterStep, cap 2, NAMED DEFERRAL R5-FOV: our counter to its Force cannot itself be answered). Wave bounce: check in games (checklist). Gearhulk at its end step: **C1** (default OFF). |
| **Stompy Surprise** | Natural Order (sorcery, Pierce-able), Craterhoof (creature: hard counters; its ETB trigger: Sublime counter-ability), Terastodon on our Islands, Worldly Tutor at our end step, elves as Delver/Baral blocks, Cryptic tap-all at beginning of combat as a fog. | Spell counters, tap-all at BeginCombat: yes. **Sublime on Craterhoof's ETB: missing** (`TriggerWindowKinds` 0). |
| **Merfolk** | Aether Vial T1-2 (Pierce / Counterspell); Vial puts are uncounterable abilities (only Sublime's ability mode answers them, and no G1 point exists). Lords give islandwalk: our blocks are illegal. Hexcatcher tax on our counters (their answer). Sink into Stupor bounces our Gearhulk / Aberration. Kumena / Mistbinder. | Islandwalk, Hexcatcher as X's answer (under the tax prune), Vial puts: yes. Vial activation countering: missing (G1, out of scope). **Hexcatcher on the Gearhulk recast: not offered (C1's collapse; in our favour).** |
| **Unpredictable Cyclone** | Counter the Cyclone (5 MV enchantment) above all; Emrakul through it can't be countered; Remand fights back (counter wars); Street Wraith / Curator cycling (an ability: Sublime); Brainstorm / Ponder; Toxic Deluge kills Delver / Baral (and Gearhulk for 6 life). | Remand wars, uncounterable Emrakul: yes (exchange uncapped). Cycling answered by Sublime: **missing**. The held-counter leaf rule (`MTG_DUEL_LEAF_HELD_COUNTER`) and the Remand-top prune are both default OFF. |
| **Midrange Burn** | Burn at Delver / Baral / Aberration; lethal Fireblast (pitch alt cost, still a counterable spell); Chandra (walker: counter it, or attack it with the Aberration); Price of Progress counts our Mystic Sanctuaries; Lavamancer activations (ability). | Burn counters, walker attacks: yes. Basics over Sanctuary vs PoP: `MTG_DUEL_BASICS_VS_PUNISHER` applies to every provider; check that Sanctuary (a land DROP, not a fetch target) is covered (checklist). |
| **8 Rack** | Its discard (Thoughtseize, Inquisition, Duress, Raven's Crime, Wrench Mind) over our HIDDEN hand: our counters are the prime targets, and Spell Pierce / Counterspell can stop the discard spell. The Rack / Shrieking Affliction punish a small hand: draw-go keeps it full. Ensnaring Bridge: our power above our hand size can't attack, which stops the Aberration / Gearhulk when the hand is small. Surgical Extraction and Leyline of the Void strip our graveyard: no Gearhulk / Sanctuary targets, and countered cards are exiled. Liliana's edict kills a lone Delver. Pack Rat (ability copies). Mutavault. | Hidden-hand discard: built (H1-H6, default ON, no game read yet). Bridge: executor and rollout yes, duel estimates partial (8 Rack R1). **Leyline of the Void vs our graveyard in OUR state**: an 8 Rack owner item. C1's recast reads our graveyard as it stands. |
| **Dragonstorm** | Counter the Dragonstorm (the copies are not cast and cannot be countered; the engine models it as tutor-to-battlefield by the storm count). Rituals and Lotus Bloom are Pierce-able. **Our counters cast on its turn add to its storm count (CR 702.40a counts every spell cast this turn, by any player).** Scourge of Valkas pings Delver / Baral. | Countering the Dragonstorm: yes. **Storm count including the responder's spells: to check (Dragonstorm owner item S1);** if missing, every counter we cast before the Dragonstorm under-counts its storm, which is in our favour. |
| **Mill** | A counter mirror: their Counterspell and Drown in the Loch (whose count is OUR graveyard, which our counters grow). Their Surgical Extraction on our graveyard (Gearhulk / Sanctuary targets). Archive Trap (we never search: it stays at full cost). Fatal Push kills Delver / Baral. Hedron / Ruin Crab landfall (triggers: Sublime). Tasha's Hideous Laughter; decking. Our Dismiss / FoF / Cryptic draws speed our own decking (FoF reveals, it does not draw). | Counter wars both ways: yes (exchange). Cryptic deeper in the war: **missing (level >= 3)**. Decking in forecasts: built (Mill M2 to check). Crab triggers vs Sublime: missing (TriggerWindowKinds). |
| **White Knights** | Creature aggro: Spell Pierce is dead against its creatures. Aether Vial (1 copy) puts are uncounterable. Knight Exemplar (indestructible lord): bounce is the answer. Adeline / Hero tokens enter attacking. Dauntless Bodyguard. Basri (walker). Swords to Plowshares / Unexpectedly Absent on Delver / Gearhulk. Cryptic tap-all as a fog; Baral (1/3) blocks 2-power knights. | Creature counters, bounce, fogs: yes. Tokens created attacking, Bodyguard in the window menu: White Knights owner items (W1, W3). |

## 3. Cross-side correctness checks (what the OTHER providers must see about Delver)

1. The Delver reveal is public (`m_public_known`), so the opponent's NC model pins the revealed top (proposal D4).
   Check it crosses in the split (`StatePatchOf` carries `m_public_known`) and in the forecast's sampling.
2. The opponent's own-turn search is response-blind (stack-priority G9 / S7, USER Q1 open). So every deck casts into
   Delver's open mana as though it were tapped out. This is the faithful model of today's engine, and it
   systematically favours Delver. The USER's 12-30 counterspell review criteria (bait in the same turn as the key
   spell, exploit a tapped-out counter deck) cannot be met until S7 exists. Reviewers should note it, not file it as
   a Delver defect.
3. `PlayoutCounters` (the held-counter playout rule) reads the OPPONENT's declared threat tiers
   (`m_opp.threat_owner`). Delver has no threat-tier row yet, so every opponent's leaf rule falls back to
   "printed MV >= 4" when it judges Delver's spells: Gearhulk and Sublime count as threats, Delver and Baral do not.
   That needs Delver's row in the threat tiers (G0d).

## 4. The duel provider (`src/ai/duel/DelverCounterspellDuel.{h,cpp}`)

Rules: restrict or ORDER only; a lossy prune is default OFF behind a flag until there are data and the USER agrees;
"do nothing more" is never pruned; no greedy pick. Models: EnchantedEveningDuel (menu overrides, bucket keep),
CycloneDuel (Remand rank, put-back buckets), MerfolkDuel (deploy-first order), MidrangeBurnDuel (burn target axis).

| Hook | What | Kind | Status |
|---|---|---|---|
| `LandEntryPinCandidates` | **DC-3**: with an unflipped Delver of ours, Mystic Sanctuary's top-set candidates are ordered by the DC-2 counter order (Counterspell, Cryptic, Memory Lapse, Dismiss, Spell Pierce, FoF, Sublime, rest), decline last | ORDER | **coded**, `MTG_DELVER_SANCTUARY_ORDER` default OFF (USER-owned draft) |
| cast order (`CastTier` family) | **DC-0**: the full 13-position list in the ledger | ORDER, USER-owned | draft only; default = generic tiers |
| main 1 / main 2 | **DC-1** (X-1 "main 1 only when it impacts combat"): Cryptic tap/bounce in main 1 only before a lethal or big attack; everything else main 2 | ORDER / deck bit | draft only |
| `CleanupDiscardShedOrder` + the Baral loot discard order + the keep/bottom | **DC-2 / DC-4 / DC-6**: the bucket table (K1-K11, opponent scaling), "draw first" on the loot except at <= 2 library cards | ORDER (buckets), USER doctrine | draft only; the generic max-MV shed is the WRONG way round for this deck (it sheds Gearhulk / Sublime first) |
| `DuelResponseMenu` override | **DC-5**: per-opponent counter ORDER (Cyclone first vs Cyclone, Vial / lords vs Merfolk, Natural Order / Hoof vs Stompy, Chandra / lethal Fireblast vs MBurn, Opalescence / Evening / Wave vs EE; the new five in section 8) | ORDER | design; matters only for ties and the depth waves (every option stays searched) |
| `EarlyLandThresholds` | Mana-counted thresholds (USER 01-02): always up to 2, ideal up to 4 with a punisher (none in the set punishes Islands: PoP counts only nonbasics), hold freely at 6 (Gearhulk + held counter) | RESTRICT (prune, default OFF via `MTG_DUEL_EARLY_LAND`) | wait for s12fix-manaland's mana-counted API, then one override |
| `PaymentHoldUp` | Pay a main-phase Delver / Baral / Medallion with the land that keeps UU (Counterspell) or U (Pierce) open | ORDER of payments | DuelBase's generic version (`MTG_DUEL_HOLD_PAY`, default OFF) already does "cheapest held instant first"; a Delver override would rank Counterspell's UU above the cheaper Pierce. Proposal only. |
| threat-tier row (`threat_owner`) | Delver's permanents ranked for the other 9 decks' removal and counters: Aberration > Gearhulk > Baral > Delver > Medallion | data | G0d, owed (section 3 item 3) |

Heuristic proposals up front (the stage-3 step the USER asked for, each with its reason):
* **H-D1 (perf):** the end-step Gearhulk recast width. With Cryptic + Sublime in the graveyard against a wide board
  (White Knights, Stompy), C1 offers about 2N+2 Cryptic plans plus Sublime's subsets at every end step. A
  provider ORDER (draw-containing plans first) feeds the depth-wave price. No prune proposed.
* **H-D2 (quality):** against Merfolk and White Knights, order Spell Pierce last among our responses (most of their
  spells are creatures). Against EE, Cyclone and Dragonstorm, order it first. ORDER only.
* **H-D3 (perf, lossy, needs data + the USER):** "never counter a 1-MV permanent spell with Dismiss or Cryptic while
  holding one counter" (the Cyclone Remand-on-Sprawl lesson, USER prune item 4: *"Even better if it costs a lot
  because they can replay cheap spells."*). Default OFF, A/B first.

## 5. What is coded (branch `wip/idea-s2-delver`)

| Item | Files | Flag (default) | Unit test | Kind |
|---|---|---|---|---|
| **C1** Torrential Gearhulk flash on the opponent's turn with a searched recast | `src/ai/duel/OpponentResponses.cpp`: `PutUnsupported` split into `PutUnsupportedOtherThanRecast` + the recast clause (byte-identical for every existing caller); new `GearhulkFlashOn / IsGearhulkCard / GearhulkWindows / GearhulkRecasts / GearhulkFlashOptions`; wired into `MenuCore` and `opresp::Windows` | `MTG_DUEL_GEARHULK_FLASH` (OFF) | `test/unit/test_delver_stage2.cpp` (3 cases: off = no option; end step = decline + non-counter Cryptic plans, recast exiled, pending record dropped, active-side tap; after-cast = counter recasts only, each `Counter::Graveyard`) | completeness (a legal line that was unfindable); per the repo rules it ships with no lever once validated |
| **DC-3** Sanctuary top-set order with an unflipped Delver | `src/ai/duel/DelverCounterspellDuel.{h,cpp}` | `MTG_DELVER_SANCTUARY_ORDER` (OFF) | same file (2 cases: helpers; the reorder is a permutation, decline last, Counterspell first) | ORDER (USER-owned draft DC-3) |
| **C2** modal counters at exchange levels >= 3 (commit e394c09b77) | `OpponentResponses.cpp` `ExchModalCountersOn` / `ExchangeModalCounters`, wired into `ExchangeMenu`; `DuelRunner.cpp` deeper items: a spell option without `spell_def` (an answer's `cast_def`, a Chain Lightning copy) is tagged Spell, and an S1 point's object 0 is tagged Triggered | `MTG_EXCH_MODAL_COUNTERS` (**ON**) | 3 cases: the responder's Cryptic at X's counter (level 3, every counter plan, the card through `casting`, unpayable = none); X's Cryptic at Y's counters; Sublime's counter-ability mode at an Activated object (a hand Counterspell never targets it), and at an S1 root only when the site is counterable and the trigger is X's | completeness: adds legal options only |
| **C3** S1 trigger points for a castable Sublime Epiphany (commit 5e83d06d4c) | `TriggerResponses.inc` `TriggerWindowKinds`; `DuelRunner.cpp` `GenericWindowY` S1 gate reads `DuelExchangeKinds() \| trig_mask` | `MTG_DUEL_TRIG_COUNTER_ABILITY` (**ON**) | 1 case: Counterspell / Cryptic = no kinds; Sublime with 5 lands = none; 6 untapped = both kinds; one tapped = none | completeness; cost below |
| **C4** R7-lite: the Gearhulk's recast as its own object (commit 1bd3a41822) | `OpponentResponses.cpp` `GearhulkObjectsOn` / `GearhulkEnters` / `GearhulkRecastObjects`, a branch in `GearhulkFlashOptions` | `MTG_DUEL_GEARHULK_OBJECTS` (OFF; needs `MTG_DUEL_GEARHULK_FLASH`) | 1 case: one Gearhulk option without a counter; its follow-ups (after a cast: the counter recasts, each a Spell with `counter_target` 0, `Leave::ExileIfGraveyard`, its pay moves the card graveyard -> `casting`); at the end step the 3 non-counter Cryptic plans | completeness (the other side could not answer the recast) |

CMake: `test/unit/test_delver_stage2.cpp` added after `test_spell_pierce.cpp`. Syntax check: see section 9.

**C2 semantics.** For each opposing object on the exchange's stack, every modal card in the holder's hand with the
matching counter mode (CounterSpell for a spell object, CounterAbility for an Activated / Triggered one), payable at
the node's state, offers every `EnumerateModalPlans` plan holding that mode, with `counter_target` = the object. The
active side resolves the other modes in its own state (`ModalAnswerOptions`' shape; no draw at the responder, the
same stated partial as level 2). The responder splits them across the two states exactly as `ModalOptions` does. The
card moves through `Player::casting` (`card_number`). Stated gaps, never an illegal option: a plan that counters two
objects at once (Sublime's spell and ability modes: one Option has one `counter_target`), Dawn Charm's "spell that
targets you", and {X} modal cards. Moves play only for decks holding a modal counter, and only in a counter war that
reaches level 3.

**C3 semantics and cost.** `TriggerWindowKinds(own)` is read on the responder's state before the active side's turn.
It names CastTrigger | InlineTrigger when the hand holds a modal card with a CounterAbility mode (Sublime Epiphany is
the only one in cards.json) whose cost is payable then. The in-process S1 gate now reads `trig_mask` too (the W3-TRIG
design's rule; before, only the split's GAP notes read it). The root menu at the point is `ExchangeMenu`, where only
C2's Sublime plans can act on a Triggered object, and only where `PrioritySite::counterable` is set (a site that skips
a countered trigger). **Cost for the current five decks:** zero windows. None of Enchanted Evening, Stompy Surprise,
Merfolk, Unpredictable Cyclone or Midrange Burn holds Sublime Epiphany (grep of the decklists: only Delver
Counterspell, Counterspells and Hinata do), so their mask stays 0 and the gate is unchanged for them. For the three
Sublime decks a window opens at each of the active side's counterable trigger points on a turn that starts with Sublime
castable (six untapped lands). **Risk:** this is the first time the S1 exchange path runs in a game (it was built in
W3-R3 and stayed unreachable), so the Delver sanity games are its first exercise. In the split (viewer) route an S1
point with a set mask stays the named GAP `trigger_window` (the wire does not carry the site yet).

**C4 semantics.** Section 5's C1 shape with the collapse lifted: one Gearhulk option (no counter), and its resolution
pushes the recast as an exchange follow-up, a choice node of ours over {decline, each C1 recast choice}. A chosen
recast is a Spell object (so the other side receives priority and may counter it with anything that counters a spell).
Its `pay` moves the card from our graveyard into `casting` (the driver's `CastToStack` reads the hand only), and it
leaves with `Leave::ExileIfGraveyard`. The hold walk (`DuelHold.cpp` H3b) already applies follow-ups, so the reaction
fan sees the same shape. Simplification: the enters trigger is not an object of its own (Sublime cannot counter the
trigger), and a counter recast targets the window's object only.

**C1 semantics, precisely.**
* **Windows.** AfterCast (the active side's spell on the stack) offers the COUNTER recasts only: a graveyard
  Counterspell / Dismiss (Hard) or Memory Lapse (LibraryTop) that is legal against that spell, and every Cryptic /
  Sublime plan with a counter mode. AfterAttackers (when X attacked) and EndStep offer decline (a flash 5/6) plus every
  modal plan without a counter mode. This follows the flash family's own window rule (no plain flash creature at
  AfterCast).
* **Collapsed composite.** One option per (Gearhulk, recast choice). The choice is made at the cast, as the engine's
  own-turn #GH pin does. The option carries the counter (`Option::counter`, the window's object), so the driver's
  counter, Baral's loot and the hold walk all treat it as a counter.
* **Resolution in our state.** The Gearhulk enters via `PutFromHand`. Its `g_pending_etb_free_casts` record is
  dropped, because this option performs the recast itself and no drain reaches the record in a window. The most
  recent copy of the recast name still in the graveyard is cast: cast triggers fire, our draws resolve, and the card
  is EXILED. If the card has left the graveyard, nothing happens (CR 608.2b).
* **Active state.** The Gearhulk is projected (`PutResolve`), then the recast's tap or opposing bounce runs through
  `ResolveModalSpell(..., 1, ..., x_modes)`, then any opponent draw.
* **Stated partials (not offered):**
  * a recast that bounces our own permanent, or token-copies a creature (the copy's enter trigger needs R7's
    follow-up);
  * Fact or Fiction (the recast entry carries no pile pin);
  * a TAX recast (Spell Pierce);
  * steal and counter-ability plans;
  * exchange levels >= 3 (the Gearhulk is a window option; C2 covers the hand modal counters there).
* **Model approximation (in our favour):** the active side can answer only the Gearhulk spell. A noncreature-only
  answer (Spell Pierce, Hexcatcher) cannot hit the recast. C4 (R7-lite, `MTG_DUEL_GEARHULK_OBJECTS`) removes this.
* **Expected play moves** once on: duel only, and only for decks with Torrential Gearhulk (Delver Counterspell,
  Counterspells). Goldfish and every other duel deck are byte-identical. `GearhulkWindows` is 0 without a Gearhulk
  in hand, and `PutUnsupported`'s value is unchanged for every other caller.
* **Validation on the combined branch:** (1) the unit test; (2) the duel default identity on the current-5 duels
  (no Gearhulk: byte-identical); (3) with the flag on, Delver vs EE and vs Cyclone from
  `build/scratch/delver/sanity1` (prepared at int10: re-generate it at the combined tip). Read every
  `Torrential Gearhulk (flash` choice in the `[duel-resp]` lines, and check that a countered Gearhulk leaves its recast
  card in our graveyard.

## 6. Counter wars: which parts of R0-R10 and H0-H6 exist in code on `wip/ctl-int13ke` (9e201dfc89)

Sources: `docs/design/duel-control-response-architecture.md` (R0-R10), `duel-hold-vs-deploy.md` (H0-H6),
`duel-counter-hold-value.md` section 8. Code-read, not game-tested.

| Package | State on int13ke | Evidence |
|---|---|---|
| **R0** resolve_own (C3 / D1) | **BUILT.** `pay` holds costs only; resolution effects are in `resolve_own`, skipped on a counter. | `DuelResponse.h` resolve_own; `OwnInstantWindow.inc` "R0's resolve_own semantics"; flash family |
| **R1** caster-aware cost (C1) | **BUILT** for every builder (`EffectiveSpellCostFor(def, own, 0)`). No `CastSource` struct in opresp: hand and graveyard builders price separately (the graveyard flashback family in `XSpellWindow.inc`). | `ManaPayment.cpp`; `DuelBase::PaymentHoldUp` |
| **R2** tier-1/2 counters | **BUILT**: Dismiss draw, Spell Snare MV, Tax (Miscalculation / Spell Pierce), LibraryTop (Memory Lapse), Force of Will pitch, Perplex (DiscardHand). | `CtrKind` `OpponentResponses.cpp:1730` |
| **R3** the exchange | **BUILT**: `Player::casting`, `ExStack`, `SearchExchange`, tax as a choice node, transposition memo, per-decider pricing (D4), census, the redundant-second-counter fold (`MTG_EXCH_REDUNDANT_COUNTER_FOLD`, ON). | `src/duel/DuelExchange.{h,cpp}` (1,665 lines) |
| **R3b** special sites | **PARTIAL.** `FovCounterStep` is an exchange but stays **cap 2** (NAMED DEFERRAL R5-FOV: our answer to EE's Force is never itself answered). The active side's after-blockers put is also cap 2. **S1 trigger points were closed for every list** (`TriggerWindowKinds` returned 0); **C3 on this branch** opens them for a castable Sublime. | `DuelRunner.cpp:1549`, `:3020`; `TriggerResponses.inc:18` |
| **R4** split wire | **BUILT**: `window_x_op` (draw / lib_top / lib_bottom), `WindowXLibSync`. | `src/duel/DuelXOp.{h,cpp}`; `DuelRunner.cpp` WindowXLibSync |
| **R5** uncap + depth waves | **BUILT** for engine and human sides (`Limits::Uncapped`, `MTG_DUEL_EXCH_LEAF_FLOOR_MS` default 1 ms, a price, inert at b0). `SearchResponse` is deleted. **Gaps:** deeper menus (`ExchangeMenu`) offer hand counters (not the modal ones) plus battlefield taxes, and the responder's own-action families only at re-priority. The tax-answer prune (U2) is unchanged, still the USER's. | `DuelRunner.cpp:1215`, `:3344`; `OpponentResponses.cpp:5408-5481` |
| **R6** modal shape | **BUILT**: `modal_modes`, `EnumerateModalPlans`, `ResolveModalSpell` (executor and rollout lockstep); duel `ModalOptions` at every window of 8.4, `ModalAnswerOptions`; the 8.3 sound folds. | `core/ModalSpell.h`, `ModalPlan.h`; `OpponentResponses.cpp:3840`, `:4041` |
| **R7** graveyard sources + composites | **PARTIAL.** Flashback grants and the end-step flashback family exist (W3-X). `on_resolve_push` exists in the exchange, but **no builder emits it**. Baral's loot is a separate follow-up (`CounterLootFollowUps`). **Gearhulk in the duel: missing before C1**; C1 is a collapsed stand-in, not R7's object sequence. Snapcaster's duel composite: not built. | `DuelExchange.h` on_resolve_push; `DuelRunner.cpp:6223` skips options with it |
| **R8** FoF, steal, counter-ability | **PARTIAL.** The FoF separator is searched by the real opponent when the ACTIVE side casts FoF (W3-MODAL). A responder-cast FoF keeps P8's prediction (NAMED DEFERRAL FOF-RESPONDER-CAST), and the true split is a GAP (`opp_choice_split`). Steal: BUILT (`MsgKind::Steal`). Sublime counter-ability: **closed** (no S1 point opens, no G1 activations). | `DuelModal.inc`; `DuelChannel.cpp` Steal |
| **R9** human / viewer | **BUILT**: `duel_priority`, `duel_tax_pay`, `fof_separate` / `opp_choice_pick`, `duel_owner_choice` inside the exchange. `gy_target` (Snapcaster) not built (no duel route). | `DuelExchange.cpp` AskHumanAt |
| **R9b** OwnerChoose into the exchange | **BUILT** (choice nodes of Y, replayed in order; cap-2 legacy path kept for untracked states). | `test/unit/test_w3_r9.cpp:394-478` |
| **R10** lossy narrowings | **PARTIAL**: only `MTG_MODAL_OPP_DRAW_DECKING_ONLY` exists (OFF). The other 8.3 items (Sublime always-draw, no own-basic bounce, copy-only-ETB) are not built (not needed: default is the complete menu). | `EngineFlags.h:3749` |
| **H0** census + failing scenario | **BUILT**: `MTG_DUEL_HOLD_CENSUS` (diagnostic). | `DuelHold.h` CensusOn |
| **H1** forecast events | **BUILT** (`ForecastEvent`). | `DuelChannel.cpp`, `DuelRunner.cpp` PlayForecast |
| **H2** event walk + struck set | **BUILT** (`TurnReactions::struck`; the design's `duel_fc_struck` name is not used). | `DuelHold.{h,cpp}` Walk |
| **H3** reaction menu + fan | **BUILT**: the `BoundaryFan` `react_` axis, pin `scripted_opp_reaction`, the same `DuelResponseMenu` on a mirror (no separate `ReactionMenu`), the sound folds, the after-attackers point (H3b), per-crossing price `MTG_DUEL_HOLD_REACT_UNITS`. | `TurnSolver.cpp` react_; `DuelHold.cpp` |
| **H4** playout rule + payment + window coherence | **BUILT, all DEFAULT OFF** (A/B + the USER): `MTG_DUEL_HOLD_PLAYOUT`, `MTG_DUEL_HOLD_PLAYOUT_THREAT`, `MTG_DUEL_HOLD_PAY`, `MTG_DUEL_HOLD_WINDOW_EOT`; the window leaf's held-counter rule `MTG_DUEL_LEAF_HELD_COUNTER` (OFF); `MTG_DUEL_LEAF_EOT_BASE` (ON). | `DuelHold.h`, `DuelBase.h:970`, `DuelRunner.cpp` LeafCounterResponse |
| **H5** counter counterfactuals | **BUILT** (`ForecastCounterAlts`; graveyard counters too: `MTG_DUEL_HOLD_GY_REPLAY` ON; replay price `MTG_DUEL_CTR_REPLAY_CHARGE` ON; `MTG_DUEL_CTR_RESUME` OFF until its identity holds). | `DuelChannel.h`, `DuelHold.cpp` |
| **H6** Counterspells cards into the reaction menu | **BUILT by construction** (the walk reads the same `DuelResponseMenu`, so FoF / Cryptic / Sublime flow in; C1's Gearhulk options flow in too once on). The deck orders (DC-0 / DC-5) are not written. | `DuelHold.h` header |

**So for Delver the counter war is playable today,** with four holes on int13ke: the Gearhulk (C1 + C4 here), modal
counters at level >= 3 (C2 here), Sublime on abilities (C2 + C3 here), and the tax-answer prune (the USER's). The two hold questions are **valuation** ones (whether
a held counter is worth anything in the window leaf and the forecast playout), and their levers are built and
waiting for an A/B (H4, `MTG_DUEL_LEAF_HELD_COUNTER`). Which of the two is the cross-deck owner's: section 8.

## 7. What remains, in order (Delver-specific)

1. **Build + unit test C1-C4 and DC-3 on the combined branch; the current-5 duel default identity.** No Gearhulk,
   no modal counter and no Sublime in any of the five, so C2 and C3 (default ON) must leave their duels
   byte-identical: that identity is C2/C3's adoption check for them.
2. **Delver stage-2 sanity** (the prepared 10-game manifest, regenerated at the combined tip; d5 b20, nc K=8, both
   seats vs the current 5) **with `MTG_DUEL_GEARHULK_FLASH=1`, and a second pass with `MTG_DUEL_GEARHULK_OBJECTS=1`
   too**. Read the checklist in section 9. Target: no `unsupported:` duel lines, no aborts (in particular no
   `[duel-exch] FATAL: a card is still in a casting zone`), and the first S1 windows (C3) reading sensibly.
3. **C4 follow-ons (R7 proper):** a FoF recast (needs the recast to carry a pile pin), a token-copy recast with its
   re-trigger, the enters trigger as an object of its own (Sublime on the trigger), and a counter recast aimed at a
   deeper object. Then make C4 the only Gearhulk shape (delete C1's collapse).
4. **C2 follow-ons:** a plan that counters two objects (needs two counter targets per Option); Dawn Charm's "spell
   that targets you" (the exchange item needs its player targets).
5. **C3 follow-ons:** the S1 site on the split's wire (today a counted GAP `trigger_window`); the InlineTrigger sites
   that do not set `counterable` yet (no counter is offered there, so they are a completeness gap, not a soundness
   one); G1 activation points (Sublime on Vial / cycling outside a trigger).
6. **DC-0..DC-6 provider drafts** once the USER rules (section 10), each behind its own flag, plus Delver's
   threat-tier row.
7. **A Delver `PaymentHoldUp`** (UU before U) if H4's `MTG_DUEL_HOLD_PAY` A/B is adopted.

## 8. Cross-deck items (need an owner outside this deck)

| Item | Why Delver forces it | Owner | Status |
|---|---|---|---|
| Tax-answer prune (U2 / R-2 / Counterspells Q1) | Spell Pierce as our answer; Hexcatcher / Miscalculation | USER decision; then whoever owns the exchange | open, default = prune stays |
| Modal counters at exchange level >= 3 | Cryptic / Sublime in a war (vs Mill, Cyclone, the Counterspells deck) | exchange owner (W3) | **coded here (C2, ON)**; the exchange owner should review it |
| S1 trigger points / `TriggerWindowKinds` | Sublime vs Craterhoof, Crabs, Cyclone cycling | W3-TRIG owner | **coded here for counter-ability cards (C3, ON)**; the split wire is still owed |
| G1 activation points | Sublime vs Vial, cycling outside Cyclone's site, Lavamancer | stack-priority S1/G1 | not built |
| R5-FOV: our counter to EE's Force is final | EE's pitched Force on our Gearhulk / Medallion / Sublime | EE owner | named deferral |
| FOF-RESPONDER-CAST: the opponent separates our end-step FoF | FoF is our main draw-go | W3-MODAL owner | named deferral |
| Response-aware planning for the OPPONENT (S7, USER Q1) | Every deck casts into our open mana | stack-priority owner | USER question open |
| Held-counter value in the window leaf / forecast (H4, `LEAF_HELD_COUNTER`) | A counter deck's whole value is the held counter | hold owner (s10fix-counterhold) | built, OFF, A/B owed |
| Storm counts the responder's spells | Our counters during a Dragonstorm turn | Dragonstorm owner (S1) | to check |
| Leyline of the Void / Surgical on the opponent's graveyard, in the owner's state | Gearhulk / Sanctuary targets, countered cards | 8 Rack owner | to check |
| Decking in forecasts | Our draws vs Mill | Mill owner (M2) | built, to check |
| Delver's threat-tier row | Every opponent's `PlayoutCounters` / removal order | G0d (this deck's next agent) | owed |

## 9. Review prep: the first games, per pairing

Syntax check of the touched files (`g++ -fsyntax-only`, int13k compile_commands, through `scripts/box_lane.sh`):
C1 / DC-3 CLEAN 2027-01-02 (the first pass caught `players[0].exile`: exile is the shared `GameState::exile`, fixed in
ef8fcd13ca). C2-C4 (`OpponentResponses.cpp`, `DuelRunner.cpp`, the test file at the C4 tip): CLEAN 2027-01-02 11:12 UTC (all three files, 0 errors; the run compiled the on-disk C4 tip 1bd3a41822).
Not built or run: the unit tests still have to run on the combined branch.

**Every pairing:**
* No `unsupported:` duel line and no abort. An `[duel-exch]` path with more than 2 acts appears somewhere (the war is
  live).
* Delver flips: the revealed card appears as known in the opponent's NC samples (its next-turn forecast must not draw
  a different card for us).
* Baral's loot: decline is offered, and the discard is a searched choice.
* With `MTG_DUEL_GEARHULK_FLASH=1`: at least one end-step Gearhulk where we have 6 open mana and hold it. A countered
  Gearhulk leaves the recast card in our graveyard. An after-cast Gearhulk plus Counterspell counters the spell,
  exiles the Counterspell, and (with Baral) offers the loot.
* C2 (ON): a war of 3+ acts where Cryptic or Sublime answers a counter; the Cryptic's card leaves `casting` (no
  `FATAL: a card is still in a casting zone`), and a Cryptic countered back goes to the graveyard.
* C3 (ON): with Sublime castable at the start of the opponent's turn, `[duel-exch]` windows at the opponent's
  counterable triggers (the native cast triggers and the attack-trigger sites that set `counterable`, e.g. Goblin
  Guide; an enters trigger such as Craterhoof's is not one yet), each with pass and
  the Sublime counter-ability plans only; a countered cast trigger does not resolve.
* C4 (`MTG_DUEL_GEARHULK_OBJECTS=1` with the C1 flag): the Gearhulk resolves, then a `duel_follow_up` node of ours
  (decline + the recasts); the opponent may counter the recast; a countered recast is exiled, not left in the
  graveyard.
* FoF at the opponent's end step: the pile decision is P8's prediction (known deferral); note the split taken.
* Hand size at cleanup: draw-go cards drawn at the opponent's end step skip one cleanup.

| Opponent | What to check first | Fixture worth a unit test |
|---|---|---|
| EE | Pierce on Opalescence / Wave when EE is tapped to < 2. We do not tap out for a main-phase Gearhulk with 4+ EE lands and cards (the hold walk should prefer the end-step flash). The Wave exiling Delver, and our Cryptic bounce of the Wave returning it. FoV pitch at our Gearhulk and our reply. | EE casts Opalescence with 1 land open, we hold Pierce + Counterspell: both counter options plus pass offered; Pierce's tax choice node shows "pay" unaffordable. |
| Stompy | Natural Order countered (Pierce-able sorcery). Cryptic tap-all at beginning of combat when Hoof is on board. Delver / Baral blocks elves. Terastodon countered, not the elf. | Cryptic at BeginCombat with Craterhoof attacking next: the tap-all plans are offered and taking one makes the attack do no damage. |
| Merfolk | Vial countered on T1-2. Our blocks never target islandwalkers. Hexcatcher's tax as Merfolk's answer to our counter (the prune: only when we cannot pay). Sink on our Gearhulk. | Merfolk casts Lord of Atlantis; we hold Counterspell with exactly UU; Merfolk controls Hexcatcher: its tax answer is offered (we cannot pay) and the exchange resolves correctly. |
| Cyclone | Cyclone countered above all. The Remand war: their Remand on our counter, then our second counter (level 3). Memory Lapse on the Cyclone. Emrakul through Cyclone gets no counter option. | Counterspell on Cyclone -> Remand on Counterspell -> Dismiss on Remand: three acts, Cyclone countered, Dismiss draws. Tests the uncapped path with Delver cards. |
| MBurn | Islands played over Mystic Sanctuary (PoP). Chandra countered. Lethal Fireblast countered. Dismiss not spent on an early face Bolt. | Fireblast (pitch) at lethal with Counterspell held: the counter is offered against a pitch-cast spell. |
| 8 Rack | Pierce / Counterspell on Thoughtseize / Inquisition. Bridge stops the Aberration when the hand is small. Surgical on a Gearhulk target. The Rack damage vs our hand size at its upkeep. | Bridge on their side, our hand 1, Aberration untapped: no attack offered with the Aberration (Bridge in the duel estimates is 8 Rack's R1). |
| Dragonstorm | Dragonstorm countered. Rituals not countered when the Dragonstorm is still in hand (the hold walk). Storm count after our counter on their turn. | Four rituals then Dragonstorm while we hold one Counterspell: passing the rituals and countering Dragonstorm wins the window (pass offered at each). |
| Mill | The counter mirror: their Counterspell on our Gearhulk, our reply. Drown in the Loch's count grows with our countered cards. Surgical on our graveyard. Decking: our library count against their mill. | Drown in the Loch against our spell with our graveyard at N: its counter mode is legal only if MV <= N, checked after our earlier counters went to the graveyard. |
| White Knights | Spell Pierce never offered on their creature spells (it is noncreature-only). Cryptic tap-all as a fog against Adeline tokens. Bounce Knight Exemplar. StP / Unexpectedly Absent on the Gearhulk. | Unexpectedly Absent on our Gearhulk: it goes to our library top, known to both. |

## 10. Questions for the USER (each with a default; nothing waits on them)

1. **DC-7: is Delver's reveal a fold (as built) or a searched choice?** Today an instant/sorcery top is always
   revealed and the flip taken. In the duel the reveal tells the opponent our next draw, and the 3/2 flier becomes a
   removal target. So "flip" is not strictly dominant, and the fold is a lossy engine shortcut.
   * (a) Agree to the fold.
   * (b) Make it a searched upkeep digit (Herald's Horn's BoundaryFan route; small).
   * **Default: (a), as built.** I recommend (a): the information is one card, and a 1/1 with no text against a 3/2
     flier.
2. **U2 / R-2: keep the tax-answer prune now that counter wars are uncapped?** Spell Pierce (ours) and Hexcatcher /
   Miscalculation are offered as the active side's answer only when the responder cannot pay. In a war, "Pierce
   first to drain {2}, then Counterspell" is a real line that the prune removes at every budget.
   * **Default: the prune stays (it is yours).** I recommend deleting it and letting the payment choice node decide.
     Measure it in the first Delver A/B.
3. **C1 ships default OFF per the idea brief. May it default ON (or lose its flag) once the unit test and the Delver
   sanity games are clean?** By the repo rule it is a completeness fix: a legal line that was unfindable. It moves no
   deck except Delver Counterspell and Counterspells.
   * **Default: OFF until you or the parent flip it after the sanity run.** I recommend ON at that point.
4. **DC-0..DC-6** (cast order, main split, discard buckets = keep, Sanctuary order, loot order, counter targeting,
   bucket keep) are still open from the 12-28 ledger. The defaults are in force: generic tiers, generic max-MV shed
   (which sheds Gearhulk and Sublime first, the reverse of what the deck wants), no Delver keep table. Full text with
   defaults: `docs/design/control-decks-user-questions.md`, "Delver Counterspell". DC-3 is coded here behind its flag.
   * **Default: the drafts as written in the ledger, adopted flag by flag as you approve them.**
