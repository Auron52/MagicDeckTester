# Research agent B: shared lands and blue cards (batch 5)

Decks: Braid of Fire (BoF), Esper Curse Control (ECC), Reduce Cost Instants (RCI). Code read on `wip/ctl-premerge`
e869c4072. Drafts only: no `src/` or `cards.json` edits. Every draft's cost, types and pre-bracket oracle text match
Scryfall (checked locally against a fresh fetch; the shared `scryfall_check.py` run is still the parent's step).

## Cards and tiers

| Card | Decks | Tier | Route |
|---|---|---|---|
| Glacial Fortress | BoF, ECC | 1 | Check land: `checkland_subtypes [Plains, Island]` (the Sulfur Falls shape) |
| Raffine's Tower | RCI | 1 | Triome shape: Plains Island Swamp, `enters_tapped`, `cycling_cost {3}` |
| Spara's Headquarters | RCI | 1 | Triome shape: Forest Plains Island, same params |
| Sphinx's Revelation | BoF, RCI | 2 | `draw_x` + new `draw_x_gain_life_x`. Duel end-step cast needs SC1 |
| Karn's Bastion | BoF | 2 | New `PermAbilityMode::TapProliferate` (`tap_proliferate_cost {4}`) on Bloated Contaminator's proliferate primitives |
| Drown in Dreams | BoF | 2/3 | P4 modal mask + two X modes (`TargetPlayerDrawsX`, `TargetPlayerMillsX`, `modal_mill_x_multiplier 2`). The commander clause is inert by the rules |
| Cyclonic Rift | BoF, RCI | 3 (small) | Single target reuses Sink into Stupor's `bounce_opponent_nonland_permanent`. OVERLOAD is new: an `overload_cost` alternative-cost face "(Overloaded)" on the Entwine face route, plus `PerformBounceAllOppNonland` |

No deferrals. Nothing is Tier 4.

## Shared cores (name these in the integration packages)

- **SC1: the END-STEP X-INSTANT option (duel).** `OwnActionOptions` (b) `IsInstantDraw` rejects `{X}` cards
  (OpponentResponses.cpp ~2512), and `ModalOptions` has no X axis. So Sphinx's Revelation, Drown in Dreams and Stroke of
  Genius are never cast draw-go, and neither is agent A's Comet Storm if it goes the same way. Proposed fix: one Option per
  X candidate (`DrawXCandidates` self; the new mill set for Drown). `spell_def` is set so the active side may counter.
  `resolve_own` handles our draw; `resolve` on the active state handles an opponent target.
- **SC2: the UPKEEP action window (owned by agent A, Braid of Fire).** Braid's cumulative-upkeep `{R}` empties at the end of
  the upkeep (`MTG_UPKEEP_FLOAT_CLEAR`). Paradox Haze adds a second upkeep. Lines that must be findable there: Karn's
  Bastion's `{4}` proliferate on Braid (compounding across Haze's extra upkeep), and the X of Revelation, Drown and Comet
  Storm. If the window lacks these actions, the deck's engine line is unfindable.
- **SC3: activated proliferate.** Factor `FireCombatDamageProliferate`'s human-chooser and menu-rank block into a shared
  `ChooseProliferateSubset`, used by both sources. Widen the combat-only `deck_has_combat_proliferate` gate for key and eval
  readers. `ApplyProliferate` already increments `Permanent::age_counters`, so agent A must model Braid's counters there.
- **SC4: modal X.** Thread `chosen_x` into `ResolveModalSpell` and give modal casts an X axis. Drown is the only user today.
- **SC5: overload face.** An alternative-cost face on the kicked/Entwine axis (`KickedFaceFor`). The face cost replaces the
  printed cost, reducers apply (CR 601.2f), and it is never offered on a free or other alt-cost cast (CR 118.9a). The
  viewer verb is "overload", not "kick". Evacuation (agent F) is a sibling mass-bounce resolver.
- **SC6: opponent-library dealing.** Add Drown's new X modes to `GoldFishRunner`'s opponent-library scan (~670) and to
  `DuelChannel::ReadsOpponentLibrary` (~157).

## Engine-fix items (beyond the per-card params)

1. SC1 end-step X-instant option (Revelation, Drown, Stroke of Genius; check Comet Storm with agent A).
2. SC2 upkeep window must list `TapProliferate` and X instants (agent A owns the window).
3. `ProliferateCandBeneficial`: admit AGE counters on our permanent whose cumulative upkeep is a mana ADD (Braid). This is a
   sound dominance fold, default ON. Other age counters stay unproven.
4. Modal duel menu partial "the opponent as the draw target" (R4 `window_x_op`): this must be lifted for Drown's
   opponent-target modes at the end step. Otherwise those modes are own-turn only.
5. Overloaded Rift in the duel: a new option beside Sink's in `OwnActionOptions` (c) (EndStep, AfterAttackers). Also
   verify that an own-turn bounce crosses the duel channel. If not, add a "return every nonland permanent you control"
   channel effect.
6. Sound identity folds, default ON: no overloaded-Rift or single-target variant without an opposing nonland permanent; no
   Bastion activation without a counter anywhere; X=0 of a draw/mill spell where the deck has no cast-count reader.
7. Viewer: `tapprolif=` board verb; `x_value` new `x_kind`s for modal X; "overload" verb label; DECISIONS.md rows (the P4
   modal plan variants also lack a DECISIONS.md row today).

## Information (not questions)

- Cyclonic Rift is a faithful dead card in goldfish: the passive opponent has no nonland permanents, so it cannot be cast
  single-target, and the overloaded cast is a no-op. This is the Memory Lapse status. Its value is duel-only (or
  control-scoring injection, if that ever gives the opponent a board).
- Sphinx's Revelation's life gain is inert in goldfish and live in the duel.
- Drown in Dreams' "choose both" commander clause can never apply (no commander in Standard 1v1, 2HG or goldfish).

## USER questions (each with the default taken; nothing waits on them)

1. **Drown in Dreams: prune self-mill?** Milling ourselves is legal, and BoF has no graveyard payoff, so it is almost
   always dominated. It is not provably dominated, though, so it can only be removed as a lossy provider prune, which needs
   your agreement plus data. **Default: not pruned.** Self-mill stays on the searched menu with the small X set
   {1..3, half, library cap}.
2. **Drown in Dreams in BoF: finisher or card draw?** You run one copy. Do you mean it as a deck-out finisher (mill 2X or
   draw-X at the opponent) or as an instant Stroke for ourselves? This only changes the cast-order and discard placement
   drafts, not what is searched. **Default: both modes and both targets searched. Cast-order placement next to Sphinx's
   Revelation (a draw spell).**

## Drafts

`glacial-fortress.json`, `raffines-tower.json`, `sparas-headquarters.json`, `karns-bastion.json`,
`drown-in-dreams.json`, `sphinxs-revelation.json`, `cyclonic-rift.json` (all in this directory). All cards are done;
no handoff needed.
