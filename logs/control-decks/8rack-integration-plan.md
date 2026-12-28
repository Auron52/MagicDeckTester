# 8 Rack: integration-plan addendum (card research, 2026-12-28)

Addendum to `docs/design/control-decks-integration-plan.md` for the USER's new control deck **8 Rack**
(`decks/8 Rack/8 Rack.cod`). Card drafts: `logs/control-decks/8 Rack/*.json` (README: `README-8Rack.md`). Code read
on `wip/ctl-int10` d49baa564. Research only: no build, no game, no engine edit. The deck's strategy / provider plan is
drafted separately (`wip/ctl-8rack-plan`); the gaps that matter to it are listed in section 3.

## 1. Packages

Package names are `R8-*` so they do not collide with the P-packages. Sizes: cards / cpp items (rough, from the drafts).

| Pkg | What | Cards | Prereqs | Size | Goldfish-reachable? |
|---|---|---|---|---|---|
| **R8-0** data | Dakmor Salvage: `produces [B]`, `enters_tapped`, `dredge 2` (dredge exists, searched per draw: HandEntry.h:500-560, plan pin `next_draw_dredge_choice`). VERIFY dredge on a land card and that 8 Rack does not route to GodsProvider's dredge rules | Dakmor Salvage | none | 1 / 0-1 | yes |
| **R8-H** shrink removal + Phyrexian in duel menus | new `spell_target_minus_power/_tough` on the creature-target spell route, resolved by `ShrinkCreatureUntilEot` (SpellEffects.h ~34148); a W3-OFF family beside Go for the Throat (OffTurnResponses.inc ~300); **Phyrexian life variants in the duel response Options** (PushSpell / CanPayLive: one Option per life-paid pip count; the own-turn post-pass TurnSolver.cpp:62760 already exists) | Dismember (+ Darkblast, sideboard) | none (W3-OFF exists) | 1(+1) / 6 | dead draw (no opposing creatures) |
| **R8-G** Pack Rat | CDA data (`pt_equals_creatures_you_control_subtypes ["Rat"]`); ENGINE FIX `CreatureSubtypeCount` honours `AnimatedAllTypes` (Mutavault is a Rat); P18 TapDiscardAbility gets `no_tap` (repeatable, K block, source folded by name) + effect `token_copy_self` (`CreateTokenCopyOfCard`, LKI); W3-OFF end-step / after-attackers activation family; VERIFY projected CDA P/T re-bake after a Dies inside the other side's turn | Pack Rat | P18 (landed) | 1 / 7 | yes (the goldfish clock) |
| **R8-C** retrace land axis (ENGINE FIX, no-greedy) | the retrace land is a provider FRONT pick today (`RetraceDiscardCandidates`, AIEngine.cpp:6877, TurnSolver.cpp:87541) -- a greedy pick in the window; make it one variant per distinct land name (provider orders only); review the Throes-specific `ShouldCastDrawEngine` gate on retrace (TurnSolver.cpp:53555) so a non-draw retrace card is enumerable. **Play change for the Throes of Chaos deck (GT)** | Raven's Crime (+ Throes of Chaos) | none | 0 own / 3 | yes |
| **R8-B** owner-choice targeted discard | a 4th P20 shape: `target_player_discards_owner_choice N` (+ `discard_owner_choice_unless_artifact`): ONE body `OwnerChoiceDiscard` factored out of Syphon Mind's `ResolveEachOtherPlayerDiscards` (OpponentDiscard.h:346) behind P20's target axis; the P20 post-pass (TurnSolver.cpp:63640) also expands **graveyard casts** (retrace); the chooser: passive goldfish opponent = `CleanupShedIndex`; duel lookahead = the OPPONENT MODEL (its deck provider's discard ranking, never `hand[0]` of a sample); self target = our searched pin; duel real = `DiscardOwner` (+ an "unless artifact" field, wire bump) | Raven's Crime, Wrench Mind, Liliana +1 (opponent half) | R8-A for the duel half | 3 / 6 | yes |
| **R8-F** Liliana of the Veil | loyalty effects `each_player_discards` (our half: `ActivationDiscardClasses` variants, Chandra Ablaze +1 precedent), `target_player_sacrifices_creature` (target axis + Portal's opponent-chooses edict generalised; self target via `EdictVictimClasses`), `piles_target_player_sacrifices` (WE split -- searched over identity classes and priced; THEY pick -- P8 `OpponentChooses`, `t_real_pick` for the real duel opponent); new provider restriction `OffersEdictSelfTarget` (default false, USER-owned) | Liliana of the Veil | R8-B, P8 (landed) | 1 / 8 | yes |
| **R8-D** player-keyed upkeep triggers (PKU) | generalise the P26 EPU walk (SpellEffects.h:42247-42600) from Auras attached to P to every 'at the beginning of P's upkeep' source: chosen-player sources (`etb_choose_opponent` on Stuffy Doll's `Permanent::chosen_player`) and each-opponent sources; The Rack = damage `3 - hand`; Affliction = intervening-if life loss; duel: resolves in the victim's process (`EpuResolvesHere`), `CrossSideCard`, `ZoneReadsOf` -> `kZoneHand` (our state needs the opponent's hand COUNT), `ForecastTurn::hand_at_upkeep` (FC-HAND) | The Rack, Shrieking Affliction | P26 (landed); zone-view plumbing (W3-LDF, landed) | 2 / 8 | technically (passive hand stays ~7: rarely fires) |
| **R8-E** Ensnaring Bridge | per-creature attack static `AttackForbiddenByStatic(s, p)` (cap = min Bridge controller's public hand count) at every declaration chokepoint that reads `CantAttackThisTurn` (Combat.cpp:91, AIEngine.cpp:13605, TurnSolver.cpp:16660, SpellEffects.h:20900/24862/43004, DuelRunner.cpp:4410, OpponentResponses.cpp:2208/2276); audit of the 167 `CanAttackFull` callers (declaration vs estimate); DefenderLeaf race filter; the Bridge OWNER's hand COUNT crosses to the attacker's state (new `kZoneHandCount` bit, `GameState::duel_opp_hand_n`, wire bump) with a mid-turn decrement when a response spends a hand card | Ensnaring Bridge | none | 1 / 8 + audit | yes (binds only our own creatures there) |
| **R8-A** P20-DUEL (the W3 "opponent hand on the wire" remainder) | (1) the P20 consumer line in `ZoneReadsOf` (DuelZoneWire.cpp:72-75 already spells it out) and `RealHandScope` in EffectHandler's executor targeted-discard call (EffectHandler.cpp:661), `RecordOwnerDiscard` for owner choice; (2) a **re-solve breakpoint after a real reveal** (Thoughtseize / Inquisition / Duress: the pinned pick was planned on a SAMPLE; today a missing pin falls back to the provider's front -- a greedy executor pick); (3) **keep-conditioned zone-view sampling**: `FillZoneView` / `ResampleOpponentHidden` deal the hidden hand UNIFORMLY (`DealCanonical`); route them through the NcKeepCond posterior (duel-nc.md 7.9; `MTG_DUEL_NC_KEEPCOND` default OFF) -- USER: *"Mulligans must be taken into account when modelling the opponent's hand; revealed cards must be tracked"* (reveals already stay known: `m_public_known`); (4) the opponent MODEL for owner-choice discards in our lookahead (shared with R8-B); (5) **FC-DISCARD**: a hand-card counterfactual of the development forecast (the `ForecastAlt` twin keyed on a hand card), consistent with the sample the discard acted on (today the forecast is ONE determinisation made before our turn: a card discarded from search sample k may not even be in the forecast's hand); (6) close LDF-OWNER-DISCARD: the owner's discard choice SEARCHED in its own process | Thoughtseize, Inquisition of Kozilek (implemented, duel no-op today), Raven's Crime, Wrench Mind, Liliana +1; Duress (sb); also Hymn / Mind Twist / Syphon Mind (Swamps, Crucible, Reduce Cost Sorceries) | W3-LDF (landed), NcKeepCond (landed, default OFF) | 0 own / ~10 | duel only |

## 2. Order and dependencies

```
R8-0 (data) ─┐
R8-H ────────┤                         (goldfish-reachable track: each lands with unit tests + smoke)
R8-G ────────┤
R8-C ──> R8-B(goldfish half) ──> R8-F
R8-D (goldfish half) ─┘
R8-E (independent; duel count crossing inside it)
R8-A (duel track; largest) ──> R8-B duel half, R8-D duel valuation (kZoneHand shared), FC-DISCARD for every discard card
```

Recommended order: **R8-0, R8-H, R8-G** (small, independent, give the deck a playable goldfish body and its removal),
then **R8-C** (an engine fix that moves the Throes of Chaos deck: validate as a play change), **R8-B**, **R8-F**,
**R8-D**, **R8-E**. **R8-A** is the most important for the DUEL value of six of the deck's cards and is shared with
three earlier control decks; it can run in parallel from the start (disjoint files: DuelZoneWire / EffectHandler /
NcKeepCond / the forecast) and should be done before any 8 Rack duel A/B is read. Total: 9 main-deck cards, roughly
45-50 cpp items plus the Bridge call-site audit.

8 Rack is NOT a regression-suite candidate in goldfish terms (its goldfish kill is Pack Rat / Mutavault beats; the
lock pieces are near-dead against the passive opponent). Whether it gets the Enchanted Evening-style goldfish-disabled
marker (`decks/<Name>/<Name>.modes.json`) is a USER decision (question 1 in the README).

## 3. Engine gaps that matter for the deck's plan (for the plan agent)

1. **Every discard spell is a no-op in the duel today** (R8-A item 1). `OpponentDiscard.h` still says
   "DUEL (W3, DEFERRED)"; `ZoneReadsOf` has no P20 line, so a duel side's state holds no opponent hand and the casts are
   folded away.
2. **The opponent hand sample ignores mulligans** (R8-A item 3): the zone view's hidden part is uniform over the unseen
   pool. NcKeepCond exists for `DeterminiseSample` only and is default OFF.
3. **Reveal then pick is not re-solved** on the real hand (R8-A item 2).
4. **The leaf has no hand or card term and no recurring non-combat clock** (`LeafScore` = tier / clock / board / life,
   DuelChannel.h:337; DefenderLeaf DuelChannel.cpp:1974). A Rack / Affliction lock and an empty opposing hand are
   invisible beyond the forecast horizon; a Bridge lock reads as "losing the race" unless R8-E's race filter lands.
5. **The forecast is blind to hands** (LDF-SCORER-ZONES; FC-DISCARD; FC-HAND): discards are credited only if a
   hand-card counterfactual exists, and the Rack's X on forecast rounds 2+ uses a stale count.
6. **Opponent-choice discards** (Raven's Crime, Wrench Mind, Liliana +1) are modelled as `hand[0]` of a sample in our
   lookahead (OWNER-DISCARD-MODEL) and by the owner's provider order in the real duel (LDF-OWNER-DISCARD).
7. **Ensnaring Bridge needs our hand count in the opponent's process**, kept in sync after responses (R8-E).
8. **Mutavault cannot animate to block in the duel** (no `animate_cost` reader in `src/duel` / `src/ai/duel` /
   Blocking): the deck's main defensive body on the opponent's turn is missing. Not one of the 9 missing cards, but it
   matters to the plan (a duel window option "animate Mutavault" before blockers).
9. **Win% not win turn** (USER): `MTG_DUEL_WINPROB` is default OFF (USER-owned adoption). 8 Rack's value is survival
   and inevitability; its duel measurements should be read on the win% objective.
10. Two existing ENGINE DEFECTS surfaced: the retrace land greedy pick (R8-C) and `CreatureSubtypeCount` ignoring
    all-types animated lands (R8-G).
