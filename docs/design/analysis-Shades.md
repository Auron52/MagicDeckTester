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

- 2026-12-15 ~04:30 UTC (fixer 2): self-discard fold fixed at emission (243e15b8f), extort affordability bound
  (243e15b8f), extort spare fold + plan price 4 (01b4ad642 + the PER=4 commit). d5 b20 12-game mean 16.3 s vs the
  ~17.2 s gate. Fold spot-check at d8 b0 clean. Remaining: the Ambition package wave (not built); suite entry and the
  3x cost check through `suite_gate.py --cost` (this table is single-game, not the pooled tier measurement).

- 2026-12-16 ~00:50 UTC (coordinator): LANDED 443abe115 on phase-1-2-deck-analyzer (push queue; full smoke under the lease
  311/311 PASS, 0 changed; check_gt_logs 1798 consistent; Windows CI green). GT accepted in all three tiers (26 keys);
  suite_gate --cost PASS 0.77x hinata. Primary checkout fast-forwarded + Release built; Shades is in the viewer (user's
  untracked primary Shades.cod moved to build/scratch/shades/primary-untracked-backup/, identical modulo CRLF).
  NEXT: Stage 5 (provider_audit --check, nonconv/fd-diverge, multi-depth, leaf_tiebreak_check, claude-play sweep, viewer
  decision audit + --verify-card, verify_deck.py --write-ledger), Stage 6 report.
  RUNNING (since ~00:55 UTC 12-16): a Stage 5 agent (Opus) doing all of the above; handoff file if it runs long:
  logs/shades/stage5-handoff.md. Coordinator then: relay results, re-accept Shades GT if a fix moved play, land via
  the push queue (slow box: join <= once per 4 h after the 00:26 landing), Stage 6 report to the user, delete the
  2-hourly status cron. SETTLED by the USER 2026-12-16: the tutor prune stays Exsanguinate/Nirkana/Ghast only ("I didn't name Gauntlet because it is generally inferior to the other 2. There are enough copies of the others to not need Gauntlet."); Liliana likewise excluded ("Liliana is also a slower card and unlikely to beat the other effects. I'm less certain of this one just because we could have games where we draw very few swamps and need her to get a consistent stream, but it still seems slow compared to playing doublers and also would rely on clairvoyance. (i.e. we know we won't be drawing swamps)"). OPEN: overnight d5 backstop
  block 30091 slowest 22.3 s (> ~15 s guide); unbudgeted CPU per unit ~10x calibration (metering follow-up).

- 2026-12-15 ~17:55 UTC (coordinator): HEAD 0568b5c7b (fixers 5+6 done; Stage 5f parts 5-6). All USER prunes plus the
  sound M3 / Gauntlet-black / opponent-discard folds are default ON; unit tests green (Shades 21/21, filters 761/761,
  pirates 20/20); Windows CI green on 50aa0a623 and 2af97c3ff. gi 35 recovers at d8 b0.
  - **Backstop screen 2** (final code, plan-work counted; logs/shades/backstop/screen2-summary.txt): 17 of 60 blocks
    abandoned a game at 2M units (~450-500 s each, so ~0.23 s per 1K units, ~10x the skill's ~45 s calibration --
    deferred metering question). Clean d3: 30041 (15.0 s borderline), 30081, 30091. Clean d5: 30041 only.
  - **Rows added to test/regression_cases.sh (uncommitted):** maps, smoke ENTRY (1001), regression ENTRY
    (2002/3003) + backstop d3 30081 / d5 30041, overnight ENTRY (4004-10010) + backstop d3 30091 / d5 30091 (d5
    slowest 22.3 s, the cheapest d5 block that finished every game; no second clean d5 block exists in 30001-30291).
  - **RUNNING:** `suite_gate.py --cost decks/Shades` (MTG_PGO=0, under the heavy lock), log logs/shades/costgate.log,
    rc in logs/shades/costgate.DONE.
  - **NEXT:** if <= 3x Hinata: full smoke (shared end-step code moved), then smoke/regression/overnight
    `--deck=shades,shades2hg`, inspect, accept, check_gt_logs, provider_audit --check, Stage 5, Stage 6, land.

- 2026-12-15 ~14:10 UTC (coordinator): HEAD 50aa0a623.
  - **Done:**
    - Smoke 303/303 byte-identical at 0d08c2b4b.
    - Stage 4 analyzer: the first run hit an RSS-cap abort (a plan-list blow-up) and was fixed by the package wave (ee78dac79). The re-run passed; the profile was committed in 2975dfff9. Discard analysis STATUS_QUO_OK, cost diagnostic COST_NEUTRAL.
    - Extort wave progressive, default ON (e0ec300e2).
    - Windows CI red on e0ec300e2 (test_pirates_provider.cpp:472, deck-routing table missing Shades) -> fixed in 50aa0a623, not yet verified locally or by CI.
    - Shared defect deferred: docs/design/self-discard-name-signature.md (0d08c2b4b).
  - **First budget-0 backstop screen** (old play, stopped early by the coordinator; logs/shades/backstop/*-preprune.txt): d5 b0 games are degenerate. 9 of 12 blocks abandoned games at 2M units, and CPU is not metered (s30131: 245K units / 1,037 s).
  - **USER RULINGS (2026-12-15, verbatim):**
    - "Please work to prune things for shades. You might need to prune the tutors in particular to get a doubler or an exsanguinate only. Nirkana Revenant is a good choice for doubler if we can spare the mana, since it can also hit the opponent. Crypt Ghast is the cheaper alternative."
    - "Liliana should always +1 on the first turn unless -3 is lethal."
  - **RUNNING:** the fixer-5 agent. It is building the tutor prune (MTG_SHADES_TUTOR_PRUNE, ON) and the Liliana first-turn +1 prune (MTG_SHADES_LILIANA_PLUS1, ON); looking for other prunes; metering plan-building at unlimited budget; running the wide A/B and the d8 b0 recovery checks; re-screening backstop blocks; and running the unit tests, including the CI fix. Handoff file if it stops: logs/shades/fixer5-handoff.md. Ledger section "Stage 5f, part 5".
  - **NEXT:**
    1. Add the rows from logs/shades/rows-draft.txt plus the screened backstop blocks to test/regression_cases.sh.
    2. Run `suite_gate.py --cost decks/Shades`.
    3. Run smoke, regression and overnight with `--deck=shades,shades2hg`, then accept, then `test/check_gt_logs.py`.
    4. Re-run smoke if any shared path moved.
    5. Stage 5: nonconv/fd-diverge, multi-depth, leaf_tiebreak_check, the claude-play sweep (~15-20 agents), the viewer audit with sweep, verify_deck.py.
    6. Stage 6 report.
    7. Land via push_queue (slow box: at most once per 4 h).
  - **OPEN for the user:** Gauntlet of Power and Liliana are excluded from the tutor targets (the user named only Nirkana and Ghast).
  - A 2-hourly session-only status cron is armed.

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
- SHADES PLAN-LIST PRICE (`MTG_SHADES_PLAN_PRICE`, default ON, 256 plans/unit; recalibrated to 4 in part 2): the m1 plan list bills the decision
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
RESOLVED in part 2 below (was: OPEN DEFECT, Shades provider, self-discard fold): "Shades provider: self-target discard only to bin a flashback
card" fails at `self_amb`. With 3 Swamps + Thoughtseize + Exsanguinate + Increasing Ambition in hand,
CollectActions DOES emit Thoughtseize/pt0/tutor=Increasing Ambition, and `MTG_SHADES_DISCARD_PRUNE=0` gives a plan
with it, but with the fold ON no such plan reaches `ShadesProvider::PlanListAdmit` (instrumented: the admit only
ever sees tutor=Exsanguinate self plans). So the line is lost UPSTREAM of the admit while the fold is on -- most
likely a plan-level dedupe/representative choice that merges the self-target variants and keeps the
Exsanguinate-target one, which the admit then drops. Until fixed, the fold can remove the only legitimate
self-Thoughtseize line (bin Ambition for flashback); `MTG_SHADES_DISCARD_PRUNE=0` restores it.

## Stage 5f, part 2 (fixer 2, 2026-12-15)

**Self-discard fold defect: FIXED (243e15b8f).** Root cause: `PlanSignatureFast` (TurnSolver.cpp, the `#PT` key)
keys a discard spell's player target but NOT the self-discard NAME, so plan dedup kept the first name variant in
hand order (Exsanguinate) and dropped Thoughtseize/pt0/Increasing Ambition; the old `PlanListAdmit` then dropped
the survivor. (The earlier note that `=0` gave an Ambition plan was wrong: with `=0` only the Exsanguinate-name plan
survives.) Fix: the name restriction moved to EMISSION (new hook `DecisionProvider::OffersSelfDiscardName`, default
true; CollectActions' Hymn/Thoughtseize block filters the names before building variants), so the only name offered
is the flashback card and the dedup has nothing to merge. `PlanListAdmit` keeps only the single-Exsanguinate verdict.
**SHARED PRE-EXISTING DEFECT (flagged, NOT fixed -- fixing it moves Donate's play):** any deck whose provider offers
every self-discard name (Donate's Thoughtseize; Shades with `MTG_SHADES_DISCARD_PRUNE=0`) can only ever reach the
FIRST nonland name of a self-Thoughtseize, because the signature does not key it.

**Extort affordability bound (`MTG_EXTORT_AFFORD`, engine, default ON; 243e15b8f).** A plan whose upper-bound mana
(pool now + floating + same-plan producers + Hinata ritual net + in-hand rock net, minus the casts' mana value) is
<= 0 gets no paying variant, and no variant pays more triggers than that bound. Sound: an unaffordable pinned payment
DECLINES at resolution (`ResolveExtortTrigger`: `TapForCostDirect` fails, return), so it is the base plan again (an
identity fold). Inert (no cut) for free / alternative / Phyrexian casts and any action but a cast, land drop, or
tapped land search. Census gi=9 d5 b20: 78K variants dropped game-wide.

**Extort spare fold (`MTG_SHADES_EXTORT_SPARE`, ShadesProvider via the new `ExtortSpareFold` hook, default ON;
01b4ad642).** With no reachable own death, a plan with no mid-line hand entry (tutor, Ambition, draw), no loyalty
activation and no land after its casts replaces its latest-m fan by ONE pay-when-spare variant (each trigger pays
while mana beyond the line's remaining cost is left). Dominance: in this pool spare mana after the line has no other
use. Fires rarely (gi=9: 141 of 10,383 extort inputs; most plans carry an Ambition/Tutor hand entry); paired d5 b20
A/B on 8 games neutral (`logs/shades/fix2/ab_spare`, every turn identical, wall within noise).

**Plan-list price calibrated: 256 -> 4 plans per unit.** Plan materialisation was billed at 1/256 unit, ~100x under
its wall cost (gi=7 d3 b10: one T7 decision 3.46M plans in 9 s; 48% of units spent after the budget). Paired d5 b20
A/Bs: PER 256 -> 1 mean 42.0 -> 16.9 s on 8 games with identical turns, but PER=1 costs gi=1 a turn (T6 -> T7; PER
4..256 keep T6). Final: PER=4.

**d5 b20, final defaults, 12 games** (`logs/shades/fix2/ab_per4`, A arm = PER 4; two games run concurrently):

| gi | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| wall s | 1.72 | 0.96 | 26.99 | 1.82 | 32.41 | 37.88 | 3.98 | 54.55 | 8.67 | 12.11 | 10.87 | 3.95 | **16.3** |
| turn | 5 | 6 | 6 | 6 | 7 | 7 | 6 | 7 | 5 | 7 | 6 | 6 | sum 74 |

Gate: 3x Hinata = ~17.2 s/game. Under it, narrowly.

Unit tests (full mtg-test at bb5334167): 4921/4921 cases, 3,861,526 assertions; Shades TU 15/15 (599). PER=1 would give 12.0 s at the cost of one turn on gi=1.

**gi=9 (seed 9010).** d3 b10 now T7 in 7.8 s (pre-fix 5 s / T7; after the first fixes 38 s / T8). d8 b0: T7 in 15.8 s,
so T7 is the unlimited-budget answer. The T8 was budget starvation at the T6 decision: with `MTG_EXTORT_AFFORD=0` the
T6 search runs out and casts Bauble + Exsanguinate X=7 at once (opp 10, win T8); with the bound it finds Increasing
Ambition (Swamp) + Gauntlet of Power, then T7 Exsanguinate X=15 (win T7).

**Fold soundness spot-check, d8 b0** (`logs/shades/fix2/folds/`; each column turns ONE fold off, `MTG_RSS_CAP_GB=2`,
`--threads 1`, two runs concurrent; base run separately, so wall is unpaired). Turn / wall / peak RSS:

| gi | base (all ON) | AFFORD=0 | SHADES_EXTORT_SPARE=0 | SHADES_XDRAIN_SINGLE=0 | SHADES_DISCARD_PRUNE=0 | XDRAIN_ABSORB=0 | LATEST_FOLD=0 |
|---|---|---|---|---|---|---|---|
| 0 | T5 55.1 s 201M | T5 58.9 s | T5 58.2 s | T5 63.2 s | T5 76.1 s | T5 61.6 s | T5 74.3 s |
| 1 | T6 0.7 s | T6 0.9 s | T6 1.0 s | T6 1.0 s | T6 1.1 s | T6 1.1 s | T6 1.3 s |
| 3 | T5 11.3 s 777M | T5 13.9 s | T5 15.6 s | T5 15.6 s | T5 18.8 s | T5 15.6 s | T5 15.8 s |
| 6 | T5 6.8 s | T5 7.6 s | T5 6.5 s | T5 6.9 s | T5 6.9 s | T5 6.8 s | T5 8.3 s |
| 9 | T7 22.1 s | T7 31.0 s | T7 23.0 s | T7 21.8 s | T7 22.0 s | T7 23.8 s | T7 83.9 s |
| 11 | T6 56.1 s | T6 99.3 s | T6 74.2 s | T6 71.6 s | T6 105.0 s | T6 72.1 s | T6 124.5 s |

No fold moves a win turn at unlimited budget on these six games (36 off-runs). Caveat for DISCARD_PRUNE=0: by the
shared signature defect above, its arm can reach only the first self-discard name, so it is not a full "all names"
arm.

Still OPEN: the Increasing Ambition flashback PACKAGE axis (`ambition-pair`, e.g. 465 -> 9,918 plans at one gi=9 node)
is the remaining multiplier; the sanctioned shape is budget-staged waves (revwave / `MTG_NESTED_EXH_*` precedent).
Not built.

## Stage 5f, part 3: Stage 4 memory and the cost tail (fixer 2, 2026-12-15)

Trigger: the Stage 4 analyzer's card-score phase (1000 games, d5 b20, 12 threads, seed 20261215+3000000+gi, game
index gi) aborted at 289/1000 on the 9.09 GB cap (`logs/shades/stage4.log`); 100 of 289 games ran over 30 s.

**Memory: one plan list.** Seed 23261403 gi 188 single-threaded passes 4.4 GB (cap abort at 3 GB). gdb at 2.5 GB:
`EnumeratePlansWithLandUncachedBody` -> vector growth of `Plan` inside a mulligan-bottom playout (AIEngine::BottomCards
-> FullSearchLine -> FSLineWin -> SimulateToEnd -> SolveWithLookahead). `MTG_AXIS_CENSUS=1`: the Increasing Ambition
flashback PACKAGE axis took 27,784 base plans to +633,704 variants, built while the decision budget was still OPEN
(15,579 of 18,000 used) -- the list price is billed after the list exists, so nothing could stop it. No leak: it is
one list at a time (lists of 100-200K plans, ~6 KB per plan with the extort pins, also explain the ~750 MB per game).

**Fix: the package WAVE (`MTG_GY_PKG_WAVE`, DEFAULT ON; ee78dac79).** A budget-staged admission at emission (the
`MTG_NESTED_EXH_PUTBACK` shape moved to where the variants are BUILT): rank-major -- wave k = option rank k across every
base plan -- each admitted variant billed as it is built (one unit per `MTG_GY_PKG_PRICE_PER`, default 1, about one
candidate apply; only where the provider prices plan lists), rank >= W (`MTG_GY_PKG_WAVE_W`, default 2: the base plan
plus option 1) admitted only while the decision budget is unspent. The admitted set is emitted in the old eager order,
so a list the budget does not bind is the old list exactly; inert at an unlimited budget (DecisionBudget() is
nullptr); a larger budget reaches every rank. Cache-consistent: the m1 memo is cleared per decision epoch and
Exhausted() never reverts inside one. Param-gated on `tutor_count_from_graveyard` (Increasing Ambition only); the
billing needs a provider plan-list price (Shades), so no other deck can move (no smoke owed for this commit).
`MTG_EXTORT_WAVE` (DEFAULT OFF at the time; made progressive and adopted in part 4 below): the extort twin (pins paying >= W triggers wait once the budget is spent);
gi 188 1.24 GB -> 857 MB and gi 145 72 -> 61 s in a probe on the pre-rank-major build; not A/B'd on the wide sample.

Single-thread repros, d5 b20, `MTG_RSS_CAP_GB=3` (wall / peak RSS / turn), wave off -> on:

| gi | 188 | 145 | 11 | 62 |
|---|---|---|---|---|
| off | cap abort >4.4 GB | 72.9 s / 308M / T7 | 57.2 s / 204M / T6 | 69.2 s / 132M / T6 |
| on | 74.1 s / 572M / T7 | 70.1 s / 267M / T7 | 35.9 s / 198M / T6 | 44.3 s / 115M / T6 |

**Wide sample, one pooled `mtg --batch` per arm** (`--threads 6`, `MTG_RSS_CAP_GB=8`; jobs = card-score seeds gi 0-47 plus
the slow seeds 62 84 97 129 145 161 186 188; before = `MTG_GY_PKG_WAVE=0`, which is HEAD 0d08c2b4b's play, without 188;
outputs in `logs/shades/fix2/wide/`). Per-game thread CPU (6 workers on 2 P + 8 E cores, so inflated vs one thread):

| sample | before mean / median / max | after mean / median / max | win turns |
|---|---|---|---|
| gi 0-47 (unbiased) | 20.6 s / 4.7 s / 147 s | **15.1 s** / 4.2 s / 119 s | sum 268 = 268, every game identical |
| all 55 common | 34.6 s / max 163 s | 25.6 s / max 133 s | sum 311 = 311; no game slower or faster |
| process peak RSS | 5.90 GB | 1.28 GB (gi 188 included) | |

Unit tests after ee78dac79: Shades TU 15/15 (599); black_drain/bloodsun/clerics_well/elves/wellwisher/x_hydras 139/139; Liliana/Visionary/Well/Revelation/Myriad/Evolving Wilds/Calming Verse/Gray Merchant/flashback/CastFromGraveyard/Donate/Thoughtseize/extort/Ambition/tutor filters 250/250.

No game is slower, so there is nothing to recover at d8 b0. The tail is still heavy (gi 145 133 s, 84 122 s, 46 119 s
CPU); gi 145 is unmoved by the wave (70 s single-thread), so its cost is not the package fan -- OPEN.

## Stage 5f, part 4: the extort wave, progressive (fixer 4, 2026-12-15)

Target: the d5 b20 cost tail after the package wave. Seed 23261360 gi 145 (70 s single-thread): two T5 decisions
each ran to the 25x overrun ceiling (~460K units vs 18K); `MTG_AXIS_CENSUS` game totals put the EXTORT fan at 580,575
built variants vs the package's 63,496.

**`MTG_EXTORT_WAVE` made progressive and rank-major, DEFAULT ON** (TurnSolver.cpp, AppendSubdecisionAxes "THE EXTORT
WAVE"). The extort axis now runs in two passes. Pass 1 records one SITE per plan that gets variants (fan / spare /
the `MTG_EXTORT_LATEST_FOLD=0` binary hatch, in list order) and builds nothing. Admission (wave on and a finite
decision budget only): wave r = every site's rank-r variants (rank = triggers paid), billed as admitted at one unit
per `MTG_EXTORT_WAVE_PRICE_PER` variants (default 1, the package wave's price; only where the provider prices plan
lists, i.e. Shades); rank >= W (`MTG_EXTORT_WAVE_W`, default 2) admitted only while the budget is unspent, and the
first refusal ends admission, so the admitted set is a rank-major prefix. Pass 2 emits in the eager loop's order
(plan, then odometer), so a list the budget does not bind is the old list exactly. Inert at an unlimited budget
(DecisionBudget() is nullptr: no reads, no bill). The base (decline all) and every one-payment variant always stay;
the spare variant is rank 1. The binary hatch is not waved. The census line reports budget state without calling
Exhausted() (a budget read changes cache storability). The old exhaustion-at-list-start form is the special case
"spent before the first site".

**Who can move.** The axis runs only with an extort card on the battlefield or cast in a plan (Crypt Ghast is the
only `extort` card in cards.json; only decks/Shades holds it), and the bill also needs `PlanListPricePer() > 0`
(ShadesProvider; Blood Sun's price is default OFF and Blood Sun has no extort). With the wave inert, the two-pass
restructure emits the same list in the same order. No other deck can move.

gi 145 single-thread probe (`logs/shades/fix4/probe145`, two processes concurrently, cap 3 GB): off 59.95 s / 274 MB /
T7; on 44.65 s / 189 MB / T7. Extort variants built 580,575 -> 203,291 (240,013 waited).

**Paired A/B, d5 b20, the same 56-game wide manifest** (card-score seeds 23261215+gi, game index gi, gi 0-47 + 62 84
97 129 145 161 186 188; `build/scratch/shades/wide4/wide56.json`; one pooled `mtg --batch` per arm, sequential, one
binary; `MTG_RSS_CAP_GB=8`; **12 workers** = `nproc`, chosen because part 3 measured a 1.28 GB process peak at 6
workers, far under the 10 GB box; outputs `logs/shades/fix4/wide/{off,on}.out`, compare
`logs/shades/fix4/wide_cmp.py`). Per-game thread CPU (12 workers on 2 HT P + 8 E cores, so inflated vs one thread and
vs part 3's 6-worker numbers; this run's arms also both carry the committed baseline profile, 2975dfff9):

| sample | off mean / median / max | on mean / median / max | win turns |
|---|---|---|---|
| gi 0-47 (unbiased) | 26.3 s / 6.2 s / 179.1 s | **23.2 s** / 6.7 s / 161.5 s | sum 268 = 268 |
| all 56 | 43.9 s / 9.7 s / 179.1 s | **37.3 s** / 10.0 s / 161.5 s | sum 318 = 318 |
| process peak RSS | 1.42 GB | 1.32 GB | |
| batch wall | 267 s | 229 s | |

**Every game's play digest is identical (56/56)**, so no game is slower or faster in turns and there is nothing to
recover at d8 b0. The wave removes work only. Tail: gi 84 179 -> 128 s, 145 174 -> 140 s, 161 165 -> 135 s, 97 128 ->
86 s, 23 165 -> 121 s, 46 179 -> 162 s. The median rises 0.3-0.5 s from small games whose units are unchanged (gi 12:
7,024 units both arms, 0.6 -> 1.1 s), which is core placement noise at 12 workers, not work.

Unit test: `Extort wave: rank-major, billed per variant, ...` (test_shades_cards.cpp, through the new seam
`SubdecisionAxesUnderBudgetForTest`, declared extern in the test, which opens a decision root and forces the wave on or off).
It covers: unlimited budget, identical list; an unbound finite budget, identical list and at least one unit per
surviving variant, deterministic; a spent budget, only rank 1 and spare variants; and a limit sweep where every
result is a rank-major prefix, monotone in the budget, one limit cuts inside a wave >= 2, and a large one reaches every rank.
(The axis builds more variants than survive the later filters, here 35 + 3 spare vs 16 + 3, and bills what it builds.)

Unit tests after the default flip (`logs/shades/fix4/unit.log`): Shades TU 16/16 (1,373 assertions); filters
Liliana / Visionary / Well / Revelation / flashback / Donate / Thoughtseize / extort / Ambition / tutor 230/230
(23,897); black_drain / bloodsun / clerics_well / elves / wellwisher / x_hydras files 281/281 (21,510).

## Stage 5f, part 5: the USER's prunes, unlimited-root counting (fixer 5, 2026-12-15)

USER rulings (verbatim): "Please work to prune things for shades. You might need to prune the tutors in particular to get
a doubler or an exsanguinate only. Nirkana Revenant is a good choice for doubler if we can spare the mana, since it can
also hit the opponent. Crypt Ghast is the cheaper alternative." / "Liliana should always +1 on the first turn unless -3
is lethal." / "There is no point is keeping no activation for Liliana while it is available. That can be pruned. The +1
is pure benefit."

- **(T) `MTG_SHADES_TUTOR_PRUNE`, DEFAULT ON** (ShadesProvider::TutorCandidates, the hook every tutor axis and the
  flashback package axis build from): Diabolic Tutor / Increasing Ambition fetch only Exsanguinate, Nirkana Revenant,
  Crypt Ghast, in that order. Fallback: fewer restricted copies in the library than the fetch can need (1; 2 for the
  package) -> restricted names first, then every other legal name (never uncastable, never a short package).
- **(L) `MTG_SHADES_LILIANA_PLUS1`, DEFAULT ON** (new hook OffersSwampsPumpShrink at the -3 emission): on her entry turn
  the -3 is offered only if it could be lethal. Sound upper bound used: a combat step still ahead (`is_pre_combat`) and an
  own creature that CanAttackFull (the -3 adds damage only as combat damage vs the goldfish; no Shades creature has haste).
- **(N) `MTG_SHADES_LILIANA_NOIDLE`, DEFAULT ON** (new hook EndOfTurnLoyaltyFold + `PerformEndOfTurnLoyaltyFold`, called at
  the top of BOTH end-step twins, GameEngine::EndStep and SimulateEndAndStartNextTurn, before the mana boundary): a turn
  never ends with an activatable Liliana idle; her +1 is applied as the last act of the last main phase. Every pass stays
  offered at every root (unit test); timing (main 1 / main 2, before / after the land) stays searched. Never in human play.
- **`MTG_PLAN_WORK_COUNT`, DEFAULT ON** (TurnSolver.cpp CountPlanWorkAtUnlimitedRoot). Root cause CONFIRMED structurally:
  the plan-list price and the package / extort waves bill only `DecisionBudget()`, which is nullptr at an unlimited root,
  so that work reached no meter. Now counted into gamework (abandon_units) at the same prices at an unlimited decision
  root; nothing is refused. CORRECTION to the screen's headline: "s30131 245K units / 1,037 s" is a batch-summary
  artifact -- the job's units= omits its ABANDONED game (gi 0: 2M units in 917 s) while cpu= includes it. Real rates:
  gi 0 0.46 s/1K units, gi 4 0.60 s/1K vs ~0.3 normal -- unmetered work, but ~1.5-2x, not 4x.
  Budgeted play: inert by construction (the branch needs g_decision_budget == nullptr inside an open root) and measured:
  base vs base + `MTG_PLAN_WORK_COUNT=0`, 56/56 digests identical, units identical.

**Paired wide A/B, d5 b20** (56-game manifest, one pooled batch per arm, 12 workers, MTG_RSS_CAP_GB=8, one binary;
`logs/shades/fix5/wide/`, compare `logs/shades/fix5/cmp.py`; base = T, L, N off). Thread CPU per game:

| arm | gi 0-47 mean / median / max | all 56 mean / median / max | turn sum 0-47 / 56 | batch wall | peak RSS |
|---|---|---|---|---|---|
| base | 26.3 / 7.3 / 174.4 | 41.3 / 11.1 / 174.4 | 268 / 318 | 256 s | 1.32 GB |
| T only | 15.2 / 4.5 / 91.7 | 23.1 / 7.1 / 91.7 | 267 / 316 | 144 s | 0.84 GB |
| L only | 23.7 / 6.6 / 172.2 | 39.4 / 11.0 / 172.2 | 268 / 318 (56/56 digests identical) | 247 s | 1.34 GB |
| L + N | 20.9 / 7.0 / 148.8 | 34.4 / 11.9 / 148.8 | 266 / 315 | 227 s | 1.16 GB |
| all (T+L+N) | **13.6 / 4.4 / 84.1** | **21.1 / 6.5 / 89.0** | 265 / 314 | 126 s | 0.64 GB |

Win-turn changes vs base: T: gi 23 T8->T7, gi 145 T7->T6 (none slower). L+N: gi 18 T6->T5, gi 34 T7->T5, gi 145 T7->T6,
**gi 35 T5->T6 (slower; d8 b0 recovery NOT yet run)**. All: gi 23 T8->T7, gi 34 T7->T5, gi 145 T7->T6 (none slower).

**Tutor census with the prune off** (base arm, `MTG_TUTOR_CHOSEN_RANK`, 23 real resolutions over 56 games): Gauntlet of
Power 0, Liliana of the Dark Realms 1 (Ambition); Swamp 6 + one Swamp+Swamp package; Dark Ritual 2 + one in a package;
Increasing Ambition 2; Exsanguinate 4 (+1 package); Nirkana 4; Crypt Ghast 2. With the prune: Exsanguinate 12, Nirkana 5,
Ghast 2.

## Stage 5f, part 6: M3 fold measured, gi 35, two more sound folds (fixer 6, 2026-12-15)

Commits: 97687d1b4 (unit-test fixes), 637286558 (Gauntlet colour fold; M3 verified), 689d2e0d3 (opponent-discard fold).
Outputs: `logs/shades/fix6/` (wide A/B `wide/`, compare `cmp.py`, gi 35 `g35/`, unit logs `unit*.log`).

**Unit tests.** The three new TEST_CASEs from part 5 had never compiled and two failed: the hand tutor's axis pins
`Plan::tutor_choice` (an index), not `Action::tutor_target`; and the main enumerator never emits the empty plan (the
hosts append the pass), so the idle check now reads `TurnSolver::IdlePassWithAxes` (the EE grove precedent). Final:
Shades TU 21/21 (2,147 assertions); name filters Liliana / Visionary / Well / Revelation / flashback / Donate /
Thoughtseize / extort / Ambition / tutor / Hymn / discard 761/761; files black_drain / bloodsun / clerics_well /
elves_provider / wellwisher / x_hydras / land_tap_bonus / pirates_provider 278/278 (pirates 20/20: the Linux
confirmation of the 50aa0a623 CI fix).

**(F) `MTG_SHADES_LILIANA_M3_FOLD`, DEFAULT ON, sound.** Card check: no card in the list has a dies trigger, a creature
count, devotion, a toughness or power reader other than combat damage; Exsanguinate's X is mana. An opposing creature
keeps every target. The entry-turn rule (L) is untouched (the fold only removes more -3s). One disclosed assumption,
shared with (N): the +1 shuffles, and a useless -3 was the only way to avoid that shuffle; a shuffle is equal in
expectation (USER: "The +1 is pure benefit."). Wide A/B d5 b20 (56 games): `allnom3` = old `all` 56/56 digests; `all`
vs `allnom3` 56/56 digests identical, units 10.21M -> 9.89M (-3.1%; 21 games fewer units, none more), batch wall 126 s both.

**gi 35 (seed 23261250) T5 -> T6 in the L+N arm.** Liliana never appears in the real game (opening Ghast, Gauntlet, 2
Bauble, 3 Swamp; Liliana not drawn by T6). Single game d5 b20: base T5, L+N T6, N alone (T, L, M3 off) T6, T alone T5.
So (N) moves it and only with the tutor prune off: the search's lookahead tutors Liliana with Diabolic Tutor (drawn T4),
and the end-step +1 then shuffles inside those lines, re-pricing the T2 choice under the budget (crack Bauble vs cast
the second one), one turn lost. With (T) on Liliana is not a tutor target and the game is the base game.
**d8 b0:** base T5 (79.5 s), L+N T5 (79.6 s, the identical line), shipped all-on T5 (2.7 s). Recovers.

**(G) `MTG_SHADES_GAUNTLET_BLACK`, DEFAULT ON, sound** (ShadesProvider::EtbChoiceCandidates; the Hydras green
precedent). Gauntlet of Power's five-colour axis -> black: every basic is a Swamp, every creature card black, opponent
spawns colourless, opponent lands never tap. Re-checked at runtime over every zone (a non-black basic or a coloured
non-black creature card opens the fan); MTG_UNPRUNE=etbcolor opens it. Wide A/B: units 9.89M -> 9.06M (-8.4%), mean CPU
20.7 -> 18.3 s, batch wall 123 -> 109 s; turns 314 -> 313 (gi 18 T6 -> T5), none slower; `=0` = previous digests 56/56.

**(O) `MTG_SHADES_OPP_DISCARD_FOLD`, DEFAULT ON, sound** (ShadesProvider::OffersDiscardSpellTarget). Thoughtseize /
Hymn at the opponent only while an extort trigger is reachable this turn (extort permanent of ours, extort card in
hand, or Diabolic Tutor / Increasing Ambition in hand or Ambition in the graveyard with one in the library). Nothing
reads the opponent's hand (re-checked: no Tourach watcher; spawns not land-gated, `freeturn::SpawnNeedsLand`), a cast
spell is read only by extort. Wide A/B: digests 56/56 identical; units 9.06M -> 8.71M (-3.8%); mean CPU 19.3 -> 17.7 s.

**Census (step 4, d5 b20, single-thread, shipped defaults before G/O; `build/scratch/shades/census6/`).** gi 145 / 84 /
46 / 161: 36.9 / 38.3 / 36.6 / 23.0 s, all T6. Units split: plan-list price (u_plan_price) and lookahead candidates
(u_la_cand) dominate; worst decisions 150-230K units vs the 18K budget (gi 84 T4 227K: Gauntlet x2 in hand -> fold G).
Considered and NOT built: Exsanguinate X below max -- not dominated (leftover mana can fund a Myriad / Bauble crack or a
later cast); it would be a lossy narrowing (default OFF, A/B first).

**Backstop re-screen (budget 0, abandon 2M units, 5 games, MTG_PLAN_WORK_COUNT on, final code 689d2e0d3)**: running at
handoff; see `logs/shades/fixer6-handoff.md` for the blocks found clean so far.

## Provisional deferrals (need USER sign-off)

(none yet)

## Approved deferrals

(none)

### Checkpoint 2026-12-15 (integrator handoff)
- `mtg` + `mtg-analyze` Release build: **OK** (EXIT 0, `logs/shades/build1.log`; only a pre-existing deprecated-enum warning in DecisionProviders.cpp, not from this change).
- `scripts/audit_card_costs.py`: **rc=0**, 842/842 compared mana costs match Scryfall.
- `audit_viewer_decisions.py decks/Shades/Shades.cod --no-sweep`: clean (pre-build run).
- NOT yet run: mtg-test build + `test_shades_cards`, `audit_card_fields.py --update`/offline, Stage 3 coverage, `provider_audit.py --check`. Handoff: `logs/shades/integrator-handoff.md` (worktree).

## User references (2026-12-16)

The USER hand-played 10 Shades reference games (`references/Shades/claude_s1_gi0` .. `claude_s10_gi9`, landed 69e51588d/80b1afe5a/e3363842e).
Checked with the primary checkout's Release binary (engine as of 443abe115):
- `viewer_protocol_check.py --strict --only references/Shades/`: 9 ok, 1 repaired (s6_gi5, one stale index), 0 play-drift / board-diverged / enum-gap / contract-fail.
- `ref_bench.py --deck shades` (forced opening hands, shipped play): human avg 6.100, search avg 5.500; 0/10 short of the human, 3 faster (s4_gi3 7->6, s6_gi5 8->6, s10_gi9 human no-win -> search T6).
Logs: `logs/shades/refs/vpc.log`, `logs/shades/refs/refbench.log` (primary checkout).
