# Wild Pair -- per-deck analysis ledger

Deck: `decks/Wild Pair/Wild Pair.cod` (USER-added 2026-12-25). 60 cards, W/B/G (+R splash for Gisela via
any-colour sources), 27 lands (all non-basic, 21 enter tapped). Branch `wip/wildpair-20261225-claude`,
worktree `.claude/worktrees/wildpair-20261225-claude`, based on `946564941`. Sideboard: none (no wish).

Research notes (Scryfall oracle + rulings 2026-12-25, and four engine-research reports with file:line
citations): `docs/design/wildpair-research/` (`oracle.txt`, `wildpair_core.md`, `opponent_board.md`,
`combat_life.md`, `lands_mana.md`, `subterranean_hangar.entry.json.txt`).

## PHASE RULE (USER, verbatim)
"You don't need to do any parts that need the CPU, but can just do the inference heavy parts at the start for
now." "(until the others are done in which case we should continue with it)"
=> Until the box frees: NO builds, NO engine runs, NO unit-test runs, NO box_lane jobs. Allowed CPU:
`-fsyntax-only` on ONE edited translation unit at a time, git, python text tooling.

## Stage status

| stage | status |
|---|---|
| 1 coverage | done (pure-python `analyze_deck.py --coverage-only`): 11 missing, 12 present all `full` |
| 2a/2b research | done (4 Opus research agents, notes above) |
| 2c implement | DONE for the inference phase (B1-B5 + 2d fixes B6a-B6c); nothing built or run yet |
| 2c-ter viewer | wired (table below); static `audit_viewer_decisions.py --no-sweep` clean (expected types: choose_card_type, legend_keep, sacrifice, target, tutor_etb; 2 advisory 'search' regex hits, both modelled) |
| 2d review | done: round 1 fixed in B6a/B6b, round 2 fixed in B6c (see sections below) |
| 2d-bis cost audit | deck-scoped exit 0; full sweep exit 2 (429 on 14 unrelated cards) -- rerun later. Coverage re-run (pure python) 2026-12-25 after B6c: 0 missing, 0 partial |
| 2e build / Stage 3+ | CPU PHASE -- deferred until the box frees |

## Pairing graph (Wild Pair keys on printed-on-battlefield power + toughness)

| total | creatures (copies) | cast cost of the cheapest entrant |
|---|---|---|
| **24** | Phyrexian Dreadnought 12/12 (4) | {1} |
| **14** | Hunted Horror 7/7 (4), Griselbrand 7/7 (1), Iona 7/7 (1), Serra's Emissary 7/7 (1), Elderscale Wurm 7/7 (1) | Hunted Horror {B}{B} |
| **10** | Rhonas the Indomitable 5/5 (4), Ashen Rider 5/5 (2), Gisela 5/5 (1), Arbiter of Knollridge 5/5 (1) | Rhonas {2}{G} |

* Casting from hand with N Wild Pairs out: N independent "may search" triggers, each for a creature card with
  the same total. Fetched creatures are PUT (not cast) -> they never re-trigger Wild Pair.
* Hunted Horror (BB) -> Griselbrand / Iona / Serra's Emissary / Elderscale Wurm / another Hunted Horror.
* Rhonas (2G) -> Gisela / Ashen Rider / Arbiter / another Rhonas (legend rule: a 2nd Rhonas is a dead fetch).
* Dreadnought ({1}) -> Dreadnought #2. Engine fixed trigger order (other permanents' enter watchers first,
  then the entrant's own ETB) resolves Wild Pair first; #2's sac trigger sacrifices #1 (12 power) to keep #2;
  #1's trigger then finds #1 gone and chooses not to sacrifice. Net: one 12/12 trample for {1}. Proven the
  reverse order is never better (wildpair_core.md) -> sound fold, ON.
* No P+T is (entrant total + 2), so a Rhonas pump in response to a Wild Pair trigger can never change the
  find -> the missing response window is provably inert for this list (bracket-noted).
* Enlightened Tutor (to top) finds Wild Pair, Phyrexian Dreadnought (artifact creature), Lotus Bloom,
  Sterling Grove. Sterling Grove ({1}, sac) finds Wild Pair to top.

## Goldfish facts the models rest on (verified in code by the research agents)
* Opponent never attacks, blocks or casts (`Combat.cpp` has no blocker code; `OpponentDeck.h`). Trample,
  flying, deathtouch, first strike, "can't block" are inert. Opponent creatures still exist: scheduled spawns
  + gift tokens; they are targets and they defeat the free-turn lock (`core/FreeTurns.h`).
* Own life reaching 0 does NOT lose the game unless the deck arms `life_cost_live`
  (`GoldFishRunner.cpp:2534-2572`) -> Griselbrand's param must arm it (then Ancient Tomb can kill too).
* Ancient Tomb's 2 damage is a plain life change in an unarmed deck (`ManaPayment.cpp:773`); Gisela's halving
  and Elderscale's floor need a shared damage-to-self funnel.
* Provider routing: as-is the deck would route to `StorageLandsProvider` (green storage land detection,
  `DecisionProviders.cpp:40120-40125`, returns at 40841). Needs `WildPairProvider` routed ABOVE it.

## Per-card status

| card | tier | model (summary) | batch | status |
|---|---|---|---|---|
| Wild Pair | 3 | `cast_creature_enter_tutor_same_total_pt`; resolver at both cast sites between watchers and own-ETB; live P+T (LKI if gone); one search pin slot per Wild Pair (rank among distinct names, or decline); `ShuffleAfterSearch`; correct cast-from-hand test | B3 | DONE (`4e65c1afd` + `bcba3e207`, `ddaa122df`, tests `ba4dc2b33`, syntax-checked only): `CastOriginIsHand`/`SpellCastFromHand`; `ResolveWildPairTriggers` at both cast-enter sites; `tutor_exact_total_pt`; in-plan pin fan (tutor-target variants included); viewer `tutor_etb`; PROVISIONAL: no priority window, trigger order, fail-to-find human-only, printed-total sizing |
| Phyrexian Dreadnought | 3 | `etb_sacrifice_unless_sac_total_power 12` in `FireOwnEtbTriggers`; per-event sac-set pin list (champion_pins shape); simultaneous sacrifice then deaths; identity/readiness/minimality folds (keep supersets adding Ashen Rider) | B3 | DONE (`4e65c1afd`, `ddaa122df`, tests `ba4dc2b33`): `ResolveSacUnlessTotalPowerEtb` in the `FireOwnEtbTriggers` wrapper, champion stream (-2 = sacrifice it), `SacPowerMenu` folds, `SacrificeCreaturesTogether`, provider `OrderSacPowerMenu`, census; viewer `sacrifice` board click per victim (USER board-pick rule, not `dragon`); M2 clause; PROVISIONAL: gone-Dreadnought other option, menu cap 4096 |
| Hunted Horror | 2 | `etb_opp_creates_tokens 2` 3/3 green Centaur, protection from black (five `Keyword::ProtectionFrom<Colour>` bits -- `Card` has no padding for a mask field; `ProtectionColorMask` + `PermanentProtectedFromSource`); gift site passes colour/keywords; protected token name gets a `(protection from black)` suffix so name-keyed identities tell it apart | B1 | implemented (`25ccc0737`), tests written |
| Rhonas the Indomitable | 2 | `attack_requires_other_power 4` in `CanAttackFull` (both overloads) behind the load-stamped `Keyword::AttackRestricted` marker (one bit test for every other creature); power read = `EffectivePower` + animate (exact for this list, stated); Nylea pump params + `target_pump_excludes_self` at legality / liveness / resolver / site-9 key / both emissions | B1 | implemented (`25ccc0737`), tests written; pump-before-cast reached as main-1 pump + main-2 Dreadnought (B3 M2 clause) |
| Subterranean Hangar | 1 | Rushwood Grove entry with B (data only) | B1 | implemented (`1fa630227`) |
| Ashen Rider | 2-3 | `etb_exile_target_permanent` + `dies_exile_target_permanent` on Ulamog's cast-trigger target machinery generalised to enter/dies, protection+shroud aware, per-instance rank digits; add to `DeckMayLockOpponent` | B4 | DONE (`ba0b4ac7b`; viewer `b98d6eea7`; brackets `ba612f987`; tests `79245742f`): pending-queue records `kPendingEtbExile` / `kPendingDiesExile` -> `FireExileTargetPermanentTrigger` (both worlds; every entry route + death); legality `CastTriggerPermanentTargetLegal(..., source)` (shroud, hexproof, colour / everything / card-type protection; LKI on death); WHICH target = champion pin stream (Wild Pair puts searched; NOT the ctt digit axis, which cannot cover puts); provider ORDER only (base: opponent first); `DeckMayLockOpponent` + `CardCanEndOwnEnchantment`; viewer board-click `target` |
| Griselbrand | 2-3 | `PermAbilityMode::PayLifeDraw` (7/7), no tap/mana, breakpoint site 10 like ActivatedDig; arms `life_cost_live`; fold: never activate at exactly 7 life (certain loss) | B2 | DONE (`fd165c8a9`, tests `5340ea1cd`, syntax-checked only): PayLifeDraw + 2 sound folds (suicide, deck-out), site 9/10, own death armed, post-combat main (PROVISIONAL) |
| Iona, Shield of Emeria | 2 | USER (a): `opponents_cant_cast_chosen_color`; colour = ONE pick from the opponent's DECKLIST (most nonland copies blocked, ties WUBRG; no search); under her the opponent's nonland hand cards of that colour are uncastable for the free-turn lock, the Sire / annihilator fairness checks, and (deck-wide) the reach certificate | (a) | DONE (see the (a) ruling entry; syntax-checked only) |
| Gisela, Blade of Goldnight | 2-3 | `damage_to_opponents_doubled` + `damage_to_self_prevent_half` via a `DamageEvents.h` helper at both combat loops, the projection, the Tomb sites; deck flag | B2 | DONE (`fd165c8a9`, tests `5340ea1cd`): `dmgev::ReplacePlayerDamage` funnel, deck stamp `deck_has_damage_replacement`; combat x2 before lifelink + projection; own-damage halving at every pain site; permanent clauses + noncombat-to-opponent unrouted (PROVISIONAL) |
| Arbiter of Knollridge | 2 | `etb_each_player_life_becomes_highest` beside `etb_life_floor` (gain-only for whoever is lower: `GainLife` / `OpponentGainsLife`); GoldFishRunner life-reader lists | B1 | implemented (`25ccc0737`), tests written |
| Serra's Emissary | 3 | `etb_choose_card_type_protection`; `Permanent::chosen_card_type`; engine folds unobservable types; Land prevents Ancient Tomb damage (`EffectiveTapSelfDamage`); Creature blocks our creature-source targeting; NEW viewer type `choose_card_type` | B4 | DONE (`ba0b4ac7b`; viewer `b98d6eea7`; brackets `ba612f987`; tests `79245742f`): `Permanent::chosen_card_type_p1` (4 bits, folded into every key); `ChooseCardTypeProtection` in the enter cascade (both worlds, every entry route) on the champion pin stream; engine menu = observed types + one inert representative (`TypeProtectionEngineMenu`, sound fold); `WildPairProvider::CardTypeProtectionOrder` = Land first, inert rep dropped under Land (sound weak dominance); Land -> `EffectiveTapSelfDamage` 0 (not a life payment); Creature -> Rhonas pump / Rider exile illegal on our creatures; viewer `choose_card_type` (all nine types) |
| Elderscale Wurm (existing) | 2 | ongoing damage floor NOT inert here (Ancient Tomb) -> `damage_life_floor 7` via the shared helper; fix stale bracket note | B2 | DONE (`fd165c8a9`): `damage_life_floor 7` through the funnel (after prevention), note rewritten |
| Enlightened Tutor, Sterling Grove, Lotus Bloom, Gemstone Mine, Tendo Ice Bridge, depletion lands, Rushwood Grove, Hollow Trees, Ancient Tomb | 1 | verified OK for this deck (lands_mana.md). Peat Bog / Remote Farm oracle_text refreshed to current wording (play-neutral). | B1 | verified |

## Viewer decisions (2c-ter)

| card | choice | bucket | wiring |
|---|---|---|---|
| Wild Pair | which creature to fetch (or decline) | A | existing `tutor` decision (Garruk emblem `tutor_etb` row) |
| Phyrexian Dreadnought | which creatures to sacrifice (or sacrifice it) | A | existing `sacrifice` board click, once per victim (B3: the USER board-pick rule for sacrifice overrides the planned `dragon` multi-pick) |
| Ashen Rider | exile target permanent (enter and dies) | A | existing board-click `target` (B4 DONE; DECISIONS.md reuse row; manifest `etb_exile_target_permanent` / `dies_exile_target_permanent` -> `target`) |
| Serra's Emissary | choose a card type | **B** | NEW `choose_card_type` (B4 DONE): `g_play_card_type_chooser` (+ RevealLogPause / ComboOffApplyPause save-null-restore), `WriteCardTypeDecisionJson` + RunClaudePlay chooser (main.cpp), `chooseCardTypePanelHtml` modal (index.html), DECISIONS.md row, manifest `etb_choose_card_type_protection` -> `choose_card_type`; all nine types offered |
| Iona | choose a colour | none (USER: not searched) | not asked; an information play event names the picked colour when she enters (`FireOwnEtbTriggersBody`) |
| Rhonas | pump target | A | Nylea route (`target`) |
| Griselbrand | activate (pay 7, draw 7) | A | board activation; needs `PermAbilityLabelFor` label |
| Enlightened Tutor / Sterling Grove | tutor target | A | plan variants (`tutor_target`), default TutorCandidates returns all |
| Hunted Horror | "target opponent" | none | one opponent (2HG heads unobserved) |
| Gisela, Arbiter | none | -- | -- (B4: `etb_each_player_life_becomes_highest` classified INERT in the manifest -- automatic, no choice) |

## Provider design -- `WildPairProvider : DeckProvider`
* Routed in `SelectDecisionProvider` ABOVE `storage_lands`, signature OR-ing gated params of several cards
  (Wild Pair's `cast_creature_enter_tutor_same_total_pt`, Dreadnought's
  `etb_sacrifice_unless_sac_total_power`), never a land.
* `Certificate()` -> NotAssessed (state what would be checked: a proven-winless certificate over the
  pairing graph is a later Stage-5 perf item).
* Hooks (classification):
  * `StorageActivationAmount` -> PlanExact (USER's Storage Lands ruling: "You need to choose the amount and
    that should just be based on what you need to cast"). PROVISIONAL per-deck default, surfaced.
  * `RestrictedSecondMainLive` -> live when Griselbrand's activation is legal after combat (lifelink) or a
    castable Dreadnought could sacrifice creatures that just attacked. Main-1 vs main-2 is USER-owned:
    PROVISIONAL default ON, surfaced.
  * Serra's Emissary type menu: engine folds unobservable types (sound); provider drops the folded
    "inert type" option because Land weakly dominates it in this list (sound, ON, justified in code; stops
    being sound if a card that a land/other type could target is added). Creature stays.
  * Ashen Rider target ORDER: opponent permanents first (ordering only, no prune; restricting to opponent
    targets would be lossy -> not done).
  * Wild Pair fetch ORDER: by total-specific value (ordering only). Optional lossy prune of a duplicate-legend
    fetch (2nd Rhonas/Gisela/Griselbrand/Iona dies to the legend rule) -- NOT done (lossy, USER).
  * Dreadnought sac-set ORDER only.
  * TutorCandidates: default (all legal). Cast order: the FULL order, APPROVED (section "Cast order"), plus the activation order
    (PROPOSAL, same section). Discard buckets: Stage 5i (CPU
    phase evidence). Mulligan: USER, last.

## Batches (serial integration; each commits + pushes the wip branch)
* **B1** data + provider + simple cards: all 11 cards.json entries, Hangar, Peat Bog/Remote Farm wording,
  Elderscale note, `WildPairProvider` + routing, Rhonas, Hunted Horror protection, Arbiter, Iona; scryfall
  snapshot rows for new cards; cost audit.
* **B2** life & damage: Gisela, Elderscale floor, Ancient Tomb funnel, Griselbrand PayLifeDraw + life_cost_live
  + provider second-main hook.
* **B3** Wild Pair + Dreadnought: cast-from-hand test, resolver, P+T filter, pins, simultaneous sac,
  DeckUsesSecondMain/second-main.
* **B4** Ashen Rider + Serra's Emissary (+ Wild Pair put carrying their choices), new viewer type.
* **B5** mana solver (B2/B4 finding): effective-damage pricing of damaging taps; never pay with a lethal tap on an
  own-death deck; mana-cache / fail-memo keys; batch prepay timing decline. DONE (`6f8b168ea`, tests `be209f4ef`).
* Then unit tests + scenarios (written, not built), 2d adversarial review, 2d-bis.

## PROVISIONAL deferrals / defaults (USER decisions, surfaced)
1. Wild Pair: no priority window between trigger and resolution (Rhonas pump in response) -- provably inert
   for this list (no total = entrant + 2).
2. Dreadnought/Wild Pair trigger order not offered to the human (other order never better).
3. ~~Iona colour choice not surfaced in the viewer (inert).~~ SUPERSEDED by USER (a): modelled as a deterministic pick.
4. Gisela: noncombat damage sites to the opponent not routed (no such source in this list).
5. Storage activation amount = PlanExact -- **CONFIRMED (USER 2026-12-26: "7. Yes")**.
6. Restricted second main (Griselbrand clause only since 2026-12-25) ON -- USER 2026-12-26: keep it if it is not expensive;
   the cost measurement is CPU-phase work-list item 9.
7. (B3, wording corrected 2026-12-25 per (b)) Wild Pair: the search offers "decline to search" (find nothing, no shuffle) on
   every trigger with a candidate; only the shuffling "search and fail to find" is human-only. With two Wild Pairs the
   trigger order is not asked.
8. ~~(B3) printed-total fan sizing~~ -- SUPERSEDED by B6a (probe-and-fan: no up-front sizing; census kind 8 flags a live != printed total).
9. (B3) A Dreadnought already gone when its trigger resolves sacrifices nothing (the other legal option not modelled).
10. (B3) Dreadnought menu capped at 4096 sets (census reports truncation; unreachable here).
11. (B3) Human Dreadnought choice: after the Dreadnought itself is clicked no further over-threshold add is offered.
12. ~~SUPERSEDED by the USER's Rider prune (Q6d, `MTG_WILDPAIR_RIDER_PRUNE`)~~ (B4) Ashen Rider target ORDER = the base `CastTriggerTargetOrder` (opponent first, then our tapped lands, untapped
    lands, creatures by power, other permanents). Order only, nothing pruned (restricting to opponent targets would be
    lossy -- a USER decision if ever wanted).
13. ~~(B4) Rider target chosen after a simultaneous Wild Pair put~~ -- FIXED by B6a (trigger-time snapshot, CR 603.3d).
14. (B4) Emissary on a CAST entry chooses after its Wild Pair trigger resolved (inert: nothing fetched at 14 targets or
    damages us).
15. (B4) `WildPairProvider::CardTypeProtectionOrder` drops the folded inert type when Land is offered (sound weak
    dominance: Land's only reader is Ancient Tomb's damage to us); Creature is KEPT. Human play sees all nine.
16. (B4) ~~Payer pain pricing still reads Ancient Tomb's printed 2 under an Emissary on Land~~ -- FIXED by B5 (pricing
    reads the effective damage).
18. (B5) A lethal COLOURED mode of a source that also has a painless {C} (Voldaren Estate in Vampires; painlands) is
    NOT refused -- only sources whose every mode kills (Tomb, City of Brass, Waterlogged Grove). Per-mode refusal not
    built (inert for Wild Pair). A lethal life PAYMENT tap (tap_is_life_payment, legal to 0) is not refused either.
19. (B5) Non-lethal Ancient Tomb ordering (rank it behind painless sources to save life for Griselbrand) NOT done: a
    judgement, not a dominance (the Tomb untapped keeps 2 mana) -- CPU-phase evidence / USER.
17. (B4) Protection from creatures for YOU and the Emissary's blocking half are inert (no creature source targets or
    damages us here; no blockers).

20. ~~(B6a, 2d RISK 4) Cast order: Wild Pair (rank 9) before the creatures (10)~~ -- SUPERSEDED 2026-12-25 by the FULL
    draft order (section "Cast order"; USER: "Wild Pair should go first, but you should create a full order"). Was:
    in `WildPairProvider::CastOrderRank`
    -- a weak dominance (same spells and mana; casting it first only adds "you may search" triggers whose decline does
    nothing and is searched). Default taken: ON. USER decision (cast order is per deck); Enlightened Tutor / Sterling
    Grove untouched.

## Commits
* `14d7dac3d` decks: add Wild Pair decklist
* `1fa630227` B1 cards.json: 10 new entries + Subterranean Hangar, Peat Bog / Remote Farm wording, Elderscale note
* `25ccc0737` B1 engine: WildPairProvider + routing, Rhonas gate + pump exclusion, Hunted Horror protected tokens, Arbiter
* `4844465a4` B1 unit tests `test/unit/test_wildpair_b1.cpp` (syntax-checked only)
* `55083bb22` B1 Scryfall snapshot rows (11 new cards; 0 existing rows changed)
* `fd165c8a9` B2 engine: damage-replacement funnel (Gisela, Elderscale floor, Tomb sites), Griselbrand PayLifeDraw, WildPair restricted post-combat main (`MTG_WILDPAIR_M2`, default ON PROVISIONAL)
* `5340ea1cd` B2 unit tests `test/unit/test_wildpair_b2.cpp` (syntax-checked only)
* `4e65c1afd` B3 engine: cast-from-hand provenance, Wild Pair resolver + in-plan fan, Dreadnought sac-power ETB, provider ORDER hooks, M2 Dreadnought clause
* `bcba3e207` B3 tutor-target variants are Wild Pair fan bases; `ddaa122df` Dreadnought human = per-victim `sacrifice` click, cards.json brackets MODELLED
* `40248d545` B3 viewer manifest rows + DECISIONS.md rows (Rhonas params classified inert, provisional)
* `ba4dc2b33` B3 unit tests `test/unit/test_wildpair_b3.cpp` + scenario `wildpair_dreadnought_fetch_enables_rhonas.json`
* `ba0b4ac7b` B4 engine: Ashen Rider enter/dies exile, Serra's Emissary card-type protection, champion-fan events, census kinds 4-7
* `b98d6eea7` B4 viewer: `choose_card_type` panel, DECISIONS.md rows, audit manifest rows (4 params classified)
* `ba612f987` B4 cards.json bracket notes MODELLED (Rider, Emissary, Rhonas, Hunted Horror)
* `79245742f` B4 unit tests `test/unit/test_wildpair_b4.cpp` (syntax-checked only) + scenario `wildpair_emissary_land_shields_tomb_for_pump.json` (not run)
* `6f8b168ea` B5 engine: effective-damage pricing, lethal-tap refusal (greedy, backtracker, flow oracle, hold-gate supply), fail-memo + mana-cache self-damage keys, batch prepay timing decline
* `be209f4ef` B5 unit tests `test/unit/test_wildpair_b5.cpp` (syntax-checked only)
* `2e2c11b02` B6a engine: champion-stream probe-and-fan (2d BUG 1/2, RISK 5), Wild Pair fetch onto the champion stream, Rider target snapshot (RISK 7), census kinds 8/9; B4 census test fix (BUG 3)
* `02f23d09d` B6a provider: Wild Pair cast-order rank 9 (RISK 4, PROVISIONAL); `a8c4caed8` computed Emissary inert drop (RISK 6)
* `1c253bf82` B6a NITs 11-15; `695944de5` B6a tests `test/unit/test_wildpair_b6a.cpp` (syntax-checked only); `39e586b4a` / `296e33c08` comments + DECISIONS.md
* `7b7b027cc` B6b stamp split (2d rest RISK 3, NITs 8/9); `5ff4676cd` B6b Griselbrand M2 scenarios (RISK 5); `8f806549c`
  deferred-tail census kind 11 + CanAttackWithRestriction (NIT 6); `f8a52b2ac` B6b tests `test/unit/test_wildpair_b6b.cpp`
* B6c (2d round-2 fixes): `bf2ebdad9` Garruk emblem fallback (BUG 1); `a311ce216` continuation champion scope (RISK 2);
  `4c16358b9` probe verify / price / identity skip (RISK 3); `5d9f55ed4` prepay decline narrowed + FULL line keep (RISK 4,
  NIT 7); `42b696ee9` triggered pain never refused + effective lethal zone (RISK 5, NIT 6); `7d17c4c3d` NITs 8-12. Tests
  `test/unit/test_wildpair_b6c.cpp` + a Garruk case in `test_greenstompy_garruk.cpp` (syntax-checked only)
* 5i discard buckets (USER ruling + 3 addenda, 2026-12-25): `d3fa73d80` WildPairProvider::CleanupDiscardCandidates,
  `MTG_WILDPAIR_BUCKET_DISCARD` default ON, tests `test/unit/test_wildpair_discard.cpp` (syntax-checked only)
* B1 audits (2026-12-25): `audit_card_fields.py` exit 0 (all hard fields match, 1093 cards); full
  `audit_card_costs.py` exit 2 = DID-NOT-RUN for 14 unrelated cards (HTTP 429; 859/859 compared match) --
  re-run the full sweep later; deck-scoped `--deck decks/Wild Pair/Wild Pair.cod` exit 0 (13/13 costed match).

## B1 notes for later batches
* `Keyword` enum now uses 63 of 64 mask bits (B1 added ProtectionFromWhite/Blue/Black/Red/Green + AttackRestricted).
  ONE bit is left: a rebase onto a branch that also adds keywords will hit the `<= 64` static_assert.
* `TapTargetPumpTargetLegalFor(s, q, controller, source, int source_number)` and
  `ChooseTapTargetPumpTargetAtActivation(state, controller, source, suggested, int source_number)` take a NEW required
  source-number argument (0 = no source permanent). Viewer list reads `g_tap_target_pump_chooser_source`.
* New helpers (SpellEffects.h, before CanAttackFull): `ProtectionColorMask`, `PermanentProtectedFromSource` (B4 Ashen
  Rider reads it; Serra's Emissary card-type protection joins it), `OtherOwnCreaturePowerAtLeast`,
  `AttackRestrictionForbids`.
* Parsed with NO reader yet: `cast_creature_enter_tutor_same_total_pt`, `etb_sacrifice_unless_sac_total_power` (B3);
  Ashen Rider / Griselbrand / Gisela / Emissary params (B2 / B4).
* `WildPairProvider::ClassifiesMainPhases()` must stay false unless the classifier learns Rhonas enabling.
* Rhonas pump on a Serra's Emissary-protected creature (protection from Creature) is B4's legality question.

## B2 notes for later batches
* New: `dmgev::ReplacePlayerDamage(s, victim, amt) -> {dealt, life_delta}` and `dmgev::DamagePlayerNoEvents` (DamageEvents.h);
  any NEW damage-to-a-player site in a Gisela/Elderscale deck must route through it. `GameState::deck_has_damage_replacement`
  (bitfield, default true, stamped main+side). Stompy Surprise now stamps it too (Elderscale) -- its walk finds nothing
  (no damage-to-us source), so play is unchanged; Elderscale's behaviour_identity changed (new param).
* `PermAbilityMode::PayLifeDraw` = 55 (appended). `PayLifeDrawLive(state, ctrl, def)` (SpellEffects.h) is the one predicate.
  `kActPayLifeDraw = 235`.
* `WildPairSecondMainLive` (DecisionProviders.cpp, anon namespace) ORs clauses: B3 adds Dreadnought's clause at the marked
  line. `WildPairProvider::MayOpenRestrictedSecondMain()` is now true (disables the kill-only no-m2 parity for this deck).
* FINDING (mana solver, not fixed): the unarmed payer does NOT demote Ancient Tomb's colourless burst (ManaPayment.cpp pain
  rank, "nor is Ancient Tomb's colourless burst"), and no unarmed payer path is own-death-aware, so at <= 2 life it can tap
  the Tomb (now a loss) when another source could pay. The search sees the loss in the rollout; the fix belongs in the
  payer's pain rank (own_death_live && life <= pain -> rank last), measured in the CPU phase.
  -> RESOLVED by B5 (`6f8b168ea`): a lethal tap is refused outright (stronger than rank-last); see B5 notes.
* Payer pain ESTIMATES (PaymentDamage / PaymentDamageLowerBound / pre-tap annotation) keep the printed 2 under Gisela /
  Elderscale (conservative over-estimate).
  -> B5: the unarmed pricing reads + the pre-tap annotation now read the effective damage; PaymentDamage /
  PaymentDamageLowerBound are armed-only (Prevent Damage) and stay as they were.

## B3 notes for later batches
* Provenance: `CastOriginIsHand(from_top, from_exile, staged, from_graveyard, free_walk)` + `SpellCastFromHand(entry)`
  (GameState.h) is THE cast-from-hand test. Behaviour changes (both worlds): a free-walk cast (cascade, ripple, Bridge)
  is no longer "from hand" (Apex of Power's float no longer added on a free cast); the rollout no longer rebound-exiles a
  cascaded rebound spell (lockstep fix with the executor); graveyard / replicate-copy / free entries now fold apart from
  hand entries in the stack-entry key. Smoke must classify these.
* New names: `ResolveWildPairTriggers`, `WildPairCandidates/Count/EntrantTotal/TutorSpec`, `g_wildpair_unpinned_hook`
  (kinds 0/1 fetch exhausted/unlisted, 2/3 sac exhausted/unlisted), `SacPowerVictim`, `SacPowerMenu`,
  `SacPowerDeathObservable`, `SacrificeCreaturesTogether`, `ResolveSacUnlessTotalPowerEtb`,
  `DecisionProvider::OrderSacPowerMenu`, deck bits `deck_has_wild_pair` / `deck_has_sac_power_etb`, census
  `MTG_WILDPAIR_AXIS_STATS` (`TurnSolver::WildPairSearchedFrameExhaustedForTest`, `ArmWildPairCensusForTest`).
* B4 (Ashen Rider): REUSE `CardParams::dies_exile_target_permanent` (parsed in B3; `SacPowerDeathObservable` already
  treats it as observable). The Rider's dies trigger must fire from `OnCreatureDies`, which `FireDeferredDevourDeaths`
  reaches after a Dreadnought's simultaneous sacrifice. Wild Pair puts pass an EMPTY `etb_pin` to
  `PutCreatureCardOntoBattlefield`, so an Emissary / Rider put by Wild Pair must carry its choice on the put path
  (a per-event stream like the champion one, not the cast's etb_pin).
* Projection gap (documented, not fixed): the lethal/attack estimates do not foresee a Wild Pair put that enables Rhonas
  (the rollout does). A doomed-Dreadnought prune was NOT added: not provably dominated (Wild Pair can fetch a second).
* Remaining unclassified viewer params are B4's: `dies_exile_target_permanent`, `etb_exile_target_permanent`,
  `etb_choose_card_type_protection`, `etb_each_player_life_becomes_highest`.

## B4 notes for later batches
* New header `src/core/TypeProtection.h`: `kCardTypeCount`, `CardTypeName/FromName`, `TypeProtectionMask`,
  `PlayerProtectedFromSourceTypes`, `CreatureProtectedFromSourceTypes`, `TypeProtectionObserverTypes` (ADD A NEW
  protection reader's source params here, or the fold merges a type it can see), `TypeProtectionObservedTypes`,
  `TypeProtectionEngineMenu`. `StaticLifeLockOnBattlefield` / `PlayersCantGainLifeNow` / `DamageCantBePreventedNow`
  MOVED there from SpellEffects.h (LandAbilityLoss.h includes it).
* `PermanentProtectedFromSource(state, target, source)` (state-aware overload: + card-type protection); the cast-trigger
  family takes a trailing `const Card* source` (`CastTriggerPermanentTargetLegal`, `CastTriggerTargetClasses`,
  `ChooseCastTriggerTargets`, `ResolveCastTriggerTargets`; nullptr = the old sourceless behaviour).
* `PendingEtbBounce::kind` (`kPendingEtbBounce` / `kPendingEtbExile` / `kPendingDiesExile`); drain dedups on
  (source, kind), still ONE pass; `FireExileTargetPermanentTrigger`, `CardTypeProtectionMenu`, `ChooseCardTypeProtection`.
* Deck bits `deck_has_enter_dies_choice`, `deck_has_type_protection`; `Permanent::chosen_card_type_p1` (+ accessors).
* Provider hook `DecisionProvider::CardTypeProtectionOrder(s, controller, inert_rep, menu)` (order + justified sound drops;
  a result that adds a type or empties the menu is ignored).
* Champion fan (TurnSolver `AppendSubdecisionAxes`): gate adds `deck_has_enter_dies_choice`; per-plan events add Rider
  enters (casts / Vial + Wild Pair live x candidates), Rider bodies when a sacrifice event exists, Emissary entries;
  width = max(target classes, Emissary menu). Event counts are upper bounds (over-count costs applies, never lines).
* Census `MTG_WILDPAIR_AXIS_STATS` kinds 4/5 rider-target, 6/7 emissary-type; `WildPairSearchedFrameExhaustedForTest(2/3)`.
* Scenario loader key `"chosen_card_type"` (default "land") for an Emissary placed on the battlefield.
* CPU phase must check: TurnSolver size/`static_assert`s held under `-fsyntax-only`; the Rider/Emissary fan's census
  must read 0 exhausted; smoke byte-identity for other decks (every new read is behind a deck bit or a param).

## B5 notes for later batches
* New dmgev helpers (DamageEvents.h): `DamageReplacementProfileFor`, `ReplacePlayerDamageAtLife` (ReplacePlayerDamage is
  now a wrapper -- byte-identical), `TapSelfDamageNow`, `TapHurtsForPricing`, `ManaTapKillsUs`,
  `UntappedTapDamagePotential`, `PaymentLethalTapPossible`, `PaymentSelfDamageContext`. DamageEvents.h is not
  standalone: include it via core/SpellEffects.h.
* Lethal refusal = the CanPayManaTapLife shape (source unusable for the payment) at: greedy `usable()`, backtracker
  per-node loop, `TapFlowInfeasible`, `ScanHoldSupply` (drops damaging sources in the lethal zone). NOT in
  `AddSourceToPool` on purpose: lethality can lift mid-plan (Emissary / Gisela / Elderscale entering -- B4's scenario),
  so the planner's supply still credits the Tomb and a still-lethal payment drops that cast at apply (no death). NOT in
  the human pre-tap (rules-legal).
* [B6c: Blood Sun NO LONGER moves -- City of Brass's ping is triggered and never refused (RISK 5).] Moves play
  (correctness, only at life <= the source's damage) in Blood Sun (City of Brass unless Blood Sun is out),
  Landfall Elementals (Waterlogged Grove), Vampires (Voldaren Estate: never refused, painless {C}) -- smoke must
  classify; every other deck byte-identical (own death off, armed, or no damaging source). The mana-cache key fold is
  a relabel at ordinary life (clamped), so those decks' cache partition only splits in the lethal zone.
* FOUND, fixed: the mana cache replayed a stored `self_life` across a Gisela / Elderscale / Emissary change (none of
  them is a mana source the key saw). FOUND, fixed: the whole-turn prepay tapped the Tomb before a plan's Gisela /
  Emissary / Elderscale entered (prepay now declines on a stamped deck with a creature entry and a hurting source).
* NOT fixed (outside Wild Pair's reach): `FloatLandBeforeSacrifice` floats a Tomb's {C} free (treats any
  tap_self_damage land as a painland); the mana oracle (ManaOracle.cpp) knows neither life-payment legality nor the
  lethal refusal, so it may flag a refused cast as APPLY-DROP.

## 2d review fixes (B6a, 2026-12-25) -- findings of `wildpair-research/review_core.md`
Every finding verified against the code before fixing. TUs syntax-checked: TurnSolver.cpp, DecisionProviders.cpp,
EffectHandler.cpp (SpellEffects.h / TypeProtection.h / Dominance.h via includes), test_wildpair_b3/b4/b6a.cpp.
* **BUG 1** (uniform-width product, overflow -> eager loop) -> `2e2c11b02`. Not patched in place: the up-front sizing is
  GONE. The four Wild Pair-deck choices (fetch, Dreadnought set, Rider target, Emissary type) read the stream through
  `ConsumeChampionStreamPin(ranks, decline, exhausted)`, which reports each ordinal's real option count to an installed
  probe (`g_champion_stream_probe`). The champion block PROBES each eligible plan (`WildPairProbePlan`; the damage-
  reflection probe-and-fan shape: `ApplyPlanDirect` on a copy under `RevealLogPause`, `champprobe::Scope`) and fans the
  real decision tree: each non-front option of each real choice is a child (prefix + fronts + option), probed in turn.
  The probe records only ordinals of the plan's own apply depth AND own stream scope (`g_champion_scope_depth`).
  Exact, conditioned menus (a fetched Griselbrand raises no Rider event; the folded Dreadnought menu; the folded,
  snapshot-restricted Rider classes; the Emissary's folded menu); no product, no overflow, no eager path. One probe per
  tree node. The (b) pool fold and the Rider/Emissary width sub-points are moot (nothing is sized).
* **BUG 2** (joint fetches past 64 -> additive one-hot = greedy) -> `2e2c11b02`. The fetch left the in-plan land-search
  stream (and B3's `wp_tutor_base` barrier is deleted); it is an ordinal on the champion stream, so "Horror fetches
  Griselbrand AND Rhonas fetches Gisela" and any 3+ trigger combination is a leaf of the probed tree. There is no
  unpinned fallback left to count; census: `out-of-sequence` and `unprobed-plans` must read 0.
* **BUG 3** (census test) -> `2e2c11b02`: RAII clears/restores `g_real_resolution` in the test.
* **RISK 5** (only tutor variants were bases) -> `2e2c11b02`: the probe runs on EVERY plan in the list at the champion
  block (bp_choice, X, tap modes, tutor decline, land-search variants -- the block materialises every lazy fan first when
  a Wild Pair-deck plan exists). Axes after the champion block do not touch Wild Pair plans.
* **RISK 7** (Rider target too late) -> `2e2c11b02`: `PendingEtbBounce::legal` = the battlefield's m_numbers as the
  trigger went on the stack -- the ENTRY snapshot (`RiderEntrySnapshot`, taken in `ResolveWildPairTriggers` before its
  puts) for a cast Rider, the board at its entry for a put Rider, the board after the death event for the dies trigger;
  `CastTriggerTargetClasses` / `ChooseCastTriggerTargets` take `only_numbers`. Emissary: provably unobservable for this
  list (comment at `ChooseCardTypeProtection`; the drain runs after the cast's own ETB, so a fetched Rider sees the
  chosen protection, as the real stack would). Disclosed: a fetched Rider's exile still RESOLVES at the drain (after a
  second Wild Pair trigger), its target set being right.
* **RISK 4** (Wild Pair after the creatures) -> `02f23d09d`, PROVISIONAL item 20. Decline verified: no search, no
  shuffle (`ResolveWildPairTriggers`' -2 branch). A breakpoint after the cast was rejected (the rank already makes every
  line findable; the decline is searched).
* **RISK 6** (Land drop assumed sound) -> `a8c4caed8`: `TypeProtectionLandObserversOnlyHurtUs` computes it.
* **RISK 7/9 guard** -> `2e2c11b02`: census kind 8 counts an entrant whose live total differs from its printed total
  (nothing is sized off the printed total any more; the counter catches a list change that breaks the docs' assumption).
* **RISK 8** (cast-provenance moves other decks) -- no code change (correct per CR). Behaviour changes smoke must
  classify, all from B3: a free-walk cast (cascade, ripple, Cyclone, Bridge, Scepter) and every graveyard / replicate-copy
  cast stamps `cast_from_hand=false` -> Apex of Power's float off a cascaded / rippled Apex, the rollout's rebound exile
  off a cascade (lockstep fix), and `CardOrigins.h`'s stack-entry fold for flashback / retrace / escape casts. Added by
  B6a: the champion block no longer runs on an unstamped state unless a plan can raise a Wild Pair-deck event; the B5
  lethal-tap items stand as listed in the B5 notes.
* **RISK 10** (deck bits default true) -- KEPT TRUE, the codebase convention for a gate whose clear value proves absence
  (deck_has_damage_replacement, deck_has_land_search's siblings: an unstamped unit-test / scenario state walks and finds
  only what is there). The review's concern (work on unstamped states) is fixed instead by gating the champion block's
  work on a plan that can raise an event (`WildPairProbePlan`), so other decks' unit tests skip the barrier/materialise.
* **NIT 11** -> `1c253bf82` (Rider sets after their plain twin; attack readiness on the post-sacrifice board).
  **NIT 12** -> census kind 10. **NIT 13** -> chosen type / champion link split the Dreadnought fold. **NIT 14** ->
  Dominance.h ledger entry. **NIT 15** -> lord SBA before the deaths (inert here).
* Disclosed, not fixed: a plan with a Prophets entry AND a Wild Pair-deck event (no deck) keeps the Prophets fan only
  (census kind 9); events consumed inside a nested apply (a different `g_apd_depth`) are fanned by that continuation's
  own derivation; events in a `MayDeferToPostCombat` tail are applied after the probe's apply.
* CPU phase must check: the probe cost (`probes=` in the MTG_WILDPAIR_AXIS_STATS line) and the `out-of-sequence` /
  `unprobed-plans` / exhausted counters at 0; the B4 note's "census must read 0 exhausted" now covers the fetch too.

## 2d review fixes (B6b, 2026-12-25) -- findings of `wildpair-research/review_rest.md`
Every finding verified against the code first. TUs syntax-checked (one at a time): GoldFishRunner.cpp, Combat.cpp,
TurnSolver.cpp, KeepModel.cpp, DecisionProviders.cpp (SpellEffects.h / GameState.h / Dominance.h via includes),
test_wildpair_b2.cpp, test_wildpair_b6b.cpp.
* **BUG 1** (mana cache replays a stale Tomb self_life) -- VERIFIED CLOSED by B5 `6f8b168ea`, no code change.
  `ManaCacheKey` folds `dmgev::PaymentSelfDamageContext` once per payment that has a damaging non-payment source:
  doublers, halvers (0 while damage can't be prevented), the floor value, and our life clamped at floor + potential + 1
  (whenever own death or a floor is live); plus, per damaging source on a type-protection deck, its EFFECTIVE damage
  (Emissary on Land -> 0). Scenario by scenario: store-before-Gisela / replay-after -> the halver count differs;
  Elderscale at 8 vs 20 -> clamp 10, lw 10 vs 12 (and 20 vs 8 likewise); Emissary Creature vs Land -> per-source ed
  2 vs 0; lifelock -> `lifechange::Snapshot` mask. Cross-game: the cache is emptied per game by default
  (`ManaCacheClearPerGame`, MTG_LEGACY_MANA_CACHE_ACROSS_GAMES=0) AND the key is complete, so a pooled worker cannot
  carry an entry across. Tier 2 is keyed by the same mk1 (+ context words). End-to-end tests added (`test_wildpair_b6b.cpp`
  section 1; non-source permanents placed after the sources so only the context can split the key).
* **BUG 2** (play_invariants `choose_card_type`) -- confirmed fixed by `20e7d3d9e`. Other enumerators checked: viewer
  `index.html` (SUBDECISIONS, modal list, panel, AUTO_RESOLVABLE), `audit_viewer_decisions.py` (param + manifest),
  DECISIONS.md all know it; `ref_review.py` / `verify_deck.py` / `cantrips_protocol_check.py` only mention
  `choose_color` in comments or a Manamorphose-specific check (no type enumeration); no other tool lists decision types.
* **RISK 3** (other decks' stamps) -> `7b7b027cc`. New bit `deck_has_opp_damage_replacement` (same byte, sizeof
  unchanged) gates the two combat loops (Combat.cpp) and both attack projections (PendingAttackDamageImpl,
  CollectAttackingManaSources): a doubler, or a halver/floor + a control gift (Donate's `donate_own_permanent`, the
  upkeep exchange). `deck_has_damage_replacement` (own-side sites + the funnel) now needs the halver/floor to be able to
  APPLY: a routed damage-to-us source (non-payment `tap_self_damage`, or a damage-event arming card) or a gift.
  Elderscale's `damage_life_floor` counts as a life-total reader (`deck_reads_life_total`, hence `deck_life_inert`) only
  with a damage-to-us source -- necessary for correctness only there (the floor reads life only at a damage event to us).
  Shared helper `DamageReplacementTraitsOf` (GoldFishRunner.cpp). Result: **Stompy Surprise stamps all three exactly as
  before Wild Pair** (byte- and cost-identical combat/projection/payer/prepay); Wild Pair: both bits + reads-life (Tomb,
  Gisela, Griselbrand). Elderscale's bracket note updated (NIT 9).
  **Remaining other-deck changes for the CPU-phase smoke classification** (all Wild Pair batches):
  (a) B3 cast provenance: free-walk casts (cascade, ripple, Cyclone, Bridge, Scepter) and graveyard / replicate-copy casts
  stamp `cast_from_hand=false` -> Apex of Power's float off a cascaded/rippled Apex, the rollout's rebound exile off a
  cascade (lockstep fix), `CardOrigins.h`'s stack-entry fold for flashback / retrace / escape;
  (b) B5 lethal-tap refusal at life <= the source's damage on own-death unarmed decks: Landfall Elementals (Waterlogged
  Grove), Vampires (Voldaren Estate: never refused); mana-cache key relabel (same partition at ordinary life). [B6c: Blood
  Sun REMOVED from this list -- City of Brass is a triggered pain source, never refused, and a board of only triggered
  sources folds nothing into the cache key; see the B6c section's list for the current set];
  (c) Storage Lands: `Subterranean Hangar` (sideboard) now resolves in cards.json -- no stamp reads it found; include
  Storage Lands in the smoke scope;
  (d) Elderscale Wurm's behaviour identity changed (new `damage_life_floor` param) -- any fingerprint keyed on card params
  (Stompy's keep table / value sidecar parity) may read changed though play is identical;
  (e) B4: Ashen Rider's `etb_exile_target_permanent` / `dies_exile_target_permanent` join the permanent-removal predicate
  beside `cast_trigger_destroy_target_permanents` in GoldFishRunner (inert unless a deck holds Ashen Rider).
* **RISK 4** (USER-owned defaults) -- no code. Surfaced again: `StorageActivationAmount = PlanExact` for Wild Pair and
  `MTG_WILDPAIR_M2` default ON (PROVISIONAL), plus PROVISIONAL 20 (cast order).
* **RISK 5** (Griselbrand repeat in the restricted M2) -- VERIFIED by reading, no code change: `EnumerateM2PlansBody` runs
  `AppendBreakpointVariants` with the same site mask and gating as main 1; `PlanOpensBreakpoint` marks site 10 for every
  `PayLifeDraw` plan regardless of phase, so the continuation is fanned (k ranks + the empty arm), not `cands.front()`;
  the restricted-menu filter (`RestrictedSecondMainAdmits`) admits everything and is re-read per state (a continuation
  whose state no longer opens the phase is unfiltered); a drawn land is playable (`M2DropLive`: `Main2DropEnabled()` is
  constant true; `HeldLandBarredFromMain2` bars only lands held since main 1). Scenarios (not run):
  `test/scenarios/wildpair_griselbrand_m2_repeat_after_land_and_spell.json` (main 1 at 8 life, T6 kill needs two
  activations + both Horrors) and `wildpair_griselbrand_m2_frame_repeat_activation.json` (the post-combat frame at 15:
  activate, Swamp, Horror, activate again, Horror) -> `5ff4676cd`.
* **B6a open item** (a `MayDeferToPostCombat` tail) -- NOT REACHABLE: only `KeepManaProvider` defers; `WildPairProvider`
  derives from DeckProvider (Generic's false); no KeepMana-routed deck holds Wild Pair / Dreadnought / Ashen Rider / Serra's
  Emissary, so their deck bits are clear wherever a tail exists. Guard added (census kind 11 "deferred-tail-events", must
  be 0) in `SplitPostCombatTail`; if a deck ever holds both, probing the tail (or keeping that action in the head) is the
  fix, and the provider's timing rule is the USER's -- surface it. -> `8f806549c`.
* **NIT 6** (CanAttack() lacks Rhonas) -> `8f806549c`: `CanAttackWithRestriction` (SpellEffects.h) read by KeepModel's ready count and
  ReadyAttackPower; only an AttackRestricted card pays more than one bit test (every other deck byte-identical).
* **NIT 7** (pre-tap annotation) -- already fixed by B5 (ManaPayment.cpp reads `ReplacePlayerDamage` / `PainForTap(state,..)`).
* **NIT 8** (stamp-diff printer) -> the six Wild Pair bits are printed. **NIT 9** -> cards.json note. **NIT 10** (Hunted
  Phantasm Goblins uncoloured) -- SKIPPED: pre-existing, Phantasm is not in this list, and nothing reads an opponent
  token's colour in a goldfish.
* Tests (written, syntax-checked, NOT run): `test/unit/test_wildpair_b6b.cpp` (registered in CMakeLists.txt);
  `test_wildpair_b2.cpp`'s Stompy stamp expectation flipped to CLEAR (+ the opp bit for Wild Pair).

## 2d review fixes (B6c, 2026-12-25) -- findings of `wildpair-research/review_round2.md`
* **BUG 1** (Garruk emblem fallback) -> `bf2ebdad9`. `ResolveCreatureCastTutorEmblem` again reads
  `(pin >= 0 && pin < kLandSearchPinMask) ? pin : 0`: an Indrik pin with no Indrik in the library takes the FRONT, not
  the last name (B6a had widened it to the Wild Pair copy's `pin >= 0 ? pin : 0`). Test in `test_greenstompy_garruk.cpp`.
  Audit of the whole B6a diff (`68f5caf83..4bee1461a`) for other shared edits that move another deck: none. Everything
  else is gated on a Wild Pair param / deck bit or is a no-op on default arguments (the scope depth counter,
  `only_numbers = nullptr`, the champion-block gating -- identical for Prophets decks --, the Rider snapshot, the sac-power
  helpers only the Dreadnought reaches, `WildPairProvider` only).
* **RISK 2** (a pin-less continuation read the outer plan's champion list) -> `a311ce216`. `ContPinsFreshChampionScope`
  (Wild Pair / sac-power / enter-dies deck bits) makes `ContPinScope` open its own champion scope with no pins, in both
  worlds (the rollout's `ContPinFrame` and the executor's three continuation appliers via `ContPinScopeWanted`); the
  probe already ran each continuation in a fresh scope, so probe and real now agree. Scenario
  `test/scenarios/wildpair_griselbrand_draws_horror_under_wild_pair.json` (Griselbrand draws Horror under Wild Pair, the
  fetch of Elderscale inside the continuation; not run). The same "unset field leaves the outer pin" shape exists for
  PROPHETS decks (pre-existing; fixing it would move Merfolk play) -- left as is and surfaced to the USER.
* **RISK 3** (probe fidelity) -> `4c16358b9`. (a) `MTG_WILDPAIR_PROBE_VERIFY=1` (diagnostic, default off): every probed
  leaf carries its expected event sequence after `kChampionExpectMark`; the real resolution compares kind + option count
  per event (match / mismatch / extra / short / skipped-plan-had-a-choice), split by world, printed with the census. (b)
  each probe is charged to the decision budget (new unit site `kChampProbe`, census column `u_champ_probe`;
  `MTG_WILDPAIR_PROBE_CHARGE`, default ON -- a re-price, inert at unlimited budget) and the fan polls the budget every 64
  probes (the RFX fan precedent); a sound identity skip `WildPairPlanMayChoose` runs no probe for a plan whose entries
  can raise no choice (no Wild Pair-live creature cast with a candidate of its printed total, no entering
  Dreadnought / Rider / Emissary) -- the plan is the axis output unchanged. Verify mode probes skipped plans too and
  counts an unsound skip. (c) comment: `ApplyPlanDirect`'s defaulted arguments are resolution-identical (output channels;
  the breakpoint capture carries `pin_champion_cursor`).
* **RISK 3 follow-up (2026-12-25, CPU phase): the verify had been a VACUOUS PASS, and the census vanished under --batch.**
  Measured at `3411f2311`: one game (`--seed 700005 --game-index 5 --depth 5 --budget-ms 20`) printed probes=103560
  leaves=63171 beside verify match=0 and every other verify counter 0 in both worlds -- it compared nothing; and a
  12-game `--batch` printed the verify line but none of the three census lines. Two threading defects, both in the
  diagnostics only:
  (1) `g_champion_expect_hook` was `thread_local`. The static-init `wildpaircensus::Installer` armed it on the MAIN
  thread only; every game runs on a runner worker thread (GoldFishRunner, `--batch`), where it stayed null, so
  `ConsumeChampionStreamPin` never reported. (The RISK 3a unit test arms and runs on one thread, so it could not see it.)
  (2) `champprobe::Scope` silenced the census and verify hooks by SAVING, NULLING and RESTORING the process-wide
  `g_wildpair_unpinned_hook`. Across two batch workers that races: A saves Note and nulls, B saves null, A restores
  Note, B restores null -- the hook stays null for good (the Installer's destructor then returns before printing), and
  meanwhile any probe on one thread silenced the census on every other thread.
  Fix: the verify hook is process-wide (armed once at static init, read-only after), and a probe silences both hooks
  per thread through a thread-local counter `g_wildpair_probe_silence` (the census `Note`, the `count_skips` test and the
  two verify call sites check it); the probe no longer writes either shared pointer. New unit tests in
  `test_wildpair_b6c.cpp`: the verify hook armed on one thread reports an event resolved on another; two concurrent
  probe-and-fans never disarm the census hook. Play: flags OFF, the 12-game manifest (seeds 700000-700011, b20, max 8
  turns) is byte-identical before / after (12/12 digests); with the census or the verify ON its digests are identical
  too (the suffix did not move tie order on these games).
  Real numbers after the fix, the same 12-game batch, `MTG_WILDPAIR_PROBE_VERIFY=1 MTG_WILDPAIR_AXIS_STATS=1`:
  scored applies match=162565, option-or-kind-mismatch=0, extra-event=0, short=0, skip-event-had-choice=0; real
  resolution all 0 (match=0 -- see below); probes-skipped=0 skip-unsound=0. Census: every searched-frame exhausted=0;
  unlisted fetch=1992 sacrifice-set=2186 rider-target=0 emissary-type=292; playout=139624 outside-window=8477 real=17;
  probes=1050257 leaves=165386, out-of-sequence / unprobed / live-total-drift / menu-truncated / deferred-tail all 0.
  **Real-resolution match=0 is not a hook failure:** the executor installs the chosen plan's pins
  (`AIEngine.cpp` `_spc_exec`) with `g_real_resolution` true, so a chosen non-root leaf would report there. `real=17`
  counts the real choice events read with NO list, i.e. from the unpinned root (all-front) plan, which carries no
  suffix by design. On these games the search never committed a non-front leaf (ties keep the root, which is first).
  A further 36 games (seeds 700012-700047, same flags) agree: scored applies match=547067, every mismatch / extra /
  short / skip counter 0; real resolution all 0 again with census real=35; probes=3593287 leaves=2570646; every census
  must-be-0 counter 0 (unlisted fetch=5573 sacrifice-set=2301 rider-target=0 emissary-type=282). So across 48 games the
  real-resolution half of the verify has still never been EXERCISED (52 real choice events, all off the root plan); it
  becomes informative only on a game whose search commits a non-front fetch / sacrifice set / type. Open item for the
  CPU phase: find such a game (a `--game-log-dir` run, a Wild Pair fetch that is not the provider's front or a decline)
  and confirm world 1 counts on it.
  **probes-skipped=0 with the verify OFF too** (census-only run: probes=1050257, the same as under the verify, so the
  skip saved nothing). Not a broken skip: on THIS list it is structurally near-dead. It can only fire for a creature cast
  under a live Wild Pair whose printed total has NO same-total name left in the library (any candidate is already a
  choice: fetch or decline), and an entering Dreadnought / Rider / Emissary always probes. The list's totals are 14
  (Griselbrand, Iona, 4 Hunted Horror, Serra's Emissary, Elderscale Wurm: 8 cards), 10 (Gisela, 2 Ashen Rider, 4 Rhonas,
  Arbiter: 8 cards) and 24 (4 Dreadnought, which enter and so always probe), so a total runs dry only after all its
  library partners are gone -- not within
  eight goldfish turns on these seeds. The RISK 3b unit test still exercises the skip (probes-skipped +1, no probe).
* **RISK 4** (Wild Pair-first cast order vs the B5 prepay decline) -> `5d9f55ed4`. The decline is NARROWED
  (`DamageTimingDeclinesPrepay`): only when an untapped source of ours hurts now AND a plan entry can change that damage
  (a halver / floor / type-protection creature cast, Vial'd, graveyard-cast, or a library creature of a Wild Pair-live
  creature cast's printed total that is one). The reviewer's case (no total-14 damage changer in the library) keeps the
  joint prepay. A declined line of two or more held casts binds the line-keep rung in FULL mode at every bind site
  (`LineKeepBound(state, ..)`: both apply worlds, the three rollout walks, the continuation seeds, main setup), so the
  per-cast payer never strands a later cast the joint allocation would have paid. This is the mana solver's fix, no
  search branch. The decline is now counted (`PP_DMG_TIMING`, NIT 7). Tests: the predicate cases and the reviewer's
  board (Tomb, 2 Swamps, 2 Forests, Lotus Bloom; Wild Pair then Hunted Horror) paid per cast under the bound.
  DECISION TAKEN (surfaced): FULL mode on declined lines even with `MTG_LINE_KEEP_ALL` off (USER-owned, OFF) -- the
  precedent is `MTG_LINE_KEEP_ROCK` (FULL on the lines the joint prepay declines with PP_PRODUCER).
* **RISK 5** (lethal refusal of a triggered pain source) -> `42b696ee9`. `ManaTapRefusable` excludes
  `tap_self_damage_is_trigger` (City of Brass: its ping is ordered with the spell's cast triggers, CR 603.3b, so a winning
  cast trigger could resolve first). With NIT 6, `UntappedTapDamagePotential` sums `EffectiveTapSelfDamage`;
  `PaymentLethalTapPossible` and the mana-cache context's life word need a refusable source; `ScanHoldSupply` drops only
  refusable sources in the lethal zone. Blood Sun returns to its pre-Wild Pair behaviour.
* **NITs**: 6 -> `42b696ee9`; 7 -> `5d9f55ed4`; 9 (sac-power menu keys computed once, same permutation), 11 (scenario
  comment: seven cards drawn), 12 (`DamageReplacementTraitsOf` comment: routed sites only, a future funnel site must add
  its param) -> `7d17c4c3d`. SKIPPED with reason, disclosed in code: 8 (`TapSelfDamageNow` prices at the current life --
  order only, errs toward "hurts", realised damage exact; a running-life price would thread through the greedy's sort
  and the backtracker's node loop), 10 (Rider snapshot keyed by `m_number` -- unreachable with this list).
* **Other-deck changes for the CPU-phase smoke classification -- CURRENT LIST (supersedes B5/B6b's)**:
  (a) B3 cast provenance (free-walk / graveyard / copy casts stamp `cast_from_hand=false`): Apex of Power, cascade /
  ripple / Cyclone / Bridge / Scepter decks, flashback / retrace / escape decks;
  (b) B5 lethal-tap refusal at life <= the source's damage on own-death unarmed decks with a REFUSABLE damaging source:
  Landfall Elementals (Waterlogged Grove), Vampires (Voldaren Estate: never refused, so expect byte-identity). Blood Sun:
  expected byte-identical again (B6c RISK 5);
  (c) Storage Lands (Subterranean Hangar resolves) -- include in smoke scope;
  (d) Elderscale Wurm's behaviour identity (Stompy fingerprints may read changed, play identical);
  (e) B4 Ashen Rider removal predicate (inert without Ashen Rider);
  (f) B6c BUG 1: Garruk-emblem decks (GreenStompy / StompySurprise) return to their pre-B6a emblem fallback -- expect
  byte-identity with the pre-Wild Pair tree there;
  (g) B6c: new unit site / census column `champ_probe` (census output shape changes for every deck; counts 0 off Wild
  Pair); RISK 2 / 3 / 4 play changes are Wild Pair-only (deck bits / stamps).

## USER rulings of 2026-12-26 (VERBATIM) and their status
Question numbers are those of the open-question list the parent gave the USER: Q4 = the four discard readings (entrant
priority Dreadnought > Hunted Horror > Rhonas; a storage land in hand counted as 2 mana; the multi-mana preference always on;
an expensive card castable next turn kept over spare mana). Q5 = the narrowed restricted post-combat main `MTG_WILDPAIR_M2`.
Q6 = the full draft cast order. Q7 = storage-land activation amount PlanExact. Q8 = FULL line-keep binding on lines whose joint
prepay is declined (Ancient Tomb damage timing) although `MTG_LINE_KEEP_ALL` is off.

USER, VERBATIM: "4. Yes, I would keep Dreadnought first as it is easiest to cast and still has 12 power. Probably keep Hunted
Horror over Rhonas unless the mana for Hunted Horror is a problem in the hand. Storage land in hand should count as a different
amount of mana depending on how far we are away from playing things. Late the storage land provides very little. I agree that
the preference applies always, but delays should be taken into account for cards like Lotus Bloom, Storage lands and even
depletion lands. Slower lands that produce more are not always better. 5. Let's see how much this costs. If it isn't expensive
then we'll leave it as-is. 6. That sounds fine, though we should also add activated abilities like Griselbrand's to the list as
well. 7. Yes, 8. Yes."

USER, VERBATIM (drafted-order rule, 2026-12-26, applies to EVERY order an agent drafts): "we should make the order full with one
item per line. I don't like unlisted orders because they act different based on hand order. Can you make that a rule for any
orders that are drafted?"

* **Q4 discard -> IMPLEMENTED** (amends `WildPairProvider::BucketShedOrder`, same flag `MTG_WILDPAIR_BUCKET_DISCARD`, default ON;
  tests `test/unit/test_wildpair_rulings1226.cpp` + updated `test_wildpair_discard.cpp`). Definitions in "Discard bucket policy"
  below ([12-26] items): Dreadnought first (unchanged); Hunted Horror over Rhonas unless Horror's BB is a problem (< 2 black by
  turn next + 2); every source valued at the hand's distance from its 6-mana turn (the delay model), so a storage land is worth
  0-3 by distance and a slow 2-mana land is not automatically better than an immediate 1-mana one.
* **Q5 M2 -> UNCHANGED, cost to be measured.** `MTG_WILDPAIR_M2` stays ON; the USER keeps it if it is not expensive. Measurement
  = CPU-phase work-list item 9 (ON vs `MTG_WILDPAIR_M2=0`, one pooled batch, per-game wall excl. bottoming, units, win-turn
  deltas).
* **Q6 cast order -> APPROVED; activations ADDED** (`WildPairProvider::ActivationOrderRank`, `MTG_WILDPAIR_ACT_ORDER` default ON):
  Sterling Grove's sacrifice, then Rhonas's pump, then Griselbrand's pay-7 draw LAST. The activation placement is a PROPOSAL
  for the USER (reasons in "Cast order"). Every item has its own rank (drafted-order rule); unit test asserts distinct explicit
  ranks for every nonland card of the decklist.
* **Q7 storage amount PlanExact -> USER 2026-12-26: Yes** (kept as implemented).
* **Q8 FULL line-keep on declined prepay -> USER 2026-12-26: Yes** (kept as implemented; its cost stays a CPU-phase
  measurement per the 2026-12-25 Q4 ruling).
* **Drafted-order rule -> APPLIED**: the cast order and activation order are one item per line with distinct ranks; the discard
  keep order's last tie-breaks are now a fixed per-card mana-source order and the card name, never hand order.
* **Commits / verification (2026-12-26):** `f9546a032` (implementation + tests + ledger), `991c55bf5` (Rhonas activation rank
  keyed on the {T}-less pump only -- a tap pump such as Kessig Wolf Run is off-list), `31a479baa` + this commit (ledger, M2
  first look). BUILT (lane, Release): Wild Pair unit tests 57/57 pass on `991c55bf5`; full unit suite on `f9546a032`
  5613/5614 (the one failure was the off-list probe fixed by `991c55bf5`). Nothing else run (no smoke / Stage 4 yet).

## USER rulings of 2026-12-25 (VERBATIM) and their status
* **Cast order (Q1):** "Yes, Wild Pair should go first, but you should create a full order for review." -> DONE `9fc98cc7e`
  (section "Cast order"), corrected `935fa50d5`. Follow-up, VERBATIM: "I think the cast order is primarily okay."
  -> the USER broadly APPROVED the draft order (2026-12-25); it ships as is.
* **Restricted post-combat main (Q2):** "Honestly those lines are not super common. The Dreadnought one does not increase the
  power of our creatures and the Griselbrand one is a bit suspect when we can already draw as much as we can now. You may end
  up pitching a lot of stuff for little to no value. That said, we'll have to play with it a bit. I don't want to dismiss this
  idea entirely, but figure out a way to make it cheaper." Addenda: "We could almost make main 2 only work, but there is
  Gisela and, to a lesser extent, Rhonas that need main 1 casts." and "I guess we could potentially restrict casts to Gisela
  and one big creature when Rhonas is missing it, but that is a bit messy." -> see "Post-combat main" section (item 2):
  gate NARROWED (Griselbrand only when combat created an activation), Dreadnought clause DELETED, main split designed not built.
* **Storage lands (Q3):** "Yes, but we should try to prevent the need to tap other storage lands or Lotus Blooms etc. even if
  that costs us additional counters. We should not pick a few counters from here a few from there." Follow-up: "I think it
  might already work this way, I'm just giving you precautions." -> CHECKED, one gap found and fixed:
  * **Lotus Bloom: already as asked.** It is an on-demand source (`deck_has_ondemand_sac`): the payer pays ordinarily first,
    storage lands included, and cracks a Bloom only when that fails (ManaPayment.cpp on-demand steps; the one exception is
    the "a named later cast needs the Bloom's colour" trial).
  * **Two storage lands vs one: already as asked.** The shared selection key (`StorageSelectKey`, USER 2026-11-29) takes the
    FEWEST storage lands first, then the most counters retained.
  * **GAP (real, from the code):** that first term counts STORAGE lands only, and the per-cast refit (`StorageFitAfter`) runs
    only when the payment floated mana or burst two storage lands. So "one Hickory Woodlot / Peat Bog / Remote Farm
    depletion counter, or a Gemstone Mine / Tendo Ice Bridge mana counter, PLUS one storage counter" stood against a single
    storage land paying the whole bill -- and even scored better on next-turn concentration. That is "a few counters from
    here a few from there".
  * **FIX** (`MTG_WILDPAIR_STORAGE_FEWEST_BANKED`, default ON, USER-directed): new base hook
    `DecisionProvider::StorageFitCountsEveryBankedSource` (default false, byte-identical), `WildPairProvider` returns true:
    the refit's first term counts EVERY banked source tapped (storage with counters, depletion, mana/charge counters), and a
    payment that activated a storage land beside any other banked source is re-fit even with nothing floating. Test:
    `test_wildpair_rulings.cpp` (Hollow Trees 3 + Hickory Woodlot, bill {2}{G} -> Trees alone, Woodlot untouched).
  * **Not covered (disclosed):** (1) a payment that SACRIFICES a source (a depletion / mining land's LAST counter) is never
    refit -- the refit bails on any sacrifice, for every deck; (2) a payment that taps no storage land (e.g. two depletion
    lands) is not a storage activation and is untouched; (3) the line prepay ladder's STORAGE_FIT rungs (TurnSolver.cpp, a
    line's joint prepay) still spend depletion lands before any storage -- CPU-phase census item: count Wild Pair prepays
    that tap a depletion/charge land beside a storage land.
* **FULL line-keep on declined prepay (Q4):** "Sure, let's try it out. Hopefully the costs are not large. If they are then we
  can probably survive without for the time being." -> ADOPTED FOR TRIAL as implemented (B6c RISK 4). Its cost is a CPU-phase
  measurement; it may be dropped if expensive.
* **Wanderwine Prophets (Q5):** "I don't know what the issue is and would like an explanation, but if there is a bug then yes it
  should be fixed." then "Okay, let's fix it when we have time to do so." -> item 4, **FIXED** (one line,
  `ContPinsFreshChampionScope` in `src/ai/ContPinScope.h` now also covers `deck_has_prophets`; test in
  `test_wildpair_b6c.cpp`). **The explanation in plain words:** when the search plans a turn, a plan that casts Wanderwine
  Prophets carries a short list of "which Merfolk to champion" choices, one per Prophets it casts. Some plans stop mid-turn
  (after a draw, say) and continue with a second, separately searched piece of the turn. That second piece was searched
  with NO list, meaning "champion the first legal Merfolk". But when the whole turn was replayed, the second piece's
  Prophets read the FIRST piece's list instead: either a choice meant for a different Prophets, or, past the list's end,
  the code for "decline", so the Prophets was sacrificed instead of championing. So the search could pick a line because it
  looked good, and then play it differently and worse. The fix gives the second piece its own (empty) list, the same
  repair Wild Pair's own events already had. **Expected mover: Merfolk Turns only** (the one list with Prophets; it has no
  Well of Lost Dreams, the only other thing the change touches) -- it needs a Merfolk Turns A/B and a GT accept in the CPU
  phase.
* **Deferrals (Q6):**
  * (a) Iona: "Actually I disagree on Iona. I think we need to model her blocking the opponents cards of a particular colour. If
    that locks them fully, then it is a true lock." -> deferral 3 REVERSED. AMENDED, VERBATIM: "For Iona I don't think we
    need to search her colour. You can choose the best one against the opponent based on cards in their deck and call it a
    day. Anything else is clairvoyance and okay to skip." -> ONE provider pick from the opponent's DECKLIST composition (no
    search branch), and the free-turn lock treats the opponent's nonland hand cards of that colour as uncastable.
    **DONE** (no flag: a rules model the USER asked for, not a lever):
    * THE PICK `opponentdeck::OpponentCastBlockPickColor` (`OpponentDeck.h`): the colour with the most NONLAND copies in the
      dealt pool list (multicolour counts for each colour, colourless for none, ties W>U>B>R>G; 2HG sums both lists). A pure
      function of the decklist, so nothing is stored, searched or folded, and the hand is never read for it. Offline count
      over the 50-list pool: G 15, W 12, R 12, U 8, B 3.
    * THE LOCK (`FreeTurns.h` HeadLocked): `CountHandSidesUnderBlock(hand, OpponentCastBlockedMask(state))` -- under an Iona
      WE control a nonland of her colour does not count; a blocked spell//land MDFC counts as its land face. So an opponent
      with lands whose hand holds only her colour, and no creature, is LOCKED (a true lock).
    * THE REACH CERTIFICATE (`FreeTurnMayFollow`, MTG_FREE_TURN_REACH): a nonland of the picked colour is no longer evidence
      of "holds a nonland" whenever the deck HOLDS an Iona (new deck stamp `GameState::deck_has_opp_cast_color_block`, in
      padding -- sizeof guard re-checked by `-fsyntax-only`), on the battlefield or not: an Iona cast later this turn blocks
      it by the end of the opponent's turn. Sound (it only removes evidence); costs search where it stands down more.
    * Sire of Insanity / annihilator fairness checks skip a blocked card (inert for this list; correct for any future deck).
    * `DeckMayLockOpponent` lists the param (Wild Pair already had the trait via Ashen Rider). `DeckLockNeedsLandStrip`
      unchanged (Iona touches no hand or library).
    * Viewer: NOT asked (USER: not searched); an information play event names the pick when she enters.
    * NOT modelled (disclosed in the card note): scheduled opponent creature SPAWNS are not colour-filtered -- they are not
      cards of the list.
    * Other decks: every mask is 0 without an Iona, so byte-identical by construction.
    * Tests: `test/unit/test_wildpair_rulings.cpp` (pick maximal + WUBRG ties over all 50 lists, mask only with Iona,
      lock with/without Iona, a white card or a creature defeats it, certificate with/without the stamp, the trait).
  * (b) Wild Pair find-nothing: "I presume you meant that 'find nothing' is not offered to the search." -> VERIFIED IN CODE
    (2026-12-25), NO CHANGE: the presumption does not hold -- **the search DOES offer "find nothing"** on every Wild Pair
    trigger that has at least one candidate. `ResolveWildPairTriggers` (`SpellEffects.h` ~26469) consumes
    `ConsumeChampionStreamPin(uniq.size(), /*decline=*/!uniq.empty(), ...)` and a -2 pin means "declines to search" (nothing
    put, no shuffle); the champion probe-and-fan (`TurnSolver.cpp` AppendSubdecisionAxes ~121963) records that option and
    adds a -2 child plan (`if (o.decline && o.ranks > 0) codes.push_back(-2);`) beside one child per fetchable name. With no
    candidate the trigger is forced (nothing to find). Unpinned (beyond the horizon, the d0 runner) takes the provider's
    front fetch, never the decline. What IS human-only is the OTHER way of finding nothing -- "search, fail to find, then
    shuffle" (`kWildPairFailToFind` -> `WhiffShuffle`): it differs from the decline only by shuffling the library, which
    the search does not branch on (a shuffle's outcome would be read clairvoyantly). Deferral 7's wording is corrected below.
  * (c) Dreadnought: "Dreadnoughts should only sacrifice other Dreadnoughts off Wild Pair. It should be pruned in casting because
    it is literally strictly worse in Goldfish. (the creatures you sacrifice are at least 12 power)" -> provider prunes.
    **DONE** (`MTG_WILDPAIR_DREADNOUGHT_PRUNE`, default ON, USER-directed; autonomous play only, the viewer keeps both):
    (i) a Dreadnought cast from hand is offered only when a Dreadnought is in our library AND a Wild Pair is on our
    battlefield or in our hand (same-plan cast: Wild Pair ranks first) -- `WildPairProvider::CollectedActionAllowed`;
    (ii) the sacrifice menu is the ONE option "sacrifice the other Dreadnought that entered this turn" with no "sacrifice it"
    decline, or nothing (the Dreadnought sacrifices itself) when there is no fresh partner -- new base hook
    `DecisionProvider::PruneSacPowerMenu` (default: nothing pruned, byte-identical), read in `ResolveSacUnlessTotalPowerEtb`
    before the ordering. Trigger order checked: Wild Pair resolves first (the engine's fold), the fetched B's trigger
    sacrifices the cast A (forced), A's trigger finds A gone -> one 12/12 for {1}. An attack-ready Dreadnought from an earlier
    turn is never traded for a sick one. The idle pass is untouched (only Dreadnought casts are filtered). Tests:
    `test/unit/test_wildpair_rulings.cpp` (not built). This makes the item-2 Dreadnought post-combat clause dead (it existed
    to sacrifice attackers) -- item 2 deletes it.
  * (d) Ashen Rider: "We should actually prune Ashen Rider's trigger to one of the opponent's permanents as long as they have
    some. I suppose we should prioritize creatures, largest first, and then lands. We may be able to prune our side as well, but
    I think if we choose the opponent's permanents down to one option we will probaby be okay here in every case that can happen
    with this list." -> provider prune (supersedes deferral 12's order-only stance). **DONE** (`MTG_WILDPAIR_RIDER_PRUNE`,
    default ON, USER-directed; autonomous play only, the viewer keeps the full legal set): `WildPairProvider::
    CastTriggerTargetOrder` = the opponent's creatures largest first (effective power, then toughness), then its lands, then
    its other permanents, then our side in the base order; new base hook `DecisionProvider::ExileTargetTriggerOneOpponentPick`
    (default false, byte-identical) read in `FireExileTargetPermanentTrigger`: while the ordered front is an opponent
    permanent the event offers ONE option (the champion stream sees one rank, the chooser takes rank 0 even under a stale
    pin); with no legal opponent target our side stays searched in the base order (the USER's "We may be able to prune our
    side as well" -- not done). WHICH LAND: any -- the free-turn lock and the spawn land requirement read land PRESENCE only
    (`FreeTurns.h` HeadLocked / OpponentControlsLand), so the oldest is taken. Hunted Horror's pro-black Centaurs are never in
    the legal set (the Rider is white and black). Enter and dies triggers alike (one site). Tests in
    `test/unit/test_wildpair_rulings.cpp` (not built).
  * (e) Ancient Tomb ranking: "The Ancient Tomb thing is a bit of a headache if it is still there. I will ask another agent about
    that. For now you can leave it alone." -> untouched (deferral 19 stays as is).
  * (f) Every other listed deferral the USER did not object to is **SIGNED OFF (USER 2026-12-25, by not objecting when listed)**:
    1 (no response window before Wild Pair resolves), 2 (trigger order not shown to the human), 4 (Gisela noncombat sites),
    7 (find-nothing offered to the human; see (b)), 9 (a Dreadnought already gone sacrifices nothing), 10 (the 4096 cap),
    11 (human Dreadnought pick after clicking the Dreadnought), 14 (Emissary cast-timing), 15 (Emissary inert-type drop),
    17 (protection for you / the Emissary's blocking half), 18 (lethal coloured mode of painlands not refused). Superseded rather
    than signed off: 12 (Rider target order -> (d)); the Dreadnought menu (9/10/11 as they touch the menu -> (c)); 3 (Iona -> (a)).
* **Upkeep Enlightened Tutor / Sterling Grove (Q7):** "One thing I noticed is that we do need to consider the Enlightened
  Tutor + Sterling grove tutor in the upkeep." Follow-up: "We already have this option for other decks in my understanding."
  -> the EXISTING route already covers Wild Pair (generic boundary-crossing tutor axis; Anti-Lifegain / Creature Giving /
  Fluctuator / Enchanted Evening precedents); NO code change. See "Upkeep tutor window".
* **Ancient Tomb ranking (Q6e follow-up):** "The Ancient Tomb thing is a bit of a headache if it is still there. I will ask
  another agent about that. For now you can leave it alone." -> nothing done (deferral 19 stands).
* **Discard buckets:** no ruling yet; the proposal stands.

* **Discard buckets (5i, Q7 of the open list):** "we should keep 1 wild pair between hand and battlefield (duplicates are not worth it and tutors can take the place of a missing one) and often discard the expensive cards. We should keep mana sources with the idea to spend either 6 or more mana in one turn, but we also need to keep at least two critters to play after dropping Wild Pair, usually Dreadnought. Hunted Horror or Rhonas which get significant bonuses from Wild Pair being active. So if we have to trim mana slightly to fit those in hand we probably should."
  Addenda, VERBATIM: "In addition if mana is tight we should keep more multi mana sources to mitigate." -- "Naturally also trying our best to get the required colours, especially green and black." -- "Though we might be able to drop black if our sources do not include Hunted Horror."
  -> IMPLEMENTED `d3fa73d80` (syntax-checked only) as `WildPairProvider::CleanupDiscardCandidates`, `MTG_WILDPAIR_BUCKET_DISCARD`
  DEFAULT ON (USER-directed); see section "Discard bucket policy -- IMPLEMENTED". The 5i proposal is SUPERSEDED.

## Post-combat main (item 2, USER Q2 2026-12-25) -- made cheaper; the shape stays a USER decision
What changed (`WildPairSecondMainLive`, `DecisionProviders.cpp`; `MTG_WILDPAIR_M2`, default ON, PROVISIONAL):
* **Griselbrand clause NARROWED.** Main 2 opens only when COMBAT CREATED a pay-7 activation: Griselbrand's activation is live,
  the library is not empty, and floor((life - 1) / 7) -- the activations our life pays for under our own death -- is higher
  now than at the first combat's start. Why this is the right cut (your "a bit suspect when we can already draw as much as we
  can now"): with no new activation, every draw main 2 could make, main 1 could make with the same life, and drawing before
  combat weakly dominates (same cards, known earlier, all main-1 options still open), so the phase only repeated main 1. With a
  new one (lifelink 7, or 14 with Gisela), "draw, attack, draw again" exists only with this phase. Needs a combat-start life
  snapshot: new `GameState::life_at_combat` (in padding, sizeof unchanged), stamped beside the post-combat markers ONLY on a
  Wild Pair deck, reset at both turn starts, folded value-gated in the dominance key, the provider signature vector and the
  transposition key (every other deck keeps its exact keys). An unstamped -1 keeps the old reading (open while live).
* **Dreadnought clause DELETED.** It opened main 2 to sacrifice creatures that had just attacked; your ruling (c) leaves the
  Dreadnought's sacrifice menu as the fresh partner only, so it was dead.
* **Main split ("main 2 by default, main 1 only for Gisela / Rhonas") -- designed, NOT built.** Expressible with existing hooks
  (the Martyr/Stuffy shape: `CollectedActionAllowed(is_pre_combat)` + a provider entry in `GoldFishRunner::DeckUsesSecondMain`
  behind one env + heurarm reader). Main 1 would admit: Gisela; a power-4+ creature while a Rhonas that could attack has no
  other power-4 partner; Rhonas while we control an attacker (its pump is +2/+0 and TRAMPLE, not haste); Wild Pair and a
  total-10 creature while Gisela is in the library. Everything else in main 2; land and activations stay in main 1. Not built
  because it is not cheaper: a full main 2 every turn makes each main-1 plan pay an in-search main-2 solve (cost >= the
  single-main shape, the 1.6-4x the base note quotes), and it is lossy in contrived chains (Arbiter / Emissary life -> an extra
  pre-combat Griselbrand draw -> Gisela). "One big creature" is plan-level and not expressible per action. Recommendation:
  keep the narrowed gate; build the split as a default-OFF A/B arm only if the CPU-phase cost of the gate is still a problem.
  **USER decision** (main 1 vs main 2 is yours): keep the narrowed restricted main 2 ON (current default), or turn it off.
* Tests updated: `test_wildpair_b2.cpp` (life-at-combat cases), `test_wildpair_b3.cpp` (the deleted clause never opens).
  Scenarios `wildpair_griselbrand_m2_*` still hold (the twin's combat lifelink raises the count; the frame starts unstamped).

## Upkeep tutor window (USER Q7, 2026-12-25) -- ALREADY LIVE for this deck, no code change
USER, VERBATIM: "One thing I noticed is that we do need to consider the Enlightened Tutor + Sterling grove tutor in the upkeep."
and "We already have this option for other decks in my understanding." -- correct: the route exists, is generic (keyed on card
params, not on a deck or a provider), and Wild Pair already takes it. Traced in code:
* **The search (the route reused):** the turn-boundary crossing's TUTOR axis (`TurnSolver.cpp` ~140207, the `tutor_` digit of
  the boundary fan). At every crossing into our next turn it opens when the active player holds an INSTANT with `tutor_to_top`
  (Enlightened Tutor) or controls a permanent with an `activated_tutor` + `sac_tutor_top_cost` (Sterling Grove). Its menu is
  `GameEngine::UpkeepTutorOptions` (`GameEngine.cpp` 749): option 0 = HOLD (do nothing -- always present), then one option per
  (payable source, target) -- every name the provider's candidate rule returns (`WildPairProvider::TutorCandidates` passes
  both to the Generic rule: its Wild Pair branch keys on `tutor_exact_total_pt`, which they do not set). Payability is the mana
  solver's (`TapForCostShared`), at the upkeep state after untap and the upkeep triggers -- no mana branching. The chosen rank
  rides `Plan::upkeep_tutor_choice` -> `scripted_upkeep_tutor` (`TurnSolver.cpp` ~168556), and the next upkeep casts / activates
  it before the draw (`GameEngine.cpp` ~1400; the rollout twin `TurnSolver.cpp` ~97273), so the tutored card is THAT turn's draw.
  Off the crossing (beyond the horizon, the d0 runner) the playout takes option 0, the hold -- the permitted greedy.
* **Decks already on it (precedents):** Enlightened Tutor -- Anti-Lifegain, Creature Giving, Fluctuator (same crossing axis);
  Sterling Grove -- Enchanted Evening (the axis's battlefield half was added for it, `d1eba42f6`). Triple Triad's Enlightened /
  Worldly Tutor take the OWNED-STACK upkeep host instead (`CollectUpkeepResponses`), which this deck does not arm (it stamps
  no `stack_rules_observable` / `triad_rules_observable` trait -- checked against `GoldFishRunner.cpp` ~1803).
* **Human play:** the viewer's upkeep prompt (`GameEngine.cpp` ~1323, `g_play_tutor_chooser`: "<card> (upkeep cast)" /
  "Sterling Grove (upkeep activation)", default hold) -- already wired.
* **Main-phase use stays** (an ordinary cast / activation; the cast order ranks them last because a later Wild Pair fetch
  shuffles the library -- the upkeep window is exactly where that shuffle cannot follow, which is why it matters most).
* **Nothing changed in code.** CPU phase: confirm in one Wild Pair batch that upkeep tutor picks occur (the `upktutor` plan
  diff label / a trace), and add the upkeep prompt to the Stage 5h viewer surface check.

## Cast order -- APPROVED (USER 2026-12-25 / 2026-12-26) + activation order (PROPOSAL, 2026-12-26)
USER, verbatim: "Yes, Wild Pair should go first, but you should create a full order for review." -> "I think the cast order is
primarily okay." -> (2026-12-26) "That sounds fine, though we should also add activated abilities like Griselbrand's to the list
as well." Drafted-order rule (2026-12-26): "we should make the order full with one item per line. I don't like unlisted orders
because they act different based on hand order. Can you make that a rule for any orders that are drafted?"
Implemented as `WildPairProvider::CastOrderRank` (`DecisionProviders.cpp`, one comment per rank), total and tie-free
(`CastOrderTotalByName` on for off-list ties), with `CastOrderTierName` labels for `mtg <deck> --cast-order-report`, and
`WildPairProvider::ActivationOrderRank` for the activations (`MTG_WILDPAIR_ACT_ORDER`, default ON; =0 -> no opinion).
Lower = earlier. Engine facts the reasons rest on (checked in code): a plan's ACTIVATIONS run in a trailing pass after all its
casts (`TurnSolver::OrderTrailingActivations`, search and executor alike), so the cast ranks cannot place them -- the activation
ranks order them against each other; Wild Pair's fetch SHUFFLES the library (`ResolveWildPairTriggers` -> `ShuffleAfterSearch`);
Lotus Bloom's suspend is a special action outside the cast sort; Ancient Tomb is our only damage source; storage lands, Lotus
Bloom's crack, Gemstone Mine and Tendo Ice Bridge are MANA abilities (the mana solver's; a storage land banks by the idle-turn
rule, never an activation), so they are not in either order.

**THE FULL ORDER, one item per line (every nonland card of the list and every non-mana activation; no shared rank):**

| Rank | Item | Reason |
|---:|---|---|
| 0 | Lotus Bloom (suspend) | Costs nothing and touches no other card; declared so the order is complete. |
| 10 | Wild Pair | Before every creature (USER); each "you may search" trigger it adds can be declined, and the decline is searched. |
| 20 | Phyrexian Dreadnought | First creature, so its sacrifice menu never holds a fresh (sick) body; its {1} loses nothing to the reducers. |
| 30 | Gisela, Blade of Goldnight | First damage reducer: her halving of later Ancient Tomb damage is unconditional. |
| 40 | Serra's Emissary | Second reducer: prevents all Tomb damage only if Land is chosen (the choice is searched). |
| 50 | Elderscale Wurm | Last reducer: its floor of 7 binds only at low life. |
| 60 | Hunted Horror | Order-neutral (the draft's old reason was false: pro-black Centaurs are no Ashen Rider target); fixed before Rhonas to keep the order total. |
| 70 | Rhonas the Indomitable | Order-neutral (its pump is an activation, after every cast); fixed after Horror, before Rider. |
| 80 | Ashen Rider | Order-neutral (its target set is the board at entry); fixed after Rhonas. |
| 90 | Griselbrand | Order-neutral for his draw (an activation); placed with the late bodies. |
| 100 | Iona, Shield of Emeria | Inert in a goldfish; before Arbiter so Arbiter's reset absorbs any Tomb damage of her cast. |
| 110 | Arbiter of Knollridge | Last creature: its reset to the highest life comes after this turn's Tomb damage. |
| 120 | Enlightened Tutor | After every creature: any Wild Pair fetch after it would shuffle its card away. |
| 130 | Sterling Grove (cast) | Its shroud is inert; the cast has no order dependency. |
| 1010 | Sterling Grove's sacrifice (activation) | First activation: Griselbrand's draw later in the pass then draws the card it put on top (this turn, not next). |
| 1020 | Rhonas's {2}{G} pump (activation) | Touches no library or hand; before the draw so the draw stays last (vs the Grove order-neutral, fixed after it). |
| 1030 | Griselbrand's pay 7 life: draw seven (activation) | LAST: the seven cards arm the hand-entry breakpoint, so every other commitment of the plan is settled first, and it draws what the Grove put on top. |

Not list items (screening arms only, never reached by this list): an off-list cast lands at 5 (mana accelerant), 105 (creature)
or 200 + generic rank, ties by name; an off-list activation at 1025 (after the pump, before Griselbrand's draw).
Unit tests: `test_wildpair_b6a.cpp` (strictly increasing cast ranks) and `test_wildpair_rulings1226.cpp` (every nonland card of
the decklist parsed from `Wild Pair.cod` has its own explicit, non-off-list rank; the activation order and its distinct ranks).

**Activation placement -- PROPOSAL for the USER (2026-12-26).** Grove before Griselbrand is a dominance (the tutored card is
drawn now rather than next turn). Draw LAST is the Snow tap-draw shape (the breakpoint the draw arms then follows every other
decision of the plan). Pump-vs-draw is order-neutral except for Ancient Tomb life timing: a Tomb tap paying the pump before the
draw lowers the life the 7 is paid from (the suicide fold can then refuse the draw); after the draw the mana solver's own-death
guard refuses a lethal tap. Which sources pay is the mana solver's call, and whether to pump or draw at all stays searched. The
alternative the USER may prefer: Griselbrand's draw before the pump (seven cards seen before {2}{G} is committed) -- not chosen
because the plan's pump is already fixed by the time the trailing pass runs, so seeing the cards first buys nothing in the same
plan; the continuation after the breakpoint can pump again either way (no {T}).

**Where the code changed the parent's starting draft (and why):**
* **Enlightened Tutor 2 -> 120, Sterling Grove 3 -> 130.** The draft said "sets the top before anything draws". But the only
  draw a plan holds is Griselbrand's activation, which runs after every cast at any rank. Meanwhile, every Wild Pair fetch
  cast after the Tutor shuffles the library and buries its card. So late is the safe spot, which is also where the
  generic order already put them.
* **Arbiter 6 -> 110 (last creature).** The draft said "raise life before Griselbrand pays". The pay-7 is an activation
  after all casts, so any rank already does that. Late is better because the reset then also absorbs this turn's Tomb
  damage.
* **Dreadnought 7 -> 20 (before the reducers).** This is the draft's own reason ("its sacrifice menu does not hold
  Horror 7 + Rhonas 5") carried to its end: freshly cast reducers do not belong in that menu either, and the {1}
  rarely needs the Tomb.
* **Hunted Horror -> Rhonas -> Ashen Rider keep the draft's places, but its reason is false** (pro-black Centaurs cannot be
  targeted by the white-and-black Rider). The three are order-neutral; the USER may reorder them freely.
* Every other relative position is the draft's.
* **No `CastOrderRankLatest` ranges.** The only consumer is breakpoint condemnation, which this deck does not opt into,
  so a range would be inert. A good candidate if that ever changes is Enlightened Tutor on a turn with no Wild Pair live,
  where any slot is legitimate.

## Discard bucket policy -- IMPLEMENTED (USER ruling 2026-12-25 + three addenda; AMENDED per the USER's Q4 ruling 2026-12-26)
**[12-26] AMENDMENTS (USER Q4, VERBATIM in "USER rulings of 2026-12-26"; code `BucketShedOrder` + helpers `WpSourceYieldAt`,
`WpHandManaAt`, `WpHorizon`, `WpHorrorProblem`, `WpManaSourceKeepRankOf`; tests `test_wildpair_rulings1226.cpp`):**
* **(a) Dreadnought first** -- unchanged (entrant order Dreadnought > Hunted Horror > Rhonas, distinct names first).
* **(b) Hunted Horror over Rhonas unless Horror's mana is "a problem in the hand".** DEFINITION: the black mana the board +
  hand can make by turn next + 2 is below 2 (Horror's {B}{B}). Board: every source that can make black at its burst then (a
  storage land its counters + 1 if untapped now + 2 idle turns; a depletion land 2; Gemstone / Tendo 1; a suspended Lotus Bloom
  that has arrived 3). Hand: every source that can make black at its OWN delay as if dropped next turn (Peat Bog 2,
  Subterranean Hangar 1, Gemstone / Tendo 1, Lotus Bloom 0). Any-colour sources count. When it is a problem AND Rhonas's {G}
  is there (green by next + 2 >= 1), Rhonas ranks over Horror; with both colours missing the default order stands.
  Examples: Peat Bog in hand -> no problem; only a Gemstone Mine -> problem; Gemstone + Tendo -> no problem; only a Hangar ->
  problem (1 by next + 2); a Peat Bog on the battlefield -> no problem.
* **(c)+(d) THE DELAY MODEL -- mana available by turn N, not raw output.** Each hand source gives, t turns after it is dropped:
  untapped land (Ancient Tomb 2, Gemstone Mine 1, Tendo 1) its amount at once; enters-tapped depletion land 0 at t = 0, then 2;
  storage land max(0, t - 1) (enters tapped; the engine banks one counter per idle turn); Lotus Bloom from hand 3 only from
  t = 3 (suspend 3). The hand's DISTANCE `kstar` = the first k (turns after next turn, 0..4) at which board + hand reach the
  6-mana turn, one land drop per turn from next turn, scheduled optimally (storage first, then tapped, then untapped -- an
  exchange argument; best over the class counts); 4 ("several turns out") when never within it. Every source is then ranked
  by its yield at `kstar` (as if dropped next turn), then at `kstar + 1`, then eventually (t = 4); the QUOTA counts the
  scheduled hand mana at `kstar` plus the board at `kstar`. So a storage land is worth up to 3 when the plays are far and 0
  when they are next turn ("late the storage land provides very little"), and an untapped 1-mana land beats an enters-tapped
  2-mana land when the 6-mana turn is next turn ("slower lands that produce more are not always better"). Colour coverage
  still counts each source's EVENTUAL yield (whether this hand can ever make the pip). The multi-mana preference is this
  yield key, always. "Castable next turn" for an expensive card now uses next turn's mana (board at k = 0 + the best hand
  land's yield at t = 0, so a tapped land adds nothing).
* **Drafted-order rule:** no tie falls to hand order -- the mana pick ends on a fixed per-card keep order (Lotus Bloom, Hickory
  Woodlot, Peat Bog, Remote Farm, Ancient Tomb, Rushwood Grove, Subterranean Hangar, Hollow Trees, Gemstone Mine, Tendo Ice
  Bridge; off-list after, by name), then the name; off-list cards and no-mana lands shed by name. Entrants (Dreadnought >
  Horror > Rhonas, swapped per (b)), tutors (Enlightened Tutor before Sterling Grove) and the expensive order (Arbiter, Iona,
  Serra's Emissary, Elderscale Wurm, Ashen Rider, Gisela, Griselbrand) were already distinct per card.
* Test moves in `test_wildpair_discard.cpp` (each re-derived by hand in its comments): the three-entrant case (kstar 2:
  Rushwood worth 1 -> sheds right after the 1-mana lands, before the extra Rhonas) and the expensive case (kstar 0: the tapped
  Woodlot sheds before Gemstone / Tendo).

The 2026-12-25 text below stands where the amendments do not replace it (the "hand storage land 2" AGENT READING and the
raw-yield key are REPLACED by the delay model).

USER ruling, VERBATIM: "we should keep 1 wild pair between hand and battlefield (duplicates are not worth it and tutors can take the place of a missing one) and often discard the expensive cards. We should keep mana sources with the idea to spend either 6 or more mana in one turn, but we also need to keep at least two critters to play after dropping Wild Pair, usually Dreadnought. Hunted Horror or Rhonas which get significant bonuses from Wild Pair being active. So if we have to trim mana slightly to fit those in hand we probably should."
Addenda, VERBATIM: (1) "In addition if mana is tight we should keep more multi mana sources to mitigate." (2) "Naturally also trying our best to get the required colours, especially green and black." (3) "Though we might be able to drop black if our sources do not include Hunted Horror."
Code: `WildPairProvider::BucketShedOrder` / `CleanupDiscardCandidates` (src/ai/DecisionProviders.cpp, after the Storage Lands
buckets, so it reuses `SlLandYield`), flag `MTG_WILDPAIR_BUCKET_DISCARD` (heurarm `WILDPAIR_BUCKET_DISCARD`, per-job, so the
A/B vs generic pools in ONE batch), DEFAULT ON (USER-directed), =0 -> the generic max-MV ranking. ONE index per consultation
through `CleanupDiscardRankingWithOrder` (5i rule 5); `CleanupDiscardShedStable()` is false while on (the quotas read the
hand). Tests: `test/unit/test_wildpair_discard.cpp` (7 cases: =0 generic / one index; two Wild Pairs; no Wild Pair + tutors;
3 entrants + 7 lands; expensive overflow + castable promotion; multi-mana when tight; colours with and without Hunted Horror,
and a missing pip beating yield).
Buckets (quota-first, board netted first; every role read off card params, as the cast order keys them):
* **Wild Pair** -- quota 1 counting hand + battlefield; extra copies are the first discards.
* **Stand-in** -- with no Wild Pair in hand or on the battlefield, ONE tutor that finds it (Enlightened Tutor before Sterling
  Grove: {W} vs {G}{W} + {1}); a Sterling Grove on our battlefield already is the stand-in. Other tutors are extra.
* **Entrants** -- TWO kept, counted in hand: a name not yet kept first (a legendary Rhonas on our battlefield is not fresh),
  then Dreadnought > Hunted Horror > Rhonas. AGENT READING: distinct names first (each entrant fetches a different pairing
  class); a duplicate Rhonas is still an entrant (cast beside Wild Pair it fetches a 10 before the legend rule bins one).
* **Mana** -- lands + Lotus Bloom aimed at 6 in one turn, board + hand. Board capacity as `SlLandYield` (storage counters + 1,
  depletion / Ancient Tomb 2, Gemstone / Tendo 1) + each Lotus Bloom's 3 (battlefield or suspended). Hand: storage land 2
  (AGENT READING: it banks a counter before it is tapped), depletion / Tomb 2, Lotus Bloom 3, other 1. Greedy pick, each step
  the source that best (1) covers a MISSING colour pip of the kept spells (green before black on a tie), (2) yields more
  (addendum 1), (3) makes a colour the kept spells use at all (addendum 3: with no Hunted Horror kept, black is not used, so a
  Peat Bog is a spare and sheds before a spare green source), (4) hand order. Quota = the prefix that reaches 6 AND covers
  every coverable pip; the rest is overflow, shed in reverse pick order (single-mana lands first). NEED = per-colour maximum
  over the kept spells: Wild Pair's {G}{G} while none is on our battlefield, the kept entrants (Hunted Horror {B}{B}, Rhonas
  {G}), the kept stand-in. AGENT READING on "tight": the yield key applies in every state (no list card prefers a single-mana
  land for any reason except colour, which keys (1)/(3) price), so the tight case is covered without a separate trigger.
* **Expensive** -- every other 6+-mana creature, the usual discards, in the old order: Arbiter, Iona, Serra's Emissary,
  Elderscale Wurm, Ashen Rider, Gisela, Griselbrand. Distance-to-playable (the "often"): one castable NEXT turn (mana value
  within board capacity + the best hand land's yield, each pip within the board's capacity in that colour) waits behind the
  mana overflow.
SHED ORDER (first shed first): extra Wild Pairs; no-mana lands; expensive not castable next turn; extra tutors (Sterling Grove
before Enlightened Tutor); unrecognised (off-list) cards; mana overflow; expensive castable next turn; extra entrants (worst
first); then the keep set backwards -- mana quota, the two entrants ("trim mana slightly to fit those in hand"), the Wild
Pair / stand-in.
Changes from the superseded proposal, each from the ruling: Wild Pair quota 1 always (the proposal's "2 when castable"
dropped: "duplicates are not worth it"); the Dreadnought quota-0 gate dropped (entrants are quota 2, Dreadnought preferred);
extra entrants now shed worst-first (Rhonas, Horror, Dreadnought; the proposal shed extra Dreadnoughts first); the proposal's
"castable Griselbrand at >= 8 life jumps to the keep set" became the general castable-next-turn rule for every expensive card.

## Discard bucket policy -- PROPOSAL -- SUPERSEDED 2026-12-25 by the USER ruling above (kept for the record)
Evidence pass (`analyze_deck.py --discard-analysis`) is CPU phase; this is the AI's best shot to be held to non-inferiority.
Key fact: a fat payoff in HAND is worse than in the LIBRARY (it leaves Wild Pair's fetch pool and is an 7-9 mana hard-cast),
so payoffs are the first overflow to shed. Buckets (quota-first, board netted first, return ONE index):
* **Mana** -- lands + Lotus Bloom: keep land drops until board + hand sources reach 6 (Wild Pair), preferring depletion lands
  (2 mana) and the colour Wild Pair / the held entrants need (G for Wild Pair/Rhonas, B for Hunted Horror); Lotus Bloom counts
  as one source; overflow beyond 6 sheds (enters-tapped storage lands before depletion lands while a cast is pending).
* **Combo: Wild Pair** -- quota 1 (2 if the board already has one? no: a 2nd copy doubles every fetch -> quota 2 when castable).
* **Combo: entrants** -- one each of Hunted Horror (14), Rhonas (10), Phyrexian Dreadnought (24; quota 0 while no Wild Pair is
  on board / in hand / tutorable AND board creature power < 12). Extra copies are threats (overflow ranked below).
* **Tutors** -- Enlightened Tutor / Sterling Grove: quota 1 while no Wild Pair is in hand or on board, else 0.
* **Threat overflow / shed order (first shed first)**: Arbiter of Knollridge > Iona > Serra's Emissary > Elderscale Wurm >
  Ashen Rider > Gisela > Griselbrand (each only while NOT castable this turn or next -- distance-to-playable; a castable
  Griselbrand at >= 8 life jumps to the keep set) > extra legend copy (2nd Rhonas) > extra Enlightened Tutor > extra Dreadnought
  > extra Hunted Horror > extra Rhonas.
Flag behind a default-on `MTG_WILDPAIR_BUCKET_DISCARD` once approved (=0 restores the generic ranking).

## Open USER questions (genuine; defaults taken, work not blocked)
1. ~~Activation order~~ **APPROVED (USER 2026-12-26, verbatim):** "7. That order seems okay. I was almost thinking about
   switching 3 and 2, but it shouldn't matter since Griselbrand is the obvious pump target in that situation." -- Sterling
   Grove's sacrifice -> Rhonas's pump -> Griselbrand's pay-7 draw LAST stays (`MTG_WILDPAIR_ACT_ORDER`, default ON).
2. ~~Discard definitions~~ **APPROVED (USER 2026-12-26, verbatim):** "8. Yes, that sounds right." -- the readings below
   stand as implemented. (Was: **Discard definitions (NEW 2026-12-26, implemented per your Q4 ruling; confirm the concrete
   readings):** Horror's mana is "a
   problem" = fewer than two black by turn next + 2 (then Rhonas over Horror if Rhonas's G is there); a source's worth = its
   mana at the hand's distance from the 6-mana turn (storage max(0, t - 1), depletion 0 the turn dropped, Lotus Bloom 3 from
   t = 3); window caps: distance at most 4 turns, colour window 2 turns (section "Discard bucket policy", [12-26]).)

3. **Restricted main 2 (`MTG_WILDPAIR_M2`) -- data in (2026-12-26), your call:** 200 paired games, d5 b20: ON 5.415 vs OFF 5.400
   mean turn (3 games one turn slower with ON, gi 22 / 49 / 179, none faster; all three recover at b80 / b320), ON costs 1.77x
   OFF's search units (CPU excl. bottoming ~2.1x, noisy). Narrowing it to "relevant cases" soundly (the usable-this-turn fold,
   default ON) removes only 4.5% of its openings: in 95.5% a drawn card really is usable that turn. Recommendation: turn it OFF
   (`MTG_WILDPAIR_M2` default false). Default kept ON until you answer (main 1 vs main 2 is yours).

Closed 2026-12-25 / 2026-12-26 (kept for the record): the cast order (APPROVED; activations added -> item 1 above); the
restricted post-combat main (USER 2026-12-26: keep if not expensive -> a measurement, CPU-phase item 9, not a question until
it is in); storage amount PlanExact (USER 2026-12-26: Yes); FULL line-keep on declined prepay (USER 2026-12-26: Yes);
Prophets (FIXED); deferrals (SIGNED OFF 2026-12-25, rulings section (f); 3 and 12 superseded by (a)/(d), 19 left alone per
(e)); discard buckets (RULED 2026-12-25, amended 2026-12-26).

## CPU-phase work list (in order, when the box frees)
0. RISK on rebase: the `Keyword` enum is at 63/64 bits (B1 added 6) -- rebasing onto a branch that adds keywords trips the
   `<= 64` static_assert. Nothing has been compiled beyond `-fsyntax-only`; expect link/build errors.
1. `./build.sh` (mtg + mtg-analyze) and `./build.sh release -- --target mtg-test`; fix build errors.
2. Run the new unit tests + scenarios; fix.
3. Stage 3 coverage re-run; `audit_card_fields.py`; `audit_viewer_decisions.py --no-sweep`.
4. Stage 4 baseline profile (`analyze_deck.py --no-rebuild`); 4a `provider_audit.py --check`.
5. Smoke byte-identity for every other deck (shared-code changes: cast_from_hand, damage helper, protection,
   CanAttackFull) -- expect play-changed only where rules fixes apply; classify against the CURRENT list in the B6c
   section (Blood Sun expected byte-identical after B6c RISK 5; Garruk decks byte-identical after B6c BUG 1). Also run
   one Wild Pair batch with `MTG_WILDPAIR_PROBE_VERIFY=1` (expect 0 mismatch / extra / short / unsound-skip) and check
   the `champ_probe` units against `meter_main_setup` for the probe's share.
6. Stage 5 (5a-5i), 5c2 tie-break check, 5d claude-play sweep, 5h viewer surface, 5j suite cost gate.
7. Items of 2026-12-25 (after `140f60cd4`), each syntax-checked only: run `test_wildpair_rulings.cpp` (Dreadnought, Rider,
   Iona, storage); `MTG_WILDPAIR_PROBE_VERIFY=1` batch (the Rider prune and the Dreadnought prune change event option
   counts -- expect 0 mismatch); confirm upkeep Enlightened Tutor / Sterling Grove picks occur (no code change); count free
   turns credited under Iona (the lock now reads her colour) and the reach certificate's stand-downs (cost); the storage
   prepay-ladder census (Q3 (3)). Other decks: every new hook defaults to a no-op and every Iona mask is 0 without an Iona
   -> byte-identity expected, EXCEPT **Merfolk Turns** (the Prophets continuation fix, item 4: a real play change --
   Merfolk Turns A/B, then accept its smoke/regression GT). Smoke classification: add Merfolk Turns to the expected
   play-changed list.
8. Discard buckets (`MTG_WILDPAIR_BUCKET_DISCARD`, default ON, syntax-checked only): run `test_wildpair_discard.cpp`; the
   discard evidence run (`analyze_deck.py --discard-analysis`: how often the deck sheds, the stakes, rule-vs-searched regret
   -- the provider returns ONE index, so the labelled pass needs the FAN check of 5i); `MTG_TRACE=discard` to confirm the
   cleanup site is where this deck discards (Griselbrand's draw-7 is the obvious source); then the bucket A/B vs generic in
   ONE pooled batch via the heurarm lever (non-inferiority bar, held-out seeds). Report to the USER; the buckets stay the
   USER's call. Other decks: new heurarm slot appended at the END of both lists (rebase conflicts there are list-tail only;
   the `static_assert` catches a mismatch); every other provider untouched -> byte-identical.
9. **M2 cost (USER Q5 2026-12-26: "Let's see how much this costs. If it isn't expensive then we'll leave it as-is.")** --
   `MTG_WILDPAIR_M2` ON vs `MTG_WILDPAIR_M2=0` in ONE pooled batch (arms innermost, same seeds), Wild Pair at its play
   depth/budget: per-game wall EXCLUDING bottoming, search units, and win-turn deltas (per game + aggregate). Report to the
   USER; M2 stays ON unless it is expensive (the USER's call).
   **DONE 2026-12-26 (200 paired games x 3 arms + census):** section "M2 usable-this-turn fold + 3-arm cost A/B". M2 ON =
   1.77x OFF's units, 3 games one turn slower and none faster; the sound usable-this-turn fold (ON) closes 4.5% of opens and
   changes no game. Open USER question 3.
   **FIRST LOOK, 2026-12-26** (binary `f9546a032`, ONE pooled batch, 24 games x 2 arms interleaved via the new per-job heurarm
   slot `WILDPAIR_M2`, seeds 710000-710023, d5 b20, 2 threads in the lane; no profile / keep table yet, so mulligans bottom by
   playout; scratch `build/scratch/claude-wildpair/m2cost/`):
   * PLAY: **24/24 games byte-identical** across arms (same digest), so win turns identical (avg 5.375 both). In this sample
     the gate never changed a played line.
   * WALL EXCLUDING BOTTOMING: ON 49.8 s vs OFF 48.1 s total = **2074 vs 2005 ms/game, +3.4%** (CPU +3.8%); within noise of a
     2-thread lane run beside other jobs. Units of the played games equal (every game without heavy bottoming: identical
     unit counts).
   * BOTTOMING (mulligan bottom chosen by playing out each candidate, pre-keep-table): ON 308 s vs OFF 142 s (**2.2x**), all of
     it in two games -- gi13 169 s vs 40 s (units 2.22M vs 0.67M), gi2 57 s vs 19 s (0.71M vs 0.29M); the other bottoming games
     equal. Total wall incl. bottoming 358 s vs 190 s (1.88x); total units 4.62M vs 2.64M (1.75x).
   * Reading: cheap in the played game, EXPENSIVE inside bottoming playouts (whose cost disappears once a keep table exists).
     24 games is small; a held-out sample at the shipped settings is still owed before the USER decides.
10. **The 2026-12-26 rulings** (syntax-checked + unit-tested when built): `test_wildpair_rulings1226.cpp`; the activation
   order changes Wild Pair play (trailing pass order) and the discard amendments change Wild Pair discards -> Wild Pair-only
   play change, accept its GT with the rest of the Wild Pair work. Other decks: untouched (provider-local).


## M2 usable-this-turn fold + 3-arm cost A/B (2026-12-26, subagent)
USER 2026-12-26, VERBATIM (Q9): "9. I'm not worried about bottoming costs, but I am concerned if it can be more expensive than
what you mentioned. We should make sure it is limited to just relevant cases. Also, were there any quality changes?"
USER 2026-12-25, VERBATIM (on M2): "Honestly those lines are not super common. ... You may end up pitching a lot of stuff for
little to no value. That said, we'll have to play with it a bit. I don't want to dismiss this idea entirely, but figure out a
way to make it cheaper."

**The fold** (`WildPairDrawUsableReason`, `DecisionProviders.cpp`; `MTG_WILDPAIR_M2_USABLE`, per-job heurarm slot
`WILDPAIR_M2_USABLE`, DEFAULT ON as a SOUND weak-dominance fold; commit `7dabefc41`). On top of the existing clause (pay-7 live
and combat raised floor((life - 1) / 7)), main 2 opens only when a DRAWN card could be used THIS turn. The drawn cards = the
library's top 7k, k = activations our life pays for now, in the state's real order (the clairvoyant search reads it anyway; under
the BLIND search the whole library is scanned, order-free, so no clairvoyant fact leaks into a blind arm). With M = mana available
now (untapped lands / dorks / rocks at their yield via `SpareUntappedMana`, + an untapped sacrifice-for-mana source's amount --
Lotus Bloom's 3 -- + floating mana; colour-blind, never under-counted for this list), it opens when:
(a) the land drop is open and a drawn card is playable as a land; (b) a drawn card has a suspend (Lotus Bloom); (c) a drawn
nonland card's mana value is <= M; (d) M > 0 and something affordable could change which cards the draw takes or how many
activations it gets (Sterling Grove on the battlefield; a hand Enlightened Tutor; a hand creature while our Wild Pair is out --
its fetch shuffles; a hand life setter, Arbiter / Elderscale). Unknown cards count as satisfying. The -1 reading (no combat
stamp) is folded too: the proof never uses `life_at_combat`.

**Proof** (also in the code comment). Draw now: at most c1..c7k drawn, none playable / castable / suspendable this turn, so
the only effect before our next turn is the cleanup discard (no graveyard payoff in the list). Wait: the next draw step takes
c1 and main 1 makes the same activations at the same life, drawing c2..c(7j+1). By the next main 1 the wait line holds a
superset at the same life, so it can replay every draw-now continuation (activate first, then the hand-entry breakpoint
re-solves). Checked against the engine for this list: life persists (passive opponent never attacks, no upkeep life loss,
Ancient Tomb only when we tap it, Arbiter / Elderscale only when cast -> (c)/(d)); nothing between now and the next main 1 reads
our hand or draw count (storage / Bloom counters are hand-blind; `StorageLandHold` is the base never-hold, not overridden; no
draw cap or drawn-count pump; Iona binds only the opponent; the free-turn lock reads only the opponent's hand); library order
changes only by casts / activations needing mana -> (d); the last turn and deck-out are covered. No case found that breaks it.

**3-arm A/B** -- ONE pooled batch, 200 paired games per arm (seeds 714000-714199, game_index = offset, 5-game chunks, arms
innermost: NEW = fold ON, OLD = `MTG_WILDPAIR_M2_USABLE: false`, OFF = `MTG_WILDPAIR_M2: false`), d5 b20, max_turns 8, profile
attached, 2 threads in the lane, binary = `7dabefc41` source. Scratch `build/scratch/claude-wildpair/m2-usable3/` (runs 1-2,
`m2-usable/`, `m2-usable2/`, are the library-wide and pre-float-fix versions: same play, same units within 0.1%).

| arm | mean turn (unwon = 9) | CPU excl. bottoming / game | units / game | chunks identical to OFF |
|---|---|---|---|---|
| NEW (fold) | 5.415 | 2761 ms | 92,900 | 31/40 |
| OLD clause | 5.415 | 2841 ms | 92,986 | 31/40 |
| OFF | 5.400 | 1325 ms | 52,399 | 40/40 |

* NEW vs OLD: **all 40 chunks byte-identical** (same digests); units -0.09%. The fold is sound but almost never applies.
* Win-turn differences vs OFF (same in NEW and OLD): gi 22 (6 vs 5), gi 49 (7 vs 6), gi 179 (7 vs 6) -- all three slower with
  M2, none faster; the parent session showed all three recover at b80 / b320 (budget dilution, not a found line).
* CPU per game is noisy on this shared box (the same play measured 1782 / 2761 ms in two runs); units are the stable figure:
  **M2 ON = 1.77x OFF's search units**, with or without the fold.
* WHY the fold does not bite -- census (`MTG_WILDPAIR_M2_STATS=1`, the NEW arm's 200 games re-played single-threaded, play
  and units identical to the A/B's NEW arm; scratch `build/scratch/claude-wildpair/m2-census/`): the old clause opened
  **148,564** times (executor + search); the fold closed **6,703 (4.5%)**. The rest stayed open because a drawn card really is
  usable, by the first condition found (check order: (d) first, then the drawn cards top-down): (d) mana up + an affordable
  reorder / shuffle / life setter 63,699 (43%); (c) a drawn spell the mana pays 42,098 (28%); (b) a drawn Lotus Bloom 26,824
  (18%); (a) a drawn land with the drop open 9,240 (6%); unknown 0. The 4.5% it closes are cheap nodes (units -0.09%).
* Reading for the USER (Q9): M2's cost is NOT from opening in irrelevant cases -- in nearly every state where it opens, a drawn
  card IS usable this turn (95.5% of opens, census above), so no sound narrowing of this kind removes it. Quality: 3 games one turn slower
  in 200, none faster (mean +0.015 turn), cost 1.77x units. On this sample M2 buys nothing and costs ~1.8x; turning it OFF is
  the measured recommendation, which stays the USER's call (main 1 vs main 2 is the USER's).

## Discard evidence + bucket A/B (2026-12-26, parent session)
* Stage 4 (`analyze_deck.py --no-rebuild`, binary fa49eb05e, 6 cores) rc 0; profile committed fda863876. Discard stage:
  DISCARD_UNLABELLED -- 1 real shed in 400 d3 games; the ROLLOUT sheds 8.1M times (2.2M with < 4 lands out). The
  MTG_SHED_WORST bound is structurally inert here (the Wild Pair provider returns ONE index), so the bucket-vs-generic
  A/B (work-list item 8) is the instrument.
* A/B: ONE pooled batch, 200 paired games per arm (seeds 712000-712199, game_index = offset, 5-game chunks, arms
  innermost), d5 b20, max_turns 8, profile attached, no keep table; arm generic = per-job flag
  `MTG_WILDPAIR_BUCKET_DISCARD: false`. Scratch build/scratch/claude-wildpair/discard-ab/.
  - 34/40 chunks byte-identical; 5 of the other 6 differ in play but not in win turns.
  - Aggregate mean turn (unwon = 9): bucket 5.625 vs generic 5.620 (+1 turn in 200 games). Units +3.0%, wall +3.5%.
  - The one changed game, gi 180 seed 712180: bucket UNWON by T8, generic won T8. Cause: under bucket the search held
    BOTH lands in hand (Remote Farm, Hickory Woodlot) on T1 and T2 (generic played Remote Farm T1, Woodlot T2), so it
    ended T2 on 8 cards and the bucket rule shed Arbiter of Knollridge -- the card the generic game cast on T8 to win.
    Both arms reach 4 lands by T6 and cast Wild Pair + Dreadnought on T7. The land hold is a near-tie in the search
    (nothing castable inside the d5 horizon from T1) that the different rollout sheds tipped; it is not a choice the
    bucket rule makes directly.
  - LEAD (not acted on): holding a land drop when that pushes the hand past seven at cleanup looks dominated in goldfish
    for this list (the held land is played later anyway; the shed costs a spell). A possible sound fold, needs a proof
    against storage / depletion timing and Wild Pair before it is one.

## USER ruling on M2 (2026-12-27)
USER, VERBATIM: "2. Second main off is okay with me. It would pretty much just be for Griselbrand and only for when you attack
with him. This is rare enough that I'm okay with it off unless you have numbers showing that it matters."
The numbers (3-arm A/B above) show it does not: M2 ON 3 slower, 0 faster in 200 paired games, 1.77x units. So
`MTG_WILDPAIR_M2` now defaults OFF (commit on wip/wildpair-20261225-claude after 2a5e706e6); the usable-this-turn fold stays
(inert while M2 is off). Next: build + unit tests, Wild Pair smoke/regression GT accept (M2 off moves play), Stage 5.

## 5j suite cost gate + suite entry (2026-12-28, parent session)
* Probe (one pooled batch, combined Cantrips-B/C + Wild Pair tree dba868f92, `MTG_PGO=0`, 32 workers; `build/scratch/wpcost/`):
  Wild Pair d5 b20 (play setting, no value_play block) 100 games 1,823 ms / 27,189 units per game; Hinata play row (d5 b30,
  profile attached) 100 games 16,128 ms / 135,954 units per game. **0.113x Hinata on wall ms (gated), 0.200x on units: PASS**
  (bar 0.65x). Secondary d3 b10: 0.078x ms. Bottom trials 0 (bucket bottoming ships).
* Added to `test/regression_cases.sh` as `wildpair` / `wildpair2hg`: the Cantrips ENTRY set in all three tiers, plus
  budget-0 backstop blocks 30301 (regression) and 30441 (overnight), 3 games at d3 and d5 each (screen: 23 of 28 blocks
  clean; 30041, 30121, 30341, 30401, 30541 hit the 2M-unit cap).
