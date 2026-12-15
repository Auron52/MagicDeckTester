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

## Stage 5f: the search blow-up (fixer, 2026-12-15)

Repro: `mtg decks/Shades/Shades.cod --games 1 --seed 9008 --game-index 7 --depth 3 --budget-ms 10 --threads 1`
(`MTG_RSS_CAP_GB=2`). gdb at 1 GB RSS: `AppendSubdecisionAxes` copying Plans. `MTG_AXIS_CENSUS=1` (new diagnostic,
default off) prints the plan count in/out of `AppendSubdecisionAxes` and per axis.

Root cause 1 -- the EXTORT axis's low-life guard (TurnSolver.cpp, "EXTORT"): `self_loss` took a conservative
3 life per ACTION, so at life 16-20 every plan of 5+ actions was "at risk" and got the full 2^bound binary fan
(bound 10-13 with two Ghasts): 20,762 base plans -> millions of variants, 2.5 GB in 4 s.
Root cause 2 -- the base lists themselves: Thoughtseize at OURSELVES fans one variant per own nonland name
(7 per copy), two Exsanguinates fan X x X, and Diabolic Tutor / Ambition (hand) target axes x the Ambition
flashback package axis x the extort axis multiply (one d3 node: 1,975 bases -> 388,741 plans).

Fixes (all gated on Shades-only params / ShadesProvider; no other deck's play can move):
- EXTORT SEGMENT FOLD (engine, replaces the binary fan; `MTG_EXTORT_LATEST_FOLD=0` = full fan hatch): slots cut at
  every predicted self-loss moment (a cast's Phyrexian / pay-X life BEFORE its triggers, its lose_life_on_resolve
  AFTER them; every cast boundary when an incidental life-cost card is in reach: `ExtortIncidentalLifeCost`);
  only per-segment COUNTS matter, paid on each segment's last slots. With no reachable self loss (own death not
  live, or life > the plan's predicted loss, now exact: no 3-per-action margin unless an incidental source exists)
  it is one segment = the old latest-m fold. Sound: identical triggers; a later payment is never worse on mana;
  between loss moments only the count decides our life.
- EXTORT X-DRAIN ABSORPTION (engine; `MTG_EXTORT_XDRAIN_ABSORB=0` disables): with an Exsanguinate in the plan (the
  last one if two), payments at or before its triggers are matched or beaten by the same plan with a larger X
  (same mana, X generic, later spend), so only slots after it are fanned. Requires max X to bound the turn's mana:
  the Exsanguinate X branch now also credits a same-plan mana rock (Sol Ring) -- a completeness fix (an X only Sol
  Ring funds was never offered).
- SHADES SELF-DISCARD FOLD (ShadesProvider, `MTG_SHADES_DISCARD_PRUNE`, default ON): Thoughtseize / Hymn at
  ourselves only while a flashback card (Increasing Ambition) is in hand, and Thoughtseize then only bins it.
  Dominance argued for this card pool (no hand-size / graveyard / opponent-hand reader besides flashback).
- SHADES SINGLE-EXSANGUINATE FOLD (ShadesProvider, `MTG_SHADES_XDRAIN_SINGLE`, default ON): a two-Exsanguinate
  plan is dropped only when the list holds its sibling with ONE Exsanguinate at X = a + b + 2 (or the smallest
  lethal X), same land / other actions / decision fields; never at reachable-self-loss life.
- SHADES PLAN-LIST PRICE (`MTG_SHADES_PLAN_PRICE`, default ON, 256 plans/unit): the m1 plan list bills the decision
  budget (DecisionProvider::PlanListPricePer). Re-pricing only; inert at unlimited budget.
Disclosed limits: the trigger positions are PREDICTED from the plan's action order (the Visionary axis's
precedent), not observed (the Well axis's); an execution order that differs from it could misplace a segment
cut or the absorption boundary. `ExtortIncidentalLifeCost` is a maintained list.

Measured (one game per run, `--threads 1`, `MTG_RSS_CAP_GB=2`, seed 9001+gi, game-index gi%10; summaries in
`logs/shades/perf/`). Wall s / peak RSS / turns:

| gi | d3 b10 before | d3 b10 after | d5 b20 after |
|---|---|---|---|
| 0 | 0.81 / 71M / 5 | 0.87 / 67M / 5 | 2.70 / 86M / 5 |
| 1 | 0.60 / 103M / 7 | 0.78 / 95M / 7 | 1.50 / 97M / 6 |
| 2 | 22.93 / 273M / 6 | 21.85 / 238M / 6 | 31.82 / 453M / 6 |
| 3 | 0.63 / 62M / 6 | 2.73 / 73M / 6 | 6.19 / 72M / 6 |
| 4 | 35.90 / 426M / 8 | 46.01 / 224M / 7 | 41.31 / 226M / 7 |
| 5 | 19.34 / 154M / 7 | 27.42 / 98M / 7 | 55.98 / 109M / 7 |
| 6 | 2.80 / 109M / 6 | 3.32 / 77M / 6 | 5.14 / 82M / 6 |
| 7 | OOM 3.08G @4 s | 60.16 / 1.36G / 7 | 116.73 / 1.36G / 7 |
| 8 | 5.60 / 148M / 5 | 7.46 / 114M / 5 | 13.69 / 166M / 5 |
| 9 | 5.05 / 315M / 7 | 38.23 / 185M / 8 | 45.36 / 191M / 7 |
| 10 | 5.04 / 216M / 6 | 15.79 / 113M / 6 | 35.19 / 117M / 6 |
| 11 | 4.19 / 147M / 6 | 3.79 / 74M / 6 | 6.42 / 74M / 6 |

The OOM is gone and RSS is bounded (worst 1.36 GB), but wall is NOT tamed: several games still take 20-117 s at a
10-20 ms budget (play differs after the fix, so per-game walls are not paired). The remaining multiplier is the
Diabolic Tutor / Ambition hand-target axis x the Increasing Ambition flashback 2-card PACKAGE axis
(TutorMultisetOptions, ~100 multisets) x extort latest-m: one d3 node 1,344 bases -> 181,200 plans
(gy_pkg 148,070). OPEN, proposed sanctioned shapes: (a) budget-staged waves for the graveyard package on the
revwave precedent (`PlanMaxWave` / `HandHoldsPackageTutor`), (b) a lazy extort fan (PbLazy, `kFanPayDraw`-style),
(c) an extort affordability bound (m <= the plan's mana upper bound minus its cost; sound). A lossy Ambition
package restriction would be a USER-owned prune (default OFF).

Unit tests (mtg-test built in this worktree, 2026-12-15): `test_shades_cards.cpp` 12/13 cases pass (534/535
assertions); related suites (black_drain*, bloodsun_revelation, clerics_well, elves_provider, wellwisher_elves,
x_hydras: 139/139; Liliana / Visionary / Well / Revelation / Myriad / Evolving Wilds / Calming Verse / Gray Merchant /
flashback / CastFromGraveyard name filters: 96/97, the one failure being the Shades case below) pass.
OPEN DEFECT (Shades provider, self-discard fold): "Shades provider: self-target discard only to bin a flashback
card" fails at `self_amb`. With 3 Swamps + Thoughtseize + Exsanguinate + Increasing Ambition in hand,
CollectActions DOES emit Thoughtseize/pt0/tutor=Increasing Ambition, and `MTG_SHADES_DISCARD_PRUNE=0` gives a plan
with it, but with the fold ON no such plan reaches `ShadesProvider::PlanListAdmit` (instrumented: the admit only
ever sees tutor=Exsanguinate self plans). So the line is lost UPSTREAM of the admit while the fold is on -- most
likely a plan-level dedupe/representative choice that merges the self-target variants and keeps the
Exsanguinate-target one, which the admit then drops. Until fixed, the fold can remove the only legitimate
self-Thoughtseize line (bin Ambition for flashback); `MTG_SHADES_DISCARD_PRUNE=0` restores it.

## Provisional deferrals (need USER sign-off)

(none yet)

## Approved deferrals

(none)

### Checkpoint 2026-12-15 (integrator handoff)
- `mtg` + `mtg-analyze` Release build: **OK** (EXIT 0, `logs/shades/build1.log`; only a pre-existing deprecated-enum warning in DecisionProviders.cpp, not from this change).
- `scripts/audit_card_costs.py`: **rc=0**, 842/842 compared mana costs match Scryfall.
- `audit_viewer_decisions.py decks/Shades/Shades.cod --no-sweep`: clean (pre-build run).
- NOT yet run: mtg-test build + `test_shades_cards`, `audit_card_fields.py --update`/offline, Stage 3 coverage, `provider_audit.py --check`. Handoff: `logs/shades/integrator-handoff.md` (worktree).
