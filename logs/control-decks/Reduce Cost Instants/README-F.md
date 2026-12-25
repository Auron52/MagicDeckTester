# Reduce Cost Instants: Stage-2 research, agent F

Cards: Rewind, Unwind, Perplex, Arcane Denial, Exclude, Snap, Evacuation (drafts in this folder, one JSON
each). Main deck: Rewind x3, Unwind x1, Perplex x1, Arcane Denial x1. Sideboard (Cunning Wish targets): Rewind,
Unwind, Exclude, Snap, Evacuation (one each). Code read on `wip/ctl-premerge`. Two dependencies are not on it yet:
the exact-affordability fix (6da373704, on `wip/duel-stage3-stack`) and the W3 exchange (`wip/w3-r3`,
`wip/w3-r45`). Every duel closure below follows their contracts: the real payer, pay bodies that return success,
and `resolve` / `resolve_own` / `res_choices` that run only on resolution.

## Tiers

| Card | Tier | Needs |
|---|---|---|
| Exclude | 1 | data only: Hard counter + `draw 1` + `counter_target_spell_types ["Creature"]` (the Dismiss and Muddle pieces, both on premerge). C3 for completeness |
| Evacuation | 2 | goldfish: data (`bounce_all_creatures`, the Whelming Wave path; checked: neither resolution chain is gated on card type). Duel: C7 |
| Rewind | 2 | C1 (`untap_lands_on_resolve 4`) + C3 |
| Unwind | 2 | C1 (3) + C2 (`["Card","-Creature"]`) + C3 |
| Snap | 2 | C1 (2) + C6 (Boomerang's `bounce_target_permanent` with `targeting: creature`) |
| Perplex | 2 | transmute is data. Counter needs C4. Analyzer fix E8 |
| Arcane Denial | 3 | C5 (delayed next-upkeep draws, both worlds, both duel sides, forecast, state hash) |

Nothing is Tier 4, and nothing is deferred.

## Cost reduction and exact affordability

The deck's only cost reducer is **Semblance Anvil x4**. When it imprints an instant (Mystical Teachings,
Waterlogged Teachings, a spare counter), instants cost {2} less per Anvil. The reduction comes off the generic part
only, floored at 0. Enlightened Tutor, Whir of Invention and Perplex's transmute all find the Anvil. The reduction is in
`EffectiveSpellCost` (ManaPayment.cpp clause (4)), and through `EffectiveSpellCostFor` (WP-C1) it reaches every
duel response cast site. So the discounted price is offered on the opponent's turn too, and the real payer
(`PayMana` on a trial copy) decides affordability. Coloured pips are never reduced.

| Card | Printed | 1 Anvil | 2 Anvils | Untap on resolve | Net mana with 1 Anvil |
|---|---|---|---|---|---|
| Rewind | {2}{U}{U} | {U}{U} | {U}{U} | 4 | +2 |
| Unwind | {2}{U} | {U} | {U} | 3 | +2 |
| Snap | {1}{U} | {U} | {U} | 2 | +1 |
| Arcane Denial | {1}{U} | {U} | {U} | - | -1 |
| Exclude | {2}{U} | {U} | {U} | - | -1 |
| Perplex | {1}{U}{B} | {U}{B} | {U}{B} | - | -2 (transmute {1}{U}{B} is never reduced: it is an activated ability) |
| Evacuation | {3}{U}{U} | {1}{U}{U} | {U}{U} | - | -3 |

Perplex's {B} needs a black source: Watery Grave, Raffine's Tower, Dimir Aqueduct, or a Polluted Delta fetching one of
the first two. Only the real payer may decide whether it can be paid. Under an Anvil the untap counters return more
mana than they cost. That is what the C1 planner census must credit.

## Shared cores

- **C1 UNTAP-ON-RESOLVE** (Rewind 4, Unwind 3, Snap 2, and Frantic Search 3 in the sideboard; the Frantic draft
  independently chose the same param name). New param `untap_lands_on_resolve`. The body is the existing
  `EtbUntapLands`. It applies only when the spell RESOLVES: in `CastAndResolveRemand` for the goldfish counter rider,
  in the removal-bounce resolution plus its rollout twin for Snap, and in the instant/sorcery resolution tail for
  Frantic Search.
  - **Planner census.** Every `etb_untap_lands` reader that treats it as a MANA REFUND must switch to ONE shared
    predicate. My drafts call it `LandUntapRefund`; the Frantic draft calls it `UntapsLandsOnArrivalOrResolve`. Pick
    one name. Readers that treat it as an ETB TRIGGER stay as they are.
  - The rider variant carries the refund as a `ritual_float` credit. Use the tap-ahead-into-float shape.
  - **Duel.** Untap our PROJECTIONS in X's state, because `Unusable` reads them, and mirror the untap in our own
    state. Every later window of the turn must see it.
  - **Viewer.** The land choice is USER Q1.
- **C2 COUNTER TYPE NEGATION.** `CounterTargetTypeOk` switches to `DigFilterMatches` semantics (`-Name` excludes), so
  `["Card","-Creature"]` means noncreature. Muddle's filter stays byte-identical.
- **C3 COUNTER WITH EXTRAS vs a can't-be-countered spell.** Rewind, Unwind, Exclude, Arcane Denial and Dismiss still
  target and resolve. The counter does nothing, but the untap, draw or delayed draws still happen. Offer the counter
  with `counter = None`.
- **C4 UNLESS-DISCARD-HAND** (Perplex). New param `counter_unless_discards_hand` and a new CtrKind.
  - The countered spell's controller decides, as a searched answer: discard the whole hand through the shared discard
    path, or lose the spell. That is a synthesized answer beside "pay {N}" at cap 2, and a `ResChoice` with
    `stops_counter` under W3.
  - Sound fold: Perplex is never offered against an empty-handed controller.
- **C5 DELAYED NEXT-UPKEEP DRAWS** (Arcane Denial). New Player pending-draw fields, set on resolution.
  - `ResolvePendingUpkeepDraws` runs at the top of `GameEngine::UpkeepStep` and at the same point in
    `SimulateEndAndStartNextTurn`, following the Asylum Visitor lockstep pattern.
  - In the duel, both sides' own states are resolved at each turn's upkeep. The "up to two" choice belongs to the
    drawing player.
  - The forecast must apply the pending draws, and the memo and transposition keys must include them.
- **C6 SNAP SCOPE.** `BounceScopeOf`: `bounce_target_permanent` with `targeting == Creature` gives `AnyCreature`. The
  duel instant-bounce menu's target filter becomes `BounceTargetLegal(scope)`. Reusing `bounce_target_permanent`
  keeps `IsExileRemoval` correct; a new param would be misread as exile.
- **C7 DUEL INSTANT MASS BOUNCE** (Evacuation). A new opponent's-turn option class, offered after attackers and at
  the end step. It needs both closures: `resolve` bounces X's creatures, and `resolve_own` bounces ours (tokens
  cease). Bounced attackers leave combat. Give it a predicate so Cyclonic Rift's overload can reuse it.

Reused unchanged:
- the goldfish self-target counter rider (`Action::remand_by`, `CastAndResolveRemand`)
- CtrKind::Hard with `draw` in `resolve_own`
- `counter_target_spell_types`
- transmute (the Channel kind)
- `bounce_all_creatures`
- WP-C1 caster-aware costs
- the exact payer
- the W3 `ResChoice` and exchange

## Engine-fix items (integration order)

1. **E1 = C1** is the largest item. Do the census with `grep -n etb_untap_lands src/ai` and classify every site.
   - Check whether `EtbUntapLands`' Cloud-specific extras (the {C}-starved promotion, the HumanUntapNeedScope colour
     divert) are generic enough to reuse. If not, split the body.
   - Also confirm that the owner-state reconstruction for a later window in the same turn replays `resolve_own` ops.
2. **E2 = C2** (Unwind). Also add a loader check that each type name is valid.
3. **E6 = C6** (Snap).
4. **E3 = C3** (all four counters with extras).
5. **E4 = C4** (Perplex), plus `IsInteraction`.
6. **E8 = analyzer.** EquivalenceDiscovery's by-construction merge of goldfish_inert cards must exclude a card with
   `transmute_cost`. Otherwise Perplex, a tutor for the Anvil, lands in the same dead-card bucket as Memory Lapse.
   No existing deck has such a card, so nothing moves. The cycling half is USER Q4.
7. **E7 = C7** (Evacuation in the duel).
8. **E5 = C5** (Arcane Denial): fields, lockstep hook, duel turn boundary, forecast, hash.
9. **E9 = check.** On the integration base, CtrKind::Hard reads `params.draw` in all three menus (CounterOptions,
   AnswerOptions and the W3 ExchangeMenu). Exclude depends on it.
10. **Viewer.**
    - The untap-land chooser (USER Q1).
    - Arcane Denial's `may_draw_upkeep` x_value kind.
    - Perplex's "discard your hand" answer label.
    - Registry rows in `tools/play/DECISIONS.md` and MANIFEST rows for: `untap_lands_on_resolve`,
      `counter_unless_discards_hand`, `delayed_draw_next_upkeep`, `delayed_target_controller_may_draw_next_upkeep`.

Shared gaps, owned by the control-mode / W3 work and not by these cards:
- the own-turn search valuing mana held up for the opponent's turn (Rewind is the cleanest test case)
- the duel instant-bounce menus' limited windows (end step and after attackers only, and only the active side's
  permanents)
- re-priority in the end-step window

## Information (not questions)

- Exclude is a faithful dead card in goldfish here, because the list casts no creature spells. Its type filter alone
  keeps it from ever being cast, so it needs no goldfish_inert flag.
- Two dominance folds, both sound under minimax: "up to N lands" is always taken in full, and the engine never untaps
  an opponent's land. A human chooser still offers every tapped land and lets the human stop early.
- The goldfish self-target riders for Rewind, Unwind and Arcane Denial stay legal, searched lines. No provider
  restriction is proposed until a census shows what the extra action width costs.

## USER questions (each has a default; work proceeds on the default)

1. **Which lands an untap effect untaps.** This covers Rewind, Unwind, Snap and Frantic Search, plus Cloud of Faeries
   and Peregrine Drake. Engine play uses the existing `EtbUntapLands` yield order (highest per-tap yield first),
   treated as the mana-payment exemption.
   - Choice A, my default: also BUILD the human chooser. That means one board click at a time over every tapped land,
     a "done" button to stop early, and the yield-order pick as each default. The current `etb_untap_lands` viewer
     row is a disclosed gap, and this would close it.
   - Choice B, the Frantic Search draft's position: disclose the gap as bucket A and leave it.
   - Why it matters here: the lands differ in colour (karoos UB and GU, Raffine's Tower WUB, Spara's HQ GWU, the shock
     duals, Islands), so with three or more tapped lands the pick decides whether W (Sphinx's Revelation), B (Perplex,
     Curtains' Call) or G (Sprout Swarm) is available afterwards.
   - Separate question: should the engine SEARCH the untap set by land identity class instead of using yield order?
     Default: no. It stays the mana-payment exemption, which is how Cloud of Faeries and Peregrine Drake behave today.
2. **Arcane Denial's "may draw up to two" for an engine side.** Default: searched, with candidates in the order 2, 1,
   0 and 2 as the horizon default. Proposed prune, which needs your agreement plus data: always draw the maximum
   unless the library holds 2 cards or fewer. It is not a sound fold, because decking, hand size and discard payoffs
   exist.
3. **Perplex is goldfish_inert in its cast mode,** following the Memory Lapse and Miscalculation precedent. The only
   line this drops is a self-target in which we discard our own hand to fuel Dig Through Time's delve. That line is
   weak, but I cannot prove it dominated. Default: goldfish_inert. The alternative is a self-target rider in which we
   choose to discard or not (more code).
4. **A pre-existing flaw found while drafting E8.** The keep-model merge puts EVERY goldfish_inert card into one
   dead-card bucket, including ones with a live cycling ability (Miscalculation, and Forsake the Worldly in
   Unpredictable Cyclone). Default: fix only the transmute case now, which moves no artifact. The cycling case is left
   for your decision, because fixing it changes Cyclone's keep buckets and so its keep table.
5. **Ruling to confirm.** Can a controller with an empty hand "discard their hand" in answer to Perplex and so keep
   the spell? Default: yes, so the engine never casts Perplex against an empty hand.

Cards not done: none. All seven drafts are written.
