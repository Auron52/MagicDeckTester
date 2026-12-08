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

- USER 2026-12-04 (verbatim): *"We should optimize for performance to get down the cost of Keep Mana rather than just
  accepting it."* *"We should prune land searches to 1 option each and Eye of Ugin searches to 1 option (Emrakul) in
  most cases."* *"For lands you get Breeding Pool with anything that can get it (Nature's Lore, Misty Rainforest) and
  Forest with everything else, unless we are out of the desired target."* Perf round 2 (branch keepmana-perf,
  brief `logs/keepmana/perf2-brief.md`). Eye exception PROVISIONAL (parent): when the tutored Emrakul cannot be cast
  this turn but Ulamog / Kozilek can, offer both. USER 2026-12-04: *"Let's say always take Kozilek over Ulamog in
  goldfish."* -> fallback / alternative is Kozilek, Ulamog only when no Kozilek is in the library.
- USER 2026-12-04 rulings on the three open questions (verbatim):
  1. *"Sure, dropping for just Emrakul and then testing to make sure we don't lose any lines seems good."* -> delete
     the Eye cast exception (Emrakul, else Kozilek, else Ulamog); check Emrakul-only vs the unpruned tutor per game,
     every slower game to d8 b0 (+ shuffle salts).
  2. *"I would implement a simple bucketing anyway, because the search will find lines where it helps. I haven't seen
     your draft yet, but I think it is clear you want Mana, a threat or threat searcher, untapper(s) and at least one
     thing that that keeps mana."* -> implement Keep Mana discard buckets (KEEP buckets, never an order).
  3. *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when Omnath might
     need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still potentially a
     solid way to handle this without any significant increase in the search cost."* -> build a main-2 deferral of
     Eldrazi casts + Eye activations (always / only when Omnath can attack), measure quality + cost.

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
- flags: 0 unresolved (1 raised, FIXED in `25d043b6e`)
  - **Pre-combat Omnath bank vs a human/claude-play main 2** (raised in 77003, 77005, 77006, 77007, 77015; reproduced
    in 77015). `PerformPreCombatGreenBank` was gated on `!state.uses_second_main`, but human play and claude-play offer
    a post_main every turn. The bank tapped Breeding Pool / Simic Growth Chamber for {G}, so their {U} was gone in main 2
    (77015 T5: Kruphix dropped off the main-2 menu). Forests lose nothing (retained green pays what they pay).
    **Fix (`25d043b6e`, phase C):** when a main 2 will be offered (`uses_second_main || HumanPlayActive()`; the latter is
    false inside rollouts and after a `--choices-then-auto` hand-back), the pre-combat bank taps only LANDS whose every
    face is {G} and that carry no non-mana ability (`land_ungated_ability` empty, the Blood Sun inventory); creatures were
    already skipped. Single-main autonomous play is byte-identical (only Keep Mana holds Omnath). Re-check: replaying
    77015's CSV to the flagged frame (T5 post_main), Breeding Pool is now untapped, the pool is 6 G (was 7), and
    "cast: Kruphix, God of Horizons" is plan 0 of the main-2 menu. The viewer drives the same `--claude-play` engine
    path, and no per-land bank item appears on any menu (the BankManaTap menu stays off under the fold).
    Unit: the pre-combat case in `test_keep_mana.cpp` now checks the main-2 branch (Forest + Boseiju banked, Simic
    Growth Chamber + Breeding Pool left untapped, green survives two boundaries). Validation: unit 4569/4569, scenarios
    698/698, smoke (`THREADS=4 MTG_PGO=0`, makespan 97 min on a
    loaded host) 266/271, all 271 digests IDENTICAL to the cost-work smoke (`5e747118c`); the 5 failures are the known
    movers (4 Gods rows from phase A's bank fold, Cyclone d5 s1001 gi65 from the free-turn certificate). GT NOT accepted.
- Results (Claude / AI win turn): 77001 6/6, 77002 7/5, 77003 6/5, 77004 7/6, 77005 5/6, 77006 8/9, 77007 5/5,
  77008 5/5, 77009 7/7, 77010 7/5, 77011 6/5, 77012 7/6, 77013 7/6, 77014 6/6, 77015 6/7, 77016 5/5. All 16 won.
- Verified correct across the sweep: bank-fold amounts at every untap event (incl. 2x Awakening / 2x Reclamation,
  extra turns with no opponent upkeep), Kruphix/Stone conversion, Omnath retention + P/T, Eye discount (Emrakul 13,
  Ulamog 8, Kozilek full 10 without Eye), Eye tutor (to hand + shuffle), the Emrakul loop end to end (77009: two
  chained extra turns; 77012), legend-rule keep pick, Emrakul shuffle-back, Kozilek draw 4, annihilator, Ulamog
  cast/attack triggers, Kruphix devotion threshold, Karoo bounce, Myriad, Search for Tomorrow, shocks, fetches.
- AI-misplay candidates (Claude faster): 77005 (same kept 7; Claude T5 via Omnath 7/7 T4 + Eye/Emrakul T5, AI T6;
  budget-limited, not root-caused), 77006 (8 vs AI unwon by T8), 77015 (6 vs 7). Root-caused in phase C below: both
  are the STATIC KEEP RULE (USER-owned), not a search defect.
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

## Phase C -- AI-slower sweep games root-caused (2026-12-03, implementer C)
Method: replay Claude's CSV frame by frame (sweep binary `12a344795`), then `--choices-then-auto` hands Claude's board
to the SHIPPED search (d5 b20) at chosen frames; every bottom set of the AI's own kept hand is handed off the same way
(`logs/keepmana/tools/{bisect,bottoms,frame}.py`). The sweep's AI benchmark ran with the default max turns 8, so 77006's
"AI 9" is "not won by T8".
- **77015 (Claude T6, AI T7).** First divergence: the 2nd mulligan decision. Claude KEPT the 7 (Forest, Forest,
  Wilderness Reclamation, Kruphix, Search for Tomorrow, Horizon Stone x2) going to 6; the AI MULLIGANED it (static
  `curve_check two_drop`: no nonland card at printed MV <= 2 -- Reclamation 4, Search 3, Kruphix 5, Stone 5) and kept 5.
  The search handed Claude's kept 6 at T1 wins **T6** (with Claude's bottom, Horizon Stone, and with the AI-hint bottom,
  Kruphix, alike). The AI's 5-card bottom (Emrakul + Horizon Stone) is optimal: all 16 distinct bottom pairs handed to
  the search give T7 at best (5 of them T9). Its T2 held fetch (no land drop) is not a loss: playing and cracking Misty
  on T2 hands-off to T8 (the crack's shuffle changes the clairvoyant draws).
- **77006 (Claude T8, AI unwon by T8).** First divergence: the 2nd mulligan decision again. Claude kept Misty, Forest x2,
  Reclamation, Ulamog, Kruphix, Search (to 6, bottom Ulamog); the static rule mulliganed it (same reason: nothing at
  printed MV <= 2) and kept a 2-land 5 (Awakening x2, Eye, Exploration, Forest, Kruphix x2 -> bottom Kruphix x2). The
  search handed Claude's kept 6 wins **T6** (Claude itself T8; T7 with the AI-hint bottom, Forest). The AI's bottom is
  again the best available: of 12 distinct bottom pairs only its pick (Kruphix x2) wins by T10 (T10); the other 11 are
  unwon at T10.
- **Mechanism (both): the baseline static keep rule, a USER-owned policy.** `curve_check two_drop` counts printed mana
  value, so Search for Tomorrow (suspend {G}, a T1 play) and the 2-land ramp hands it starts do not count; the rule
  then mulligans 7s that the search turns into T6 wins into 5-card hands. No search defect, missing option, provider
  prune or card-modelling error was found; the bottom-trial machinery chose the best bottom in both games. Nothing
  changed; the keep rule and the keep table are the USER's (see Cost work: the same rule mulligans 67% of games).


## Keep-rule A/B for the cost gate (2026-12-03, parent) -- measurement only, USER decision
- Binary: commit 8638e11df (snapshot `build/scratch/keepmana/mullab/mtg`). One pooled batch, 2 threads (cores 4-5),
  held-out seeds 91001.., 150 games per arm, d5 b20, standard format. Logs: `build/scratch/keepmana/mullab/`.
- `curve_check two_drop` (baseline): avg 6.080, 3 unwon by the horizon, 16.4 s/game (57.1M units).
- `curve_check none`: avg 6.360, 9 unwon, 3.2 s/game (8.0M units, 7.1x fewer).
- Paired over the 139 games both arms won: none - two_drop = **+0.180 turns (se 0.079)**; 83 equal, 22 faster, 34 slower.
- Verdict: dropping the curve check clears the gate but plays measurably worse. The two-drop rule is doing real work
  despite the false mulligans phase C found (printed-MV counting misses Search for Tomorrow's suspend and 2-land
  ramp starts). Nothing adopted; the keep rule is the USER's.

## 5a -- mismatch harnesses (2026-12-03, parent)
- Binary 8638e11df (snapshot `build/scratch/keepmana/mullab/mtg`); logs `build/scratch/keepmana/s5a/`. 1 thread each.
- `MTG_FLAG_NONCONV=1`, d3 b10, seed 2002, 60 games: **0 `[nonconv]`** (avg 6.167; unwon gi29 s2031, gi50 s2052).
- `MTG_FD_ORACLE=1` (full depth is the default; `MTG_FULL_DEPTH` no longer exists), d5 b20, seed 2002, 30 games:
  **0 `[fd-diverge]`** (avg 6.133; unwon gi29 s2031).
- Skill nit: analyze-deck 5a's sample commands still pass `MTG_FULL_DEPTH=1` and `--lookahead-bottoming`; both are
  ignored by the current binary (it warns).
- Small samples, because the mulligan trials make each game cost ~10-30 s; widen after the keep decision.
- WIDENED 2026-12-04 (Release 25d043b6e, seed 3003, `build/scratch/keepmana/s5a2/`): `MTG_FLAG_NONCONV=1` d3 b10 60
  games **0 `[nonconv]`** (avg 6.067); `MTG_FD_ORACLE=1` d5 b20 40 games **0 `[fd-diverge]`** (avg 6.050). Totals: 120
  nonconv games, 70 fd-oracle games, 0 flags. (Per-job `flags` in a batch manifest accept only HeuristicArm levers;
  these two are process env.)
- Unwon s2031 gi29 (both d3 and d5): kept 7 = Eye, Forest, Exploration, Horizon Stone, Awakening, Kruphix,
  Reclamation (2 lands; Exploration satisfies `two_drop`). Missed the T4 land drop; still unwon at **b1000**
  (not starvation). Myriad Landscape (T5) is never activated and Kruphix is never cast by T8. With the horizon past
  max_turns no line wins, so the choice falls to the no-win tie-break (opponent life), which prices stored mana and
  ramp at zero -- the 5c2 failure mode for ramp decks. 5c2 is mandatory and deferred until the keep decision (each
  game currently costs ~10-30 s of mulligan trials; the default 24K-game check is ~50 h on 2 cores).

## 5b -- multi-depth (2026-12-03, parent; binary 8638e11df, seed 2002)
- d0: 300 games, avg **7.700**, **111 unwon** by T8 (wins: T5 11, T6 45, T7 78, T8 55) (`build/scratch/keepmana/s5b/`).
- d3 b10: 60 games, avg **6.167**, 2 unwon. d5 b20: 30 games, avg **6.133**, 1 unwon (the 5a runs).
- Monotone. The large d0 gap is expected: the Eye/Emrakul loop and the retention-bank lines need search (the known
  d0 loop gap, 6a). Small d3/d5 samples (mulligan-trial cost); widen after the keep decision.

## 5h -- viewer decision surface (2026-12-04, parent; Release 25d043b6e)
- `scripts/audit_viewer_decisions.py` (40 games from seed 9001): **PASS**. Expected {bounce, land_entry, legend_keep,
  target, tutor_etb}; observed those plus `discard`. No HARD MISS, no SELF-GUARD or DRIVER failure.
- Oracle advisory: Boseiju's "destroy target artifact, enchantment, or nonbasic land" -- goldfish-inert (carries the
  inert note); disclose in 6a. Eye of Ugin's tutor targets surface as main_phase plan variants + fail-to-find (phase B).
- Log: `logs/keepmana/viewer_audit.log`.

## 5i discard buckets -- DRAFT for the USER (2026-12-04, parent; not implemented, not measured)
Sheds only happen at cleanup with 8+ cards in hand and NO Kruphix in play (Kruphix: no maximum hand size); the 5h audit
saw `discard` decisions, so the site is live. Evidence pass running (`logs/keepmana/discard_analysis.*`). Proposed
buckets (quota first, everything counted net of the board; only overflow is shed):
1. **Lands** -- quota: land drops for the next 2 turns = 2 + 1 per Exploration in play. Colour first: keep one blue
   source (Breeding Pool / Simic Growth Chamber) if Kruphix is in hand and no blue source is in play. A second Eye of
   Ugin with one in play is dead (legend) and is never inside the quota.
2. **Ramp spells** (Search for Tomorrow, Nature's Lore, Exploration) -- quota: all, while lands in play < 7; beyond
   that they are overflow.
3. **Untappers** (Awakening, Wilderness Reclamation) -- quota: all. Copies stack (each copy is another full untap), and
   the kill is "Awakening + 10 mana, or Awakening + Reclamation + 7".
4. **Retention** (Kruphix, Horizon Stone, Omnath) -- quota: 1 if none is in play, else 0. A second copy of a legend in
   play (Kruphix, Omnath) is dead.
5. **Payoffs** (Emrakul, Ulamog, Kozilek) -- quota: 1 Eldrazi, Emrakul preferred.
Overflow shed order (first to go): dead legend duplicates (2nd Eye / Kruphix / Omnath with one in play) > extra
Emrakul copies (discarding Emrakul shuffles it and the graveyard back into the library, and Eye can re-find it, so
it is nearly free) > lands beyond quota > ramp spells beyond quota > extra retention > Ulamog > Kozilek > untappers.

## d0 / rollout evaluation (2026-12-04, evaluation agent 1 + parent; FINAL)
USER: *"We might want to evaluate whether the depth 0 problems are breaking anything for rollouts. If they are we might
need to do a bit of work there."* / *"Essentially I'm not worried about depth 0 much in particular, but I am concerned
about having really low quality leaves."* Raw numbers, paths and tools: `logs/keepmana/d0eval-handoff.md`.

**Verdict: no -- the leaves are not low quality for Keep Mana, and no rollout work is warranted.** The searched-play loss
at shipped settings is budget, not leaves.
- Setup: frozen 8638e11df, `MTG_BOTTOM_ROLLOUTS=0` on every arm (same kept hands at every depth; not comparable with
  5b), 100 paired games (s2002 x60 + s3003 x40). Reference d8 b0: 6.230; no arm beat it in any game, and every slower
  game is slower by exactly one turn.
- Ladder (pooled avg): d0 7.84, d1 b0 6.42, d3 b10 6.34, d3 b0 6.26, d5 b20 6.30, d5 b0 6.24, d8 b0 6.23. One searched
  ply over the d0 leaf recovers 1.42 of d0's 1.61-turn gap.
- Leaf fidelity (`MTG_FD_TRACE`, each real decision's committed value vs the game's realised win turn): of the
  leaf-valued decisions with a win, ~85% exact, ~10% one turn late, NEVER optimistic, 2+ late only twice (both d1);
  the "no win where a win exists" leaves sit in T8-edge games.
- Per-game attribution of the shipped-setting losses (single-game reruns reproduce the batch exactly):
  - d3 b10, 11 slower games: **8 budget** (d3 b0 = d8: s2002 gi11, 28, 37, 59; s3003 gi13, 19, 22, 36) and **3
    horizon/leaf** (s2002 gi6, 12, 30: early ramp decisions whose d0 leaf reads one turn late).
  - d5 b20, 7 slower games: **6 budget** (gi11/19/22/36 recover at d3 b0; s2002 gi6 and gi30 recover at d5 b0, T7 and
    T6) and **1 horizon/leaf** (s2002 gi12: d5 b0 still T8, d8 T7).
  So leaves cost ~0.03 turns at d3 and ~0.01 at d5; budget ~0.08 at d3 b10 and ~0.06 at d5 b20.
- d0's blind spot (`MTG_SOLVE_PROJ_TRACE`): generic EvalCard prices a non-haste creature at 0 from turn 6 on
  (`ExpectedAttacks` clamp(6 - turn + 1, 1, 5) minus one without haste) and never credits Emrakul's extra turn, so
  greedy skips the Eldrazi late (79 of 111 unwon d0 games end with an Eldrazi in hand, 87 with >= 6 lands). The
  duplicate-legend gate (USER-owned) does NOT matter: d0 with it off 7.673 vs 7.700, and searched-play rollouts already
  offer the second Emrakul (`g_searched_play`).
- Also covered by this evaluation: 5c budget starvation -- the shipped-setting losses are budget (8 of 11 d3 b10
  slower games, 6 of 7 d5 b20), recovering at b0; no suite-sizing action (play budgets are the USER's).
- Information-adding probe (KeepManaProvider `MTG_KM_XTURN_LETHAL` + `MTG_KM_XTURN_VALUE`, uncommitted in worktree
  `keepmana-d0eval`, default off, byte-identical off): d0 -0.25 (23 faster, 0 slower), d3 b10 -0.01 (2 faster, 1
  slower), d5 b20 0.00 (1 faster, 1 slower). The slower game (seed 3007 gi4, 6 -> 7 at both depths) is draw churn: the
  probe's T1 line also suspends Search for Tomorrow, whose shuffle changes the draws (base draws Omnath T3 and wins
  T6 on Omnath beats off banked green; the probe draws Reclamation and wins T7 with Emrakul + Ulamog). The four d1 b0
  movers were not individually diffed.
- Fixes, ranked (none adopted, none proposed for adoption now):
  1. Budget is where the searched loss is. Play settings are the USER's; not proposed.
  2. The extra-turn credit (information-adding): real for d0, ~0 for searched play. Not worth shipping on this
     evidence; it could matter if Keep Mana ever runs a shallower cell or a value leaf trained on d0 rollouts.
  3. Generic late-turn creature value (`ExpectedAttacks` fixed at turn 6, ignores max_turns): a cross-deck generic
     issue; out of scope here, noted for the disclosure.
  Nothing touches the duplicate-legend gate.

## fetch_hold_review -- Misty Rainforest x4 (2026-12-04, parent; Release 25d043b6e)
Policy: KeepManaProvider keeps the root default `ConsiderFetchHold` = false (crack on play, USER 2026-11-14 default);
human play and `MTG_UNPRUNED=fetch` still offer the battlefield hold and every target.
- Why no state earns the hold in this list (cards.json): no landfall, no library-top knowledge (shuffle timing is
  free), an uncracked fetch makes no mana so Awakening / Wilderness Reclamation / Omnath gain nothing from it, and
  Exploration / Simic Growth Chamber treat a fetched Forest the same as a held fetch. The only life cost is the
  fetch's 1 (+2 for an untapped Breeding Pool), irrelevant in goldfish.
- Measured: d3 b10, seed 95001, 150 paired games. CORRECTION: the arm was launched as `MTG_UNPRUNED=fetch`, but
  `MTG_UNPRUNED` is an EnvOn boolean (any value but "0" = on) that opens EVERY gate; the per-gate selector is
  `MTG_UNPRUNE=<names>`. So this arm is the ALL-GATES unpruned audit (5e/5f), the hold included: default 6.133 vs
  all-unpruned 6.140 (+0.007; 2 slower, 1 faster), units 32.0M vs 41.9M (unpruned 1.31x; the shipped narrowing
  is 1.31x cheaper at equal quality).
  - Faster in unpruned, gi51 (T7 -> T6): a different KEPT HAND (the bottom trial runs under the wider search), not a
    held fetch -- mulligan churn.
  - Slower in unpruned, gi7 and gi12 (T5 -> T6): same kept hand; the wider menus change a T2/T3 land/fetch choice
    at b10 -- budget dilution in the unpruned arm.
- Fetch-only arm (`MTG_UNPRUNE=fetch`: hold + every fetch target, other gates shipped), same 150 games: 6.140
  (+0.007; 2 slower, 1 faster), units 34.4M (1.08x). Faster gi51 (T7 -> T6) and slower gi18 (T6 -> T7) are
  different KEPT HANDS (the bottom trial runs under the wider fetch menu; gi18 keeps Misty instead of a Forest);
  slower gi12 (T5 -> T6) is the same hand with a different T2 land/fetch choice at b10 (budget dilution).
  No line that needs the hold appeared. Verdict: crack-on-play stays (reviewed answer for this list).

## 5c2 -- horizon-honest tie-break (2026-12-04, parent; Release 25d043b6e; REDUCED sample)
`MTG_PGO=0 MTG_BOTTOM_ROLLOUTS=0 scripts/leaf_tiebreak_check.py --blocks 4 --games 300 --threads 3` (play settings
resolve to d5 b20, provider KeepMana). REDUCED from the default 12 x 1000 (~50 h on 2-3 cores with bottom-trial
games), and bottom trials off on BOTH arms (same kept hands; the tie-break's effect on the bottom choice is not
measured). Output `logs/keepmana/tiebreak_nobr.txt`, per-game `logs/leaf_tiebreak/keepmana_nobr.out`.
- Gate 1 (aggregate): **KEEP THE DEFAULT (ON)** -- net -8 turns over 1200 paired (13 worse, 20 better), both halves
  -4; binding 2.75% of games. 11 of the 20 better games are unwon -> T8 (or T7) rescues: the opponent-life grade
  steers hopeless rollouts toward damage that finishes on the last turn. The known failure mode (stored mana priced
  at zero) does not dominate here.
- Gate 2 (per game, unlimited budget at d5): the 13 worse games, incl. the one win -> unwon (s1000000 gi50, T8 ->
  unwon), re-run with the tie-break ON at `--depth 5 --budget-ms 0` (`build/scratch/keepmana/tb_b0/`): **all 13
  recover** to the tie-break-OFF turn or better (gi50 T8; s1000000 gi225 and s1100000 gi183 reach T6, one turn
  better than the OFF arm at b20). PASS -- the tie-break deletes no line.

## 5i discard -- evidence (2026-12-04, parent; Release 25d043b6e)
- `analyze_deck.py --discard-analysis` (400 games d3 b10, single thread, `logs/keepmana/discard_analysis.json`):
  **3 labelled real sheds** in 400 games, all hand 8, all multi-optimal (ties); verdict STATUS_QUO_OK -- on 3
  decisions that verdict says nothing.
- Shed census (`MTG_SHED_STATS`, 40 games d3 b10, `build/scratch/keepmana/shed/census.err`): **real 2, rollout
  30,686** (22,466 with under 4 lands out), 1.03 sheds/cleanup; hand size at entry 8: 29,288, 9: 584, 10: 64. The
  rollouts that pick the plans shed constantly with no search above them (index 0 of the ranking), so the bucket
  policy can matter through the leaves even though real play almost never sheds.
- Bounding A/B (`MTG_SHED_WORST` vs default, 150 paired games d3 b10, seed 96001, ONE pooled batch,
  `build/scratch/keepmana/shed/bound.json`): **6.0733 vs 6.0733, 0 games changed** (digests differ, so the play
  moved, but no win turn did). Shedding the WORST-ranked card every time costs nothing measurable, so no shed ranking
  -- the bucket draft included -- can pay on this deck at this sample. Why, plausibly: the deck wins T5-T7 off mana
  that is banked, and the sheds happen with 8 cards (one card) mostly in low-land rollouts where the shed card is
  rarely the one the line needs.
- Recommendation for the USER (discard policy is USER-owned): do NOT implement the bucket draft now; it is inert at
  this sample. If you still want it, it is a no-cost modelling choice and I would build it behind
  `MTG_KEEPMANA_BUCKET_DISCARD` with a larger bound first.

## 5g -- earliest-win rule miner (2026-12-04, parent; Release 25d043b6e)
`MTG_DUMP_EWINS=1 MTG_SEARCH_ORDER=1`, d5 b200, `MTG_BOTTOM_ROLLOUTS=0` (mulligan cost off; kept hands differ from
shipped play), seeds 2002 (688 decisions) and 3003 (672 decisions), each stopped early in a long single-game tail
(my run; dumps `logs/keepmana/ewins_s2002_partial.jsonl`, `ewins_s3003_partial.jsonl`). Both seeds agree:
- ORDER rules: none with enough support.
- INCLUSION: Emrakul -0.52 / -0.49 (cast it; already cast), Nature's Lore / Omnath / Awakening slightly negative;
  Wilderness Reclamation, Kruphix, Horizon Stone, Kozilek, Ulamog, Search for Tomorrow positive (slower to cast THIS
  turn) with a small help count -- retention / setup cards whose value is cross-turn; leave to the search (no gate
  without a confirmed misplay).
- LAND: Forest first by a wide margin; fetch target Forest over Breeding Pool ~4:1.
Verdict: nothing to encode; KeepManaProvider stays Generic.

## Stage 6 -- report (2026-12-04, parent; DRAFT until 5g seed 3003 lands; local branch keepmana-analysis, not pushed)
**SUPERSEDED by "Stage 6 -- report (FINAL, 2026-12-06)" at the end of this ledger; kept as the 12-04 record.**
1. **Cards implemented:** Horizon Stone, Awakening, Wilderness Reclamation, Omnath, Kruphix's retention re-used (phase
   A: cross-boundary retention + the bank fold, USER-ruled "bank just before any untaps"); Eye of Ugin (Eldrazi {2}
   reducer + {7},{T} tutor to hand), Kozilek (cast-trigger draw 4, annihilator 4), KeepManaProvider (Generic
   behaviour) (phase B); pre-combat green bank keeps duals untapped when a main 2 is coming (`25d043b6e`, phase C).
   Re-coverage: missing [], every card full.
2. **Mulligan profile:** baseline defaults (min_lands 1, max_lands 5, no hand-score gate), static keep rule
   `curve_check two_drop`, 18 card scores. No keep table (blocked by the suite cost gate -- see 7).
3. **Avg win turn:** NOT from a suite run -- the deck is not in the suite (cost gate FAILED, 4.08x Hinata vs 3x).
   Standalone batches (seed 2002): d3 b10 6.167 (60 g), d5 b20 6.133 (30 g), d0 7.700 (300 g, 111 unwon by T8);
   held-out seeds: d3 b10 6.067 (s3003, 60 g), d5 b20 6.050 (s3003, 40 g), 6.133 (s95001, 150 g). Cost-gate run:
   d3 6.067, d5 6.117 / 6.033, 2HG d5 6.533.
4. **Verification:** 5a 0 nonconv (120 g) / 0 fd-diverge (70 g); 5b monotone; 5c the shipped-setting losses are
   budget (leaf eval); 5c2 keep the tie-break default (reduced sample, net -8/1200, gate 2 13/13 recover); 5d 16-game
   Claude-play sweep, all won, 1 flag FIXED, Claude faster in 3 (two root-caused to the static keep rule, one
   budget); 5e/5f all-gates unpruned audit +0.007 at 1.31x units (shipped narrowing earns its keep); 5g mining
   (2 seeds: nothing to encode); 5h viewer PASS; 5i discard: 3 real labels, 30,686 rollout sheds / 40 g, shed-WORST
   bound 0 games changed (no ranking can pay); fetch_hold_review: crack on play (fetch-only unpruned +0.007, churn);
   d0 / leaf evaluation: leaves not low quality.
5. **6a disclosure:**
   | assumption / heuristic | source | class | cost / why safe |
   |---|---|---|---|
   | passive goldfish opponent, clairvoyant search, max_turns 8, extra turns do not count (rounds) | engine / USER 2026-10-26 | global | standard |
   | first-main only (no `uses_second_main`); "attack with banked Omnath then cast Eldrazi in main 2" not expressible | engine | global, USER-owned | measurable with `MTG_FORCE_USES_M2` (not run) |
   | bank fold: tap every free source just before each untap (Reclamation, Awakening, our untap) | phase A, USER ruling | sound dominance fold | nothing can spend the mana in between |
   | pre-combat green bank (Omnath) taps {G} sources before combat; with a main 2 coming only all-{G} lands | phase A/C | sound | {U} kept for main 2 |
   | Omnath counts a `wild` (uncommitted multi-colour) unit as not green | phase A | modelling gap | bank fold always taps a {G} face; rare |
   | Karoo: one tap = {G}+{U} bundle; bounce prefers a tapped non-Karoo land | cards.json | engine rule | tempo cost real |
   | Reclamation's instant-speed window not modelled | cards.json | inert | pool's payoffs are sorcery-speed |
   | Boseiju channel (targets an opponent's permanent) | cards.json, USER 2026-10-05 | deferral, inert | advisory target text only |
   | Search for Tomorrow "may cast" collapsed to cast; Nature's Lore "may fail to find" not offered | cards.json | PROVISIONAL dominance | shuffle-only difference |
   | Misty: autonomous play cracks on play; human/unpruned keep the hold | root default, USER 2026-11-14 | prune | reviewed: hold never faster (fetch-only +0.007) |
   | d0 duplicate-legend gate (no 2nd Emrakul at d0) | USER 2026-08-29 / 11-18 | d0 policy | measured irrelevant (-0.027 at d0; rollouts offer it) |
   | generic EvalCard: non-haste creature worth 0 from T6, no extra-turn credit | TurnSolver (generic) | d0 / leaf greedy | d0 -0.25 if fixed, searched ~0 |
   | no-win tie-break = opponent life (prices stored mana at 0) | DecisionProvider default ON | leaf grade | 5c2: helps this deck |
   | provider: KeepManaProvider = Generic (no overrides); the AntiLifegain -> Generic move was not A/B'd | phase B | routing | AntiLifegain's hooks target its own cards |
   | static keep rule `curve_check two_drop` (counts printed MV; Eye counted as a land) | baseline profile, USER-owned | mulligan | mulligans strong 7s; A/B: `none` is +0.18 worse |
   | viewer CheckLine counts hand casts from the start-of-line hand ("Eye tutor -> cast" may read not-in-hand) | phase B | viewer gap | decision surface itself is fine |
   | hand view shows Emrakul at printed {15} with Eye out | sweep | cosmetic | payment is right (13) |
   Viewer: every card choice surfaced (5h); no auto-resolved decisions beyond Boseiju's inert target text.
6. **Accepted deferrals:** Boseiju channel (USER 2026-10-05).
7. **Next steps / USER decisions:** (a) the COST GATE route (recommended: generate the keep table first via your
   `MTG_ALLOW_UNTESTED_DECK=1`; alternatives: an amended keep rule counting Search's suspend / 2-land ramp starts,
   or cheaper bottom trials); after it: apply `rows.patch`, screen backstops, run tiers, accept GT, `check_gt_logs`,
   full-size 5c2. (b) Discard buckets: evidence says inert -- recommend not implementing. (c) Optional main-2 A/B
   (`MTG_FORCE_USES_M2`). (d) Skill nit: analyze-deck 5a sample commands pass dead flags (`MTG_FULL_DEPTH`,
   `--lookahead-bottoming`).

## Main-1 vs main-2 measurement (2026-12-04, parent; Release 25d043b6e; USER-owned -- measurement only)
`MTG_FORCE_USES_M2=1` vs default (single main), d3 b10, seed 95001, 150 paired games (`build/scratch/keepmana/fetchab/
m2*`): **6.180 vs 6.133 (+0.047; 10 slower, 3 faster)**, units 147.2M vs 32.0M (**4.6x**), CPU 15,891 s vs 2,265 s
(7.0x). The second main does not pay at the shipped budget: the extra frames dilute b10 and every mulligan bottom
trial pays them too. Slower games not individually recovered (measurement for the USER, nothing proposed).

## Perf round 2 + provider changes -- combined (2026-12-04, parent)
Branches (LOCAL): `keepmana-perf` (USER land / Eye prunes, Eye cast exception DELETED per the USER, horizon lever
experiment; write-up `docs/design/keepmana-perf.md`, cross-deck `docs/design/bottom-trial-horizon-crossdeck.md`) and
`keepmana-prov` rebased onto it at b6652e5c1 (discard KEEP buckets default ON; main-2 deferral levers default OFF;
write-up `docs/design/keepmana-provider.md`). Both get folded here at merge.
- **Validation of b6652e5c1:** mtg-test 4582/4583 (the one failure, `tier2 overflow: concurrent per-thread stores`,
  is a concurrency-timing test unrelated to Keep Mana; passes on rerun at 1 and 2 cores); scenarios 698/698; smoke
  (`MTG_PGO=0`, 3 threads) moved ONLY the known pre-existing movers (4 Gods rows + Cyclone d5 s1001 gi65); 266/271
  byte-identical.
- **Gate (gate3, one pooled batch, same rows and Hinata rows as perf's gate2, 4 threads, host load ~35):**

| ms/game | std d3 | std d5 | 2HG d5 | worst / Hinata worst (9,871) |
|---|---|---|---|---|
| Keep Mana combined (buckets ON) | 9,703 | 16,069 | 29,952 | **3.03x** (gate2 prunes-only 3.02x) |
| + `MTG_BOTTOM_TRIAL_HORIZON` v2 | 6,649 | 10,627 | 18,033 | **1.83x** (gate2 1.87x) |

  Units vs gate2: d3 1.00, d5 0.97-0.98, 2HG 1.04-1.05 (30-game rows; the provider's held-out A/B had 2HG 0.966).
  Win turns: one d5 s3003 game faster (6.05 -> 6.0333) and v2 2HG 6.5333 -> 6.5; none slower. Without v2 the deck
  stays AT the 3x line; v2 is the only measured route clearly under it. v2 cross-deck: 0 slower anywhere, but units
  UP on Walls (d5 +6.6%, 2HG +14.1%) and Storage Lands d5 (+4.5%) -- root cause: a clipped losing trial's line search
  returns no line, so every decision runs the fallback `SolveWithLookahead`; a fix is being measured (agent hzx3).
- **USER decisions open:** v2 adoption scope; main-2 deferral variant (recommend neither); bucket readings (unkept Eye
  between Ulamog and Kozilek, in-quota order, Omnath preferred keeper); pre-combat Omnath bank counts Breeding Pool /
  Growth Chamber as green.

## Horizon v2 fix, refute-lever audit, keep rule -- integrated (2026-12-05, parent)
**Integrated tree (LOCAL, not pushed):** `keepmana-analysis` sits on `keepmana-prov` 0b7f8e94b = `keepmana-perf` 68bfbd91b
(USER land/Eye prunes; horizon v2; refute lever + audit) + provider (discard KEEP buckets ON; main-2 deferral levers
OFF) + keep-rule measurement arm (OFF) + a comment fix. Both rebases checked by diffing the diffs (identical); the
only conflict was the HeuristicArm slot list (both slot sets kept). Old tips: `backup/keepmana-prov-b6652e5`,
`backup/keepmana-analysis-pre-int`. Write-ups folded here by reference: `docs/design/keepmana-perf.md`,
`keepmana-provider.md`, `bottom-trial-horizon-crossdeck.md` (sections 5-6), `proven-no-win-finish.md` (site audit),
`keepmana-keeprule.md`.
- **Validation of 0b7f8e94b:** mtg-test 4591/4591; scenarios 698/698; smoke (`MTG_PGO=0`, 4 threads) 266/271, the 5
  misses are exactly the known pre-existing movers (gods d0/d3/d5, gods2hg d5, cyclone d5 s1001).
- **Horizon v2 cost fix (hzx3, 6a79c1a0e): `MTG_BOTTOM_TRIAL_REFUTE`.** Root cause of v2's extra cost on Walls /
  Storage Lands: at horizon S the full-line search refuses leaf estimates past S, so a losing clipped trial returns no
  line and every later decision pays a fresh-budget fallback `SolveWithLookahead`. The lever ends a clipped trial at
  the first decision whose budgeted search covered every turn through S with no win, no truncation, no bind. v2 +
  refute vs off, units: Keep Mana d3 -26% / d5 -46% / 2HG -46%; Clerics -23 / -23 / -17.5%; Storage Lands -16.8 /
  -2.5 / -22.8%; Walls -9.7 / -5.7 / **+7.0%** (2HG: decisions where the search binds still pay the fallback; no sound
  way found). 0 slower games; lever-off byte-identical.
- **Refute-lever soundness audit (68bfbd91b):** ~380 budget reads classified (grouped: RECORDS 43, HARMLESS 95, 3
  SILENT-PRUNE classes): priced-ceiling stops (enumeration + bp derivation), dev-seq pass 2 stopping shallower than
  the pass-1 depth it reports, and go-off seeds that run only unbudgeted; plus cross-decision cache carry. Fix: a
  counter `budgetbind::t_silent` bumped at each, read ONLY by the refutation test (which also requires it unchanged
  since the game's last cache clear). Result: the refutation is a SOUND fold (complete relative to what the search
  itself walked); 39/2,870 refutations withdrawn, none of those trials would have won; unit 4579/4579, scen 698/698.
  Invariant (recorded in `proven-no-win-finish.md`): any new budget-dependent cut must book a bind, a truncation or
  `t_silent`. **Owed to the USER:** the go-off seeds (`seed_scope`, TurnSolver ~129696/129773) run only at an
  unlimited budget -- a pre-existing NO-UNBUDGETED-ONLY violation, never measured.
- **Amended keep rule (keeprule agent, 9c518f9f1 / write-up 9acfab511): `MTG_CURVE_EARLY_PLAY`, default OFF.** The
  two-drop curve check counts a nonland at min(printed MV, suspend cost) -- newly counts only Search for Tomorrow,
  Rift Bolt, Keldon Halberdier. Every suite deck holding one has a keep table (40-game A/B identical: inert). Keep
  Mana A/B, 200 games/shape/arm, seeds 61001/62001/63001:

| shape | mull >=1 off -> on | avg win turn off / on | paired on-off (se) | units on/off |
|---|---|---|---|---|
| d3 b10 | 69.5% -> 45.5% | 6.025 / 6.010 | -0.015 (0.043) | 0.631x |
| d5 b20 | 69.5% -> 45.0% | 5.970 / 5.990 | +0.020 (0.043) | 0.590x |
| 2HG d5 b20 | 64.5% -> 44.5% | 6.250 / 6.305 | +0.055 (0.046) | 0.637x |

  Pooled +0.020 (se ~0.026): noise (dropping the curve check entirely measured +0.180). d8 b0 on 115/116 moved games:
  slower 44 stay / 10 tie / 1 flip; faster 58 stay / 2 tie; net d8b0 turns d3 -11, d5 -3, 2HG +1 -- the moves come
  from a different kept hand, both directions. 2HG gi98 d8b0 (on arm) was still running after 7 h. Shuffle-salt
  replays of the 44 not run (the 600-game paired average is the stronger signal).
- **USER decisions open:** (1) v2 horizon + refute lever default and scope (all decks: Walls 2HG +7%; or a per-deck
  profile key, ~20-30 lines); (2) amended keep rule; (3) main-2 deferral variant (recommend neither); (4) bucket
  readings (unkept Eye between Ulamog and Kozilek, in-quota order, Omnath preferred keeper); (5) pre-combat Omnath
  bank counts Breeding Pool / Growth Chamber as green; (6) the unbudgeted-only go-off seeds.
- **Gate4 (one pooled batch on 0b7f8e94b, gate3's rows x 4 Keep Mana arms + the Hinata rows, 5 threads, `MTG_PGO=0`;
  `build/scratch/kmprov/gate4/`).** ms/game (thread wall; units/game in brackets); Hinata worst = d5 8,694 ms:

| arm | std d3 | std d5 | 2HG d5 | worst / Hinata worst |
|---|---|---|---|---|
| base (prunes + buckets) | 9,583 (135K) | 14,607 (212K) | 26,826 (376K) | **3.09x** |
| + v2 horizon + refute | 6,031 (87K) | 7,504 (107K) | 13,326 (194K) | **1.53x** |
| + amended keep rule | 6,785 (99K) | 10,796 (155K) | 22,054 (306K) | **2.54x** |
| + both | 5,115 (72K) | 5,917 (82K) | 11,400 (167K) | **1.31x** |

  Win turns on these small gate rows (d3 15 / d5 120 / 2HG 30 games): base 6.000 / 6.067 / 6.533; both 6.000 / 5.975 /
  6.433 -- no arm slower on any shape. Base sits just over the 3x line (3.02-3.09x across gate2-4; noise); either
  USER decision alone brings the deck under it, both together to 1.31x.
- **USER ruling (2026-12-05), verbatim:** *"We should not be changing the mulligans in order to get it below the
  gate."* The amended keep rule is therefore NOT a route under the gate. The gate route is the v2 horizon + refute
  lever (1.53x). Whether to adopt the keep rule for play-quality reasons is a separate policy question. A held-out A/B
  of base vs v2+refute (200 games/shape, seeds 66001/67001/68001) is running: `build/scratch/kmprov/joint2/`.
- **USER ruling (2026-12-05), verbatim, on v2 horizon + refute lever:** *"That also sounds like the same kind of deal. It
  is a change meant to cheat the gate rather than optimize play."* So v2 + refute are NOT a gate route either. Both
  stay default OFF, and the joint2 A/B was stopped. The gate must be met by making Keep Mana's play search itself cheaper:
  find and collapse wasted branching in its decisions, which also cheapens the bottom trials since they are full
  games at play settings. The base tree is 3.02-3.09x. Per the USER's earlier plan (references before any profile
  work), that work starts once the USER's Keep Mana references are in; the viewer is up from the primary checkout.
  USER, same exchange: *"We don't need to optimize mulligans. That is what the mulligan profile does."* (The keep table
  later replaces the pre-keep-table bottom trials, so the mulligan path is not an optimization target.)
  USER clarification, verbatim: *"Or rather than optimize to reduce its cost by making it weaker."* / *"So, to be clear
  reducing its cost by reducing the cost of search is a great thing, because it helps everywhere. What I don't want to
  do are changes that only impact the performance before the mulligan profile. That is what I consider cheating the
  gate."* => the route under the gate is a general search-cost reduction (sound collapses of wasted branching,
  per-node cost) found on Keep Mana's decisions; the base tree is 3.02-3.09x.
- **USER ruling (2026-12-05), verbatim, on the pre-combat Omnath bank:** *"Simic Growth Chamber is the only difficult
  one because the blue will be wasted. If we need the mana for later and don't have lethal we should keep it up.
  Otherwise we can tap."* So Breeding Pool (and every other {G} source) stays in the bank. Simic Growth Chamber is
  banked only when the attack is lethal or its mana is not needed later this turn; otherwise it is held up. To be
  implemented (the base bank, `PerformPreCombatGreenBank`, banks every free {G} source, Chamber included). Also: the
  USER will add references when possible; search work is not blocked on them. The keep-rule d8b0 straggler was
  stopped (the lever is deleted).
- **USER decision (2026-12-05), verbatim:** *"I think we should be doing the main 2 thing I mentioned since Omnath likes
  to be able to attack with power."* -> adopt the main-2 Eldrazi deferral. Brief `logs/keepmana/m2-brief.md`: build
  the Growth Chamber bank rule, measure A (always) vs B (Omnath turns) with it, then the USER picks the variant.

## USER rulings 2026-12-05 (late): Ulamog targets, main-2 variant
- **Ulamog cast-trigger targets.** *"1. Yes, that makes sense to me. There is nothing on our end that we want to remove. Also, I don't believe we really care what it hits on the opponent's side so we should just choose 2 permanents and call it a day."*
  - When the opponent has enough permanents, the Ceaseless Hunger trigger (2 targets) and the Infinite Gyre trigger (1 target) each become ONE option: opponent permanents only, in a fixed deterministic order.
  - This is a provider restriction, USER-approved as a lossy, deck-level prune.
  - Assigned to the next search-cost agent (searchcost #3).
  - Open, put to the USER: in the case where CR 603.3d forces the trigger onto our own permanents (the opponent has too few), may that pick be fixed too? Until they answer, it stays searched.
- **Main-2 variant.** *"2. Either are fine, but I think we should include the untappers and eldrazi there whenever we do main 2."*
  - The untapper deferral (`MTG_KEEPMANA_M2_DEFER_UNTAP`) goes with the Eldrazi deferral.
  - A+U vs B+U is chosen on the m2 A/B data (units, then avg win turn).
- **Go-off seeds (former open question 4): not a Keep Mana item.**
  - The constructed cast seeds fire only on a card in hand with `blink_cost` or `etb_untap_lands`: Cloud of Faeries, Eldrazi Displacer, Emiel the Blessed, Peregrine Drake. The Replenish seed fires only under the Gods provider.
  - Keep Mana holds none of these. Only the decks Eldrazi Displacer Flicker and Gods do.
  - The NULL seed (apply nothing, then combat) duplicates the idle pass that the plan loop always offers.
  - So `seed_scope` being unlimited-only cannot move Keep Mana's play.
  - It stays a fleet item that the NO UNBUDGETED-ONLY rule says is owed (`proven-no-win-finish.md` item 3). It is not a USER question.

## USER amendment to the discard buckets (2026-12-05)
*"I would keep a singletone Eye over quite a few things. It can even help with mana, so it should fill that bucket when we are doing okay on mana, but it probably should not be prioritized over a singleton Emrakul. We only need 2 untappers generally."*

Parent's draft of the encoding (shown to the USER; defaults taken; queued for the next m2/provider agent):
- **Threat bucket order:** Emrakul > Eye > Kozilek > Ulamog. Before this it was Emrakul > Kozilek > Ulamog > Eye.
- **Lands bucket:** a singleton live Eye fills one land-quota slot when we are "okay on mana".
  - The Eye then ranks first among lands, after the Kruphix blue-source rule.
  - Default definition of "okay on mana": we control at least 4 lands that make {G}.
- **Untapper quota:** 2, counted net of the untappers we have in play. It used to be all of them.
  - Kept first: one Awakening plus one Wilderness Reclamation. That is the "Awakening + Reclamation + 7" kill.
- **Shed order** (first to go):
  1. dead legend copies
  2. unclassified cards
  3. extra Emrakul copies
  4. lands beyond the quota
  5. ramp beyond the quota
  6. untappers beyond 2
  7. extra keepers
  8. an unkept Ulamog
  9. an unkept Kozilek
  10. an unkept singleton Eye
  11. the quota cards, in this order: ramp > lands past the first > the keeper > the threat > the first land > the untappers
- USER, same exchange: *"Also, I wouldn't deprioritize Myriad landscape unless we have a fair amount of mana out. When it is earlier the card is pretty strong."*
  - Draft: while we control fewer than 5 lands, Myriad Landscape ranks first among lands. It still comes after the Kruphix blue-source rule and after an Eye admitted under "okay on mana". From 5 lands on, it ranks last, as now.
  - The threshold of 5 is the parent's default. It was put to the USER.
- USER, refining "okay on mana" for the Eye: *"For Eye of Ugin I would still try to have at least 5 non-eye lands, but I guess that means that our 6th could be eye."*
  - Encoding: a singleton Eye takes a land-quota slot only when our non-Eye lands in play, plus the non-Eye lands already kept ahead of it, number at least 5.
  - So the Eye can be our 6th land, never one of the first 5. This replaces the "4 green lands" default.
- USER confirms two readings:
  - *"A second Emrakul is not 100% dead, but relatively low priority compared to other things."* This matches the encoding: it is not dead, and extra Emrakul copies are shed third.
  - *"Omnath seems like the best keeper of the keep mana cards in Goldfishing because it cannot be killed there and can attack."* This matches the keeper order Omnath > Kruphix > Horizon Stone.
- USER: *"1. Awakening should actuallly be top priority and kept over Wilderness Reclamation, since it gives 2 additional taps. The Myriad Landscape adjustment seems okay unless we are lacking in untappers. In that case I would keep it as-is to fetch more mana."*
  - Untapper keep order: Awakening > Reclamation.
  - Myriad Landscape keeps its early rank at 5+ lands while the untapper quota of 2 is unfilled. "Lacking" = fewer than 2 untappers in play plus kept in hand; the parent's default.
- USER, on the forced own-side Ulamog target: *"2. Fixed seems fine as well, but we should work on a good heuristic for this. We might need to be careful of exiling too many lands as that greatly decreases our ability to store mana. Preferably we would target useless effects like extra store mana cards first."* Draft ranking: `logs/keepmana/searchcost-3-addendum.md`.
- USER: *"That order is probably okay. Realistically we won't need to exile most of those essentially ever, especially as we should never cast the second Ulamog."*
  - The forced-target ranking is approved.
  - New prune: no second Ulamog cast while one is ours. It is queued for search-cost #3; it must not catch Emrakul, whose cast trigger is the extra turn.
- USER on suite admission: *"We should do the search work first anyway. Let's try to get it under 3x as that shouldn't require much."*
  - Admission waits for the search-cost work: the Ulamog prunes, the overrun fix and the main-2 tail at no more than base cost.
  - Then re-measure the gate.
- USER on the start-gate overrun, which was diagnosed but not built (`logs/keepmana/searchcost-handoff-2.md`, "Overrun diagnosis"): *"We could look into it for sure once we are done with other changes."*
  - It is fleet-wide follow-up work after Keep Mana's changes land, on its own branch with its own fleet A/B.
  - It is not part of the Keep Mana gate route.

## USER references s1-s11 (2026-12-05) -- ref_bench on the integrated base (src a9c2be34c)
The references are committed in the primary checkout (d9b8bdd20) and on keepmana-analysis (114dd084b). All are on autosave.

`scripts/ref_bench.py --deck keep_mana`, with the exact kept hands (`--force-mulligan`) and the committed play policy:
- Human 7.455, search 6.636 (no-win scores 9).
- The search was faster in 6 games; that includes winning all 3 of the human's no-win hands (s2, s8, s10) on T7.
- 1 shortfall: s7. The human won T6 (Eye on T5 -> Eye tutor for Emrakul T6 -> extra turn); the search took T7.
- s7 recovers to T6 with no time limit at d3, d5 and d8 (d8 b0 59,664 units; d5 b0 537,525; d3 b0 41,552). So it is BUDGET, not an unfindable line.
- Re-bench s7 on the integrated tree once the search-cost work lands.
- The 16 mulligans in 11 games (one 7-card keep) explain most of the human's slower games.

## 2026-12-05 13:40 UTC -- search-cost #4 done (branch keepmana-search, local)
- Commits 38d6dd58e (generic fixed-target hook), cc6602256 (Keep Mana opt-in), dfc656a08 (dup-legend fold), e986ecba6 (units), 75ac11211 (write-up §5).
- Units 4591/4591, scenarios 698/698, smoke 266 pass / 5 known movers (gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001; digests identical to the prior smoke).
- Held-out A/B (off -> on): std d5 120 g 6.1083 -> 6.1083 (1/1), units -14.8%; 2HG d5 60 g 6.1833 -> 6.1833 (0/0), -20.0%; d3 b10 120 g 5.9667 -> 5.9500 (2/0), -13.5%. Slower game 731047 (T2 budget re-spend, neither change consulted) recovers at d8 b0 (both T6, same digest).
- Gate (same run): Keep Mana 2HG d5 19,882 ms/game vs Hinata std d5 10,411 = **1.91x** (gate4 3.09x). Units ratio 3.15x (units are not shape-neutral; the gate is ms).
- Ulamog ranking as built: opponent permanents (lowest power first); for the Gyre's destroy our indestructibles; useless own permanents; lands (non-utility, least mana, fewest colours, tapped first); forced rest.

## 2026-12-05 18:00 UTC -- how much of the search's speed is clairvoyance (USER question on the references)
- Paired 60 std d5 b20 games, seeds 734000+, binary = keepmana-search tree: shipped (clairvoyant) search 6.0500 vs
  `MTG_NC_SEARCH=1` (plans against reshuffled unknown libraries, plays the real draws) 6.3833: **+0.333 turns blind,
  se 0.081, t 4.1; 16 games slower blind, 0 faster, 44 same**; no-wins 2 -> 3. Blind cost ~34x wall (instrument only).
  Logs `build/scratch/kmnc/`.
- ref_review on the USER's 11 references (6 where the search won earlier): hints s1 T4 / s2 T1 / s10 T5 misplay,
  s6 + s8 mixed, s9 clairvoyance. Every lost turn but s6 T6 differs in a shuffling play (Search for Tomorrow,
  Nature's Lore, Myriad, Misty), so the later draws differ and a one-game hint is mostly shuffle luck. s6 T6 (same
  next draw) is the clean case: the search cast Kozilek + Wilderness Reclamation + Misty + 2 Awakening.
- Integration: keepmana-search cherry-picked onto keepmana-analysis (src tree identical to keepmana-search).

## 2026-12-06 -- m2 #5 done; keepmana-m2 integrated
- m2 #4/#5 (keepmana-m2 00f89e91c, bf777b792, 715f34c32): split-tap rule keeps Simic Growth Chamber's {U} when the
  post-combat tail would spend it (fixed d5 gi100); executor tail re-entry stamp cleared at main 1 (the cross-job
  "cache leak" and d3 gi14 were this one defect); **B+U is the default** (one lever MTG_KEEPMANA_M2_DEFER_OMNATH;
  variant A and the separate untapper lever deleted -- USER: "Either are fine, but I think we should include the
  untappers and eldrazi there whenever we do main 2"); **the USER's bucket amendment is the only discard path**.
- Validation at the m2 tip: KM units 38/38, mtg-test 4589/4589, scenarios 698/698, smoke = the 5 known movers only.
- Confirmation A/B (150 g/shape, fresh seeds, base = lever off): d3 6.0267 -> 5.9933 (6/1), d5 6.0933 -> 6.0267 (11/1),
  2HG 6.3333 -> 6.2800 (8/0); units 0.975x / 0.946x / 0.975x. Both slower games recover at d8 b0.
- For the USER (information): "if we need the mana for later" is read as including the {U} a post-combat tail payable
  either way would spend (keepmana-m2-defer.md 6.1).
- Integration: keepmana-m2 cherry-picked onto keepmana-analysis (after keepmana-search); conflicts only in the lever
  lists (HeuristicArm.h, DecisionProviders.h). Diff-of-diffs: (keepmana-m2 -> HEAD) == (base -> keepmana-search),
  9 files +622/-3, line-identical. Chain build/scratch/kmint/chain.sh: build, units, scenarios, smoke, gate, ref_bench.

## 2026-12-06 03:30 UTC -- integrated tree validated; COST GATE PASSES (1.99x)
Chain `build/scratch/kmint/` at c69fedeb5 (cores 0-5, 6 threads; host shared with another container):
- mtg-test 4597/4597; scenarios 698/698; smoke 266 pass / 5 fail = exactly the known pre-existing movers (gods d0/d3/d5
  s1001, gods2hg d5 s1001, cyclone d5 s1001; same digests as before). Keep Mana has no suite rows yet.
- **Gate (one pooled run, the regression shapes, thread-wall ms/game):** Keep Mana 2HG d5 18,571 (worst), std d5
  14,203 (s2002+s3003 pooled), d3 6,873; Hinata std d5 9,312 (worst), 2HG d5 9,080, d3 4,634. **1.99x** (units/game
  ratio 2.87x). Was 3.74x at Stage 4-bis, 3.09x at gate4. Averages: KM d3 6.000, d5 6.0667 / 6.0167, 2HG 6.4667.
- **ref_bench on the USER's 11 references (committed policy):** human 7.455, search 6.364 (was 6.636); **0/11 short**
  (s7 now T6 = human), 8 faster than human.
- Next: Stage 5j suite admission (apply `logs/keepmana/rows.patch`, backstop screening, tiers, GT accept,
  check_gt_logs), then full-size 5c2, then the Stage 6 report update.

## 2026-12-06 05:50 UTC -- Stage 5j suite admission DONE (admission agent; report `logs/keepmana/admission-report.md`)
Commits 2e7d82d27 (rows, all three tiers + `keepmana2hg` canary), 4e7e6ca18 (unbudgeted backstops), 1cb9d3325
(`test/suite_cost.json`: 18,570.6 ms/game, 2HG d5 worst; Hinata 9,311.5 in the same run = **1.99x**), 79c75b732 (GT).
- Backstop screen (28 blocks x 3 games x d3/d5, budget 0): budget-0 play is degenerate on this deck (118/168 games
  > 5 s, 6 d5 games hit the 2M-unit cap). Rows: REGRESSION 30221 x2; OVERNIGHT 30201 and 30181 (1 game each). 1.4-2.8 s
  per row in the tier run, none abandoned.
- ONE pooled smoke+regression+overnight run filtered to keepmana/keepmana2hg (makespan 54m37s): all pass, 24 new keys,
  0 changed; scenarios 698/698; viewer protocol 0 drift. Accepted filtered (the five pre-existing movers untouched).
  `check_gt_logs.py` 1598 consistent; `suite_gate.py --require "decks/Keep Mana"` ok. Regression digests equal the
  cost-gate run's.
- Full-size 5c2 (12 blocks x 1000 games per arm, d5 b20, one batch) RUNNING since 04:49 UTC, marker
  `build/scratch/kmadmit/TB_DONE`, report `tb.report`.
- USER 2026-12-06: mulligan profile and value leaf ON HOLD (possibly another machine). Next: rebase onto the shared
  branch + push via the queue once 5c2 is in.

## Stage 6 -- report (FINAL, 2026-12-06, parent)
1. **Cards implemented:** Horizon Stone, Awakening, Wilderness Reclamation, Omnath (cross-boundary retention + the
   USER-ruled bank fold "bank just before any untaps", Kruphix's retention re-used); Eye of Ugin (Eldrazi {2} reducer +
   {7},{T} tutor), Kozilek (cast-trigger draw 4, annihilator 4). Re-coverage: missing [], every card full.
2. **Provider (KeepManaProvider = Generic + Keep Mana hooks), all USER-ruled:** land searches = 1 option (Breeding Pool
   for whatever can fetch it, Forest otherwise); Eye tutor = Emrakul, else Kozilek, else Ulamog; Ulamog cast-trigger
   targets fixed (opponent permanents; forced own-side pick by the approved ranking); no second Ulamog cast while one
   is ours; duplicate-legend fold; discard KEEP buckets with the USER's 12-05 amendment (the only discard path);
   pre-combat Omnath green bank with the Simic Growth Chamber rule (held up when its {U} is needed later and the attack
   is not lethal); **main-2 deferral B+U DEFAULT ON** (Eldrazi casts, Eye activations and untappers move to main 2 on
   Omnath turns; `MTG_KEEPMANA_M2_DEFER_OMNATH`). Confirmation A/B (150 g/shape, fresh seeds): d3 6.0267 -> 5.9933,
   d5 6.0933 -> 6.0267, 2HG 6.3333 -> 6.2800, units 0.95-0.98x, both slower games recover at d8 b0.
   Deleted (USER rulings 12-05, "cheating the gate"): the v2 bottom-trial horizon + refute lever and the amended keep
   rule `MTG_CURVE_EARLY_PLAY`; the main-2 variant A and the separate untapper lever.
3. **Mulligan profile:** baseline defaults + static keep rule `curve_check two_drop`, 18 card scores. **No keep table and
   no value leaf: USER HOLD 2026-12-06** (*"I will probably wait on the mulligan profile and value-leaf for now.
   (possibly passing it off to another machine)"*). The deck is in the suite, so both generators' gate is open.
4. **Avg win turn (suite GT, accepted 2026-12-06, no keep table):** smoke d3 5.8000, d5 5.9500, 2HG d5 6.2500, d0
   7.4890; regression d3 6.0000, d5 6.0667 / 6.0167, 2HG d5 6.4667, d0 7.4230; overnight d3 5.7600, d5 5.9633 / 5.9500 /
   6.0500 / 6.0533, d0 7.3990-7.4695. USER references (11 games, exact kept hands): human 7.455, search 6.364, 0/11
   short. Clairvoyance share (60 paired d5 games): blind search +0.333 turns.
5. **Cost / suite:** 1.99x Hinata (2HG d5 18,571 ms/game vs Hinata 9,312, same run; Stage 4-bis was 3.74x). Admitted
   2026-12-06 (24 keys: smoke 4, regression 7, overnight 13 incl. unbudgeted backstops 30221 / 30201 / 30181);
   `check_gt_logs` consistent; `suite_gate --require` ok. Overnight rows are the small ENTRY set (expand at keep-table
   adoption).
6. **Verification:** 5a 0 nonconv / 0 fd-diverge; 5b monotone; 5c losses are budget; 5c2 full size: net +5 / 12,000
   paired (tool verdict OPT OUT, halves disagree; USER decision, tie-break stays ON meanwhile -- section below); 5d 16-game Claude-play sweep, 1 flag FIXED; 5e/5f
   unpruned audit +0.007 at 1.31x units; 5g mining (2 seeds) nothing to encode; 5h viewer PASS (re-checked in the
   admission tier run: 0 drift); 5i buckets implemented per the USER; fetch_hold_review crack-on-play; d0/leaf
   evaluation: leaves not low quality. `verify_deck.py` full run: owed on the rebased push tree.
7. **6a disclosure -- changes since the 12-04 table** (rows not listed stand as written there):
   | assumption / heuristic | source | class | cost / why safe |
   |---|---|---|---|
   | main 2 on Omnath turns: Eldrazi / Eye / untappers deferred (B+U) | USER 2026-12-05 | provider order, USER-owned | A/B above; replaces "first-main only" |
   | land search -> 1 option; Eye tutor -> Emrakul (else Kozilek, else Ulamog) | USER 2026-12-04 | lossy provider prune, USER-approved | Emrakul-only vs unpruned checked per game, slower games at d8 b0 |
   | Ulamog targets fixed; no 2nd Ulamog | USER 2026-12-05 | lossy provider prune, USER-approved | goldfish: opponent side inert |
   | discard = KEEP buckets (USER amendment) | USER 2026-12-04/05 | provider, USER-owned | evidence: shed-worst bound changes 0 games |
   | Growth Chamber pre-combat bank rule | USER 2026-12-05 | provider | split-tap fix keeps {U} for the post-combat tail |
   | no-win tie-break = opponent life | DecisionProvider default ON | leaf grade | 5c2 full size (result section) |
8. **Accepted deferrals:** Boseiju channel (USER 2026-10-05).
9. **Open / later:** keep table + value leaf (USER hold); the start-gate overrun fix (fleet-wide, after Keep Mana lands,
   tradeoffs to the USER first); deck screening (future). Skill nit: analyze-deck 5a sample commands pass dead flags
   (`MTG_FULL_DEPTH`, `--lookahead-bottoming`).

## 2026-12-06 18:48 UTC -- 5c2 FULL SIZE done (admission agent; `logs/keepmana/admission-report.md` section 5)
`scripts/leaf_tiebreak_check.py` at the admitted tree (src 272f35dd3), 12 blocks x 1000 games per arm, play settings
d5 b20, bottom trials ON, ONE pooled batch, 6 workers, 04:49 -> 18:48 UTC (`logs/leaf_tiebreak/keepmana_full.*`).

| split | games | net turns (neg = tie-break helps) | worse | better |
|---|---|---|---|---|
| half A | 6000 | +5 | 29 | 25 |
| half B | 6000 | +0 | 29 | 28 |
| ALL | 12000 | **+5** | 58 | 53 |

Binding: 111 of 12,000 paired games changed (0.925%). Tool verdict: OPT OUT ("the halves disagree -- re-run at 2-4x
--blocks to confirm before acting"); it names the likely mechanism for a ramp deck (opponent life at the horizon is a
damage-race proxy; stored mana is priced at zero). The reduced 12-04 run (bottoms off, 1,200 g) read -8 (20/13), all 13
worse games recovered at b0. +5/12,000 = +0.0004 turns/game; sign test 58 vs 53 is noise.
- **USER decision (open):** keep `GradesNoWinLeaf` ON for Keep Mana, or opt out. Gate 2 (the 58 worse games at an
  unlimited budget, depth the base arm won at) is NOT run yet; queued after the push. Until the USER answers the
  default stays ON (the current setting; no change to GT).

## 2026-12-07 18:20 UTC -- LANDED on phase-1-2-deck-analyzer (parent)
- Branch `keepmana-push` (worktree `.claude/worktrees/keepmana-push`), rebased four times onto origin; last rebase onto
  origin at 16:27 UTC, range-diff 118/118 identical. Landed **ca1f9299e** through the push queue.
- Validation under the lease: Release build, `mtg-test` build + unit PASS, smoke ALL PASS (283/283, per-game audit 0
  play changes), `check_gt_logs` 1653 consistent / 0 stale. Windows CI watched in the background.
- GT accepted before landing (ours, proved with origin's binary): gods smoke d0/d3 s1001, cyclone smoke d5 s1001, gods
  regression d5 / gods2hg regression d5 s1011, gods regression d0 / cyclone regression d5 s2002 -- all neutral or faster.
- Mulligan profile + value leaf: ON HOLD (USER; possibly another machine).
- 5c2 gate 2 (the 58 worse games, tie-break ON, d5 b0, plus a b20 repro of each) launched 18:21 UTC,
  `build/scratch/kmgate2/`, keepmana worktree binary (the one 5c2 ran on).

## 2026-12-07 22:00 UTC -- 5c2 gate 2 (full-size run's 58 worse games), parent
One pooled batch (`build/scratch/kmgate2/`, keepmana worktree binary = the 5c2 binary, 6 threads, cores 0-5): each worse
game re-run tie-break ON at d5 b20 (repro) and at `--depth 5 --budget-ms 0` (gate 2), chunk form seed = base+gi,
game_index = gi.
- Repro: **58/58** reproduce the 5c2 leaf-arm turn exactly (the pairing is sound).
- Gate 2 at d5 b0: **57/58 recover** to the tie-break-OFF turn or better (gi188 s1300000 took 2.25 h uncapped -> T7).
- The one exception, **s1900000 gi48** (OFF T7, ON T8 at b20): ON d5 b0 still T8; OFF d5 b0 T7; **ON d8 b0 T7 with the
  same game digest as OFF d5 b0** (b12484b39b35abdb). So it passes the repo's slower-game bar (recovers at d8 b0) but
  not 5c2's own gate 2 (d5 b0): at d5 the tie-break grades the beyond-horizon no-win leaves differently and picks a line
  one turn slower; once the win is inside the horizon both arms play the identical game. A grading preference at d5,
  not a deleted line. The decision turn was not logged (cause = inference; consistent with the tool's named failure
  mode, stored mana priced at zero).
- Verdict for the USER decision: gate 1 net +5 / 12,000 (halves +5 / +0), gate 2 57/58 at d5 b0 and 58/58 at d8 b0.
  Parent recommendation unchanged: keep ON pending a 2-4x --blocks re-run; the USER decides.

## 2026-12-07 -- USER decision on the tie-break: option 3, RE-RUN 5c2 LARGER (likely on the other machine)
USER: *"Let's add 3 to the note and I will probably have the other machine run it."* Option 3 = re-run the 5c2
tie-break check at 2-4x the sample BEFORE the mulligan generation, because `GradesNoWinLeaf` changes play and a keep
table / value leaf is fitted to the play it was generated under. Until the re-run is read and the USER decides,
the default stays ON (current setting, current GT).

**The run (do this FIRST on the generation machine, before `mullgen.sh run`):**
```
python3 scripts/leaf_tiebreak_check.py "decks/Keep Mana/Keep Mana.cod" --blocks 36 --seed-base 3000000 --tag keepmana_x4
```
- Fresh seeds (first run used blocks at 1,000,000-2,100,000, spacing 100,000), so this is an independent 36,000-pair
  sample; together with the first run it is 48,000 pairs = 4x. Deck PLAY settings (d5 b20, provider KeepMana), both
  arms in ONE pooled batch, all cores (machine's `nproc`). Cost: the 12-block run was ~84 core-hours (14 h on 6
  threads), so this is ~250 core-hours.
- Read: the new run's verdict on its own, its halves, and the pooled 48,000 (add the first run's +5, 58 worse / 53
  better). Then gate 2 for every new worse game: re-run it tie-break ON at `--depth 5 --budget-ms 0` (chunk form
  seed = block seed + gi, game_index = gi), and any that do not recover at `--depth 8 --budget-ms 0` (gi48 pattern).
  The first run's gate 2: 57/58 recover at d5 b0, s1900000 gi48 only at d8 b0 (same game digest as tie-break OFF).
- **USER ruling on the outcome (2026-12-07):** *"But if the tiebreak is still worse I would probably drop it."* So:
  - **Still worse** = the new 36,000-pair run AND the pooled 48,000 both read net > 0 (tie-break raises the average):
    **opt out**, without waiting for the USER, BEFORE the mulligan generation. Report it.
  - **Better or neutral on both** (net <= 0): keep the default ON and go ahead with the generation.
  - **They disagree** (one > 0, one <= 0): that is the case the ruling does not settle -- report both numbers and
    ask the USER before generating.
  The opt-out, when taken:
  `bool GradesNoWinLeaf() const override { return false; }` in the Keep Mana provider, a record in
  `docs/design/horizon-honest-leaf.md` (like 4c Snow), and a filtered GT accept for keepmana/keepmana2hg -- all
  BEFORE the mulligan generation freezes its commit.
- Context for the reader: Snow opted out at +8/12,000 with halves agreeing (+5/+3); NivMizzet kept it at -20. Keep
  Mana's first run: +5/12,000, halves +5/+0 (disagree), 111 changed games.

## 2026-12-07 22:55 UTC -- verify_deck.py full run at the landed tree: GATE PASS
`python3 scripts/verify_deck.py "decks/Keep Mana/Keep Mana.cod"` at ca1f9299e (landed; cores 0-5): rc 0, **"GATE PASS:
every blocking check is green or signed off."** Oracle-text lines are advisories only (snapshot similarity, mostly
other decks' cards). The claude_sweep record is from 12a344795; play_invariants + smoke digests track play since.
This closes Stage 6 item 6's "verify_deck.py full run: owed". Output `logs/keepmana/verify_deck_ca1f9299e.txt`.
**Generation readiness:** shared branch has everything; suite gate ok; profile present, no sidecar. Remaining
before `mullgen.sh run`: the 4x tie-break re-run above (USER option 3) and its USER-ruled outcome.

## 2026-12-08 -- 5c2 tie-break 4x re-run: KEEP ON; generation started, then stopped for the Forest/Boseiju merge
`leaf_tiebreak_check.py "decks/Keep Mana/Keep Mana.cod" --blocks 36 --seed-base 3000000 --tag keepmana_x4` on a fresh
worktree of origin (d5a81370d, src 6a2cebe0b, PGO, 32 threads, alone on the box), 04:16-08:28 UTC:

| split | games | net turns | worse | better |
|---|---|---|---|---|
| half A | 18000 | -4 | 67 | 69 |
| half B | 18000 | -25 | 60 | 85 |
| ALL (new) | 36000 | **-29** | 127 | 154 |
| pooled with the first run (+5, 58/53) | 48000 | **-24** | 185 | 207 |

281 changed games of 36,000 (0.781%); of the 127 worse, 122 by one turn, 4 by two, 1 by three. Both readings net <= 0,
so by the USER ruling of 2026-12-07 the tie-break stays ON (no opt-out, no question) and the generation goes ahead.
**Gate 2** (each new worse game re-run tie-break ON at `--depth 5 --budget-ms 0`, seed = block seed + gi, game_index =
gi; `build/scratch/kmgate2x4/`, km-tb PGO binary, 2-slot lane): **125/127 recover at d5 b0; the other two recover at
d8 b0, so 127/127 pass the repo's slower-game bar.** s3900000 gi688 (OFF T7, ON b20 T8): d5 b0 T8, d8 b0 T7 (81 ms).
s5700000 gi139 (OFF T6, ON b20 T7): d5 b0 T7, d8 b0 T6 (60 s, 4.26M units). Both are the gi48 pattern (d5 grades the
beyond-horizon no-win leaves differently; one more ply of horizon resolves it).

**Generation:** genchain2 started `mullgen.sh run` at 08:46 UTC (7362092f7, src 50f82c769); the settings screen kept d1
b1 and discovered K = 18 -- every distinct card its own bucket, nothing merged. **USER 2026-12-08: merge Forest and
Boseiju** ("I think we should merge them"; see `Keep Mana.buckets.json`): discovery separated them only because its
probes leave the candidate's own copy in the library (a second, legend-ruled Boseiju; USER: "There should be no games
where you draw a second copy. If one is in our hand there must be none in the deck."), fix on `wip/equiv-legal-probes`.
The generation was stopped at ~10:03 UTC during its R=1 scout (nothing beyond the scout lost; journal, gencache and
profile copied to `logs/keepmana-journal-aside-*`), and the box handed to the USER's next deck. **To resume:** land the
buckets.json (and the discovery fix if ready), then `mullgen.sh run` from a fresh worktree of origin (the settings
screen re-records K, expected 17).

**Discovery fix result** (`src/analyzer/EquivProbe.h`, `kDiscoveryVersion` 6; probes are now legal deals: the
candidate's deepest library copy swaps with the slot card, an impossible candidate is N/A). Keep Mana rediscovered at
the same settings: still 18 classes on its own. Forest / Boseiju distance 0.075 -> **0.031** (9 of 355 common probes
differ, Boseiju faster in 6 of 9; the old one-sided Boseiju penalty is gone), above the 0.01 merge threshold. The
residual is legal-deal noise (the moved card's library position, and Boseiju not being Forest-typed for Nature's Lore /
Misty Rainforest). The USER's merge ruling in `Keep Mana.buckets.json` stands, so K = 17. Maze's End rediscovered: 20
buckets, the same groups as its committed keep table.
