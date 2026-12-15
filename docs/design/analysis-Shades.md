# Analysis ledger -- Shades

Worktree: `.claude/worktrees/shades` (`wip/shades-analysis`), started 2026-12-14 from shared
`4d80121b3`. The deck file was copied from the primary checkout's untracked
`decks/Shades/Shades.cod` (the original is left in place).

Deck (60): 4 Nirkana Revenant, 4 Crypt Ghast, 3 Gauntlet of Power, 2 Liliana of the Dark Realms,
4 Dark Ritual, 4 Exsanguinate, 1 Diabolic Tutor, 2 Increasing Ambition, 1 Sol Ring, 2 Phyrexian Arena,
4 Wayfarer's Bauble, 2 In Garruk's Wake, 3 Myriad Landscape, 2 Thoughtseize, 1 Hymn to Tourach, 21 Swamp.

Plan of the deck: mono-black Swamp mana doubling (Crypt Ghast / Nirkana Revenant "whenever you tap a
Swamp for mana, add an additional {B}", Gauntlet of Power on black, Liliana's -6 emblem) into a large
Exsanguinate; Nirkana's {B}: +1/+1 is a second mana sink; extort drains per spell.

## Checkpoint (update after every milestone)

- 2026-12-14 ~23:45 UTC: Stage 1 coverage run on `4d80121b3`. 7 cards missing: Nirkana Revenant,
  Crypt Ghast, Exsanguinate, Diabolic Tutor, Increasing Ambition, Wayfarer's Bauble, In Garruk's Wake.
  Already implemented (full): Gauntlet of Power, Swamp, Liliana of the Dark Realms, Dark Ritual, Sol Ring,
  Phyrexian Arena, Myriad Landscape, Thoughtseize, Hymn to Tourach.
  Scryfall JSON cached in the primary checkout's `logs/shades/scry/` (gitignored).
  Stage 2 launched as ONE serial integrator agent in this worktree (single agent: every CardParams
  field is a near-full rebuild and the 10 GB box serialises builds on `build/.heavy.lock`).

- 2026-12-15 ~00:40 UTC: all 7 cards implemented in one batch (4 new CardParams: extort,
  x_drain_each_opponent, tutor_count_from_graveyard, destroy_opp_creatures_planeswalkers), ShadesProvider routed
  first, unit tests in test/unit/test_shades_cards.cpp. Building `mtg` (log logs/shades/build1.log).

## Cards (Stage 2)

| card | tier | params / engine work | 2nd main | viewer bucket | status |
|---|---|---|---|---|---|
| Nirkana Revenant | 1 | `land_tap_bonus` 1 / subtype Swamp / produces B / `land_tap_bonus_you_only` (Nissa's "you tap" filter; the passive opponent never taps, so the symmetric reading is identical); `firebreathing_cost` {B} + power 1 + tough 1 | no | A: the pump is a main_phase/combat activation (existing firebreathing), no new choice | implemented |
| Crypt Ghast | 3 | `extort` (NEW): cast trigger per instance per spell (FireOnCastTriggers -> ResolveExtortTrigger), {W/B} real hybrid, DrainEachOpponent; searched pay pin + extort axis (below); same Swamp `land_tap_bonus` | no | B-reuse: the `dig` yes/no (Visionary shape), new wording in linebuild.js digPrompt; DECISIONS.md row; audit manifest `extort -> dig` | implemented |
| Exsanguinate | 2 | `x_drain_each_opponent` (NEW): DrainEachOpponent(X) both worlds; CollectActions X branch (full 0..max incl. same-plan producers + in-hand rituals; sound lethal fold); GenericProvider::XCandidates full range | no | A: X = main_phase plan variants, every X 0..max in human play; manifest MAINPHASE row | implemented |
| Diabolic Tutor | 1 | Demonic Tutor params (`tutor_to_hand`, `tutor_types` [], `tutor_shuffle_after`) | no | A: tutor axis / tutor prompt | implemented |
| Increasing Ambition | 3 | tutor params + `flashback_cost` {7}{B} + `tutor_count_from_graveyard` 2 (NEW): PerformTutorCountFromGraveyard (package, one shuffle) keyed on cast_with_flashback / from_graveyard; flashback pair axis (every multiset of 2); package keyed in both plan signatures; rollout + executor carry the graveyard cast's target (param-gated) | no | A (hand: tutor) + B-reuse (graveyard: `dragon` multi-pick "exactly 2 cards to HAND", short pick topped up; index.html "exactly" wording; DECISIONS.md row; manifest `-> dragon`) | implemented |
| Wayfarer's Bauble | 2 | existing SacLandSearch params on an artifact; CardHasPostEntryActivation clause so a cast Bauble can crack the same main (site 9) | no | A: `tutor_etb` / landsearch verb | implemented |
| In Garruk's Wake | 2 | `destroy_opp_creatures_planeswalkers` (NEW): ResolveDestroyOppCreaturesPlaneswalkers (Calming Verse simultaneous-destroy halves) both worlds; EvalCard 0 | no | none (untargeted); manifest MAINPHASE row | implemented |

### Extort: the search representation

- Each extort trigger is one slot on the shared Mihail/Visionary pin (`Plan::mihail_pay_choice`, ordinal stream
  `GameState::scripted_mihail_trigger_ordinal`). Unpinned (the base plan) = decline every trigger inside the window.
- `AppendSubdecisionAxes` (TurnSolver.cpp, "EXTORT") adds, per plan, the variants "pay the LAST m triggers",
  m = 1..bound (bound = sum over the plan's casts of the extort instances live at that cast). Sound latest-m fold:
  identical triggers; within a main phase paying later is never worse on mana (leftover floats, the pool only grows
  or is spent by the fixed casts) nor on the opponent's life (no reader before the win check); our life is guarded:
  when own death is live and life <= the plan's possible self loss (+3/action margin), that plan gets the full
  2^bound fan. `MTG_EXTORT_LATEST_FOLD=0` = always the full fan (verification hatch).
- Beyond the horizon only (greedy playout / d0 runner) an unpinned trigger pays when spare (PayDrawPlayoutSpare,
  `needs_library=false`; MarkPlayoutPayDraw marks extort plans).
- Human play: a yes/no prompt per trigger via the dig chooser ("Crypt Ghast (extort: pay {W/B} to drain 1)").
- Stands down beside a Mihail / Visionary / Well source (shared stream; no list runs both), and they beside it.

## Provisional deferrals (need USER sign-off)

(none yet)

## Approved deferrals

(none)

### Checkpoint 2026-12-15 (integrator handoff)
- `mtg` + `mtg-analyze` Release build: **OK** (EXIT 0, `logs/shades/build1.log`; only a pre-existing deprecated-enum warning in DecisionProviders.cpp, not from this change).
- `scripts/audit_card_costs.py`: **rc=0**, 842/842 compared mana costs match Scryfall.
- `audit_viewer_decisions.py decks/Shades/Shades.cod --no-sweep`: clean (pre-build run).
- NOT yet run: mtg-test build + `test_shades_cards`, `audit_card_fields.py --update`/offline, Stage 3 coverage, `provider_audit.py --check`. Handoff: `logs/shades/integrator-handoff.md` (worktree).
