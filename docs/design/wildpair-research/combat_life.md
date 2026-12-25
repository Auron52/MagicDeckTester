# Wild Pair research -- combat & life cards (Rhonas, Gisela, Griselbrand, Arbiter, Elderscale Wurm, Ancient Tomb)

Read-only research against `.claude/worktrees/wildpair-20261225-claude` (HEAD 14d7dac3d). All file:line refs are in
that tree. Oracle text from `research/oracle.txt` only. Deck: 4 Rhonas, 2 Gisela, 1 Griselbrand, 1 Arbiter,
1 Elderscale, 2 Ancient Tomb (plus 4 Hunted Horror, 4 Dreadnought, 4 Iona, 4 Ashen Rider, 1 Serra's Emissary, ...).
Every creature in the list other than Rhonas has printed power >= 5 (Gisela/Ashen/Arbiter 5, Horror/Iona/Serra/Elderscale/
Griselbrand 7, Dreadnought 12).

## 0. Engine facts verified (apply to several cards)

* **The goldfish opponent never attacks or blocks.** Spawns are inert bodies (`src/core/GameEngine.cpp:640-660`,
  "irrelevant since they never attack"); the combat core has no blocker path ("nothing blocks, so nothing dies",
  `src/ai/Combat.cpp:288`). So trample, deathtouch, "can't block", indestructible-vs-combat, first-strike-vs-blockers,
  and Gisela's "assign then double" trample ruling are all structurally inert. Kessig Wolf Run's note already records
  the trample collapse (cards.json, Kessig Wolf Run bracket note; `SpellEffects.h:50164` "TRAMPLE is not applied").
* **ONE combat core for both worlds:** `DeclareAttackerIndices` and `ResolveCombatDamage` (`src/ai/Combat.h:1-30`,
  `Combat.cpp:79-165`). Combat damage to the opponent is applied at exactly two sites:
  two-step (first/double strike) loop `Combat.cpp:435` and single-step loop `Combat.cpp:705`, each
  `lifechange::ChangeNoEvents(state, opp_idx, -power, ...)`; lifelink gains `power` (the same variable) at
  `Combat.cpp:458/467` and `728/746`. The search's pre-combat projection is `PendingAttackDamageImpl`
  (`src/ai/TurnSolver.cpp:18115`, per-attacker `dmg += base_pw * (ds?2:1)` at ~18185).
* **Attack legality is ONE predicate: `CanAttackFull`** (`src/core/SpellEffects.h:11031` (with HasteSources) and
  `:11052` (3-arg)), read by the declaration (`Combat.cpp:54,124,158`), the projection (`TurnSolver.cpp:~18160`), the
  payer's attack-worth checks (`ManaPayment.cpp:189,3100,9149`), providers and the viewer (`main.cpp:293,5035`).
  It only sees `battlefield` + controller (no GameState). It is NOT re-checked during damage, so "once attacking stays
  attacking" holds by construction.
* **Our own death is NOT live in this deck today.** `own_death_live` = `dmg_events_armed || MTG_OWN_DEATH_ALL ||
  life_cost_live(...) || doll_live(...)` (`src/runner/GoldFishRunner.cpp:2572`); `life_cost_live`
  (`GoldFishRunner.cpp:2534-2556`) lists hellbent/upkeep loss, `tap_blood_cost`, `tap_is_life_payment`,
  `damage_per_nonbasic_land`, `controller_life_cant_change`, Worldfire, Fastbond, Grim Tutor -- NOT
  `tap_self_damage`. `dmg_events_armed` (`GoldFishRunner.cpp:2483-2498`) needs Tamanoa/Manabarbs/Purity/Faithmender/Bilbo.
  So with the current card pool our life can go to -40 with no consequence (DamageEvents.h header comment, lines 1-55).
  Own-death exits: executor `GameEngine.cpp:~330` and after main 2 (`SelfHasLostUnderModel` / `NoteOwnDeath`), rollout
  `TurnSolver.cpp:88681/88689/88842/88860`. **Griselbrand makes it load-bearing** (pay 7 at exactly 7 = 0 = loss,
  CR 119.4 lets you pay it), so his new param must join `life_cost_live` (the Stuffy Doll / Blood Sun "arm from the
  card's OWN param" precedent, `GoldFishRunner.cpp:2547-2566`).
* **Ancient Tomb pain, unarmed deck (this one):** raw `lifechange::ChangeNoEvents(state, active, -pain)` at
  `ManaPayment.cpp:773` (TapForCost per-source tap, shared by both worlds) and `SpellEffects.cpp:5860` (batch-timing
  prepay). Armed decks: `DamageEvents.h:214` (`ArmedManaTap`) and `DealDamageEvent` to_self (`DamageEvents.h:356-372`).
  Pain amount predicate `dmgev::PainForTap` (`DamageEvents.h:231/238`; `tap_self_damage_any_mode` = Tomb hurts in
  every mode). Planner estimates of pain (not applications): `PaymentDamage` (`DamageEvents.h:777`),
  `PaymentDamageLowerBound` (`SpellEffects.h:68949`), human pre-tap annotation (`ManaPayment.cpp:19687`),
  sweep/value helpers (`SpellEffects.h:69081,69236,71392`).
* **No damage doubler / prevention-of-half exists anywhere** (grep for Torbran, Fiery Emancipation, Furnace of Rath,
  Dictate, `damage_multiplier`, "double that damage", "prevent half" over src/ and cards.json: only Crackle's
  `x_damage_multiplier` (X scaling, `EffectHandler.cpp:1099`) and Surtland Flinger's fling double). Gisela is a new
  mechanism. There is **no single damage-to-player funnel**: `lifechange::ChangeNoEvents` is pure arithmetic and its
  header says replacements stay with callers (`src/core/LifeChanges.h:5-7`); `dmgev::DealDamageEvent` is the funnel
  only for armed decks (`DamageEvents.h:329`, returns 0 when unarmed).
* **Legend rule exists:** `EnforceLegendRule` (`SpellEffects.h:38316`), `LegendRuleSbaCheckpoint` (`:38509`),
  searched keep pin `LegendKeepPinScope` (`TurnSolver.cpp:63367`). Rhonas x4, Gisela x2, Griselbrand, Iona are all
  legendary; Wild Pair can fetch a second Rhonas/Gisela (P+T 10) and the legend rule resolves it. Nothing new needed.
* **Lifelink is modelled in the shared combat core** (`CreatureHasLifelink`, `SpellEffects.h:7911`; gains at
  `Combat.cpp:467,746`), one GainLife event per lifelinking attacker per step.
* **Life is in every state key** (`Dominance.h:1703-1704` life_self/life_opp; `BoardIdentity.h:56`). So life-gated
  activations are keyed correctly.
* **Second main:** `GoldFishRunner::DeckUsesSecondMain` (`GoldFishRunner.cpp`, param list: spectacle, ring tempts,
  Falkenrath, opp-lost-life counters, Arcanum Wings, champion...) opens a main 2 EVERY turn (1.6-4x cost,
  `DecisionProviders.h:850`). The narrow alternative is the provider hook `RestrictedSecondMainLive` /
  `RestrictedSecondMainAdmits` (`src/ai/DecisionProvider.h:3851-3866`), read at every post-combat site of both worlds
  (`Combat.cpp:1007` etc.). Closest precedent: **Speaker of the Heavens** -- a life-gated activation reached after
  combat lifegain -- `SpeakerSecondMainLive` / `SpeakerSecondMainAdmits` (`DecisionProviders.cpp:75653-75730`), shared by
  ColossusHammer / Clerics / MartyrLifegain providers.

---

## 1. Rhonas the Indomitable -- Tier 2

Oracle (oracle.txt:82-87): `{2}{G}` 5/5 Legendary Creature -- God; Deathtouch, indestructible; "Rhonas can't attack or
block unless you control another creature with power 4 or greater."; "{2}{G}: Another target creature gets +2/+0 and
gains trample until end of turn."

**Attack gate (new).** No "can't attack unless" precedent exists (only Ensnaring Bridge, unmodelled, and Linvala's
opponent lock). Implement inside `CanAttackFull` (both overloads, `SpellEffects.h:11031/11052`) beside the Defender
clause: `if (p has attack_requires_other_power N && !OtherOwnCreaturePowerAtLeast(battlefield, ctrl,
p.card.m_number, N)) return false;`. Because `CanAttackFull` has no GameState, the helper measures power from the
battlefield: `q.EffectivePower()` (printed + counters + temp pumps, `Permanent.h:1107`) + `animate_power` for an
animated permanent. It omits `CombatPowerOf`'s state-dependent addends (lords/anthems, Auras, Equipment,
DynamicBasePower -- `SpellEffects.h:36860`): **inert for Wild Pair** (no lord/aura/equipment/CDA in the list, and every
other creature's printed power is >= 5), state it in the code comment. Exact alternative (bigger): a GameState overload
for the 6 sites that matter (declaration x3, projection, payer x3) using `CombatPowerOf`. Recommend the battlefield
helper; it is lockstep by construction since every reader shares the predicate. Cost: `CanAttackFull` is hot (`Combat.cpp:145-152` note) and has no GameState for a deck constant, so do NOT add a `LookupCached` per call: either (a) test the param only behind a cheap Card-level marker (the Defender clause's shape: `DefenderMayAttack` is reached only for a creature with the keyword), e.g. a per-Permanent `uint8_t attack_needs_other_power` copied from the def wherever a permanent's cached def flags are set on entry, or (b) a process-wide deck flag set in StampDeckTraits. Measure either way.
"Another creature" = any own creature incl. tapped / summoning-sick / non-attacking (ruling 2); opponent spawns and
Hunted Horror's Centaurs are the opponent's and do not count. Power is read at declare-attackers, so a main-phase pump
counts (the pump is applied before combat). The "can't block" half is inert (opponent never attacks).

**Pump (reuse Nylea).** `PermAbilityMode::TargetPump` (`Permanent.h:351`, "Nylea: mana-only, repeatable target creature
+2/+2"): params `target_pump_cost` + `tap_target_pump_power/_tough` (`CardDatabase.h:5967-5972`, parsed
`CardDatabase.cpp:3492-3495`). Enumeration `CollectActions` (`TurnSolver.cpp:59504-59557`): one action per target
(identity-folded by `LandfallTargetFoldKey`) x K in `ManaSinkActivationCounts` = 1..max_affordable for TargetPump
(`DecisionProvider.h:2548-2552`); site-9 key `BpAvailablePermAbilityModes` (`TurnSolver.cpp:8033-8040`); liveness
(`SpellEffects.h:48325-48340`), resolver (`SpellEffects.h:50084-50180`, `temp_power_bonus` cleared at cleanup).
Executor twin pin: `AIEngine.cpp:8971` (TapTargetPumpPinScope). Human play: every legal target, re-prompt per
activation (`TurnSolver.cpp:59505-59507`). Mana source choice stays the solver's (K is a play count, not a mana branch).
**Missing: "Another".** New bool `target_pump_excludes_self` (or reuse-name `target_pump_another`), applied where the
target is legality-tested: the emission loop (`TurnSolver.cpp:59528`, `q.card.m_number == src.card.m_number -> skip`),
the site-9 mirror (`TurnSolver.cpp:8036`), the liveness check (`SpellEffects.h:48336`) and the resolver/human chooser
(`TapTargetPumpTargetLegalFor`, `SpellEffects.h:45562`, needs the source id -- pass it or check at callers). Precedent:
Heliod's GrantLifelink `if (q.card.m_number == source_id) continue; // "ANOTHER target creature"`
(`SpellEffects.h:49248`). Trample: `tap_target_pump_grants_trample: true` (recorded, inert -- no blocker path).

**Note for the Dreadnought topic:** the pump is real power, and Phyrexian Dreadnought's ETB reads total sacrificed
POWER (12). Rhonas (5, can't pump itself) + a pumped Gisela/Ashen (5+2) = 12. Whether a TargetPump can precede a
Dreadnought cast in a plan depends on where the plan orders activations (Kessig's note says the trailing pass, after
casts). Flag: if ordering is trailing-only, "pump, then Dreadnought" is unfindable -> completeness question for that
topic. A "pump only attackers" prune would also be unsound for this reason; leave the full target set.

Draft:
```json
{
 "name": "Rhonas the Indomitable",
 "mana_cost": "{2}{G}",
 "types": ["Creature"],
 "supertypes": ["Legendary"],
 "subtypes": ["God"],
 "keywords": ["Deathtouch", "Indestructible"],
 "power": 5,
 "toughness": 5,
 "oracle_text": "Deathtouch, indestructible\nRhonas can't attack or block unless you control another creature with power 4 or greater.\n{2}{G}: Another target creature gets +2/+0 and gains trample until end of turn. [Attack restriction modelled: attack_requires_other_power 4, read inside CanAttackFull (the one attack-legality predicate of both worlds), measured at declaration against every OTHER creature we control (tapped, summoning-sick or not attacking all count -- printed ruling); power = printed + counters + until-EOT pumps (+ animate power). Lords / Auras / Equipment are not added by this battlefield-only read -- inert for every deck holding Rhonas (none grants power). Once declared it stays attacking (CanAttackFull is not re-read during damage -- printed ruling). Pump = PermAbilityMode::TargetPump (target_pump_cost {2}{G}, +2/+0), no {T}: repeatable, K and the target SEARCHED (Nylea's route); 'Another' = target_pump_excludes_self. PARTIAL (inert): the 'can't block' half, deathtouch, indestructible (vs combat) and the trample grant -- the passive opponent never attacks or blocks and nothing deals Rhonas damage; tap_target_pump_grants_trample is recorded only. An opponent's creature is a legal pump target (human play offers it), never useful vs the passive opponent.]",
 "template": "vanilla_creature",
 "parameters": {
  "attack_requires_other_power": 4,
  "target_pump_cost": "{2}{G}",
  "target_pump_excludes_self": true,
  "tap_target_pump_power": 2,
  "tap_target_pump_tough": 0,
  "tap_target_pump_grants_trample": true
 }
}
```
cpp: SpellEffects.h CanAttackFull x2 + new helper (both worlds, shared); CardDatabase.h/.cpp 2 new params;
TurnSolver.cpp:59528 + 8036, SpellEffects.h:45562/48336 (another). Viewer: pump target -- bucket A (Nylea's
TargetPump human route, every legal target minus self); no attack-restriction decision (legality only).

---

## 2. Gisela, Blade of Goldnight -- Tier 2/3 (new replacement mechanism)

Oracle (oracle.txt:27-33): `{4}{R}{W}{W}` 5/5 Legendary Creature -- Angel; Flying, first strike; doubling of damage to
an opponent / their permanents; prevent half (rounded up) of damage to you / your permanents. (oracle.txt's
keywords list carries a spurious 'Double' -- do NOT add it; keywords = Flying, First strike.)

**What reaches damage in this deck (both worlds):**
* Damage to the opponent: ONLY combat damage (no burn, pinger or trigger damage in the list; Ashen Rider exiles,
  Hunted Horror gives the opponent tokens). Sites: `Combat.cpp:435` (two-step) and `:705` (single-step) + the
  projection `TurnSolver.cpp:~18185` (`PendingAttackDamageImpl`). Gisela herself has first strike -> the two-step path
  (`Combat.cpp:609-620` membership). Doubling must be applied to `power` BEFORE the ChangeNoEvents so lifelink and
  `MarkPlayerDealtDamage` see the doubled amount (Griselbrand + Gisela = 14 dealt, 14 gained -- rules-correct: lifelink
  gains the damage dealt).
* Damage to opponent permanents: none in this deck -> inert clause.
* Damage to us: ONLY Ancient Tomb's 2 per tap (sites in section 0). Gisela: 2 -> prevent 1 -> 1.
* Damage to our permanents: none (no blockers, no fight, no sweeper) -> inert.

**Smallest faithful design.** One helper pair in `DamageEvents.h` (it is included from SpellEffects.h and already owns
the own-damage model), deck-gated by a new constant `GameState::deck_has_damage_replacement` stamped in
`StampDeckTraits` (true iff a card carries `damage_to_opponents_doubled` / `damage_to_self_prevent_half` /
`damage_life_floor`), so every other deck skips the board scan (byte-identical):
* `int dmgev::DamageToPlayerReplaced(const GameState&, int victim, int amt)`: multiply by 2 for each permanent with
  `damage_to_opponents_doubled` controlled by a player other than `victim` (opponent never controls one; legend rule
  limits ours to one, but the loop is general); then for each permanent with `damage_to_self_prevent_half`
  controlled by `victim`, `amt -= (amt + 1) / 2`. Replacement ORDER (CR 616.1, ruling 2) is chosen by the affected
  player; doubling and halving never both apply to the same victim here (doubler = opponent's victim, halver = our
  own), so no order choice exists in this deck -- fold, nothing surfaced.
* `int dmgev::OwnLifeAfterDamage(const GameState&, int victim, int life_before, int dealt)`: Elderscale's floor
  (section 5), applied after prevention (taking prevention first is weakly dominant for the victim; ruling 2 lets us
  choose).
* Call sites: `Combat.cpp:435` and `:705` (`power = dmgev::DamageToPlayerReplaced(state, opp_idx, power)` right after
  the Jitte block), `TurnSolver.cpp` PendingAttackDamageImpl per attacker (projection lockstep), Ancient Tomb:
  `ManaPayment.cpp:773`, `SpellEffects.cpp:5860`, and the armed twins `DamageEvents.h:214` + `DealDamageEvent`
  to_self/to_opp (`DamageEvents.h:356-380`) so an armed deck with Gisela is also right. Grove drip
  (`SpellEffects.h:2694`) and Karoo pain (`SpellEffects.h:63601`) are other self-damage sites -- route them too for
  completeness (cheap, same helper) or bracket-note as "no deck holds Gisela with them".
* NOT routed (bracket-note PARTIAL, provably inert for every deck holding Gisela today): generic noncombat burn sites
  (`EffectHandler.cpp:920`, `SpellEffects.h:47148/54319/54377`, `TurnSolver.cpp:89185/89338/90310`) -- no Gisela deck
  deals noncombat damage to the opponent. List them in the note so a future deck that does must route them.
* Planner estimates (`PaymentDamage`, `PaymentDamageLowerBound`, pre-tap annotations) keep the printed 2: they then
  OVER-estimate Tomb pain under Gisela/Elderscale -- conservative for own-death avoidance, may bias the payer away from
  the Tomb. Disclose; route `PainForTap(const GameState&,...)` (`DamageEvents.h:238`) through the helper if a
  measurement shows the bias matters.
* 2HG: opponent team life is one total; doubling applies to damage to either head. Nothing special.

Draft:
```json
{
 "name": "Gisela, Blade of Goldnight",
 "mana_cost": "{4}{R}{W}{W}",
 "types": ["Creature"],
 "supertypes": ["Legendary"],
 "subtypes": ["Angel"],
 "keywords": ["Flying", "First strike"],
 "power": 5,
 "toughness": 5,
 "oracle_text": "Flying, first strike\nIf a source would deal damage to an opponent or a permanent an opponent controls, that source deals double that damage to that player or permanent instead.\nIf a source would deal damage to you or a permanent you control, prevent half that damage, rounded up. [Both replacements modelled at ONE helper (dmgev::DamageToPlayerReplaced): COMBAT damage to the opponent is doubled at both combat-damage loops of the shared combat core (before lifelink and the dealt-damage mark, so a lifelinker gains the doubled amount) and in the search's attack projection; damage to US is halved (rounded up prevented) at every own-damage site (Ancient Tomb / painland taps, Grove drip, Karoo, the armed DealDamageEvent). First strike: the two-step combat resolution. PARTIAL (inert): damage to an opponent's PERMANENT and to OUR permanents -- nothing in any deck holding Gisela deals it (no blockers, fights or sweepers vs the passive opponent); NONCOMBAT damage to the opponent (burn sites: EffectHandler direct damage, Crackle, the rollout twins) is not routed -- no deck holding Gisela deals any; route them when one does. Trample assign-then-double ruling inert (no blockers). Replacement order (the affected player chooses) never arises: doubling and halving apply to different victims.]",
 "template": "vanilla_creature",
 "parameters": {
  "damage_to_opponents_doubled": true,
  "damage_to_self_prevent_half": true
 }
}
```
Viewer: none (replacements are not choices; order never arises). Open: whether to route noncombat burn now (generality)
or leave PARTIAL.

---

## 3. Griselbrand -- Tier 2/3 (new activation mode + own-death arming)

Oracle (oracle.txt:35-38): `{4}{B}{B}{B}{B}` 7/7 Legendary Demon; Flying, lifelink; "Pay 7 life: Draw seven cards."
(ruling: can't activate with 6 or less).

**No precedent pay-life-draw activation** (cards.json grep: only Street Wraith's cycling life cost; CardParams draw
activations are `tap_draw_cost` / `sac_draw_cost` / `blood_draw_cost`, all mana-costed, `CardDatabase.h:5636-5672`).
Life-cost precedents: `lifechange::CanPay` / `PayNoEvents` (`LifeChanges.h:47-60`), Westvale `tap_token_life_cost`
(`SpellEffects.h:11005-11008`), Bilbo `activate_min_life`.

**Design: new `PermAbilityMode::PayLifeDraw`** (append LAST, `Permanent.h:162-470`; keep numeric values):
* params `pay_life_draw_life` (7) + `pay_life_draw_count` (7) (`CardDatabase.h` + parse in `CardDatabase.cpp` next
  to `tap_draw_cost`).
* No {T}, no sacrifice -> add to `PermAbilityTaps`' exclusion list (`Permanent.h:476ff`): legal while summoning-sick
  (CR 302.6) and repeatable. Zero mana: NOT a ModeSpec mana row and NEVER a K block (SpendRepeatActivations bails at
  mana value 0 -- `Permanent.h:236-241` notes). Emit ONE action per main (out of band, like Steelbane / ActivatedDig);
  a second activation is reached through the draw's breakpoint continuation (the Recruitment Officer shape,
  `Permanent.h:288-294`).
* Liveness (one predicate, read by enumeration, site-9 key and both apply sites -- `PermAbilitySourceLive`,
  `SpellEffects.h:48040`): `lifechange::CanPay(state, ctrl, 7)` (life >= 7 and no life lock). **Sound fold, default ON:**
  when `own_death_live`, refuse life == cost (paying to 0 loses at the SBA before the ability resolves, CR 704.5a;
  pay-life is not damage, so Elderscale's floor cannot save it). This is a dominance fold (the line is a certain
  loss), not a heuristic.
* Resolution in `ApplyPermAbility` (`SpellEffects.h:48877`): `PayNoEvents(state, ctrl, 7)` at activation (cost), then
  `TrickDraw(state, ctrl, 7)` (`SpellEffects.h:38765`, the TapDraw route `SpellEffects.h:~49020`) -- draw watchers,
  `cards_drawn_this_turn`, empty-library loss (`player_lost_on_draw`) all come with it. Executor twin: AIEngine
  ActivatePermAbility apply (`AIEngine.cpp:~8960-9000`); rollout twin in TurnSolver apply (`~93241`).
* Breakpoint: mark the plan in `PlanOpensBreakpoint` (`TurnSolver.cpp:108666`) site 10 (non-cast hand entry), exactly
  as ActivatedDig (`TurnSolver.cpp:109399-109401`) and the plain TapDraw clause (`109016-109030`) do, so the drawn
  seven (incl. a land with the drop still open) are castable the same phase and a repeat activation is searchable.
  Site-9 post-entry key: add a clause in `BpAvailablePermAbilityModes` (`TurnSolver.cpp:7889-8000`, beside the spore
  counter clause) and `CollectActivationKeys` (`TurnSolver.cpp:39178`) so "cast Griselbrand, then activate" in one
  main is reachable (Heliod's note: "Castable-and-activatable in ONE phase ... breakpoint site 9").
* Plan-signature / ActKey slot / viewer label: `PermAbilityLabelFor` table (`SpellEffects.h:48460-48500`, e.g. "pay 7
  life: draw seven cards"); CheckLine verb; signature tags need nothing extra (no target).
* **Own death:** add `d->params.pay_life_draw_life > 0` to `life_cost_live` (`GoldFishRunner.cpp:2539-2553`). Also add
  it to `deck_reads_life_total` (`GoldFishRunner.cpp:1908-1925`) and the `deck_life_inert` false-list
  (`GoldFishRunner.cpp:1961-1988`) -- a life-total reader.
* Hand size: draw 7 -> discard to 7 at cleanup through the existing cleanup discard (`GameEngine.cpp:~2170-2190`,
  provider discard doctrine; viewer `discard` decision). Nothing new. Library: 60 cards, three activations are 21
  cards -- deck-out on a natural draw is already modelled.
* Lifelink: existing (section 0). Flying inert (no blockers).
* Timing: the instant-speed activation is collapsed to main-phase plans (standard engine practice; activating in
  combat after damage is equivalent to main 2 vs a passive opponent; end-step/upkeep activation is dominated by main 2
  / next main 1 except for hand-size cleanup, which main 2 then cleanup already models -- disclose).

**2c-bis / second main (question 7).** Combat creates a resource here: Griselbrand's lifelink (and Gisela's doubling of
it) raises life after combat, enabling an activation main 1 could not afford ("activate at 14 -> 7, attack +7 -> 14,
activate again"). Do NOT set `DeckUsesSecondMain` (every-turn main 2, 1.6-4x). Use the Speaker shape: the Wild Pair
provider's `RestrictedSecondMainLive(s)` = own `pay_life_draw` source on the battlefield && `PayLifeDrawLive` (life >
cost under own death) && library non-empty; `MayOpenRestrictedSecondMain() = true`. Menu: because the draw puts
castable cards (lands with an unused drop, spells payable from untapped mana) into hand, the post-draw continuation must
admit casts -- `RestrictedSecondMainAdmits` = everything (the Sea Creatures I3 "admit everything" argument,
`DecisionProviders.h:846-857`), or narrower: the PayLifeDraw action at the phase root and everything in its breakpoint
continuations. Pure function of post-combat state -> lockstep, nothing to fold. Main 1's activation stays enumerated
(main1-vs-main2 is a USER call per deck; state it). Cost is bounded: the phase opens only on turns Griselbrand is out.

Draft:
```json
{
 "name": "Griselbrand",
 "mana_cost": "{4}{B}{B}{B}{B}",
 "types": ["Creature"],
 "supertypes": ["Legendary"],
 "subtypes": ["Demon"],
 "keywords": ["Flying", "Lifelink"],
 "power": 7,
 "toughness": 7,
 "oracle_text": "Flying, lifelink\nPay 7 life: Draw seven cards. [Activation = PermAbilityMode::PayLifeDraw (pay_life_draw_life 7, pay_life_draw_count 7): no {T}, no mana -> legal the turn he enters and repeatable; legal only while life >= 7 (CR 119.4; printed ruling), the life paid as a COST (not damage: no damage replacement applies) and the seven drawn through the shared draw (draw watchers, deck-out). Each activation opens the hand-entry breakpoint, so the drawn cards are castable the same phase and a further activation is a searched continuation. Sound fold: with our death live an activation at EXACTLY 7 life is never offered (we would lose at the state-based check before it resolves). Arms our own death (CR 704.5a). Instant speed collapsed to main-phase plans; a post-combat main opens on turns the activation is live there (lifelink can fund it). Lifelink modelled (shared combat core). Flying inert (no blockers). Hand-size discard at cleanup is the engine's ordinary cleanup.]",
 "template": "vanilla_creature",
 "parameters": {
  "pay_life_draw_life": 7,
  "pay_life_draw_count": 7
 }
}
```
Viewer: the activation is a `main_phase` board activation (Food Token / Figure of Destiny rows of DECISIONS.md:60-65):
bucket A once `PermAbilityLabelFor` + `WriteDecisionJson` know the mode (add the mode's label; audit manifest row for
`pay_life_draw_life`). Cleanup discard: existing `discard`.

---

## 4. Arbiter of Knollridge -- Tier 2

Oracle (oracle.txt:4-9): `{6}{W}` 5/5 Giant Wizard; Vigilance; ETB "each player's life total becomes the highest life
total among all players."

Precedents: Elderscale's ETB floor (`SpellEffects.h:17145-17151`, in `FireOwnEtbTriggers`, shared by both worlds:
"your life total becomes N = you GAIN the difference, one gain event"), Worldfire's `each_player_life_becomes`
(`SpellEffects.h:7266-7280`, `lifechange::SetNoEvents` per player). New param `etb_each_player_life_becomes_highest`;
resolver beside etb_life_floor: `hi = max(players[i].life)`; for us `GainLife(state, ctrl, hi - life)` if positive (a
life-gain event -- ruling 2); for the opponent `OpponentGainsLife(state, ctrl, hi - opp_life, "Arbiter of Knollridge")`
(`SpellEffects.h:2465`) if positive. Respect life locks (GainLife/ChangeNoEvents already do). Never lowers anyone.
2HG: team life lives in `players[]`, so "each team becomes the highest team total" is exactly this (ruling 1).
The trigger is mandatory; whether to cast/fetch Arbiter (raising the opponent when they are lower, restoring us after
Griselbrand payments/Tomb pain when we are lower) is the search's decision -- no heuristic. Wild Pair fetches it off
any P+T 10 cast (Rhonas/Gisela/Ashen Rider) -- the Wild Pair "may" is that topic's searched choice.
Vigilance: existing (`CreatureHasVigilance`, `Combat.cpp:735`) -- inert value vs passive opponent but harmless.
Arm: add the param to `deck_reads_life_total` / `deck_life_inert` false-list (it reads life totals).
No lifegain-matters cards in the list -> the gain events are inert beyond the totals.

Draft:
```json
{
 "name": "Arbiter of Knollridge",
 "mana_cost": "{6}{W}",
 "types": ["Creature"],
 "subtypes": ["Giant", "Wizard"],
 "keywords": ["Vigilance"],
 "power": 5,
 "toughness": 5,
 "oracle_text": "Vigilance\nWhen this creature enters, each player's life total becomes the highest life total among all players. [Modelled (etb_each_player_life_becomes_highest) in the shared own-ETB cascade of both worlds: every player below the highest total GAINS the difference (CR 119.5) -- one life-gain event each (printed ruling: gain triggers may fire); nobody loses life. 2HG: team totals, exactly the printed ruling. Mandatory: it can raise the opponent's life; whether to cast or fetch Arbiter is the search's decision. Vigilance modelled (inert vs the passive opponent).]",
 "template": "vanilla_creature",
 "parameters": {
  "etb_each_player_life_becomes_highest": true
 }
}
```
Viewer: none.

---

## 5. Elderscale Wurm (existing) -- delta

Current entry: `etb_life_floor: 7` (`SpellEffects.h:17145-17151`); the ongoing floor is bracket-noted "provably inert"
with reasoning for another deck ("no self-damage cards in deck", "Turntimber's pay-3"). **That reasoning is false for
Wild Pair:** Ancient Tomb deals 2 damage to us per tap, and once Griselbrand arms own death, our life is observable
(Griselbrand legality at >= 7, own death at <= 0, Arbiter reads the highest total).

Deck-accurate effects of the floor: (a) with life >= 7 and Elderscale out, repeated Tomb taps stop at 7 instead of
walking to 0 -> prevents own death from Tomb pain; (b) the life Arbiter reads when ours is highest; (c) the >= 7 side
of Griselbrand legality -- but only ever an activation at exactly 7, which the sound fold above refuses (suicide), so
(c) is inert. (a)/(b) are real (rare) -> **implement, don't bracket**. Cost is one helper call at sites that already
exist (section 2): `OwnLifeAfterDamage`: if `life_before >= N` for the max N of own `damage_life_floor` permanents and
`life_before - dealt < N`, the life becomes N (damage still counts as dealt for `MarkPlayerDealtDamage` / Tamanoa).
Order with Gisela: prevention first (weakly dominant, victim's choice). Pay-life (Griselbrand, fetchlands) is NOT
damage -> untouched. Elderscale's ETB floor x Griselbrand: ETB raises 1..6 to 7 (one gain event); an activation at 7
is still refused by the fold. Add `damage_life_floor > 0` to the `deck_has_damage_replacement` stamp and the
`deck_life_inert` false-list.

New entry delta: parameters `{"etb_life_floor": 7, "damage_life_floor": 7}`; oracle bracket rewritten:
"[ETB life floor modelled (etb_life_floor 7: a gain of the difference). ONGOING floor modelled (damage_life_floor 7):
at every own-damage site (land pain incl. Ancient Tomb, the armed damage event), damage that would take a life total
of 7 or more below 7 leaves it at 7; applied after any prevention (the affected player's order choice; prevention
first is weakly dominant). Paying life is not damage and is unaffected. Trample inert (no blockers).]"

---

## 6. Ancient Tomb (existing) -- delta

cards.json unchanged (`produces_amount 2`, `tap_self_damage 2`, `tap_self_damage_any_mode`). Engine deltas for this
deck: (1) own death becomes live (via Griselbrand's param) -> a Tomb tap at <= 2 life now loses; the payer already
guards `FirstLandTapKills` / `PaymentPainSafe` for armed decks (`DamageEvents.h:577,601`) -- check the unarmed payer
refuses a lethal Tomb tap under `own_death_live` (rollout own-death exit makes such a line a loss either way; verify
the payer does not pick it when another source exists -- mana-solver territory, not a search branch). (2) Gisela halves
each tap to 1; (3) Elderscale floors it. Both through the section-2 helper at `ManaPayment.cpp:773`,
`SpellEffects.cpp:5860` (+ armed twins). Bracket note unchanged except perhaps "(halved by Gisela / floored by
Elderscale at the shared helper)". Note stale comment `SpellEffects.cpp:5845` "No unarmed deck runs one" (Wild Pair
does) -- cosmetic.

---

## 7. Interactions checklist (question 6)

| Interaction | Today | After design |
|---|---|---|
| Gisela + Tomb | 2 dmg | 1 dmg (prevent ceil(2/2)=1) |
| Elderscale + Tomb | 2 dmg, floor not modelled | life >= 7 never drops below 7 from Tomb |
| Gisela + Elderscale + Tomb | -- | prevent first, then floor |
| Griselbrand legality | no mode | CanPay(7): life >= 7; fold refuses life == 7 under own death |
| Griselbrand + Gisela combat | -- | 14 dealt, lifelink +14 |
| Our life <= 0 | no consequence (own death not live) | loss (life_cost_live armed by Griselbrand) |
| Arbiter after payments | -- | ours raised to opponent's (if higher); opponent raised to ours if lower |

## 8. Open questions / USER items
1. (USER, main1 vs main2) Griselbrand's narrow post-combat main (Speaker shape) default ON as PROVISIONAL -- per-deck
   main-phase shape is the USER's call; default taken: open it only on turns the activation is live post-combat,
   main 1 activation kept.
2. Gisela's noncombat-damage routing: leave PARTIAL (no Gisela deck deals noncombat damage) or route every burn site
   now. Default: PARTIAL with the site list in the note.
3. Rhonas power read: battlefield-only `EffectivePower` (inert-exact for this list) vs a GameState overload with
   `CombatPowerOf` (exact everywhere, more call sites). Default: battlefield-only with the stated reason.
4. For the Dreadnought topic: Rhonas's pump feeding Dreadnought's power-12 sacrifice needs "pump before the cast" in a
   plan; check activation ordering (TargetPump appears to be a trailing-pass activation).
5. Payer pain estimates (PaymentDamage etc.) stay printed under Gisela/Elderscale (conservative). Revisit only if a
   mismatch/oracle gate flags it.
