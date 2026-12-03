# Analysis ledger — Keep Mana

Deck: `decks/Keep Mana/Keep Mana.cod` (mono-G / Simic-splash mana-retention ramp), 60 cards:
4 Horizon Stone, 4 Emrakul the Aeons Torn, 4 Awakening, 2 Ulamog the Ceaseless Hunger, 1 Kozilek
Butcher of Truth, 4 Wilderness Reclamation, 4 Omnath Locus of Mana, 4 Kruphix God of Horizons,
1 Exploration, 4 Search for Tomorrow, 3 Nature's Lore; lands 9 Forest, 3 Breeding Pool,
4 Misty Rainforest, 4 Myriad Landscape, 2 Simic Growth Chamber, 2 Eye of Ugin, 1 Boseiju Who Endures.
No sideboard.

The USER asked for the analysis on 2026-12-03 ("Please analyze Keep Mana, though we should keep the
CPU usage low for now (say no more than 6 threads) to allow for work in the other container").

Branch/worktree: `keepmana-analysis` @ `.claude/worktrees/keepmana` (cut from origin
`phase-1-2-deck-analyzer` 2b29d8339). The deck folder was COPIED from the primary checkout (untracked
there; original left in place).

**The plan of the deck.** Mana retention turns every untap into banked mana:
- Kruphix / Horizon Stone: unspent mana becomes colorless instead of emptying (at every step/phase
  boundary). Omnath: unspent GREEN mana does not empty at all, and Omnath gets +1/+1 per unspent
  green mana.
- Wilderness Reclamation untaps all our lands at the beginning of OUR end step; Awakening untaps all
  creatures and lands at the beginning of EACH upkeep (the opponent's included). With a retention
  source in play, every such untap is another full tap of the mana base into the pool.
- Payoffs: Emrakul {15} (extra turn), Ulamog {10}, Kozilek {10} (draw 4 on cast); Eye of Ugin makes
  each colorless Eldrazi {2} cheaper and tutors one for {7},{T}. Omnath itself becomes a huge attacker
  off banked green.
- Ramp: Search for Tomorrow (suspend), Nature's Lore, Exploration, Myriad Landscape, Simic Growth
  Chamber, Misty Rainforest.

## Standing decisions (pass to every subagent)
- **CPU: at most 6 threads for ANY run or build** (USER 2026-12-03, the other container is working).
  `MTG_BUILD_JOBS=6 ./build.sh`; `--threads 6` (or less) on every batch.
- Goldfish: the opponent never casts spells, attacks or blocks; opponent-facing clauses are inert.
  Goldfish-inert deferrals are PROVISIONAL until the user signs off.
- Extra turns count as part of the same round (USER ruling 2026-10-26, Unpredictable Cyclone).
- No greedy / heuristic substitute inside the search window (user hard rule). A choice is SEARCHED,
  provider-narrowed (restrict/order only), or collapsed by a stated SOUND dominance fold.
- Cards are generic (cards.json is deck-agnostic); fix shared cards faithfully for every deck.
- Cast order / mulligan / discard buckets are USER-OWNED: author and present, never adopt unilaterally.
- Agents: no `cd` in compound commands, no `rm -rf`, no `timeout`; build with `./build.sh` only;
  subagents do NOT push the shared branch; hand off at ~250K context.

## Stage 1 — coverage (2026-12-03)
Missing (6): Horizon Stone, Awakening, Eye of Ugin, Wilderness Reclamation, Omnath Locus of Mana,
Kozilek Butcher of Truth. Present, full coverage: Emrakul, Ulamog (both from the Cyclone analysis),
Forest, Myriad Landscape, Search for Tomorrow, Nature's Lore, Breeding Pool, Misty Rainforest (fetch
hold modelled; `fetch_hold_review` required), Simic Growth Chamber, Kruphix (`kruphix_banks_mana`,
Gods), Exploration, Boseiju (plain G land; channel targets an opponent's permanent — inert, to verify).

## Stage 2 — cards (in progress)
Research agents (read-only) mapping: (A) the mana-retention turn hooks in both worlds (end step,
opponent upkeep, cross-turn pool survival, bank-tap branching, Omnath P/T); (B) Eye of Ugin reducer +
activated tutor, Kozilek cast-trigger draw, legend rule for lands.

## Phase A — mana retention (2026-12-03, implementer A)
USER rulings on the bank fold (2026-12-03, verbatim): *"We don't need to search this. I don't think the viewer
should be obnoxious about it either. Asking me about individual lands certainly would be. It should just bank it
when it would be wasted otherwise. i.e. Just before any untaps."* and *"I think Gods was the only other deck with
Kruphix and realistically it doesn't really use this effect, so it is primarily important for this deck."* The kill
(USER): *"It can be Awakening and 10 mana or Awakening + Wilderness Reclamation and 7 mana"* (Emrakul extra-turn loop).

Built (both worlds in lockstep, executor GameEngine + rollout TurnSolver):
- **Draw-step fix.** The draw step wiped the floating pools unconditionally (GameEngine::DrawStep, the rollout twin
  in SimulateUpkeepAfterArrivals), so Kruphix's bank never reached main 1. Both now go through `CrossManaBoundary`
  (byte-identical with no retention permanent: it empties the same five fields).
- **Cards.** Horizon Stone (`kruphix_banks_mana`, Kruphix's clause). Omnath, Locus of Mana
  (`retains_unspent_green_mana`: CrossManaBoundary keeps green, beside a converter the rest goes colorless; `wild`
  is not green -- disclosed; `pump_per_unspent_green_mana`: +1/+1 per green unit in ComputeLordBonus). Wilderness
  Reclamation (`end_step_untap_lands`). Awakening (`each_upkeep_untap_all`, at our upkeep and the opponent's).
- **The bank fold** (`MTG_BANK_FOLD`, default ON, shared reader EngineFlags.h; ManaPayment.cpp `BankFoldTapAll`):
  with a retention permanent ours, every free mana source is tapped into the pool just before EACH untap event --
  each Reclamation trigger (end step), each Awakening trigger (our upkeep and the opponent's), and our untap step.
  Face {G} where offered (forced green-only with Omnath alone). Excluded: pain/life taps, storage/depletion/mining
  counters, charge-counter faces, energy, graveyard exile, tap drips/pings, sacrifice and fed routes, restricted
  mana, summoning-sick creatures, definition-less tokens. Deck-gated off where an off-turn window spends untapped
  sources (morph, Soulstoke puts, Maze's End/Heap Gate). One game-log line per bank event with the amount.
  Sound dominance: each tapped source untaps with no window in between.
- **Pre-combat Omnath bank** (`MTG_BANK_FOLD_PRECOMBAT`, default ON, separate rule -- surfaced to the USER): in a
  single-main game with an Omnath-pump creature ours, free {G} non-creature sources are banked before the
  main-1 -> combat boundary.
- **BankManaTap menu** gone everywhere under the fold (search, human play, claude-play); `MTG_BANK_FOLD=0`
  restores it. Known line the menu could still find, recorded: bank a land, then bounce it with a Karoo (Simic
  Growth Chamber) or untap it with an untapper in the same main phase.
- FbNextTurnLethal's next-turn projection keeps a retained pool (Combat.cpp).

Validation (Release, 6 jobs): unit `mtg-test` 4561/4561 pass, incl. `test/unit/test_keep_mana.cpp` (10 cases:
Horizon Stone conversion; Omnath keeps green + P/T; Kruphix bank survives the draw step into main 1 in both worlds;
2x Reclamation = 1+4+4; Awakening at both upkeeps = 6, extra turn = 3; Omnath-alone fold is green-only; pre-combat
fold single-main only; menu gone; the Emrakul extra-turn chain Kruphix + Reclamation + Awakening + N lands = 3N on an
extra turn, 4N on a regular one, executor == rollout). Smoke (`THREADS=6 MTG_PGO=0`): 267/271 byte-identical; the 4
movers are all Gods (the only other Kruphix deck): d0 8.7810 -> 8.7790 (2 games a turn faster), d3/d5/2HG-d5 same
averages with one game (gi18) each changing its line at the same win turn. Attribution: the d0 and d3 rows re-run
with `MTG_BANK_FOLD=0` reproduce the GT digests exactly, so the whole movement is the fold (more banked mana when
Kruphix is out). GT NOT accepted (parent's call). Card audits: `audit_card_costs.py` rc 0 (777/777);
`audit_card_fields.py --update` (snapshot +4 cards) then offline rc 0 (oracle-text divergence for the four new
cards is the usual bracket-note advisory). No scenario fixture: the deck has no provider until phase B.

## Phase B — Eye of Ugin, Kozilek, the deck's provider (2026-12-03, implementer B)
USER rulings carried (verbatim): *"once the deck can produce 20 mana with Eye of Ugin out we have an Emrakul loop."*
*"It doesn't need to be 20 mana's worth of lands. It can be Awakening and 10 mana or Awakening + Wilderness Reclamation
and 7 mana."* *"We have almost no blue in the deck (only Kruphix which only needs one blue) so there is no real drawback
to banking like this. The only exception is if we want to use the Simic Growth Chamber blue mana, but that should just
be used up in main 1 to be safe."* (no change: normal main-1 payment). Viewer: no per-land bank prompts (phase A).

Built (both worlds in lockstep):
- **Eye of Ugin** (Legendary Land, template custom, no `produces`). Reducer: `reduces_spell_subtype` Eldrazi +
  amount 2 + NEW `reduces_spell_subtype_colorless_only` -- EffectiveSpellCostImpl clause 2 skips a spell whose
  DEFINITION has ColorCount() > 0; the same-turn credit (CountSameTurnReducers / SameTurnReducerDiscountFor) gets a
  `sub_colorless` bucket. Tutor: the existing **TapTutorPut** route (emission, liveness, pins, cost rows, provider
  hook, viewer board row all shared) + NEW `tap_tutor_put_to_hand`: ApplyPermAbility resolves through PerformTutor on
  a derived spec (`CardDefinition::tap_tutor_hand_spec`: tutor_to_hand + types/colour/subtype), fail-to-find
  shuffles. Filter `tutor_types [Creature]` + `tutor_color "C"` (NEW `case 'C'` in CardHasColorNamed = colorless;
  TapTutorPutLibraryCandidate now honours tutor_color, empty for every put source). The target rides the plan
  signature (TapTutorPutTargetTagged). UnpayCollect treats the to-hand fetch as a continuation opener, no supply.
  Labels in both worlds + the viewer sub label.
- **Kozilek, Butcher of Truth**: NEW `cast_trigger_draw` -- executor TriggerKind::CastDraw (PushCastTriggers, hand +
  free casts), rollout apply_one's inline cast-trigger block, one body `ResolveCastTriggerDraw` (draw sink,
  cards_drawn_this_turn, draw loss). DuplicateCastHasUpside counts it. Annihilator 4 + graveyard shuffle generic.
- **Boseiju**: unchanged -- its channel deferral was USER-approved 2026-10-05 (Bruna); nothing in Keep Mana gives the
  opponent an artifact, enchantment or nonbasic land, so the "no legal target" argument holds here too.
- **KeepManaProvider : DeckProvider** (empty derivation, Certificate NotAssessed). Routed FIRST on
  retains_unspent_green_mana | end_step_untap_lands | each_upkeep_untap_all | reduces_spell_subtype_colorless_only.
  Before this the list routed to **AntiLifegain** (Misty Rainforest / Nature's Lore set `anti`), an accidental
  misroute with no measurement behind it; it now gets Generic behaviour. The `goblin` term no longer counts a LAND
  carrying reduces_spell_subtype (no land carried it before). Routing pinned in test_pirates_provider.cpp.
- **Blood Sun inventory**: Eye's land keys (`reduces_spell_subtype`, `_amount`, `_colorless_only`, `tap_tutor_put_to_hand`,
  `tutor_color`) classified SelfGuard in `cards/LandAbilityClasses.h` (a Blood Sun list holding Eye is refused at setup;
  SelfGuard and unclassified load identically, so nothing moves).

**The rollout-world loop defect (found by the loop unit tests; fixed).** On the USER's minimal boards the executor won
in round 5 and the rollout (`SimulateToEnd`, d1) in round 6. Trace (`[fs-sim]`): the searched round-5 line was "Eye
tutors Emrakul" and its apply STOPPED there, Emrakul left in hand, 13 mana unspent, so the next cast came a round later.
Root cause: the to-hand find is a mid-phase hand entry, which arms site 10 through MTG_BP_HAND_ENTRY's section route,
but `PlanOpensBreakpoint` did not mark a to-hand TapTutorPut, so inside the search window the continuation had no host
and nothing re-decided the phase after the find. Fix: `PlanOpensBreakpoint` marks site 10 for a TapTutorPut whose source
carries `tap_tutor_put_to_hand` (not the fail-to-find), beside the plain tap-draw clause. After it the rollout wins in
round 5 on both boards, with two chained extra turns, matching the executor. Every put-route TapTutorPut (Seahunter,
Maze's End, Clancaller) lacks the param, so their plans are unchanged.
A second, test-only finding: the unit cases' results depended on test ORDER. `g_searched_play` (set by every AIEngine
constructor) and the per-game rollout caches are thread-local run state, and an earlier case's AIEngine left them set.
The cases now open a game the way GameEngine does (`ClearPerGameCaches` + the searched bit for their depth). The
step-by-step case runs at d0, where the found Emrakul is NOT cast by the apply: d0 never offers a second copy of a legend
we control (the duplicate-legend gate, USER 2026-08-29 / 2026-11-18). Its searched half checks that the same tutor
plan's apply casts the find for {13} (20 spent, extra turn owed, old copy kept, graveyard shuffled back).

Validation (Release, 6 jobs): unit `mtg-test` 4569/4569 (incl. `test_keep_mana_b.cpp`, 8 cases, order-independent);
scenarios 698/698 (both `keepmana_emrakul_loop_*` win round 5); `audit_card_costs.py` rc 0 (778/778);
`audit_card_fields.py --update` (snapshot +Eye, +Kozilek; 5 HTTP 429s on cards already snapshotted in phase A) then
offline rc 0, only the bracket-note oracle_text advisory. Coverage: no missing cards, every card full.
`test/check_plan_sig_lockstep.py` rc 1 is PRE-EXISTING on the base (fast-only crackle_targets/splice_count).
Smoke (`THREADS=6 MTG_PGO=0`, makespan 60 min): all 271 jobs BYTE-IDENTICAL to phase A's run (every digest equal).
Against GT the result is phase A's: 267/271, the 4 Gods movers that phase A attributed to the bank fold (d0 8.7810 ->
8.7790; d3/d5/2HG-d5 same averages, one line each). No Keep Mana card is in any other deck, so phase B moves no suite
deck. GT NOT accepted (parent's call).
`provider_audit.py --check` (run under `taskset -c 0-5`): Keep Mana NOT AUDITED (no profile yet). The audit's rc 1 is
the PRE-EXISTING provider-heuristic red flag on Landfall (Genesis Wave) and Selesnya Lifegain (Nykthos Paragon, Genesis
Wave): cards and providers phase B does not touch.

**Decisions taken (report, not questions):**
- Provider: deriving from DeckProvider (Generic) is settled; the AntiLifegain routing was an accident and is recorded
  as a routing fix.
- Kozilek's Annihilator: handled exactly as Emrakul's -- the structural `annihilator: 4` param (ApplyAnnihilator at
  declare attackers, both worlds), no keyword tag (`keywords: []`); `audit_card_fields.py` allowlists the Scryfall
  "Annihilator" keyword for that reason. Against the goldfish it only makes the opponent sacrifice permanents.
- Eye's tutor reuses PermAbilityMode::TapTutorPut with a to-hand param instead of a new mode (engineering choice).

**Disclosed gaps:**
- Depth 0 never runs the loop: d0 does not offer a second Emrakul while one is ours (USER-ruled d0 gate above). Searched
  play (d >= 1) and the rollouts inside it do.
- Viewer CheckLine (`validate_line`): the real-pays walk counts hand casts from the start-of-line hand, so a human
  line "Eye tutor -> cast the found Eldrazi" may read as not-in-hand. The decision surface itself is fine (Eye's targets
  are main_phase plan variants + fail-to-find).
- Keep Mana has no profile yet, so `provider_audit.py` reports it NOT AUDITED; routing is pinned by the unit test and
  the batch probe (`provider=KeepMana`).

## Stage 3 — re-coverage (2026-12-03)
`analyze_deck.py --coverage-only`: missing [], every card full (phase B).

## Stage 4 — baseline profile (2026-12-03)
`analyze_deck.py --no-rebuild --analyzer-seed 120301 --discard-ab-threads 6`, pinned with `taskset -c 0-5`
(USER 6-thread cap). Output `logs/keepmana/stage4/`. Card scores 1000 games d5: 228 games over 30 s, one (gi961)
301 s -- the deck is heavy at d5 b20. Cost diagnostic: NO_COST_INTERACTIONS. Discard analysis: STATUS_QUO_OK.
Baseline profile: defaults (min_lands 1, max_lands 5, no hand-score gate), 18 card scores.

## 4a — provider routing
Before phase B the deck routed to **AntiLifegain** by accident (Misty Rainforest / Nature's Lore trip its signature).
`KeepManaProvider : DeckProvider` (Generic behaviour, Certificate NotAssessed), routed first on a multi-card
signature. Deriving from Generic rather than AntiLifegain (what it rode) was NOT A/B'd: AntiLifegain's hooks are
written around its own cards (Tainted Remedy / Aria tutor narrowing, its cast-order rank, attack rule, main-phase
condemnation), none of which this deck carries -- disclosed in 6a.

## 4-bis / 5j — regression suite
Rows drafted for all three tiers (`keepmana`, `keepmana2hg` canary), Worldfire's P5 ENTRY shape; parked as
`logs/keepmana/rows.patch` (NOT in the suite) because the cost gate FAILED.
**Cost gate (2026-12-03, regression tier filtered to keepmana+hinata, THREADS=6, host load ~35 from the other
container): 3.74x Hinata -- over the 3x limit.** Per-game thread-wall: keepmana2hg d5 b20 41.0 s (the worst shape),
keepmana d5 b20 27.6 s (s2002+s3003 pooled, 2.52x), keepmana d3 b10 13.7 s; Hinata's worst 10.96 s. Averages:
d0 7.674, d3 6.067, d5 6.117 / 6.033, 2HG d5 6.533. Per CLAUDE.md the deck stays OUT of the suite and getting it
into range is the first goal, ahead of both generators. All tier side stages passed (scenarios 698/698, viewer
protocol 0 drift).
- CAVEAT on the 3.74x measurement: `setsid` forked, so my PID waiter returned early and I launched a second
  filtered regression run while the gate's own run was still going. Two tier runs overlapped in
  `test/logs/regression/`, both at THREADS=6. Keep Mana and Hinata were timed under the same extra contention,
  so the ratio is roughly right but noisy. The cost work re-measures it cleanly.

## Claude-play sweep
- commit: `12a344795` (frozen binary build/scratch/keepmana/sweep/mtg)
- seeds: 77001..77016 games: 16 (one Opus player each, --max-turns 10 --reveal 6; AI benchmark d5 b20 same seeds)
- flags: 1 unresolved
  - **Pre-combat Omnath bank vs a human/claude-play main 2** (raised in 77003, 77005, 77006, 77007, 77015; reproduced
    in 77015). `PerformPreCombatGreenBank` is gated on `!state.uses_second_main`, but human play and claude-play offer
    a post_main every turn. The bank taps Breeding Pool / Simic Growth Chamber for {G}, so their {U} is gone in main 2
    (e.g. 77015 T5: Kruphix drops off the main-2 menu). Forests lose nothing (retained green pays what they pay).
    Planned fix: when a main 2 will be offered, pre-combat-bank only sources whose every mana face is {G} and that have
    no other {T} ability; autonomous single-main play unchanged.
- Results (Claude / AI win turn): 77001 6/6, 77002 7/5, 77003 6/5, 77004 7/6, 77005 5/6, 77006 8/9, 77007 5/5,
  77008 5/5, 77009 7/7, 77010 7/5, 77011 6/5, 77012 7/6, 77013 7/6, 77014 6/6, 77015 6/7, 77016 5/5. All 16 won.
- Verified correct across the sweep: bank-fold amounts at every untap event (incl. 2x Awakening / 2x Reclamation,
  extra turns with no opponent upkeep), Kruphix/Stone conversion, Omnath retention + P/T, Eye discount (Emrakul 13,
  Ulamog 8, Kozilek full 10 without Eye), Eye tutor (to hand + shuffle), the Emrakul loop end to end (77009: two
  chained extra turns; 77012), legend-rule keep pick, Emrakul shuffle-back, Kozilek draw 4, annihilator, Ulamog
  cast/attack triggers, Kruphix devotion threshold, Karoo bounce, Myriad, Search for Tomorrow, shocks, fetches.
- AI-misplay candidates (Claude faster): 77005 (same kept 7; Claude T5 via Omnath 7/7 T4 + Eye/Emrakul T5, AI T6),
  77006 (both mulliganed; 8 vs 9), 77015 (both mulliganed to 6; bottoms differ; 6 vs 7). To root-cause.
- Observations (not flags): (a) the baseline static keep rule mulligans strong 7s (77003, 77007, 77013, 77010) --
  USER-owned mulligan policy; the keep table is the fix; possibly a large share of the search cost (no keep table ->
  every mulligan plays out each bottom). (b) The search cannot express "attack with a banked Omnath, then cast the
  Eldrazi from the same retained green in main 2" because the deck is single-main (2c-bis gap; main-1-vs-main-2 is
  USER-owned; measurable with MTG_FORCE_USES_M2). (c) Hand view shows Emrakul at printed {15} with Eye out
  (cosmetic). (d) Ulamog has no graveyard shuffle-back (the brief was wrong; the engine is right).

## Cost work (2026-12-03, perf agent) -- getting under the 3x suite gate
Brief: remove WASTED search only (sound folds / per-node savings), no lossy narrowing, at most 4 threads.

**Where the units go.** Census (`MTG_TURN_CENSUS`, 20 games d5 b20, seeds 3003..3022, single-threaded processes,
`build/scratch/kmperf/census_d5`): **89.8% of units and 89.5% of wall are mulligan-bottoming TRIAL games** (census
`probe=1`), 10.2% is the real game (39K units/game; Hinata's whole game is ~69K). The deck mulligans a lot under the
baseline static keep rule (`curve_check two_drop`, only 8 nonland cards at MV <= 2): over 500 games (d0, s2002; the
keep decision is a static rule, depth-independent) 67% of games mulligan at least once, 43.4% twice, 1.2% three
times. With no keep table each mulligan plays every legal bottom as a full d5 b20 game. Game s3003 gi0 (992K units)
traced with `MTG_BOTTOM_TRIAL_TRACE`: mull to 5, 21 masks, 5 name-deduped, 16 trials; the key-best first trial wins
T6, the other 15 run turns 1-5 under the strict stop and all fail -- 88% of the game's units confirm a pick the first
trial already made. The bottoming machinery is already tight (name dedupe, turn cut, preference order + strict stop,
shared TT); no sound cut beyond it was found (a lower bound on a trial's win turn would be needed).
Two counterfactual probes on the gate's own rows (measurements for the USER, nothing adopted):
| probe (keepmana rows, 4 threads) | d3 b10 s/game | d5 s2002 | d5 s3003 | 2HG d5 | avg wt d5 s2002/s3003/2HG/d3 |
|---|---|---|---|---|---|
| baseline gate run (6 thr, contended) | 13.7 | 22.3 | 33.0 | 41.0 | 6.117 / 6.033 / 6.533 / 6.067 |
| `MTG_BOTTOM_ROLLOUTS=0` (heuristic bottom = ~cost once a keep table exists) | 1.61 | 2.26 | 3.21 | 3.54 | 6.350 / 6.217 / 6.867 / 6.467 |
| profile `curve_check none` (scratch copy; mulligan rate 67% -> 4.8%) | 1.04 | 2.34 | 4.77 | 3.15 | 6.233 / 6.317 / 6.567 / 6.200 |
Either takes the worst shape to ~3.5 s/game, ~0.35x Hinata. (`MTG_BOTTOM_ROLLOUTS=0` loses the clairvoyant bottom,
so its averages are not a quality claim; the `none` averages are 60/30/15-game samples, se ~0.1.)

**Inside a decision** (same census): units rollout_step 32.5%, greedy_fallback 31.0%, la_cand 24.3%, la_bp_wave
5.9%; median decision 5.1K units (budget 18K), max 80K; 15% of decisions over budget, none over 5x; ladder warm-up
8.8% re-work. Breadth (`MTG_BF_CENSUS`, game s3003): mean candidate width 33, max 395; 64% of candidate mass is
breakpoint variants; scored-candidate duplicates 2.0%, exact repeats 0.5%; Myriad Landscape's partial-count axis is
11.7% of mass (NOT foldable: fetching fewer leaves Forests in a library that is then shuffled and drawn from). Mana:
1.09x collapse available on the mana side. Dominance: 59% of EOT snapshots unusable (floating mana), but of the rest
only 2% identical and 0.02% dominated -- no prize there. Perf (flat profile, game s3003): top symbol CollectActions
4.1%, BuildSimKeyBase 2.5%, ApplyPlanDirect 2.3%; no per-node hotspot worth a targeted fix.
Instrument note: `MTG_DOM_CENSUS` is NOT inert (DomActive() switches off the FS strict cut, dead-fan fold and DVS
tail skip so every child is recorded): game s3003 992K -> 1.29M units with it armed. By design, but its numbers
describe a different search. `MTG_DEDUP_CENSUS` / `MTG_BF_CENSUS` are inert (992,108 units each).

**Change 1 (SOUND, default ON): the free-turn reach certificate now serves annihilator / library-exile decks.**
`MTG_ROLLOUT_STATS` showed the rollout kill-only identity (`MTG_LEAF_KILL_ONLY`, `_EXTRA`) OFF on every slack-0
turn of the deck (15.6% of units in s3003; 45% in s3004). The blocker was the free-turn stand-down: Keep Mana has the
lock trait (annihilator), and `GoldFishRunner::DeckLockNeedsLandStrip` refused the reachable-lock certificate to any
deck with annihilator ("never certified") or `attack_exile_defender_top` (via DeckTouchesOpponentZones), so
`FreeTurnMayFollow` was true at every node. Neither card reaches the opponent's HAND, which is all the certificate
reads: annihilator sacrifices permanents on OUR attack (the sure land in hand is still dropped on the opponent's turn
and still there at its end), Ulamog exiles from the LIBRARY (it only decides which card a draw appends; an emptied
library is a deck-out win / opponent_decked). Proof in the code comment; Sire and Worldfire stay out.
`DeckTouchesOpponentZones(deck, library_exile_attack=false)` is the only new knob (a parameter, not a flag).
Unit case added to `test_free_turns.cpp`.
Measured on the keepmana regression rows (same seeds, units deterministic): d5 s2002 15.68M -> 15.33M (-2.2%, 60/60
digest-identical), d5 s3003 22.52M -> 21.34M (-5.2%, 59/60 identical, 1 game faster, avg 6.033 -> 6.017), 2HG
13.36M -> 12.71M (-4.9%, identical), d3 2.67M -> 2.56M (-4.0%, identical); total -4.2%, 0 slower games.
`MTG_FREE_TURN_REACH_AUDIT=1` over the same 165 games: 33.0M checks, 22.4% certified, UNSOUND=0, hand_touched=0.
Validation: unit `mtg-test` 4569/4569; scenarios 698/698.
Smoke (`THREADS=4 MTG_PGO=0`, makespan 67 min): 266/271 PASS. The 4 Gods rows are the phase-A bank-fold movers, with
digests identical to phase A/B. The one new mover is **cyclone d5 s1001, 4.66 -> 4.65: gi65 T6 -> T5** (Cyclone holds
Emrakul, Ulamog the Infinite Gyre and the Ceaseless Hunger, so the certificate now serves it too). Extra Turns, Storage
Lands and Blood Sun hold the same cards and stay byte-identical. No slower game anywhere, so no recovery check is
owed. GT NOT accepted.
**Checked and dropped: an extra-turn reach certificate for the turn-edge prunes.** With the free-turn half certified,
the six `NextTurnMayShareRound` sites (echo edge fold, FSL edge no-reach, winless certificate, last-ply fold, go-off
decline, edge tail elision) still stand down for Keep Mana because it is an extra-turn deck. An UNSOUND prize probe
(local build, never committed: treat the next turn as round + 1 whenever no extra turn is pending) moved NOTHING on
the d3 s2002 / d5 s2002 rows -- same digests, same units (15,326,215 / 2,557,528). Those prunes do not engage in this
deck's b10/b20 search shape, so a certificate there would buy nothing; not built.
**Clean gate re-measurement with change 1** (`5e747118c` binary, ONE pooled batch of the keepmana + hinata searched
regression rows, 4 threads, nothing else of ours on the box; host load ~30 from the other container;
`build/scratch/kmperf/gate.out`). Per-game thread-wall: keepmana2hg d5 b20 **37.05 s** (worst), keepmana d5 b20
25.51 s, keepmana d3 b10 12.94 s; Hinata d5 b30 **9.08 s** (worst), Hinata 2HG 6.57, d3 4.86. **Ratio 4.08x -- still
over 3x.** The earlier 3.74x was flattered: its overlapped runs inflated Hinata (10.96 s then vs 9.08 s now). Units per
game: keepmana2hg 424K, keepmana d5 306K vs Hinata d5 69K.
**Bottom line for the USER:** ~90% of Keep Mana's cost is pre-keep-table bottoming trials, driven by the baseline
static keep rule mulliganing 67% of hands. No sound search change can close a 4x gap made of that. Each of the two
measured routes takes the worst shape to ~3.5 s/game, about 0.4x Hinata: a keep rule that mulligans less
(`curve_check none` measured), or a keep table. Both are USER-owned. The keep table also cannot be generated before
suite entry (`mullgen.sh` refuses), so the gate needs a USER decision (keep-rule change, bottom_eval settings, or
`MTG_ALLOW_UNTESTED_DECK=1`).
