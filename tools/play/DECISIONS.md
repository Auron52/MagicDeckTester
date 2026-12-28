# Play-viewer decision registry

The authoritative list of every interactive decision the play viewer (`tools/play`) can
surface, and the four wiring sites each one lives at. It is the human half of the
`cards.json`-param → decision-type manifest that `scripts/audit_viewer_decisions.py`
enforces mechanically. (That auditor also runs an **oracle-text cross-check** — scanning
each card's real text for choice phrases like "any target" / "sacrifice a creature" /
"choose one" and flagging any the params don't model — which is the source-of-truth check
for *what* needs a decision here in the first place; this table is *how* to wire it.)

**Use this doc two ways:**

1. **Adding a new decision type (analyze-deck Stage 2c-ter, "bucket B").** A card whose
   choice matches no row below needs a *new* type. Replicate an existing row's four sites —
   don't invent a shape. Pick the GUI shape (modal art-grid vs board-click prompt) from a
   sibling row. Then add the card's param → type mapping to the auditor's manifest so the
   coverage gate covers it.
2. **Verifying an existing type fires (Stage 5h).** The auditor drives games and diffs the
   decision types that surfaced against the set the deck's card params predict. This doc is
   where you look when a type is missing to find which of the four sites is broken (the
   classic bug: chooser wired to the autonomous path, never the shared `ApplyPlan` path — so
   it compiles, is byte-identical, and never fires).

## The four wiring sites (uniform across every bucket-B type)

1. **Chooser hook** — `src/core/GameLogger.h`: a `using <Name>Chooser = std::function<…>`
   typedef + `extern thread_local <Name>Chooser* g_play_<name>_chooser;`. **Must be nulled in
   the `RevealLogPause` RAII** (ctor sets it to `nullptr`, dtor restores) so it is inert
   during search/rollout and fires only on real human resolution.
2. **Call site** — the *shared* resolution code the real game runs (`src/core/SpellEffects.h`
   / `src/core/EffectHandler.cpp` for resolution effects; `TurnSolver::ApplyPlan`'s `apply_one`
   for plan-execution mechanics like retrace/Land's Edge). **Gated on the pointer being
   non-null**, falling back to the heuristic when null. Wiring it to `AIEngine`'s autonomous
   `ExecutePlan` instead of the shared `ApplyPlan` is the recurring dead-chooser bug.
3. **Protocol emitter** — `src/main.cpp`: a `Write<Name>DecisionJson` printed between
   `<<<CLAUDE_DECISION>>>`/`<<<END_DECISION>>>` (exit 70), with a `"type"` string,
   enumerated option indices (reuses the integer `--choices` stream), and a
   `heuristic_default` field.
4. **GUI branch** — `tools/play/index.html`: dispatch on `S.decision.type`, routing into the
   central dialog or board clicks using card **images**, never text (the play-viewer decision
   principle — no choices in the history panel).

## Registry

GUI shape: **modal** = central art-grid dialog (`*PanelHtml`); **board** = board-click /
bottom prompt (`promptPanelHtml`). Line numbers are hints — anchor on the symbol name.

| `type` | Chooser hook (GameLogger.h) | Call site | Emitter (main.cpp) | GUI (index.html) | Shape |
|---|---|---|---|---|---|
| `main_phase` | — (plans, no chooser) | `TurnSolver::ApplyPlan` | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (Kaheera companion, Beasts batch I) | — (autonomous search has pay {3} into hand and pay {3} then cast variants; human play offers the fee, then an ordinary cast at the next main prompt) | `GoldFishRunner::DealWishPool` stamps the one eligible sideboard copy; `CollectActions` emits `CompanionToHand`, withholding its compound variant in human mode; `ApplyPlanDirect` and `AIEngine::TakeTurn` pay the fee and consume it | `WriteDecisionJson` emits `activate: true`, `verb: companion` for the human fee; `CheckLineExact` matches its `LineSpec` field | `renderHand` shows an outside-game Kaheera thumb with `{3} to hand`; after payment the regular hand thumb offers the cast if payable | board |
| `main_phase` (Part the Waterveil awaken) | — (`Action::awaken`; `enchant_target` is each legal owned land) | `CollectActions` emits normal and awaken casts; `ApplyPlanDirect` pays the alternative cost and resolves the selected land | `WriteDecisionJson` labels the awaken land | plan picker | modal |
| `main_phase` (Expropriate) | — (`chosen_x` is the caster's time or money vote; `enchant_target` is the opponent voter's owned permanent for the money vote) | `CollectActions` emits each own vote and each money choice; `ResolveExpropriate` applies the passive opponent's money vote | `CheckLine` emits separate `exprovote` and `exprotake` choices, naming the extra turn and the opponent-owned permanent; `WriteDecisionJson` labels both outcomes | vote, then take picker | modal |
| `main_phase` (Figure of Destiny forms) | — (three activation modes are plan actions) | `TurnSolver::CheckLine` matches `figure=<2|4|8>[#source]`; `ApplyPermAbility` sets persistent base P/T and subtypes, checking Spirit/Warrior on resolution | `WriteValidation` variants; `activate: true`, `verb: figure`, `mode: 2/4/8`, `act_label` | board activation opens the existing activation picker once; `linebuild.js` writes the selected mode | modal |
| `tutor` | `g_play_tutor_chooser` | `PerformTutor` and graveyard tutor paths | `WriteTutorDecisionJson` | `tutorPanelHtml` | modal |
| `dredge` | `g_dredge_chooser` | `AttemptDrawIntoHand` before each eligible draw | `WriteDredgeDecisionJson` | `dredgePanelHtml` | modal |
| `main_phase` (Boros Charm modes) | — (`chosen_x` encodes 4 damage, indestructible, or double strike; `enchant_target` names a player, planeswalker, or creature as appropriate) | `TurnSolver::CheckLine` offers a `modal` sub for every legal mode and target; `ApplyBorosCharm` resolves the selected variant | `WriteValidation` variants | `renderChooseDialog` | modal |
| `main_phase` (Tooth and Nail cast mode) | — (`chosen_x` encodes search, put, or entwine; it is not an X cost) | `TurnSolver::CheckLine` emits one `modal` sub per variant; `ApplyPlan` pays `{2}` extra only for entwine | `WriteValidation` variants | `renderChooseDialog`: “Tooth and Nail entwine?” with yes/search only/put only choices; creature picks follow at resolution | modal |
| `main_phase` (reuse: **Morph / megamorph** -- Blistering Firecat, Hystrodon, Den Protector; INT-2 2026-11-11: the FACE-DOWN cast variant `face_down: 1` ({3}) and `face_down: 2` (face down and turned face up at once, {3} + the morph cost); the turn-face-up plan verb `face_up` with `face_up_pos` "first" (before the casts) / "after casts" (Den Protector only)) | -- (plans; composer tokens `cast=X+facedown` / `cast=X+facedownup`) | CollectActions / ApplyPlanDirect / AIEngine::TakeTurn | -- | plan picker | board (a face-down row shows the REAL card with `face_down`, `megamorph`, `face_up_cost`, CR 708.5) |
| `dig` (reuse: **Den Protector** "when turned face up, return target card from your graveyard to your hand"; INT-2) | `g_play_dig_chooser` | `ResolveEtbReturnGyToHand` via `TurnFaceDownPermanentUp` -- unpinned (human play) it asks here over the whole graveyard; -1 = the provider's `GyReturnToHandPick` | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `target` (reuse: **Morph pump family** -- Berserk, Temur Battle Rage, Might of Old Krosa, Vines of Vastwood, Legion Leadership; INT-1 2026-11-11) | `g_play_target_chooser` (the existing solo-target-trick board click) | `ResolveSoloTargetTrick` (shared executor/rollout) | -- (the searched target is the preselected default) | board click | board |
| `target` (reuse: **Loran's Escape**, "target artifact or creature" -- EITHER side; Stuffy Doll step 7, 2026-11-17) | `g_play_target_chooser` (the existing solo-target-trick board click; legal set = `ArtifactOrCreatureTrickTargetLegal`: every artifact or creature, ours and the opponent's, minus shroud / an opponent's hexproof; the step-9b target prune, `StuffyDollProvider::IndestructibleGrantTargetCandidates` -- widened in step 9d to same-plan hand reflectors and the same plan's Guilty Conscience hosts -- restricts only the autonomous search, never the viewer) | `ResolveSoloTargetTrick` (shared executor/rollout) | -- (the searched target is the preselected default; no best-attacker recommendation) | board click | board |
| `main_phase` (reuse: **Vines of Vastwood** kicked vs unkicked, one kicked twin PER TARGET; **Spellskite** redirect of a solo-target trick, `Action::trick_redirect`, with its {U/P} mana-vs-2-life twin) | -- (plans, no chooser) | `CollectActions` trick emitter emits each variant | `WriteDecisionJson`: `kicked`/`verb: kick`; `trick_redirect`/`verb: redirect`/`redirect_to` | plan picker | modal |
| -- (no decision: **Wild Defiance**'s +3/+3 trigger, Berserk's end-step destroy, Legion Stronghold entering tapped, Fire-Lit Thicket's filter) | -- | mandatory / mana payment | play events (`trigger`) | -- | -- |
| -- (no decision: **Zhur-Taa Druid**'s tap-for-mana ping, `tap_mana_damage_each_opponent` -- which source pays is the standing mana-payment exemption, and the end step taps every still-untapped ready Druid for its free ping, a strictly dominant fold; Boars I2a) | -- | mana payment / `PingDorkEndSweep` (shared `GameEngine::EndStep`) | play events (`damage`) | -- | -- |
| `target` (reuse: **Goblin Fireslinger**, **Cinder Pyromancer** -- "target player or planeswalker", players only; **Vulshok Sorcerer** -- "any target", the full legal set; `tap_ping_damage` / `tap_ping_target`; Creature Burn batch 2, 2026-11-20) | `g_play_target_chooser` (board click; a players-only copy of the definition for "target player") | `ResolveTapPing` via `DealPermanentAbilityDamage(ask_human)` -- every ping: the end-step sweep (`PingDorkEndSweep`) and Pyromancer's ping in response to a red cast (`TapPingCastUntap`; its untap is the always-taken "may") | -- (default: the opponent's face) | board click | board |
| `main_phase` (reuse: **Browbeat** pre-ping, `Action::browbeat_flip`; Creature Burn batch 2) | -- (plans, no chooser) | `CollectActions` emits the flip variant beside the base cast for a deck with a tap pinger; `ResolveDamageInsteadOfDraw` applies `BrowbeatFlipPrePings` (fire the fewest pings so the opponent declines, or withhold the fewest Pyromancer response pings so it takes) | `WriteDecisionJson`: `browbeat_flip` | plan picker; the composer's `cast=Browbeat` line asks it as the choose-variant dimension "Browbeat pre-ping" (CheckLine sub kind `preping`, both values emitted on a tap-pinger deck; batch 3) | modal |
| `target` (reuse: **Teetering Peaks** -- "When this land enters, target creature gets +2/+0 until end of turn"; `etb_target_creature_pump_power`; Creature Burn batch 3, 2026-11-20) | `g_play_loyalty_chooser` (`source` = "Teetering Peaks (enters)") | `ResolveLandEtbTargetPump` (SpellEffects.h) from BOTH land-entry sites -- `PlayLandCore` (every played land) and `EnterLand` (every put land), shared executor+rollout. Legal set = EVERY creature on the battlefield, either side (never the engine's folded classes); a single legal creature is forced and not prompted; none = the trigger is removed (CR 603.3d). Default = the engine's pick: the searched rank (`Plan::landfall_target_choice`) into `LandEtbPumpReps` (identity + inert folds, `DecisionProvider::LandEtbPumpTargetOrder`). The land's POSITION ("Ball Lightning, then Peaks") is the line's `landat=<k>` (CheckLine counts haste-creature casts for this land: `TurnSolver::LandSlotCounts`) | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| -- (no decision: **Herald of Ilharg**'s cast trigger, `creature_cast_trigger_plus_counters` / `creature_cast_counter_damage_min_mv` -- mandatory, untargeted ("each opponent"), fixed amounts; the order of several Heralds' simultaneous triggers is inert, each reads only its own counters; Boars I2b) | -- | `FireOnCastTriggers` (shared, every cast site) | play events (`ability` / `damage`) | -- | -- |
| -- (no decision: **End-Raze Forerunners**' ETB, `etb_other_creatures_pump_power` / `_tough` / `etb_other_creatures_grant_vigilance` -- mandatory, untargeted, every OTHER own creature gets +2/+2 and vigilance until end of turn (trample inert, D2); Boars I3a) | -- | `FireOwnEtbTriggersBody` (shared, every enter route) | play event (`etb`) | -- | -- |
| -- (no decision: **Raggadragga, Goreguts Boss**' anthem `lord_affects_mana_ability_creatures` (+2/+2 to creatures with a mana ability) and attack trigger `attack_untap_mana_ability_attackers` (each DECLARED attacker with a mana ability untaps after combat damage; its mana is spent in main 2) -- mandatory, untargeted; Boars I3b) | -- | `ComputeLordBonus` / `AttackUntapManaAttackers` + `UntapManaAttackers` (both combats) | play event (`trigger`) | -- | -- |
| -- (no decision: **Decimator of the Provinces**' cast trigger `cast_trigger_team_pump_power`/`_tough` (creatures you control +2/+2 until end of turn; resolves above the spell, so Decimator itself is not pumped) and the inert trample (`cast_trigger_team_pump_trample`, D2) -- mandatory, untargeted; Boars I4) | -- | `ResolveCastTriggerTeamPump` (executor `TriggerKind::CastTeamPump`, `apply_one`'s inline cast-trigger block) | play event (`trigger`) | -- | -- |
| `target` (Sink into Stupor: spell on stack or opponent nonland permanent) | `g_play_target_chooser` (`ChosenTarget` kind 2 = spell stack index; kind 1 = permanent) | `AIEngine::CastSpellFromHand` / `TurnSolver::ApplyPlanDirect`; resolution in `EffectHandler::ResolveRemoval` | `WriteTargetDecisionJson` lists every legal spell and permanent as a single-target option | `promptPanelHtml`: stack spells are buttons, permanents are board clicks | board |
| `target` (reuse: Heliod, Sun-Crowned lifegain counter -- "put a +1/+1 counter on target creature or enchantment you control"; and its `{1}{W}` lifelink grant's "another target creature") | `g_play_loyalty_chooser` (`LoyaltyTargetChooser` -- the own-permanent board-pick shape) | `FireLifegainWatchers` / `ApplyPermAbility(GrantLifelink)` (SpellEffects.h, shared) | `WriteTargetDecisionJson` with a `loyalty` prompt (the loyalty chooser's emitter) | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Walking Ballista**'s "Remove a +1/+1 counter from this creature: It deals 1 damage to ANY target" -- `remove_counter_ping_damage`; LifegainHeliodCombo 2026-10-27) | `g_play_target_chooser` (`TargetChooser`; Ballista's def falls through to `CollectDamageTargets`: opponent face, every creature on both sides, your face -- planeswalkers are not listed, a known gap: legal but never useful) | `ResolveCounterPing` (SpellEffects.h, the shared resolver both worlds reach through `ApplyPermAbility(CounterPing)`); asked BEFORE the counter is removed (CR 602.2b), default = the opponent's face; the Heliod loop (`PingLoop`) and the post-combat finish never ask (face, pinned) | `WriteTargetDecisionJson` (1 damage) | `promptPanelHtml` | board |
| `main_phase` (reuse: **Walking Ballista**'s {X}{X} X, its `{4}` counter, single pings and the **Heliod + Ballista loop**) | -- (plans, no chooser) | X: one `CastFromHand` variant per X 0..max (`chosen_x`; `GenericProvider::XCandidates` returns the whole range). `{4}`: `ActivatePermAbility(PayCounterSelf)`. Ping: `ActivatePermAbility(CounterPing)` x1 per click (the phase re-prompts; human play offers it whenever the Ballista has a counter). Loop: `ActivatePermAbility(PingLoop)`, emitted only while live (Heliod + lifelink or an affordable grant + >= 2 counters or an affordable {4}); the COMBO OFF gate (`goff_of`) treats it as a go-off, so it shows as the verified "Combo Off -- win now" plan | `WriteDecisionJson` | `renderBoard` (Combo Off button) | board |
| `target` (reuse: **Shriekmaw** "destroy target nonartifact, nonblack creature" and **Acidic Slime** "destroy target artifact, enchantment, or land" -- MANDATORY ETB targets whose legal set includes OUR OWN permanents; Prevent Damage 2026-09-27) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`) | `ResolveEtbDestroyMandatory` (SpellEffects.h, called from `FireOwnEtbTriggers`, shared executor+rollout); legal set = both sides, a forced single target is not prompted; default = `DecisionProvider::EtbDestroyTargetPick` | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `choose_abilities` | (NEW, Soldiers 2026-10-04: **Rick, Steadfast Leader** a.k.a. Greymond -- "as this enters, choose two abilities from among first strike, vigilance, and lifelink"; the Coldsteel Heart `choose_color` shape) `g_play_etb_keywords_chooser` (`EtbKeywordsChooser`; set only by RunClaudePlay, skipped under `g_tap_speculating`, like the colour chooser) | `FireOwnEtbTriggers` (SpellEffects.h, shared) -- enumerates every legal pair as a kChosenKw* bitmask, default = `DecisionProvider::EtbChosenKeywords`; locks `Permanent::chosen_keyword_mask` | `WriteEtbKeywordsDecisionJson` (reply = option index) | `chooseAbilitiesPanelHtml` | modal |
| `choose_creature_type` (Three Tree City) | `g_play_etb_type_chooser`, paused during search | Shared enter cascade offers all creature types in the Scryfall catalog, defaults to the provider's type (Merfolk in Merfolk Turns) and stores the chosen subtype per permanent | `WriteEtbTypeDecisionJson` (reply = catalog index) | Auto-answers Three Tree City's recommended type by default; its own options-menu toggle surfaces a searchable `chooseCreatureTypePanelHtml` with the recommendation pinned above the catalog. Other cards' type prompts remain on by default. | modal when surfaced |
| `choose_card_name` (Pithing Needle, P16) | `g_play_card_name_chooser`, paused during search | Shared enter cascade (FireOwnEtbTriggers -> ResolveNeedleName) offers the inert class plus every card name in the game (both sides, every zone the state holds, plus the duel's matchup names), defaults to the autonomous front of NeedleNameMenu, and stores the name on the permanent (Permanent::lens_imprinted_land) | `WriteCardNameDecisionJson` (reply = option index) | Always asked; shares the searchable `chooseCreatureTypePanelHtml` (title and note switch on the type). | modal |
| `dig` (reuse: **Recruitment Officer** "{3}{W}: look at the top four ... you may reveal a creature card with mana value 3 or less ... put it into your hand") | `g_play_dig_chooser` | `ApplyPermAbility(ActivatedDig)` -> `PerformLookTakeDig` (SpellEffects.cpp -- the ETB dig's shared body); -1 declines ("you may") | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `target` (reuse: **Brutal Cathar** "whenever this creature enters or transforms into Brutal Cathar, exile target creature an opponent controls until this creature leaves") | `g_play_loyalty_chooser` | `ExileOppCreatureUntilLeaves` (SpellEffects.h) from `FireOwnEtbTriggers` (enter) and `SetDayNight` (transform -- fires at the day/night turn boundary, i.e. between our turns); default = largest opponent creature; a single legal target is not prompted | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `dig` (reuse: **Timeless Witness** "return target card from your graveyard to your hand") | `g_play_dig_chooser` | `ResolveEtbReturnGyToHand` (SpellEffects.h, from `FireOwnEtbTriggers`) -- human play gets no named cast variants, so the unpinned ETB asks here over the WHOLE graveyard; mandatory (-1 = the provider's `GyReturnToHandPick`) | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `dig` (reuse: **Pharika's Mender** "you may return target creature or enchantment card from your graveyard to your hand"; Gorgons 2026-12-28) | `g_play_dig_chooser` | `ResolveEtbReturnGyToHandFiltered` (SpellEffects.h, from `FireOwnEtbTriggers` via `ResolveEtbReturnGyToHand`) -- no named cast variants under human play; the whole graveyard is shown with only its creature / enchantment cards legal (`etb_return_gy_types`), prompted even for one legal card; -1 (take nothing) DECLINES (`etb_return_gy_optional`). No legal card: no prompt (CR 603.3d). Autonomous play searches one variant per legal name + the `(return nothing)` decline | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `dig` (reuse: **Forge Anew** "When this enchantment enters, return target Equipment card from your graveyard to the battlefield"; Colossus Hammer 2026-10-17) | `g_play_dig_chooser` (`source` carries "(return Equipment from graveyard)") | `ResolveEtbReturnGyEquipment` (SpellEffects.h, from `FireOwnEtbTriggers`, shared executor+rollout) -- human play gets no named cast variants, so the unpinned ETB asks here; `examined` = the WHOLE graveyard, `legal` = only its Equipment cards (Lizard Blades included); MANDATORY (targeted, no "up to": -1 takes the provider's `GyEquipmentReturnPick`); a single legal card is not prompted. The piece enters unattached and runs the full enter cascade (Sigarda's Aid's own `attach_host` decision may follow) | `WriteDigDecisionJson` (the "(return Equipment from graveyard)" note: onto-the-battlefield, mandatory wording) | `digPanelHtml` (`gyEquip` branch: heading + mandatory wording) | modal |
| `dragon` (reuse: **Bilbo, Birthday Celebrant**'s "search your library for any number of creature cards, put them onto the battlefield") | `g_play_dragon_chooser` (the generic multi-pick; `source` = Bilbo) | `ApplyPermAbility(LifeGatedPutCreatures)` -> `PerformTutorToBattlefield(..., ask_human_despite_pin=true)` -- the provider's `PutCreaturesFromLibraryPicks` is the PRESELECTED default, not a plan pin | `WriteDragonDecisionJson` | `dragonPanelHtml` | modal |
| `dragon` (reuse: **Bruna, Light of Alabaster**'s attack trigger -- "attach to it any number of Auras on the battlefield and ... put onto the battlefield attached to it any number of Aura cards that could enchant it from your graveyard and/or hand"; 2026-10-05) | `g_play_dragon_chooser` (the generic multi-pick), asked up to THREE times per trigger -- one per zone (`source` = "Bruna, Light of Alabaster — attach Auras from the battlefield (X on Y; ...)", "— put Aura cards from your hand", "— put Aura cards from your graveyard"); a battlefield Aura's current HOST is named in the source line so two same-named Auras stay distinguishable | `FireAttackGatherAuras` (SpellEffects.cpp, shared executor+rollout, declare-attackers); `max_puts` = the zone's candidate count ("any number"), `ai_set` = the provider's `BrunaGatherCandidates` subset (the search's pin when one is set), an EMPTY reply STANDS | `WriteDragonDecisionJson` | `dragonPanelHtml` | modal |
| `dig` (reuse: **Arcanum Wings**' IN-COMBAT aura swap -- "{2}{U}: Exchange this Aura with an Aura card in your hand", activated after attackers are declared; 2026-10-05) | `g_play_dig_chooser` | `ApplyCombatAuraSwap` (SpellEffects.cpp, shared executor+rollout, after Bruna's gather and before power is read); asked once per attached swap permanent whose {2}{U} is affordable right now (probed on a copy); `examined` = the hand, `legal` = the hand Auras that could enchant the host, -1 = no swap | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `dig` (reuse: **Khalni Heart Expedition's IN-COMBAT crack** -- "Remove three quest counters ... and sacrifice it: search your library for up to two basic land cards, put them onto the battlefield tapped", in the declare-attackers window after Primeval Titan's attack trigger; Landfall 2026-10-15, wording/default fixed 2026-10-16) | `g_play_dig_chooser` (`source` carries "(combat crack)") | `FireCombatLandSearchCracks` (core/LandSearch.h, shared executor+rollout); `examined` = the crackable Expeditions, -1 = keep it, re-asked after each crack. Default = -1 (KEEP): the engine cracks in combat only when its search pinned it (`Plan::combat_crack_choice`), so an unpinned window holds | `WriteDigDecisionJson` (the "(combat crack)" note: crack-now wording, not the generic into-hand dig) | `digPanelHtml` ("(combat crack)" branch: crack tiles + "Keep it") | modal |
| `dragon` (reuse: **Genesis Wave**'s "you may put any number of permanent cards with mana value X or less from among them onto the battlefield") | `g_play_dragon_chooser` (the generic multi-pick; `source` = Genesis Wave) | `PerformGenesisWave` (SpellEffects.cpp, shared executor+rollout) -- `candidates` = the ALREADY-LEGAL revealed permanents in reveal order (one `Card` per copy), `max_puts` = `candidates.size()` ("any number"), `ai_set` = `DecisionProvider::GenesisWavePutPicks`. Same `ask_human_despite_pin` semantics as Bilbo: the provider's picks are a PRESELECTED DEFAULT, not a plan pin, and an EMPTY reply STANDS (put nothing) -- the engine never tops the selection back up | `WriteDragonDecisionJson` | `dragonPanelHtml` | modal |
| `dragon` (reuse: **Sin, Unending Cataclysm**'s "as Sin enters, remove all counters from any number of artifacts, creatures, and enchantments"; Sea Creatures I5, 2026-11-17) | `g_play_dragon_chooser` (the generic multi-pick; `source` = "Sin, Unending Cataclysm — remove all counters from any number of (1: Kiora Bests the Sea God, 2 lore; ...)": each candidate's controller and counters are named so two same-name Sagas stay distinguishable) | `ApplyCounterHarvestAsEnters` (SpellEffects.h, from the universal enter cascade `FireEtbWatchers`, shared executor+rollout) -- `candidates` = every counter-bearing artifact / creature / enchantment, EITHER side, battlefield order; `max_puts` = `candidates.size()` ("any number"); `ai_set` = the plan's searched `@H...` pin when the cast carries one, else `DecisionProvider::CounterHarvestDefault`. Not targeted (no ward / hexproof). An EMPTY reply STANDS (remove nothing) | `WriteDragonDecisionJson` | `dragonPanelHtml` | modal |
| `dragon` (reuse: **Bloated Contaminator**'s "Whenever this creature deals combat damage to a player, proliferate"; Beasts G, 2026-11-22) | `g_play_dragon_chooser` (the generic multi-pick; `source` = "Bloated Contaminator (proliferate) — choose any number of (1: Herald of Ilharg: 4 +1/+1; 2: Opponent: 1 poison); each gets one more counter of each kind it has": every candidate's controller and counters are named) | `FireCombatDamageProliferate` (SpellEffects.cpp, from BOTH damage-step shapes of the shared combat core, executor+rollout) -- `candidates` = every permanent with a counter (either side, battlefield order; loyalty included) then every PLAYER with a counter (sent as a card named `Opponent` / `You`, numbered < 0, rendered as a player tile); `max_puts` = `candidates.size()` ("any number"); `ai_set` = the plan's searched proliferate rank (the proliferate half of `Plan::combat_dig_choice`) when pinned, else `ProliferateDefaultSubset` (every candidate whose kinds are all proven beneficial). The search's dominance collapse (`DecisionProvider::ProliferateCollapse`, `MTG_UNPRUNE=proliferate`) NEVER narrows the human: every subset is offered. Fires after the toxic poison is on and only while the opponent is alive. An EMPTY reply STANDS (proliferate nothing) | `WriteDragonDecisionJson` (proliferate note) | `dragonPanelHtml` (proliferate branch: counter labels per tile, player tile) | modal |
| `dig` + `dragon` (reuse: **Trench Gorger**'s "When this creature enters, you may search your library for any number of land cards, exile them, then shuffle. If you do, this creature has base power and base toughness each equal to the number of cards exiled this way"; Sea Creatures I6, 2026-11-17) | `g_play_dig_chooser` (`source` carries `(search lands?)`), then `g_play_dragon_chooser` (`source` carries `(exile lands)`) | `PerformExileLibraryLands` (core/LandSearch.h, from the universal own-ETB cascade `FireOwnEtbTriggersBody`, shared executor+rollout). `dig`: `examined[0]` = the Gorger, legal {0}; 0 searches, -1 DECLINES (no search, no shuffle, printed 6/6); default = the AI's (the Sea prune declines with < 6 library lands). `dragon`: `candidates` = EVERY land card in the library, one `Card` per copy, SORTED BY NAME (never library order), `max_puts` = all, `ai_set` = all (exile all). Every one of the prod(copies+1) choices is open; an EMPTY reply STANDS (exile 0: shuffled, 0/0, it dies) | `WriteDigDecisionJson` (`(search lands?)` note) / `WriteDragonDecisionJson` (`(exile lands)` note) | `digPanelHtml` (`(search lands?)` branch: Search tile + "Decline") / `dragonPanelHtml` (`(exile lands)` branch: "Exile selected") | modal |
| `tutor` pick (reuse: **Dimir House Guard**'s Transmute "search your library for a card with the same mana value") | `g_play_tutor_chooser` | `ApplyTransmute` -> `PerformTutor` (human play enumerates ONE target-less transmute, so the chooser asks off the live library) | the tutor chooser's emitter | the tutor dialog | modal |
| `tutor` pick + **`suggested` mark** (**Glittering Wish**, Bruna -- the wish's candidate rule, USER 2026-10-06) | `g_play_tutor_chooser` | `PerformTutor` -> `AskHumanTutorPick`: the human is offered EVERY legal sideboard name (unpruned); when the provider narrows the tutor (`DecisionProvider::TutorMarksSuggested`) the names in its pruned set (`BrunaProvider::TutorCandidates`) are passed as `suggested` indices | `WriteTutorDecisionJson` emits `"suggested": true` on those candidates only (omitted otherwise -> every other tutor's payload byte-identical) | the tutor grid: green "suggested" badge + ring (`.suggbadge`, the Aura host mark's style); tile ORDER unchanged (reference replays index into it) | modal |
| `tutor` pick (reuse: **Profane Tutor** cast off suspend at the UPKEEP; Shadowborn Apostle INT-1, 2026-11-03) | `g_play_tutor_chooser` | `CastOffSuspend`'s tutor branch -> `PerformTutor` with an EMPTY target, so the chooser asks off the live library (every legal name, unpruned). Autonomous play consumes the packed upkeep pin (`Plan::upkeep_land_search_choice` -> `GameState::scripted_upkeep_land_search`, the Search for Tomorrow stream; the fan is off in human play) | the tutor chooser's emitter | the tutor dialog | modal |
| `tutor` pick (reuse: **Auroral Procession** / **Reborn Hope** -- "return target [multicolored] card from your graveyard to your hand"; Bruna sideboard, 2026-10-06) | `g_play_tutor_chooser` | `PerformTutor` (`tutor_from_graveyard`: the tutor zone is the GRAVEYARD); the cast-route re-pick (`human_repick`) offers the LIVE graveyard's legal names, plan target as default; a -1 takes the default (a targeted spell cannot decline) | the tutor chooser's emitter | the tutor grid | modal |
| `mulligan` | — (mulligan path) | KeepHand path | `WriteMulliganDecisionJson` | `mulliganPanelHtml` | modal |
| `bottom` | — (mulligan path) | bottoming path | `WriteBottomDecisionJson` | `bottomPanelHtml` | modal |
| `scry` / `surveil` / `reorder` | `g_play_top_chooser` (`TopChooser`) | `SpellEffects.h` look-at-top | `WriteTopDecisionJson` | `lookPanelHtml` | modal |
| `scry` (reuse: **Loran's Escape**'s "Scry 1" -- Stuffy Doll step 9d, 2026-11-18) | `g_play_top_chooser` (source "Loran's Escape") | `ApplyTrickPayload` -> `ScryTop` inside `ResolveSoloTargetTrick` (shared executor/rollout). The AUTONOMOUS search now branches it (the cast's `Action::scry_pin`, a `ScriptedTopChoice` over the trick's resolution in both worlds; the fan is sized off the look count, never the unseen top), pruned AT RESOLUTION by `StuffyDollProvider::ScryVerdict` (keep a missing reflector / sweeper or a land when short, bottom a land when flooded; `MTG_UNPRUNE=stuffyscry` lifts it). Human play is never pinned: the viewer asks every time | `WriteTopDecisionJson` | `lookPanelHtml` | modal |
| `reorder` (no-shuffle variant) | same chooser, `LookKind::ReorderNoShuffle` (Mirri's Guile upkeep: arrange top 3, NO shuffle option offered) | `SpellEffects.h` `ReorderTopNoShuffle` | `WriteTopDecisionJson` | `lookPanelHtml` | modal |
| `reorder` (reuse, no-shuffle: **Sage of Epityr**'s "When this creature enters, look at the top four cards of your library, then put them back in any order."; W1-1 A 2026-12-24) | `g_play_top_chooser` (`TopChooser`, `LookKind::ReorderNoShuffle`; source "Sage of Epityr") | `ResolveOwnEtbLook` (SpellEffects.h) -> `ReorderTopNoShuffle(..., searched=true)`, from `FireOwnEtbTriggers` (shared executor+rollout; a cast, an Aether Vial put, an Archmage of Echoes token copy and each Naban repeat are each one look). The autonomous search branches the order on the entry's `Action::scry_pin` (one digit per instance; `EtbLookPinScope`); human play is never pinned, so every look asks | `WriteTopDecisionJson` | `lookPanelHtml` | modal |
| `exile_reorder` (**Dimir Machinations**' "Look at the top three cards of target player's library. Exile any number of those cards, then put the rest back in any order."; Blood Sun step 5) | `g_play_top_chooser`, `LookKind::ExileThenReorder` (`source` carries "(opponent's library)" when the opponent is the target) | `LookTopExileReorder` (SpellEffects.h, shared executor+rollout): every ordered subset kept on top, the rest EXILED -- the `surveil` shape with `away_zone` "exile" (16 options for three cards, unfolded for the human). Autonomous play consumes the Ponder order pin (`Plan::ponder_choice`, every disposition, fold M1 for same-name copies) | `WriteTopDecisionJson` (`type` "exile_reorder", `away_zone` "exile") | `lookPanelHtml` (`exile_reorder` branch) | modal |
| `target` players-only (**Dimir Machinations**' "target player"; Blood Sun step 5) | `g_play_target_chooser` (one target, the two faces; default = the plan's, us) | `HumanLookTargetPlayer` (SpellEffects.h), called from TurnSolver `apply_one`'s resolution (the path a viewer plan runs) before `LookTopExileReorder`; not asked when the opponent's library was never dealt. The cast-time pick in `AIEngine::CastSpellFromHand` (the extra-turn shape) is the AUTONOMOUS executor's only and never fired in the viewer (Blood Sun 5h, 2026-11-21: the human plan carries the self cast only). Autonomous play searches both (`Action::player_target`, the opponent's copy ordered last) | the target chooser's emitter | the target picker | board |
| `target` players-only (**"Enchant player" Auras**: Curse of Death's Hold, Curse of Misfortunes, Overwhelming Splendor, Paradox Haze; P14 2026-12-24) | `g_play_target_chooser` (one target, the two faces; default = the plan's, the provider's first: the opponent for a Curse, us for Paradox Haze) | `HumanEnchantPlayerTarget` (SpellEffects.h), called from TurnSolver `apply_one`'s noncreature enter branch before the push (the Aura enters attached, `Permanent::chosen_player`). Autonomous play searches both (`Action::player_target`, ordered by `DecisionProvider::EnchantPlayerOpponentFirst`; neither pruned). Manifest: `enchant_player` -> `target` | the target chooser's emitter | the target picker | board |
| `dig` reuse (**Curse of Misfortunes**' upkeep "you may search your library for a Curse card that doesn't have the same name as a Curse attached to enchanted player"; P14) | `g_play_dig_chooser` (`source` "<name> (upkeep: search for a Curse)"; examined = one card per eligible Curse name; -1 = decline, no shuffle) | `PerformUpkeepCursePuts` (SpellEffects.h), shared by both upkeeps. Autonomous play: the Defense of the Heart boundary axis (`scripted_doth_put` ranks after the sac-tutors'). Manifest: `upkeep_put_curse_attached_same_player` -> `dig` | `WriteDigDecisionJson` | the dig dialog | modal |
| `sacrifice` reuse (**Cruel Reality**'s "that player sacrifices a creature or planeswalker of their choice", when the person is the ENCHANTED player; P26) | `g_play_sacrifice_chooser` (`source` = the Aura's name; legal = every creature and planeswalker the person controls, never folded) | `EpuResolveEdict` (SpellEffects.h), shared by both upkeeps. Autonomous play: the Defense of the Heart boundary axis (one rank over the identity-folded victims, `OpponentEdictVictimOrder`-ordered); the passive opponent's victim is the opponent model. Manifest: `upkeep_enchanted_player_edict_else_lose_life` -> `sacrifice` | the sacrifice JSON | the board click | modal |
| `dig` reuse (**Curse of Surveillance**'s "any number of target players other than that player each draw N", when the person controls it; P26) | `g_play_dig_chooser` (`source` "<name> (opponent's upkeep: you draw N)"; examined = the Aura; -1 = decline) | `EpuResolveSurveillance` (SpellEffects.h), at the notional opponent upkeep (both worlds' opponent_turn) or our own. Autonomous play: the Defense of the Heart axis, ordinals taken at the opponent's upkeep (`GameState::doth_opp_upkeep_ord`). Manifest: `upkeep_others_draw_per_curse` -> `dig` | `WriteDigDecisionJson` | the dig dialog | modal |
| `tutor_etb` reuse (**Land Tax**' upkeep "if an opponent controls more lands than you, you may search your library for up to three basic land cards, reveal them, put them into your hand, then shuffle"; P17 2026-12-25) | `g_play_tutor_chooser` (one prompt per land; -1 on the first = decline, no shuffle) | `PerformLandSearch` (LandSearch.h) called from `PerformP17UpkeepTriggers` (SpellEffects.h), shared by both upkeeps and every Paradox Haze additional step. Autonomous play: the Defense of the Heart boundary axis ordinal (maximal picks + decline). Manifest: `upkeep_land_tax_basics` -> `tutor_etb` | the tutor emitter | the tutor dialog | modal |
| `x_value` reuse (**Well of Lost Dreams**' "Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of life you gained. If you do, draw X cards."; P17, upkeep gains only) + `dig` (the upkeep TRIGGER ORDER, CR 603.3b, only while a Well is out and 2+ trigger kinds remain; examined = one card per kind) | `g_play_x_value_chooser` (target 0 = self draws; X in cap..0, 0 = decline) and `g_play_dig_chooser` (`source` "Upkeep trigger order (which resolves next)") | `P17ResolveWellTriggers` / `PerformP17UpkeepTriggers` (SpellEffects.h). Autonomous play: the Defense of the Heart boundary axis (one ordinal per decision). Manifest: `lifegain_pay_x_draw` -> `x_value` | the x-value / dig emitters | the X dialog / the dig dialog | modal |
| `dig` reuse (**Porphyry Nodes**' upkeep "destroy the creature with the least power ... If two or more creatures are tied for least power, you choose one of them"; P2 destroy, P17 wiring 2026-12-25) | `g_play_dig_chooser` (`source` "<name> (destroy: tied for least power)"; examined = one card per identity-folded tied class) | `PerformP17UpkeepTriggers` -> `ResolveLeastPowerDestroy` (SpellEffects.h), both upkeeps and every Paradox Haze step. Asked only when 2+ classes tie. Autonomous play: the Defense of the Heart boundary axis. Manifest: `upkeep_destroy_least_power_creature` -> `dig` | `WriteDigDecisionJson` | the dig dialog | modal |
| `dragon` (reuse: **Diabolic Revelation**'s "Search your library for up to X cards, put those cards into your hand, then shuffle"; Blood Sun step 6) + `main_phase` (X) | `g_play_dragon_chooser` (`source` = "Diabolic Revelation: up to X cards to HAND") | X: `CollectActions`' tutor_up_to_x branch emits one cast per legal X 0..max under `HumanPlayActive()` (the Genesis Wave shape). The cards: `PerformTutorPackageToHand` (SpellEffects.h, shared executor+rollout) -- `candidates` = every library copy (one `Card` per copy, by name), `max_puts` = X, the plan's package PRESELECTED (empty for a human cast: no default), copies allowed, fewer allowed ("up to"), then ONE shuffle. Autonomous play: the cast-time package axis (every multiset, folds F-R1..F-R4, budget waves) | `WriteDragonDecisionJson` (a to-HAND note) | `dragonPanelHtml`'s "cards to HAND" branch ("put which cards into your hand?", 5h: it read "onto the battlefield") | plan list, then modal |
| `dragon` (reuse: **Intuition / Gifts Ungiven**, P8) | `g_play_dragon_chooser` (`source` = "Intuition: exactly 3 cards to REVEAL" / "Gifts Ungiven: up to 4 cards with different names to REVEAL") | `ResolvePackageWithOpponentChoice` (core/OpponentChoice.h, shared executor+rollout): candidates = every library copy, the plan's package preselected (empty for a human cast); Gifts drops duplicate names, Intuition completes a short pick to min(3, library). The OPPONENT's pick is an environment model (oppchoice::OpponentChooses), never asked in goldfish; a human OPPONENT's prompt is duel R8/R9 | `WriteDragonDecisionJson` | `dragonPanelHtml` | modal |
| `tutor` pick (reuse: **Grim Tutor**, Blood Sun step 5 -- "Search your library for a card ... You lose 3 life.") | `g_play_tutor_chooser` | `PerformTutor` (cast route re-pick off the live library), then `ApplyLoseLifeOnResolve`. Autonomous play: the per-cast named axis (`DecisionProvider::TutorCastTimeAxis`, every distinct name). Dimir Machinations' Transmute reuses the **Dimir House Guard** row | the tutor chooser's emitter | the tutor dialog | modal |
| `target` | `g_play_target_chooser` (`TargetChooser`) | `EffectHandler` damage/removal | `WriteTargetDecisionJson` | `promptPanelHtml` | board |
| `target` (reuse: **Heroes' Reunion** / **Rest for the Weary**, "TARGET PLAYER gains N life" -- `cast_lifegain_target_player`; SelesnyaLifegain screen 2026-10-22) | `g_play_target_chooser` (`TargetChooser`; legal set = BOTH players, labels "You (self)" / "Opponent") | `ApplyCastLifegain` (SpellEffects.h -- the ONE resolver for EffectHandler's executor branch and TurnSolver's apply_one, so `ApplyPlan`, claude-play and the viewer ask here). Default = the SEARCHED target (Action::player_target, 0 = you; the autonomous search prunes the opponent variant by default via `DecisionProvider::OffersLifegainOpponentTarget`, human play never carries a variant -- one cast, the click picks: the Path to Exile shape). No verb: `cast=<name>` | `WriteTargetDecisionJson` with a `lifegain` prompt | `promptPanelHtml` (`d.lifegain` branch) | board |
| `divide` | (target/divide path) | `EffectHandler` divided damage | `WriteDivideDecisionJson` | `promptPanelHtml` | board |
| `divide` (reuse: **Fury**'s ETB "4 damage divided as you choose among any number of target creatures and/or planeswalkers" -- `etb_damage_divided_creatures`; LandfallElementals 2026-10-18) | `g_play_target_chooser` (the Fury branch at the top of `InstallResolutionChoosers`' target chooser, keyed on the param) | `ResolveEtbDividedCreatureDamage` (SpellEffects.h, from the shared `FireOwnEtbTriggers` -- every entry path, cast / evoke / Soulstoke put); legal set = `DividedCreatureDamageTargets` (creatures of BOTH sides, no faces), default = `DecisionProvider::EtbDividedDamageAlloc` | `WriteDivideDecisionJson(..., allow_none=true)` -- `allow_none: true` in the JSON: an ALL-ZERO reply = no targets (legal: "any number") | `promptPanelHtml` (`divConfirmable` accepts sum 0 when `allow_none`) | board |
| `divide` (reuse: **Nomads en-Kor / Shaman en-Kor**'s `{0}` shields, "the next 1 damage that would be dealt to this creature this turn is dealt to target creature you control instead" -- `redirect_shield_cost`; Stuffy Doll step 8, 2026-11-17) | `g_play_target_chooser` (the en-Kor branch at the top of `InstallResolutionChoosers`' target chooser, keyed on `dmgrx::t_viewer_shield` + the param) | `dmgrx::AddShieldRider` (DamageReflection.h, via `dmgrx::AddRedirectRider` from `dmgrx::DealDamageBatch` -- EVERY damage event that would damage the en-Kor: a sweeper, a reflection trigger, Guilty Conscience incl. in combat, the Doll's ping; step 9b, both worlds); legal set = the en-Kor FIRST (kept damage) then every other creature we control; default = the engine's allocation | `WriteDivideDecisionJson(..., note_override)` -- sum must equal the damage to the en-Kor | `promptPanelHtml` | board |
| `target` (reuse: **Shaman en-Kor**'s `{1}{W}` source pull, "the next time a source of your choice would deal damage to target creature this turn, that damage is dealt to this creature instead" -- `redirect_pull_cost`; Stuffy Doll step 9, 2026-11-17) | `g_play_target_chooser` (the `pull_viewer` branch of `InstallResolutionChoosers`' target chooser, keyed on `dmgrx::t_viewer_pull` + the param; `ability_desc` wording, min 0) | `dmgrx::AddPullRider` (DamageReflection.h, from `dmgrx::AddShieldRider` via `dmgrx::AddRedirectRider` -- EVERY damage event that would damage a creature, any source; step 9b, both worlds), BEFORE the en-Kor `divide`; legal set = every creature but the Shaman itself, either side (minus any an earlier puller took); max = how many `{1}{W}` the mana affords; default = the engine's picks. ONCE PER DAMAGE CHAIN (step 9f, 2026-11-18, USER: *"once per loop might make sense"*): the (no target) decline stands for the rest of the chain (one top-level damage event and every event its triggers cause, `dmgrx::PullChainScope`); the extra option `pull_ask_again` (a `kind: "ask_again"` target) declines only now and re-asks at the chain's next event, so pulling at the k-th event stays reachable | `WriteTargetDecisionJson` (loyalty-style wording, subsets up to max) | `promptPanelHtml` | board |
| `bounce` | `g_play_bounce_chooser` (`BounceChooser`) | `SpellEffects.h` ETB bounce | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `flicker` (reuse: **Extraplanar Lens** imprint) | `g_play_flicker_chooser` (`BounceChooser`) | `FireOwnEtbTriggersBody`: the Lens ETB chooses one land you control to exile, or declines; autonomous cast variants carry every distinct physical target class plus decline in `chosen_x` | `WriteFlickerDecisionJson` emits Lens-specific imprint text and the full own-land list; `CheckLine` hides the internal `chosen_x` from the earlier queue picker | `promptPanelHtml` asks once at resolution with a board click; the imprinted exiled land is shown tucked under its Lens | board |
| `sacrifice` | `g_play_sacrifice_chooser` (`BounceChooser`) | sac-land cost **+ creature-sac outlets** (`ChooseSacOutletVictimIndex`, SpellEffects.h; Falkenrath Pit Fighter's "Sacrifice a Vampire" through `ApplyDiscardSacOutlet`, asked AFTER the discard -- Vampires A2) **+ Natural Order's "sacrifice a green creature" ADDITIONAL COST** (`PerformSacrificeCreatureCost`) | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `legend_keep` (EVERY legend -- CR 704.5j; Chandra first, generalised Boars I5b item 4 2026-11-13: Ilharg, Raggadragga, Hinata, Heliod, ...) | same board chooser (`g_play_sacrifice_chooser`, nulled in RevealLogPause); source `Legend rule: choose <short name> to keep` | `LegendKeepPick` (SpellEffects.h), shared by `EnforceLegendRule` and the provisional `LegendRuleLoser`: asked at the FIRST point the answer is needed (possibly inside the enter cascade -- rules-faithful, the SBA precedes the triggers) and remembered for the SBA, so the copy the watchers treat as dead is the copy removed; NOT asked when the copies are field-identical (`LegendCopiesInterchangeable`, the identity fold). Autonomous: the searched pin (Action::legend_keep / kAttackPutKeepNewBit; fold F-E1, Blood Sun step 7: a `vanilla_creature` legend cast beside a plain, un-sick copy with nothing that can modify the entrant gets keep-oldest only -- `LegendKeepOldDominates`, `MTG_LEGEND_KEEP_OLD_FOLD`; the human is still asked), else `LegendKeepIndex` (base keep-oldest; Critter / Mirrorwing / MidrangeBurn overrides) beyond the horizon | `WriteBounceDecisionJson` emits keep wording, loyalty/activation, sickness, attacked, counters, damage, attachments, end-step return | `promptPanelHtml` keep-one board picker (`legendKeepLabel` per copy) | board |
| `sacrifice` (reuse: **Diabolic Intent / Culling the Weak** -- "As an additional cost to cast this spell, sacrifice a creature", any creature; Shadowborn Apostle INT-1, 2026-11-03) | same `g_play_sacrifice_chooser` | `PerformSacrificeCreatureCost(..., readiness_route=true)` at CAST in both worlds (`AIEngine::CastSpellFromHand`, `apply_one`'s generic site after the hand erase) -- asked off the LIVE board, so a creature cast earlier in the same line is offered; the plan's baked victim (a battlefield class from `SacReadinessVictimReps`, or a same-plan hand creature carried by `Action::trick_hand_target`) is the default | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `sacrifice` (reuse: **Decimator of the Provinces' EMERGE victim** -- "You may cast this spell by sacrificing a creature and paying the emerge cost reduced by that creature's mana value"; Boars I4) | same `g_play_sacrifice_chooser` | `EmergeResolveVictim` (SpellEffects.h) at BOTH cast sites (`AIEngine::CastSpellFromHand`, `apply_one`) -- asked BEFORE the bill is priced (the victim's mana value sets it, CR 601.2b/f), off the LIVE board (a creature cast earlier in the line is offered); the bill is then `EmergeCastCost` off the chosen victim and `PerformSacrificeCreatureCost` runs with the chooser muted (one prompt). Default = the plan's pin (a battlefield class, or a same-plan hand creature via `Action::trick_hand_target`); a forced single victim is not prompted; an unpayable bill drops the cast | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `main_phase` (emerge MODE: **Decimator of the Provinces** emerge vs hard cast; Boars I4) | -- | two `CastFromHand` variant families of one hand slot (`Action::emerge`, `#EM1`/`#EM0` + `#V` victim in the plan signature, the CheckLine `emerge` sub on BOTH modes, the menu tag "(emerge, sacrificing X)") | plan JSON `"emerge": true` + `sac_victim` | choose-variant dialog | modal |
| `sacrifice` (reuse: **Lake of the Dead** -- "If this land would enter, sacrifice a Swamp instead" and "{T}, Sacrifice a Swamp: Add {B}{B}{B}{B}"; INT-1) | same `g_play_sacrifice_chooser` | `ChooseSubtypeLandSacrifice` (SpellEffects.h), called from `PlayLandCore` (the entry replacement) and `ApplySacForMana` (the crack) -- every Swamp offered (unfolded), the tap-first / basic-subset fold's pick as the default; one Swamp = forced, no prompt. The crack itself is a plan action with a chip (`sacout=Lake of the Dead`; summary "Lake of the Dead: tap, sacrifice a Swamp"), NOT an implicit mana source (it destroys a land). Playing the Lake with NO Swamp is offered (legal; it goes to the graveyard) though the search never makes it | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `sacrifice` (reuse: **Lotus Vale / Scorched Ruins / Lotus Field** -- "If this land would enter, sacrifice two untapped lands instead" / "When this land enters, sacrifice two lands"; Blood Sun step 2) | same `g_play_sacrifice_chooser` | `ChooseLotusVictims` (SpellEffects.h), called from `PlayLandCore` (the drop: the Vale's replacement before the land exists, the Field's trigger beside the Karoo bounce) and `EnterLand` / `ResolveLandEnterEtbExtras` (a put) -- TWO clicks, each over every remaining eligible land (unfolded: Vale/Ruins every UNTAPPED land; Field every land, itself included), the menu's front pick as the defaults. The Field's untapped victims are tapped for mana in response (floating); the Vale's are not (a tapped land is no legal victim). No prompt when there is nothing to choose (Field with <= 2 lands: all; Vale with exactly 2 untapped: both). Playing a Vale with < 2 untapped lands (it goes to the graveyard, the drop spent) or a Field with < 2 other lands is offered (legal) though the search never makes it (folds V1 / F-L2). Autonomous: the land-entry pin (`Plan::rad_mode`, menu label `[sacK]`) over `LotusSacrificePicks` | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `sacrifice` (reuse: **Shadowborn Apostle**'s "{B}, Sacrifice six creatures named Shadowborn Apostle: Search your library for a Demon creature card, put it onto the battlefield, then shuffle"; Shadowborn INT-2, 2026-11-03) | same `g_play_sacrifice_chooser` | `ApplyPermAbility`'s `SacNamedTutorPut` case (SpellEffects.h), reached through `ApplyPlan`'s trailing pass (`apply_one`) -- the shared site. SIX prompts in sequence over every copy of the name not yet picked (sick and tapped copies included: no {T} in the cost), with `SacBurstScope` disclosing "pick k of 6" on each frame; forced (not prompted) once the copies left are exactly the ones still owed. The Demon is NOT asked here: it is the main_phase plan variant (one entry per legal library Demon + "(no fetch)", line verb `sacnamed=`), whose pin suppresses the tutor dialog | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `sacrifice` (reuse: **Abhorrent Overlord**'s "At the beginning of your upkeep, sacrifice a creature"; INT-2) | same `g_play_sacrifice_chooser` (`source` = "Abhorrent Overlord (upkeep)") | `PerformUpkeepSacrificeCreature` (SpellEffects.h), called from `GameEngine::UpkeepTail` (and its rollout twin) -- every creature we control, the Overlord included; one creature = forced, no prompt. Autonomous play consumes the previous turn's searched pin (`Plan::demon_trigger_choice` high byte -> `GameState::scripted_demon_trigger`) | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `sacrifice` (reuse: **Mycoloth's DEVOUR victims**, CR 702.81) | same `g_play_sacrifice_chooser` | `ApplyDevourAsEnters` -> `ChooseDevourVictimIndices` (SpellEffects.h, shared by both enter sites) | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `target` (reuse: **Reaper from the Abyss**'s "Morbid -- At the beginning of each end step, if a creature died this turn, destroy target non-Demon creature"; Shadowborn INT-2, 2026-11-03) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = "Reaper from the Abyss") | `PerformEndStepMorbidDestroy` (SpellEffects.h), called from `GameEngine::EndStep` (and its rollout twin) -- MANDATORY; legal set = EVERY non-Demon creature on the battlefield, BOTH sides (the goldfish opponent's spawns, and our own Apostles / Harpies when there is no spawn); a single legal target is forced, none removes the trigger. Default = the searched rank (`Plan::demon_trigger_choice` low byte) into the identity-folded class list | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Saga chapter targets** -- World War Hulk II "three +1/+1 counters on target creature you control" and III "double its power and toughness") | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`) | `FireSagaChapter` -> `ChooseSagaChapterTargetIndex` (SpellEffects.h, shared) | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Kiora Bests the Sea God III** -- "Gain control of target permanent an opponent controls. Untap it."; Sea Creatures I3, 2026-11-17) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = "Kiora Bests the Sea God (Chapter III)") | `FireSagaChapter` -> `PerformSagaSteal` -> `ChooseSagaChapterTargetFrom` (SpellEffects.h, shared by executor and rollout) -- the FULL rules-legal list (`SagaStealCandidates`: every opposing permanent an ability may target, lands included), NOT the provider's folded steal list; the searched pick preselected; one legal target = forced, no prompt; none = the chapter does nothing and Kiora is still sacrificed | `WriteTargetDecisionJson` with a `loyalty` prompt ("taken under your control") | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Confusion in the Ranks** -- "Whenever an artifact, creature, or enchantment enters, its controller chooses target permanent another player controls that shares a card type with it. Exchange control of those permanents."; control batch 5 P27, 2026-12-25) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = the watcher's name, prompt "exchange <entrant> for target permanent another player controls") | `FireExchangeWatchersFor` (SpellEffects.h, from every enter route, shared by executor and rollout) -- asked only when the ENTRANT's controller is seat 0 (the human), once per exchange trigger, all targets up front (CR 603.3d); the FULL rules-legal list (`ExchangeCandidates`: every permanent another player controls sharing a card type with the entrant, targetable by the watcher's controller), NOT the provider's folded list; the searched pin (or `ExchangeTargetPick`) preselected; one legal target = forced, no prompt; none = the trigger is removed | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Phylath, World Sculptor's landfall** -- "put four +1/+1 counters on target Plant you control"; Landfall 2026-10-15) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = "Phylath, World Sculptor (landfall)") | `ResolveLandfallTargetCounters` (SpellEffects.h), reached from the ONE landfall chokepoint `OnLandEntered` -- i.e. from `PlayLandFromHand` (every played land), `EnterLand` (every put land) and `FireEtbWatchers` (a land through the enter cascade), shared executor+rollout. Legal set = EVERY Plant we control (never the engine's identity-folded classes); a single legal Plant is forced and not prompted; under a simultaneous Genesis Wave only a Plant that existed when the lands entered is legal (CR 603.3d). Default = the engine's pick: the searched policy rank (`Plan::landfall_target_choice`) into `DecisionProvider::LandfallCounterTargetOrder` | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Terastodon's ETB victims** -- "destroy up to three target noncreature permanents. For each permanent put into a graveyard this way, its controller creates a 3/3 green Elephant"; Landfall sweep gi12, 2026-10-16) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = "Terastodon", the prompt names the pick "target n of K") | `AskHumanEtbDestroyVictims` (SpellEffects.h), from `FireOwnEtbTriggers` (shared executor+rollout; a cast and every put path alike). K stays the menu's `x` fan for a cast (the provider's projection for a put); the human then picks K targets ONE AT A TIME from EVERY noncreature permanent not yet targeted, both sides (an opponent's victim gives the OPPONENT the Elephant); a pick is not asked when it is forced (no more legal permanents than picks left). Default of each pick = the USER's rule's next victim (`EtbDestroyVictimClass`: Forests first, tapped before untapped) -- so an unanswered frame destroys exactly what the autonomous loop destroys, in the same order; the SEARCH keeps that rule | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `main_phase` (reuse: **Maze's End**'s "{3}, {T}, Return this land to its owner's hand: Search your library for a Gate card, put it onto the battlefield, then shuffle. If you control ten or more Gates with different names, you win the game"; Maze's End I1, 2026-11-17) | -- (plans, no chooser) | `CollectActions`' TapTutorPut emission (Seahunter's route, library filter read off the source's params by `TapTutorPutLibraryCandidate`): one `ActivatePermAbility` per distinct legal Gate name plus the fail-to-find (`kTutorDeclineTarget`), the name on `Action::tutor_target`; human play skips the provider (no win fold), so every name and the decline are offered; `ApplyPermAbility` pays the return-to-hand cost, puts the Gate through `EnterLand` and runs the win check | `WriteDecisionJson` | `renderBoard` (the activation menu names the Gate) | board |
| `x_value` (NEW kind `etb_tap_draw`: **Guild Summit**'s ETB "you may tap any number of untapped Gates you control. Draw a card for each Gate tapped this way"; Maze's End I1, 2026-11-17) + `target` (reuse, which Gates) | `g_play_x_value_chooser` (`target` 5) then `g_play_loyalty_chooser` (`source` = "Guild Summit", `prompt` = "tap (draw a card)"), both paused during search | `FireOwnEtbTriggersBody` (SpellEffects.h; shared executor + rollout/viewer apply): human play gets no count variants, so the unpinned entry asks the count (default = the provider's `EtbTapSubtypeDrawDefault`), then each Gate ONE AT A TIME from every untapped Gate not yet chosen (default = `EtbTapSubtypeOrder`, mana-source rank, least valuable first) | `WriteXValueDecisionJson` (`x_kind` `etb_tap_draw`) then `WriteTargetDecisionJson` with a `loyalty` prompt | `xValuePanelHtml` (`etb_tap_draw` buttons) then `promptPanelHtml` (`d.loyalty`) | modal, then board |
| `x_value` (NEW kind `may_draw_upkeep`: **Arcane Denial**'s delayed trigger "Its controller may draw up to two cards at the beginning of the next turn's upkeep"; P25, 2026-12-25) | `g_play_x_value_chooser` (`target` 6), paused during search | `ResolvePendingUpkeepDraws` (SpellEffects.h; shared executor + rollout/viewer apply, the top of the upkeep): human play gets no boundary-fan pin, so the unpinned upkeep asks the count from 0..min(owed, library), default = the provider's `UpkeepMayDrawDefault` (draw the most). The caster's mandatory "you draw a card" is not a decision | `WriteXValueDecisionJson` (`x_kind` `may_draw_upkeep`, `library_size`) | `xValuePanelHtml` (`may_draw_upkeep` buttons, most first) | modal |
| `main_phase` (reuse: **Archdruid's Charm** mode 1 "Search your library for a creature or land card ... onto the battlefield tapped if it's a land card. Otherwise, put it into your hand"; Maze's End I1, 2026-11-17) | -- (plans, no chooser) | the Crop Rotation route (`tutor_land_to_battlefield`): the find is the searched tutor axis (`Plan::tutor_choice` -> `PerformLandTutorToBattlefield`), the deck provider's `TutorCandidates` ORDERS every distinct legal name (width 64; human play unpruned) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (reuse: **Archdruid's Charm** mode 3 "Exile target artifact or enchantment"; Maze's End I1b, 2026-11-17) | -- (plans, no chooser) | `CollectActions`' ARCHDRUID'S CHARM MODE 3 post-pass: one cast variant per legal artifact/enchantment on the battlefield (either side), pinned on `Action::tutor_target` "AX<n>" (`ModalExileArtEnchPin`), resolved by `PerformLandTutorToBattlefield` (exile if still legal, else nothing; no search, no shuffle); `#AX` rides both plan signatures. Offered in HUMAN play (and `DecisionUnpruned`); `MazesEndProvider::OffersModalExileArtEnch` withholds it autonomously (the passive opponent has no artifact/enchantment, so every target is our own) | `WriteDecisionJson` (label `SummarizePlan`: "(exile <name> #n)") | `renderBoard` | board |
| `choose_color` (reuse: the CLB Gates' "As this land enters, choose a color other than <X>" -- **Sea Gate**, **Manor Gate**, **Cliffgate**, **Citadel Gate**, **Black Dragon Gate** -- and **Thran Portal**'s "As this land enters, choose a basic land type"; Maze's End I2, 2026-11-17) | `g_play_etb_color_chooser` (unchanged) | `LockEtbChosenColor` (SpellEffects.h), called from the land drop (`PlayLandCore`, LandPlay.cpp) and every effect put (`EnterLand`) -- the land counterpart of the Coldsteel block, which land entries never reach. Menu = `EtbColorMenu` (the CLB Gates exclude their printed colour; Thran Portal's five colours stand for Plains/Island/Swamp/Mountain/Forest, the event names the type). Autonomous play SEARCHES it (the land-entry pin: one land option per admitted colour, `Plan::rad_mode`; a Maze's End fetch variant per colour, `chosen_x` = colour + 1; `MazesEndProvider` admits the colours the list spends); human play gets no variants, so the unpinned entry asks here | `WriteEtbColorDecisionJson` (unchanged) | `chooseColorPanelHtml` (unchanged) | modal |
| `dig` (reuse: **Gateway Plaza**'s "When this land enters, sacrifice it unless you pay {1}"; Maze's End I2, 2026-11-17) | `g_play_dig_chooser` (unchanged; the Mihail "pay {1}" shape) | `ResolveEtbSacUnlessPay` (SpellEffects.h), at every land-entry route (`PlayLandCore`, `EnterLand`), after Amulet of Vigor's untap: asked ONLY when the {1} is affordable (else the forced sacrifice) -- one examined card (the Plaza), legal {0}: 0 = pay, -1 = sacrifice; source "Gateway Plaza (pay {1} or sacrifice it)". Autonomous play SEARCHES it (land-entry pin 1 = pay / 0 = sacrifice; no variants in human play) | `WriteDigDecisionJson` (per-source note, 2026-11-19) | `digPanelHtml` via `LineBuild.digPrompt` (its own wording, 2026-11-19; it used to read as a generic "look at the top N" dig) | modal |
| `dig` (reuse: **Burgeoning** "Whenever an opponent plays a land, you may put a land card from your hand onto the battlefield"; Maze's End I3, 2026-11-17) | `g_play_dig_chooser` (`source` "Burgeoning (opponent played a land)") | `ResolveBurgeoningTriggers` (SpellEffects.h), from `ResolvePassiveOpponentLandTurn` (both worlds) after the opponent's land PLAY, once per Burgeoning we control; `examined` = one card per distinct land name in hand, legal = all, -1 = put nothing. The land enters under OUR control through `EnterLand` (its own colour / Plaza prompts follow at the entry). Autonomous play SEARCHES it (the crossing-land pin, `Plan::crossing_land_choice`; one rank per (land, as-enters value) plus none) | `WriteDigDecisionJson` (per-source note, 2026-11-19) | `digPanelHtml` via `LineBuild.digPrompt` (its own wording, 2026-11-19; it used to read as a generic "look at the top N" dig) | modal |
| `dig` (reuse: **Manabond** "At the beginning of your end step, you may reveal your hand and put all land cards from it onto the battlefield. If you do, discard your hand."; Maze's End I3, 2026-11-17) | `g_play_dig_chooser` (`source` "Manabond (end step): put N land(s), discard M card(s)") | `PerformEndStepManabond` (SpellEffects.h, both worlds' end step, before Abiding Grace); one examined card (Manabond), legal {0}: 0 = reveal and dump, -1 = decline; asked per copy while the hand is non-empty. Default = yes with a land in hand. Autonomous play SEARCHES it (the crossing-land pin) | `WriteDigDecisionJson` (per-source note, 2026-11-19) | `digPanelHtml` via `LineBuild.digPrompt` (its own wording, 2026-11-19; it used to read as a generic "look at the top N" dig) | modal |
| `main_phase` (reuse + NEW GUI kick-count dialog: **Joraga Warcaller**'s MULTIKICKER {1}{G} and **Galadhrim Brigade**'s SQUAD {1}{G} -- "pay an additional cost any number of times as you cast this spell"; Elves, 2026-11-26) | -- (plans, no chooser) | `CollectActions`' MULTIKICKER / SQUAD block: one `CastFromHand` variant per kick count K = 1..kmax (`Action::kicked` + `Action::kick_count`, the DB's "<name> (Kicked xK)" face, printed + K x the repeat cost) beside the plain K = 0 cast; human play and `MTG_UNPRUNED=replicate` skip `DecisionProvider::MultikickCounts`, so EVERY K is offered. Both cast sites swap in the face (`KickedFaceFor`); Warcaller enters with K +1/+1 counters, Brigade's enter trigger makes K token copies (`ResolveSquadCopies`) | `WriteDecisionJson`: `kicked`, `kick_count`, `kicked_cost_mv` (K x the repeat MV) per plan action, plus top-level `multikick_max` / `multikick_cost_mv` ({card: K} / {card: per-kick MV}) read off the FULL enumeration, since `plans` is a capped/collapsed subset with gaps (seed 1 T4 listed Warcaller-alone only at K=1 and K=5); `CheckLine` names the face `kicked=<name> xK`, the `**` step `+kickedx<K>` | the hand thumb's kicker badge ("⊕ kick…", then "⊕ kicked ×K (+mana)") opens a #decpanel dialog "<Card>: how many times to kick?" with one button per K = 0..`multikick_max` (fallback: the largest `kick_count` in `plans`), each priced K x the per-kick MV; choosing K is `LB.setKickCount(plan, name, kind, k, which)` (queues the cast if none is, K = 0 = unkicked; one button row per queued copy), Cancel changes nothing. USER 2026-11-27 replaced the click-to-cycle ("non-intuitive ... better just to pop up a dialog"); the single-kicker badge still toggles (`LB.toggleKicker`) | board |
| `main_phase` (reuse: **Cyclonic Rift**'s OVERLOAD {6}{U} -- an ALTERNATIVE cost, "change 'target' to 'each'"; P23, control decks batch 5) | -- (plans, no chooser; the normal cast's single target is Sink into Stupor's board-click `target` at resolution) | `CollectActions`' OVERLOAD block (ahead of the target gate, since the overloaded face has no target): one `CastFromHand` variant with `Action::kicked` (the DB's "<name> (Overloaded)" face, cost = the overload cost, reducers applied to it) beside the single-target cast; human play always gets it, the search drops it only by the sound no-op fold (`OverloadNoopUnobserved`). Both cast sites swap in the face (`KickedFaceFor`); it resolves `PerformBounceAllOppNonland` | `WriteDecisionJson`: `kicked`, `"verb": "overload"` (never "kick"), `overload_cost_mv`; `CheckLine` names it `kicked=<name>` (the kicked axis), the `**` step `+kicked` | the hand thumb's badge reads "✶ overload" / "✶ overloaded" (not "⊕ kicked"; `overloadSources`), toggled by `LB.toggleKicker`; the plan chip reads "✶ overloaded" | board |
| `target` (reuse: **Immaculate Magistrate**'s "{T}: Put a +1/+1 counter on target creature for each Elf you control"; Elves, 2026-11-26) | `g_play_target_chooser` (unchanged; the Kessig Wolf Run TapTargetPump route) | `ApplyPermAbility`'s TapTargetPump branch (`tap_target_counters_per_subtype`): the target is asked on the LIVE battlefield at activation (`ChooseTapTargetPumpTargetAtActivation`), so a creature cast earlier in the same line is a legal pick; N = Elves we control at resolution, put through `PutPlusCounters`. The activation itself is the verbless `act=Immaculate Magistrate` | `WriteTargetDecisionJson` | board click | board |
| `dig` (reuse: **Leaf-Crowned Visionary**'s "Whenever you cast an Elf spell, you may pay {G}. If you do, draw a card"; Elves, 2026-11-26) | `g_play_dig_chooser` (unchanged; the Emperor Mihail II "pay {1}" shape) | `FireOnCastTriggers` (SpellEffects.h, every cast site of both worlds), once per Visionary per Elf cast: asked ONLY when the {G} is payable (a probe payment); one examined card (the cast Elf), legal {0}: 0 = pay and draw, -1 = decline; source "Leaf-Crowned Visionary (Elf cast: pay {G} to draw a card)". Autonomous play SEARCHES it (the shared Mihail ordinal pin `Plan::mihail_pay_choice`; unpinned = decline) | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `main_phase` (reuse: **Elvish Clancaller**'s "{4}{G}{G}, {T}: Search your library for a card named Elvish Clancaller, put it onto the battlefield, then shuffle"; Elves, 2026-11-26) | -- (plans, no chooser) | Seahunter's TapTutorPut emission with the `wish_requires_name` library filter (`TapTutorPutLibraryCandidate`, `PerformTutorToBattlefield`): one `ActivatePermAbility` for the named card plus the fail-to-find | `WriteDecisionJson` | `renderBoard` (the activation menu names the find) | board |
| `main_phase` (reuse: **Allosaurus Shepherd**'s "{4}{G}{G}: Until end of turn, each Elf creature you control has base power and toughness 5/5"; Elves, 2026-11-26) | -- (plans, no chooser) | `CollectActions`' ModeSpec table (`PermAbilityMode::TeamBasePT`, a single emission, no {T}); applied in the trailing activation pass after the plan's casts; `ResolveTeamBasePT` (layer 7b set as an until-EOT delta, `Permanent::temp_base_set`) | `WriteDecisionJson`: `activate: true`, `act_label`; the line token is the generic `act=Allosaurus Shepherd` (a hand copy stays `cast=`) | board activation | board |
| `dig` (reuse: **Maze's End OFF the main phase** -- respond to a Manabond / Burgeoning trigger that redeploys it, bank a Gate after an off-main put, and the off-main WIN; Maze's End P6 2026-11-18, the win prompt 2026-11-19, USER: *"The reference there didn't give me a choice on whether to activate Maze's End at the end."*) | `g_play_dig_chooser` (`source` "Maze's End: activate <when> (search for a Gate)?"; <when> = "in response to Manabond" / "in response to Burgeoning" / "with no redeploy, after ..." / "now, off the main phase -- a fetch here WINS the game") | `MazeOffMainRespond` / `MazeOffMainBank` / `TryOffMainAltWinActivation` (SpellEffects.h, both worlds; asked only under `MazeOffMainHumanAsks`). `examined` = every fetchable Gate name (the UNPRUNED menu in human play), -1 = don't activate. The win prompt is asked only when a fetch wins; its default is the Gate the autonomous dominance fold takes (first payable copy, first winning name), so a reference recorded before it replays to the same win from `heuristic_default`. A decline at the win prompt is remembered for that board (`MazeHumanDeclinedBoard`), so the bank that follows and GameEngine's later win check do not re-ask the same question | `WriteDigDecisionJson` ("Maze's End: activate" note) | `digPanelHtml` via `LineBuild.digPrompt` | modal |
| `main_phase` (reuse: **Heap Gate**'s "{1}, {T}, Tap an untapped Gate you control: Create a Treasure token"; Maze's End I4, 2026-11-17) + `target` (reuse, which Gate pays the tap cost) | -- (plans) then `g_play_loyalty_chooser` (`source` = "Heap Gate", `prompt` = "tap (cost: Tap an untapped Gate you control)") | `CollectActions`' generic ModeSpec emission (`PermAbilityMode::TapTreasure`; live only with ANOTHER untapped Gate and the {1} payable once the source and that Gate are debited); the apply (both worlds) taps the source, then `PayActivationOtherTap` taps the other Gate -- asked on the board when more than one is eligible, default = the deck's Gate tap order (`MazesEndProvider::EtbTapSubtypeOrder`) -- then pays the {1}; `ApplyPermAbility` creates the Treasure | `WriteDecisionJson`, then `WriteTargetDecisionJson` with a `loyalty` prompt | `renderBoard`, then `promptPanelHtml` (`d.loyalty`) | board |
| `main_phase` (reuse: **Talon Gates of Madara**'s "{4}: Put this card from your hand onto the battlefield"; Maze's End I4, 2026-11-17) | -- (plans, no chooser) | the Channel kind (the Transmute precedent): one action per distinct hand name carrying `hand_put_self_cost`, offered in our main phases; both worlds check the card is still in hand, pay, then `ApplyHandPutSelf` (EnterLand under us; not a land drop). The plan JSON flags `"channel": true, "hand_put": true`; line verb `channel=` | `WriteDecisionJson` (label "put onto the battlefield from hand") | the hand card's channel badge reads "put" (`channelSources`) | board |
| `land_entry` (reuse: **The Black Gate**'s "As The Black Gate enters, you may pay 3 life. If you don't, it enters tapped."; Maze's End I2, 2026-11-17) | `g_play_land_entry_chooser` (unchanged) | the shock-land route (`etb_pay_life_to_untap`), judged for the entering land's controller; not asked under a Gond Gate (`LandEntryHasChoice` false: the Gate enters untapped whatever is paid) | `WriteLandEntryDecisionJson` (unchanged) | `landEntryPanelHtml` (unchanged) | modal |
| `target` (reuse: **Ulamog, the Ceaseless Hunger's cast trigger** -- "When you cast this spell, exile two target permanents" -- and **Ulamog, the Infinite Gyre's** "destroy target permanent"; MANDATORY cast triggers over EVERY permanent, both sides; Unpredictable Cyclone 2026-10-27) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = the Ulamog, the prompt names the pick "target permanent n of N") | `ChooseCastTriggerTargets` (SpellEffects.h), called where the trigger is put on the stack -- `EffectHandler::PushCastTriggers` (executor: hand casts and every `PushFreeCast`) and `apply_one`'s inline cast-trigger block (`ApplyPlan` / the viewer / claude-play / the rollout) -- one pick per target from EVERY permanent not yet picked; a forced pick (legal == picks left) is not prompted; fewer legal permanents than targets -> the trigger is removed (no prompt). Default of each pick = the engine's option: the searched rank (`Plan::cast_trigger_target_choice`) into the multisets of identity-folded classes in `DecisionProvider::CastTriggerTargetOrder`'s order (the opponent's permanents first) | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Raggadragga, Goreguts Boss's cast trigger** -- "Whenever you cast a spell, if at least seven mana was spent to cast it, untap target creature. It gets +7/+7 and gains trample until end of turn"; MANDATORY, any creature either side, shroud honoured; Boars I3b) | `g_play_loyalty_chooser` (`source` = Raggadragga, the prompt says "untapped and pumped until end of turn (target creature -- mandatory)") | `ChooseCastTriggerTargets(..., untap_pump=true)` (SpellEffects.h), called from the shared `FireOnCastTriggers` (every cast site, both worlds) when `mana_spent >= 7`; one pick over EVERY legal creature (the search folds the opponent's away, the human sees them); a forced pick is not prompted. Asked ONCE PER TRIGGER INSTANCE (two qualifying casts = two prompts; Boars I4c). Default = that instance's digit of the searched per-instance rank (`Plan::cast_trigger_target_choice`, `UntapPumpRankFor`) over identity-folded creature classes in `DecisionProvider::UntapPumpTargetOrder`'s order (a tapped mana creature first) | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Hullbreaker Horror's cast trigger** -- "Whenever you cast a spell, choose up to one -- return target spell you don't control / target nonland permanent to its owner's hand" -- and **Brinelin, the Moon Kraken's** ETB + MV>=6 cast trigger "you may return target nonland permanent to its owner's hand"; OPTIONAL, either side; Sea Creatures I4, 2026-11-17) | `g_play_target_chooser` (`TargetChooser`, the source's def; `min_targets` 0, so the protocol offers "(no target)" = decline) | `FireBounceTriggerInstance` (SpellEffects.h), called from the shared `FireOnCastTriggers` (every cast site, both worlds) and from `DrainPendingEtbBounces` (Brinelin's ETB, after the legend rule, both worlds). The human sees the FULL legal set: every nonland permanent either side (shroud / opponent-hexproof honoured, a legend-rule loser excluded) plus, for Hullbreaker, each opponent spell on the stack (kind 2; never present in a goldfish). Asked ONCE PER TRIGGER INSTANCE. Default = the engine's option (the instance's digit of `Plan::cast_trigger_target_choice` over DECLINE + identity-folded own classes; no pin = decline). Autonomous Sea Creatures play declines every instance (`SeaCreaturesProvider::BounceTriggerDeclineOnly`, USER 2026-11-16; `MTG_SEA_HULLBREAKER_DECLINE` / `MTG_SEA_BRINELIN_DECLINE`=0 search it) | `WriteTargetDecisionJson` (`remove_desc` names the return and the decline option) | `promptPanelHtml` (`min_targets===0` -> "(no target)") | board |
| `target` (reuse: **Magnetic Theft**, "Attach target Equipment to target creature. (Control of the Equipment doesn't change.)"; Colossus Hammer 2026-10-17) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = "Magnetic Theft", asked TWICE in sequence: first the Equipment -- prompt "the Equipment to attach ...", legal set = every Equipment we control that has at least one legal host, an attached one MOVES, a loose Lizard Blades included (reconfigure, CR 301.5c) -- then the creature, prompt "receives <Equipment>", legal set = every creature we control that the chosen Equipment may target, never the Equipment itself) | `ResolveAttachTargetEquipment` (SpellEffects.h; the ONE resolver for EffectHandler's executor branch and TurnSolver's apply_one, so `ApplyPlan` -- claude-play and the viewer -- asks here). Default of each pick = the SEARCHED pair (Action::attach_equip_id / enchant_target -- one plan variant per pair for the engine); a forced pick (one legal option) is not prompted; both targets re-checked at resolution (CR 608.2b). The plan JSON flags the cast `trick: true` (no queue-time enchant dialog -- `enchantTargetsFor` and the variant-sub pass skip it) and carries `attach_equip` / `attach_equip_name` (+ `attach_equip_label` for same-named pieces); `CheckLine` adds no enchant sub for it, so the pair variants collapse to one representative and the human picks on the board. No verb: `cast=Magnetic Theft` | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `target` (reuse: **Captivating Vampire**'s steal -- "Tap five untapped Vampires you control: Gain control of target creature"; Vampires B 2026-10-18) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`; `source` = "Captivating Vampire", asked in SEQUENCE: first the creature -- prompt "taken under your control (it becomes a Vampire)", legal set = every creature we do not control (own creatures are a legal no-op, excluded on the Bolas -2 precedent, disclosed); a single legal creature is forced, not prompted -- then the FIVE BODIES that pay the cost, one prompt each "tapped to pay its cost (k of 5)", legal set = every untapped Vampire we control not yet picked, summoning-sick ones and Captivating itself included (no {T} in the cost); when the remaining legal bodies are exactly the ones still owed they are forced, not prompted) | `ApplyPermAbility(TapSubtypeSteal)` -> `PayTapSubtypeCost` (SpellEffects.h, the ONE payer both trailing passes reach -- so `ApplyPlan`, claude-play and the viewer ask here). Target before cost (CR 601.2c, then 601.2h). Default of each pick = the SEARCHED pin (Action::enchant_target + the interned tap spec) when the plan carries one, else the largest creature / the first non-attacking body. The search itself branches one variant per (target class x tap-set class vector) | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `dig` (reuse: the **attack HOLD** -- "attack with X?" for a creature the deck's provider names under `DecisionProvider::MayDeclineAttack`; Stuffy Doll step 9e, 2026-11-18: a Guilty-Conscience-enchanted, non-indestructible creature of ours) | `g_play_dig_chooser` (`source` carries `(may attack)` and names the creature) | `AskHumanAttackHolds` (Combat.cpp), called by the real declaration `AIEngine::DeclareAttackers` before `DeclareAttackerIndices` (never in a rollout; the chooser is nulled in every search scope); asked once per creature that can attack, would attack (`AttackWith`) and the hook names; `examined[0]` is that creature; 0 attacks, -1 keeps it home (a hold code at the front of `GameState::scripted_combat_reflect`, the searched hold's own encoding, refused by `AttackWith` and by the `--force-attackers` pin). Default = attack; on a `--force-attackers` replay turn, the recorded declaration (absent = held). No hook -> no prompt (every other deck) | `WriteDigDecisionJson` (`(may attack)` note) | `digPanelHtml` (`(may attack)` branch: the creature tile = Attack, "Keep it home") | modal |
| `dig` (reuse: **Militia's Pride attack payment**, Kithkin 2026-11-06) | `g_play_dig_chooser` (`source` carries `(attack pay)` and names the declared attacker) | `FireMilitiaPrideTokens` (SpellEffects.h, shared executor and rollout); asked once for each affordable Pride × declared nontoken attacker trigger, `examined[0]` is that attacker; 0 pays {W}, -1 declines. The selected trigger creates a tapped and attacking 1/1 white Kithkin Soldier token. Default = the searched payment count (`Plan::militia_pride_pay_choice`) when present, otherwise decline | `WriteDigDecisionJson` (`(attack pay)` note) | `digPanelHtml` (`(attack pay)` branch) | modal |
| `dig` (reuse: **Ilharg, the Raze-Boar's death clause** -- "When Ilharg dies ..., you may put it into its owner's library third from the top"; Boars I5b 2026-11-13) | `g_play_dig_chooser` (`source` carries `(dies to library)` and names the position) | `ResolveDiesToLibraryPosition` (SpellEffects.h), from the shared `OnCreatureDies` (every death site, both worlds: the legend rule, an emerge sacrifice, any other sacrifice); `examined[0]` is the card that just died (already in the graveyard), legal {0}; 0 puts it into the library at index min(2, size) ("fewer than two cards -> the bottom"), -1 leaves it. Default = the searched answer when the death is pinned (Action::dies_tuck on the cast that killed it, or Plan::attack_put_choice's tuck bit for an attack put's legend-rule loser), otherwise `DecisionProvider::DiesTuckDefault` (tuck unless another copy stays on our battlefield). The EXILE half is not wired (D3 PROVISIONAL) | `WriteDigDecisionJson` (`(dies to library)` note) | `digPanelHtml` (`(dies to library)` branch: the dead card + "Leave it in the graveyard") | modal |
| `dig` (reuse: **Bloodline Keeper's IN-COMBAT transform** -- "{B}: Transform this creature. Activate only if you control five or more Vampires", in the declare-attackers window after Mavren Fein's attack token; Vampires B 2026-10-18) | `g_play_dig_chooser` (`source` carries "(combat transform)") | `ApplyCombatTransforms` (SpellEffects.h, shared executor+rollout, right after the aura-swap window and before any power is read); `examined` = the Keepers that could transform right now (restriction met, {B} affordable -- probed on a copy), -1 = keep it, re-asked after each. Default = -1 (KEEP): the engine transforms in combat only when its search pinned it (`Plan::combat_transform_choice`), so an unpinned window holds | `WriteDigDecisionJson` (the "(combat transform)" note: pay-{B}-now wording) | `digPanelHtml` ("(combat transform)" branch: Keeper tiles + "Keep it") | modal |
| `main_phase` (reuse: **land-drop POSITION** -- "cast the landfall payoff, THEN play the land", first / after a landfall cast / after all casts; Landfall 2026-10-15) | -- (plans, no chooser) | `TurnSolver::ApplyPlan` -> `ApplyPlanDirect` defers a `Plan::land_slot != 0` land through the Karoo deferral path (`karoo_deferred`) and plays it right after the k-th landfall-watcher cast (the slot hook in `apply_plan_actions`) or after all the casts (-1); AIEngine::TakeTurn mirrors it (`exec_slot_hook`) | plan JSON carries `"land_after_casts": true` (-1) or `"land_slot": k` (only when set); the summary reads "land=X (after the casts)" / "land=X (after <watcher>)"; line verbs `landafter=<name>` (-1) and the `landat=<k>` / `landat=all` modifier (k = the line's casts before the land, click order; CheckLine maps it onto the watcher count -- cast k must put a landfall watcher); `land=` stays land-FIRST, so saved references replay unchanged; CheckLine matches the position exactly. Since 2026-10-16 (Landfall sweep flags 1-2) a position whose casts BEFORE the land cannot be paid without it is not enumerated, and CheckLine grades such a `landat=<k>` line Illegal (its first k casts are paid on the board without the land); the menu hides a positioned plan whose apply reaches the exact state of the `landafter=` plan over the same casts (`PositionedLandTwinIndex`; hidden, real index kept) | `linebuild.js` `queueCard` marks a land queued AFTER a cast `after` when the decision offers any positioned plan (`offersLandAfter`); `encodeLine` derives the position from the queue (`landPosition`): after every cast -> `landafter=` (top: `landat=all`), between casts -> `landat=<k>` | board |
| `main_phase` (reuse: **land-drop SOURCE** -- Courser of Kruphix's "you may play lands from the top of your library"; Landfall 2026-10-15) | -- (plans, no chooser) | `EnumeratePlansWithLandUncached` adds the library TOP as its OWN land option (`Plan::land_from_top`; never folded into a same-name hand land); `TurnSolver::ApplyPlan` -> `ApplyPlanDirect` plays it through `PlayLandByName(..., from_top)` -> `PlayLandFromLibraryTop` (the hand drop's own body); AIEngine::TakeTurn mirrors it via `TryPlaySpecificLand(..., from_top)` | board context carries `me.library_top` `{name, number, kind, playable_land}` ONLY while a revealer is ours (LibraryTopVisible); plan JSON carries `"land_from_top": true` (only when set); the summary reads "land=X (from library top)"; line verb `landtop=<name>` (`land=`/`landafter=` stay HAND copies, so saved references replay unchanged), timing modifier `landat=all`; CheckLine matches the source exactly | `index.html` renders the top face-up on the library pile and a click on a playable top land calls `queueCard(..., fromTop)`; `linebuild.js` `queueCard` keys the land toggle on (name, source), caps the top at 1 (`topLandOffered`), `encodeLine` writes `landtop=` (+ `landat=all` when after), `stampPlanNums` stamps `library_top.number` | board |
| `main_phase` (reuse: **land-drop SOURCE: the GRAVEYARD** -- Crucible of Worlds / Icetill Explorer's "you may play lands from your graveyard"; control-deck batch P6 2026-12-25) | -- (plans, no chooser) | `EnumeratePlansWithLandUncached` adds each distinct playable GRAVEYARD land name as its own land option (`Plan::land_from_gy`; identical copies fold to one option by name, never folded into a same-name hand or top land; the fetch fan, crack-on-play and Karoo self-bounce prune apply exactly as for a hand land); `ApplyPlanDirect` plays it through `PlayLandByName(..., from_gy)` -> `PlayLandFromGraveyard` (the hand drop's own body; the copy is `PlayableGraveyardLandIndex`); AIEngine::TakeTurn mirrors it via `TryPlaySpecificLand(..., from_top=false, from_gy)` | board context carries `me.playable_graveyard_lands` (distinct names) ONLY while a play-from-graveyard permanent is ours (`GyLandPlayStaticSource`); plan JSON carries `"land_from_gy": true` (only when set); the summary reads "land=X (from graveyard)"; line verb `landgy=<name>`, timing modifier `landat=`; CheckLine matches the source exactly | `index.html` badges a playable graveyard land in the Graveyard zone (`data-gyland`) and a click calls `queueCard(..., fromTop=false, fromGy=true)`; `linebuild.js` `queueCard` keys the land toggle on (name, source), caps the name at 1 per segment (`gyLandOffered`), `encodeLine`/`sequenceToken` write `landgy=`; `stampPlanNums` leaves it unstamped (the engine picks the copy, so a same-line land Aura on it is not offered -- queue it in the next segment) | board |
| `main_phase` (reuse: **Remand's target spell** -- "Counter target spell ... put it into its owner's hand ... Draw a card", aimed at one of OUR OWN spells, the only legal target against a passive opponent; 2026-10-17) | -- (plans, no chooser) | CollectActions' REMAND post-pass emits one plan variant per legal target spell (`Action::remand_by` on the TARGET's cast, cost = both bills); `TurnSolver::ApplyPlan` -> `apply_one` casts X, then the shared `CastAndResolveRemand` (X back to hand unless it can't be countered, the Remand draws); AIEngine::CastSpellFromHand mirrors it | plan JSON: the action carries `"remand_by"` + `"remand_slot"`, the plan's `casts` lists X AND the Remand; the summary reads "X + Remand on it (back to hand; draw a card)"; a hand-built line is declared `cast=X;cast=Remand` and CheckLine's `remand` sub ("Remand target") picks the target when the line casts more than one spell. After the Remand's draw the human re-decides (the cantrip stop), which is where a returned X is recast. REMAND-ON-REMAND (2026-10-28; a deck opts in via `AdmitRemandOnRemand`, Cyclone at ceiling >= 2): the variant also carries `"remand_chain_by"` (Remand A on X, `remand_by` = B on A; X resolves, A back to hand, B draws), its `casts` list X, A and B, the summary reads "X + Remand on it + Remand on that Remand (X resolves; ...)", the line is declared `cast=X;cast=Remand;cast=Remand`. A goldfish_inert card a deck admits as a Remand-ONLY target (`AdmitRemandOnlyCast`, Cyclone's Toxic Deluge behind MTG_CYCLONE_REMAND_INERT) appears only as "X + Remand on it" | no GUI code: clicking the Remand queues it like any hand card, and the generic dimension dialog asks the `remand` sub | board |
| `main_phase` (reuse: **Stroke of Genius**'s "Target player draws X cards" -- WHO draws; AccomplishedAlchemist 2026-10-18, X moved OUT of the plan 2026-10-19) | -- (plans, no chooser) | `CollectActions`' DrawX branch emits one cast variant per (target, X) (`Action::draw_target` 0 = you, 1 = the opponent). Under `HumanPlayActive()` `DrawXCandidates` returns ONE representative per target (opponent: the minimal lethal X when affordable, else X = 0; you: X = 1, or 0 when nothing is drawable/affordable) -- the real X is the `x_value` decision below. `ApplyPlanDirect` / `ResolveDrawX` resolve both through `PerformDrawX` (opponent: `opponentdeck::ForcedDraw`, the deck-out; you: a plain-cantrip draw, an over-draw loses) | plan JSON carries `"x"` (the representative) and `"draw_target": "self"|"opponent"`; under human play the summary reads "Stroke of Genius (X chosen at cast) → you draw" / "(X chosen at cast; lethal X=n) → opponent draws" (autonomous / non-human contexts keep "(X=n)") | the plan list (no resolution-time board click: the target fixes X's meaning and lethality, so it is chosen with the plan; TARGET_SELF_FACE / TARGET_OPP_FACE are not consulted) | board |
| `main_phase` (reuse: **Garth One-Eye's conjured Braingeyser** and **Unite the Coalition's draw mode** -- "Target player draws X cards" / "Target player draws a card", each aimed at either player; FiveColour 2026-11-17) | -- (plans, no chooser) | `CollectActions` emits the opponent target beside the self one: a second Braingeyser `GarthActivate` with `Action::draw_target` = 1 (X auto-maxed like the self copy, or the minimal lethal X), and per Unite split S one variant per opponent share D in 1..(5-S) (`Action::draw_target` = D, the COUNT of draw picks aimed at the opponent). `DecisionProvider::OpponentDrawCandidates` keeps them only at a lethal count in autonomous play (USER 2026-11-17); under `HumanPlayActive()` every Unite share and one Braingeyser opponent variant are offered whenever an opponent library is dealt (none on a legacy-board replay). Resolved by `ApplyGarthActivate`'s `braingeyser_target` / the modal branch (`StackEntry::modal_opp_draw_picks` in the executor) through `opponentdeck::ForcedDraw` | plan JSON: the Garth opponent copy carries `"draw_target": "opponent"`, a Unite share `"opponent_draw_picks": D` (the self variants are unchanged); summaries read "Garth One-Eye: conjure Braingeyser → opponent draws X" / "Unite the Coalition (opponent draws D)"; the choose dialog's `modal` sub reads "... + the opponent draws D cards" and Braingeyser's "you draw X=n" / "the opponent draws X=n" | the plan list | board |
| `x_value` | `g_play_x_value_chooser` (`XValueChooser`; NEW 2026-10-19, AccomplishedAlchemist sweep seed 80016) | `TurnSolver::ApplyPlanDirect`'s `apply_one`, at the cast's payment of a `CardTemplate::DrawX` spell (shared executor+rollout path; nulled by `RevealLogPause` and `ComboOffApplyPause`, so search / rollout / trial applies keep the plan's X). Options = every X 0..max_x, max_x = (`AvailableManaPool`, which already credits the float, - base cost) / X pips on the CURRENT board, so X is chosen against the mana the line has left. (The enumerator's DrawX `dmax` counts the float TWICE -- harmless search over-generation, left alone for byte-identity; the human branch of `DrawXCandidates` takes it back out so a one-per-target representative is never unpayable.) Default = the minimal lethal X at the opponent (else max_x); for yourself min(max_x, library) | `WriteXValueDecisionJson`: `draw_target`, `min_x` 0, `max_x`, `lethal_x` (opponent, when known), `library_size`, `opponent_library_size` (when dealt), `heuristic_default`; reply = X ITSELF (-1 / out of range = default) on the positional --choices stream | `xValuePanelHtml` (card art + presets lethal / whole library / max / AI + a number box with a live consequence line: "decks the opponent" / "you LOSE" past your library); `commitXValue` | modal |
| `x_value` (reuse: Terastodon put via Ghalta, Natural Order, or another effect) | `g_play_x_value_chooser`, `x_kind=etb_destroy_k` | `FireOwnEtbTriggers`: when the put carries no cast-plan K, ask for 0..min(3, legal noncreature permanents) before any target picks; the provider's projection is the default. The actual targets follow as board choices. Speculative World War Hulk scoring pauses all choosers. | `WriteXValueDecisionJson` with `x_kind=etb_destroy_k` | `xValuePanelHtml` buttons 0..3 | modal |
| `main_phase` (reuse: the **⚡ Combo Off** button for **AccomplishedAlchemist**, 2026-10-20 -- the USER's go-off "after playing the lifegain you untap and tap Alchemist a whole lot to generate mana, then either cast a finishing spell like Stroke of Genius targeting the opponent or wish for the win-con") | -- (a plan, no chooser; the click's apply runs under `ComboOffApplyPause` + `ComboOffFinishScope` exactly like EDF's) | `CollectActions` emits ONE `Action::Kind::ComboRoute` ("Combo Off") when `AccomplishedAlchemistProvider::ComboOffPossible` (the rule table: LIFE + LOOP + FINISH, names like `LIFE-HAND+LOOP-UMBRA+FIN-STROKE`) fires; `AlchemistComboRouteOffer` walks the go-off on a copy (lifegain / untapper setup casts -> the closed-form `untaploop` -> the kill-fold finisher: Stroke at the opponent, or Living Wish -> Scholar -> drain). Proven -> the gate in `EnumerateMainPlans` labels it `combo_off_verified` ("win now"); rule-only -> `combo_off_offered` ("not yet proven"). The click replays the proven links as recorded PLANS (`AlchemistComboRouteApply`, all-or-nothing; a click that does not win rolls back and emits `combo_off_failed`) | plan JSON `"combo_off": true` (+ `"combo_off_verified"`, `"combo_off_rule"`), summary "cast: Combo Off route" | the generic ⚡ Combo Off button (`comboOffPlan` / the plan bar's right end); the history lists every link (each plan's summary, the untaps, the drains), never a macro | board |
| `free_cast` (**`zone:"hand"`** variant) | `g_play_free_cast_chooser` (`FreeCastChooser`) | Maelstrom Archangel's banked charge (AIEngine) **+ World War Hulk chapter I** (`PerformSagaFreeCast`) | `WriteFreeCastDecisionJson` (emits `zone` when every candidate is in hand) | `freeCastPanelHtml` `d.zone==='hand'` branch | **hand** |
| `free_cast` (**paid miracle**, `zone:"hand"`) | `g_play_free_cast_chooser` (`FreeCastPaidInfo`) | `ResolvePendingMiracle` immediately after the first real draw of each turn, including an effect draw: reveal and cast the exact drawn Temporal Mastery for `{1}{U}`, or decline. The offer is consumed at this draw and cannot be used during a later main phase. A cast pays through the ordinary spell path, uses the stack, and exiles Mastery on resolution. | `WriteFreeCastDecisionJson` with `paid_cost`, `paid_target`, `paid_outcome` | `freeCastPanelHtml` paid hand branch | modal / hand |
| `main_phase` (reuse: **WHICH card to cycle** -- Unpredictable Cyclone phase 3, 2026-10-27) | -- (plans, no chooser) | Human play (2026-10-28, USER: *"Cycling should be a plan item like any other."*; EVERY deck since 2026-10-29, USER: *"Cycling should show in plans"*): cycle seed plan actions (CollectActions, one per distinct hand cycler -- `HumanPlayCycleSources`: the provider's `DecisionProvider::SearchedCycleSources` where it searches its cycles, else every distinct hand card with cycling whose life half is payable -- pins unset, the scry and the free cast are asked at resolution), so a cycle rides in one plan with the turn's casts and land. On a deck whose provider searches its cycles (Cyclone) `AppendHumanPlayDigPlans` adds no standalone twin for those cyclers; on every other deck the standalone "cycle X to draw" plan stays at its historical index, the seed-only duplicate is dropped and every seed-bearing plan is appended after all the others (`OrderHumanCycleSeedPlans`), so no saved reference's indices move. A sacrifice-to-draw permanent (Fiery Islet or Mind Stone) keeps its standalone dig plan. The autonomous search is unchanged: a deck that does not search its cycles keeps the generic dig loop there. The plan's payment holds the colour the cycle needs (`PlanTraits::cycle_seed_pips`, `ActLineHoldMask` -- reference s8 gi7 T4 needed a manual tap before). Applied by the human DigDraw pass in `ApplyPlanDirect` after the casts -- the discard, Curator's scry prompts, `OnCardCycled`, then the draw OR Unpredictable Cyclone's replacement (`cyclone_replaced_draw`). Line verb `cycle=<name>` (`LineSpec::cycles`, matched unconditionally; `sacdraw=` for a sacrifice-to-draw), "**" step `cycle=<name>` | the summary reads "... cast: A, B, cycle X (Unpredictable Cyclone: exile until a creature, may cast it free)", or "cycle X to draw" with no replacer (`DigActionLabel`) | the hand's ↻ cycle badge QUEUES the cycle into the line (`queueCycle`); a queued cycle ends its segment (`LineBuild.segmentParts`), and is a segment of its own when the frame offers the cycle only as a standalone plan | board |
| `free_cast` (reuse: **Unpredictable Cyclone**'s "You may cast that card without paying its mana cost" -- 2026-10-27) | `g_play_free_cast_chooser` (`source` "Unpredictable Cyclone") | `cyclone_replaced_draw` (TurnSolver.cpp, the human DigDraw pass -- the path ApplyPlan runs): the walk (`WalkExileUntilSharedType`), then the offer when the hit is castable (a nonland with a legal target and a cast left); `walked` = the non-hits; 0 = cast it free, -1 = decline (the hit joins the walked cards at the bottom, random order). With a Remand in hand that the provider admits on the hit (`AdmitRemandOnFreeCast`) and can pay, a SECOND `free_cast` prompt (`source` "Remand on the free-cast X (pays its cost)", candidate = the Remand in hand, so `zone:"hand"`): 0 = cast the Remand on the hit (back to hand unless it can't be countered; draw a card), -1 = let it resolve. With a second Remand and a deck that admits Remand-on-Remand (`AdmitRemandOnRemand`), a further `free_cast` prompt ("Remand on that Remand ...", or, when the single Remand is not offered for this hit, "Remand on the free-cast X, then Remand on that Remand ..."): 0 = A on the hit, B on A (the hit resolves, A back to hand, B draws). Default for the walk = the AI pick (take, unless the provider's TakeFreeCast declines); for the Remand = -1 The Remand prompts are PAID casts (USER 2026-10-28: *"it isn't really a free cast"*): they carry `paid_cost` / `paid_target` / `paid_outcome` (`FreeCastPaidInfo`; presentation only, same `source` and encoding) | `WriteFreeCastDecisionJson` | `freeCastPanelHtml` (modal for the walk; the paid branch -- "Cast Remand on X? (pay {1}{U})" -- for the Remand) | modal / hand |
| `scry` (reuse: **Curator of Mysteries**' "Whenever you cycle or discard another card, scry 1" -- 2026-10-27) | `g_play_top_chooser` (source "Curator of Mysteries (scry)") | `ResolveDiscardScryTriggers` (SpellEffects.h): one `ScryTop(1)` per Curator on the battlefield, at a cycle (before its draw / the Cyclone walk -- every cycle site) and at every other discard (`DiscardCardFromHand`, e.g. the cleanup discard). The autonomous engine searches a cycle's disposition (the cycle seed's pin j, "bottom the top j") | `WriteTopDecisionJson` | `lookPanelHtml` | modal |
| `dig` | `g_play_dig_chooser` (`DigChooser`) | `SpellEffects.h` ETB dig | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `dig` (reuse: **Thassa's Oracle**'s "look at the top X cards of your library, where X is your devotion to blue. Put up to one of them on top of your library and the rest on the bottom of your library in a random order. If X is greater than or equal to the number of cards in your library, you win the game."; W1-1 D 2026-12-24) | `g_play_dig_chooser` (`source` = "Thassa's Oracle (put up to one on top of your library; the rest on the bottom)") | `ResolveEtbDevotionLook` (SpellEffects.h), from `FireOwnEtbTriggers` (shared executor+rollout), one instance per entry (cast / Vial put / token copy / Naban repeat); `examined` = the top X looked cards, every one legal, -1 = none on top. Default = the searched etb-dig pin when one rode the plan (`Plan::etbdig_choice`, the queue entry for this instance), else the provider's `EtbDigCandidates` front. The rest go to the bottom in the shared keyed random order (no choice); the win check (X >= library size) is mandatory and asks nothing. Human play gets no etb-dig variants, so every look asks | `WriteDigDecisionJson` (generic look-at-the-top wording) | `digPanelHtml` | modal |
| `dig` `role` (2026-11-19) | `g_play_dig_role` / `DigRoleScope` (core/GameLogger.h) | the dig-chooser sites whose `source` is a BARE card name set a role for the one call: `attack_dig` (Skyhunter-class attack put, ONTO the battlefield), `outlet_haste` / `outlet_shrink` (a sac outlet's haste / -X/-X target), `ice_counter` (Rimefeather Owl), `impulse_keep` (Tectonic Giant's exiled card to play), `reveal_top` (Scrying Sheets / Augur's snow reveal), `dig_take_one` (a MANDATORY look-take -- Sea Gate Oracle, `etb_dig_mandatory`: no decline, -1 takes the AI's pick). `fof_pile` (P8 Fact or Fiction: click a revealed card to take ITS pile; `ResolveOpponentSeparatedPiles`, core/OpponentChoice.h). The `source` stays the frame's replay identity (`viewer_protocol_check.py` `frame_ident`), which is why it is a separate key | `WriteDigDecisionJson` emits `"role"` (absent for every tagged source) and a per-role note | `digPanelHtml` via `LineBuild.digPrompt`; `attack_dig` keeps the dig panel with onto-the-battlefield wording | modal |
| `dig` (reuse: **Brainstorm**'s "draw three cards, then put two cards from your hand on top of your library in any order"; NivMizzetCombo 2026-10-17) | `g_play_dig_chooser` (`source` carries "(put back: top)", then "(put back: second)") | `ResolvePutBackFromHand` (SpellEffects.h), INSIDE the draw spell's resolution -- EffectHandler::ResolveDrawSpell (executor) and apply_one's DrawSpell branch (rollout; the path `ApplyPlan`, i.e. claude-play and the viewer, runs) -- right after the three draws. Asked TWICE, top first: `examined` = the hand's eligible cards (staged/impulse cards are not hand cards and are excluded), every one legal; the second ask omits the card already chosen. MANDATORY (no "up to"), so -1 / an out-of-range reply takes the default for that slot. Default = candidate 0 of PutBackCandidates (DecisionProvider::PutBackRanking -- the deck's cleanup shed order: the two most expendable, the less expendable on top). Human play gets no put-back plan variants (the autonomous search's Plan::putback_choice axis stands down under HumanPlayActive), so the human always decides here | `WriteDigDecisionJson` (the "(put back:" note: top / beneath wording, mandatory) | `digPanelHtml` ("(put back:" branch: hand tiles, "Take the AI's pick") | modal |
| `dig` (reuse: **Galadriel of Lothlórien**'s scry trigger -- "you may reveal the top card of your library. If a land card is revealed this way, put it onto the battlefield tapped"; 2026-10-17) | `g_play_dig_chooser` (`source` carries "(galadriel reveal)") | `FireScryWatchers` (SpellEffects.h, from the tail of `ScryTop` -- the one scry chokepoint, shared executor+rollout); asked only when the library top IS a land (revealing a nonland does nothing); `examined` = the top land, 0 = reveal it (it enters tapped through `EnterLand`, and its own ETB scry chains), -1 = don't reveal. Default = reveal. Every look of the chain is the ordinary `scry` decision. The viewer AUTO-ANSWERS it (default) unless the options-menu toggle `galadriel_reveal` is on (USER 2026-10-17: too click-intensive; `SURFACE_OFF_BY_DEFAULT`) | `WriteDigDecisionJson` (the "(galadriel reveal)" note) | `digPanelHtml` ("(galadriel reveal)" branch: the land tile + "Don't reveal") | modal |
| `dig` (reuse: **Thrumming Stone**'s ripple -- "Spells you cast have ripple 4": you MAY reveal the top four; Shadowborn INT-3, 2026-11-03) | `g_play_dig_chooser` (`source` = "<spell> (ripple reveal)") | `RippleRevealDecision` (SpellEffects.h "RIPPLE"), reached from every ripple site: the rollout/viewer apply's `ripple_trigger` (TurnSolver.cpp, the path `ApplyPlan` runs), `EffectHandler::ResolveRippleTrigger` (the stack) and `ResolveSuspendRipple` (a Lotus Bloom / Profane Tutor arriving off suspend at the UPKEEP, before the draw). Once per trigger -- each ripple-cast spell triggers again. `examined` = the SPELL's own tile (the top cards are not seen before deciding); 0 = reveal, -1 = don't. Default = the AI's answer. ON BY DEFAULT (USER 2026-11-03: no `SURFACE_OFF_BY_DEFAULT` toggle, a long chain asks many times) | `WriteDigDecisionJson` (the "(ripple reveal)" note) | `digPanelHtml` ("(ripple reveal)" branch: the spell tile "Reveal top 4" + "Don't reveal") | modal |
| `free_cast` (reuse: **Consuming Vapors**' REBOUND -- "At the beginning of your next upkeep, you may cast this card from exile without paying its mana cost"; Discard Land Destruction, 2026-12-28) | `g_play_free_cast_chooser` (`source` = "Consuming Vapors (rebound)"), then `g_play_target_chooser` (the players-only click, default the opponent), then -- a self target only -- `g_play_sacrifice_chooser` over every own creature | `CastOffRebound` (SpellEffects.h), reached from `ProcessSuspendArrivals` at the UPKEEP (both worlds' shared arrival path) for a `Player::suspended_cards` entry flagged `rebound` (the hand cast that resolved was exiled by `ExileWithRebound`). 0 = cast it free, -1 = decline (it stays in exile for good). Default = the AI's searched rank (the per-arrival suspend-burn pin, or the executor's rebound resolution node). The viewer's exile row tags the pending card `reason:"rebound"` (the ⟲ badge). The cast-from-hand target is the Orim's Chant players-only click (`AIEngine::CastSpellFromHand`) | `WriteFreeCastDecisionJson` | `freeCastPanelHtml` | modal |
| `free_cast` (reuse: **Thrumming Stone**'s ripple -- "you may cast spells with the same name ... from among the revealed cards without paying their mana costs"; Shadowborn INT-3, 2026-11-03) | `g_play_free_cast_chooser` (`source` = "<spell> (ripple)") | `RippleResolveTrigger` (SpellEffects.h), after a reveal: candidates = the revealed same-name cards still castable (a legal target, a creature for a sacrifice cost, a cast left); `walked` = the other revealed cards (they go to the bottom, reveal order). RE-ASKED after each cast; -1 = cast no more. A cast Diabolic Intent / Culling the Weak then asks its `sacrifice` victim and a free tutor its `tutor` pick at resolution, as a hand cast does. Default = the AI's answer (every Shadowborn Apostle; the searched answer for the others) | `WriteFreeCastDecisionJson` | `freeCastPanelHtml` ("(ripple)" text; "Cast no more") | modal |
| `dig` (reuse: **Risen Reef**'s look-top trigger -- "look at the top card of your library. If it's a land card, you may put it onto the battlefield tapped. If you don't put the card onto the battlefield, put it into your hand"; LandfallElementals 2026-10-18) | `g_play_dig_chooser` (`source` carries "(look-top land)") | `ResolveOneLookTop` (SpellEffects.h), drained by `DrainPendingLookTop` at the OUTERMOST `FireOwnEtbTriggers` exit -- every full enter site (a cast in `ApplyPlan`'s apply_one and the executor, an Aether Vial put, every put helper) reaches it, shared executor+rollout; the trigger is RECORDED in `FireCreatureEnterWatchers`. Asked only when the top IS a land (a nonland goes to hand -- no choice); `examined` = the top land, 0 = onto the battlefield tapped (EnterLand ForcedTapped: landfall fires, not a land drop), -1 = into the hand. Default = `DecisionProvider::LookTopLandToBattlefield` (hand iff the drop is open, no land in hand and the land would enter untapped). Human play gets no look-top plan variants (the `Plan::look_top_pins` axis stands down under HumanPlayActive), so the human always decides here | `WriteDigDecisionJson` (the "(look-top land)" note) | `digPanelHtml` ("(look-top land)" branch: the land tile + "Put it into my hand") | modal |
| `dig` (reuse: TRIGGER ORDER, CR 603.3b -- an entering creature's own top-of-library tutor (**Flamekin Harbinger**, "search ... then shuffle and put that card on top") against the look-top triggers (**Risen Reef**) the same entry raised; 2026-10-18) | `g_play_dig_chooser` ("(trigger order)") | `ResolveLookTopGroup` (SpellEffects.h, same drain as above): the tutor is DEFERRED into the entry's pending look-top group (FireOwnEtbTriggers' tutor branch); asked repeatedly UP FRONT, before any of the triggers resolves; `examined` = [the tutor's source, the look-top watcher], 0 = the search resolves next, 1 = a look-top resolves next; asked until the search is placed or every look-top is. MANDATORY: -1 = the AI's order for the rest. Default = `DecisionProvider::LookTopTriggersBeforeTopTutor` (n-1: the last look takes the found card into hand). The autonomous search scores it as an ORDER entry of `Plan::look_top_pins` | `WriteDigDecisionJson` (the "(trigger order)" note) | `digPanelHtml` ("(trigger order)" branch: the two source tiles + "Use the AI's order") | modal |
| `dig` (reuse: DAMAGE-TRIGGER ORDER, CR 603.3b -- the simultaneous triggers ONE damage event raised: reflections (**Boros Reckoner**, **Screaming Nemesis**, **Mogg Maniac**, **Stuffy Doll**, **Spiteful Sliver**'s grant) and **Guilty Conscience** triggers, our sweeper's, a reflection's, a GC hit's, or a combat damage step's; Stuffy Doll step 9f, 2026-11-18) | `g_play_dig_chooser` ("Damage triggers (reflection order)") | `dmgrx::OrderSimultaneousTriggers` (DamageReflection.h; from `ApplyOne` step 7 and `CombatDamageDealt`, both worlds): asked ONLY where the order can change the outcome -- two or more triggers that are not provably commuting, at least one of them with a choice in its chain, and none able to start a proven Guilty Conscience loop (design 4.7, folds O1-O4; the same test the autonomous search uses). `examined` = the source of each still-unplaced trigger class (a reflector by last-known information, or a Guilty Conscience); asked repeatedly UP FRONT, before any of them resolves: the reply is the trigger that resolves NEXT (its whole chain first; each target is still chosen as it resolves). MANDATORY: -1 = the AI's order for the rest. Default = the AI's order (the searched pin, else the canonical battlefield order). The autonomous search scores it as ORDER codes on `Plan::reflect_targets` (`dmgrx::OrderCode`) | `WriteDigDecisionJson` (the "(reflection order)" note) | `digPanelHtml` ("(reflection order)" branch: one tile per trigger + "Use the AI's order") | modal |
| `dig` (reuse: **Foundation Breaker**'s OPTIONAL ETB -- "you may destroy target artifact or enchantment"; 2026-10-18) | `g_play_dig_chooser` ("(may destroy)") | `ResolveEtbDestroyOptional` (SpellEffects.h, from `FireOwnEtbTriggers` -- shared, every entry path incl. evoke); `examined` = every legal artifact/enchantment on the battlefield, BOTH sides (ours included); an index destroys it, -1 = destroy nothing. Used instead of the board-click `target` because that shape has no decline. Default = `DecisionProvider::EtbOptionalDestroyTargetPick` (an opponent's target, else decline -- a dominance fold) | `WriteDigDecisionJson` (the "(may destroy)" note) | `digPanelHtml` ("(may destroy)" branch: the target tiles + "Destroy nothing") | modal |
| `dig` (reuse: **Curious Farm Animals**' sac payload -- "{2}, Sacrifice this creature: Destroy up to one target artifact or enchantment"; 2026-11-10) | `g_play_dig_chooser` ("(may destroy)") | `ResolveOptionalDestroyArtifactEnchantment` (SpellEffects.h; Foundation Breaker's resolver, factored out), called from `ApplySacCreatureOutlet` after the source's own dies trigger; same `examined` set (every artifact/enchantment, BOTH sides: Jitte, Clue, Abiding Grace, Enduring Innocence), -1 = destroy nothing. The activation itself is a `main_phase` plan action (`sacout=Curious Farm Animals`); no legal-target gate ("up to one"). Default = `EtbOptionalDestroyTargetPick` | `WriteDigDecisionJson` | `digPanelHtml` ("(may destroy)" branch) | modal |
| `dig` (reuse: **Skyclave Apparition**'s ETB -- "exile up to one target nonland, nontoken permanent you don't control with mana value 4 or less"; 2026-11-13) | `g_play_dig_chooser` ("(may exile)") | `ResolveEtbExileUpToOne` (SpellEffects.h, from `FireOwnEtbTriggers` -- shared, a cast AND an Aether Vial put); `examined` = every legal target (opponent-controlled, nonland, nontoken, MV <= 4, targetable: the goldfish spawns), an index exiles it (permanently, linked for the LTB Illusion), -1 = exile nothing. Default = `DecisionProvider::EtbOptionalExileTargetPick` (the largest; an identity fold) | `WriteDigDecisionJson` (the "(may exile)" note) | `digPanelHtml` ("(may exile)" branch: the target tiles + "Exile nothing") | modal |
| `dig` (reuse: **White Orchid Phantom**'s ETB -- "destroy up to one target nonbasic land"; 2026-11-13) | `g_play_dig_chooser` ("(may destroy nonbasic land)") | `ResolveEtbDestroyNonbasicLandOptional` (SpellEffects.h, from `FireOwnEtbTriggers` -- a cast AND an Aether Vial put); `examined` = every nonbasic land, BOTH sides (ours included), -1 = destroy nothing. Our land destroyed -> the `tutor_etb` basic search (PerformLandSearch, -1 = decline); the opponent's -> a tapped placeholder basic, no prompt. No searched own-land variants under human play (the modal asks off the live board). Default = `EtbOptionalNonbasicLandDestroyPick` (an opponent's, else none) | `WriteDigDecisionJson` (the "(may destroy nonbasic land)" note) | `digPanelHtml` (shared optional-ETB branch: the land tiles + "Destroy nothing") | modal |
| `target` (reuse: **Fulminator Mage**'s "Sacrifice this creature: Destroy target nonbasic land"; 2026-10-18) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`, prompt "destroyed (target nonbasic land)") | `ResolveDestroyTargetNonbasicLand` (SpellEffects.h, from `ApplySacCreatureOutlet` -- shared executor+rollout); legal set = every NONBASIC land, both sides (the goldfish opponent has none, so ours); a forced single target is not prompted. The ACTIVATION itself is a main_phase plan action (self-only sac outlet: always offered to the human, offered to the search only with a death payoff live), enumerated only while a legal target exists. Default = `DecisionProvider::EtbDestroyTargetPick` | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `discard` | `g_play_discard_chooser` (`DiscardChooser`) | cleanup discard; **non-cleanup discards via `ChooseNonCleanupDiscardIndex`** (Burning-Fist Minotaur's `{1}{R}, Discard a card:` activation cost in `ApplyActivatePump`; Neheb, the Worthy's combat-damage trigger in `ResolveCombatDamage`; Troyan, Gutsy Explorer's `{U}, {T}: Draw a card, then discard a card` loot in `ApplyPermAbility`'s TapDraw case, 2026-10-06; **Vampires A2 2026-10-18:** Falkenrath Pit Fighter's / Stromkirk Condemned's / the Blood token's `Discard a card` COSTS via `ChooseActivationDiscardIndex` in `ApplyDiscardSacOutlet` / `ApplyActivatePump` mode 4 / `ApplyPermAbility` BloodDraw -- asked only when the plan carries no searched pin, i.e. human play) | `WriteDiscardDecisionJson` | `discardPanelHtml` | modal |
| `discard` (Careful Study, Faithless Looting) | `g_play_discard_chooser` | `ResolvePutBackFromHand(..., discard_instead=true)` after both draws: the engine accepts two choices over the same post-draw hand; autonomous play uses the searched post-draw hand-choice fan, and each chosen card goes through `DiscardCardFromHand` | `WriteDiscardDecisionJson` exposes the remaining count and AI set on the first prompt | `discardPanelHtml` selects both cards together and submits their original hand indices in one step | modal |
| `tutor` + `discard` (**Tezzeret, Betrayer of Flesh** +1 -- "Draw two cards. Then discard two cards unless you discard an artifact card."; Indestructible Control, 2026-12-28) | `g_play_tutor_chooser` (the MODE: `source` = "Tezzeret, Betrayer of Flesh +1 (discard)", choices "Discard an artifact card" / "Discard two cards"; asked only when the post-draw hand holds an artifact card and 2+ cards) then `g_play_discard_chooser` once per card (`NonCleanupDiscardContext` = the source, remaining count + AI set) | `ResolveTezLoot` (SpellEffects.h) from `ApplyLoyaltyAbility`, shared executor+rollout; legal set = the artifact cards (mode 0) or every card (mode 1), never the engine's folded classes; default = the searched rank (`Action::chosen_x - 1`) into `TezLootCandidates`; one card in hand = discard it, empty = nothing | `WriteTutorDecisionJson` then `WriteDiscardDecisionJson` | `tutorPanelHtml`, then `discardPanelHtml` | modal |
| `target` (**Tezzeret, Betrayer of Flesh** -2 -- "Target artifact becomes an artifact creature. If it isn't a Vehicle, it has base power and toughness 4/4.") | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`, via `ApplyLoyaltyAbility`'s `human_target`) | `ApplyLoyaltyAbility` -> `ApplyTezAnimation` (SpellEffects.h, shared); legal set = `TezAnimateTargetLegal` -- every artifact we may target, either side, creature artifacts included (opposing duel projections excluded, DEFERRED); MANDATORY (no legal target = the ability is not offered); default = the searched target (`Action::enchant_target`) | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `expressive_iteration` | `g_play_ei_chooser` (`EIChooser`) | Expressive Iteration resolution | `WriteEIDecisionJson` | `eiPanelHtml` | modal |
| `retrace_discard` | `g_play_retrace_chooser` (`RetraceDiscardChooser`) | `ApplyPlan` `apply_one` retrace | `WriteRetraceDiscardDecisionJson` | `retraceDiscardPanelHtml` | modal |
| `main_phase` (Flashback) | existing plan choice | `CastFromGraveyard` uses `flashback_cost`, with no land discard, and exiles the spell when it leaves the stack; the graveyard card is clickable under the existing graveyard-cast line verb | existing plan JSON (`(flashback)` label) | graveyard card ↩ badge | board |
| `replicate` | `g_play_replicate_chooser` (`ReplicateChooser`) | `ApplyPlan` `apply_one` replicate loop — **FALLBACK ONLY** since 2026-08-26; the count is normally a plan variant (see below) | `WriteReplicateDecisionJson` | `replicatePanelHtml` | modal |
| `land_entry` | `g_play_land_entry_chooser` (`LandEntryChooser`) | `TurnSolver::PlayLandByName` (shared land drop). Human prompt unchanged; not asked under Blood Sun (`LandEntryHasChoice` false). AUTONOMOUS, Blood Sun step 7: an opted-in provider (`SearchesShockLandPay`, BloodSunProvider) with own death live searches a shock's pay / tapped as two land options on the land-entry pin (`LandShockPayPinned`; 1 pay, 0 tapped; at life <= N only tapped); a shock PUT on the opponent's turn (Burgeoning) enters tapped, nothing paid, when nothing could use it before our untap step (`ShockPayDominatedOffTurn`, a sound fold; the human is still asked, and the fold is the prompt's default. 5h: "off our turn" is read off `t_passive_opponent_turn`, set inside `ResolvePassiveOpponentLandTurn`, because the goldfish keeps OUR seat active through the opponent's turn -- the active-seat test alone never fired in a game) | `WriteLandEntryDecisionJson` | `landEntryPanelHtml` | modal |
| `dragon` | `g_play_dragon_chooser` (`DragonChooser`) | `PerformTutorToBattlefield` (SpellEffects.h, shared executor+rollout) | `WriteDragonDecisionJson` | `dragonPanelHtml` | modal |
| `tutor_etb` | `g_play_tutor_chooser` (`TutorChooser`) | `PerformLandSearch`'s sequential per-land picks (core/LandSearch.h: Evolving Wilds / Terramorphic / Myriad / Khalni / Primeval Titan / Cultivate / Rampant Growth / Search for Tomorrow / Path to Exile on your own creature; -1 = stop or decline) and the X-capped put-route ETB tutor (SpellEffects.h) | `WriteTutorDecisionJson` | `tutorPanelHtml` | modal |
| `tutor_etb` (reuse: paid instant tutor-to-top during upkeep) | `g_play_tutor_chooser`, `upkeep_cast=true` | `GameEngine::UpkeepTail` after upkeep triggers and before the draw: choose a library target or hold; `AIEngine::CastUpkeepTutor` pays and casts through the ordinary spell path. The chosen target is not reprompted at resolution. Human play only; the searched upkeep axis remains open in `docs/design/upkeep-instant-tutor-window.md`. | `WriteTutorDecisionJson` with `upkeep_cast=true` | `tutorPanelHtml` with cast/hold wording | modal |
| `sac_tutor` | `g_play_sac_tutor_chooser` (`SacTutorChooser`) | `PerformUpkeepSacTutor` (SpellEffects.h, shared executor+rollout) | `WriteSacTutorDecisionJson` | `sacTutorPanelHtml` | modal |
| `sac_tutor` (Tooth and Nail) | same chooser | `ResolveToothAndNail`: up to two library creatures to hand, then up to two creatures from the enlarged hand onto the battlefield; separate live-zone frames | same JSON, with source labels | same art grid with hand/library wording | modal |
| `sac_tutor` (Finale of Devastation) | same chooser | `ResolveFinaleOfDevastation`: one creature from library or graveyard, or fail to find | same JSON with each candidate's `zone` | same art grid with Library/Graveyard labels | modal |
| `sac_tutor` (ETB to hand: Ranger of Eos, Squadron Hawk) | same chooser | `PerformEtbTutorToHandMulti` (SpellEffects.cpp, shared): up to `etb_tutor_hand_count` matching library cards to hand, then one shuffle; source label `<name> (put in HAND)` | same JSON | same art grid with to-hand wording (`etbHand`) | modal |
| `attack_mode` (Finale of Devastation) | `g_play_attack_mode_chooser` | after a graveyard creature is chosen, or an empty pick when the graveyard has no eligible creature: whether to also search and shuffle the library | `WriteAttackModeDecisionJson`, `trigger=spell` | `attackModePanelHtml` with the library-search question | modal |
| `x_value` (Finale of Devastation) | `g_play_x_value_chooser` | `TurnSolver::ApplyPlanDirect` at cast payment, before the X surcharge | `WriteXValueDecisionJson`, `x_kind=finale` | `xValuePanelHtml` | modal |
| `revive` | `g_play_revive_chooser` (`ReviveChooser`) | `PerformReturnFromGraveyardToBattlefield` (SpellEffects.h, shared executor+rollout) **+ Bloodghast's graveyard landfall** (`FireLandfallTriggers`, the landfall chokepoint: one 0/1 flag per graveyard copy, all preselected; `source` = "Bloodghast (landfall)"; Vampires A2) | `WriteReviveDecisionJson` | `revivePanelHtml` | modal |
| `gy_return_one` | (NEW, LifegainHeliodCombo 2026-10-27: **Abiding Grace**'s end-step "choose one -- gain 1 life; or return target creature card with mana value 1 from your graveyard", and **Emeria, the Sky Ruin**'s upkeep "if you control seven or more Plains, you may return target creature card") `g_play_gy_return_one_chooser` (`GyReturnOneChooser`: source, `alt_text`, candidates one per graveyard copy, default) | `PerformEndStepAbidingGrace` (SpellEffects.h, shared executor+rollout end step: `GameEngine::EndStep` + `SimulateEndAndStartNextTurn`), once per Grace trigger, ONLY when a return is legal (with no MV-1 creature card the gain mode is the only choice, CR 603.3c). Default = the searched pin's pick (`Plan::grace_choice`), else the provider's `GraceOptions` front. **+ Emeria**: `PerformUpkeepGyReanimate` (SpellEffects.h, shared upkeep: `GameEngine::UpkeepTail` + `SimulateEndAndStartNextTurn`), once per Emeria trigger whose intervening if holds (7+ lands with the Plains subtype, checked at the upkeep and on resolution), ONLY when a creature card was in the graveyard as the upkeep began; candidates = `GyReanimateCandidates` (any creature card, one per copy), alt_text "Return nothing" (0 = decline, the "you may"); default = the searched next-upkeep pin's pick (`Plan::upkeep_gy_reanimate_choice`, decided in the previous turn's main), else the `GyReturnOrder` front. **+ Thunderkin Awakener** (Red Elementals 2026-11-14): `FireAttackReanimate` (SpellEffects.h, shared combat: `GameEngine::CombatPhase` + the rollout's `SimulateOneCombatAfterTitan`), once per DECLARED attacking copy whose snapshot has a legal target (an Elemental creature card with toughness below the Awakener's live toughness); MANDATORY -- empty `alt_text`, no button; candidates one per graveyard copy; default = the searched pin's pick (`Plan::attack_reanimate_choice`), else the provider's `AttackReanimateTargets` front. A returned champion (Nova Chaser) then asks its own `dig` "(champion)" | `WriteGyReturnOneDecisionJson` (fields `alt_text`, `candidates[{index 1..n, name}]`, `heuristic_default`; reply 0 = the alternative, i = return candidate i) | `gyReturnOnePanelHtml` (revive's art grid of card images + one centred `alt_text` button) | modal |
| `face_up` | (NEW, Morph INT-2b 2026-11-12: turn a face-down permanent face up at the OPPONENT'S end step) `g_play_face_up_chooser` (`FaceUpChooser`: battlefield indices of our face-down permanents whose morph/megamorph cost is payable from the mana left untapped, with those costs; returns an index or -1 = done, re-asked after each flip) | `PerformOpponentEndStepFaceUp` (SpellEffects.h, shared executor+rollout: both `opponent_turn` lambdas, `GameEngine::RunTurnFrom` + `SimulateEndAndStartNextTurn`, after that end step's self-sacrifice sweep). Autonomous: the searched pin `Plan::eot_face_up_choice` (the BoundaryFan face-up axis), the executor's crossing node when the line recorded none, beyond the horizon the provider's `EotFaceUpOrder` front. Den Protector's regrowth then asks through `dig` at resolution | `WriteFaceUpDecisionJson` (`options[{index, perm_index, name, cost, megamorph}]`, `heuristic_default` = 0, the provider's front, or -1) | `promptPanelHtml` (board click + "Done") | prompt |
| `eot_put` | (NEW, Red Elementals agent F 2026-11-14: **Incandescent Soulstoke**'s "{1}{R}, {T}: put an Elemental creature card from your hand onto the battlefield" at the OPPONENT'S end step) `g_play_eot_put_chooser` (`EotPutChooser`: the first untapped source's battlefield index and the distinct Elemental creature names in hand it can put with the mana left untapped; returns an index or -1 = done, re-asked while another untapped source remains) | `PerformOpponentEndStepEotPutsHuman`, called from `PerformOpponentEndStepFaceUp` (SpellEffects.h, shared executor+rollout: both `opponent_turn` lambdas) AFTER the `face_up` flips. Autonomous: the put half of the searched pin `Plan::eot_face_up_choice` (the same BoundaryFan axis; `EotFaceUpMenu` crosses every flip entry with `EotPutOptions`), the executor's crossing node when the line recorded none, beyond the horizon the provider's `EotPutOrder` front. A put Nova Chaser's champion pick then asks through the champion chooser at resolution | `WriteEotPutDecisionJson` (`options[{index, name, label}]`, `source_perm_index`, `heuristic_default` = 0, the provider's front, or -1) | `eotPutPanelHtml` (card-image grid + "Put nothing") | modal |
| `flicker` | `g_play_flicker_chooser` (`BounceChooser`) | `FireOwnEtbTriggers` blink block (SpellEffects.h, shared executor+rollout) | `WriteFlickerDecisionJson` | `promptPanelHtml` (board prompt) | prompt |
| `treasurify` | `g_play_treasurify_chooser` (`BounceChooser`; `controller` arg = the SIDE being chosen for) | `FireOwnEtbTriggers` Larcenist block (SpellEffects.h, shared executor+rollout) -- one prompt per player | `WriteTreasurifyDecisionJson` (adds `side`: `yours`/`opponent`) | `promptPanelHtml` (board prompt, both boards) | prompt |
| `rummage` | `g_play_rummage_chooser` (`RummageChooser`) | `FireOwnEtbTriggers` rummage block (SpellEffects.h, shared executor+rollout) | `WriteRummageDecisionJson` | `rummagePanelHtml` | modal |
| `lightpaws` | `g_play_lightpaws_chooser` (`LightPawsChooser`) | `PerformLightPawsAttach` (SpellEffects.h, shared executor+rollout) | `WriteLightPawsDecisionJson` | `lightPawsPanelHtml` | modal |
| `vial_charge` | `AIEngine::SetExternalVialChooser` | Vial upkeep charge | `WriteVialDecisionJson` | `promptPanelHtml` | board |
| `firebreathe` | `g_play_firebreathe_chooser` (`FirebreatheChooser`) | `AIEngine::Firebreathe` (combat, `GameEngine.cpp:361`) -- every `firebreathing_cost` AND `team_pump_cost` source (Scourge, Lathliss, **Ezuri, Renegade Leader**'s {2}{G}{G}{G} Elf +3/+3, AccomplishedAlchemist 2026-10-19). INSTALLED ONLY under `--firebreathe-prompt` or a recorded `--firebreathe` answer: the viewer always passes the prompt flag; a bare `--claude-play` run (a sweep agent, the auditor before 2026-10-19) resolves the pump greedily and it looks "silent" | `WriteFirebreatheDecisionJson` (`pump_sources`: name + cost/effect of each pump we control, 2026-10-19) | `firebreathePanelHtml` | modal |
| `lackey_put` | `g_play_lackey_chooser` (`LackeyChooser`) | `FireCombatDamageCheatIntoPlay` (SpellEffects.h, shared executor+rollout) **+ `FireAttackPutFromHand`** (Ilharg, the Raze-Boar's attack put, both combats, Boars I5a: every creature card in hand, unpruned; source ends `(attack)`, JSON `"trigger": "attack"`, generic panel wording) | `WriteLackeyDecisionJson` | `lackeyPanelHtml` | modal |
| `free_cast` | `g_play_free_cast_chooser` (`FreeCastChooser`) | `AIEngine` post-combat main, before the plan menu (Maelstrom Archangel) **+ the trigger resolvers in `EffectHandler`** — `ResolveCascadeTrigger` (cascade "you may cast it"; decline bottoms), `ResolveEtbExileFreeCast` (Breaching Dragonstorm; decline → hand), `ResolveShuffleRevealFreecast` (Creative Technique; decline stays exiled). `source` on the chooser/JSON names the offering trigger; `walked` on the chooser/JSON lists the walk's skipped (non-hit) cards in walk order, rendered dimmed in the dialog with the mechanic's disposition, and the same walk reaches the history via each site's `EmitReveal` (2026-09-03). | `WriteFreeCastDecisionJson` | `freeCastPanelHtml` | modal |
| `madness` | `g_play_madness_chooser` (`MadnessChooser`, GameLogger.h) | `ResolvePendingMadness` (SpellEffects.h, shared by the executor, the rollout and claude-play's `ApplyPlan`) -- every UNPINNED madness trigger of a REAL resolution: an outlet's discard COST (Falkenrath Pit Fighter / Stromkirk Condemned / the Blood token -- under human play each outlet is ONE unpinned entry, so the card is asked through `discard`, then its madness here), the CLEANUP discard (`GameEngine::CleanupStep`), any resolving discard (Neheb, loots, Celes, Gamble). Options = the payable casts (one per distinct madness cost x convoke arm: `cost` = the mana after convoke, `convoke_taps`, `label`); reply an option index to cast, `-1` = put it into the graveyard. `heuristic_default` = the provider's `MadnessCastDefault` (no reference predates the type, so no predates-rule). Vampires A1, 2026-10-18 | `WriteMadnessDecisionJson` | `madnessPanelHtml` | modal (the card is in EXILE -- no visible zone; demonstrate's centred card-image shape) |
| `attack_mode` | `g_play_attack_mode_chooser` (`AttackModeChooser`) | `ApplyAttackModalTriggers` (SpellEffects.h, shared executor+rollout combat) — Tectonic Giant's "choose one" at declare-attackers, before the damage loop | `WriteAttackModeDecisionJson` | `attackModePanelHtml` | modal (2-option, demonstrate's centred shape) |
| `attack_mode` (reuse, generalised: **Trufflesnout**'s "When this creature enters, choose one — • Put a +1/+1 counter on this creature. • You gain 4 life."; AccomplishedAlchemist 2026-10-18) | `g_play_attack_mode_chooser` (`AttackModeChooser`, unchanged) | `FireOwnEtbTriggers` (SpellEffects.h, shared executor+rollout) — the modal-ETB block (`etb_modal_self_counters` + `etb_modal_lifegain`); default = the searched pin when one rode the cast, else `DecisionProvider::EtbModalDefault`. Human play gets NO mode variants (the ETB CHOICE AXIS post-pass is skipped), so the unpinned cast asks here | `WriteAttackModeDecisionJson` — recognises the source card's modal-ETB params and emits `"trigger":"etb"` plus the card's own option texts (0 = counter, 1 = life); Tectonic Giant's payload is byte-identical | `attackModePanelHtml` (`d.trigger==='etb'` sub-heading; options read from the JSON) | modal |
| `attack_mode` (reuse, data-driven N modes: **Aether Channeler**'s "When this creature enters, choose one — • Create a 1/1 white Bird creature token with flying. • Return another target nonland permanent to its owner's hand. • Draw a card."; W1-1 B 2026-12-24) | `g_play_attack_mode_chooser` (`AttackModeChooser`; the `--choices` clamp accepts any LISTED mode position of an `etb_modal_modes` source, `g_etb_modal_legal_mask`), then `g_play_target_chooser` for the bounce | `FireOwnEtbTriggers` (SpellEffects.h, shared executor+rollout) — the `etb_modal_modes` block; default = the searched pin when one rode the cast / Vial put, else `DecisionProvider::EtbModalDefault` (draw, else token; never the bounce). Human play gets NO mode variants, so every entry asks. The bounce mode is legal only when another targetable nonland permanent exists (CR 700.2b) and then asks the target at `FireBounceTriggerInstance` (after the legend rule): **min 1**, the source excluded (`g_bounce_trigger_ask`) | `WriteAttackModeDecisionJson` — `etb_modal_modes` branch, `"trigger":"etb"`, one option per LEGAL mode (index = printed position: 0 token, 1 return, 2 draw); the target is the `target` decision (`WriteTargetDecisionJson`, the bounce-trigger branch, min 1) | `attackModePanelHtml` (options read from the JSON), then `promptPanelHtml` | modal, then board |
| `attack_mode` (reuse, WIDENED to three options: **Elder Gargaroth**'s "Whenever this creature attacks or blocks, choose one — • Create a 3/3 green Beast creature token. • You gain 3 life. • Draw a card."; Beasts C 2026-11-21) | `g_play_attack_mode_chooser` (`AttackModeChooser`; the `--choices` clamp accepts 0..2 for an `attack_choose_one` source, 0..1 for every other) | `ApplyAttackChooseOneTriggers` (SpellEffects.h, shared executor+rollout combat, right after `ApplyAttackModalTriggers`) — one ask per DECLARED attacking copy at declare-attackers, before combat damage, over the card's FULL legal menu (the autonomous search's life-mode fold is the provider's and never narrows the human); default = the searched pin when one rode the plan, else the front of `DecisionProvider::AttackChooseOneModes` (token). Human play gets NO mode variants (the axis is skipped under `HumanPlayActive`), so every trigger asks | `WriteAttackModeDecisionJson` — Gargaroth branch (`attack_choose_one`): options 0 = token, 1 = life, 2 = draw (a mode whose payload param is unset is not listed); Tectonic Giant's and the ETB branches' payloads are byte-identical | `attackModePanelHtml` (options read from the JSON; the AI-default highlight now reads any listed index, not just 0/1) | modal (3-option) |
| `dig` (reuse: **Garruk's Harbinger**'s "Whenever this creature deals combat damage to a player or planeswalker, look at that many cards from the top of your library. You may reveal a creature card or Garruk planeswalker card from among them and put it into your hand. Put the rest on the bottom of your library in a random order."; Beasts D 2026-11-21) | `g_play_dig_chooser` (unchanged; `source` "Garruk's Harbinger (combat damage dig)") | `FireCombatDamageDig` (SpellEffects.cpp) -> `PerformLookTakeDig` (the shared look-take body, `bottom_random`), fired in BOTH damage-step shapes of the shared combat core (Combat.cpp, right after Shroofus' token trigger), once per Harbinger per damage event that hit the opponent; `examined` = the top N, N = the damage it dealt (pumps, counters, lords included), `legal` = the creature / Garruk cards among them; -1 DECLINES (the printed "may"); default = the searched rank pin when one rode the plan, else the provider's `EtbDigCandidates` front. Not asked once the opponent is dead (a lethal combat ends at the SBA check). Human play gets NO dig variants (the axis is skipped under `HumanPlayActive`), so every connecting trigger asks. The rest go to the bottom in a seeded random order (no choice) | `WriteDigDecisionJson` (generic look-at-the-top wording) | `digPanelHtml` | modal |
| hand pre-tap fed face (reuse, PER COLOUR: **Nykthos, Shrine to Nyx**'s "{2}, {T}: Choose a color. Add an amount of mana of that color equal to your devotion to that color."; Beasts F 2026-11-22) | none (the pre-tap dialog, unchanged) | `HumanPreTapOfferFor` (ManaPayment.cpp): the free face is the plain {C}; the FED faces are one per colour WITH devotion (`DevotionAllColors`), ordered by N descending (WUBRG within a tie), and `note` lists each colour's N; `ApplyHumanPreTap` pays the {2} from the floating pool and adds `ScaledManaYieldFor(colour)` -- the devotion to the colour picked (a face with no devotion is not offered, so it is refused). A Wild Growth on Nykthos adds its {G} on either face (`CreditConversionLandAura`). Autonomous play has no decision here: the colour is the mana-payment exemption, and the payer branches every colour with devotion | `tap_fed` / `tap_feed` / `tap_note` (main.cpp, unchanged) | the pre-tap dialog's fed-face buttons (unchanged) | board |
| `choose_color` (reuse: **Utopia Sprawl**'s "As this Aura enters, choose a color" on a LAND Aura; AccomplishedAlchemist 2026-10-18) | `g_play_etb_color_chooser` (unchanged) | `FireOwnEtbTriggers` (SpellEffects.h, shared) — menu = `land_aura_produces` (all five colours) for a land Aura; the locked colour is credited per permanent through `LandAuraProducesFor`. Autonomous play SEARCHES it (one cast variant per provider-admitted colour, `chosen_x` = colour + 1); human play gets no colour variants, so the unpinned cast asks here | `WriteEtbColorDecisionJson` (unchanged) | `chooseColorPanelHtml` (the existing choose_color panel) | modal |
| `choose_color` (reuse: **Gauntlet of Power**'s "As this artifact enters, choose a color"; Hydras 2026-11-10) | `g_play_etb_color_chooser` (unchanged) | `FireOwnEtbTriggers` (SpellEffects.h, shared) — menu = `EtbColorMenu` = `land_tap_bonus_produces` (all five colours; Gauntlet is not a mana source, `EtbColorChoiceIsNonSource`); the locked colour drives the land-tap bonus (`LandTapBonusColorsFor`) and the +1/+1 anthem (`ComputeLordBonus`). Autonomous play SEARCHES it (one cast variant per provider-admitted colour; HydrasProvider admits green only, with a dominance proof, `MTG_UNPRUNE=etbcolor` reopens); human play gets no colour variants, so the unpinned cast asks here with every colour | `WriteEtbColorDecisionJson` (unchanged) | `chooseColorPanelHtml` (the existing choose_color panel) | modal |
| `champion` (**Wanderwine Prophets** enters) | `g_play_flicker_chooser` with source `Wanderwine Prophets champion` | `ResolveMerfolkChampion` in `SpellEffects.h`, reached by the common own-ETB cascade for casts, Vial and Seahunter puts. Every other controlled Merfolk is offered, including tokens; `-1` declines and sacrifices Prophets. A non-token card is exiled under its source copy and returns under its owner's control through the ETB cascade when that copy leaves. Autonomous plans carry per-entry `champion_pins`. | `WriteFlickerDecisionJson` emits `type: champion` and every legal permanent. | `promptPanelHtml` board selection and decline button | board |
| `sacrifice` (reuse: **Wanderwine Prophets** damages a player) | `g_play_fling_chooser` with source `Wanderwine Prophets` | `ResolveProphetsCombatDamage` in `SpellEffects.h` runs once per positive combat damage event. Every controlled Merfolk, including Prophets and tokens, is legal; `-1` declines. A chosen Merfolk is sacrificed through the shared death cascade and queues an extra turn. Autonomous plans carry `prophets_sac_choice` pins. | `WriteBounceDecisionJson` with `allow_decline` | `promptPanelHtml` board selection and decline button | board |
| `creature_type` | (NEW, Boars I1 2026-11-13: "As this artifact/creature enters, choose a creature type" -- **Herald's Horn**, **Urza's Incubator**, **Metallic Mimic**, **Adaptive Automaton**, every `ChoosesCreatureTypeOnEnter` card) `g_play_creature_type_chooser` (`CreatureTypeChooser`: the entering card's name, the MENU of type NAMES, the provider pick's index; returns a menu index, anything out of range keeps the provider's pick; nulled in `RevealLogPause`, skipped under `g_tap_speculating`) | `FireEtbWatchers` (SpellEffects.h, the universal enter cascade, shared executor+rollout) -- menu = `DeckCreatureSubtypeMenu` (every creature subtype the controller's deck cards carry, most common first; the same tally as `DominantCreatureSubtypeId`), the provider's `ChosenCreatureSubtypeId` the default (BoarsProvider: Boar for the Horn, PROVISIONAL D4). The type is locked for the permanent's lifetime. Autonomous play keeps the provider's pick | `WriteCreatureTypeDecisionJson` (`types[{index, name}]`, `heuristic_default` = the provider pick's index) | `creatureTypePanelHtml` (card tile + one button per type, the AI's pick highlighted) | modal |
| `dig` (reuse: **Herald's Horn**'s upkeep "look at the top card ... If it's a creature card of the chosen type, you may reveal it and put it into your hand"; Boars I1 2026-11-13) | `g_play_dig_chooser` (`source` = "Herald's Horn (upkeep reveal)") | `PerformUpkeepHornReveal` (SpellEffects.h) at the REAL upkeep (`GameEngine::UpkeepTail`; the rollout twin in `SimulateEndAndStartNextTurn` runs with the chooser nulled); asked once per Horn whose top is a creature of its chosen type; `examined` = that top card, 0 = take it into hand (a reveal, not a draw), -1 = leave it on top (the draw step then draws it). Autonomous: TAKE folded where no cleanup discard is reachable (`HornTakeFoldHolds`), else the searched `Plan::upkeep_horn_choice` (BoundaryFan horn digit / the executor's `ChooseRealCrossingHorn`) | `WriteDigDecisionJson` | `digPanelHtml` | modal |

Every Horn upkeep look also emits a play-history event naming the card and its outcome. A nonmatching card stays on top and is recorded even though no `dig` decision is offered.
| `main_phase` (reuse: **Flinthoof Boar**'s "{R}: This creature gains haste until end of turn"; Boars I1 2026-11-13) | -- (a plan action: `Action::Kind::ActivatePump` mode 6, `act=Flinthoof Boar`) | `CollectActions` offers it once per summoning-sick Flinthoof pre-combat (`SelfHasteActivationLive`; never a no-op); site 9 (`kActSelfHaste`) re-plans a Flinthoof cast in the same main; both pay sites re-check liveness before paying | `WriteDecisionJson` (label "Flinthoof Boar #<n>: gains haste until end of turn" -- the number tells two sick copies apart) | plan picker | board |
| `attack_mode` (reuse, generalised: **Voracious Hydra**'s "When this creature enters, choose one — • Double the number of +1/+1 counters on this creature. • This creature fights target creature you don't control."; Hydras 2026-11-11) | `g_play_attack_mode_chooser` (unchanged), then `g_play_loyalty_chooser` for the fight target | `FireOwnEtbTriggers` (SpellEffects.h, shared executor+rollout) — the Voracious block (`etb_modal_double_self_counters` + `etb_modal_fight_opp_creature`); asked only when a fight target exists (`VoraciousFightTargets`: every creature you don't control, minus hexproof/shroud); default = double. Human play gets NO mode variants, so the unpinned cast asks here; choosing fight then asks the target over the full legal set. Autonomous play searches it (one cast variant per admitted target, pinned on `tutor_target` = `VF<n>`; HydrasProvider admits none -- a fight can only damage our Hydra vs the passive opponent; `MTG_UNPRUNE=etbfight` restores them) | `WriteAttackModeDecisionJson` — Voracious branch, `"trigger":"etb"`, 0 = double, 1 = fight; the target is the `target` decision (`WriteTargetDecisionJson`, loyalty prompt) | `attackModePanelHtml` (options read from the JSON), then `promptPanelHtml` | modal, then board |
| `main_phase` (reuse: **Steelbane Hydra**'s "{2}{G}, Remove a +1/+1 counter from this creature: Destroy target artifact or enchantment"; Hydras 2026-11-11) | -- (plans, no chooser) | `ActivatePermAbility(CounterDestroyArtEnch)`: one action per legal target under human play (every artifact/enchantment on both sides; `sac_victim_id`, shown as `destroy_target` / `destroy_target_name`), x1 per click (the phase re-prompts). Resolved by `ResolveCounterDestroyArtEnch` (both worlds, through `ApplyPermAbility`): the counter is paid first (a 0-toughness body dies), then the pinned target is destroyed. Autonomous play is offered only `CounterDestroyArtEnchTargets` (HydrasProvider: never our own Gauntlet/Bloom/Greaves; `MTG_UNPRUNE=counterdestroy`) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (reuse: **Keepsake Gorgon** / **Hythonia the Cruel**'s "{cost}: Monstrosity N" + "When this creature becomes monstrous, ..."; Gorgons 2026-12-28) | -- (plans, no chooser) | `ActivatePermAbility(Monstrosity)`, no {T} (offered tapped or summoning-sick), never once the source is monstrous (a `monstrous` badge on the board). Keepsake: one action per legal target of the trigger under human play (a non-Gorgon creature an opponent controls; `sac_victim_id`, shown as `destroy_target` / `destroy_target_name`), one `(no legal target)` action when none is legal. Hythonia: one action; two (`float_doomed_mana` true / false) when an untapped doomed mana source of ours exists. Resolved by `ResolveMonstrosity` (both worlds, through `ApplyPermAbility`): the counters, the designation, then the trigger (target re-checked, CR 608.2b). DUEL: the same activation is a responder option in every off-turn window (`OffTurnResponses.inc` AbilityOptions: one option per legal target, `MenuCtx::human` keeps all) and at our own after-blockers priority | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (reuse: **Visara the Dreadful**'s "{T}: Destroy target creature. It can't be regenerated."; Gorgons 2026-12-28) | -- (plans, no chooser) | `ActivatePermAbility(TapDiscardAbility)` on the P18 family's first NO-DISCARD row (`discard: false`): offered on an empty hand, one action per legal creature target (either side; shroud / opposing hexproof / protection from black excluded; `TapDiscardTargetCandidates` may restrict / order), labelled `destroy target creature (it can't be regenerated)` and summarised `→ <target>`. Resolved by `ResolveTapDiscardEffect` (both worlds; target re-checked, CR 608.2b; regeneration ignored). DUEL: a responder option in every off-turn window (opposing creatures only) and, untapped, at our own after-blockers priority (`OffTurnActiveOptions`) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` / `target` (reuse: **Vraska the Unseen**'s +1 / -3 / -7; Gorgons 2026-12-28) | `g_play_loyalty_chooser` (the -3's board click over every rules-legal nonland permanent, Vraska herself included) | `ActivateLoyalty`: +1 one action (sets the `deterrent` badge until her controller's next turn); -3 one action per legal target identity class (`enchant_target`; autonomously never Vraska herself or an indestructible target); -7 one action (three `1/1 Assassin Token`s). Resolved by `ApplyLoyaltyAbility` (both worlds) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (reuse: **Gaze of Granite**'s {X}; Gorgons 2026-12-28) | -- (plans, no chooser) | `CastFromHand` once per X 0..max under human play (`chosen_x`); autonomously folded to the cheapest X of each nonempty destroy set. The P2 pre-float pair (`DF` / `DN` on `tutor_target`) when an untapped doomed mana source of ours exists. Resolved by `ResolveDestroyEachNonlandMvLeX` (both worlds) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (reuse: **Migloz, Maze Crusher**'s three oil abilities -- "{1}, Remove an oil counter: It gains vigilance and menace until end of turn", "{2}, Remove two oil counters: It gets +2/+2 until end of turn", "{3}, Remove three oil counters: Destroy target artifact or enchantment"; Beasts E 2026-11-21) | -- (plans, no chooser) | PUMP: `Action::Kind::ActivatePump` mode 7, one plan entry per activation count K = 1..min(oil/2, mana/2) (`act=Migloz, Maze Crusher`, label "pump +2K/+2K (remove 2K oil counters)"), main 1 and any main 2; both pay sites pay only the activations the oil covers (`PumpPayableActivations`); site 9 (`kActOilPump`) re-plans a Migloz cast in the same main. VIGILANCE + MENACE: ActivatePump mode 8, offered pre-combat while `OilVigilanceActivationLive` (it can attack, is not already vigilant, has the oil); menace inert. DESTROY: `ActivatePermAbility(CounterDestroyArtEnch)` paid in oil (`CounterDestroyCostPayable`), one action per legal target under human play (both sides, ours included). Human play sees all three. Autonomous play searches the pump; the root provider prunes the other two (USER 2026-11-21): `OffersOilVigilanceMenace` = no (`MTG_UNPRUNE=oilgrant`), `CounterDestroyArtEnchTargets` drops our own (`MTG_UNPRUNE=counterdestroy`) | `WriteDecisionJson` | plan picker / `renderBoard` | board |
| `main_phase` (reuse: **Primordial / Voracious / Neverwinter / Steelbane Hydra**'s X; Hydras 2026-11-11) | -- (plans, no chooser) | the Walking Ballista X branch: one `CastFromHand` per X. Human play offers every X 0..max (plus the X a same-plan Bloom / land-put can fund, `XPotentialFromSamePlanProducers`); max X includes a Gargos reduction the printed generic cannot absorb (CR 601.2f, `XSpellUnabsorbedReduction`). Neverwinter's X d6 is a RANDOM OUTCOME (`roll` play event), not a decision; Primordial's upkeep doubling is mandatory (`trigger` play event) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` + `target` (reuse: **Nissa, Who Shakes the World**'s +1 "Put three +1/+1 counters on up to one target noncreature land you control. Untap it. ..."; Hydras I3 2026-11-11) | `g_play_loyalty_chooser` (`LoyaltyTargetChooser`) for the land | WHICH ABILITY = the `PW#` plan action. Human play gets ONE representative targeted +1 plus the zero-target +1 ("up to one"); the targeted one re-asks the land at resolution over the FULL legal set (`NissaAnimateTargetLegal`: every noncreature land you control) in `ApplyLoyaltyAbility` (shared executor+rollout); default = the representative. An untapped basic target is tapped for mana first (the pre-tap fold), so its mana floats for the rest of the phase | `WriteTargetDecisionJson` with a `loyalty` prompt | `promptPanelHtml` (`d.loyalty` branch) | board |
| `main_phase` (reuse: **Nissa, Who Shakes the World**'s -8 "Search your library for any number of Forest cards"; Hydras I3 2026-11-11) | -- (plans, no chooser) | the COUNT is a plan variant: one `PW#` action per count 0..F (`Action::chosen_x` = count + 1, shown as "(N)" / "N Forest(s)" in the label and the variant sub), offered to the search and the human alike; `ResolveFetchForestsTapped` puts them tapped and shuffles. Which copies is not asked (identical basics in the list that runs her) | `WriteDecisionJson` | `renderBoard` | board |
| `main_phase` (reuse: **Garruk, Primal Hunter**'s +1 / -3 / -6; Hydras I3 2026-11-11) | -- (plans, no chooser) | one `PW#` action per ability; no targets, no further choice. The -3's draws reach the human through the main-phase re-prompt; the deck plays a second main (`DeckUsesSecondMain`, keyed on `draw_greatest_power`), so the -3 is offered in main 1 AND main 2 | `WriteDecisionJson` | `renderBoard` | board |
| `lifegain_counters` | `g_play_lifegain_counters_chooser` (`LifegainCountersChooser`) | `FireLifegainWatchers` (SpellEffects.h, shared executor+rollout; reached from the one `GainLife` hook) — Nykthos Paragon's "you **may** put that many +1/+1 counters on each creature you control. Do this only once each turn." Asked ONCE per life-gain **event**, not once per copy (every unused copy puts the same `amount` on the same recipient set and nothing can happen between two of them, so *which* copies are spent is unobservable — only the COUNT is a decision), and only while an unused copy is out. Reply = how many unused copies to spend, `0..copies_unused`; **`0` declines and does NOT consume a use**, which is what makes this a real choice rather than a dominated "may" — banking the wave for a bigger gain later in the same turn is a line. | `WriteLifegainCountersDecisionJson` | `lifegainCountersPanelHtml` | modal (enumerated count, attack_mode's centred shape) |
| `sacrifice` (reuse: **Surtland Flinger's attack-trigger fling victim**) | same `g_play_sacrifice_chooser` | `FireAttackSacFling` (SpellEffects.h, shared) — candidates are the ranked legal victims as battlefield indices; a NEGATIVE reply is the "you may" DECLINE | `WriteBounceDecisionJson` | `promptPanelHtml` | board |
| `dig` (reuse: **Tectonic Giant mode B, "choose one of them"**) | same `g_play_dig_chooser` | `ApplyAttackModalTriggers` impulse branch (SpellEffects.h, shared) | `WriteDigDecisionJson` | `digPanelHtml` | modal |
| `demonstrate` | `g_play_demonstrate_chooser` (`DemonstrateChooser`) | `EffectHandler::ResolveDemonstrate` (Creative Technique's cast trigger; the copy resolves before the original) | `WriteDemonstrateDecisionJson` | `demonstratePanelHtml` | modal (yes/no, echo's shape) |
| `echo` | `AIEngine::SetExternalEchoChooser` (`ExternalEchoChooser`; registry row added 2026-11-20 by the Creature Burn analysis -- the wiring predates it: Mogg War Marshal, now Keldon Champion) | `AIEngine.cpp` upkeep echo (~1830): asked only when paying is affordable and outside rollouts (unaffordable = forced sacrifice, no choice); the autonomous AI's pay/decline is the searched echo axis (`AppendEchoAxisRange`) | `WriteEchoDecisionJson` (`creature`, `echo_cost`, `heuristic_default`; reply 1 = pay, 0 = sacrifice) | `echoPanelHtml` (centred card-image modal, two buttons, AI default badged) | modal (yes/no) |
| `attach_host` | `g_play_attach_host_chooser` (`BounceChooser` shape) | `FireAttackDigAttach` (SpellEffects.cpp, shared executor+rollout combat) | `WriteAttachHostDecisionJson` | `promptPanelHtml` (attach_host case) | board |
| `jitte` | `g_play_jitte_chooser` (`FirebreatheChooser` shape) | `ResolveCombatDamage` (Combat.cpp, shared executor+rollout) — prompted ONLY when a double striker carries the Jitte (`mid_step`); reply `-1` = spend as the counters arrive, `N >= 0` = exactly N pre-strike; unanswered = bank | `WriteJitteDecisionJson` | `jittePanelHtml` | modal (turn-keyed `--jitte` side-channel, like `firebreathe`) |

KittyEquipment reuse notes (2026-08-13): the Armored Skyhunter attack-dig's *put* pick reuses the
`dig` type (`FireAttackDigAttach` → `g_play_dig_chooser`, source = the Skyhunter); only the attach
host needed the new `attach_host` type above.

KittyEquipment **v2-puresteel-hammer** reuse notes (2026-10-01): the new list adds two interactive
choices and **neither needs a new decision type or any new wiring site** — both were confirmed
present in the tree before being relied on, rather than assumed:
* **Sigarda's Aid**, "whenever an Equipment you control enters, you may attach it to target creature
  you control" → reuses **`attach_host`**, consulted from `FireEtbWatchers` (inside the existing
  `is_equipment` entrant gate). The decisive precedent is **soulbond**, not the attack-dig attach:
  soulbond already calls this exact chooser from inside that same enter cascade with `-1` as the
  decline arm for a printed "you may", which is byte-for-byte the shape needed here. Two things
  differ from the attack-dig attach and both matter: this trigger **TARGETS**, so shroud hosts are
  excluded (CR 702.18b), and an entrant that arrived **already attached** is skipped (which also
  keeps Grafted Wargear's prior-host sacrifice off this path).
* **Skateboard**, "when this Equipment enters, tap target permanent" → reuses **`target`** via
  `g_play_loyalty_chooser`, i.e. the same mandatory-both-sides ETB row Shriekmaw and Acidic Slime
  use. Legal set is every permanent on both sides (CR 603.3d); a forced single target is not
  prompted. Worth knowing when playing it: the tap's **payoff** against this opponent is zero (no
  path reads an opponent permanent's tapped state), but the **choice is real** because our own
  untapped lands are legal targets — the auto-pick is therefore a dominance ladder (an opponent
  permanent, else the Skateboard itself, a provable no-op) rather than a value heuristic.

Also new on that list but creating **no** decision: Dwalin's hone counters are mandatory and
untargeted, so they surface only as a board **counter badge** (`hone`) — which is a display
requirement, not an option: the counter total *is* each Equipment's hidden power bonus, exactly the
reason the spore and quest badges are documented as required.

KittyEquipment swap-screen reuse note (2026-10-05): **Ardenn, Intrepid Archaeologist**, "at the
beginning of combat on your turn, you may attach any number of Auras and Equipment you control to
target permanent or player" → the **target** reuses **`attach_host`**, consulted from
`FireBeginCombatAttach` (SpellEffects.cpp, shared executor+rollout combat, fired after the legend rule
and before attackers are declared). Legal set = controlled non-shroud creatures (the trigger TARGETS;
an opponent's permanent / a player is legal on paper but can only ever carry our Equipment to our
detriment, so it is not offered), the provider's `BeginCombatAttach` pick preselected, `-1` = the
printed "may". **The "any number" SUBSET is not surfaced**: for a human-chosen host the provider's
selection for that host moves (every piece whose move does not lower this combat's damage, loose
pieces included). A piece-by-piece multi-select would need a new decision shape; disclosed in the
deck's Stage 6a as a known gap rather than wired.

Colossus Hammer reuse note (2026-10-17): **Raubahn, Bull of Ala Mhigo**, "whenever Raubahn attacks,
attach up to one target Equipment you control to target attacking creature" → reuses **`attach_host`**
TWICE, consulted from `FireAttackAttachEquipment` (SpellEffects.cpp, shared executor+rollout combat,
at declare-attackers immediately before the Skyhunter dig). No new chooser typedef: the emitter adds a
**stage discriminator** `pick` (thread-local `g_attach_host_pick`, GameLogger.h, set around each call):
**`pick: "equipment"`** — options = every Equipment you control that is a legal target with some legal
attacking host (the full rules-legal set, not the search's identity-folded list), source = Raubahn, the
searched pair's Equipment preselected (`heuristic_default` -1 when the search attaches nothing), `-1` =
attach NOTHING ("up to one"); then **`pick: "attacker"`** — options = the attacking creatures that
Equipment may target, source = the Equipment, the provider's best host for it preselected, `-1` also
attaches nothing. Asked only when at least one pair would actually move something. The viewer
(`promptPanelHtml`) words both stages from `pick`, and **exempts the equipment stage from
`ONE_OPTION_AUTO`** (declining is a real choice even with one Equipment — the soulbond ruling of
2026-10-06); the attacker stage keeps the one-option auto-take (the target is then forced). Both ride
the positional `--choices` stream in chronological order (equipment, then attacker).

Turntimber Symbiosis reuse note (2026-08-21): the `look_top_put_creature_count` put also reuses the
`dig` type (`PerformLookTopPutCreature` → `g_play_dig_chooser`, source = `"<card> (put)"` — the
marker keys the onto-the-battlefield wording in both the emitter note and `digPanelHtml`). Under
human play the plan menu enumerates ONE empty-target cast (no clairvoyant named variants — they
leaked the top-7 into a no-reveal game and went stale the moment a same-line Worldly Tutor
reordered the library); the human picks at resolution off the REAL look, or -1 to put nothing.
Autonomous play keeps the searched named-variant axis unchanged. Unexpectedly Absent's target reuses `target` (the
tuck branch consults `g_play_target_chooser`; `allow_self_target` lets the CAST be offered with no
opponent creature on board). **Correction 2026-09-18:** this used to claim the tuck branch offered
"every nonland permanent legal, own side included". It did not — the viewer's legal list for a
Removal-template card came from `CollectOpponentCreatureTargets` (opponent CREATURES only) regardless
of `allow_self_target`, which only ever gated cast EMISSION. As of 2026-09-18 a card carrying
`allow_self_target` does get the both-sides list (`CollectCreatureTargets`), which is what makes
Swords to Plowshares self-targetable in the viewer (user request; the search is unchanged).
**Path to Exile** (2026-10-17, `land_search_for_removal_controller`) reuses BOTH: the plan menu
carries ONE target-less cast (castable while any legal creature exists on either side -- an own one
without shroud, or any opponent's), the `target` board click at resolution offers every creature on
both sides (TurnSolver apply_one's Removal branch; default = the plan's own target when it names one,
else your lowest-power creature, else the opponent's), and exiling YOUR creature then asks the
land-search `tutor_etb` prompt (basic, onto the battlefield tapped; `-1` declines with no shuffle, per
the ruling). The `remove` text names the land search, not life. Exiling an opponent creature asks
nothing more (their search is a no-op). Autonomous play searches the target instead (one variant per
own-creature class + the provider's opponent target) and the basic on `land_search_pins`.

Planeswalker loyalty-ability TARGET reuse note (2026-09-03): Oko's +1 (`elk_transform`), Bolas's +3
(`destroy_own_noncreature`) and -2 (`steal_creature`) all reuse `target` via a dedicated
`g_play_loyalty_chooser` (`LoyaltyTargetChooser`, `GameLogger.h`) consulted from
`ApplyLoyaltyAbility` (`SpellEffects.h`); `WriteTargetDecisionJson` gets a `loyalty_desc` string
(what happens to the chosen permanent) that flags the JSON with a `"loyalty"` field so
`promptPanelHtml` words the prompt without a damage number and never assumes the opponent's face is
a legal target. Deliberately NOT a new type — `target` already owns board-click selection over an
arbitrary legal set (the Soulfire precedent above). The **enumerator's** candidate set for these
three effects stays search-narrow (own permanents, value-filtered) so autonomous play is unchanged,
but under `HumanPlayActive()` each effect's `CollectActions` gate is loosened to LEGALITY ONLY (a
human is entitled to a play the AI ranks badly — e.g. Elking your own tapped mana dork on turn 2),
and at resolution `human_target` (SpellEffects.h) always offers the ability's FULL rules-legal set —
either side of the board, tapped or not — regardless of which single candidate the plan enumerated.
This also fixed a routing bug: `CheckLine` used to fold a loyalty ability's target into the `enchant`
(attach) sub, which speaks Aura vocabulary ("leave it unattached") for a walker that isn't attaching
anything — loyalty targets are now excluded from that path and asked only via the `loyalty`
ability-choice sub + this `target` decision. See also `LoyaltyAbilityText`/`LoyaltyActionLabel`
(SpellEffects.h), the single source of truth for how an ability prints in the dialog, the plan menu
and the history label — those three used to disagree (Bolas's -2 had no English mapping at all).
Balan's attach-all, Stoneforge's put, the Equip itself and the Jitte -1/-1 / lifegain modes are
`main_phase` plan lines (`equip=` / `attachall=` / `sfput=` / `jittemode=` LineSpec verbs) — see
**Board activations** below for how a human reaches them. **Incandescent Soulstoke**'s put ("{1}{R},
{T}: put an Elemental creature card from your hand onto the battlefield", LandfallElementals
2026-10-18) rides the same `PutFromHandAbility` action and `sfput=` verb -- one variant per distinct
Elemental creature name in hand; its plan label names the riders ("haste, sacrificed at end step").
**Fury**'s pitch evoke ("Evoke--Exile a red card from your hand") is likewise a `main_phase` choice:
one evoke `CastFromHand` variant per distinct red hand card (`evoke_exile` in the plan JSON, the
CheckLine `pitch` sub asked after the `evoke` mode sub in the choose dialog).

**"Equip all free to X" is a plan line too, and it is the one activation with NO board-click
affordance.** `equipallfree=<host m_number>` (`Action::Kind::AttachAllFreeEquipment`) is one action
covering N attaches, emitted only under human play, reached from the **⚔ button on the plan bar**
and nowhere else. The exclusion from the click path is deliberate and not merely a style choice:
the action names the HOST, so the option would attach itself to the host *creature's* click
affordance — and a creature normally offers no activations, so `opts.length` would be 1 and the
single-option fast path queues **without opening a picker**. Clicking a creature to look at it
would silently queue "attach every loose Equipment to this creature". Same exclusion, same
reasoning, as `equip=` (which moved to drag-and-drop). See `docs/design/viewer-line-macros.md`
§Feature 4 for why one action replaced the N-token macro.

**Replicate moved from a resolution dialog to a PLAN VARIANT (2026-08-26).** Its count is now
`Action::replicate_count`, fanned under human play as one cast variant per k with the cost priced at
`effective + k x printed`, and surfaced as a `replicate` `CheckLine` SubChoice (the splice pattern).
This is not cosmetic: a dialog asked at RESOLUTION is asked after the mana is already committed, so
the whole-turn payment had solved only the cast's own pips and could spend a coloured source on a
generic one, leaving the copies unaffordable — the play-tester's "it offered me `max_count: 0`" with
white sources untapped. Measured on slivers over 40 driven games: **12 games gain a copy the old path
never offered, 0 lose one, and 10 of the 12 went from a flat 0 to 1–2.** The dialog above is retained
as the FALLBACK for a cast no plan variant priced (a cast made inside a draw-breakpoint re-solve),
which is now 5 firings where there used to be 52. When a plan pinned the count, resolution obeys it
and does NOT re-prompt — the count is a decision already taken, and asking twice lets the second
answer contradict the mana the first one reserved. `MTG_REPLICATE_DIM=0` is the revert hatch.

**Board activations (an ability of a permanent ALREADY IN PLAY) — a FIFTH wiring site.**
These are not a decision `type` at all: they are part of the main-phase LINE, so the four sites above
do not apply and the registry cannot describe them. They need their own three things, and forgetting
any one makes the ability unusable by a human while every engine-side check stays green (this has now
happened to Call of the Wild, all three planeswalkers, Garth, and every Equipment in the deck built
around them):

> **THIS SITE IS NOW GATED (2026-08-25).** `scripts/audit_viewer_decisions.py` carries a
> `BOARD_ACTIVATIONS` manifest (param → the `activate` / `verb:<v>` marker its plan action must
> carry) and asserts, over the sweep, that the marker was actually OFFERED. It exists because the
> auditor used to classify every one of these params as *"rides main_phase"* — a claim it asserted
> and never checked — and four abilities shipped unreachable behind it: **Deathrite Shaman's**
> graveyard exile (a plan action with no `activate` flag), **Mutavault's** animate and **Sliver
> Hive's** token ability (no `Action::Kind` AT ALL — they were greedy mana sinks in
> `AnimateLandsShared` / `ActivateTapTokensShared`, so a human could neither ask for them nor decline
> them), and **Twinshot Sniper's** Channel (a from-HAND ability that serialised identically to
> casting the creature). An ability whose cost was never affordable while its source sat untapped is
> reported UNVERIFIED, not a miss — the manifest's third field is where that cost is read from.

1. **`activate: true` on the plan action** (`src/main.cpp`, the plan-action JSON). This is what makes
   the permanent's board thumb clickable — the GUI can only queue cards from HAND, so without the flag
   there is no way to express the ability. Add `activate_source` when the clicked permanent is not the
   action's own `card` (Stoneforge's put names the Equipment it puts, which is in hand).
2. **A LineSpec verb** the GUI writes (`verb` on the same action; absent = the ordinary `cast=`, which
   CheckLine matches inside its `orderNames` multiset). Give a kind its own verb whenever `cast=<name>`
   would be AMBIGUOUS with a hand cast of the same-named card — that is why `equip=` exists.
3. **A `SubChoice` in `TurnSolver::CheckLine`** for anything the verb does not encode. Every variant of
   one activation carries the same `card_name`, so with no sub they share a dedup signature, the first
   enumerated one wins, and the human silently gets it with no dialog. Which creature an Equip attaches
   to (`equip`), which loyalty ability (`loyalty`), which Jitte mode (`jitte`), how many times a
   repeatable ability fires (`activations`) all live here. Register the key's trailing relation word in
   `renderDimPick`'s `srcName` strip, or the dialog's header art 404s.

Anything decided AFTER the commit belongs in the choose-variant dialog (site 3); anything the verb must
NAME has to be picked at QUEUE time, which is what the GUI's activation picker (`activationPickerHtml`,
opened when one source offers several distinct activations) is for.

**The verbs added 2026-08-25** (all from the user's "abilities can't be used" report):

| verb | ability | why it needs its own verb |
|---|---|---|
| `gyexile=<mode>` | Deathrite Shaman's `{B},{T}: exile an instant/sorcery, each opponent loses 2` | the action names the SOURCE, so `cast=Deathrite Shaman` collides with hard-casting one of the other three copies |
| `gyreturn=<returned card>` | Haven of the Spirit Dragon's `{2},{T}, Sacrifice: return target Dragon creature card from your graveyard to your hand` | a land is played, not cast, so `cast=<land>` is meaningless — and unlike every other verb the value is the **returned card**, not the source: one Haven with three distinct Dragons in the graveyard is three different activations, and naming the land could not tell them apart |
| `animate=<land>` | Mutavault's `{1}: becomes a 2/2` | a land is played, not cast, so `cast=<land>` is meaningless; several copies must stay distinguishable |
| `taptoken=<source>` | Sliver Hive's `{5},{T}: create a Sliver`; Basri, Tomorrow's Champion's `{W},{T}, Exert: create a Cat`; Speaker of the Heavens' `{T}: create a 4/4 Angel` (2026-10-17, life-gated: only at starting life + 7, i.e. 27, or 37 in 2HG) | for Hive the `animate=` reason (a land is never cast). For the CREATURE sources (Basri, Speaker -- the Colossus Hammer list runs three Speakers) the value is the SOURCE on the battlefield: `cast=Speaker of the Heavens` keeps meaning the HAND copy whenever one is held (CheckLine's hand-cast mirror), so the verb is what names the board activation. A creature source obeys summoning sickness (`TapTokenSourceLive`, the one predicate the enumeration and both applies read): a Basri or Speaker that entered this turn is not offered -- before 2026-10-17 a sick Basri was. Speaker's activation is also offered in the post-combat main (human play always has one); autonomous play reaches it through the deck provider's restricted main 2 (`MTG_SPEAKER_M2`). **Bloodline Keeper / Lord of Lineage** (Vampires B, 2026-10-18): `{T}: Create a 2/2 black Vampire token with flying` on BOTH faces -- `taptoken=Bloodline Keeper` or `taptoken=Lord of Lineage` (the value is the face's current name); summoning sickness applies through the same predicate, so a Keeper that transformed the turn it entered still cannot tap |
| `taplife=<source>` (2026-09-30) | Wellwisher's `{T}: You gain 1 life for each Elf on the battlefield` | the `gyexile=` case exactly: the action names the SOURCE and SelesnyaLifegain runs **two** copies, so `cast=Wellwisher` cannot say whether you meant the board activation or hard-casting the copy in hand — both plans produce `orderNames == {"Wellwisher"}` and `CheckLine` matches whichever sorts first. The `board_acts` affordability probe cannot separate them either: it only picks up activations whose cost has a **positive mana value**, and this cost is `{T}` alone. **The first verb keyed on an `ability_mode` rather than an `Action::Kind`** — the whole `PermAbilityMode` family shares `ActivatePermAbility`, and only this mode needs a verb, so every other mode keeps the legacy verbless `cast=<source>` matching |
| `steal=<source>` (2026-10-18, Vampires B) | Captivating Vampire's `Tap five untapped Vampires you control: Gain control of target creature. It becomes a Vampire in addition to its other types.` (`PermAbilityMode::TapSubtypeSteal`) | the `taplife=` case: the action names the SOURCE and the Vampires list runs **two** copies, so `cast=Captivating Vampire` cannot say board-activation vs hard-casting the copy in hand. The cost is no mana (five untapped Vampires), so `board_acts` cannot separate them either. Neither the creature nor the five bodies are on the line: both are asked at resolution as board-click `target` prompts (below). Human play offers ONE unpinned entry per source while it is legal now (an opponent creature and five untapped Vampires, summoning-sick ones included) |
| `sacnamed=<Demon name or (no fetch)>` (2026-11-03, Shadowborn INT-2) | Shadowborn Apostle's `{B}, Sacrifice six creatures named Shadowborn Apostle: Search your library for a Demon creature card, put it onto the battlefield, then shuffle.` (`PermAbilityMode::SacNamedTutorPut`) | the `pod=` / `ooze=` reason: the action names a SOURCE that is any of up to eighteen copies (`cast=Shadowborn Apostle` is a hand cast) and the real choice is the FETCH, so the value is the Demon -- one source with four Demons in the library is four different activations (plus `(no fetch)`, a legal fail-to-find that still shuffles). The six bodies are never on the line: they are `sacrifice` board clicks at resolution. Human play offers one entry per legal Demon while six copies are on the battlefield (the main phase re-prompts after each cast); a second activation in the same main is a fresh entry once six copies remain |
| `transform=<source>` (2026-10-18, Vampires B) | Bloodline Keeper's `{B}: Transform this creature. Activate only if you control five or more Vampires.` (`PermAbilityMode::TransformSelf`) | the same two-copies reason (`cast=Bloodline Keeper` is the hand copy). Offered in both mains while the restriction holds now (no {T}: a summoning-sick or tapped Keeper may transform). Its IN-COMBAT window (after Mavren Fein's attack token) is the `dig` "(combat transform)" reuse, not a line verb. Lord of Lineage's token tap is the ordinary `taptoken=` (both faces carry the ability) |
| `facedown=<card>` / `facedownup=<card>` (2026-11-13, Morph viewer) | a morph / megamorph card (Blistering Firecat, Hystrodon, Den Protector) cast FACE DOWN for {3} (`face_down: 1`), or face down and turned face up at once (`face_down: 2`, {3} + the morph cost) | the `kicked=` shape: rides BESIDE the card's own `cast=` (`cast=X;facedown=X`) and is compared UNCONDITIONALLY (absent = the hard cast), because all three are casts of the same hand card under one name. Inert without a morph card (`Action::face_down` is set only by the morph emitter). GUI: the hand thumb's `▽ face down {3}` / `▽↑ down+up` badges (`LB.toggleFaceDown`, the toggleKicker contract); the `**` step carries `+facedown` / `+facedownup` |
| `face_up=<real card>` (Morph INT-2b; viewer 2026-11-13) | turn a face-down permanent face up in the MAIN phase (CR 702.37e special action; `PermAbilityMode::TurnFaceUp` / `TurnFaceUpLate`) | names the REAL card (the action's card is the synthesized `<real> (Face-down)` face; main.cpp emits `activate_source` = the real name). GUI: click the face-down permanent on the board (drawn dimmed with a `▽ face down · morph {cost}` band); a Den Protector cast face down THIS line is flipped with its hand thumb's `↑ flip it` badge (`face_up_from_hand`). The step runs where it sits in the queue |
| `landsearch=<source>` (2026-10-15) | Evolving Wilds / Terramorphic Expanse (`{T}, Sacrifice`), Myriad Landscape (`{2}, {T}, Sacrifice`), Khalni Heart Expedition (`Remove three quest counters and sacrifice it`) — `PermAbilityMode::SacLandSearch` / `QuestSacLandSearch` | the `taplife=` shape (keyed on the two `ability_mode`s): a land is never cast, so `cast=Evolving Wilds` is meaningless, and a Khalni may have a second copy in HAND, so `cast=Khalni Heart Expedition` cannot say crack-vs-hard-cast. The value is the SOURCE; WHICH lands it finds is never on the line — it is asked at resolution through the shared `tutor_etb` prompts (below) |
| `gyreturn=@random` (2026-10-15) | Haunted Fengraf's `{3}, {T}, Sacrifice: return a creature card AT RANDOM` | the `gyreturn=` verb with the sentinel value `@random` (`kGyReturnRandom`, plus `"gyreturn_random": true` on the plan action): there is no card to name because the player never chooses one. The engine emits ONE activation per source and draws the card at resolution from a seeded hash (the Gamble model); the viewer must never offer a pick |
| `channel=<card>` | Twinshot Sniper's `{1}{R}, Discard this card: 2 damage` | a from-HAND ability, not a board activation and not a cast — `cast=<name>` cannot say which of the two ways you are playing the card |
| `channel=<card>` (reuse, 2026-09-27) | Dimir House Guard's Transmute `{1}{B}{B}, Discard this card: search for a card with the same mana value` | the same from-HAND shape, so it rides Channel's kind and verb; the plan JSON adds `"transmute": true` only to relabel the hand badge. The found card is asked at resolution (human play) |
| `eternalize=<card>` (2026-09-27) | Timeless Witness's `Eternalize {5}{G}{G}` (exile it from the GRAVEYARD: a 4/4 black Zombie token copy) | activated from the GRAVEYARD: no board source to click and not a cast. The state JSON lists `eternalize_gy`; the GUI makes those graveyard thumbs clickable (`eternalizeCard`) |
| `unearth=<card>` (2026-11-14, Red Elementals) | Unearth `{cost}` (Hellspark Elemental's `Unearth {1}{R}`: return this card from the GRAVEYARD to the battlefield with haste; exile it at the next end step or if it would leave) -- `Action::Kind::Unearth` | the `eternalize=` shape: activated from the GRAVEYARD, so no board source to click and not a cast (`cast=Hellspark Elemental` is the hand copy). One entry PER ACTIVATION -- each graveyard copy is its own action, so two Hellsparks in the graveyard can both be unearthed in one line. The state JSON lists `unearth_gy` (one entry per copy); the GUI makes those graveyard thumbs clickable (`unearthCard`: a click queues one more copy until every copy is queued, then clears them). Sorcery speed: offered only in a main phase (pre-combat it attacks; post-combat it is a legal but dominated-looking line the search still sees) |
| `gyplay=<played card>` (2026-09-06) | Kaldring, the Rimestaff's `{T}: You may play target snow permanent card from your graveyard this turn. It enters tapped.` | `gyreturn`'s shape for the same reason: the value is the card LEAVING the graveyard, not the source — one Kaldring over a graveyard holding three distinct snow cards is three different activations. Unlike `gyreturn` the card goes straight to the BATTLEFIELD (tapped; a land consumes the land drop), so the verb also cannot collapse into a later `cast=` |
| `gycast=<graveyard card>` (2026-11-10) | Lurrus of the Dream-Den's "Once during each of your turns, you may cast a permanent spell with mana value 2 or less from your graveyard" | a CAST from the graveyard, so `cast=` (a hand card) cannot name it, and it is not retrace (no land discard) -- the value is the card LEAVING the graveyard, the `gyplay` shape: one Lurrus over three legal names is three different casts (one CastFromGraveyard action per name, ONE activation family, at most one per plan). The state JSON lists `gycast_gy` (GyCastOptionsNow -- the same list the enumeration emits from); the GUI makes those graveyard thumbs clickable (`gycastCard`; a second click on another card swaps the pick, since one permission is one card per turn) and queues a retrace-kind entry flagged `gycast`. Engine side the verb matches the same CastFromGraveyard set as `retrace=` (a retrace card is never a permanent). The cast's own choices are its card's (Squadron Hawk's `sac_tutor` search, an equip of a recast Jitte); a card that reaches the graveyard later in the turn, or a Lurrus cast this main, is the NEXT main_phase decision |
| `untapact=<source>[#<source m_number>][@<target m_number>]` (2026-10-18) | Activated untappers, `Action::Kind::ActivateUntap`: Crab Umbra's `{2}{U}: Untap enchanted creature` (source = the Aura, clicked as its chip on the host), Galvanic Alchemist's soulbond grant `{2}{U}: Untap this creature` (source = target = the paired creature, clicked itself), Staff of Domination's `{3}, {T}: Untap target creature`, Seedcradle Witch's `{2}{G}{W}: +3/+3 and untap target creature` | the `blink=` reason: the TARGET is the decision and every target variant of one source would write the same `cast=<source>` (and `cast=Staff of Domination` / `cast=Seedcradle Witch` collides with a hand copy). The `#<source>` pin is the `equip=` reason: two Staffs (a tapped one costs its `{1}: Untap this artifact` more to reuse) or two Umbras share a name. ALWAYS its own verb (no legacy split -- the kind is new, the `auraswap=` rule). A source with several targets ARMS like a blink outlet (click the creature on the board); a single target queues on the click. No count on the line: human play folds K to 1 and the phase re-prompts; the plan action is `repeatable`, so K clicks commit as K segments. CheckLine carries an `untapact` target sub (`<source> untaps`) for a wildcard line. Galvanic's soulbond PARTNER is not this verb: it is the existing `attach_host` soulbond chooser (the `soulbond` param, as for Silverblade Paladin) |
| `untaploop=<source>[#<source m_number>][@<target m_number>]` (2026-10-18) | The CLOSED-FORM untap loop (AccomplishedAlchemist chunk C2b): an `Action::Kind::ActivateUntap` whose count is `kUntapLoopToNeed` -- tap the Accomplished Alchemist, untap it (Crab Umbra / Galvanic grant / Staff of Domination with its gain-life bootstrap / Seedcradle Witch), repeat until the FLOATING mana pays the cheapest this-turn kill (Stroke of Genius at the opponent, Scholar's drain, Ezuri's pump; the Staff draws to a Stroke inside the loop; the Witch's own +3/+3 when the target attacks) | the same `#src@target` shape as `untapact=`, under its OWN verb so a single activation and the loop never match each other (`UntapActSpec::loop`). Offered to the human whenever the provider recognises the loop (the autonomous search gets the identical variant), listed in the ordinary picker beside the single activation (never the board-click arm, which could not tell them apart). Each tap's COLOUR is the loop's mana-payment choice (what the kill still owes), not a human decision; the human then spends the float in the same main phase |
| `tapdraw=<source>` (2026-10-18) | Staff of Domination's `{5}, {T}: Draw a card` (`PermAbilityMode::TapDraw`) | the `taplife=` shape, keyed on the mode AND emitted only for a source that also carries another `{T}` family (`self_untap_cost` / `tap_lifegain_cost` -- the Staff alone). Verbless, `act=Staff of Domination` matches its TapDraw and its (taplife-undeclared) TapLifegain plan alike, so draw-vs-lifegain would fall to sort order. Every other TapDraw source (Scrying Sheets, Frost Augur, Mariposa Military Base, Troyan) keeps the verbless `act=`/`cast=` line, so no saved reference changes. The Staff's `{2}, {T}: gain 1 life` is the existing `taplife=` (keyed on `tap_lifegain_cost`, which the loader derives from `tap_lifegain_flat`) |
| `selfping=<source>` (2026-11-17, Stuffy Doll) | Stuffy Doll's `{T}: This creature deals 1 damage to itself` (`PermAbilityMode::SelfPing`, `self_ping_damage`) | the `taplife=` case exactly: the action names the SOURCE and the list runs **two** Dolls, so `cast=Stuffy Doll` cannot say whether the human meant the board activation or a hard cast of the copy in hand. Keyed on the mode. Its damage resolves through the shared creature-damage pipeline, so the Doll's fixed-recipient reflection (no prompt) follows. |
| `tapping=<source>` (2026-11-21, Creature Burn) | A tap pinger's MANUAL `{T}: This creature deals 1 damage to target player or planeswalker` (Goblin Fireslinger, Cinder Pyromancer) / `... to any target` (Vulshok Sorcerer) -- `PermAbilityMode::TapPing`, `tap_ping_damage` | USER 2026-11-21: *"Let's leave the auto-tap, but add the option to manually tap."* Every automatic ping stays a fold (end-step sweep, Pyromancer's response ping on a red cast, the Browbeat pre-ping; a pinger the human tapped is simply not ready for them). The manual one is HUMAN PLAY ONLY: `TurnSolver::AppendHumanManualPingPlans` APPENDS one standalone one-action plan per ready pinger (untapped, not summoning sick) after every other plan, so no recorded index moves (a base-empty menu gets the tagged pass entry first, and the segment loop's frame/ordinal rules ignore both). Always its own verb (new mode, no legacy `cast=` matching; `cast=Cinder Pyromancer` is the hand cast). The action carries `alone` (LineBuild.segmentParts commits it as a segment of its own) and `repeatable` (a second click queues a second tap), so "tap Pyromancer, cast Bolt (it untaps), tap it again" is three segments in that order; a tap whose source is not ready by its turn is refused by the engine. It resolves through the shared `ResolveTapPing(..., ask_human=true)`, i.e. the same board-click `target` decision as every folded ping (players only / any target). Offered in both main phases |

**Reconfigure (Lizard Blades, 2026-10-17) -- no new type, no new verb.** Both halves of CR 702.151 are
board activations. The ATTACH half is an `Action::Kind::Equip` priced at the reconfigure cost, so it is
the existing `equip=` drag: a LOOSE Lizard is a creature AND an Equipment, so its thumb is both a drag
source (`data-equip`, it has Equip actions) and a drop target (`data-num`, other Equipment may go on
it); the engine never offers it onto itself (CR 301.5c), so `equipTargetsFor` never lights its own
thumb. Attached, it is drawn as an `auraAttThumb` chip on its host, still draggable (MOVE it). The
UNATTACH half is an `ActivatePermAbility` (`PermAbilityMode::ReconfigureUnattach`, `act_label`
"reconfigure: unattach it ...") on that same chip -- a click queues the verbless `cast=Lizard Blades`,
which CheckLine matches in the `orderNames` multiset. Verbless is safe ONLY because the list runs one
copy (an attached Lizard and a Lizard in hand cannot coexist); a list running two or more reconfigure
pieces of one name needs an `unattach=` verb, the `taplife=` shape. Sigarda's Aid / Ardenn putting a
Lizard on a host reuse their existing `attach_host` / begin-combat paths (Sigarda's Aid's chooser offers
every legal host plus decline).

**Snow deck dig-chooser reuse (2026-09-06, no new types):** two Snow decision points ride the
existing `dig` chooser rather than adding a type. (1) **Gated look-at-top** (Scrying Sheets /
Frost Augur `tap_draw_requires_top_supertype`): on a snow hit the chooser offers take-vs-leave —
decline leaves the card on top (the reveal is NOT a draw, and the take is a put-in-hand, per the
USER 2026-09-06 reveal≠draw convention). (2) **Ice counter placement** (Rimefeather Owl
`ice_counter_cost`): the chooser picks the target permanent; the heuristic default prefers a
non-snow OPPONENT creature (feeds the Owl count and, with Rimescale Dragon's `ice_counters_dont_untap`
out, tap-locks it) and skips own permanents while a dont-untap source is on the battlefield.
`snow_enter_scry` (Marit Lage's Slumber) is the ordinary `scry` type.

`animate` and `taptoken` are enumerated **only under `HumanPlayActive()`** (the `jitte_modes_open`
precedent) and the greedy sinks `AnimateLandsShared` / `ActivateTapTokensShared` **stand down** there,
so the human's answer is the only one — while autonomous play keeps the measured-better greedy and no
ground truth moves. `bestow` is NOT a verb: a bestowed cast already splits from the creature cast by
its `enchant` sub, and it now also emits an explicit `bestow` mode sub so the choose dialog can say
which of the two it is (before, the mixed sub/no-sub set fell into the flat fallback picker and the
two modes rendered as the same card name twice).

**THE FLAT FALLBACK PICKER IS GONE (USER 2026-09-01).** *"I would actually like to kill every one of
those confusing and ugly dialogs with overlapping text and random pictures for all decklists. Keep in
mind that for real decisions that need to be made we want a dialog or targeting on the board, but we
never want one of these dialogs."* `renderChooseFlat` — the "Choose how to resolve" grid that dumped
every variant into one row of repeated card art labelled by its whole line summary in a nowrap badge
— is deleted. Several engine comments still say a missing sub "drops the dialog into the flat
fallback picker"; read those as *the dimension walk cannot separate the variants cleanly*, which is
still a reason to emit the sub. What changed is only what happens when one is missing:
`renderChooseDialog` no longer bails, because a variant that lacks a dimension simply has no value in
it and `choiceOf` already reports that as `'—'` (rendered with a per-kind label like *"don't equip
it"*). The walk now owns every shape, and a dimension whose choices are not all distinct card art is
rendered as a LIST rather than a grid — the grid is what overlapped. Nothing else about real
decisions changed: they still get this dialog or a board click.

**EQUIP is the exception: it is a DRAG, not a click (USER 2026-08-24).** *"Change the means to equip
equipment to resemble the approach used for auras — rather than activate them normally you would drag
them onto a creature."* An Equipment in play (attached or not) renders `draggable` + `data-equip` and
is dropped onto one of your creatures; `equipTargetsFor` reads the legal hosts straight out of the
enumerated plans (`equip_host` / `equip_host_name` on the Equip action) exactly as `enchantTargetsFor`
does for Auras, and the drop stamps the host on the queued entry's `target`/`targetName` — the SAME
fields a dragged Aura uses. Two things follow from reusing those fields rather than inventing new
ones: the queued equip renders stacked behind its host like a planned Aura, and dragging it again
re-aims it in place (`retargetPlanAura`, never a duplicate — an Equipment has ONE host).
`clickActivationOptions` filters `equip` out of the click path, so an equip-only Equipment has no
click affordance at all while a Jitte — Equip plus two counter modes — still opens the picker for the
modes and is dragged for the attach.

**The host rides on the LINE, not on a sub-decision (2026-09-01).** `equip=` now writes
`equip=<name>[#<equipment m_number>][@<host m_number>]`, and the drag stamps both. It used to write a
bare name and leave the host to the `equip` sub-decision, which the viewer then auto-resolved from
the drag. That worked only while every host had a distinct NAME: the sub's `choice` string IS the
host's name, `CheckLine` dedups plan variants by a signature built from those strings, so with **two
Kor Duelists** in play all four (Wargear host, Greaves host) pairings shared a signature and three
were silently dropped before the viewer ever saw them — *"it doesn't allow me to equip Grafted Wargear
followed by Lightning Greaves to the second Kor Duelist; instead it ends up equipping the Lightning
Greaves to the first"* (KittyEquipment seed 6). No client-side shortcut can recover a variant the
engine already collapsed, which is why the fix is in the line. Consequences, all of them wanted:
a stamped line matches exactly ONE plan, so equipping is an **accept** with no dialog at all; the
source number distinguishes two copies of one Equipment (moving the attached Bonesplitter is not the
same play as attaching the loose one); and `EquipsMatch` treats a 0 as a wildcard, so an unstamped
legacy line still fans out as before. Belt-and-braces on the engine side: `SubChoiceHostLabel`
appends `#1`/`#2` to a same-named host in every board-object sub (`equip`, `enchant`, `sacrifice`,
the Jitte's `-1/-1` victim), so *no* dimension can silently collapse two creatures into one; and
`SubChoice.num` carries the m_number to the client, so the `attachPrefFor` auto-resolve matches by
identity rather than by a display string two creatures can share. Pinned by
`test/scenarios/kitty_equip_two_same_named_hosts.json` (four variants must survive) — asserting only
`choose` would still pass if two of the four vanished.

**An Equip is NEVER part of the `cast=` multiset (2026-09-01).** `CheckLine` used to fall back to
matching an Equip action by its card name inside `spec.casts` whenever the line declared no `equip=`.
Under that rule `cast=Bonesplitter` — *cast the copy in my hand* — also matched the plans that only
**attach** the Bonesplitter already in play, two plays with nothing in common beyond a name. The user
got a variant dialog on a plain equipment cast and, picking wrong, would have left the card in hand
(KittyEquipment seed 7 T3). Equip is now matched against `spec.equips` in **both** directions: an
empty `spec.equips` means *this line performs no equip*, so a plan that equips is not a match for it.
Pinned by `test/scenarios/kitty_cast_equipment_is_not_an_equip.json`.

**Equipping can also be decided FROM HAND (USER 2026-09-01).** *"Ideally we would allow equipping to
be decided from hand or by dragging the equipment on the field. That would mean two operations,
playing it plus equipping."* Dropping a hand Equipment on one of your creatures queues **both**
operations — the cast and the equip — and they encode as one line,
`cast=<name>;equip=<name>#<src>@<host>`, which matches the single plan the engine has always
enumerated for the pair (`land=Plains; cast: Bonesplitter, equip Bonesplitter → Kor Duelist`). That
plan was previously unreachable from the GUI: the only equip gesture was dragging a permanent that
does not exist until the cast resolves. `handEquipTargetsFor` gates the affordance on a plan that
really casts the card, so the drop is never a silent no-op; `equipSrc`/`equip_src` supplies the
m_number even from hand (numbers are stable across zones). The pair renders as ONE thumb on the host
— see the duplication note below.

**A queued equip is drawn ONCE (2026-09-01).** *"When equipping, the equipment remains in two places,
in the plan and separately on the field."* The queued equip has always rendered stacked on its
intended host, but the Equipment ALSO kept its own battlefield thumb (or its stack under its current
host, when being re-hosted), so the same card appeared twice on the field. `queuedEquipSrcNums()`
suppresses the resolved copy by m_number while its equip is queued, and the from-hand pair suppresses
the planned CAST thumb by the same rule. The HAND thumb deliberately stays visible with its queued
count badge — that is a different zone, not a duplicate.

**Umezawa's Jitte's +2/+2 is a main-phase activation like its other two modes (USER 2026-08-24).**
*"Pump for Umezawa's Jitte should be handled like the others. I should be able to activate them any
time counters are present."* It used to be reachable only inside combat (`JitteDamageMath`'s greedy
spend plus the pre-strike `firebreathe` prompt). It is now `JitteModeAbility` mode **3**, gated on
charge counters being present AND the Jitte being ATTACHED — "equipped creature" is not a target, so
an unattached activation is a guaranteed no-op and a plan menu must never contain one. Because
`ActivationFamilyKey` buckets every Jitte activation of one source into a single odometer group (one
per plan), spending SEVERAL counters is a repeat COUNT on `chosen_x` (the Call of the Wild pattern)
and surfaces as the `activations` sub, not as N actions. Both routes coexist: the main phase spends
what the human asks for, combat spends whatever is left.

**Spend the counters as they arrive (USER 2026-10-27).** One Jitte spend is NOT a main-phase activation:
a double striker's first-strike damage earns 2 counters, and those can be spent on its regular-damage
half (`JitteDamageMath`'s `s1`), which the search does by default. KittyEquipment v1 s15_gi14 T6 is the
case: Kor Duelist with Bonesplitter and a 2-counter Jitte swings 7 + 11 (+ Kemba's 2) = 20 into 18 life,
while any pre-combat spend tops out at 16. So `--jitte-prompt` (the viewer passes it) emits the `jitte`
frame for that combat only — when an attacker carrying the Jitte has double strike — and the frame offers
**spend as they arrive** (`-1`, the AI default) or **×N now, bank the rest** (the first strike's 2 are then
banked too). No other combat prompts (still no dialog on attack); an unanswered turn banks, even when
another turn of the same game has a recorded answer. `test/viewer_protocol_check.py` rebuilds `--jitte`
from the recorded `jitte` frames, and `scripts/ref_promote.py` pins `-1` on the search's turns.

**Firebreathe amount (#4) — the first COMBAT-phase decision, and the first on a KEYED SIDE-CHANNEL.**
At combat, leftover mana is spent greedily on attacker pumps (`ApplyFirebreathing`). The human instead
picks how many pump ACTIVATIONS to buy (0..max, default = greedy max), so they can hold mana back.
Because it fires at combat (attackers + leftover mana unknown at main-phase commit) it CANNOT ride the
main-phase plan and must not shift the positional `--choices` stream, so it rides a **turn-keyed
side-channel** `--firebreathe "turn:count,..."` (firebreathing fires once per combat = once per turn).
`--firebreathe-prompt` makes the engine emit the decision (exit 70) for any unanswered combat turn; the
viewer always passes it. **Existing references (no `--firebreathe`) replay byte-identically as greedy —
the payoff of the decision-indexed side-channel design** (`docs/design/decision-indexed-choice-protocol.md`).
The client records the amount in `S.firebreathe` (a `{turn: count}` map, sent in `cfg()`), NOT `S.choices`;
`commitFirebreathe` pushes a ZERO-int `S.steps` entry carrying the turn key (`fb`) so undo (`rollbackStep`)
pops it and drops the side-channel entry, keeping the #2 checkpoint/step bookkeeping 1:1. Chooser nulled
in `RevealLogPause` (search/rollout greedy) and installed only when there's a recorded answer or live
prompting → autonomous + reference-check runs are byte-identical.

**Dragonstorm `dragon` put override:** the human picks WHICH library Dragons enter (Dragonstorm's
tutor-to-battlefield), up to `max_puts` (the storm count); the engine keeps the rule's fixed play
ORDER (`DragonstormProvider::TutorToBattlefieldPutOrder` — Lathliss → Scourges → Utvara → haste). The
reply is ONE int per candidate (1 = put this copy), read positionally like `divide` / Soulfire, so any
subset is expressible; `heuristic_subset` / `ai_set` = the rule's default (pre-checked). The
`tutor_to_battlefield` param maps to `dragon` in the auditor manifest (was `main_phase` while the
selection was search-only). The SELECTION is the human's; the ORDER stays the rule's.

**Genesis Wave `dragon` put override:** `{X}{G}{G}{G}` reveals the top X and lets you put *any
number* of the revealed PERMANENT cards with mana value ≤ X onto the battlefield (the rest are
milled). `PerformGenesisWave` does the legality filter itself, so `candidates` are the already-legal
revealed permanents in REVEAL order and `max_puts` = `candidates.size()` — "any number" has no cap.
Reply shape is the standard one int per candidate. `ai_set` = `DecisionProvider::GenesisWavePutPicks`
(every legal permanent except a duplicate legend and a creature whose mandatory ETB would destroy one
of ours). Two things differ from Dragonstorm: the picks are a PRESELECTED DEFAULT rather than a plan
pin (Bilbo's `ask_human_despite_pin` semantics), and an **empty reply STANDS** — deselecting
everything puts nothing, and the engine must never top the selection back up. `reveal_x_put_permanents`
maps to `dragon` in the auditor manifest. Two other surfaces come along for free: the **value of X**
is a `main_phase` plan variant (the `{X}` enumeration branch emits every legal X 0..max under
`HumanPlayActive()`, and `main.cpp` already appends `" (X=n)"` to a `has_x` cast with no tutor target),
and a put **Selesnya Sanctuary**'s mandatory land return reaches the existing `bounce` chooser through
`ResolveLandEnterEtbExtras` → `BounceKarooLand`. Every revealed card is also reported with an explicit
`battlefield` / `graveyard` disposition through `EmitReveal` (the Muxus precedent) — mandatory, not
cosmetic: without it the history shows X cards revealed and no indication of what happened to them.

**Defense of the Heart `sac_tutor` upkeep put:** at the controller's upkeep with the opponent on
3+ creatures, the enchantment sacrifices itself and puts up to two library creature cards onto the
battlefield. The human picks WHICH creature copies (same reply shape as `dragon`: one 0/1 flag per
candidate, read positionally; candidates enter in ascending candidate order). `ai_set` = the
provider's `SacTutorPutList` default (closed-form immediate-drain maximisation — token-makers enter
before a Massacre Wurm so its sweep catches the fresh tokens). "Up to two": an empty selection is
legal. The `upkeep_sac_tutor_creatures` param maps to `sac_tutor` in the auditor manifest.

**Light-Paws `lightpaws` tutor-attach:** when an Aura you CAST resolves, Light-Paws, Emperor's Voice
searches your library for an Aura (MV ≤ the cast Aura's, a name you don't already control, whose own
enchant restriction Light-Paws satisfies) and puts it onto the battlefield attached to itself. The human
picks WHICH Aura — the panel shows the whole library Aura pool (a search reveals your library) with the
fetchable copies clickable and the rest LOCKED, plus a "Fetch nothing" (it is a *may* search). Reply = a
pool index, or `-1` to decline; `heuristic_default` = the engine's highest-static-power eligible Aura.
Each Aura you cast in a turn triggers its own fetch → its own decision. Autonomously byte-identical (the
chooser is nulled in every search/rollout by `RevealLogPause`; `aura_cast_tutor_attach` maps to
`lightpaws` in the auditor manifest, was a heuristic-picked known gap while the fetch was engine-only).

**Creature-sac outlets (Skirk Prospector / Siege-Gang / Pashalik) — the ACTIVATION is a line verb,
the VICTIM reuses `sacrifice`.** Two halves, deliberately split (2026-08-08, viewer issues #1/#2/#4/#8):

- *How many activations* rides the line as the repeatable **`sacout=<outlet name>`** verb
  (`LineSpec::sac_outlets`, `ParseLineSpec`, matched in `CheckLine`), one token per creature
  sacrificed. It needs its own verb because these are neither hand casts nor a pass — Skirk's
  "Sacrifice a Goblin: Add {R}" used to be an *implicit* mana source the enumerator added only when
  a cast needed it (`planSacs`), so a human could not ask for one, and a sac-only line read as
  "cast nothing" at `CheckLine` stage 0. **An empty `sac_outlets` keeps legacy matching**
  (`SacForMana` implicit, `SacCreatureOutlet` via `cast=<name>`), which is what keeps saved
  references validating unchanged. In the GUI a sac outlet is a board click like Krenko's tap; the
  queued entry is `{kind:'activate', sacout:true}` so every existing planbar/badge renderer works,
  and only `encodeLine` branches.
- *Which creature dies* is answered at RESOLUTION by the existing **`sacrifice`** board decision, so
  the human picks against the real board (a burst of k prompts k times, as each sac resolves).
  `ChooseSacOutletVictimIndex` addresses victims by BATTLEFIELD INDEX, not card number — tokens all
  carry `m_number == 0`, so the card-number path the heuristic uses cannot distinguish two tokens.
  Returns -1 with no chooser installed → the autonomous `CanonicalSacVictim` path is byte-identical.

Also: `DeferSacOutletPreCombat` (a measured-neutral *perf* prune that hides the value outlets from
the pre-combat main) is skipped under `HumanPlayActive()` — to a human the outlet just vanished from
main 1 and reappeared in main 2.

**Vampires A2 outlets (2026-10-18) -- the SEARCH fans, the HUMAN is asked at resolution.** Falkenrath
Pit Fighter ("{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards"), Stromkirk Condemned
("Discard a card: Vampires you control get +1/+1") and the Blood token ("{1}, {T}, Discard a card,
Sacrifice this token: Draw a card"). Autonomously each activation is emitted once per (distinct
hand-card name x, for Pit Fighter, identity-folded victim class) with the picks baked on the Action
(`discard_name`, `sac_victim_id` / `victim_name`); under `HumanPlayActive()` each is ONE menu entry
with nothing baked, and the choices are asked at resolution, in COST ORDER:
- `discard` (the source's name as `NonCleanupDiscardContext`) -- every activation;
- then `sacrifice` (Pit Fighter only; the legal Vampires, the outlet itself included).
Line verbs: Pit Fighter rides the `sacout=Falkenrath Pit Fighter` verb (a SacCreatureOutlet); Stromkirk
Condemned's pump is an ActivatePump whose name collides with a hand copy, so a human line names it with
the generic `act=Stromkirk Condemned` board token; Voldaren Estate's Blood creation is the verbless
`cast=Voldaren Estate` (a land is never a hand cast -- the Conservatory precedent; plan JSON carries
`"makes_blood": true`) and the Blood crack `cast=Blood Token`. Bloodghast's "you may return" is the
`revive` row above. The land after a Bloodghast discard / sacrifice is the existing `landafter=` (-1)
position. All human-play only: every chooser is nulled by `RevealLogPause` in search and rollouts.

**Targeted tap abilities (Kessig Wolf Run, Tidal Warrior, Rishadan Dockhand, Silvergill Douser).**
"{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn"
(`PermAbilityMode::TapTargetPump`). The autonomous enumerator considers legal target variants.
Human play keeps one representative target per X in the plan menu, then
asks for the target through the `target` board-click frame when the activation happens. This uses the
live board, so Tidal Warrior can target Rogue's Passage played earlier in the same line. The human
still chooses EVERY legal X 0..max for Wolf Run (its own {C} cannot pay for its {T} ability). The line
verb is the verbless land convention, `cast=Kessig Wolf Run`; CheckLine carries the `x` sub for X,
while the target is chosen on the battlefield. Autonomously the deck provider may fold both
(LandfallProvider: one attack-eligible target, X = all remaining mana -- `pump_x` -1).

**Targeted tap fight (Contested Cliffs, Beasts B 2026-11-21).** "{R}{G}, {T}: Choose target Beast creature
you control and target creature an opponent controls. Those creatures fight each other"
(`PermAbilityMode::TapFight`, `tap_fight_cost`). Autonomously one variant per (own Beast identity class x
opponent creature identity class), both pins on the Action (`sac_victim_id`, `enchant_target`; plan JSON
`fight_own` / `fight_opp`). Under `HumanPlayActive()` it is ONE main-phase entry with NO pins (a pinned
`enchant_target` would read as a queue-time aura host), and both targets are asked at activation, before the
mana, through the existing `target` board-click frame via `g_play_loyalty_chooser` (the Voracious Hydra
precedent): our Beast first, then the opponent's creature, each over the full rules-legal set. Line verb: the
verbless land convention, `cast=Contested Cliffs`. No new decision type (bucket A).

**World War Hulk (Saga) and Natural Order — every choice happens IN ITS ZONE (2026-09-17).** A user
hand-playing the promoted Stompy list found four decisions the viewer never offered. All four are now
surfaced, and none of them uses a dialog for an object that is already on screen:

| decision | mechanic | chooser | where you click |
|---|---|---|---|
| Hulk ch. I — which creature to free-cast | additional permission ("**can** be cast") | `g_play_free_cast_chooser`, `zone:"hand"` | **HAND** |
| Hulk ch. I — decline | — | same frame, reply `-1` | a Decline button, no modal |
| Hulk ch. II — three +1/+1 counters | **targets** | `g_play_loyalty_chooser` | **BATTLEFIELD** |
| Hulk ch. III — double P/T | **targets** | `g_play_loyalty_chooser` | **BATTLEFIELD** |
| Natural Order — sacrifice victim | **additional COST** (CR 601.2h) | `g_play_sacrifice_chooser` | **BATTLEFIELD** |

Three points worth keeping:

- **Chapter I prompts even with ONE candidate**, unlike every board chooser here (which skip a forced
  pick). Declining is itself a legal line — the card grants a permission, not an obligation — so with
  one candidate the choice is still real. Before this the engine simply could not express "keep it".
- **The Natural Order victim moved from a QUEUE-TIME sub to this resolution frame**, and that is what
  widened it. The searched victim is baked during action collection, *before any plan exists*, so it
  was a snapshot of the pre-plan board: a creature the same plan casts could never be sacrificed.
  Measured on seed 16 — the declared line `land=Forest;cast=Fyndhorn Elves;cast=Natural Order` used to
  fan 26 variants offering only `{Llanowar Elves, Elvish Archdruid}` as victims (the board *before* the
  line), and now fans 13 (fetch targets only) with the victim asked at resolution off a board that
  holds the freshly-cast Fyndhorn Elves. The queue dialog halved and stopped lying.
- **The `sacrifice` sub's old ordering rationale was wrong and is retired.** It claimed the victim had
  to be asked before the fetch because "a sacrificed Worldspine Wurm shuffles itself back in and is
  then a legal target". `CollectActions` computes the tutor candidate list ONCE and crosses it with
  the victim list, so the fetch options are identical for every victim — the coupling never existed.

All five are **human-play only**: every chooser is nulled by `RevealLogPause` in search and rollouts,
and the paths are param-gated on `saga_chapters` / `sac_additional_creature_color`, which only this
deck's two cards carry. Verified rather than assumed — 5,600 autonomous games (d0/d3/d5/2HG) produce
byte-identical batch digests before and after.

**Soulfire Eruption / Crackle with Power full-board targeting** does NOT use a distinct type:
the `g_play_soulfire_chooser` (`SoulfireTargetChooser`) lambda in `main.cpp` **reuses the generic
`target` decision** (via `EnumerateTargetSets`, tagged `random_damage`, `source` = the spell name)
— so at runtime these surface as a `target` decision with a full subset enumeration, not as a
`soulfire_targets` type. `WriteSoulfireDecisionJson` exists but is **dead code (never called)**;
treat `target` (source-matched) as the decision to verify. *(Confirmed by live trace 2026-07-08:
Soulfire cast → `target`, source="Soulfire Eruption", 256 = 2⁸ subset options.)* **Its reply is NOT an
option index:** the chooser reads ONE 0/1 flag per `legal_targets` entry, in order (issue #8; the frame
repeats until all are in), so `options` only illustrates sets and `options[heuristic_default]` is the AI's
pick. `test/viewer_protocol_check.py` `engine_default(d, nth)` answers an unrecorded one that way. The plan-variant
own-target **count** (`soulfire_own_targets`) still rides the `main_phase` plan list separately.

Plan-variant sub-decisions ride the `main_phase` plan list rather than their own `type`
(the human picks a plan index): `tutor_target`, `fetch_target`, `chosen_x`, `ponder_keep`,
`soulfire_own_targets` (count), `enchant_target` (which creature an Aura enchants — Bogles),
`land_face` (which face of a modal double-faced Pathway land to play — Branchloft {G} vs
Boulderloft {W}).
**`fetch_target` is the human-play fetchland route again since 2026-11-14, with a HOLD option** (USER: *"Human
play doesn't need to keep the hold, at least by default"*, *"maybe the right way to do this is to allow deferring
the fetch in the choice dialog?"*, *"I would be okay with it being on all of the time"*). A zero-mana one-life
fetchland's land drop is one plan per legal target -- CheckLine's `fetch` sub ("Arid Mesa fetches Sacred
Foundry"), the choose dialog's grid -- resolved on play, PLUS one plan whose `fetch_target` is the sentinel
`kFetchHoldTarget` = `(hold: crack later)` (SpellEffects.h; shown as the fetch dialog's footer **Hold** button
where Cancel used to be; Undo backs out of the plan): `PlayLandCore`
(LandPlay.cpp, shared by executor and rollout) then plays it uncracked, and its activation (`landsearch=` /
`act=`, with the `tutor_etb` prompt at resolution) is offered in later frames. Always offered (`HumanFetchHoldVariant`,
DecisionProviders.cpp): at every life total (the <=3-life hold is an autonomous safety) and with a single legal target.
The target list is the FULL legal set: `WidenHumanFetchTargets` appends every subtype-legal library land the provider's
`FetchCandidates` narrowed away (Modern RW Burn / Anti-Lifegain / Five Colour return one pick), so the target is the
human's, never the provider's. No lever. A `fetch_activation` reference without the `fetch_on_play` stamp was played
under the earlier forced hold and replays with `--legacy-human-fetch-hold` (no on-play drop, no hold plan). With a
fetch on the battlefield the crack-first roots run in human play too, so `act=<fetch>;cast=X` /
`landsearch=<fetch>;cast=X` paid by the fetched land is one plan (pre-cast crack); its `tutor_etb` default is the
pick the plan was priced with. Autonomous play never emits the hold variant (byte-identical).
For these the only per-deck work is confirming **every** legal option appears as a distinct plan
variant (human-play runs unpruned). `enchant_target` is emitted directly by `CollectActions`
(one variant per `LegalEnchantTargets`, no provider narrowing) and labeled in `SummarizePlan`
("Rancor → Kor Spiritdancer") + the per-action JSON (`enchant_target` + `enchant_target_name`),
so distinct placements are human-distinguishable. NB the human-play `plan_signature` dedup
(`TurnSolver::EnumeratePlans`) must key on `enchant_target` alongside `tutor_target`/`chosen_x`/etc,
or plans differing only in the aura's target collapse to the first-enumerated creature — a
dead-decision bug the Auras claude-play sweep caught (2026-07-23) and fixed. The autonomous dedup
still keys on cast NAMES only (byte-identical GT), delegating the target to the heuristic there.
**Optional ETB tutors carry a decline variant** (`tutor_optional`: Forerunner of the Coalition, Giant
Harbinger — "you MAY search"). A permanent's ETB tutor fetches with `human_repick` false, so the menu's
named `tutor_target` variants are the human's only say; under human play `CollectActions` appends one
more cast variant whose `tutor_target` is the sentinel `(decline search)` (`kTutorDeclineTarget`), which
`PerformTutor` resolves as a decline on both the executor and rollout paths. **Woodland Bellower** (Beasts H,
2026-11-22: "you may search ... put it onto the battlefield, then shuffle") is the same shape on the PUT route: one
main-phase cast variant per distinct legal name (`tutor_target`) plus `(decline search)`, carried into its own ETB
(`FireOwnEtbTriggersBody` step 4b -> `PerformTutorToBattlefield`, the pin suppresses the Dragon multi-pick), where the
decline puts nothing and does NOT shuffle; no resolution frame re-asks. A tutor SPELL needs none (its
resolution `tutor_etb` frame already takes -1), and a Vial/put-route ETB tutor asks `tutor_etb` with -1 =
decline. Autonomous enumeration never emits it (the search's decline is the `tutor_choice` index axis).
**Land searches reuse `tutor_etb` as SEQUENTIAL per-land prompts** (2026-10-15; core/LandSearch.h
`PerformLandSearch`, the SHARED resolution helper, so the frames fire on `ApplyPlan`, at the upkeep (Search
for Tomorrow cast off suspend) and in combat (Primeval Titan's attack trigger) alike). Rampant Growth,
Search for Tomorrow, Cultivate, Evolving Wilds, Terramorphic Expanse, Myriad Landscape, Khalni Heart
Expedition and Primeval Titan ask ONE `tutor_etb` frame per land, in destination order, each over the live
legal NAMES given the earlier picks (copies left; Myriad's second prompt offers only basics sharing a land
type with the first), sorted by name so the list never leaks the library order. The `source` label says
where the land goes ("Cultivate -- basic land onto the battlefield tapped (1 of up to 2)" / "... into your
hand (2 of up to 2)"). `-1` on the FIRST prompt of an optional search (Primeval Titan's "you may") declines
it (no shuffle); any other `-1` stops early (a search for a card with a stated quality may fail to find).
The default is the autonomous pick. The plan menu carries ONE target-less cast / activation -- the search's
`land_search_pins` / attack / upkeep axes are never fanned under human play, so nothing is asked twice.
**Vial-put ORDER is NOT a decision** (USER 2026-10-06: "I should not be asked for an order. The order
is apparent."). A put is sequenced like a cast of its creature: the human's queued order is applied as-is
(the put is a `--cast-order` slot under its creature's name), and the search uses the deck's cast order.
The menu summary lists puts and casts in RESOLUTION order. There is no `Aether Vial timing` sub and no
`vial_after_casts` plan field any more (`docs/design/vial-put-interleaving.md`).
`land_face` follows the same pattern: `EnumeratePlansWithLand` emits one land-play variant per face
(both carry the front hand-card `land_to_play`, so both survive `CheckLine`'s land-name match and
surface as a `face` choose sub); the DB synthesizes the back face (`mdfc_back_name`/`mdfc_back_produces`)
and `PlayLandByName`/`TryPlaySpecificLand` enter the chosen face's identity in lockstep (fd-diverge 0).
The human-play `plan_signature` keys on `|face=` so the two faces don't collapse; the autonomous dedup
stays cast-name-only (this IS a modeling change, so autonomous GT shifts — Pathway now commits to one
colour instead of a dual).

**AN AURA IS NEVER OFFERED "unattached" (USER 2026-09-01, EldraziDisplacerFlicker).** *"Auras cannot
be unattached. That option should not be offered by dialogs."* CR 303.4 — an Aura enters attached to
the target chosen as it was cast; only an **Equipment** can sit loose, which is why `equip`'s missing
value still reads *"don't equip it"* and the attack-dig `attach_host` prompt still offers **Leave
unattached** (that prompt is gated on `params.is_equipment` in `FireAttackDigAttach`, so an Aura
cannot reach it). The offending option came from the choose dialog's dimension walk: a variant with
no `enchant` sub reports `'—'`, which `renderChooseDialog` labelled *"leave it unattached"*.
**CheckLine drops that sub whenever it cannot NAME the host** — its lookup scans battlefield
*creatures* and then the hand, so an "Enchant land" aura (Wild Growth / Fertile Ground / Overgrowth /
Trace of Abundance) attached to a land **already in play** carries no sub, while the same aura
attached to the land being **played this turn** does (the hand fallback finds it). The viewer now
recovers the host from the enumerated plan's own `enchant_target_name` before the walk, so that
dialog asks *"Aether Hub or Conservatory?"*; `'—'` for an `enchant` dimension can now only mean a
plan past the emitted-plan cap and reads *"another host"*.

> **CLOSED (engine, in two halves):** because the sub is what the `CheckLine` dedup signature is
> built from, TWO land hosts that are both already in play shared an EMPTY signature and collapsed,
> so the human was never asked which one. Half one (fixed 2026-09-03): the `enchant` `addSub` branch
> of `TurnSolver::CheckLine` resolved the host off battlefield CREATURES only, so a land host in play
> produced no sub — it now accepts any battlefield permanent. Half two (fixed 2026-09-05, USER: EDF
> seed 2 T2 "I tried to put Wild Growth on the Conservatory and it changed it to the Yavimaya
> Coast"): the per-cast payment in BOTH realization sites (rollout `apply_one` + executor
> `CastSpellFromHand`) greedily spent the Aura's own declared host on the Aura's cost, so every
> battlefield-host ordering carried `would_drop`, CheckLine's drops-filter discarded them, and the
> only surviving host was the land being played. Both sites now RESERVE the declared host across the
> Aura's payment (retried unreserved on failure) — the realization twins of the reservation
> `SubsetPayableWithFilters` / `SubsetPayableSequential` already made.

**Archangel free cast (`free_cast`) — a one-time TRIGGER, not a menu option.** Maelstrom Archangel's
"whenever this creature deals combat damage to a player, you may cast a spell from your hand without
paying its mana cost" is modelled as a banked charge (`GameState::free_casts_available`) spent in the
post-combat main: against a passive opponent nothing happens between the combat damage step and the
second main, so the timing is equivalent. The charge was originally spent through `#FREE` **plan
variants** in the ordinary main-phase menu, and that was wrong in two ways the player hit directly:
a one-time trigger became a standing option castable at any point in the phase, and because the paid
and free variants of one card carried the same `CheckLine` signature the dedup kept the PAID one, so
simply queuing the card silently threw the charge away. It is now asked ONCE, before the plan menu,
with a decline option ("may") -- exactly the shape of the Lackey put above. The chosen spell is applied
through the normal commit path (`ApplyPlan` on the enumerated single-action free plan), and the bank is
zeroed either way, so no `#FREE` variant ever reaches the plan menu in human play. The AUTONOMOUS search
still uses the plan-variant path (the chooser is null there, and nulled by `RevealLogPause` in every
rollout), so ground truth is unaffected.

### Duel: the opponent's choice in a resolution (W3-MODAL R8, 2026-12-25)

`fof_separate` and `opp_choice_pick` are DUEL asks (`HumanAsk`, the `duel_*` route: `tools/play/duel.js` DUEL_TYPES,
`index.html` SUBDECISIONS + titles), not goldfish choosers. When the ENGINE side resolves Fact or Fiction (or Intuition /
Gifts Ungiven) on its real turn, the HUMAN opponent separates the revealed cards into two piles (`fof_separate`: one
option per distinct split, name-multiset folded, "pile A: ... | pile B: ..."; option 0 = the provider rule's split) or
picks for it (`opp_choice_pick`). Call site: `src/duel/DuelModal.inc` OppChoiceSearch (the hook P8 left in
`oppchoice::OpponentChooses`). The caster's own pile is P8's goldfish `fof_pile` dig prompt. The in-process route
(the viewer's default, `MTG_DUEL_VIEWER_PROC` unset / `inproc`) asks the human. NAMED DEFERRAL `opp_choice_split`: on the
opt-in split route (`MTG_DUEL_VIEWER_PROC=split`) the decision has no wire message yet (owed with R4's `window_x_op`), so
the human is NOT asked there: the provider rule's split is taken and the duel records the counted GAP `opp_choice_split`
(stderr `[duel-split] ... GAP opp_choice_split`; the recording is not comparable). NAMED DEFERRAL: no card-image grid
yet (labels only; R9 owns the stack panel / art).

### Duel: the response exchange (W3-R9, 2026-12-25)

The duel's response exchange (`src/duel/DuelExchange.h`; `docs/design/duel-control-response-architecture.md`
sections 3 and 10) is UNCAPPED for every side: a counter war, a re-response after a resolution (CR 117.3b) and a second
act stacked on your own (117.3c) are all reachable, and EVERY node where the human decides is a prompt
(`exch::AskHumanAt`, called from `GenericWindowY`). These are DUEL asks (`HumanAsk`, the `duel_*` route:
`tools/play/duel.js` DUEL_TYPES, `index.html` SUBDECISIONS + DUEL_TITLES + the duel panel), not goldfish choosers.

| type | when | options | extra keys |
|---|---|---|---|
| `duel_priority` | the human holds priority in an exchange and has at least one legal action (it replaces `duel_window` -- the responder's first act -- and the exchange's `duel_answer`) | 0 `Pass`, then each act of the human's menu (`MenuCtx::human` / `ExchangeCtx::human`: unpruned, except the named gap below), labelled with its target object ("Counterspell -> Dismiss") | `window`, `level` (acts so far), `stack` (top first: `ord`, `mine`, `name`, `num`, `target` = the countered object's `ord`), `held` (the human holds priority because it just acted), `as_responder` (the human is the window's responder), `spell` / `spell_num` (the window's object) |
| `duel_tax_pay` | a tax counter ("unless its controller pays {N}") resolves against the human's object and the human can pay | 0 `do not pay`, 1 `pay {N}` | as above + `choice` ("tax {N}") |
| `duel_follow_up` | an object of the human's resolved and puts a follow-up on the stack (a Chain Lightning copy-back; Gearhulk's trigger target / free recast and Snapcaster's graveyard target when R7 lands) | 0 `decline` (a "may"), then each follow-up | as above |
| `duel_res_choice` | any other resolution choice the human makes (`ResChoice` without its own `ask_type`) | candidate 0 = the provider's default, then the rest | as above + `choice` |
| a `ResChoice::ask_type` | a resolution choice whose builder names its prompt (`fof_separate`, `fof_pile`, ...) | the builder's candidates | as above + `choice` |
| `duel_owner_choice` (R9b) | inside an exchange, a choice the human responder's own resolving object makes in its own state (`OwnerChoose` in `resolve_own`: Brainstorm's put-back, a cycling scry, Cyclone's free cast) -- one prompt per choice, at the node where it resolves; the queued owner op replays the picks, so the human is not asked again when its state is applied | each candidate (option 0 = the provider's default) | as above + `choice` |

**The payment after a pass.** In the search the tax payment and a copy-back are FLATTENED into the pass that leads to
them (the W3-R3 rule, which keeps the one-level window's tie order). A human sees the rules' order instead: the
`duel_priority` prompt lists only Pass and the acts; after Pass, the payment (`duel_tax_pay`) or the follow-up
(`duel_follow_up`) is its own prompt. The answer is mapped back to the search's numbering, so the engine applies the
same line either way.

**The frame's state.** A human RESPONDER's prompt carries the active side's live state (the frame shows the window's
board, the human's own permanents relabelled), as `duel_window` did. A human ACTIVE side's prompt carries none, so it
crosses the two-process split as an Ask without `active` (`RemoteHuman`), as `duel_answer` did.

**Auto-pass and stops (viewer).** The engine never asks a node whose only legal action is Pass. On top of that the
viewer passes a `duel_priority` frame for the human at a point whose STOP is off (Options menu, "Duel priority stops";
localStorage `mdt_duel_stops`). The defaults are `duel-stack-priority.md` Q2's recommendation, its default while the
USER has not answered: stop when the opponent's spell or ability is on top of the stack, at the opponent's declare
attackers / declare blockers / end step; pass at its beginning of combat and draw step; and after the human's OWN act,
pass rather than hold priority (the "hold priority" stop stacks a second act; it applies only to a frame with
`held` true). The step stops name the opponent's steps, so they apply only to a frame with `as_responder` true; a human
active side, and the human's own object on top after a resolution (`held` false), always stop. An auto-pass is option 0 on the
`--choices` stream and is logged ("pass · auto (stop off)"), so a recorded game replays the same whichever way the stops
were set.

**Still a cap-2 shape (named deferrals):** the Force of Vigor counter step (`FovCounterStep`, R5-FOV) keeps asking the
human active side `duel_answer` (one answer; its real application plays one); the active side's after-blockers put
(`ActiveAfterBlockersPut`) is not offered to a human active side (a stated gap: no prompt, the engine does not take it
for the human either).

**Named gaps of the human's exchange menus (W3-R9 review, 2026-12-25):**
* A human ACTIVE side is not offered a TAX counter (Miscalculation, Hexcatcher, Wanderer) against a responder's object
  the responder could pay: the U2 prune (`AnswerOptions` / `opresp::ExchangeMenu` `other_can_pay`) applies to the human's
  menu too, because the exchange does not model the RESPONDER's payment (`Exchange::ChoicesOf` returns no choice when the
  payer is Y), so offering it would counter unconditionally. Closing it needs Y's tax choice node (decider Y) first.
* A human RESPONDER's NON-counter instants (a flash creature, a draw) are offered at the window's root only, not at a
  deeper exchange node (the R5 stated gap in `opresp::ExchangeMenu`).

## Surfacing options (viewer "⚙ Options" menu)

The engine **always emits** every decision it can (the chooser is installed unconditionally in
`RunClaudePlay`); whether a modal is *shown* is a **viewer** concern. The play viewer's persistent
options menu (localStorage `mdt_surface`, `AUTO_RESOLVABLE` in `index.html`) lets the user set any
listed decision to **"let AI decide"**, in which case `advanceTo` auto-replies the decision's single
`heuristic_default` int without surfacing the modal (it behaves exactly like instantly clicking the
AI default, so undo/checkpoints stay 1:1). Only single-int decisions whose answer *is*
`heuristic_default` are auto-resolvable this way. **Default is surface-on for everything except
`land_entry`** (shock lands / Frostboil Snarl), which ships default-**off** because the choice is
repetitive and its heuristic (pay life / reveal only when it benefits you) is usually right. For a
shock land that default is **untapped unless nothing this turn could use the mana** (USER
2026-11-19: *"If there is nothing to play with it, tapped is fine. Otherwise it should be untapped in
goldfish."*): `TurnSolver::HumanLandManaMayBeUsed` plays the drop on a copy and asks the shared payer
whether any nonland hand card, hand activation, graveyard cast or mana-costed permanent ability --
including one legal only later this turn, such as a boast -- is payable; restricted mana is honoured
(Unclaimed Territory's colours never pay an ability). Never when the life does not cover it. This is
a convenience toggle, never an engine-level skip — the audit gate still requires the decision be
fully wired (all four sites) regardless of the menu default.

## Known gaps (not yet a type — see analyze-deck Stage 6a)

- **W3-TRIG: ward payment (E28) is not asked of a human** (named deferral to R9, `duel_priority` /
  `duel_tax_pay`, 2026-12-25). When a human's spell or ability targets an opposing ward permanent
  (Kitesail Larcenist, Neverwinter Hydra, Koma, Summon: Leviathan, Moonrage Brute, Raubahn; Archmage of
  Echoes once its card lands), `core/Ward.h` settles the ward trigger at the effect's resolution:
  pay whenever able (and, for a life ward, while it leaves the payer above 0), else the effect is
  countered. For the autonomous search that is a sound fold for activations and face-targetable burn,
  a searched branch for Oblivion Ring's enters trigger (the `OR<n>D` decline variant), and a stated
  approximation for Force of Vigor / Searing Blaze (W3-TRIG review). A human who would rather decline
  is not offered that. The prompt is R9's `duel_tax_pay` shape ("Don't pay" / "Pay {N}" /
  "Pay N life"); until then the human's ward is the engine's pay-whenever-able, stated here.
- **W3-TRIG: which umbra armor is destroyed is not asked** (named deferral, 2026-12-25). When a
  destroy hits a creature wearing two different umbra-armor Auras (Auras: Spider / Hyena / Lion
  Umbra), the creature's controller chooses which Aura is destroyed instead (CR 616.1). The engine
  takes the first in battlefield order (`DestroyRemoveTogether`, as `ai/Blocking.cpp UmbraArmorOn`
  and `ControlInject DoDestroy` already did). Neither the search nor a human is asked; the prompt
  would be a board-click over the creature's umbras.
- **W3-TRIG: trigger response windows are not asked of a human** (named deferral to R9's
  `duel_priority`, 2026-12-25). The S1 trigger points (`PrioritySite::Kind::CastTrigger` /
  `InlineTrigger`) open a window only when `opresp::TriggerWindowKinds` names them, which no card does
  on the base. When a light-up lands (Sublime Epiphany's counter-ability mode, Tormod's Crypt), a HUMAN
  responder at such a point must be asked through `duel_priority` (stack shown, `Pass` first) -- the
  light-up commit must route it there or name its own deferral; it may not auto-pass a human with a
  non-empty menu.
- **Active side's own combat priority (W3-OFF, 2026-12-25)** — in a duel, the ACTIVE side's own after-blockers
  priority (`ActiveAfterBlockersPut`, DuelRunner.cpp) is searched for an engine side only: the Q9 lord Vial put and the
  W3-OFF options (`opresp::OffTurnActiveOptions`: Maze of Ith on our own attacker, instant removal / a tap pinger at
  the opponent's blockers). A HUMAN active side is not offered them (it is never auto-picked either: the route
  returns before building the menu). Owed: a `duel_priority` ask at that site (architecture doc section 10, R9).
  The responder-side W3-OFF options (Maze, instant removal, pingers, artifact hate, Jaya, Karakas, Puppetry on the
  opponent's turn) are ordinary `duel_window` options and need no new type.
- **Spellskite redirect in a recorded LINE** (Morph INT-1, 2026-11-11) — the plan picker offers the
  redirect variant (`verb: redirect`), but the human-sequence / `--choices` LineSpec has no `redirect`
  key yet, so `CheckLine` cannot match a hand-built line that uses it (it would read as an ENUM-GAP).
  Owed before the Morph deck's Stage 5h viewer surface check.
- **Modal "choose one/two" (non-damage)** — e.g. Reality Spasm tap-vs-untap. Needs an
  engine-model change (de-abstract the untap float into literal targets), not viewer wiring.
  <!-- NARROWED 2026-09-22 (Giants): a modal TRIGGER is no longer a blanket gap. Tectonic Giant's
       "choose one" attack trigger is wired as the `attack_mode` type (see Registry) AND is a
       searched plan axis (Plan::tectonic_mode_choice), so the search branches on the mode rather
       than inheriting a heuristic. Reality Spasm stays a gap for a DIFFERENT reason: its untap is
       modelled as an abstract mana float, so there are no literal permanents to choose among --
       that is the engine-model change above, not a missing chooser. -->
- **Which of several exiled impulse cards to keep** (Tectonic Giant mode B) is surfaced to the
  HUMAN (reuses `dig`) but is not yet a searched axis for the autonomous engine — it takes a
  ranked default (highest mana value). Disclosed in the Giants Stage 6a; a second axis is the
  follow-up.
- **Cascade / Retrace SEARCH target** — which card the flip casts. Heuristic-picked today;
  build a type only when a deck needs it.
- ~~**Duel exchange nodes past today's two levels**~~ (W3-R3 named deferral to R9) -- **RESOLVED by W3-R9
  (2026-12-25):** every exchange node a human decides is a prompt (`duel_priority` and the choice-node types; see
  "Duel: the response exchange" in the Registry), and the human cap is lifted. Remaining cap-2 shapes for a human:
  the Force of Vigor counter step (`duel_answer`, R5-FOV) and the active side's after-blockers put (not offered to a
  human active side).
  <!-- Light-Paws fetch target is now the wired `lightpaws` type (see Registry), no longer a gap. -->

**A hand card's PLAYABLE FACES are a wiring site too** (added 2026-08-24 after a user report). An MDFC
whose front is a nonland and whose back is a land — Turntimber Symbiosis // Turntimber, Serpentine
Wood — reaches the palette with the FRONT's `kind` (`nonpermanent`), so double-click and drag both
cast the sorcery and the land drop the engine happily enumerates as `land=<FRONT name>` had no
affordance at all. The card was unplayable as a land by hand (rejection artifact:
`logs/play/rejections/StompySurprise_cod_s5_gi4_t2.json`, where `cast=Turntimber Symbiosis` was
rejected for `{4}{G}{G}{G}` while `land=Turntimber Symbiosis;cast=Priest of Titania` was accepted).
Fixed by emitting `mdfc_land_back` on the hand card and rendering a `▣ land` badge, gated on the
enumerated plans actually offering that land drop (`landPlayableNames`) so it is never a no-op. A
land//land MDFC (Branchloft Pathway) is unaffected — its front IS a land, so the ordinary land route
reaches it and the `face` sub picks the side. **The general rule: whenever a card can be played more
than one way, check that every way has a route in the palette — `kind` describes only one of them.**

**Reveillark `revive` LTB return:** whenever Reveillark leaves the battlefield (sacrificed to
Carrion Feeder / Birthing Pod, a Felidar flicker's exile half, or its own evoke self-sac), the
human picks WHICH qualifying graveyard creature cards (printed power ≤ 2, up to two — "up to"
is a real decline) return to the battlefield. Same reply shape as `sac_tutor`: one 0/1 flag per
candidate, graveyard order. Default = the provider's `ReviveCandidates` pick (missing combo
pieces first, then MV descending). The `ltb_return_creatures` param maps to `revive` in the
auditor manifest.

**Felidar Guardian `flicker` PUT-path target:** when Felidar ENTERS off a put (Birthing Pod /
Chord / a Reveillark return — a hand cast instead carries the searched target on its plan
variant), the human clicks WHICH own permanent is exiled and returned (it re-enters untapped and
fresh; ETB/LTB triggers fire), or declines outright ("you may" — reply −1). Default = the
provider's `FlickerTarget` pick (tapped Pod > spent persist body > Reveillark > tapped land >
Finks > tutors > decline). The `etb_blink_permanent` param maps to `flicker` in the auditor
manifest.

**Kitesail Larcenist `treasurify` ETB target:** "for each player, choose up to one other target
artifact or creature that player controls" -- the chosen permanents become Treasure artifacts and
lose every other type and ability. The OWN-side pick on a hand cast rides the searched chosen_x
plan variants (bucket A: one per non-equivalent own artifact/creature + "no Treasure"; the plan
label reads `Kitesail Larcenist -> Treasure: <name>`), and human play gets one extra variant,
`(Treasure: choose on resolution)`, which defers the own pick to this chooser over the LIVE board --
the only way to name a permanent an earlier cast of the same line put down. This `treasurify`
board prompt fires for the OWN side on that variant or an Aether Vial put, and for the OPPONENT side
on every resolution (autonomous play chooses none there -- the passive opponent's creatures never
attack, block or get read). Options are every legal target on that side, never narrowed; reply =
option index, or -1 for none ("up to one"). Default = the provider's `TreasurifyTarget` pick (none),
so the prompt seeds NO selection unless the engine actually picked one, and it is deliberately NOT
in `ONE_OPTION_AUTO` (a single option is still a real convert-or-not choice). The
`etb_treasurify_each_player` param maps to `treasurify` in the auditor manifest.

**Celes, Rune Knight `rummage` ETB discard:** when Celes enters (cast or put), the human picks
WHICH hand cards to discard — any number, zero included (the draw is discards + 1 either way).
Same reply shape as `sac_tutor` over the whole hand: one 0/1 flag per hand card, hand order.
Default = the excess-lands heuristic (lands beyond two). The `etb_discard_any_number` param maps
to `rummage` in the auditor manifest.
## Commit Line stops at the LINE, never at the phase (2026-09-04)

**User:** *"I would like commit line to actually stop skipping to the next turn in all situations."*
*"If I click Commit Line, I mean it literally."* *"I don't ever want to continue to the next turn or
phase."* *"I can always commit turn if I want to skip the whole turn. Commit Line literally means let
me play more things."*

A main phase now ends on exactly two things: **the human passing** (committing the empty line) and
**a dead opponent**. Nothing else — and in particular the engine's own opinion that there is nothing
left to do no longer ends it. **Commit turn** is the button for skipping the rest of a turn.

**What was actually broken.** Two separate stops, and only fixing both is enough:

1. The re-prompt rule required `drew_last || any_play` — the enumerator still offering a real play.
2. `EnumerateMainPlans` returns an **empty vector** when it believes there is nothing to do, and the
   loop broke on that *before* the rule above was even consulted. This was the one that mattered:
   "cast nothing is always enumerated" was simply not true. It is what ended the turn the instant a
   Living Wish resolved, and what silently swallowed **every** post-combat main. An empty menu now
   synthesizes the pass-only frame instead.

**Why an empty frame is worth a click.** The old rule takes the engine's enumeration as ground truth
for whether the human has anything to do — exactly the assumption a bug breaks. A card the enumerator
wrongly thinks is uncastable produces an empty menu, the phase ends, and the human never sees the
board that would have shown them why. *"I want to instead see what the state is and if I can't cast
what I want to there, then I can report exactly what happened."* On this viewer, a frame with no
plays in it is not noise — it is the bug report.

**The trap, which cost a reference before it was caught.** Added frames RENUMBER `main_ordinal`, and
that ordinal is the key a human's cast-order pin is recorded under (`--cast-order "<ord>:A|B"`). A
saved reference then replays its pin against whatever decision is 4th *now*:
`StompySurprise/claude_s1_gi0`'s recorded turn-4 win came back as turn 5, with nothing else changed
and the baseline binary reproducing it at turn 4. So an added frame consumes **no ordinal**
(`g_play_frame_no_ordinal`) — sound because such a frame is pass-only by construction and can never
be the one a cast order was pinned to. With that, play-drift is back to 0/266.

`FiveColour/claude_s1_gi0` reclassifies `repaired -> shuffle-dead`, and it is worth knowing why: its
decision #9 is a **turn-4 post-combat main in which the human cast Progenitus** — a frame the engine
had stopped offering at all, so the replay used to terminate early and never check it. That reference
is evidence FOR this change. Only re-playing by hand can restore it; references are the user's.

`MTG_PLAY_SEGMENT_ALWAYS=0` still restores the old draw/sac-source rule.

## An Aura can be dropped on the land you are PLAYING (2026-09-04)

**User:** *"Can you add a way to put auras on a newly played land? Technically I can commit line and
then add it, but it would be easier if I could do it in one step."*

The engine always offered the line: `land=Aether Hub;cast=Wild Growth` enumerates with
`enchant_target` = the land's own m_number, and a hand card and the permanent it becomes share that
number. This was purely a missing GUI affordance — `queueCard` stamped `entry.num` on every queued
card **except a land**, and `data-num` is the drop-target key, so a queued land was the one thing on
the field you could not drop an Aura onto.

`LineBuild.stampPlanNums(decision, plan)` now numbers every queued entry, lands included, and runs
over the whole plan rather than only the entry just appended — queueing a land can REPLACE a
previously queued one, which leaves the plan the same LENGTH, so the old "only if the plan grew"
guard never stamped that land either. A queued land carrying queued Auras renders as a planned
enchant group, exactly as a queued creature does. Pinned by `checkQueuedLandIsAuraHost` in
`test/viewer_linebuild_check.js` (which CI runs).

## The float display tells you what the mana can PAY, not just how much (2026-09-04)

**User:** *"the mana mentioned as floating in the viewer seemed a bit off"*, and, sharper: *"it
should not be wild as it needs to be stuff we can produce."*

Both halves were real, and the second one is an engine defect the display was faithfully reporting.

**The display half.** `ManaPool::wild_c` is a SUBSET COUNT of `wild` — how many of those any-colour
units came from a source that can also make `{C}` — and the decision payload simply did not emit it.
A `{C}` pip is not a colour and no amount of coloured mana pays one (CR 107.4c), so `◇×6` with no
`{C}`-capable units and `◇×6` with six of them rendered identically while being the difference
between zero Essence Depleter drains and six. The float now renders as two pip kinds, `◇` and `◇C`,
never summed. Energy is shown beside it for the same reason: Aether Hub's coloured modes cost `{E}`
while its `{T}: Add {C}` is free, so at zero energy a Hub is a colourless source and nothing else,
and nothing on screen said so.

**The engine half, which is why the float looked wrong in the first place.** The tap-ahead's
colour-commit scored each candidate colour by the coloured pips in HAND and took the argmax. Measured
over 8 games at ship settings, that produced **767,460 commits, every single one of them green** —
`W=0 U=0 B=0 R=0 G=767460 C=0`. Three defects compounded: the scoring switch had `default: break`, so
`Color::Colorless` scored 0 unconditionally and no source was EVER committed to `{C}`; only the hand
counted, so Essence Depleter's `{1}{C}` drain and Eldrazi Displacer's `{2}{C}` blink — mid-combo the
only things the float will be spent on — were not demand at all; and demand never decremented, so
every tap piled into the same argmax. `MTG_REFLOAT_NEED` counts `{C}`, counts battlefield ability
costs, decrements as it commits, and stops excluding rainbow sources; `MTG_REFLOAT_WILD_C` credits a
rainbow source's float as `{C}`-capable when its produces include `{C}`.

That second lever is also why the Depleter could not be activated by hand: an unpayable cost is an
**unenumerated action**, so float booked as bare `wild` made `{1}{C}` unpayable and TurnSolver never
put the drain on the menu at all.

## Nothing spends your mana for you — and "Finish" is how you ask it to (2026-09-04)

**User, mid-combo:** *"I was losing mana every time Peregrine Drake was untapped because it was also
activating Essence Depleter. It seems you cannot activate Essence Depleter yourself. As a side note,
once we get the combo activated it would actually be helpful to have a shortcut to win the game."*

Both halves of the first complaint were the bug: the engine took the decision AND the human could not
take it back. `ApplyBlinkLoop`'s three sink spends (damage / drain / library-exile) are right for the
search — they are worth −0.0812 turns and are monotone against a passive opponent — and wrong for a
human. They are now gated, Shivan Gorge's included: that its spend points at the opponent's face does
not make it the human's decision.

But "never automatic" is not "unreachable", and thirty hand-driven blink segments is a terrible
interface — the user's turn-3 win took **47 committed segments in one main phase**. So the gate is
the ITERATION COUNT, which makes one predicate serve both complaints. Human play folds a blink to one
activation and re-prompts, plus exactly ONE extra plan carrying the provider's go-off count, rendered
as **★ FINISH**. Blink once: your float is yours and nothing fires. Choose Finish: the whole package
runs. `iterations > 1` cannot arise by accident, because the fold means the only way to reach it is
to pick Finish.

The count joins the blink line token (`blink=<outlet>@<target>*<count>`) and the viewer's dedup key,
because without it the two plans are the same verb on the same target: they would collapse to one
entry, and CheckLine would hand back the wrong index — the exact bug class `d1698c5d` fixed. A missing
count reads as the wildcard, so every saved reference keeps matching.

## Four viewer-mechanics repairs on EldraziDisplacerFlicker (2026-09-09)

Four user reports from one session. They look unrelated and are not: three of them are the same
mistake in different clothes — **a decision was collapsed away, or taken on the user's behalf,
because some identifier was not specific enough.**

**1. An Aura landed on the wrong land (seed 10 T2).** The user played a second Brushland and dragged
Fertile Ground onto it; the Aura attached to the *first* Brushland. The engine had enumerated both
hosts correctly (plans 2 and 3, `enchant_target` 6 vs 7) — but both rendered as
`Fertile Ground → Brushland`, and the `enchant` sub's CHOICE STRING is what CheckLine's variant dedup
keys on. Identical strings, shared signature, second variant deleted: `--validate-line` returned
**one** variant, so no viewer-side fix could have recovered the user's pick.

`SubChoiceHostLabel` was supposed to prevent exactly this (it appends ` #k` to same-named hosts —
the Kor Duelist equipment fix) but it counts **battlefield** permanents only. A land Aura's legal
hosts include *the land being played this turn*, which is still in HAND at enumeration, so it saw one
Brushland, added no suffix, and returned `""` for the in-hand host. New `SubChoiceAuraHostLabel`
counts battlefield + hand; `main.cpp`'s `AuraHostLabel` does the same for the plan summary, and the
decision JSON now carries `enchant_target_label` (disambiguated) *beside* `enchant_target_name`
(clean, because the viewer feeds that one to the art lookup). Guarded by
`test/scenarios/edf_aura_two_same_named_land_hosts.json` — verdict `choose` **and** exactly 2
variants, the same two-part assertion the equipment fixture makes.

**2. COMBO OFF announced a win it did not deliver (seed 10 T4).** `EnumerateMainPlans` verifies a
go-off by trial-applying it and checking `OpponentHasLost` — but `verified` was a **local that never
left the function**, so both label sites keyed on the action alone (`chosen_x > 3`). That is not a
corner case: the expensive verify is skipped whenever the provider's cheap projection says a kill is
out of reach, and on a sink-less board it always does, because `ScanHandSinks` is human-play-gated
and cannot see the in-hand Living Wish → Essence Depleter route **that the blink count was sized
on**. So the plan that reached the menu was the deliberately-retained *bank*, wearing a winner's
label. Nine blinks, opponent still on 20.

`Plan::combo_off_verified` now carries the verify to both label sites, so a bank reads `(bank)` and
only a proved kill says "wins this turn". And `ComboOffFinishScope` (human-play only, entered from
the gate itself) opens the two finish gates **symmetrically** — around the projection, the trial
apply, and the real apply. Symmetry is the whole point: a verify that simulates something the apply
will not do is how the false promise happened. Pressing the button now runs 9 blinks → combo finish
deploys Essence Depleter → 20 drains → attack → opponent −3, `won: true`, in one click.

**3. Every Emiel activation asked "X?" (seed 11 T6).** Emiel has no `{X}` (`blink_cost: "{3}"`); the
X was an internal batching artifact. Under human play the enumerator deliberately offers *two* blink
actions — the single activation and one sized FINISH count — while `BlinkAssign` treats a **missing
count as a wildcard**. The section above already specifies `blink=<outlet>@<target>*<count>`, but
`linebuild.js` emitted the tail only for `count > 1`, so an ordinary click sent the countless form,
matched BOTH plans, and got `choose`. Now it always writes the count (`*1` included) and an ordinary
click accepts straight through. The engine's wildcard is untouched, so saved references still match.
`ActivateBlink` also joins the `activations` sub branch, so a genuinely ambiguous blink reads `×6`
rather than `X=6`.

**4. Essence Depleter fired 16 times unasked (seed 11).** The section above promises "blink once and
nothing fires". It was not true: `cash_sinks` had grown a `combo_live` disjunct
(`payload_untaps && have_sink`) that is true on **every** ordinary single blink once a sink is on the
board — it says nothing about the human having asked. Measured on the user's own `claude_s1_gi0`:
one bare blink, `blink_count: 1`, no drain action in the plan, **two** drains executed and both `{C}`
sources tapped. Worse, it then *removed the human's own drain from the next menu* (20 plans → 16),
because an unpayable cost is an unenumerated action — which is the "you cannot activate it yourself"
half of the same report. The disjunct is gone; `iterations > 1` stays, so ★ FINISH / COMBO OFF still
runs the whole package.

**The one cost, and it is the user's call.** `claude_s1_gi0`'s recorded turn-3 line *depended* on
those uninvited drains (six bare blinks took the opponent 20 → 8). With them gone the same clicks no
longer reproduce that win, and from 20 life the x8 finish is correctly a `(bank)`, not a kill. The
deck's shipped strength is untouched — that hand's autonomous digest is byte-identical — so this is a
recorded human line that needs re-playing, not a regression. References are commit-only: it was not
touched. Re-play and re-save it in the viewer, or set `MTG_HUMAN_AUTOCASH=1` to restore the old
behaviour without a rebuild.

## A host-tapping Aura swap committed in main 1 is applied IN COMBAT (2026-10-06)

**User:** *"My recommendation for the viewer is that it should be automatically applied in the attack
phase rather than the 1st main"* -- Arcanum Wings' swap into Colossification. Colossification's ETB
taps its host, so a main-phase swap onto a creature that could attack costs that creature its whole
attack; the same swap after attackers are declared taps an ATTACKING creature, which stays in combat
(CR 506.4), and the +20 swings this turn. On a non-sick host it is usually the kill.

**What happens.** When the human commits a pre-combat line containing `auraswap=<Aura>` and that Aura
carries `aura_etb_tap_host`, the host is untapped / not ETB-tap-pending / `CanAttackFull`, and the
{2}{U} stays payable in combat without any ATTACKER's mana (the real payer, the line's other costs
first -- the affordability rule of the greedy's `MTG_SOLVE_COMBAT_SWAP`,
`TurnSolver::HumanSwapDefersToCombat`), the swap leaves the committed line and the combat window is
pinned to bring in exactly that Aura (`scripted_combat_aura_swap` + `scripted_combat_aura_swap_in`).
`ApplyCombatAuraSwap` applies it without opening the `dig` prompt for that Wings (another attached
Wings is still asked). Otherwise the swap stays in main 1 exactly as before.

* **The menu says so before the click:** the plan summary reads `aura swap: Arcanum Wings ⇄
  Colossification (in combat, after attacks)`, the plan JSON carries `"swap_in_combat": true` and the
  swap action `"in_combat": true`; the board-activation flash and picker row say it too, and CheckLine's
  `matched_summary` / variant labels carry the same suffix.
* **The history says so twice:** a `aura_swap` event at commit ("deferred to COMBAT ...") and one in
  combat ("your main-phase aura swap, applied in combat after attackers were declared"), beside the
  ordinary swap event.
* **Re-checked when main 1 ends** (`TurnSolver::SettleHumanDeferredSwap`): a later line may have spent
  the mana. Still payable in combat -> kept; payable only now -> swapped in the MAIN phase after all
  (history says why); not payable at all -> dropped with a warning (never left to fail silently in
  combat). The swap is not re-offered in main 1 once deferred (it is committed).
* **A swap-then-recast line** (the plan also casts a card of the Wings' name) keeps its main-phase swap.
* **Bruna's gather** resolves before the swap window; if the human puts the named Aura onto Bruna from
  hand there, the deferred swap finds it gone and the ordinary `dig` prompt opens instead.

**"An attacker" is the set the engine will really declare** (the one refinement over the greedy's
rule, which taps every creature that COULD attack): `DeclareAttackerIndices` on the board, evaluated
with the combat pin set -- because with a swap pinned for combat the attack heuristic now HOLDS the
mana creatures the {2}{U} needs (`HoldForCombatAuraSwap` in `DecisionProvider::AttackWith`,
`MTG_COMBAT_SWAP_ATTACK_HOLD`, shared by both combat worlds): a 0-power Birds of Paradise whose {U} is
the only blue stays home instead of swinging for nothing. The host must be in the set.

**Two rules defects this found (fixed 2026-10-07, USER-approved: *"We should allocate the creatures
beforehand to be the sources of mana for the swap and not attack with them."*):**
* **CR 508.1f -- attackers are tapped when declared.** The engine tapped them only at combat damage,
  so in the swap window an attacking Birds / Pilgrim still paid the {2}{U}: the `dig` prompt's
  affordability probe offered ILLEGAL swaps and the search's combat pin scored them.
  `ApplyCombatAuraSwap` now taps the non-vigilant attackers before probing or paying
  (`MTG_COMBAT_SWAP_TAPPED_ATTACKERS`, only when an attached Wings opens the window). The same class
  remains open for firebreathing: `docs/design/attackers-tapped-at-declaration.md`.
* **The attack default threw that mana away** -- the hold above is the legal way to keep it.

**Replay of OLD recordings (an old recording must never be invalidated by a new behaviour).** The
reference writer stamps `"combat_swap_timing": 1` on every game recorded under the rule.
`test/viewer_protocol_check.py`'s `recording_rule_args` passes `--legacy-main-swap` for a reference
WITHOUT the stamp, which restores the old main-phase timing (and the old summaries) for that replay.
`MTG_HUMAN_COMBAT_SWAP=0` is the env twin. At adoption the only reference holding a main-phase
Colossification swap was `references/suboptimal/Bruna/claude_s3_gi2` (T4, Wings on Avacyn's Pilgrim,
opponent at 18, Birds the only blue). The gate is load-bearing there: with `--legacy-main-swap` it
replays exactly as played (main-phase swap, T5 win); WITHOUT it the same recorded picks defer the swap
to combat, the Birds stays home to pay, Pilgrim swings for 21 and the game is won on **T4** -- the
line the user describes. The recording stays exactly as played and replays under the legacy gate.

**SUPERSEDED 2026-10-22 (USER: "Essentially, it shouldn't lose any options for the user").** The
automatic deferral took away the main-phase swap onto a would-be attacker. Live play now applies a
main-phase swap at its queued position, and the combat swap is the human's own answer to the combat
window's prompt (both reachable from the same position). The deferral survives only to replay the
references stamped `"combat_swap_timing": 1` (four Bruna games depend on it): `recording_rule_args` now
passes `--legacy-combat-swap-defer` for a STAMPED reference and nothing otherwise; `MTG_HUMAN_COMBAT_SWAP`
and `--legacy-main-swap` are gone. Details: `docs/design/human-line-order-as-is.md`, "The two
exceptions, ruled".

**Parity with the search.** The search keeps both windows in-tree: the main-phase `AuraSwap` action
(its damage-max pick) and the in-combat pin variants (`Plan::combat_aura_swap_choice`, damage-max at
the window). Human play offers every legal Aura in both windows; the combat prompt's default is the
same damage-max pick (Bruna sweep fix H). The one deliberate asymmetry: a human can no longer make the
(dominated) main-phase Colossification swap onto a would-be attacker when the combat swap is payable.

Pinned by `test/unit/test_bruna_sweep.cpp` ("Human swap timing: ...") and the human-path scenarios
`test/scenarios/bruna_human_wings_swap_{deferred_to_combat,legacy_main,unpayable_in_combat}.json`
(the scenario harness's new `human_lines` option drives AIEngine's external-chooser path).

## A land a Karoo returns is tapped for mana in response (2026-10-08)

USER, Bruna seed 18 T3: *"The engine is rejecting this even though this is a perfectly valid way to
play the line. You just need to float the Green."* The line: Azorius Chancery, then Wild Growth onto
the Chancery, returning the Forest -- the only {G} source. The Chancery's "return a land you control to
its owner's hand" is a TRIGGERED ability, so before it resolves the player taps the Forest for {G}
(CR 605.3a); the {G} floats until the phase ends (CR 106.4) and pays Wild Growth.

In human play this float is now always modelled (`HumanKarooFloatOn`, `src/core/GameLogger.h`), on the
same apply the autonomous lever `MTG_BOUNCE_UNTAPPED_FIRST` uses (`FloatKarooBouncedLand`): an UNTAPPED
returned land whose tap is free and unrestricted is tapped as it leaves, and the history says
`Forest -- tapped for {G} in response to the bounce`. The bounce prompt's note says so. Not floated:
pain / energy / life taps, depletion lands, filters and other conversion sources, spend-restricted
mana. The bounce prompt's DEFAULT is the provider's top pick -- since 2026-10-08 (the lever went DEFAULT
ON with the searched bounce) the USER's order: a land that re-enters untapped before one that re-enters
tapped. The human picks the land; human play never fans the bounce as a plan dimension.

The bounce is answered AFTER the line is committed, so `--validate-line` never sees it: the menu match
is bounce-agnostic, and CheckLine's advisory trial-apply takes the default pick. The pick is applied for
real by the executor, and with the float modelled, returning any tapped or floatable land costs no mana
this phase -- so the pick only matters for a land the model does not float, where a shortfall comes
back as a dropped cast.

**Replay of OLD recordings.** The reference writer stamps `"karoo_float": 1`;
`test/viewer_protocol_check.py`'s `recording_rule_args` passes `--legacy-karoo-float` for a reference
without it, so a game recorded before the rule replays exactly as played: no float, and the OLD bounce
order as the default for any bounce prompt the recording predates. `MTG_HUMAN_KAROO_FLOAT=0` is the env
twin. Pinned by `test/scenarios/bruna_human_karoo_float_{wild_growth,legacy}.json` and
`test/viewer_client_check.js` (`testKarooFloatWildGrowth`, the user's game through the real client).

## Combat damage is dealt in two steps when a first striker attacks (2026-10-18)

CR 510.4: with a first or double striker attacking, combat damage is a first-strike step and then a regular
step, and whatever happens in between is real -- first-step lifelink feeds Archangel of Thune, Ajani's
Pridemate and Serra Ascendant's 30-life threshold before the regular step. The viewer has no decision here;
the engine applies it in human play, search and rollouts alike (`src/ai/Combat.cpp`).

**Replay of OLD recordings.** The reference writer stamps `"combat_damage_steps": 1`;
`test/viewer_protocol_check.py`'s `recording_rule_args` passes `--legacy-single-damage-step` for a
reference without it, so a game recorded under the one summed step replays exactly as played. The gate is
load-bearing on `references/Critter_Lifegain/claude_s6_gi5` (recorded T5): two Ocelot Prides' first-step
lifelink take life past 30, Serra Ascendant connects as a 6/6, and the same picks win T4 under the rule.

### Grim Lavamancer (Midrange Burn)

`gyexile=3` is the main-phase activation. Its any-target chooser uses `g_play_target_chooser`; two mandatory `gy_return_one` frames select the non-targeting graveyard exile costs (`exile_cost`, `cost_number` 1 and 2). The viewer shows them as ONE pick-2 multi-select on the first frame and replays the second pick onto the second frame (`gyExileBurstAuto`, the sacrifice burst's shape; USER 2026-11-19); a second frame whose graveyard is not the first menu minus the first pick is asked normally. The frame count is unchanged, so saved references keep their alignment. Shared `ApplyGraveyardDamageAbility` validates the complete cost, pays red mana, taps, exiles both cards and resolves damage. Search variants pin both fuel names and the damage target.

### Midrange Burn spell decisions

Fireblast's alternative cost reuses `sacrifice` twice, with only controlled Mountain lands legal (tapped is legal). Both selections precede atomic payment. The two frames ("Fireblast (first Mountain)" / "(second Mountain)") carry the burst disclosure (`pick_index`/`pick_total` = 2, `burst_default`), so the viewer shows a single pick-2 dialog and replays the second pick onto the second frame (USER 2026-11-19); Walk the Aeons' buyback does the same with three Islands ("Walk the Aeons (Island k of 3)"). The viewer links a burst's frames by the source minus its trailing "(...)" (`sacBurstSource`); the engine keeps the per-frame labels because the reference tools key a decision on (type, turn, phase, source). The frame count is unchanged, so saved references keep their alignment. Main-phase cost variants retain a normal mana-paid cast and a separate sacrifice-two-Mountains cast; their search pins carry stable victim card numbers. Chain Lightning reuses `free_cast` with operation `pay_rr` then `copy`; the GUI labels these as payment and copying, never casting. Its copied spell reuses `target`, and copies do not trigger on-cast effects. Rift Bolt reuses `suspend=` for its from-hand action and `free_cast` (operation `suspend_cast`) at upkeep to cast or leave it exiled without counters, then `target`. Magma Jet reuses `target` then `scry`. Price of Progress has no targets or choices.

Walk the Aeons buyback has a normal cast and a `main_phase` buyback cost option.
Its cast pays by sacrificing three Islands through `g_play_sacrifice_chooser`, one
board click per Island; the searched plan pins all three physical card numbers.
The paid buyback flag travels with the spell and returns it to hand only if it
resolves. The choice maps from `buyback_sacrifice_islands` to `sacrifice` in the
decision auditor.

Searing Blaze reuses `target` twice: a player/planeswalker first, then a creature controlled by that player or that planeswalker's controller. Both sets are rules-filtered; an invalid cross-controller pair cannot be cast. Ordinary fixed any-target burn exposes players, creatures and planeswalkers. Stable searched pins distinguish every legal target/pair, including a permanent cast earlier in the same plan; each surviving target resolves independently and damage removes planeswalker loyalty. Incinerator's trigger reuses `target` with only opponent-controlled creatures and planeswalkers, with no player-face option.

Chandra's Incinerator's damage trigger is mandatory and reuses `target` restricted to a creature or planeswalker controlled by the damaged opponent. `NoncombatTriggerScope` queues all triggers until the full source spell/ability has finished and state-based actions have removed dead targets. Each surviving watcher triggers separately for each noncombat damage event. Source departure does not remove an already-triggered ability. Autonomous target choices come from `DecisionProvider::IncineratorTargetCandidates`, with full replay-based target branching for all returned candidates (`Plan::incinerator_targets`, inherited by continuations). `MTG_UNPRUNED=1` or `MTG_ALLTARGET_SEARCH=1` opens every legal target in that provider; human play always shows all.

A damage-reflection trigger (Boros Reckoner "any target", Screaming Nemesis "any other target", Spiteful Sliver "target player"; `reflect_dealt_damage`, and Spiteful Sliver's GRANTED copy `grants_reflect_to_subtype`: every Sliver we control carries one instance per Spiteful Sliver, and EACH instance is its own prompt, shown under the damaged Sliver's name; main.cpp keys on `dmgrx::t_viewer_reflection`, since that Sliver's own def may carry no reflection) reuses `target` as it RESOLVES (`dmgrx::ResolveTrig`, the lazy-target equivalence of docs/design/damage-reflection-pipeline.md 4.1). The legal set is the engine's own: the opponent's face first, our face, and every creature the card may target (Nemesis excludes itself); human play lifts the engine's own-face fold (F1) and the provider prune. It is asked only when there is a choice: Mogg Maniac's "target opponent" and any singleton are not prompted. Autonomous play searches every admitted target (`Plan::reflect_targets`, one stable id per choice, inherited by continuations through `ContPins::reflect_targets`); `MTG_UNPRUNE=reflecttarget` lifts F1 there too. A choice raised INSIDE COMBAT (a Guilty Conscience trigger on an attacking reflector, `dmgrx::CombatDamageDealt`) is the same prompt at the same resolver; autonomously it is searched by the combat fan (the plan's combat suffix after `dmgrx::kCombatPinMark`, carried on `GameState::scripted_combat_reflect`; step 5b).

Stuffy Doll's "As this creature enters, choose a player" (`etb_choose_player`) reuses `target` with the two PLAYERS only, flagged `choose_player` (no `per_target_damage`; worded as a choice, not a target, in the GUI). It is an as-enters replacement asked in `dmgrx::EtbChoosePlayer` (FireOwnEtbTriggersBody), before any enter trigger. The engine's default -- preselected -- is the opponent: autonomous play takes it under the sound chosen-player fold of docs/design/damage-reflection-pipeline.md 4.6, and fans both players on the ETB CHOICE AXIS where the fold does not hold (a deck carrying Purity / Tamanoa). The Doll's reflection (`reflect_dealt_damage: chosen_player`) then deals its damage to that player with NO prompt: a fixed recipient, not a target.

Stuffy Doll's MAIN SPLIT (2026-11-18, damage-reflection step 11; USER 2026-11-17 ~21:48: *"...So in that case it would just be sweepers in main 2."*) adds NO new decision type. `MTG_STUFFY_MAIN_SPLIT` (default ON) gives the deck a post-combat main (`GoldFishRunner::DeckUsesSecondMain`), so the viewer now shows a second `main_phase` menu after combat, the existing type. Autonomous play refuses the creature sweepers (Blasphemous Act, Chain Reaction) in main 1 and keeps Mind Stone's sac-draw out of main 2 (`StuffyDollProvider::CollectedActionAllowed` / `HasAnyDigSource`); human play is never narrowed, exactly like the Martyr Lifegain split: both menus offer every legal cast and dig, and the USER's order (`--cast-order-report`) is the autonomous default.

Guilty Conscience (2026-11-17, damage-reflection step 5; `is_aura` + `aura_host_damage_back`) adds NO new decision type. Its host is the existing `is_aura` enchant-target choice -- one `main_phase` cast variant per legal creature we control (`LegalEnchantTargets`), the enchant sub of the plan line, asked as the queue-time enchant dialog (EVERY legal host: the step-9b host prune, `StuffyDollProvider::DamageBackAuraHostCandidates`, restricts only the autonomous search and is never consulted under human play). Its trigger ("deals that much damage to that creature") has no target and no choice; it resolves through the shared damage pipeline (`dmgrx::ResolveTrig`), and any reflection CHOICE the loop then reaches (a Boros Reckoner / Screaming Nemesis host) is the existing reflection `target` prompt. Step 9c (2026-11-17, USER ~20:45) made ATTACK vs HOLD of a GC-enchanted, non-indestructible creature of ours a SEARCHED choice for autonomous play (the hold codes leading the plan's combat suffix, `dmgrx::AttackHoldCode`, honoured by `DecisionProvider::AttackWith`). Step 9e (2026-11-18, USER ~00:37: *"I think we can make it an exception to the always attack-rule. Perhaps have a deck heuristic that can be consulted to reject attacking?"*) closed the human-play gap: WHO may stay home is the provider hook `DecisionProvider::MayDeclineAttack` (default: nobody; `StuffyDollProvider`: a creature of ours carrying a Guilty Conscience that is not indestructible, printed or Escaped), read by BOTH the searched hold fan and the human prompt, so the engine and the viewer offer one set. At the attack declaration (`AIEngine::DeclareAttackers` -> `AskHumanAttackHolds`, Combat.cpp) the human is asked "attack with X?" -- the `dig` yes/no row `(may attack)` above -- once per would-attack creature the hook names; every other attacker attacks as before and every other deck sees no prompt. A "keep it home" answer is written as the same hold code the search writes, so `AttackWith` and the `--force-attackers` pin both refuse it. Step 9f (2026-11-18, USER: *"The simultaneous triggers using one order is fine, except we need to make sure that it is the best order when the order matters."*) made the ORDER of one damage event's simultaneous triggers a SEARCHED choice wherever it can change the outcome (design 4.7: the folds O1 commuting face-only triggers, O2 choice-free chains, O3 a reachable proven loop, O4 identical triggers keep the canonical order); human play is asked the same points through the `dig` row "(reflection order)" above. Reference replay: on a pinned turn the prompt's default is the RECORDED declaration (a named creature absent from the recorded attacker set was held), and the replay's `--choices` answer, when present, decides.


Nomads en-Kor / Shaman en-Kor's `{0}` shields (2026-11-17, damage-reflection step 8; `redirect_shield_cost`) reuse `divide`. When a damage event is about to deal damage to an en-Kor of ours -- OUR creature sweeper (Blasphemous Act, Chain Reaction) resolving, and since step 9b (2026-11-17, USER) ANY other source too: a reflection trigger aimed at it, a Guilty Conscience trigger (main phase or combat), the Doll's ping -- `dmgrx::AddShieldRider` asks, once per en-Kor of ours in battlefield order, how the d damage about to be dealt to it is divided: the FIRST legal entry is the en-Kor itself ("keep: not redirected"), then every other creature we control; the reply is one integer per entry summing to d, each point moved = one `{0}` activation aimed at that creature (main.cpp keys on `dmgrx::t_viewer_shield` + `redirect_shield`; the JSON carries its own note, no `allow_none`). Default = the engine's allocation (the searched/front option: all d onto the Doll or another sink reflector under the F4 fold). Redirected damage joins the sweeper's own damage to the target as ONE event, so the target's reflection prompt (if any) then shows the total. Human play is asked at EVERY such event (the viewer offers every legal option); only the autonomous search is restricted to our own sweeper, by `StuffyDollProvider::RedirectWindowAdmitted` (the USER's heuristic prune, lifted by `MTG_UNPRUNE=redirectwindow`). Shaman en-Kor's `{1}{W}` source pull (2026-11-17, step 9; `redirect_pull_cost`) is asked FIRST, as a `target` prompt per Shaman of ours: choose any number of creatures (either side, not the Shaman) up to how many `{1}{W}` the untapped mana affords; each chosen creature's damage from the event's source (the sweeper, a trigger, Guilty Conscience, the Doll) is dealt to the Shaman instead, and the mana is tapped at the event. Asked at every damage event that would damage a creature while the mana affords a pull (step 9b) -- in a long Doll + Guilty Conscience loop with a Shaman and spare `{1}{W}` that WAS once per loop step. Since step 9f (2026-11-18, USER: *"I'm not sure what prompts for pull, but once per loop might make sense."*) it is asked once per damage CHAIN -- a top-level damage event plus every event its triggers cause (a whole GC loop; one combat damage step's GC triggers): declining (no creature) stands for the rest of the chain; the second button, "No pull now -- ask again next event" (option `pull_ask_again`), declines only at this event; a pull re-asks at the next event. The prompt panel now allows 0..max picks (it was the loyalty panel's pick-exactly-1). The Shaman's `divide` then shows its own damage PLUS what it pulled.
### Chandra, Torch of Defiance (Midrange Burn)

All four loyalty modes are main-phase actions. The first +1 reuses `free_cast` as an optional cast-now prompt, explicitly stating that mana must be paid; the ordinary cast path then surfaces its target/scry/other decisions. The card is permanently exiled on decline or failed payment; lands are never offered as casts. Autonomous actions branch over the normal spell action variants and decline. The -3 reuses `target` with the loyalty board shape, legal creatures on either side. Emblem triggers reuse the ordinary any-target chooser and are player resources that persist after the walker leaves. +RR creates floating red and a searched site9 continuation, rather than being treated as a mana ability during a payment.

### Gods looting and threshold

Magus of the Bazaar's tap ability is offered during upkeep, before the turn draw, as an activate-or-leave-untapped viewer choice when it can tap. Activation draws two (with a `dredge` choice for each), then asks for three `discard` choices from the resulting hand; the viewer groups those discards into one selection. If left untapped, Magus remains available as a `main_phase` action. Cephalid Coliseum's threshold ability is offered as two `main_phase` actions, one targeting its controller and one targeting the opponent; the action carries `draw_target`. The self-target branch asks for three `discard` choices. The opponent-target branch uses the passive opponent's deterministic discard policy. The land is tapped and sacrificed as a cost before the first draw, and its ordinary blue mana tap deals one damage only when used for mana.

Replenish's only conditional player choice is where an Aura attaches as it enters; the shared `g_play_loyalty_chooser` emits a `target` board-click frame with the legal hosts and an "enchanted by [Aura]" prompt. Purphoros, God of the Forge's `{2}{R}` team pump uses the existing `firebreathe` amount prompt at combat, with no target choice.

### Dredge draw replacement

`dredge` fires before each individual draw when the player's graveyard contains at least one card with dredge and enough library cards to pay its mill count. Option 0 draws normally; each positive option names a physical graveyard card to return to hand after milling. The choices are rebuilt after every draw attempt, so a dredger milled by the first replacement can be chosen for the second draw. The viewer shows the card images in a modal and sends the option index through the ordinary positional choice stream.
The draw option shows a Magic card back. `heuristic_default` identifies the provider's suggested option in this full human menu; for Gods it uses the ordinary dredge policy even though human play keeps every legal choice available. Validation and cast-order trial applies suppress the human dredge chooser so simulated draw attempts never appear as real decisions in the viewer history.

### Splice onto Arcane, Psychic Puppetry and Pyromancer Ascension (Arcane, P19)

No new decision type. All three are `main_phase` plan variants (Bucket A), so the human picks them in the choose-variant dialog, before any mana is committed. This is the replicate lesson above: a resolution dialog would be asked after payment.
* **Splice pack.** Each Arcane host cast is offered once per pack: which splice cards are revealed, a count per name, and a target for each spliced instance. Main.cpp emits it as `splices: [{name, target, mode}]`, and the CheckLine sub kind is `splicepack`. It is deliberately NOT the legacy `splice` kind, so #7's greedy max-splice default (Desperate Ritual) never chooses a pack for the human.
* **Psychic Puppetry.** The hard cast's target and tap/untap mode is a pinned variant (`@pup/<target>/<mode>` on `tutor_target`, CheckLine sub `puppet`). The unpinned cast declines the "may".
* **Pyromancer Ascension.** The accepted copy count is a variant (`asc_copies`, CheckLine sub `asccopy`). Its quest counter is folded take (no choice).
* **Expansion // Explosion (W1-6).** Expansion on our own instant / sorcery is a copy RIDER on that cast: how many copier cards are spent is a variant (`copy_rider_n`, CheckLine sub `copyrider`, 1..held beside the plain cast). Explosion's X and draw target are variants (`chosen_x`, `draw_target`).
* **Not offered to the human (disclosed).** The order of spliced effects is not offered: it is a sound fold, because the pool's splice texts commute. A copy's new targets are also not offered: a copy keeps the original's targets (`docs/design/splice-p19.md`).
