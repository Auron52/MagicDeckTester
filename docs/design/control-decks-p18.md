# Control decks P18: madness instants + discard outlets (Madness list)

Status: WRITTEN AHEAD OF COMPILATION on `wip/ctl-p18` (base `wip/ctl-p12` 5ccf14e74). The first compile is the
integrator's. Plan row: `docs/design/control-decks-integration-plan.md` §5 P18.

Cards: Fiery Temper, Violent Eruption, Jaya Ballard, Task Mage, Plargg, Dean of Chaos (front face), Monument to
Endurance, Chandra Ablaze, Rings of Brighthearth.

## 1. What is modelled

### 1.1 Madness instants (CastFromMadness non-permanent branch)
* `MadnessInstantSupported(d)`: a permanent card (the A1 creature branch, unchanged), or a DirectDamage card with no X,
  not `damage_equals_top_mv`, that is a fixed targeted burn (`FixedTargetedBurn`) or `damage_divided`. Anything else
  is never offered a madness cast: the fan and the resolver both read it, so an unsupported card is declined to the
  graveyard, never a silent no-op.
* `CastFromMadness(..., target)`: the shared bookkeeping (cast count, MV, on-cast triggers, prowess), then for a
  non-permanent card: resolve (fixed burn at the pinned target via `ResolveFixedBurnPin`; CR 608.2b illegal = nothing;
  divided: all to the face, the existing damage_divided model), then the graveyard.
* Pin: `MadnessPin::target` / `Action::madness_target` (folded by every plan signature, fold, diff and dominance key;
  nonzero-gated so every existing key is unchanged). `MadnessFanForUncached` crosses each payable cast with
  `FixedBurnCandidates` targets ONLY when `FixedBurnSearchEnabled(state)` (duel / human / unpruned). Goldfish: the face
  only -- the fan is byte-identical to before.
* Unpinned (beyond the horizon, cleanup): `DecisionProvider::MadnessBurnTargetDefault` (0 = face). Human play: the
  `target` board click (`PrepareFixedBurnPin`, all legal) after the `madness` decision. A pinned target that is no
  longer legal makes the cast a DECLINE before anything is paid (the stranded-premise rule).

### 1.2 The tap+discard family (`PermAbilityMode::TapDiscardAbility`)
`CardParams::tap_discard_abilities` = list of {cost, effect, amount, color, no_regen}. Effects: `draw`,
`destroy_target_color_permanent`, `damage_any_target`, `damage_each_creature_and_player`. Jaya has three, Plargg one.

Axes of ONE activation, all searched on the Action (CollectActions, the per-source loop, before the spore outlet):
ability x target (`TapDiscardTargets`, every rules-legal one; the provider may only order / restrict through
`TapDiscardTargetCandidates` and the existing `PrunesOwnFixedBurnTargets` gate) x discard class
(`ActivationDiscardClasses`, one per distinct hand name; human play: one unpinned entry) x madness answer
(`MadnessFanFor` / `PushWithMadnessFan`) x Monument mode sequences (`MonumentModeSeqs`) x Rings copy (decline + one
per copy target). Pins ride `Action::tutor_target` as `@tda/<ability>/<target>/<rings>/<copy_target>/<mon>` (a field
every key already folds) plus `discard_name` and `madness_*`.

Apply (both worlds, the generic ActivatePermAbility trailing pass): `TapDiscardPinScope` installed beside the existing
pin scopes; liveness `PermAbilitySourceLive` (pinned ability exists, target legal now, discard payable, Rings live for
a copy and the copy target legal) before anything is paid; {T} and mana (+ the Rings {2}, folded into the Action cost)
paid by the caller; then `ApplyPermAbility`: discard (cost) -> Monument triggers (inside the hook) -> madness ->
Rings copy -> the ability. Stated FIXED ORDER fold for our own simultaneous triggers.

`no_regen` ("can't be regenerated this turn") is INERT until P9's regeneration shield (no reader yet).

### 1.3 Monument to Endurance
`discard_trigger_modal` + `discard_trigger_draw/_treasure/_drain`. Watcher collected in `DiscardCardFromHand` before
the move and resolved after the card reaches its zone (and after the scry watchers), BEFORE the caller's madness queue
(Monument-first fold). Modes chosen this turn: 3 bits on the Permanent (`monument_b0..b2`,
`MonumentModesChosen()`), reset at our untap (both worlds), folded by every state key / hash / dominance fold (all
set-gated: zero bits leave every key unchanged), DuelWire field list, ManaPayment parity.
Mode pin: `TapDiscardPin::mon` = `<monument id>=<seq>[;...]`, consumed one trigger at a time. Identity fold: equal-mask
Monuments emit non-decreasing sequences. A pinned mode already taken (the plan's own earlier discard) resolves by the
default and is counted (`g_monument_stranded`). Unpinned: `MonumentModeDefault` (drain if lethal, else draw, else
Treasure, else drain); counted `g_monument_cleanup_default` (cleanup) / `g_monument_unpinned_in_window` (must read 0
for the list's outlets). CR 700.2: no mode left = the trigger does nothing.

### 1.4 Rings of Brighthearth
`copy_activated_ability_cost` ({2}). Copies only the TapDiscardAbility family (Jaya, Plargg). The copy resolves first,
never repays the costs (no second discard). One Rings, one copy (a second Rings would trigger again: disclosed).

### 1.5 Chandra Ablaze (loyalty effects)
* `discard_red_damage` (+1): target (at activation) x discard class x madness x Monument pinned on the loyalty Action
  (`@tda/-1/<target>/0/0/<mon>`, `discard_name`). A non-red class carries ONE variant (target 0) -- a sound identity
  fold (no damage is dealt, so every target reaches the same board). Empty hand: one variant discarding nothing.
  Resolution: discard (mandatory; a stale pin takes the unpinned route) -> 4 damage if red (target re-checked, 608.2b)
  -> madness. A permanent target that is no longer legal makes the activation a clean no-op before loyalty is paid.
* `wheel_discard_hand_draw` (-2): each player discards their hand (opponent only when dealt one; the Sire precedent),
  then draws three; Monument sequences over hand-size discards; ONE madness trigger is pinned: the card named
  by `discard_name` (the last madness card in hand order at enumeration; the resolver moves that card's trigger to the
  front of the queue, and drops the pin if the card is no longer there).
* `cast_gy_red_instants_sorceries_free` (-7): offered only where `FixedBurnSearchEnabled` is false (goldfish); every
  `ChandraUltimateCastable` card is cast free at the face (`ResolveChandraUltimate`).
* Both trailing passes install `TapDiscardPinScope` + `ActivationDiscardPinScope` + `MadnessHostScope` around
  `ApplyLoyaltyAbility` ONLY for an `@tda/` action (every other loyalty ability sees the scopes it saw before).
* The resolvers live in `ResolveChandraAblazeLoyalty` (defined after the P18 core block; forward-declared near the
  discard hook) because `ApplyLoyaltyAbility` precedes the helpers it needs.

## 2. Deferrals (each also in the card's oracle bracket)
1. **Duel AfterCast window for a madness-cast spell** (W3): the spell does not traverse the stack (the A1 creature
   simplification, now also for instants).
2. **Instant-speed activation / discard in the opponent's turn** (responder menus, W3): Jaya, Plargg, madness.
3. **Searched division for damage_divided** (Violent Eruption, shared with Fiery Justice): all to the face on every
   route. A duel-only gap; the shared damage_divided model is the place to fix it.
4. **Plargg's {4}{R} reveal ability**: not offered (a missing activation, never a pick).
5. **Augusta, Dean of Order** (creature back face of an MDFC): not modelled; the engine's MDFC support is land-back only.
   USER question Q1.
6. **Rings copy of anything but the tap+discard family**: Chandra's loyalty abilities (counted
   `g_rings_copy_unwired`), Mind Stone, equip, Plargg's reveal (uncounted).
7. **Viewer chooser for Monument's mode** (human play takes the provider default, announced in the log); the Rings copy
   is offered as separate plan entries in human play (no chooser needed).
8. ~~**Chandra -2's second madness trigger** in one wheel~~ CLOSED (wip/ctl-nogreedy): each later madness card's
   answer is crossed into the -2 action as `TapDiscardPin::mad_extra` (pins keyed by card name, consumed in queue
   order by `ResolvePendingMadness`), priced one decision unit per extra variant.
9. **Chandra -7 on a duel board**: not offered until P5's graveyard-cast route lands (THE P5 HOOK below).
10. **Monument LKI** (a Monument that left before its trigger resolves) and **opponent-turn discards** (the mode bits
    reset only at our untap): inert in the list / duel-only.
11. `no_regen` inert until P9.

## 3. The P5 hook
`ResolveChandraUltimate` (SpellEffects.h, after `CastFromMadness`) and the `-7` emission in TurnSolver's loyalty loop
(`cast_gy_red_instants_sorceries_free`, `if (FixedBurnSearchEnabled(state)) continue;`). When P5's graveyard-cast route
(`wip/ctl-p5`) is integrated, replace both with: one Action per searched SUBSET x per-card target pin of the castable
cards, cast through P5's free graveyard cast, and drop the `FixedBurnSearchEnabled` gate.

## 4. Jaya's fan (census, counted analytically)
Per activation family (one per untapped Jaya):

    N = sum over abilities a [ T_a * (1 + R * T_a) * M * sum over discard classes c (1 + K_c) ]

T_a = legal targets after the provider's restrict (ability 0: blue permanents; ability 1: face + own (unless pruned) +
creatures / walkers; ability 2: 1); R = 1 if a Rings is live and cost + {2} fits the turn's mana, else 0; M = Monument
mode sequences (1 without a Monument; r for one Monument with r modes left; products / folded for several); K_c = the
madness cast options of class c (0 for a non-madness card; goldfish 1 per payable cost; duel: payable costs x targets).

* Goldfish, hand of 4 names incl. Fiery Temper, 7+ mana, no Monument / Rings: ability 1 = 1 x 1 x 1 x 5 = 5,
  ability 2 = 5, ability 0 = 0: **10**.
* Same + a fresh Monument + a live Rings: (1 x 2 x 3 x 5) x 2 = **60**.
* Duel, opponent with 3 creatures and 1 blue permanent, Temper with 4 targets, Monument + Rings:
  ability 0 = 1 x 2 x 3 x 8 = 48, ability 1 = 4 x 5 x 3 x 8 = 480, ability 2 = 1 x 2 x 3 x 8 = 48: **576**.

The R * T_a^2 term dominates. A candidate SOUND fold (not implemented): for pure damage abilities the (copy, original)
target pair is unordered -- (A, B) and (B, A) reach the same final board unless a death-order-dependent trigger is
present. Implementing it needs that premise check; listed for the integrator / a follow-up.

## 5. Byte identity (static audit)
Madness cards in the pool before P18: Markov Baron, Asylum Visitor, Falkenrath Gorger's grant -- only
`decks/Vampires/Vampires.cod`. Every P18 change is param-gated or nonzero-gated:
* madness: `MadnessInstantSupported` is true for every permanent card; the target cross and the non-permanent
  branch run only for a non-permanent card; `madness_target` keys are nonzero-gated.
* Monument: no Monument -> the collected id list is empty; all fold / hash / key sites add nothing when the bits are 0.
* TapDiscardAbility / Chandra / Rings: gated on their params; the loyalty pin scopes on an `@tda/` tutor_target.
No suite deck holds a P18 card. No E-item.

## 6. USER questions (defaults taken)
* Q1 Augusta back face: model it (needs creature-back MDFC support: cast-face variant + two statics + the attack
  untap/tap-any trigger) or leave Plargg front-only? Default: front only.
* Q2 Monument's mode at the CLEANUP discard: CLOSED 2026-12-25 (not a USER question -- the no-greedy rule settles it).
  The plan fans the cleanup triggers' RANKS on the Monument half of Plan::trigger_ext_choice (3 bits per Monument
  slot; MonumentCleanupPinScope consumes them at both cleanup sites; every clone priced). Residual default: a sixth
  Monument slot, a horizon / d0 / human cleanup (g_monument_cleanup_default counts them).

Notes (not questions -- the standing rules decide them):
* Chandra -7 "any number" collapsed to ALL where burn targets are not searched: a weak-dominance fold vs the passive
  opponent (each card's damage goes to the face; it ends in the graveyard either way), default ON as a sound fold.
* The Rings copy/original unordered-target fold (section 4) is NOT sound without a death-order premise check, so it is
  not implemented; a follow-up for whoever measures Jaya's fan.
