# Donate deck: control exchange, Illusions of Grandeur, Abyssal Persecutor (Stage 2 design)

Stage 2 research and design for `decks/Donate/Donate.cod`, covering Donate, Illusions of Grandeur,
Abyssal Persecutor, Puca's Mischief, Innocent Blood, and how the existing Toxic Deluge entry fits in.
It is written so an integrator can implement without repeating the research. Line numbers are hints
against `f55db197d`; anchor on the symbol names. Ledger: `docs/design/analysis-Donate.md`.

Status: DESIGN ONLY. Nothing here is implemented. Every user-owned item is in section 9 as PROVISIONAL,
with the default this design applies.

---

## 0. How the deck wins, and what the engine must see

1. **Illusions + Donate.** Illusions (4 mana) gains us 20. Donate (3 mana) gives it to the opponent. At
   the opponent's next upkeep, its cumulative upkeep asks for {2} per age counter. The passive opponent
   does not pay (Q1), so it sacrifices Illusions and loses 20 life. The typical kill: Illusions on turn 4,
   then on turn 5 pay {2} upkeep and cast Donate ({3}), which needs 5 lands. Casting both in one turn
   needs 7 mana and skips the upkeep payment.
2. **Puca's Mischief.** At our upkeep we exchange Illusions (MV 4) for any opponent nonland permanent with
   MV <= 4. In the goldfish that means a scheduled spawn, MV 0. The kill then happens at the opponent's
   upkeep. This is a delayed Donate that costs no mana, but it needs an opponent nonland permanent.
3. **Abyssal Persecutor beatdown.** A 6/6 flier for 4. The opponent can't lose while we control it. Once
   the opponent is at 0 or below, we remove Persecutor (Donate it, Innocent Blood, Toxic Deluge X>=6, or a
   Puca's exchange) and the opponent loses at the next state-based-action check. The natural line is:
   attack to <= 0, then in **main 2** Donate, Blood or Deluge. So the deck needs the second main (section 6).

What the search has to see:

- An opponent-turn kill credited to the right turn in **both** worlds (section 2.2, and a real lockstep gap
  found in the rollout).
- A won state that is *not* a win while Persecutor is ours (section 2.3, the single win predicate).
- That Donate on Illusions is a this-turn kill, through the provider's lethal projection (section 7).
- That the pay/decline decision at our upkeep is searched, not a provider pick (section 4.2, the echo axis).

---

## 1. The cards: verbatim Scryfall (fetched 2026-12-09 with curl)

| Card | mana_cost | cmc | type_line | P/T | keywords |
|---|---|---|---|---|---|
| Donate | `{2}{U}` | 3 | Sorcery | -- | [] |
| Illusions of Grandeur | `{3}{U}` | 4 | Enchantment | -- | ["Cumulative upkeep"] |
| Abyssal Persecutor | `{2}{B}{B}` | 4 | Creature — Demon | 6/6 | ["Flying", "Trample"] |
| Puca's Mischief | `{3}{U}` | 4 | Enchantment | -- | [] |
| Innocent Blood | `{B}` | 1 | Sorcery | -- | [] |
| Toxic Deluge | `{2}{B}` | 3 | Sorcery | -- | [] (existing entry) |

Oracle text, verbatim:

- **Donate:** "Target player gains control of target permanent you control."
- **Illusions of Grandeur:** "Cumulative upkeep {2} (At the beginning of your upkeep, put an age counter on
  this permanent, then sacrifice it unless you pay its upkeep cost for each age counter on it.)\nWhen this
  enchantment enters, you gain 20 life.\nWhen this enchantment leaves the battlefield, you lose 20 life."
- **Abyssal Persecutor:** "Flying, trample\nYou can't win the game and your opponents can't lose the game."
- **Puca's Mischief:** "At the beginning of your upkeep, you may exchange control of target nonland permanent
  you control and target nonland permanent an opponent controls with equal or lesser mana value."
- **Innocent Blood:** "Each player sacrifices a creature of their choice."
- **Toxic Deluge:** "As an additional cost to cast this spell, pay X life.\nAll creatures get -X/-X until end
  of turn."

---

## 2. What the engine already does (findings, with file:line)

### 2.1 The opponent model

- **One battlefield, owner and controller per permanent.** `GameState::battlefield`
  (`core/GameState.h:424`) holds both sides. `Permanent::controller_index` and `owner_index`
  (`core/Permanent.h:504-505`) are separate fields, so a card we OWN can sit under the opponent's control and
  keep its definition, abilities and counters (`age_counters`, `core/Permanent.h:921`).
  - When such a card dies it goes to the OWNER's graveyard (`SacrificePermanentAt`, `core/SpellEffects.h:22824`,
    `dead_owner`). A donated Illusions that is sacrificed lands in OUR graveyard, where it is delve fuel for
    Treasure Cruise and Dig.
- **Control change exists.** `GainControlOfPermanent` (`core/SpellEffects.h:60854`, Kiora Bests the Sea God
  III) sets the controller, sets `gained_control_this_turn` (CR 302.6 sickness, cleared at the new
  controller's untap, `core/GameEngine.cpp:556`), clears `skip_next_untap`, and logs a hard-coded
  "(Chapter III)" event. Not an entering: no ETB, no watchers. Sacrifice routes already use `owner_index`, so
  stolen and donated cards die correctly.
- **The opponent's turn is a compressed lambda that runs at the END of our turn.**
  - Executor: `opponent_turn` in `GameEngine::RunTurnFrom` (`core/GameEngine.cpp:344`).
  - Rollout: `opponent_turn` in `SimulateEndAndStartNextTurn` (`ai/TurnSolver.cpp:90734`).
  - Both run, in order: `drawcap::TurnBoundary`, `PerformMogisOpponentUpkeep` (our God's trigger at the
    opponent's upkeep, followed by `if (OpponentHasLost) return`), Ephara, Awakening untap, Asylum Visitor,
    the opponent's notional draw (`opponentdeck::EndOfTurnDraw`), `ResolvePassiveOpponentLandTurn`,
    end-step sweeps, and the cleanup discard.
  - **Nothing processes the OPPONENT's own permanents' upkeep triggers.** There is no cumulative upkeep, echo
    or similar for opponent-controlled permanents, because before this deck the opponent never controlled a
    card with an upkeep trigger. This is the main gap for Illusions.
- **Scheduled spawns** (`GoldFishRunner::PopulateOpponentSpawns`, `runner/GoldFishRunner.cpp:1069`) use a
  10-pattern cycle keyed on `game_index % 10`.
  - Patterns 0 and 1 have **no** spawns, so 20% of games give Puca's Mischief no opponent-side target unless
    we donated something.
  - A spawn is a definition-less "N/N Creature" token (MV 0, `is_token` false). It is placed at our untap
    step (`core/GameEngine.cpp:~575`, rollout twin `ai/TurnSolver.cpp:~90975`) and gated by
    `freeturn::SpawnMayAppear` (`MTG_OPP_SPAWN_NEEDS_LAND`).
- **The opponent is dealt a library and hand** (`opponentdeck::Deal`). It plays the first land in hand each
  turn (`opponent_plays_lands`, true for every deck since 2026-11-17). It never casts. Its lands are LANDS, so
  they are not Puca's targets.
- **2HG:** `players[1]` is the opposing TEAM: shared life (30), one combined turn. `opponent2_hand` and
  `opponent2_library` exist only for zone effects (`core/GameState.h:410-417`). "Target player" choices
  between the two heads collapse to one choice. Cumulative upkeep on a donated Illusions is one trigger on the
  team's one upkeep, and its LTB "you lose 20" hits the shared team life.

### 2.2 Loss checks, and win-turn credit for a kill during the opponent's turn

- **THE win predicate** is `OpponentHasLost` (`core/GameState.h:2438`):
  `Opponent().HasLost() || opponent_decked || won_by_effect`, plus an own-death clause under
  `own_death_live`.
  - The executor reads it through `GameEngine::CheckWinCondition` (`core/GameEngine.cpp:1900`).
  - The rollout reads it at about 40 sites.
  - `dmgev::OpponentLostRaw` / `WonLocked` (`core/DamageEvents.h:147-152`) is a second copy of the same
    raw condition, used by the damage-event model's won-lock.
  - `SelfHasLost` is at `core/DamageEvents.h:1560`.
- **`own_death_live` is ON for this deck.** Thoughtseize's `lose_life_on_resolve` arms it (see its
  cards.json note). So our own life total can lose the game: a declined Illusions upkeep costs us 20 life,
  and a Toxic Deluge payment costs us X.
- **Executor convention for an opponent-turn kill: the win is credited to OUR turn N.** The opponent turn
  runs inside `RunTurnFrom` for turn N. `PlayOutFrom` then calls `CheckWinCondition` and returns
  `state.turn_number`, which is N (`core/GameEngine.cpp:~200`). This is the same convention as the deck-out
  USER ruling of 2026-09-02 ("the game is over as of our last turn", `core/GameState.h:558-562`), Maze's
  End's off-main win, and Mogis's opponent-upkeep damage.
- **LOCKSTEP GAP (pre-existing): the rollout credits N+1 for a life-loss kill in the opponent's turn.**
  - In `SimulateEndAndStartNextTurn` the lambda returns true on a Mogis kill. But the only early return before
    `AdvanceTurnCounter` is `if (state.opponent_decked || state.won_by_effect) return true;`
    (`ai/TurnSolver.cpp:~90797`), so a life kill advances the counter.
  - `CrossEndsThisTurn` (`ai/TurnSolver.cpp:~141238`, "does the game end in the boundary, credited to this
    turn?") then answers false.
  - `SimulateToEndImpl`'s loop head returns early only on `opponent_decked` (`ai/TurnSolver.cpp:~122283`; the
    comment there explains why the general predicate was NOT used at the loop head).
  - Result: the search under-values every opponent-upkeep kill by one turn. That is today's Mogis behaviour
    (Gods is not in the suite), and it would hit Illusions directly. The fix is in section 5, step 2.

### 2.3 Existing mechanics this deck can reuse

| Need | Existing machinery | Where |
|---|---|---|
| Gain control | `GainControlOfPermanent` (Kiora III) | `core/SpellEffects.h:60854` |
| Target player + own-permanent axes on a spell | Consuming Vapors: `SacrificeEdictOptions` menu, `Action::player_target` (`#PT`) + `Action::enchant_target` (`#CV`), CollectActions post-pass, human asked at `apply_one` | `ai/TurnSolver.cpp:61051`, `:85734`; `core/EffectHandler.cpp:600`; `ai/AIEngine.cpp:11378`; `core/SpellEffects.h:32278` |
| Same-plan HAND target (cast X, then target it) | `Action::trick_hand_target` + `SubsetHasMissingTrickTarget`; Magnetic Theft reuse | `ai/TurnSolver.h:~686` |
| Each player sacrifices a creature | `ResolveEachPlayerSacrificeCreatureEtb` (Fleshbag); our victim pinned via `chosen_x` (`#FB`), human `g_play_sacrifice_chooser` | `core/SpellEffects.h:22877`; `ai/TurnSolver.cpp:51733`, `:92725`; `ai/AIEngine.cpp:11266` |
| LTB trigger on ANY leave (sacrifice, death, bounce, exile) | `FireLeavesBattlefieldTriggers(state, controller, left)`, reached from `OnCreatureDies` for non-creatures too | `core/SpellEffects.h:17977`, `:18643` |
| Upkeep pay-or-sacrifice, SEARCHED | Echo: `Plan::echo_choice` -> `GameState::scripted_echo` (an invert mask by ordinal plus a cover count), `EchoUpkeepWantsPay`, provider `PayEchoToKeep` only ORDERS the two answers; `MTG_ECHO_AXIS` default ON | `core/SpellEffects.h:33892-33985`; `ai/TurnSolver.cpp:106085` (axis), `:91115` (rollout loop); `ai/AIEngine.cpp:1810` (executor loop) |
| A REPEATING upkeep obligation | Draco: `echo_cost` + `upkeep_domain_repeat`, re-armed each untap by `RefreshRepeatingUpkeepObligations` | `core/SpellEffects.h:33918-33940`; `cards/CardDatabase.h:4014` |
| Cumulative upkeep (non-mana) | Varchild's: `cumulative_upkeep_opp_token`, `age_counters`, **provider pick** `PaysCumulativeUpkeep` (not searched) | `core/SpellEffects.h:33987`; `ai/DecisionProvider.h:2787` |
| Upkeep decision with a menu learned at the upkeep | `BoundaryFan` (Defense of the Heart rank pin, Herald's Horn take/leave, Profane fetch, Klothys/Keranos) | `ai/TurnSolver.cpp:127768` |
| Opponent-upkeep effect + early-out | `PerformMogisOpponentUpkeep` | `core/SpellEffects.h:33644` |
| Life loss (not damage) | `ApplyLoseLifeOnResolve` (the shape to copy: life -=, play event, own-death respected, `SbaCheckpoint` when armed) | `core/SpellEffects.h:3374` |
| ETB lifegain on a non-creature enchantment | `etb_self_lifegain`, fired in `FireOwnEtbTriggersBody`, not creature-gated. Spreading Seas and Blood Sun prove noncreature enchantments reach `FireOwnEtbTriggers` (`etb_self_draw`) | `core/SpellEffects.h:16365` |
| Pay X life, all creatures -X/-X | Toxic Deluge: `pay_x_life_all_creatures_minus_x`, X searched with a minimal-X-per-death-set fold, `goldfish_inert` + provider opt-in `CastsModelledInertCard` | `core/SpellEffects.h:43110-43175`; `ai/DecisionProvider.h:1494` |
| A lethal projection the provider can add to | `HasExtraLethalModel` / `ExtraLethalDamage` / `ProjectsAlternateWin` (optimistic; execution arbitrates) | `ai/DecisionProvider.h:1647-1670`; consumers `ai/TurnSolver.cpp:~70927`, `:~70954`, `:~97320`, `:~144704` |
| Second main for "attack, then remove our own creature" | `DeckUsesSecondMain` pairwise "own_kill" rule (Black Drain, 2026-12-04) | `runner/GoldFishRunner.cpp:59`, `:~483-499` |

**Not present anywhere:** "can't win / can't lose" effects, "target player gains control", an exchange of
control, life loss on leaving, a cumulative upkeep with a MANA cost, and upkeep processing for the opponent's
own permanents.

### 2.4 Open-coded opponent-loss checks that would break under Persecutor

The engine's win test goes through `OpponentHasLost`. A few sites still test `life <= 0` directly. With
Persecutor out, the opponent can sit at <= 0 life and still be alive, so these sites matter:

- **`ai/AIEngine.cpp:4588` (human-play main-phase loop):**
  `if (state.players[1 - active].life <= 0 || OpponentHasLost(state)) break;`
  - This WOULD end a viewer main phase as soon as Persecutor's attack reaches <= 0. The human could then
    never cast the main-2 Donate, Blood or Deluge that actually wins.
  - **Must change to `OpponentHasLost(state)` alone.** It is GT-neutral, since autonomous play never reaches
    this branch.
- `ai/Combat.cpp:826` (`FbProbeCombat`, a firebreathing lethality probe): inert for this pool. Gate it anyway
  (use `OpponentHasLost`).
- `core/SpellEffects.h` loop early-outs at 11404, 40417, 41614, 41733, 44376, 44588-44778 and others: these
  are combo loops (Heliod, Ballista, Exquisite Blood and similar). None of their cards is in this deck, so
  they are inert here. List them in the 6a disclosure as a generic hazard for any future can't-lose card.
- `dmgev::OpponentLostRaw` / `WonLocked`: the damage-event won-lock. Unarmed for this deck, but gate it
  through the same helper so the two copies of the predicate cannot drift apart.

### 2.5 Certificates and folds that must stay OFF for this deck's provider

- `DecisionProvider::ProvenWinlessThisTurn` (`ai/DecisionProvider.h:1809`): generic false. A damage-only proof
  would delete the Donate-on-Illusions kill, which deals no damage. **DonateProvider must not implement it**
  unless the proof counts donated Illusions and the lock breakers.
- `PostCombatCannotKillOptIn` (`ai/DecisionProvider.h:2849`, read by `MTG_KO_M2_NO_REACH` and
  `MTG_FSL_EDGE_NO_REACH`): **must stay false.** Main 2 is where Persecutor lines kill.
- `DomAxis::AgeCounters` defaults to `EqualRequired` (`ai/DecisionProvider.h:3322`). Keep that default.
  `CreatureGivingProvider` overrides it to `MoreDominates` (`ai/DecisionProviders.h:2559`), so DonateProvider
  must not inherit from it.

---

## 3. Per-card design

### 3.1 Donate: Tier 3

**Clause accounting.**

| Clause | Model |
|---|---|
| Cost `{2}{U}`, sorcery | standard |
| "Target player" | `Action::player_target`. Autonomous: the OPPONENT only. Targeting ourselves is a no-op, dominated by not casting; this is a sound fold. Human: both players (players-only board click). In 2HG the heads collapse to the team. |
| "gains control of target permanent you control" | `Action::enchant_target` = the permanent's `m_number`, or a same-plan HAND card via `trick_hand_target` (Illusions cast earlier in the same plan). Resolution: `GainControlOfPermanent(state, idx, new_controller, /*untap=*/false, "Donate")`. |

**cards.json entry (proposed):**

```json
{"name": "Donate", "mana_cost": "{2}{U}", "types": ["Sorcery"], "subtypes": [], "keywords": [],
 "oracle_text": "Target player gains control of target permanent you control. [MODELLED (donate_own_permanent): TARGET PLAYER is Action::player_target -- autonomous play offers only the opponent (targeting ourselves is a no-op, dominated by not casting; sound fold), human play offers both (players-only board click); 2HG's heads are one team. TARGET PERMANENT is Action::enchant_target, one cast variant per non-dominated permanent we control (DonateTargetOptions, provider RestrictDonateTargets; lands are dropped in autonomous play -- giving a land only removes a mana source and no card in the pool rewards it), including a same-plan hand card cast earlier in the plan (Illusions cast and donated in one turn). The control change is permanent; the owner is unchanged (a donated card dies into OUR graveyard). No ETB fires (not an entering). The donated permanent keeps its counters and abilities under the opponent: Illusions' cumulative upkeep triggers at the opponent's upkeep, Persecutor's lock stops applying to us.]",
 "template": "custom", "parameters": {"targeting": "player", "donate_own_permanent": true}}
```

**C++ changes (lockstep).** Each change lists both worlds.

1. `CardParams::donate_own_permanent` (`cards/CardDatabase.h`) and `BuildParamsFromJson` (`cards/CardDatabase.cpp`).
2. `DonateTargetOptions(state, controller, def)` in `core/SpellEffects.h`, next to `SacrificeEdictOptions`:
   - Every permanent we control. In autonomous play, drop lands.
   - Identity folds: same name, same counters (`age_counters` included), same tapped state. Exact folds only.
   - Then `ResolveProvider(state).RestrictDonateTargets(...)`, skipped under `HumanPlayActive()` and
     `MTG_UNPRUNED`.
3. **Enumeration**, in CollectActions (`ai/TurnSolver.cpp`, beside the Vapors post-pass at `:61051`):
   - One `CastFromHand` variant per option, with `enchant_target` = m_number and `player_target` = 1.
   - Same-plan hand targets: for each Illusions (or Persecutor) in hand that the plan could cast earlier, a
     variant with `trick_hand_target` = its name, so `SubsetHasMissingTrickTarget` requires the subset to
     cast it, and cast order puts it before Donate. The Magnetic Theft precedent shows how.
   - Add a plan-signature key `#DN<m_number>` in `plan_signature` and the `ActionFoldSig` twin
     (`ai/TurnSolver.cpp:~92725` block). Then run `test/check_plan_sig_lockstep.py`.
4. **Rollout resolution**, `apply_one` (`ai/TurnSolver.cpp:~85734` block):
   - Find the target by m_number. If it is no longer on the battlefield, the spell fizzles.
   - Human play asks the player and the permanent here, at the shared site (section 8).
   - Call `ResolveDonate(state, caster, who, target_number)`.
5. **Executor resolution**, `EffectHandler::Resolve` custom branch (`core/EffectHandler.cpp:~600`):
   - Same helper, reading `entry.player_target`, `entry.enchant_target` and Target overrides.
   - `AIEngine::CastSpellFromHand` riders (`ai/AIEngine.cpp:~11378`) carry `player_target`/`enchant_target`
     onto the StackEntry, as Vapors does.
6. `ResolveDonate` in `core/SpellEffects.h`. One function for both worlds:
   - A no-op if the target is gone or the player is the current controller.
   - Otherwise `GainControlOfPermanent`, generalised with a `source` label instead of the hard-coded
     "(Chapter III)". Set `gained_control_this_turn` only when the new controller is the active player:
     sickness never matters for the opponent, and setting it there adds key noise, since only the active
     player's untap clears it.
   - Persecutor's lock is a derived predicate (section 3.3), so it updates with no extra wiring.
7. `GainControlOfPermanent` event text: take the label as a parameter. Kiora keeps its "(Chapter III)" string,
   so Sea Creatures' play-event logs stay byte-identical.

**Viewer (2c-ter):** bucket A.

- `target` players-only: reuse the Thoughtseize / Dimir Machinations two-face click, default the opponent.
- `target` permanent: reuse `g_play_loyalty_chooser` over our permanents, prompt "given to the opponent",
  using the Kiora III shape.
- Human play keeps ONE cast variant and asks both targets at `apply_one`, like Vapors.
- Add a DECISIONS.md row, and add `donate_own_permanent` -> `target` to `audit_viewer_decisions.py`'s manifest.

### 3.2 Illusions of Grandeur: Tier 3

**Clause accounting.**

| Clause | Model |
|---|---|
| Cost `{3}{U}`, enchantment | standard |
| Cumulative upkeep {2} | **Ours:** a REPEATING echo-family obligation. At each of our upkeeps, +1 `age_counters`, then pay `{2} x age` or sacrifice. Pay vs decline is SEARCHED on the existing echo axis (section 4.2). **Opponent's:** at the opponent's upkeep, +1 age, then the passive opponent declines (Q1), so it is sacrificed. |
| ETB: you gain 20 | `etb_self_lifegain: 20` through `GainLife` (our controller at entry). |
| LTB: you lose 20 | New `ltb_controller_loses_life: 20` in `FireLeavesBattlefieldTriggers`. LIFE LOSS (not damage) for the LAST controller (`controller` argument, CR 603.10a). |

**cards.json entry (proposed):**

```json
{"name": "Illusions of Grandeur", "mana_cost": "{3}{U}", "types": ["Enchantment"], "subtypes": [], "keywords": ["Cumulative upkeep"],
 "oracle_text": "Cumulative upkeep {2} (At the beginning of your upkeep, put an age counter on this permanent, then sacrifice it unless you pay its upkeep cost for each age counter on it.)\nWhen this enchantment enters, you gain 20 life.\nWhen this enchantment leaves the battlefield, you lose 20 life. [MODELLED. Cumulative upkeep (cumulative_upkeep_cost {2}): at each of its CONTROLLER's upkeeps +1 age counter, then pay {2} per age counter or sacrifice it. OUR upkeep: pay-vs-decline is the SEARCHED echo axis (Plan::echo_choice / GameState::scripted_echo; provider PayEchoToKeep only orders the answers -- default pay when affordable); human play gets the echo prompt. THE OPPONENT's upkeep (a donated / exchanged Illusions): +1 age, then the passive opponent does NOT pay (PROVISIONAL, ledger Q1) -> sacrificed -> it loses 20. ETB: etb_self_lifegain 20 (GainLife). LTB: ltb_controller_loses_life 20 -- life LOSS (not damage) by whoever controlled it as it left, on every leave route (sacrifice, death, bounce, exile). A Puca's Mischief exchange of it at our upkeep resolves BEFORE its cumulative-upkeep trigger (controller-optimal trigger order, a sound fold): the trigger then cannot sacrifice what we no longer control, so no payment is made; the age counter that trigger would add is not modelled (inert while the opponent never pays).]",
 "template": "custom", "parameters": {"cumulative_upkeep_cost": "{2}", "etb_self_lifegain": 20, "ltb_controller_loses_life": 20}}
```

**C++ changes (lockstep).**

1. CardParams:
   - `std::optional<ManaCost> cumulative_upkeep_cost` (the per-age-counter cost).
   - `int ltb_controller_loses_life`.
   - Parse both. Reuse `etb_self_lifegain`.
2. Echo-family helpers (`core/SpellEffects.h:33918-33940`):
   - Add `HasUpkeepSacUnlessPay(params)` = `echo_cost || cumulative_upkeep_cost`.
   - `IsPendingEchoObligation`: a `cumulative_upkeep_cost` permanent is ALWAYS pending at its controller's upkeep. It repeats, like `upkeep_domain_repeat`.
   - `RefreshRepeatingUpkeepObligations`: re-arm `echo_resolved` for it too.
   - `UpkeepSacUnlessPayCost` must take the **Permanent** (it needs age): cost = per-age x `age_counters`, read AFTER the increment.
   - Replace every `echo_cost.has_value()` test that decides "an echo obligation" with the helper:
     - `EchoEntriesOfPlan` and `echo_in_hand` in `AppendEchoAxisRange` (`ai/TurnSolver.cpp:~106127-106160`).
     - The `deck_has_echo` stamp (StampDeckTraits).
     - Both upkeep loops.
3. **Our upkeep, executor:** `AIEngine::ResolveEchoUpkeep` (`ai/AIEngine.cpp:1810`). For a cumulative permanent, `++p.age_counters` before the affordability and cost computation. The sacrifice path already calls `OnCreatureDies`, which reaches `FireLeavesBattlefieldTriggers`, so the LTB life loss fires there.
4. **Our upkeep, rollout:** the echo block in `SimulateEndAndStartNextTurn` (`ai/TurnSolver.cpp:~91115`). Identical change, in the same order.
5. **Opponent's upkeep, both worlds.** New `PerformOpponentCumulativeUpkeep(GameState&)` in `core/SpellEffects.h`, called in BOTH `opponent_turn` lambdas right after `PerformMogisOpponentUpkeep` and its early-out, followed by `if (OpponentHasLost(state)) { ...; return/return true; }`:
   - Walk a snapshot of the m_numbers of opponent-controlled permanents with `cumulative_upkeep_cost`.
   - `++age`, then call `ResolveProvider(state).OpponentPaysCumulativeUpkeep(state, idx)`. The default is FALSE (Q1). If it pays, mark it and keep the permanent.
   - Otherwise `SacrificePermanentAt(state, opp, idx)`. The LTB fires with controller = opp, and the opponent loses 20.
   - Deck-gate the call with a `deck_has_cumulative_upkeep_cost` stamp, so every other deck pays one bool test.
   - The executor site is `core/GameEngine.cpp:~350`; the rollout site is `ai/TurnSolver.cpp:~90742`.
6. `FireLeavesBattlefieldTriggers` (`core/SpellEffects.h:17977`): new block for `d->params.ltb_controller_loses_life > 0`.
   - Copy `ApplyLoseLifeOnResolve`'s shape: `players[controller].life -= n`, a "lifeloss" play event, the own-death guard (`own_death_live && life <= 0` = game already over), and `dmgev::SbaCheckpoint` when armed.
   - When `controller` is the opponent: set `opponent_lost_life_this_turn` and call `FireOppLifeLossWatchers(state, opp, n)`, as other opponent life-loss sites do.
   - This is LIFE LOSS: no prevention, no damage watchers.
7. **Rollout win credit** (section 2.2 gap). Fixed in section 5, step 2. Without it the search sees the Illusions kill one turn late.

**Viewer (2c-ter):** bucket A.

- Pay/decline reuses the `echo` decision (`AIEngine::SetExternalEchoChooser`, `ai/AIEngine.cpp:~1857`). It is asked only when paying is affordable. Extend the prompt text to say "Cumulative upkeep: pay {2} x N age counters".
- ETB and LTB make no decisions.
- Manifest: `cumulative_upkeep_cost` -> `echo`.

### 3.3 Abyssal Persecutor: Tier 3

**Clause accounting.**

| Clause | Model |
|---|---|
| 6/6, `{2}{B}{B}` | standard creature |
| Flying, trample | keywords. Inert: the passive opponent never blocks. |
| "You can't win the game and your opponents can't lose the game." | New `cant_win_opponents_cant_lose`. A DERIVED predicate (scan our live battlefield), not stored state: the lock follows control changes, deaths and exchanges with no extra wiring. Folded into THE win predicate in both worlds. |

**cards.json entry (proposed):**

```json
{"name": "Abyssal Persecutor", "mana_cost": "{2}{B}{B}", "types": ["Creature"], "subtypes": ["Demon"], "keywords": ["Flying", "Trample"], "power": 6, "toughness": 6,
 "oracle_text": "Flying, trample\nYou can't win the game and your opponents can't lose the game. [MODELLED (cant_win_opponents_cant_lose): while WE control a Persecutor, OpponentHasLost is false whatever the opponent's life (it may go below 0 and stay there); the moment no Persecutor is under our control -- Donate, Innocent Blood, Toxic Deluge X>=6, a Puca's Mischief exchange -- the next state-based check finds the opponent at <= 0 and the game ends on that turn. One predicate, so executor, rollout and projections agree. Under the OPPONENT's control it stops OUR win nothing and stops our own loss ('your opponents can't lose' = us): SelfHasLost is false while the opponent controls one. A deck-out attempted while the lock held is consumed by the state-based check of that moment (CR 704.5b) and does not lose later (inert: nothing here mills). Flying and trample are inert: the passive opponent never blocks.]",
 "template": "vanilla_creature", "parameters": {"cant_win_opponents_cant_lose": true}}
```

**C++ changes (lockstep by construction, since this is the shared predicate).**

1. `CardParams::cant_win_opponents_cant_lose` and parsing.
2. Deck stamp `GameState::deck_has_cant_lose_lock` (StampDeckTraits, the `deck_has_*` presence-gate family). Default FALSE. Only this deck pays the scan.
3. Helpers in `core/GameState.h`, next to `OpponentHasLost`:
   - `PlayerCantWin(s, p)`: `deck_has_cant_lose_lock` AND p controls a permanent with the param. Definition lookup per permanent; the battlefield is small.
   - `PlayerCantLose(s, p)`: `deck_has_cant_lose_lock` AND some permanent with the param is controlled by an opponent of p.
4. `OpponentHasLost` (`core/GameState.h:2438`): return false when `PlayerCantWin(s, active) || PlayerCantLose(s, opp)`. Apply the same gate to the own-death clause: `SelfHasLost` (`core/DamageEvents.h:1560`) is false while `PlayerCantLose(s, active)`. A Persecutor WE control does not protect us; only an opponent-controlled one does.
5. `dmgev::OpponentLostRaw` / `WonLocked` (`core/DamageEvents.h:147-152`): route through the same gate.
6. `ai/AIEngine.cpp:4588`: drop the open-coded `life <= 0` (section 2.4). Also `ai/Combat.cpp:826`.
7. **Projection gate (avoids false lethal claims).** At the three places that compute `wins` from projected damage >= life (`ai/TurnSolver.cpp:~70930` Solve, `~97320` its twin, and `~144704` if it reads life directly):
   - `wins &= !lock || LockMayBreakThisTurn(state, casting)`.
   - `lock` = `PlayerCantWin(state, active)`.
   - `LockMayBreakThisTurn` = true if casting OR hand holds a card with `donate_own_permanent`, `spell_each_player_sacrifice_creature` or `pay_x_life_all_creatures_minus_x`. That is optimistic on purpose: the lethal-exempt drops must keep any subset that a main-2 removal can still convert.
   - Gate the whole thing on `deck_has_cant_lose_lock`, so it is byte-identical elsewhere.
8. **Second main** (section 6).

**Viewer:** no decisions.

### 3.4 Puca's Mischief: Tier 3

**Clause accounting.**

| Clause | Model |
|---|---|
| Cost `{3}{U}`, enchantment | standard |
| "At the beginning of your upkeep, you may exchange control of target nonland permanent you control and target nonland permanent an opponent controls with equal or lesser mana value." | New `upkeep_exchange_control_nonland`. At OUR upkeep (both worlds), BEFORE the echo and cumulative-upkeep loops. The options are {decline} ∪ {(ours, theirs) : ours nonland and controlled by us; theirs nonland, controlled by the opponent, MV(theirs) <= MV(ours)}. MV is the definition's cmc, and 0 for a definition-less spawn or token. Each copy of Puca's is one trigger. |
| Targets illegal at resolution | Both are rechecked at resolution. If either target is gone or now fails the MV test, no exchange happens (the exchange rule: an exchange with an illegal target does not happen). |
| Exchange | Both permanents switch controllers; `gained_control_this_turn` is set on the one WE receive (CR 302.6). Not an entering. Persecutor's lock and Illusions' upkeep follow the new controller automatically. |

**Trigger order (a sound fold, disclosed, not a question).** Puca's trigger and Illusions' cumulative-upkeep
trigger are both ours, so we order them (CR 603.3b). Resolving Puca's first weakly dominates:

- If Puca's targets Illusions, resolving it first means the cumulative trigger cannot sacrifice what we no
  longer control, so no payment is needed (a player can sacrifice only a permanent they control).
- The other order either pays mana for the same result, or loses Illusions and makes Puca's targets illegal.
- If Puca's targets something else, the two triggers are independent.

So the engine resolves the Puca's exchanges first in both worlds.

**Search (no greedy in the window).** The decision is made at OUR upkeep, after the previous turn's plan.
Use the `BoundaryFan` (`ai/TurnSolver.cpp:127768`), following Defense of the Heart's rank-pin shape:

- New `GameState::scripted_upkeep_exchange` (int16, -1 = unpinned): a RANK per trigger ordinal into the
  option list built at the upkeep.
- Written by the crossing that fans it, and consumed and cleared by `PerformUpkeepExchange` in both worlds.
- Folded value-gated in `dominance::Build`, `BuildSimKey` and `BuildBreakpointKey` (future-determining).
- Add an `UncoveredPending` predicate and a `puca_` axis in `BoundaryFan`, plus the no-greedy census
  (`MTG_UPKEEP_EXCHANGE_STATS`; the searched-frame bucket must read 0).
- Rank 0 is the provider's `UpkeepExchangeOrder` front, which serves as the permitted playout policy beyond
  the horizon.

**Provider folds and order** (`RestrictUpkeepExchangeCandidates` / `UpkeepExchangeOrder`, DonateProvider):

- **Sound folds:**
  - Opponent-side candidates that are identical (same name, P/T, counters) fold together.
  - Among definition-less opponent spawns, keep only the Pareto front on (power, toughness). A bigger body
    we receive is never worse in the goldfish: the opponent never blocks, and a body survives more of a
    Deluge.
  - Our-side Illusions copies with the same age fold together.
- **Front order (playout policy):**
  1. If the opponent is at <= 0 and we control Persecutor: Persecutor for the best spawn (an immediate win).
  2. Else Illusions (the oldest) for the best partner.
  3. Else decline.

  Everything else stays in the searched list.

**cards.json entry (proposed):**

```json
{"name": "Puca's Mischief", "mana_cost": "{3}{U}", "types": ["Enchantment"], "subtypes": [], "keywords": [],
 "oracle_text": "At the beginning of your upkeep, you may exchange control of target nonland permanent you control and target nonland permanent an opponent controls with equal or lesser mana value. [MODELLED (upkeep_exchange_control_nonland): one trigger per copy at OUR upkeep, resolved before our cumulative-upkeep / echo obligations (controller-optimal order, a sound fold). WHICH pair (or decline) is SEARCHED at the turn crossing (BoundaryFan rank pin GameState::scripted_upkeep_exchange; the provider only orders and makes exact / Pareto folds); beyond the horizon the provider's front is the playout policy. Legal pairs: our nonland permanent and an opponent nonland permanent with mana value <= ours (a scheduled spawn or token is mana value 0); both rechecked at resolution, no exchange if either is illegal. The permanent we receive is summoning sick (CR 302.6). GOLDFISH SCOPE (disclosed): the passive opponent's only nonland permanents are scheduled spawns (none in 2 of the 10 spawn patterns) and whatever we gave it, so Puca's is sometimes a dead card here. Human play: a yes/no 'exchange?' prompt, then our permanent, then theirs.]",
 "template": "custom", "parameters": {"upkeep_exchange_control_nonland": true}}
```

**C++ changes (lockstep).**

1. Param and parsing. Deck stamp `deck_has_upkeep_exchange`.
2. `UpkeepExchangeOptions(state, controller)` in `core/SpellEffects.h`, with the provider restriction (skipped in human play and under `MTG_UNPRUNED`).
3. `PerformUpkeepExchange(state)` in `core/SpellEffects.h`:
   - Called from `GameEngine::UpkeepTail` (`core/GameEngine.cpp:~802`) BEFORE `m_ai.ResolveEchoUpkeep`.
   - Called from the rollout's upkeep in `SimulateEndAndStartNextTurn` BEFORE the echo block (`ai/TurnSolver.cpp:~91115`).
   - Same position in both worlds.
   - It reads and consumes the pin. Under human play it asks the chooser instead.
   - It exchanges via `GainControlOfPermanent` twice, using the source label "Puca's Mischief".
4. The echo ordinals are taken by battlefield order among OUR obligations at the upkeep. An exchange before the echo loop shifts which permanent ordinal k names, but the axis already fans every invert subset, so every combination stays reachable. No change is needed. Note it in a comment.
5. If the exchange gives the opponent a Persecutor while it is at <= 0, `OpponentHasLost` becomes true. The executor ends the game at turn N+1's first win check (main 1), and the rollout at its main-1 check. Same turn in both worlds.

**Viewer (2c-ter):** bucket A, three frames.

1. `free_cast` yes/no, "Puca's Mischief: exchange?". This reuses the Herald's Horn "may" shape (`g_play_free_cast_chooser`).
2. `target` via `g_play_loyalty_chooser` over our legal nonland permanents.
3. `target` via `g_play_loyalty_chooser` over the opponent's permanents that are legal for that pick.

It is asked at the real upkeep only; choosers are null in search. Manifest: `upkeep_exchange_control_nonland`
-> `free_cast` + `target`.

### 3.5 Innocent Blood: Tier 2

**Clause accounting.**

| Clause | Model |
|---|---|
| `{B}` sorcery | standard |
| "Each player sacrifices a creature of their choice." | New `spell_each_player_sacrifice_creature`. Resolved by the Fleshbag resolver, generalised to a SPELL source (no entering creature). OUR victim is SEARCHED: one cast variant per identity class of our creatures, with `chosen_x` = m_number and a `#IB` key. With no creature of ours, one unpinned cast. The opponent's victim follows the resolver's passive-opponent rule. |

**cards.json entry (proposed):**

```json
{"name": "Innocent Blood", "mana_cost": "{B}", "types": ["Sorcery"], "subtypes": [], "keywords": [],
 "oracle_text": "Each player sacrifices a creature of their choice. [MODELLED (spell_each_player_sacrifice_creature): both choices are made from one snapshot and the creatures leave simultaneously (the Fleshbag Marauder resolver). OUR victim is a SEARCHED axis (one cast per identity class of our creatures; human play: the sacrifice board click). The passive OPPONENT's victim: the resolver's rule (a token first, else its first creature) -- inert here (its only creatures are interchangeable-for-us spawns, or a Persecutor we donated). The sacrifice goes through the shared death cascade, so sacrificing our Abyssal Persecutor releases its lock at once. 2HG: the opposing team is one player in this engine, so only one opposing creature is sacrificed (disclosed, inert: no card here reads the opponent's creature count).]",
 "template": "custom", "parameters": {"spell_each_player_sacrifice_creature": true}}
```

**C++ changes (lockstep).**

1. Param and parsing.
2. `ResolveEachPlayerSacrificeCreatureEtb` (`core/SpellEffects.h:22877`):
   - Accept `entering_number = 0` plus a `source_name`. The `pinned_victim == 0` "itself" branch applies only when `entering_number != 0`.
   - Pass `source_name` to `g_play_sacrifice_chooser`; it is hard-coded "Fleshbag Marauder" today.
   - Keep Fleshbag's behaviour byte-identical.
3. **Enumeration:** mirror Fleshbag's cast variants (`ai/TurnSolver.cpp:51733`, `:9176`), the `#FB` key twin (`:92725`), and `ManaPayment.cpp:8643` if it gates on the param.
4. **Rollout:** `apply_one` spell resolution calls the resolver with `chosen_x`.
5. **Executor:** `EffectHandler::Resolve` with `entry.chosen_x`. Add the param to the `AIEngine.cpp:~11266` rider list so `chosen_x` reaches the entry.

**Viewer:** bucket A, `sacrifice` (`g_play_sacrifice_chooser`, source "Innocent Blood"). Manifest:
`spell_each_player_sacrifice_creature` -> `sacrifice`.

### 3.6 Toxic Deluge (existing): Tier 1 plus provider opt-in

The sweep is fully modelled (`pay_x_life_all_creatures_minus_x`; X searched, with a minimal-X-per-death-set
fold, `MTG_TOXIC_DELUGE_X_FOLD`). It is `goldfish_inert` and cast only when a provider opts in through
`CastsModelledInertCard`.

- **DonateProvider opts in** (Q5). Default: Deluge is offered only while we control an
  `cant_win_opponents_cant_lose` creature.
  - Its only other goldfish effects are killing opponent spawns (which costs Puca's its targets) and killing
    our own non-Persecutor creatures (stolen spawns). Both are never beneficial in this pool, so both are
    dominated by not casting.
  - The X fold picks X=6 for the Persecutor death set.
- **Payability:** `AllCreaturesMinusXLifePayable` requires life > X (X <= life - 1). Illusions' +20 makes X=6
  trivially payable. It removes Persecutor; nothing else in the deck cares.
- **Edit the cards.json bracket note** to add the Donate opt-in sentence (as Black Drain's was added). Keep
  the Cyclone ruling text.

---

## 4. Search and AI implications

### 4.1 The no-greedy rule, decision by decision

| Decision | Where decided | Searched how |
|---|---|---|
| Donate target (permanent, player) | main phase | cast variants (`enchant_target`, `player_target` fixed to opponent autonomously) |
| Innocent Blood own victim | main phase | cast variants (`chosen_x`) |
| Toxic Deluge X | main phase | existing X variants |
| Illusions pay/decline at OUR upkeep | the turn before (pin) | **echo axis** (`Plan::echo_choice`), fanned in every searched enumeration and at the crossing (`BoundaryFan`) |
| Puca's pair / decline | crossing into our upkeep | **new `BoundaryFan` axis** (rank pin) |
| Trigger order Puca's vs cumulative upkeep | rules | sound dominance fold (Puca's first) |
| Opponent pays cumulative upkeep? | opponent's upkeep | the opponent's choice: passive model, Q1 (not our decision; not searched) |

**Do not** route Illusions through Varchild's `PaysCumulativeUpkeep`. That is a provider pick at the upkeep,
which would be a greedy pick inside the search window. Varchild's keeps it under the 2026-09-30 USER note,
but it gives a new mana-cost obligation no basis. The echo axis already solves this exact shape (Draco is the
repeating precedent).

### 4.2 Why the echo axis is the right home for the Illusions upkeep

The right pay/decline answer depends on the turn the upkeep opens: its draw, the land drop, and whether
Donate is castable after paying. The provider's upkeep-time judgement cannot see any of that.
`docs/design/searched-echo.md` documents the Goblins worse cases this fixed. The axis is default ON. It
pins per obligation ordinal, folds into keys, and already handles repeating obligations
(`upkeep_domain_repeat`).

The provider's `PayEchoToKeep` default (pay any non-self-replacing permanent) is correct as the front answer
for Illusions. No override is needed.

### 4.3 How the search sees the kills

- **Donate on Illusions at depth >= 1.** The plan's apply runs Donate. `SimulateEndAndStartNextTurn` runs the
  opponent's upkeep: Illusions is sacrificed, the opponent loses 20, `OpponentHasLost` becomes true, and
  (after the section 5 step 2 fix) the counter does not advance, so the caller returns turn N. No hook is
  needed. This only works if (a) `PerformOpponentCumulativeUpkeep` is in the rollout lambda and (b) the win
  credit is fixed.
- **Depth 0 and the projections** (the greedy playout beyond the horizon, and the lethal-exempt drops).
  `wins` is a damage-vs-life projection. Donate deals no damage, so without a hook the d0 policy would not
  rank the Donate-on-Illusions plan as a kill, and the drops may discard it. DonateProvider:
  - `HasExtraLethalModel() = true`.
  - `ExtraLethalDamage(s, casting)` = 20 x min(#Donate in casting, #Illusions on our battlefield + #Illusions
    in casting). Optimistic: it assumes each Donate hits an Illusions; execution arbitrates. In 2HG the same
    20 counts against 30.
  - `AlternateWinProjectionIgnoresCasting() = false`.
  - The Persecutor lock is handled by the engine gate in section 3.3 step 7.
- **Persecutor lines.** The kill is "attack to <= 0, then main-2 removal". It needs the second main
  (section 6) and the `wins` gate (section 3.3 step 7). With both, the main-1 subset that attacks is kept as
  lethal-exempt while a lock breaker is in hand, and the main-2 enumeration finds Donate, Blood or Deluge.
- **Puca's lines.** These go through the crossing fan at depth >= 1. Beyond the horizon, the provider's front
  (Illusions first) is the playout policy.

### 4.4 DonateProvider: hooks this design needs (Stage 4a builds the provider)

| Hook | Default for Donate |
|---|---|
| Routing signature | `cant_win_opponents_cant_lose` OR (`donate_own_permanent` AND `ltb_controller_loses_life`) |
| `RestrictDonateTargets` (NEW virtual, generic: no-op) | exact folds only (identity); lands already dropped by the options function in autonomous play |
| `RestrictUpkeepExchangeCandidates` / `UpkeepExchangeOrder` (NEW) | Pareto / identity folds; front = section 3.4 |
| `OpponentPaysCumulativeUpkeep` (NEW, generic false) | false (Q1) |
| `CastsModelledInertCard` | Toxic Deluge: true only while we control a lock creature (Q5) |
| `HasExtraLethalModel` / `ExtraLethalDamage` | section 4.3 |
| `PayEchoToKeep` | inherit generic (pay) |
| `ProvenWinlessThisTurn`, `PostCombatCannotKillOptIn` | **keep false** |
| Cast order / d0 priority (Illusions, Persecutor, cantrips) | **USER-owned (Q6)**; the generic order until the user rules |
| DomAxis | inherit `DeckProvider` defaults (AgeCounters EqualRequired) |

---

## 5. Ordered implementation plan (for the integrator)

Build with `./build.sh release -- --target mtg-test` for unit tests. Respect the 6-thread cap
(`MTG_BUILD_JOBS=6`). After each numbered step, build and run the focused tests.

1. **Win predicate and the Persecutor lock** (section 3.3, steps 1-6).
   - Add the param, `deck_has_cant_lose_lock`, `PlayerCantWin`/`PlayerCantLose`, and the `OpponentHasLost` /
     `SelfHasLost` / `OpponentLostRaw` gates.
   - Fix `AIEngine.cpp:4588` and `Combat.cpp:826`.
   - Byte-identical for every other deck (the stamp is false).
2. **Rollout credit for an opponent-turn kill** (section 2.2).
   - In `SimulateEndAndStartNextTurn`, record `const bool lost_before = OpponentHasLost(state);` before the
     opponent turn(s).
   - After them, `if (!lost_before && OpponentHasLost(state)) { state.opponent_lost_in_own_turn = true; return true; }`.
     Put this beside the `opponent_decked || won_by_effect` early return, before `AdvanceTurnCounter`.
   - In `SimulateToEndImpl`'s loop head, extend the `opponent_decked` early return to
     `opponent_decked || opponent_lost_in_own_turn`. This is a new per-game bool that is never folded
     (terminal state), reset at setup.
   - This is a PLAY CHANGE for any deck that kills in the opponent's turn: Gods' Mogis today. Gods is not in
     the suite. Run smoke and regression; if any suite deck moves, inspect it and accept.
   - Executor unchanged. It already credits N.
3. **Control change and Donate** (section 3.1): the options function, the enumeration post-pass (with
   same-plan hand targets), `#DN` keys, `ResolveDonate`, the `GainControlOfPermanent` label parameter, both
   worlds, and the human choosers.
4. **Illusions** (section 3.2):
   - `etb_self_lifegain` (verify that the enchantment cast reaches `FireOwnEtbTriggers` in both worlds).
   - `ltb_controller_loses_life` in `FireLeavesBattlefieldTriggers`.
   - The cumulative cost on the echo family (helpers, both upkeep loops, axis entry counting, `deck_has_echo`).
   - `PerformOpponentCumulativeUpkeep` in both `opponent_turn` lambdas.
5. **Innocent Blood** (section 3.5): the generalised resolver, the enumeration, both worlds, and the chooser
   label.
6. **Puca's Mischief** (section 3.4): options, `PerformUpkeepExchange` before echo in both worlds, the
   `scripted_upkeep_exchange` pin and key folds, the `BoundaryFan` axis and census, and the human frames.
7. **Second main detection** (section 6).
8. **Projection gate** (section 3.3 step 7) and the DonateProvider lethal hook (section 4.3). The provider
   skeleton may land here or in Stage 4a, but the routing must exist before any measurement.
9. **Data:**
   - cards.json entries (section 3), and the Toxic Deluge note edit.
   - `python scripts/audit_card_costs.py` (rc must be 0).
   - `python scripts/audit_card_fields.py --update`, then the offline diff.
   - The scenario harness needs two new battlefield fields in `RunScenario` (`src/main.cpp:~11148`):
     `"owner"` (default = controller) and `"age_counters"`.
10. **Viewer:** DECISIONS.md rows (Donate target x2; Illusions `echo` reuse; Puca's `free_cast` + `target` x2;
    Innocent Blood `sacrifice`) and the `audit_viewer_decisions.py` manifest entries. Then run
    `scripts/audit_viewer_decisions.py decks/Donate --no-sweep`.
11. **Validate:** unit tests and scenarios (section 7), smoke and regression per the regression skill, and a
    d8 b0 single-game check on any game that got slower.

---

## 6. Second main (2c-bis)

Persecutor is a "combat enables the play" card. Its attack takes the opponent to <= 0, and only after that
does Donate, Innocent Blood or Deluge win. Removing it in main 1 throws away the attack.

Extend `GoldFishRunner::DeckUsesSecondMain` (`runner/GoldFishRunner.cpp:59`) with a pairwise rule in the style
of Black Drain's `own_kill` block (`:~483`): return true when the mainboard holds a
`cant_win_opponents_cant_lose` card AND a lock breaker (`donate_own_permanent`,
`spell_each_player_sacrifice_creature`, or `pay_x_life_all_creatures_minus_x`). No other deck has the param,
so no other deck's main phases move.

---

## 7. Tests and scenarios to add

**Unit tests (`test/unit/test_donate_control.cpp`, doctest; pattern: `test_cumulative_upkeep.cpp`,
`test_echo_axis.cpp`, `test_black_drain_deluge.cpp`).** Every decline or negative case has a positive control
arm.

1. Persecutor lock:
   - Opponent at -3 with our Persecutor: `OpponentHasLost` is false.
   - The Persecutor sacrificed: true.
   - The Persecutor under opponent control (owner us): true.
   - Own-death: our life 0 with an opponent-controlled Persecutor: `SelfHasLost` is false. With ours: true.
2. `deck_has_cant_lose_lock` false: the predicate is byte-identical (a state with a Persecutor but an
   unstamped deck behaves as today). This documents the gate.
3. Donate resolution:
   - Control moves, owner is kept, age counters are kept, no ETB fires.
   - Then a sacrifice under the opponent puts the card into OUR graveyard.
4. Illusions LTB: sacrificed under our control, we lose 20; under the opponent's, the opponent loses 20.
   Bounce and exile routes also fire (one route each).
5. Illusions at our upkeep, executor and rollout on the same board:
   - Age goes 0 -> 1.
   - Unpinned: pays {2}.
   - Pinned invert: declines, we lose 20.
   - At age 2 the cost is {4}.
   - Unaffordable: sacrificed.
   - The two worlds agree (the `test_echo_axis.cpp` "executor reads the same pin" shape).
6. Echo axis counts Illusions:
   - A main-1 plan casting Illusions gets a cover-extended `echo_choice` plus its inverted clone.
   - A board with Illusions already out is pending every turn (it repeats).
7. Opponent upkeep:
   - Donated Illusions with opponent life 20: after `SimulateEndAndStartNextTurn` the opponent is at 0,
     `OpponentHasLost`, and **`turn_number` unchanged**.
   - The executor's `RunTurn` plus `CheckWinCondition` gives the same turn.
   - The default provider does not pay; a test provider that pays keeps the permanent and age becomes 2.
8. Win-credit fix: `CrossEndsThisTurn` is true for the donated-Illusions board. Add a Mogis regression case
   (the opponent with no creature takes the 2 damage at 2 life: credited this turn in both worlds).
9. Puca's exchange:
   - Our Illusions (MV 4) for a 2/2 spawn (MV 0): exchanged, our new 2/2 is `gained_control_this_turn`.
   - With no opponent nonland permanent: no options, no-op.
   - MV check: our MV-0 spawn cannot take an opponent MV-4 permanent.
   - Puca's resolves before the echo loop: no payment is made for the exchanged Illusions, and no sacrifice.
   - Pin rank k picks option k. The unpinned front follows the provider.
10. Puca's giving away Persecutor with the opponent at -2: the opponent has lost at that upkeep.
11. Innocent Blood:
    - We control Persecutor plus a stolen 1/1. Pin = the 1/1 keeps Persecutor; pin = Persecutor releases the
      lock.
    - The opponent loses a creature.
    - Fleshbag's existing test still passes (resolver generalisation is byte-identical).
12. Toxic Deluge X=6 kills our Persecutor and the lock releases. The DonateProvider opt-in gate offers Deluge
    only with a Persecutor in play.
13. Projection:
    - With Persecutor ours and no lock breaker in hand, a damage-lethal subset has `wins` = false.
    - With Donate in hand: true.
    - `ExtraLethalDamage` with Donate in casting and Illusions out: 20.
14. `DeckUsesSecondMain` is true for the Donate list and unchanged for a list with Persecutor but no breaker.

**Scenarios (`test/scenarios/donate_*.json`, executor end to end; needs the `owner` and `age_counters`
harness fields).**

- `donate_illusions_t5_pay_then_donate.json`: Illusions in play (age 0), 5 lands, Donate in hand, opponent
  20. Expect win T5: pay {2}, Donate, opponent upkeep -20. This guards the pay-then-Donate line and the
  rollout credit.
- `donate_illusions_same_turn_7_mana.json`: Illusions and Donate in hand, 7 lands. Expect win this turn.
  Guards the same-plan hand target.
- `donate_persecutor_attack_then_main2_donate.json`: Persecutor ready, opponent 6, Donate in hand, 3 lands.
  Expect win this turn: the attack reaches 0 and the main-2 Donate releases the lock. Guards the second main
  and the human-play break fix.
- `donate_persecutor_innocent_blood.json`: the same with Innocent Blood (1 land).
- `donate_persecutor_deluge_x6.json`: the same with Toxic Deluge (3 lands, life 20).
- `donate_persecutor_no_breaker_no_win.json`: Persecutor, opponent 6, no breaker. `expect_no_win` this turn
  (the opponent is at 0 and alive). Guards the lock.
- `donate_puca_exchange_illusions.json`: Puca's and Illusions on our side, one opponent 1/1 spawn, turn N
  board. Expect win at turn N+1 (exchange at the upkeep, opponent upkeep -20). Guards the BoundaryFan axis
  and the rollout credit.
- `donate_illusions_decline_kills_us.json`: own_death_live, our life 15, Illusions with age 1, no mana to pay
  {4}, and no other line. Expect that the engine never declines into death when payment is possible. Add a
  paired fixture where payment is impossible: expect loss of the game (or `expect_no_win`). Guards the LTB
  self-loss and own death.

---

## 8. Viewer decisions summary (2c-ter)

| Card | Choice | Bucket | Decision type / chooser | Call site |
|---|---|---|---|---|
| Donate | target player | A | `target` players-only (`g_play_target_chooser`, default opponent) | `apply_one` (shared) |
| Donate | target permanent we control | A | `target` (`g_play_loyalty_chooser`, all our permanents incl. lands) | `apply_one` |
| Illusions | pay / decline cumulative upkeep (ours) | A | `echo` (`SetExternalEchoChooser`), prompt text extended | `AIEngine::ResolveEchoUpkeep` |
| Puca's | may exchange | A | `free_cast` yes/no (Herald's Horn shape) | `PerformUpkeepExchange` (shared upkeep) |
| Puca's | our permanent, their permanent | A | `target` x2 (`g_play_loyalty_chooser`) | same |
| Innocent Blood | our victim | A | `sacrifice` (`g_play_sacrifice_chooser`, source "Innocent Blood") | the generalised resolver |
| Persecutor, Deluge | (none new; Deluge X is the existing main_phase variants) | -- | -- | -- |

No bucket B (new decision type) is needed. 5h must still drive each through the real protocol, because the
classic failure is a chooser wired only to the autonomous path.

---

## 9. Questions for the USER (PROVISIONAL defaults in force)

- **Q1: Does the passive opponent pay cumulative upkeep on a donated Illusions?**
  - **Default: NO.** The passive opponent takes no optional actions and never activates mana abilities, so
    Illusions is sacrificed at its first upkeep and it loses 20.
  - Why it matters: this is the deck's main kill. Paying would delay it by a turn or more.
  - Tension with precedent: where the engine already asks the opponent to choose, it chooses
    *adversarially*. Mogis: "the passive opponent chooses to sacrifice" instead of taking 2. Consuming Vapors:
    its lowest-toughness creature. Browbeat: by its life.
  - Alternative ("pays when it can"): pay iff its untapped land count >= 2 x age. Its lands are never tapped,
    and in 2HG it uses both heads' lands. It is deterministic and adds no branching. It lives entirely in the
    one new hook, `OpponentPaysCumulativeUpkeep`.
  - Recommendation: the brief's default for the goldfish baseline, stated as an optimistic bound. Your call.
- **Q2: Which turn is credited when the opponent loses in its own upkeep after our turn N?**
  - **Default: OUR turn N.** This is the executor's existing convention: Mogis, the 2026-09-02 deck-out
    ruling, Maze's End's off-main win.
  - Recommendation: keep it, and fix the rollout so it agrees (section 5 step 2; today the rollout credits
    N+1). That fix is a correctness fix, not a lever.
- **Q3: Persecutor semantics.**
  - **Default:** an opponent at <= 0 does not lose while we control Persecutor. It loses at the first
    state-based check after Persecutor leaves our control (Donate, Blood, Deluge, a Puca's exchange), on that
    turn. An opponent-controlled Persecutor stops OUR loss.
  - A deck-out during the lock is consumed and never loses later (CR 704.5b). That is inert here.
- **Q4: Puca's Mischief in the goldfish.** The only opponent nonland permanents are scheduled spawns (none in
  2 of 10 patterns, and none until they arrive) and what we gave it. A real opponent usually has a target by
  turn 4-5.
  - **Default:** accept the existing spawn schedule as-is and disclose it.
  - Raise it if you want Puca's measured against a richer opponent board. That would need a model change,
    such as a pseudo-permanent.
- **Q5: Toxic Deluge in this deck.**
  - **Default:** DonateProvider opts it in only while we control a Persecutor, so X is searched (fold to
    X=6). Its only other goldfish effect is killing spawns or stolen bodies, which never helps here.
  - Asking because Deluge is `goldfish_inert` by your 2026-10-27 Cyclone ruling, and each deck's opt-in has
    been yours (Black Drain 2026-12-04).
- **Q6: Cast order and d0 priority for DonateProvider** (USER-owned per CLAUDE.md).
  - Examples of what it covers: Illusions before Persecutor? Hold Donate until Illusions? Cantrips first?
  - **Default:** the generic order plus the section 4.3 lethal projection, until you give an order.

**Not questions (rules or sound folds; disclosed in 6a):**

- Puca's resolves before cumulative upkeep.
- "Target ourselves" with Donate is folded away in autonomous play.
- Lands are dropped from Donate's autonomous targets.
- Spawn Pareto fold for Puca's.
- Innocent Blood's opponent victim rule (inert); 2HG single opposing sacrifice (inert).
- Flying and trample are inert.
- The un-modelled age counter that our cumulative-upkeep trigger would add to an Illusions already exchanged
  away (inert under Q1's default).

---

## 10. Engine gaps found (summary)

1. No upkeep processing for permanents the OPPONENT controls. Needed for a donated or exchanged Illusions
   (section 3.2 step 5).
2. **Rollout credits an opponent-turn life kill one turn late** (pre-existing; affects Mogis today). Section
   2.2, fix in section 5 step 2.
3. No "can't win / can't lose" concept. The single predicate `OpponentHasLost` plus its won-lock twin is the
   place to add it (section 3.3). `ai/AIEngine.cpp:4588` (human-play break) and `ai/Combat.cpp:826` open-code
   `life <= 0` and must use the predicate.
4. `GainControlOfPermanent` is Kiora-specific in its event text, and sets sickness for a non-active
   controller.
5. No cumulative upkeep with a MANA cost. The echo family is the home; Varchild's provider pick is the wrong
   shape for it.
6. No LTB life loss for the controller.
7. `ResolveEachPlayerSacrificeCreatureEtb` assumes a creature source (label, self pin).
8. No upkeep exchange of control, and no `BoundaryFan` axis for it.
9. `DeckUsesSecondMain` does not know "attack, then remove our own lock creature".
10. Damage-based `wins` projections over-claim under the lock. Nothing projects a non-damage Donate kill
    without the provider hook.
11. The scenario harness cannot set `owner` or `age_counters`.
