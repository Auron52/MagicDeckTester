# Confusion -- main-deck engine research (agent C): tiers, shared cores, engine fixes, USER questions, how it wins

Scope: the six main-deck cards **Confusion in the Ranks, Glitterfang, Norin the Wary, Genesis Chamber, Fleeting Effigy,
Reinforced Ronin** (one JSON draft each in this directory). Code was read on `wip/ctl-premerge` at e869c4072. Oracle text and
rulings come from Scryfall. Agent D's sideboard drafts and `README-D.md` sit beside these. D's CF-SB-1 (the side zone is Karn's
wish toolbox) and E1 (token creation must run the enter cascade) apply here too and are not repeated. Already in cards.json or
on premerge (other agents): Mycosynth Lattice, Karn the Great Creator, Utopia Sprawl, Wild Growth, Enlightened Tutor, Ranger of
Eos, Cultivate, the lands, Pithing Needle, Ratchet Bomb, Ancient Den.

## 1. Tiers

| Card | Tier | Mechanic(s) | Draft |
|---|---|---|---|
| Confusion in the Ranks | **3** | Any-side "artifact/creature/enchantment enters" watcher (itself included; artifact LANDS via the land-drop routes); NEW `ExchangeControl` primitive; the ENTRANT's controller chooses; searched target pins; explicit trigger order; the DUEL CONTROL-CHANGE CORE | confusion-in-the-ranks.json |
| Norin the Wary | **3** | Any-player cast trigger (Eidolon shape) + NEW any-creature attack watcher; NEW delayed return from exile "at the beginning of the next end step" under its OWNER's control (a new object: ETB watchers, legend rule) | norin-the-wary.json |
| Genesis Chamber | 2 | New clause in the any-side creature-enters cascade (nontoken entrant, intervening-if untapped, token for the entrant's controller); NEW ARTIFACT TOKEN CORE (token prototypes are creature-only today) | genesis-chamber.json |
| Glitterfang | 2 | NEW END-STEP SELF-BOUNCE CORE `endstep_return_self_to_hand "each"` (the Hellspark sweep shape, to the OWNER's hand) | glitterfang.json |
| Fleeting Effigy | 1 + core | `"controller"` form of the bounce core + existing firebreathing `{2}{R}` / +2 | fleeting-effigy.json |
| Reinforced Ronin | 2 | `"controller"` bounce + channel as cycling machinery (`cycling_cost {1}{R}` + NEW `cycling_is_channel`, excluded from cycle watchers / reducers / Cyclone); an artifact creature | reinforced-ronin.json |

Nothing is Tier 4 and nothing is deferred. The largest single item is the duel control-change core (S3). It is also owed by
cards that already exist (Archmage's Charm, Kiora Bests the Sea God III, Nicol Bolas -2, Captivating Vampire, Expropriate).

## 2. What "exchange" means, precisely (the engine contract)

- **Trigger:** any artifact, creature or enchantment entering on EITHER side, Confusion itself included (ruling). An
  ARTIFACT LAND also triggers it, and a land that is an artifact because of Mycosynth Lattice does too. Our land drop and
  the passive opponent's land drop must therefore run the watcher (today they bypass the cascade).
- **Who chooses:** the ENTRANT's controller, not Confusion's controller. They choose a target permanent that ANOTHER player
  controls and that shares a card type with the entrant: artifact, creature, enchantment, land or planeswalker, so an
  artifact land can take a land (ruling). The shared type is checked at targeting AND at resolution. Confusion's controller
  only owns the trigger (APNAP and the ordering among their own triggers). So Confusion works the same whoever controls it,
  and handing it over through its own self-swap costs almost nothing.
- **Mandatory:** if a legal target exists, one must be chosen (ruling). If none exists, the trigger is removed (CR 603.3d).
- **Resolution:** both permanents swap `controller_index` indefinitely. Owners are unchanged (a bounce goes to the owner's
  hand, a death to the owner's graveyard). Both are summoning sick by control (CR 302.6) and both leave combat (CR 506.4).
  Nothing untaps. It is NOT an entering (no ETB). Auras and Equipment stay attached under their own controllers; a swapped
  Aura stays on its host.
- **Void:** nothing happens if either permanent left the battlefield or both are now under one controller (ruling; CR
  701.12b). For example, a second Confusion trigger on the same entrant targets a different permanent chosen up front, and it
  is voided after the first swap.
- **Goldfish:** the passive opponent plays the lands of a dealt list (since 2026-11-17) and never has a creature, enchantment
  or non-land artifact. So the exchange happens only (a) when an artifact entrant of ours meets an opposing artifact land
  (Ancient Den x4 / Tree of Tales x1 in 2 of the 50 pool lists: the swap is mandatory, so a Myr or a Ronin is traded for the
  land), (b) when an artifact LAND of ours enters (Ancient Den / Great Furnace / Treasure Vault via Karn -2) and takes any
  opposing land, or (c) under Mycosynth Lattice. Under Lattice every entrant of ours, our land drops included, steals an
  opposing land (pure ramp), and the passive opponent's land drop forces IT to take one of our permanents (USER Q2).
- **Duel:** the deck's engine (section 5). Every creature the opponent casts or Vials in is a swap THEY choose, usually
  taking back the creature we stole.

## 3. Shared cores (build once; every card above names the one it needs)

- **S1. Exchange primitive and watcher** (confusion-in-the-ranks.json): `ExchangeControl` next to
  `GainControlOfPermanent` (SpellEffects.h:69730), plus `FireExchangeWatchers` called from every enter route:
  - the universal `FireEtbWatchers` cascade, before its creature gate;
  - `OnLandEntered` (our land drop);
  - the passive opponent's land drop (`ResolvePassiveOpponentLandTurn` / `OpponentLandEnters`);
  - `MaterializeOpponentSpawns`;
  - `ReturnExiledUntilLeaves`;
  - token creation, including Treasure / Powerstone (README-D E1).

  Stamp-gated, so other decks stay byte-identical.
- **S2. Searched exchange targets and trigger order:**
  - a pin list `CX<n>,...` on every entering action, plus a turn-scoped `scripted_exchange_targets` for end-step entries
    (the `OT<n>` and Kiora `scripted_saga_target` precedents);
  - a provider hook `RestrictExchangeCandidates` with SOUND folds only (the Archmage P4 identity fold and the saga
    vanilla-dominance fold), `MTG_UNPRUNE=exchange` to disable;
  - an explicit order for one controller's simultaneous enter triggers. Genesis Chamber vs Confusion decides who gets the
    Myr: two searched variants, only when both trigger.

  Human play gets a board-click `target` (the Brutal Cathar shape) and, only in the Chamber+Confusion case, a 2-way order
  modal.
- **S3. DUEL CONTROL-CHANGE CORE** (with Counterspells/archmages-charm.json's `MsgKind::Steal`). Today the duel cannot carry a
  nontoken control change at all (`DuelChannel.cpp:786`: "unsupported: control change"). The core:
  - The real object lives in its controller's state, and `owner_index` keeps the other side.
  - A `ControlChange` message moves it quietly (no leave event, no ETB). An exchange is one atomic pair.
  - Departures of a controlled-not-owned permanent route the card to its OWNER's zone: Glitterfang/Effigy/Ronin to hand,
    Norin to exile with its return marker, deaths to the graveyard.
  - A token that changes control crosses as the existing Gift.
  - Confusion, Genesis Chamber, Norin and the self-bouncers become `CrossSideCard`s.
  - The NON-ACTIVE side's choice (Norin returning on the opponent's end step, flash/Vial entrants) goes through a new
    `duel::SearchExchangeChoice` (the SearchDevilKillChoice / EdictOrder defender-choice precedent).
  - DuelWire carries owner != controller.
- **S4. END-STEP SELF-BOUNCE CORE** (glitterfang.json): `endstep_return_self_to_hand` takes `"each"` (Glitterfang: every end
  step) or `"controller"` (Effigy/Ronin: its controller's end step). It returns the card to its OWNER's hand. It runs in
  `PerformEndStepSelfBounces` beside `PerformEndStepSelfSacrifices`, at all four end-step sites (executor EndStep, goldfish /
  deferred OpponentEndStepHalf, both rollout lambdas).
- **S5. Delayed battlefield return and any-player triggers** (norin-the-wary.json):
  - an exile marker armed for the next end step to begin (`end_step_serial`; an exile during an end step waits a turn);
  - the return is performed under the owner's control through `PutCardOntoBattlefield`, as a new object;
  - an any-player cast watcher (the Eidolon precedent) and a NEW any-creature attack watcher;
  - end-step order fold: within one controller, self-bounces resolve before delayed returns (proved sound in the draft);
    across controllers, APNAP.
- **S6. ARTIFACT TOKEN CORE** (genesis-chamber.json): `BuildTokenProto` gets optional extra types (`"Artifact"`), so a Myr is
  an artifact creature for Confusion, Karn, Ratchet Bomb and artifact removal. The token-spec JSON gets a `types` field for
  later Thopter / Servo / Construct tokens.

## 4. Engine-fix items (bugs or gaps found while researching)

- **F1. Land-Aura mana keyed on the Aura's controller.** `LandAuraBonusOfLandUncached` (SpellEffects.h:44831), the producers
  loop (:44893) and siblings (:44939, :45026, :45263) skip an Aura whose `controller_index` differs from the land's. Utopia
  Sprawl and Wild Growth say "its controller adds", meaning the ENCHANTED LAND's controller. Once Confusion swaps our Sprawl
  away, our Forest would wrongly lose the mana. That swap is the deck's best free trade against EE. Fix: key on host
  identity, safe for per-side number spaces.
- **F2. Enter routes that skip the cascade:**
  - our land drop (`LandPlay.cpp:245`);
  - the passive opponent's land drop (no cascade);
  - `MaterializeOpponentSpawns` (creature watchers only);
  - Treasure creation (README-D E1).

  Confusion needs all of them, gated on the land being an artifact where relevant.
- **F3. Opponent-half end steps.** `PerformEndStepDelayedReturns` (Ilharg) is not called in `OpponentEndStepHalf` or the
  rollout's opponent lambda. The new self-bounce (S4) and delayed return (S5) sweeps must be called there, including for
  permanents of OURS that player 1 controls.
- **F4. Duel control change unsupported** (S3), for every existing steal too.
- **F5. Transposition and dominance keys.** They must fold `controller != owner` (and Norin's armed exile marker plus
  `end_step_serial` while one is set). Otherwise two states whose departures route differently are merged.
- **F6. Audit "yours" readers.** Any reader that uses `owner_index` to mean "yours" becomes a bug once exchanges exist. The
  entry sites that set owner = controller are fine.
- **F7. Duel timing of a return on the opponent's end step.** Norin's return on the opponent's end step must land BEFORE
  their turn ends (the creature it takes must be ours from the start of our turn), not after the deferred half. See
  norin-the-wary.json.

## 5. How the deck wins

**Duel (its real mode).** Ramp (Utopia Sprawl, Wild Growth, Cultivate, Jetmir's Garden / Boros Garrison) into Confusion in
the Ranks on turn 3-4, with Enlightened Tutor finding Confusion, Genesis Chamber or Lattice. Then steal every turn:

- **Glitterfang** (R): swap it for their best creature, and it returns to OUR hand at our own end step, so each steal is
  permanent and costs R.
- **Norin the Wary:** any spell or attack exiles it, and it returns at the next end step. It is often swapped on the
  OPPONENT's end step, so the creature it takes attacks on our turn. When it is under their control, it comes home to its
  owner (us) and swaps again.
- **Genesis Chamber:** every nontoken creature of ours makes a Myr, which is an artifact-creature entrant and a second swap.
  It can take an artifact (Aether Vial, Sol Ring).
- **Utopia Sprawl / Wild Growth:** these trade for their enchantments for free (F1).
- **Fleeting Effigy / Reinforced Ronin:** hasty recurring 2/2s, i.e. pressure plus a Myr per cast. As fodder they are worse
  than Glitterfang, because the opponent keeps them through its turn.

The win comes from attacking with their own creatures plus our Myrs. **Karn, the Great Creator** adds a second axis. -2 wishes
Mycosynth Lattice (or Genesis Chamber, an artifact land, Portal to Phyrexia; see README-D). Karn's static plus Lattice shuts
off every activated ability the opponent has, including land mana. **Symmetry is the risk the search must price:**

- every creature they cast is a swap they choose;
- under Lattice every LAND they play is an artifact entrant that can take our Karn (flipping the lock onto us) or Confusion;
- Genesis Chamber makes them Myrs too.

Small-set targets: Stompy's and Merfolk's creatures, Aether Vial and Sol Ring, EE's enchantments (Sterling Grove first, since
it shrouds the others), Cyclone's large creatures (Emrakul has protection from coloured SPELLS only, so it is targetable),
Burn's Swiftspear and Lavamancer.

**Goldfish (the shell only).** Fleeting Effigy, Reinforced Ronin and Glitterfang are hasty attackers recast every turn (2+2+1
damage per turn for R each; Effigy pumps with spare mana). Genesis Chamber turns each recast, and each Norin return, into a
lasting 1/1 Myr. Karn +1 animates Chamber (2/2; tapping it stops the Myrs) or a wished Lattice (6/6). Confusion contributes
only on the Lattice and artifact-land lines (land steals as ramp). Otherwise it is four dead 5-drops, faithfully. Norin never
deals damage (its own attack exiles it). The goldfish kill turn is unmeasured.

## 6. USER questions (each with the default taken; nothing blocks on them)

1. **CF-C1. Is Confusion meaningful in goldfish, or duel-only?** The goldfish game removes the deck's engine. The four
   Confusions are dead except on Lattice and artifact-land lines, and Karn's static and Lattice's lock face nothing. What
   remains is a hasty-recursion plus Myr aggro shell. Per-deck artifacts fitted to goldfish play (mulligan keep table, value
   leaf, cast order, discard buckets) would learn to throw back Confusion hands and to value Karn only as a wish. So goldfish
   numbers would actively mislead the choices this deck exists to test.
   **Recommendation and default taken: duel-only for evaluation,** with the `decks/Confusion/Confusion.modes.json` marker
   `{"goldfish": false}` (the Enchanted Evening precedent). The goldfish path is still implemented correctly (the Lattice and
   artifact-land lines are real rules) and can serve as a play-correctness smoke.
   **Alternative:** keep goldfish as a secondary "shell" measure, never used to judge Confusion, Lattice or Karn counts.
2. **CF-C2. When the PASSIVE goldfish opponent must choose an exchange target, what does it take?** This happens only on the
   Lattice line (its land drop is an artifact entrant) or with its Ancient Den / Tree of Tales. The trigger is mandatory and
   the passive opponent has no AI.
   **Default taken: adversarial.** It takes the permanent our provider values most (deterministic, so executor and rollout
   agree), consistent with README-D's "fixed rule in goldfish".
   **Alternative:** it takes our lowest-value permanent (benign). This matters only if goldfish is kept (CF-C1).

Information, not questions:

- **Lattice main deck with Confusion.** Lattice in the main deck makes every opposing land drop a swap the opponent chooses
  (Karn included). The search will price casting Lattice while Confusion is out. No prune is proposed; any such prune would
  need data plus your agreement.
- **Confusion's self-swap.** Its mandatory self-swap against EE hands them Confusion. That is nearly free, since it works the
  same for either controller.
- **Duel status.** Until S3 lands, Confusion does nothing in the duel: each exchange would be logged "unsupported", and a
  swapped Glitterfang would never come home. S3 is a prerequisite for putting this deck in any duel run.

## 7. Handoff

All six assigned cards are drafted. None are left. The sideboard is agent D's.
