# Wild Pair research: the cards that touch the opponent's board

Cards: Hunted Horror, Ashen Rider, Serra's Emissary, Iona, Shield of Emeria.
Tree read: `.claude/worktrees/wildpair-20261225-claude` at 14d7dac3d. Read-only research: nothing was built or run.
Oracle text comes from `research/oracle.txt` only. Every line reference below is in that worktree.

## 0. The opponent-creature model (what the engine does now)

**Opponent creatures never block, and they never attack.**
- There is no blocker path in combat at all. `src/ai/Combat.cpp:261` says "Against a passive, never-blocking opponent the collapse is exact"; `:288` says "nothing blocks, so nothing dies". No declare-blockers or blocker-assignment code exists anywhere in `src/`. The one "blocker" field, `Permanent.h:541 ring_blocker_sacrifice_pending`, is inert.
- Card notes already in the tree confirm it: Taunting Elf (`cards.json:6618`, USER-approved "the lure clause is inert -- the goldfish opponent never blocks"), Forbidden Orchard (`cards.json:2994`, "The passive opponent does not block"), Atsushi (`:7460`) and Hunted Phantasm (`:4582`). The `Keyword` enum comments say the same (`src/core/Card.h:66-95`: Rampage, Regenerate and Umbra armor are inert because "it never blocks").
- **No flag, parameter or mode adds blocks.** I found no blocker or chump-block model in this tree. A "control-mode / 1v1 duel" exists on other branches (`feature/control-mode`), but there are no `control_mode` symbols here.
- So "a core board-state effect -- opponent blockers" in analyze-deck describes the Orchard Spirits as real opponent **creatures**. It does not mean they block. They do act as targets, as watcher fodder (Suture Priest, Massacre Wurm, Defense of the Heart) and as free-turn lock breakers.

**Where opponent creatures come from.**
1. **Scheduled spawns:** `GoldFishRunner::PopulateOpponentSpawns` (`src/runner/GoldFishRunner.cpp:1094-1124`) uses a 10-game cycle keyed on gi%10. Indices 0 and 1 are empty; the others are vanilla bodies at turns 1-3, P/T 1/1 to 6/6. The comment says "they never attack or block -- their purpose is to provide targets". `GameState.h:65-72` holds `OpponentSpawn{turn,power,toughness}`; `GameState.h:1683-1687` holds the `opponent_spawns` pointer; the spawn ids start at `GameState.h:548` (`kFirstOppSpawnNumber = 500000`). A spawn counts as a TOKEN for exile and bounce purposes (`SpellEffects.h:26427-26430`).
2. **Gift tokens:** three parameters exist:
   - `etb_opp_creates_tokens` (Hunted Phantasm). Declared at `CardDatabase.h:2737-2746` and applied at `SpellEffects.h:17613-17621` inside the shared enter cascade, so both worlds run it.
   - `taps_spawn_opp_token` (Forbidden Orchard).
   - `cumulative_upkeep_opp_token` (Varchild).

   The tokens are real permanents with `controller_index = 1`, created through `CreateToken`. That function is the single place every token is made (`SpellEffects.h:13150-13175`).
3. **Spawn land requirement:** a spawn appears only while the opponent controls a land, and only when the deck's lock trait is armed (`core/FreeTurns.h:62-90`, `SpawnNeedsLand`/`SpawnMayAppear`).

**The opponent never casts anything.**
- `core/OpponentDeck.h:12-16`: "The opponent stays passive". `:352`: "a passive opponent that never casts".
- `GameState.h:1301`: "The opponent never casts".
- Brutal Cathar's note (`cards.json:13056`) relies on "the opponent cast 0 spells (always, in a goldfish)".
- The opponent DOES draw, play its leftmost land each turn (`opponent_plays_lands`, `GameState.h:633-635`) and discard in cleanup.

**2HG (Two-Headed Giant).**
- `players[1]` is head 1. Head 2 has zones only (`opponent2_hand/library/graveyard`, `GameState.h:494-502`) and "only develops lands".
- The battlefield is shared. A head owns a permanent by its card-number band (`OpponentDeck.h:220 HeadControls`).
- Creatures are counted on the shared board (`FreeTurns.h:117-129`). Lands are counted per head (`FreeTurns.h:101-111`).
- So which head receives a creature is not observed anywhere.

**Free turns (`core/FreeTurns.h`).** `MTG_FREE_TURNS` is on by default.
- At the end of an opponent turn, the opponent is locked when, for every head, (that head has no land OR its hand holds no nonland card) AND **no creature is on the opposing side** (`NoOpposingCreature`, `FreeTurns.h:117-129`).
- **Opponent creatures therefore matter to the lock:** each one blocks it. That includes a spawn due next turn.
- Everything is gated on `deck_has_free_turn = FreeTurnsOn() && DeckMayLockOpponent(deck)` (`GoldFishRunner.cpp:1580`).
- `DeckMayLockOpponent` (`GoldFishRunner.cpp:739-790`) lists, as IN by USER ruling 2026-11-22, the **single-target land removals**: Acidic Slime, Fulminator Mage, Kiora ch. III and Ulamog's `cast_trigger_destroy_target_permanents`. The USER's words, quoted in that comment: "the turns where the opponent can play a land would still not be free".
- **Ashen Rider is a single-target land removal, so its new parameter must join that list.** If it is missing, the trait is incomplete. The comment at `:763-765` describes the consequence: "a deck this misses still receives the credit in play; only the search's turn-edge prunes stay armed for it", and the batch reports any free turn such a deck gets with trait=0 as a hole in the list.
- Arming the trait also arms the opening-hand hurdles and the spawn land requirement for Wild Pair. That is the intended model, not a side effect.

**Other readers of opponent creatures.**
- The learned mid-game evaluator has a feature `MidGameFeature::OppCreatures` (`src/ai/KeepModel.h:387,477`). The Centaurs are visible to a value leaf or keep model.
- Enter watchers (`FireCreatureEnterWatchers`) see creatures entering on either side, but no card in this list watches opponent creatures.

## 1. Hunted Horror

Oracle text: {B}{B} Creature — Horror 7/7, Trample. "When this creature enters, target opponent creates two 3/3 green Centaur creature tokens with protection from black."

**Tier: 2.** The opponent-token machinery exists. The token's colour and keywords are dropped today, and protection from a colour has no representation yet.

**"Target opponent" is not a player choice.**
- The USER's target-player rule ("allow either and heuristically prune the target to be yourself") covers "target PLAYER". "Target opponent" cannot legally be us.
- With one opponent there is nothing to choose. In 2HG there are two heads, but which head controls the creatures is never observed (see 0. 2HG), so the choice is a sound identity fold.
- Precedent is Hunted Phantasm's note, "Single opponent -> 'target opponent' is no choice." (`cards.json:4582`).

**What the Centaurs affect in this list:**
1. **The free-turn lock.** Two Centaurs make `NoOpposingCreature` false for as long as they live. Nothing in this list can remove them: Ashen Rider is black, so it cannot target them, and there is no sweeper. So **once Hunted Horror resolves, no free turn can come for the rest of the game.** The trait is armed only through Ashen Rider (section 2). A lock is practically unreachable here anyway, since the Rider exiles one land per trigger and the opponent drops a land every turn.
2. **Ashen Rider's legal targets.** They are not legal targets: protection from black stops targeting by black sources (CR 702.16b). Ashen Rider is {W}{W}{B}{B}, white AND black. That leaves the Rider to choose among lands, spawns and our own permanents.
3. **The OppCreatures feature** of any learned evaluator.
4. **Wild Pair: no trigger.** Wild Pair says "if you cast it from your hand", and tokens are not cast. Worth a unit check when Wild Pair is implemented.
5. **Rhonas can target them** ("another target creature"); that is never useful. Gisela doubling damage to them is unreachable because nothing damages them.

**Inert clauses (bracket notes):**
- **Trample:** no blocks.
- **Protection from black against BLOCKING and DAMAGE:** if blocks existed, a pro-black Centaur could block Hunted Horror. The Horror's damage to it would be prevented, but trample still requires lethal damage (3) to be assigned to it before the rest tramples over (CR 702.19c; protection prevents damage but does not change the lethal-assignment rule, 702.16e). There are no blocks, so this never arises.
- **Pro-black's targeting half IS live** (point 2 above) and must be modelled.

**Draft cards.json entry** (template "custom", as for Hunted Phantasm):
```json
  {
   "name": "Hunted Horror",
   "mana_cost": "{B}{B}",
   "types": [
    "Creature"
   ],
   "subtypes": [
    "Horror"
   ],
   "keywords": [
    "Trample"
   ],
   "power": 7,
   "toughness": 7,
   "oracle_text": "Trample\nWhen this creature enters, target opponent creates two 3/3 green Centaur creature tokens with protection from black. [The ETB gift is etb_opp_creates_tokens 2 (the Hunted Phantasm shape): two real 3/3 green Centaur opponent tokens through the shared enter cascade (both worlds, every entry route -- cast or Wild Pair put). 'Target opponent' is no choice: one opponent; in 2HG the two heads share the opposing board and no reader observes which head controls a creature (identity fold). PROTECTION FROM BLACK: its TARGETING half is modelled -- a black source cannot target a Centaur, so Ashen Rider (white AND black) can never exile one; its BLOCKING / DAMAGE half is inert, because the goldfish opponent never blocks (Combat.cpp has no blocker path). The Centaurs are opposing creatures, so while they live the free-turn lock cannot hold (FreeTurns.h NoOpposingCreature), and nothing in this list can remove them. They are tokens, not cast, so they never trigger Wild Pair. Trample is inert (no blockers).]",
   "template": "custom",
   "parameters": {
    "etb_opp_creates_tokens": 2,
    "etb_created_token_power": 3,
    "etb_created_token_toughness": 3,
    "etb_created_token_subtypes": [
     "Centaur"
    ],
    "created_token_color": "G",
    "etb_created_token_keywords": [
     "Protection from black"
    ]
   }
  }
```

**C++ changes (both worlds; every site involved is shared):**
- `SpellEffects.h:17617-17621` (FireOwnEtbTriggersBody step 1b): pass `p.created_token_color` and `p.etb_created_token_keywords` to `CreateToken`. Today both are dropped. Hunted Phantasm sets neither, so it stays byte-identical. Better still, make one bulk `CreateTokens(n, ...)` event if one exists (`SpellEffects.h:1291` forward declaration).
- `SpellEffects.h:13071-13087` (the keyword parse in `BuildTokenProto`): accept `"Protection from <colour>"` and set a new `Card::m_protection_color_mask` (uint8, colour bits as in `Card.h:676 HasColor`). Put the field in existing padding if possible; `sizeof` is watched.
- **The fold keys must see the mask.** The TT and fold keys hash `m_name_hash` (comment at `SpellEffects.h:13068-13070`), and the generated name is "3/3 Centaur Token". Another 3/3 Centaur without protection would collide with it. No such card is in this list, but either mix the mask into the generated name (e.g. a " (pro-B)" suffix) or fold it in `LandfallTargetFoldKey` / dominance. The name suffix is the smallest change.
- **New helper `PermanentProtectedFromSource(const Permanent&, const Card& source)`.** It returns true when `card.m_protection_color_mask & source.m_color_mask`. Ashen Rider's legality check reads it (section 2). Serra's Emissary's type protection reads the same helper with a card-type rule (section 3). Shriekmaw-style black removal in other decks should adopt it too; that is not required now.

**Viewer decisions:** none. Same as Hunted Phantasm.
**Deferrals:** none needed. The blocking and damage half of protection, and trample, are bracket-noted as inert.

## 2. Ashen Rider

Oracle text: {4}{W}{W}{B}{B} Creature — Archon 5/5, Flying. "When this creature enters or dies, exile target permanent."

**Tier: 2-3.** Most of the machinery exists. The new parts: a trigger that fires on entering or dying (not on cast), lands as legal targets, colour protection, and a per-instance searched rank.

**Legal targets (CR 115.1; mandatory, CR 603.3d):** every permanent on either side, including lands and including Ashen Rider itself on the ETB (there is no "another"). Excluded:
- shroud (Sterling Grove's grant on our OTHER enchantments, i.e. Wild Pair under Sterling Grove; `PermanentHasShroud`);
- the opponent's hexproof;
- `protection_from_everything`;
- **pro-black permanents** (the Centaurs): the Rider is black. On the dies trigger the source is the card in the graveyard, and its last known information is still black.

If nothing is legal the trigger is removed. That cannot happen in practice: the opponent has lands from its first turn on, and our own lands are always there.

**What a choice of target changes in goldfish:**
- **An opponent land:** it reduces that head's land count, which matters ONLY to the free-turn lock (`HeadLocked`) and the spawn land requirement. Both are armed by the trait Ashen Rider itself adds. A real lock needs every land on every head gone after the opponent's land drop, so it is near-unreachable, but it is not zero. The land **name** matters only to the SIRE_FAIR / annihilator castability checks, and this list has neither card.
- **An opponent spawn** (a token, so it ceases to exist): it removes a lock-breaker; otherwise inert.
- **An opponent Orchard-type token:** none in this list. **A Centaur:** illegal.
- **Our own permanent:** almost always a loss. No own-side upside exists in this 60 that I can find. Exiling our Dreadnought before its sacrifice trigger resolves just loses the 12/12. Exiling a storage land or Lotus Bloom loses mana.

**The choice is searched; the provider only orders it.** The provider comment at `DecisionProvider.h:1401-1416` is explicit: "opponent-first is NOT a provable dominance". So this is searched, with the provider ORDERING the classes. Restricting to opponent targets would be a lossy provider prune: default OFF and a USER decision, with precedent in Keep Mana's `CastTriggerTargetFixedPick` (`DecisionProvider.h:1418-1427`). The sound fold is the existing identity-class fold `CastTriggerTargetFoldKey` (`SpellEffects.h:24975-24985`). Two identical opponent Forests are one option; a Forest and a Mountain stay separate, since only the castability checks could tell them apart and those are absent here. I considered a stronger "every opponent land is the same" fold and rejected it as a general engine fold because it is unsound when Sire or annihilator is present. A provider could do it for this list with a comment justifying it.

**Existing machinery to reuse.** There is no generic "exile target permanent" on ETB or death. The closest pieces:
- **Ulamog's cast trigger, `cast_trigger_exile_target_permanents` / `_destroy_`** (`SpellEffects.h:24861-25260`):
  - legality: `CastTriggerPermanentTargetLegal` (`:24988`);
  - classes and order: `CastTriggerTargetClasses` (`:25016`) plus `DecisionProvider::CastTriggerTargetOrder`;
  - chooser: `ChooseCastTriggerTargets` (`:25118`), which takes `rank_override`;
  - resolution: `ResolveCastTriggerTargets` (`:25216`), which already has an EXILE branch (tokens cease to exist, LTB triggers fire, not a graveyard);
  - search side: the searched rank `Plan::cast_trigger_target_choice` (`TurnSolver.h:2138`) and `ScriptedCastTriggerTarget`, a whole-turn pin keyed on TurnSeq, with a **per-instance digit tuple** (`UntapPumpRankDigit`/`CastTargetTriggerRankFor`, `SpellEffects.h:24927-24966`; Raggadragga I4c, the axis at `TurnSolver.cpp:7059+`);
  - human play: the board-click `target` decision (`g_play_loyalty_chooser`), with forced picks not prompted.
- **Oblivion Ring, `etb_exile_nonland_until_leaves`** (`SpellEffects.h:26249-26440`; `EtbExileNonlandLegal` at `:26315`; TurnSolver post-pass at `:64789-64905`, which pins "OR<n>" on `tutor_target`). This is the shape of a mandatory ETB exile, but it covers nonland targets only and is linked until-leaves exile. Its search variants are emitted ONLY for `CastFromHand`. A put entry, such as **Wild Pair**, gets the unpinned `EtbExileNonlandTargetPick` (`DecisionProvider.h:5333-5338`), which is a provider pick inside the search window. **For Ashen Rider that is the wrong shape:** the Rider enters through Wild Pair puts (P+T 10, from Rhonas, Gisela, Arbiter or the other Rider) and dies through Dreadnought's sacrifice. Neither of those paths has a cast action to pin.

**Smallest faithful design:** reuse the CAST-TRIGGER targeting stack with a per-instance rank.
- **cards.json params:** `etb_exile_target_permanent: 1` and `dies_exile_target_permanent: 1` (counts, matching the `cast_trigger_exile_target_permanents` int style). Register both in the `CardDatabase.cpp` param tables (`:113-123`-style lists and `:186`/`:322`) and parse them near `:3356`.
- **Source-aware legality:** add an optional `const Card* source` to `CastTriggerPermanentTargetLegal` / `CastTriggerTargetClasses` / `ChooseCastTriggerTargets`, rejecting `PermanentProtectedFromSource(target, *source)` (section 1) and the Emissary card-type protection (section 3). Nullptr means today's behaviour, so the Ulamogs stay byte-identical.
- **ETB:** in `FireOwnEtbTriggersBody` (`SpellEffects.h:16739+`, the shared enter cascade, so both worlds and every entry route), after the entrant is on the battlefield: `nums = ChooseCastTriggerTargets(state, ctrl, 1, /*destroy=*/false, name, /*untap_pump=*/false, rank = CastTargetTriggerRankFor(state))`, then `ResolveCastTriggerTargets(state, ctrl, name, nums, false)`. Bump `cast_target_trigger_ordinal` per instance, as Raggadragga does. The goldfish has no responses, so choosing and resolving at once is lockstep-equivalent. That is the same argument the Ulamog push site uses (`EffectHandler.cpp:1693-1720`).
- **Dies:** the same call in `OnCreatureDies` (`SpellEffects.h:19598`, shared), keyed on the dead card's params. Add the param to every "has a dies trigger" gate: `SpellEffects.h:10791, 19262, 29283, 29374` (the `dies_trigger_*` predicate lists).
- **Search axis:** extend `AppendSubdecisionAxes`' cast-trigger-target axis, which is gated on `deck_has_cast_target_trigger`. Stamp that trait for the new params, then emit per-instance digits for each Ashen Rider trigger the plan can cause:
  - a cast Rider: 1;
  - a Wild Pair put whose fetch target is a Rider: 1, so the Wild Pair fetch variant must count it;
  - a Dreadnought sacrifice set that includes a Rider: 1.

  The width bound is the classes on the board plus the permanents the plan adds. This is the exact Raggadragga shape. Rank 0 is the provider's front, which is the beyond-horizon default.
- **Provider order:** use the base `CastTriggerTargetOrder` unchanged (opponent permanents smallest-power first, so lands before spawns; then our tapped lands and so on; our fatties last). The WildPair provider might rank Ashen Rider itself, a spent Lotus Bloom shell (none exists; Bloom is sacrificed) and our tapped depletion lands with 0 counters left before other own permanents. Order only.
- **Lock trait:** add `p.etb_exile_target_permanent > 0 || p.dies_exile_target_permanent > 0` to `GoldFishRunner::DeckMayLockOpponent` (`GoldFishRunner.cpp:777-786`, the USER's "single-target land removals" IN clause), and update its audit comment.
- Also add the params wherever `cast_trigger_exile_target_permanents` gates a "removes opponent permanents" list: `GoldFishRunner.cpp:1638`, `RevelationPackages.h:64`, and the `DecisionProviders.cpp:84296` cast-rank table. Audit each one.

**Viewer:** Bucket A. Reuse the board-click `target` decision (`g_play_loyalty_chooser`, the Ulamog cast-trigger target shape / O-Ring "mandatory" text) over the FULL legal set, preselected to the engine's choice. A forced pick is not prompted. It fires on the ETB (cast and put alike) and on death. Add a `audit_viewer_decisions.py` MANIFEST row mapping both params to `target`.

**Draft cards.json entry:**
```json
  {
   "name": "Ashen Rider",
   "mana_cost": "{4}{W}{W}{B}{B}",
   "types": [
    "Creature"
   ],
   "subtypes": [
    "Archon"
   ],
   "keywords": [
    "Flying"
   ],
   "power": 5,
   "toughness": 5,
   "oracle_text": "Flying\nWhen this creature enters or dies, exile target permanent. [etb_exile_target_permanent 1 + dies_exile_target_permanent 1: MANDATORY (CR 603.3d), over EVERY permanent on either side -- lands included, and this creature itself on the ETB (no 'another') -- that this black source may target: shroud (Sterling Grove's grant on our other enchantments) and protection from black (Hunted Horror's Centaurs) stop it; no legal target -> removed. Fires on every entry route (cast, Wild Pair put) and on death (reachable through Phyrexian Dreadnought's sacrifice). WHICH target is SEARCHED (per-trigger-instance rank over identity classes, the Ulamog / Raggadragga cast-trigger target axis; provider ORDER only: the opponent's permanents first). Exile: a token or an opponent spawn ceases to exist; LTB triggers fire. Goldfish payoff: exiling an opponent land only feeds the free-turn lock (single-target land removal -> the deck's lock trait, USER 2026-11-22) and the spawn land requirement; our own permanents are almost always the wrong target. Flying is inert (no blockers).]",
   "template": "vanilla_creature",
   "parameters": {
    "etb_exile_target_permanent": 1,
    "dies_exile_target_permanent": 1
   }
  }
```
(Check that `vanilla_creature` accepts these params. Otherwise use `custom`, as Hunted Phantasm does.)

**Deferrals:** none. Flying is inert and bracket-noted.

**Open questions:**
- (a) Rules check for the skill: does a "protection from creatures" grant (Emissary) stop the **dies** trigger from targeting? The source is a creature CARD in the graveyard, and its last known information is a creature. My default: treat it as a creature source (LKI), so it cannot target. This is low-impact.
- (b) Does the Wild Pair researcher's fetch variant carry the Rider's rank digit? See the cross-topic flag below.

## 3. Serra's Emissary

Oracle text: {4}{W}{W}{W} Creature — Angel 7/7, Flying. "As this creature enters, choose a card type. You and creatures you control have protection from the chosen card type." Rulings: any card type (artifact, battle, creature, enchantment, instant, kindred, land, planeswalker, sorcery); the choice is a replacement effect, not a trigger.

**Tier: 3.** Protection from a card type needs a new representation and new readers. There is no existing precedent for "choose a card type".

**Readers of each choice in this 60.** Protection covers damage, enchanting/equipping, blocking and targeting (CR 702.16). It applies against sources of the chosen type **from any controller, ours included**.

| Choice | Effect in goldfish here |
|---|---|
| **Land** | **LIVE.** Ancient Tomb's "deals 2 damage to you" comes from a land source, so it is prevented. Life matters: Griselbrand pays 7 life, Elderscale Wurm has a floor, Arbiter sets life totals. No land of ours targets our creatures, so Land has no downside. |
| **Creature** | **LIVE, and harmful.** Our creatures can't be targeted by Rhonas's "{2}{G}: another target creature gets +2/+0 and gains trample" (a creature source). Our creatures can't be Ashen Rider targets. Damage from creatures to us never happens, and "can't be blocked by creatures" is inert because nothing blocks. |
| Artifact | Inert. No artifact of ours targets, attaches or damages (Lotus Bloom and Phyrexian Dreadnought do none of these; Dreadnought's sacrifice does not target). |
| Enchantment | Inert. Wild Pair does not target, Sterling Grove's shroud grant does not target, and there are no Auras. |
| Instant / Sorcery | Inert. Enlightened Tutor does not target. |
| Planeswalker, Battle, Kindred | Inert. |

**What to search.**
- **Engine fold (sound, default ON):** the types with NO reader in this game collapse into ONE representative option. Compute it as a deck constant at `StampDeckTraits`. A type T has a reader iff the deck (main plus wishable sideboard) or the dealt opponent list holds a source of type T that damages the controller or its creatures, targets them, or attaches to them. A conservative per-param scan is enough: `tap_self_damage` lands, Manabarbs-type `land_tap_damage_each_player`, every targeting ability, every Aura or Equipment. For this 60 the menu becomes {Land, Creature, one inert type}.
- **Provider (sound dominance for this list, so default ON per the "collapse wasted search" rule, with a justifying comment):** drop the inert representative, because Land weakly dominates it. Land only adds the Tomb prevention, and nothing in this list rewards taking damage: no "whenever you're dealt damage" or life-loss payoff, and Arbiter only raises life. Order Land first. Keep Creature. It is a real alternative, even though I found no line where it wins. Pruning it would be lossy and therefore a USER decision.
- **Enumerate it like the etb_choose_color cards.** The precedents are Utopia Sprawl, Gauntlet of Power and Coldsteel Heart (`DECISIONS.md:155,251,252`): one cast variant per admitted choice, `chosen_x` = choice + 1. On a **Wild Pair put**, the fetch variant must carry the type choice. The precedent is Maze's End's "a fetch variant per colour, chosen_x = colour + 1" (`DECISIONS.md:155`). With no pin, the beyond-horizon default is the provider's front (Land).
- **Storage:** a new `Permanent::chosen_card_type` (int8, -1 = unchosen), locked as the permanent enters. Fold it into the state key and dominance, as `chosen_color` (`Permanent.h:850-856`) is. It is read through `PlayerProtectedFromType(state, player, CardType)` and `CreatureProtectedFromType(state, perm, CardType)`, which scan our battlefield for an Emissary with that choice. Gate both behind a deck constant such as `deck_has_type_protection`, so every other deck pays one bool test.

**Readers to wire (both worlds; all of these are shared helpers):**
1. **Damage to the player from a land source:** `EffectiveTapSelfDamage` (`src/core/LandAbilityLoss.h:62-72`). It is THE chokepoint "every life-deducting tap site and the pain pricing" reads (16 call sites, including the mana solver at `ManaPayment.cpp:748,757,19687,20942` and the armed path `DamageEvents.h:240,621`), so the mana solver prices Tomb as painless automatically. Return 0 when the controller has protection from lands and `!tap_is_life_payment` (a life PAYMENT is not damage; Thran Portal's case). Honour `DamageCantBePreventedNow` (`DamageEvents.h:125`). The function has no controller parameter; in goldfish the active player taps, so use `state.active_player_index`.

   **Audit the ~85 raw `tap_self_damage` reads.** Some deduct life directly, for example `SpellEffects.cpp:5859-5860`. Each life-deducting raw read must go through the chokepoint. Coordinate with whoever implements **Gisela's** "prevent half that damage, rounded up", since it is the same chokepoint and both are prevention replacements. The player chooses the order of replacements (Gisela ruling, CR 616.1). Protection prevents all of it, so the order does not matter here.
2. **Targeting legality:**
   - Ashen Rider's target set: through the `source` argument from section 2. With Creature chosen, our creatures, Emissary included, are not legal Rider targets.
   - Rhonas's pump target set: with Creature chosen, our creatures are illegal and only opponent creatures remain, which is pointless.
   - Rhonas is someone else's card; give them the helper.
3. **Blocking and damage from opponent creatures:** inert. Bracket-note it.

**Viewer:** **Bucket B (small).** There is no `choose_card_type` decision type. The closest sibling is `creature_type` (`DECISIONS.md:255`): `g_play_creature_type_chooser` takes the entering card's name, a MENU of names and the provider's index, and returns a menu index. Its writer is `WriteCreatureTypeDecisionJson` and its panel is `creatureTypePanelHtml`. Clone it as `choose_card_type`, with a menu of all nine card types from the ruling (human play gets the full menu, never the folded one) and the engine's choice preselected. Fire it from the same enter-cascade site, skipping it under `g_tap_speculating` and nulling it in `RevealLogPause`. Add a row to `DECISIONS.md` and the param mapping to `audit_viewer_decisions.py`.

**Draft cards.json entry:**
```json
  {
   "name": "Serra's Emissary",
   "mana_cost": "{4}{W}{W}{W}",
   "types": [
    "Creature"
   ],
   "subtypes": [
    "Angel"
   ],
   "keywords": [
    "Flying"
   ],
   "power": 7,
   "toughness": 7,
   "oracle_text": "Flying\nAs this creature enters, choose a card type.\nYou and creatures you control have protection from the chosen card type. [etb_choose_card_type_protection: the type is chosen AS it enters (a replacement, no stack) on every entry route and locked on the permanent. Protection is modelled for what this goldfish can observe: DAMAGE to you from a source of the type is prevented (Ancient Tomb's 2 when LAND is chosen -- through EffectiveTapSelfDamage, so the mana solver prices the Tomb as painless) and TARGETING of you / your creatures by a source of the type is illegal (Rhonas's pump and Ashen Rider's exile when CREATURE is chosen -- protection applies to your own sources too). The blocking half is inert (the goldfish opponent never blocks), as are damage from creatures and enchanting/equipping (no Aura / Equipment in this list). SEARCHED: one variant per type that some source in the game can observe, the unobservable types folded into one (sound identity fold); LAND weakly dominates the folded type here (provider prune, sound). Flying is inert.]",
   "template": "vanilla_creature",
   "parameters": {
    "etb_choose_card_type_protection": true
   }
  }
```

**Deferrals:** none required. If the USER prefers a cheaper route, the PROVISIONAL alternative is to implement only Land → Tomb prevention plus a fixed choice of Land, and bracket-note the other choices. That alternative is **lossy** (Creature becomes unfindable), so it needs a USER decision; I do not recommend it.

## 4. Iona, Shield of Emeria

Oracle text: {6}{W}{W}{W} Legendary Creature — Angel 7/7, Flying. "As Iona enters, choose a color. Your opponents can't cast spells of the chosen color."

**Tier: 1.** Everything except the body is inert.

**The restriction is inert.**
- The opponent never casts: `OpponentDeck.h:12-16,352` and `GameState.h:1301`. In 2HG, head 2 only plays lands.
- The only engine code that asks what the opponent COULD have cast is the free-turn fairness checks: `SireDeployablePermanent` and `AnnihilatorWouldKeepPermanent` (`FreeTurns.h:133+`, `OpponentDeck.h:348-360`). They are armed only by Sire of Insanity or annihilator, and this list has neither. Here, the Ashen Rider trait arms only the plain lock, which never asks about castability.
- **Cross-deck faithfulness gap (not this deck):** an Iona in a Sire or annihilator deck should make those checks treat cards of the chosen colour as uncastable. Disclose it in the note; do not build it now.
- **The colour choice is therefore an identity fold over all five colours.** No search variants.

**The viewer.**
- The precedent for an all-identity choice is Cavern of Souls: "asked only when some listed type is not an identity" (`DECISIONS.md:255`).
- The precedent for always asking is the etb_choose_color cards (Gauntlet and others), but their choices are live.
- **Default I would take: do not surface the choice.** No parameter; disclose it as a provably-inert known gap, as analyze-deck allows ("no card choice left silently heuristic-resolved except a disclosed, provably-inert known gap"). Log "Iona: the colour choice is inert (the opponent never casts)".
- The alternative is cheap (Bucket A): reuse `choose_color` (`g_play_etb_color_chooser`) for faithfulness, storing `Permanent::chosen_color`. It would need a marker parameter and an `EtbColorChoiceIsNonSource`-style guard so no mana code reads it. This is surfaced to the USER as information, not a blocking question.
- **Legend rule:** live but unreachable (one copy).

**Draft cards.json entry:**
```json
  {
   "name": "Iona, Shield of Emeria",
   "mana_cost": "{6}{W}{W}{W}",
   "types": [
    "Creature"
   ],
   "supertypes": [
    "Legendary"
   ],
   "subtypes": [
    "Angel"
   ],
   "keywords": [
    "Flying"
   ],
   "power": 7,
   "toughness": 7,
   "oracle_text": "Flying\nAs Iona enters, choose a color.\nYour opponents can't cast spells of the chosen color. [A 7/7 flying body for Wild Pair (total 14). The colour choice and the cast restriction are INERT: the passive goldfish opponent never casts a spell (core/OpponentDeck.h; 2HG's second head only plays lands), and the only engine readers of what the opponent COULD cast -- the free-turn fairness checks for Sire of Insanity and annihilator -- are not armed by any card in this list. So every colour is outcome-identical (identity fold): nothing is searched and the viewer does not ask (the Cavern of Souls rule: a choice whose every option is an identity is not asked). Not modelled for a future deck: Iona beside Sire or annihilator should make those checks treat the chosen colour as uncastable. Legend rule modelled (one copy). Flying is inert (no blockers).]",
   "template": "vanilla_creature",
   "parameters": {}
  }
```

**Deferral:** the colour-choice clause is inert and bracket-noted. Whether to surface it in the viewer is PROVISIONAL, pending the USER.

## 5. Combat and second-main relevance (2c-bis)

- None of the four has a combat trigger. Flying (Rider, Emissary, Iona) is inert because nothing blocks; the Centaurs have no reach, but that never matters. Trample (Horror) is inert.
- **But all four are power >= 4, so they DO feed combat through Rhonas.** "Rhonas can't attack or block unless you control another creature with power 4 or greater" (oracle.txt). Casting any of them in **main 1** lets an already-unsick Rhonas attack this turn, for 5 deathtouch damage. The main-phase classifier (`deck_feeds_combat`, `GameState.h:1688-1693`) must see Rhonas's enabler condition. Flag this to the Rhonas / 2c-bis researcher: Rhonas's attack restriction makes every power-4+ creature a main-1 candidate.
- Emissary with Creature chosen: "can't be blocked by creatures" is inert.

## 6. Cross-topic flags

1. **Wild Pair put path (the Wild Pair researcher).**
   - The Oblivion Ring post-pass searches only `CastFromHand` (`TurnSolver.cpp:64817-64822`). Put entries fall back to the provider pick inside the search window. That is a no-greedy hazard for every put of a choice-bearing creature.
   - Recommended: the Wild Pair fetch variant carries the entrant's sub-choice:
     - Emissary: `chosen_x` = type + 1, the Maze's End fetch-variant precedent (`DECISIONS.md:155`);
     - Ashen Rider: a per-instance cast-trigger-rank digit;
     - Iona: none (inert).
   - Wild Pair must not trigger on tokens (Hunted Horror's Centaurs are not cast) or on puts. This is a unit-test item.
2. **Phyrexian Dreadnought (its researcher):** the sacrifice set can include Ashen Rider (power 5). Its dies trigger then needs a rank digit, and the Dreadnought sacrifice-set axis should count it.
3. **Gisela (its researcher):** the same damage-prevention chokepoint (`EffectiveTapSelfDamage`) is involved; coordinate. Gisela's "double damage to permanents an opponent controls" never applies to the Centaurs, since nothing damages them.
4. **Rhonas (its researcher):**
   - The pump's target legality must read the Emissary card-type protection helper.
   - The power-4 enabler feeds the 2c-bis classifier (section 5).
5. **The free-turn trait:** adding Ashen Rider arms the hurdles and the spawn land requirement for Wild Pair (USER 2026-11-22 rule). Any regression or suite baseline for this deck must be taken with the trait in place.

## 7. Missing infrastructure: the smallest faithful design, by file

| File | Change | Cards |
|---|---|---|
| `src/core/Card.h` | `uint8_t m_protection_color_mask` (in padding) | Horror |
| `src/core/SpellEffects.h` `BuildTokenProto` (~13071) | parse "Protection from <colour>"; give the generated name a distinguishing suffix | Horror |
| `src/core/SpellEffects.h` ~17617 | pass `created_token_color` and `etb_created_token_keywords` to the gift tokens | Horror |
| `src/core/SpellEffects.h` (new helper near 24988) | `PermanentProtectedFromSource(target, source)`; optional `source` on `CastTriggerPermanentTargetLegal` / `CastTriggerTargetClasses` / `ChooseCastTriggerTargets` | Horror, Rider, Emissary |
| `src/cards/CardDatabase.{h,cpp}` | `etb_exile_target_permanent`, `dies_exile_target_permanent`, `etb_choose_card_type_protection` (declare, parse, add to the param tables) | Rider, Emissary |
| `src/core/SpellEffects.h` `FireOwnEtbTriggersBody` | the Rider ETB (choose and resolve with a rank digit); lock the Emissary type choice (`chosen_x` pin, else the provider front) | Rider, Emissary |
| `src/core/SpellEffects.h` `OnCreatureDies` (19598) plus the dies-gates (10791, 19262, 29283, 29374) | the Rider dies trigger | Rider |
| `src/ai/TurnSolver.cpp` `AppendSubdecisionAxes` cast-trigger axis (~7059) | per-instance digits for Rider triggers (cast, Wild Pair put, Dreadnought sacrifice); an Emissary type variant per admitted type (cast and Wild Pair fetch) | Rider, Emissary |
| `src/core/Permanent.h` | `int8_t chosen_card_type`, folded into the state key and dominance | Emissary |
| `src/core/LandAbilityLoss.h` `EffectiveTapSelfDamage`, plus an audit of the raw `tap_self_damage` life deductions | prevent land-source damage to a player protected from lands | Emissary |
| `src/core/GameState.h` plus `StampDeckTraits` | `deck_has_type_protection`; `deck_has_cast_target_trigger` also set by the Rider params; a per-type "observable" mask for the fold | Emissary, Rider |
| `src/runner/GoldFishRunner.cpp` `DeckMayLockOpponent` (777-786) | add the Rider params (single-target land removal) | Rider |
| `src/ai/DecisionProvider(s)` | WildPair provider: Emissary menu order Land > Creature (drop the inert representative, a sound dominance with a comment); Rider: base `CastTriggerTargetOrder` | Rider, Emissary |
| `src/main.cpp` / `tools/play` / `tools/play/DECISIONS.md` / `scripts/audit_viewer_decisions.py` | new `choose_card_type` decision (clone of `creature_type`); manifest rows for the Rider (`target`) and the Emissary | Rider, Emissary |

Unit tests to write:
- the Centaurs are created green, pro-black and under controller 1, and do not trigger Wild Pair;
- the Rider cannot target a Centaur, can target an opponent land or itself, and fires on death;
- with Emissary on Land, the Tomb tap costs 0 life and the mana solver treats it as painless;
- with Emissary on Creature, the Rhonas pump and the Rider cannot target our creatures;
- with Iona in play, nothing changes.
