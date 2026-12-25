# Research agent A: Braid of Fire red/blue X cards (batch 5)

Deck: `decks/Braid of Fire/Braid of Fire.cod` (60 cards: 35 spells, 25 lands, **no creatures**).
Code read on `wip/ctl-premerge` (e869c4072). Agent B's drafts (lands, Cyclonic Rift, Sphinx's Revelation, Drown in Dreams,
Karn's Bastion) are in this directory with `README-B.md`. Paradox Haze, Semblance Anvil, Muddle the Mixture and Raugrin Triome
are already implemented on `wip/ctl-premerge`; Enlightened Tutor, Lightning Bolt and Reliquary Tower are already in cards.json.

## Cards and tiers

| Card | Tier | Mechanic | Draft |
|---|---|---|---|
| Braid of Fire | 2 (card) + **3 (P21 window)** | new `cumulative_upkeep_add_mana "R"` payload on the existing cumulative-upkeep loop (War-Riders); spendable only in the new own-upkeep instant plan; engine fix E-BR1 | `braid-of-fire.json` |
| Starstorm | 2 | new `x_damage_all_creatures` = the Pyroclasm sweep at X, through Rolling Earthquake's {X} branch with full-range X; cycling {3} is data | `starstorm.json` |
| Comet Storm | 2-3 | {X} direct_damage + existing multikicker faces + new `multikick_extra_targets` (searched distinct target SET, pin `CS...`, one shared resolver) | `comet-storm.json` |
| Expansion // Explosion | 3 (small) | first normal SPLIT card (`split_face_name`, adventure-route hand cast, card to graveyard); Explosion = {X} burn + new `cast_draw_equals_x` on Stroke's draw-target axis; Expansion = new P12 copy PRODUCER (`copy_target_spell_max_mv 4`) as a searched copy rider + duel responder options | `expansion-explosion.json` |
| Impulse | 2 (small) | cast look-take dig (Peer / Silundi) + new `cast_dig_mandatory` (Sea Gate Oracle's mandatory take on the cast route) | `impulse.json` |

Nothing is Tier 4. No deferrals.

## Shared cores

1. **P21 (= README-B SC2): OWN-UPKEEP INSTANT PLAN.** The deck's central item. Braid's `{R}` exists only in the upkeep step
   and empties before the draw (CR 500.4; Scryfall ruling: "You cannot save it to be spent on the card you will draw").
   Today the only upkeep cast is the tutor-to-top window (`GameEngine::UpkeepTutorOptions`, documented as "narrow on purpose,
   not a general instant system"). Proposal: at each own upkeep step, after that step's triggers and before the pool
   clear, offer a SEARCHED instant-speed plan. It is the TurnSolver plan enumeration restricted to instant-speed actions:
   instants with all their fans, cycling seeds, instant-speed activations (Karn's Bastion `TapProliferate`, fetchlands) and
   the Expansion rider. There is no land drop and no sorcery-speed cast, and "do nothing more" is always offered first.
   * **Gate:** the window opens only when the floating upkeep pool is non-empty (`upkeep_mana_floated`) or a tutor-to-top
     instant is payable (the existing window, absorbed). See Q1.
   * **Executor:** pinned by the previous turn's crossing (the `scripted_upkeep_tutor` digit widened to a plan pin per
     upkeep-step ordinal). An unpinned step gets a live searched solve (the RealStutNode resolution-node pattern).
   * **Rollout:** BoundaryFan digits per step.
   * **Beyond the horizon:** the provider's upkeep playout order. This is the only permitted greedy.
   * **Paradox Haze:** P17's additional steps each re-run Braid (and War-Riders) and the plan.
   * **Duel:** upkeep casts must open the opponent's AfterCast window.
   * **Build order:** a byte-identical refactor of the tutor window first, then widen the menu.
2. **SC1 (README-B) extended: `{X}` instants on the opponent's turn (duel, W3).** `IsInstantBurn` and `IsInstantDraw`
   reject every `has_x` card, so Comet Storm, Explosion, Starstorm, Sphinx's Revelation, Drown and Stroke are never cast
   off-turn. Build one family with three members, one Option per X candidate (and per kick/target set):
   * burn: Comet Storm, Explosion (XBurnOptions);
   * sweep: Starstorm (SweepOptions, at AfterAttackers, AfterBlockers and EndStep);
   * draw: README-B's SC1.
3. **Split-card hand faces** (`split_face_name` / `split_parent_name`). This is the Commit // Memory aftermath link, but with
   the face castable from HAND, using the adventure plumbing (`Action::adventure`-style flag, face cost and resolution, an
   `#SF` key). The card goes to the graveyard, not into adventure exile. Off-stack MV comes from
   `split_combined_mana_value` (6).
4. **P12 producer: copy target spell** (`copy_target_spell_max_mv`). The goldfish/own-turn form is a searched copy rider on
   our own instant or sorcery cast, using `PushSpellCopies` and the apply_one SPELL-COPY block. The duel adds copying the
   opponent's burn (the ResolveChainCopy cross-state path) and copying the opponent's counterspell to counter it
   (AnswerOptions).
5. **Multikick extra targets** (`multikick_extra_targets`). A searched distinct-target set in the ReplicateTargetSets shape
   (identity classes, no cap but affordability) and one `PerformMultiTargetXDamage` resolver. Goldfish folds to K = 0
   (K = 1 in 2HG, to hit the second head).
6. Small params: `x_damage_all_creatures` (an X-aware `SweepDamageAmount`), `cast_draw_equals_x`, `cast_dig_mandatory`,
   `cumulative_upkeep_add_mana`.

## Engine-fix items (existing code that is wrong once these cards exist)

* **E-BR1 (correctness, both worlds): Braid's mana would leak into main 1.** Both end-of-upkeep clears are
  `if (echo_processed && UpkeepFloatClearEnabled())` (AIEngine.cpp ~1890, TurnSolver.cpp ~93420). The code comment states
  the premise "Nothing else floats mana during upkeep". Fix: add a per-step latch `upkeep_mana_floated` to the condition,
  and clear after the P21 plan.
* **P17 per-step trigger set misses cumulative upkeep.** `PerformUpkeepCumulativeGifts` runs in the first upkeep step only.
  CR 500.8 says it triggers in each step. This is latent for War-Riders and required for Braid + Haze.
* **E19 (kicked faces report the kicked MV):** Comet Storm's MV on the stack must be X+2. Expansion's MV <= 4 test reads it.
* **Muddle the Mixture's transmute** must read `ZoneManaValue` (6 for Expansion // Explosion), not the entry's printed
  Explosion cost (4 at X = 0). Commit // Memory's note says no off-stack reader was switched.
* **`CastKeysX` coverage:** verify that a custom-template {X} cast (Starstorm) writes `#XV`. If not, two X sweeps fold
  into one plan.
* **Proliferate beneficial-candidate test** (README-B engine item 3): admit Braid's add-mana age counters. This is the same
  soundness as the deck provider's `DomAxis::AgeCounters` = MoreDominates.
* **Duel hook on upkeep casts:** the `CastUpkeepTutor` path (`m_ai.CastUpkeepTutor` + `ResolveStack`) must fire the
  AfterCast window like a main-phase cast does.

## USER questions (defaults taken; nothing waits on them)

1. **P21 window gate.** Should the upkeep instant window open only when upkeep mana is floating (Braid) or a tutor-to-top
   instant is payable? Argument for the gate: without floating mana, an upkeep cast spends the same lands as a main-phase
   cast but with strictly less information, since the draw is unseen. So in expectation it is weakly dominated
   (non-clairvoyant), but it is not provably dominated card for card. For example, an upkeep Impulse sees cards 1-4 where a
   main-phase Impulse sees cards 2-5. The gate removes "Impulse in an upkeep with no Braid mana" from what can be found.
   * Without the gate, every instant deck in the repo gets an extra upkeep frame every turn.
   * **Default: gated** (floating pool or tutor-to-top). Being a removal of findable lines, it needs your agreement under the
     12-22 prune rule. If you disagree, the window opens whenever a payable instant is in hand.
2. **Cast order (USER-owned): full draft, one card per position.** It applies to main-phase plans and to the canonical
   order of the P21 upkeep plan. Expansion is a rider on the spell it copies, so it has no position. Rationale:
   * engine permanents first: Braid starts counting next upkeep; Haze doubles it; Anvil goes before the instants it
     discounts;
   * then tutors and digs;
   * then draw before burn (enabler before payoff), with the X burn last so its X takes what is left;
   * removal last: the deck has no attackers to clear for.

   1. Braid of Fire
   2. Paradox Haze
   3. Semblance Anvil
   4. Muddle the Mixture (transmute; the counter mode is duel-only)
   5. Enlightened Tutor
   6. Impulse
   7. Sphinx's Revelation
   8. Drown in Dreams
   9. Expansion // Explosion (Explosion)
   10. Lightning Bolt
   11. Comet Storm
   12. Cyclonic Rift
   13. Starstorm

   **Beyond-horizon upkeep playout order** (the provider default, part of the same review): Explosion at the face, then
   Comet Storm at the face, then Sphinx's Revelation, Impulse, Starstorm cycling, Karn's Bastion; otherwise hold.
   **Default: this draft**, until you amend it.
3. **Main 1 vs main 2 (USER-owned).** The deck has no creatures and nothing combat-dependent, so main 1 and main 2 are
   identical in goldfish. **Default: every cast in main 1** (a deck-level fold). In the duel, holding mana for the
   opponent's turn is the H0-H6 hold-vs-deploy question, which this does not change.
4. **Discard buckets (USER-owned).** Hand-size discard is rare here: Reliquary Tower is in the list, and the deck draws
   mostly through instants. Draft, best kept first:
   * lands while under 6 on the battlefield;
   * Braid of Fire (first copy);
   * Paradox Haze;
   * Explosion;
   * Comet Storm;
   * Lightning Bolt;
   * Sphinx's Revelation;
   * Impulse;
   * Enlightened Tutor;
   * Semblance Anvil;
   * Starstorm (cycler);
   * Muddle the Mixture;
   * Drown in Dreams;
   * Cyclonic Rift (goldfish dead);
   * extra Braids;
   * extra lands.

   In the duel, Starstorm and Cyclonic Rift move up against creature decks. **Default: this draft** until you review it.

## Information (not questions)

* **Braid's pay/sacrifice is never prompted.** Paying only adds mana: there is no mana burn and nothing rewards a
  sacrifice, so it is a sound dominance fold. The War-Riders prompt shape exists if you ever want the choice shown.
* **Impulse's bottom order is folded to look order.** It becomes observable only if the library is drawn down to those
  cards. That is possible but rare here (big Explosion / Sphinx's Revelation draws with Reliquary Tower).
* **Starstorm in goldfish is clock-inert as a sweeper** (no own creatures, spawns are inert). Its goldfish value is
  cycling {3}, often with Braid mana. In the duel it is a one-sided instant sweeper, except under an opposing Opalescence,
  where our own Braid (2/2) and Haze (3/3) are creatures too. That is why X is a full searched range.
* **Comet Storm never kicks in 1-head goldfish** (sound fold). In 2HG one kick hits the second head.
* **Expansion copying an X burn never beats spending the mana on X** for face damage (2X <= X+2 at X <= 2). In goldfish its
  best use is copying Lightning Bolt. In the duel it can copy an opposing counterspell (all of Merfolk's are MV 2).

## How this deck plays (win plan; it drives the cast order)

* **Engine.** Braid of Fire (T2) gains an age counter at the start of every upkeep step and adds one {R} per counter, which
  must be spent inside that step on instants or instant-speed abilities. Paradox Haze on ourselves gives a second upkeep
  step each turn. Braid then gains two counters a turn, and each step has its own pool: k, then k+1. Karn's Bastion
  ({4},{T}: proliferate), activated in step 1 with Braid mana, adds another counter before step 2. Semblance Anvil
  imprinting an instant makes every instant {2} cheaper (applied after X, so +2 X).
* **Finding the pieces.** Enlightened Tutor puts Braid, Haze or Anvil on top (cast in upkeep, via the existing window).
  Muddle the Mixture transmutes for an MV-2 card (Braid, Impulse, Cyclonic Rift). Impulse, Sphinx's Revelation, Explosion
  and cycling (Starstorm, Raugrin Triome) dig.
* **Goldfish kill.** X burn to the face out of the upkeep pools plus the lands: Explosion (X damage and draw X), Comet Storm
  (X), and Lightning Bolt (3 each, 4 copies, copyable by Expansion). The kill is roughly the turn the upkeep pools plus
  lands reach about 20 total damage. That should be around T5-T6 with Haze and T6-T7 without (an estimate, not measured).
  Without P21 the deck has no engine at all: every Braid is blank and the deck is a pile of X spells cast off lands.
* **Duel (control).** Removal and interaction early: Bolt, Comet Storm (multi-target), Starstorm (one-sided sweeper),
  Cyclonic Rift (overload), Muddle the Mixture (counter), and Expansion (copy their counterspell or burn). Sphinx's
  Revelation buys life against Burn. Then the Braid engine closes with X burn. The off-turn windows (SC1 extended, W3) are
  most of the instants' duel value.
* **Cost risk for the suite gate.** A large Braid with Haze means two upkeep plans a turn over big pools. Check the census
  before the 3x-Hinata gate measurement, and price the upkeep frame (`ChargeDecisionUnits`) rather than capping it.

## Drafts

`braid-of-fire.json`, `starstorm.json`, `comet-storm.json`, `expansion-explosion.json`, `impulse.json` (all in this
directory). All five of my cards are done, so no handoff is needed.
