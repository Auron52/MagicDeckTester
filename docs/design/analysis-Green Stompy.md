# Green Stompy — analysis ledger

Worktree `.claude/worktrees/greenstompy`, branch `wip/greenstompy-analysis` (from
`origin/phase-1-2-deck-analyzer` d0b20905a). Decklist `decks/Green Stompy/Green Stompy.cod`
(user-added 2026-12-20; the original stays untracked in the primary checkout).

**Box constraint (USER 2026-12-20):** "we can't use the CPU or memory until other tasks are
done" — inference-only work (coverage scan, Scryfall research, drafting cards.json/C++) until
the Shades `_prgw` agent and the Shades landing finish. No builds, no engine runs before then.

## Decklist (60)

4 Arbor Elf, 1 Forgotten Ancient, 4 Gigantosaurus, 2 Indrik Stomphowler, 2 Kalonian Tusker,
4 Kitchen Finks, 2 Leatherback Baloth, 4 Primalcrux, 2 Primordial Hydra, 1 Silvos, Rogue
Elemental, 2 Thrun, the Last Troll, 1 Garruk, Caller of Beasts, 2 Rancor, 1 Exploration,
1 Overwhelming Stampede, 2 Lightning Greaves, 2 Utopia Sprawl, 3 Wild Growth, 19 Forest,
1 Mosswort Bridge. No sideboard.

## Stage 1 — coverage (2026-12-20)

`analyze_deck.py --coverage-only`: 9 full (Arbor Elf, Kitchen Finks, Primordial Hydra, Rancor,
Exploration, Lightning Greaves, Utopia Sprawl, Wild Growth, Forest), **11 missing**:
Forgotten Ancient, Gigantosaurus, Indrik Stomphowler, Kalonian Tusker, Leatherback Baloth,
Primalcrux, Silvos Rogue Elemental, Thrun the Last Troll, Garruk Caller of Beasts,
Overwhelming Stampede, Mosswort Bridge. `fetch_hold_review.required = false`; no sideboard.

Existing bracket notes re-read for this deck:
- Kitchen Finks: the +1/+1 vs -1/-1 annihilation SBA is not modelled. Forgotten Ancient CAN put
  +1/+1 counters on Finks here, but persist only returns Finks if it dies, and the passive
  opponent never kills it, so no -1/-1 counter ever appears. Still inert; re-check in Stage 5.
- Primordial Hydra: trample at 10+ counters inert (no blocks). Forgotten Ancient can move
  counters onto Hydra before its upkeep doubling — upkeep trigger ORDER becomes a real choice.

## Stage 2 — per-card research fan-out (in progress)

Research agents (no builds), drafts in `logs/greenstompy/drafts/`:
1. vanillas — Gigantosaurus, Kalonian Tusker, Leatherback Baloth
2. regenerators — Silvos, Thrun
3. Forgotten Ancient
4. Indrik Stomphowler
5. Primalcrux
6. Garruk, Caller of Beasts
7. Overwhelming Stampede
8. Mosswort Bridge

Integration (serial) follows; the build waits for the box.

### Research results (2026-12-20, drafts in `logs/greenstompy/drafts/*.md`, gitignored)

| card(s) | tier | shape |
|---|---|---|
| Gigantosaurus, Kalonian Tusker, Leatherback Baloth | 1 | `vanilla_creature` |
| Silvos, Thrun | 1 | `vanilla_creature`; Thrun `cant_be_countered`; hexproof is opponent-only in every reader |
| Primalcrux | 2 | `pt_equals_devotion_color: "G"` in DynamicBasePower/Toughness (chroma == devotion here); EvalCard; same-plan attack projection term |
| Overwhelming Stampede | 2 | `resolve_team_pump_greatest_power` (+ trample tag); X once at resolution; projection + EvalCard branches |
| Indrik Stomphowler | 2 | `etb_destroy_artifact_enchantment`: searched `DA<n>` target variants (incl. a same-plan cast artifact/enchantment), shared DestroyRemove/FireTogether path; second main ON for it |
| Rancor (existing) | 2 | NEW `to_graveyard_from_battlefield_return_to_hand` — never modelled before; may move Auras / Modern Auras GT (a play change) |
| Forgotten Ancient | 3 | any-spell cast trigger (+1 counter, always taken: sound); searched upkeep move with sound folds (all-to-one or keep; non-Hydra recipients only when Stampede can resolve this turn; exact Hydra counts while Bridge holds a card; move before Hydra doubling) |
| Garruk, Caller of Beasts | 3 | +1 / −3 (green creature name per variant) / −7 emblem (Karametra-style pin); post-put continuation key so Stampede can follow a −3 |
| Mosswort Bridge | 3 | hideaway 4 (searched exile pick, Scepter linked-card field), activation offered only when playable; free Aura host variants; re-solve after activation |

Cross-card items the integrator must handle:
- `DuplicateCastHasUpside` must see Forgotten Ancient and the Garruk emblem (a 2nd Thrun cast).
- Mosswort Bridge's free play and Garruk's emblem must call `FireOnCastTriggers` where the
  play is a cast; Stampede reads X after cast triggers (Forgotten Ancient's counter counts).
- Greaves host score ranks by printed power: a fresh Primalcrux is never offered Greaves
  (DEFECT; the fix also moves Adeline, Dungrove, Treefolk — play change).
- Garruk −3 putting Indrik needs the same `DA` target variants.
- Pay with a doomed land-aura host first (mana solver, not a search branch).
- Upkeep trigger order comment in the Hydra doubling helper becomes false.

Pre-existing defects found (not Green Stompy's): Acidic Slime / Shriekmaw choose an own-side
target without searching it (`ResolveEtbDestroyMandatory`, a no-greedy violation); Slime's
resolver skips the leave hook. `--claude-play --validate-line` reports an Aura with NO legal enchant target as
`legal_not_enumerated` (it checks payability in cast order only): seed 779010 T7, `cast=Rancor` with the only creature
wearing Lightning Greaves (shroud) -- the engine's menu is right to omit it (sweep targeted game, 2026-12-21).

### PROVISIONAL deferrals (USER sign-off pending)
1. Silvos {G} / Thrun {1}{G} regenerate not modelled (no destruction event exists; Krosan
   Warchief precedent 2026-11-22).
2. Trample inert: Silvos, Primalcrux, Overwhelming Stampede (no blocks).
3. Rancor's return not hooked for sacrifice / library / stack routes (unreachable today).
4. Garruk +1 bottom order not searched (unreachable within 8 turns; Dig Through Time precedent).
5. Garruk emblem fail-to-find offered to the human only (Chord of Calling precedent).
6. Mosswort Bridge activation offered in our main phase only; face-down visibility unmodelled.

### USER rulings (2026-12-20)
- Primalcrux in value-leaf / keep-model features, verbatim: "Yes, Primalcrux should not be read
  as 0 power. It should always be at least a 6/6 and typically bigger because we have other
  permanents out." -> features must read the live (chroma) P/T. TODO after Mosswort integration.
- Indrik target ORDER, verbatim: "For indrik your idea seems reasonable exvept that I would always
  drop Exploration first since we already have 5 mana and the curve tops out at 6 and ideally we
  would also calculate the cost of hitting the greaves. It is quite likely that the land aura
  should go first if we are near winning or have significant excess mana."
  -> order: Exploration always first; a land aura next when near winning or with significant
  excess mana; otherwise Rancor; Greaves ranked by a computed cost (lost haste), not a fixed slot.
  Ordering only -- every target stays searched. TODO after Mosswort integration.

#### Rulings implemented (2026-12-20, NOT BUILT -- the box was busy; grep + re-read only)
- **Primalcrux live P/T in the learned features: 5510bebdc.** New featurizer version
  `kFeaturizerLivePT = 3` (now `kFeaturizerCurrent`, `src/ai/KeepModel.h`). Under 3,
  `ExtractMidGameFeatures` sums `max(0, CombatPowerOf)` for `our_total_power` / `opp_total_power`
  (CDA, lords, Auras, Equipment, animation), and `plan_power_added` / `plan_toughness_added` add each cast
  creature's entry CDA off the pre-plan board (`SummarizePlanByNames(..., &state)` fills
  `MidGamePlanSummary::cda_*` via `ProjectedEntryCdaPower` and the new `ProjectedEntryCdaToughness`), so a
  Primalcrux cast off an empty board reads 6/6. The keep model and the exhaustive keep tables read no P/T at
  all (nothing to change there). Featurizer 1 / 2 models -- every shipped sidecar -- read exactly as before, so
  NO deck's play moves now; Green Stompy's first value leaf (and any regenerated one) is fitted on 3.
  Generation gate: label dumps now write `# label:featurizer=3`, so `valueleaf.sh check_featurizer` refuses to
  resume any value-leaf queue whose banked rows say 2 (archive it, as for the 1 -> 2 change). No mulligan / keep
  journal fingerprint involves these features.
  Decks that ship a value sidecar or keep table AND hold a dynamic-P/T creature (they move only when their leaf
  is regenerated onto featurizer 3; all their leaves are featurizer 1 today): **Knights** and **White Knights**
  (Adeline), **Critter Lifegain** (Daxos, toughness only), **Melira Pod** (Voice of Resurgence's Elemental
  token). **Snow** (Abominable Treefolk, Rimefeather Owl) and **Treefolk** (Dungrove Elder, Dauntless Dourbark)
  ship a no-model value sidecar (`value_play` only), so no feature is read. Their keep tables read no P/T.
- **Indrik target order: 0efdae554** (`GreenStompyProvider::CastTriggerTargetOrder`; order only, every class
  still a searched DA<n> variant). After the base rule (the opponent's permanents, an indestructible one of ours):
  1. Exploration, always. 2. A land Aura (tapped host first) when NEAR WINNING (next attack = sum of
  `CombatPowerOf` over our non-Defender creatures plus the entering Indrik, less the Aura's pips on our chroma
  bodies, >= the opponent's life) or with SIGNIFICANT EXCESS MANA (next turn's mana -- every source's
  `PermanentManaYield` plus land drops from hand -- less the Aura's yield still casts the highest-MV castable hand
  card; 0 if none). 3. Rancor. 4. Lightning Greaves and the remaining land Auras by computed cost, the cheaper
  first: Greaves = the haste damage lost (a mana-capped 0/1 knapsack of hand creatures' live power castable next
  turn; an X body takes the leftover; 0 when a second haste Equipment is out); land Aura = (top castable MV at
  next turn's mana - at that mana less the yield) x that card's impact (live power, or 3 for a non-creature).
  Ties: Aura on a tapped host, then the Equipment, then an Aura on an untapped host. 5. The rest.
  Moves Green Stompy play only (its own provider).

### Stage 2 integration (2026-12-20, NOT BUILT -- the box was busy; grep + re-read only)

Commits since e504646c4 (all local on `wip/greenstompy-analysis`, unpushed):
- f9b806a71 ledger: Stage 2 research results, deferrals, questions
- ee0ade84a Gigantosaurus, Kalonian Tusker, Leatherback Baloth, Silvos, Thrun (tier 1)
- 86ecb190a Primalcrux (chroma = devotion to green) + CDA-aware Greaves host score (tier 2)
- 03ca4f377 Overwhelming Stampede + GreenStompyProvider (tier 2)
- bb96ac0ff Indrik Stomphowler (searched DA<n> ETB destroy) + Rancor graveyard return (tier 2)
- 6d84843c2 ledger: integrator A checkpoint
- 080e6aeed scryfall_reference snapshot for the integrated cards
- 5ecd33630 Forgotten Ancient (any-spell cast counter + searched upkeep move) (tier 3)
- 3c99094be Garruk, Caller of Beasts (+1 reveal, searched -3 put, -7 creature-cast emblem) (tier 3)
- 6e9e37532 ledger: USER rulings on Primalcrux leaf power and Indrik target order
- db57990e4 Mosswort Bridge (hideaway 4 + searched free play), FA threshold unfold, emblem sizing (tier 3)
- 7e5ee8d94 scryfall_reference snapshot adds Mosswort Bridge
- (this commit) viewer INERT classification of hideaway_play_min_total_power + ledger

Audits (2026-12-20, logs in `logs/greenstompy/integ/`): audit_card_costs rc 0 (856/856 match);
audit_card_fields --update rc 1 (272 HTTP 429 on unrelated cards; Mosswort Bridge fetched), offline diff rc 0
(every hard field matches; oracle_text diverges only by bracket notes); audit_viewer_decisions --no-sweep rc 0
after classifying `hideaway_play_min_total_power` as INERT (a condition, no choice -- USER OK owed);
analyze_deck --coverage-only rc 0, 0 missing.

Per-card tier: as the research table above (Bridge tier 3: PermAbilityMode::HideawayPlay; hideaway pick on
the land-entry pin, HideawayRanking ORDER only; free Aura host / ETB choice / Indrik DA pins searched on the
Action; a hidden spell is a real cast through FireOnCastTriggers; a hidden land uses the land play; site-9
re-solve via kActHideawayPlayed).

Cross-card items closed in db57990e4: Forgotten Ancient's move menu is the FULL composition (exact identity
fold only) while a Bridge of ours holds a hidden card; FA's reader reach counts a hideaway land in hand / drawn
(+4, the whole library when a walker or the emblem could move the top first); the Bridge's keys are
reach-audited; a hidden creature's free cast under Garruk's emblem is sized on the emblem pin axis (searched);
GreenStompyProvider routes on the FA / Garruk / Bridge params.

Decks expected to move (play change, GT to accept through the normal flow): **Auras** and **Modern Auras**
(Rancor's new return to hand, bb96ac0ff), and every deck whose Greaves host ranking sees a CDA creature
(86ecb190a: Adeline, Dungrove, Treefolk decks). No other deck carries a Green Stompy-only param.

Still open (engineering, not USER questions):
- Unit targets unbuilt: test_greenstompy_{vanillas..mosswort}.cpp need the first `mtg-test` build.
- Primalcrux's attack projection does not credit a Garruk -3 put (integrator B's TODO 5 remainder, optional).
- Residuals (disclosed in code): a Bridge in hand / library (a FUTURE threshold) does not unfold FA's menu;
  site 9 fires once per apply, so "power rises mid-plan -> activate -> follow up" needs the next root; the hand
  cast's Greaves-shrouded host injection is not mirrored for a free Rancor; the emblem's DA-coded values
  union with a land search in a deck holding both (inert here).
- The two USER rulings above are implemented (5510bebdc, 0efdae554; see "Rulings implemented"), unbuilt.

PROVISIONAL deferrals 1-6 above stand (bracket notes in cards.json), plus two PROVISIONAL provider ORDERS
(USER-owned, order only, every option still searched): the Bridge activation trails the other activations
(ActivationOrderRankForAction 1), and Garruk's emblem candidates are ordered by projected power (printed +
CDA, so Gigantosaurus, then Primalcrux at its own six pips, then the rest).

### Open USER questions
- Cast order: Overwhelming Stampede after creatures and Rancor (default: yes, rank 24).
- Sign-off on PROVISIONAL deferrals 1-6, and on the two provider orders (Bridge activation last; emblem
  candidates by projected power).
- Garruk's emblem is a bool (a second emblem is unreachable within max_turns 8) -- OK?
- Viewer INERT classification of `hideaway_play_min_total_power` (activation threshold, no choice) -- OK?

## Checkpoint

- 2026-12-20 ~06:00 UTC: Stage 1 done; Stage 2 research fan-out launched.
- 2026-12-20 ~07:00 UTC: all 8 research drafts in; serial integration starting (edits only, no build).
- 2026-12-20 ~07:05 UTC: integrator A done (edits + unit tests, NOT BUILT -- the box was busy):
  ee0ade84a vanillas/regenerators, 86ecb190a Primalcrux (+ CDA-aware Greaves host score),
  03ca4f377 Overwhelming Stampede + GreenStompyProvider, bb96ac0ff Indrik + Rancor return.
  The deck routes to GreenStompyProvider (it would otherwise have routed to HydrasProvider via
  Primordial Hydra, not StompyProvider as the drafts assumed). Next: integrator B (Forgotten
  Ancient, Garruk, Mosswort Bridge), then the first build + mtg-test.
- 2026-12-20 ~10:30 UTC: integrator B done (FA 5ecd33630, Garruk 3c99094be, Mosswort Bridge db57990e4, snapshot
  7e5ee8d94, audits clean). NOTHING BUILT yet. Next: first `./build.sh` + `--target mtg-test` (all Green Stompy unit
  files), then the two queued USER rulings (Primalcrux leaf features, Indrik order), then smoke/regression.
- 2026-12-20 ~22:00 UTC: FIRST BUILD clean (Release 0 errors). mtg-test: 4 test-only compile/logic fixes (ManaPayment
  include, bit-field CHECK, three idle-pass tests read EnumerateMainPlans -- the hosts append the pass, so they now use
  IdlePassWithAxes; the Indrik Greaves-then-Indrik board had 6 lands for a 7-mana line) -> 88/88 Green Stompy,
  5368/5372 full suite before the fix (the 4 were these). REBASED onto origin b4e368a4e (one TurnSolver conflict:
  upstream's `spare_mana()` lambda + our ProjectedEntryCdaPower line, both kept); pushed wip/greenstompy-analysis;
  backup/greenstompy-prerebase-1 local. Post-rebase Release rebuilt rc 0; mtg-test rebuilding in the lane.
  Sanity (24 games d5 b20, seed 500000): 24/24 won, avg 5.29, ~8.9 core-s/game; SLOW gi1 51.8 s (231k units, T5),
  gi4 34.0 s (T7) -- to investigate at 5f. STAGE 4: profile written (analyze_deck rc 0; cost diag NO_COST_INTERACTIONS;
  discard STATUS_QUO_OK); provider_audit: Green Stompy -> GreenStompy, cert NotAssessed, provider_policy PASS (the
  audit's FAIL is pre-existing: Landfall / Selesnya_Lifegain Genesis Wave, Nykthos Paragon). 4-bis: screening the
  budget-0 backstop blocks (d3/d5 x 30001/30101, 20 games, build/scratch/greenstompy/backstop/), then rows in all three
  tiers + `suite_gate.py --cost` (sanity cost ~1.8x Hinata, under the 3x line).

## Claude-play sweep
- commit: `b6393d51d`
- seeds: 777000 games: 16
- flags: 0 unresolved
- Driver: Claude (Sonnet players, one per game, seed 777000+gi / game index gi, gi 0-15; brief
  logs/greenstompy/sweep/BRIEF.md; per-game records logs/greenstompy/sweep/results.jsonl). Every engine call went
  through scripts/box_lane.sh.
- Win turns: Claude = search on 13 games, Claude 1 earlier (gi2: kept a 1-land, 2 Elf, 2 Sprawl hand the static keep
  mulliganed -- the keep table's question), 2 later (gi7, gi10: a kept/land-light hand). Sum 89 vs search 88.
- 3 flags raised, all DISMISSED: Mosswort Bridge's free-play activation listed at power 0 / 4 and after its hidden
  card was gone (gi7, gi8 x2). Each is a LEGAL blank activation (`{G},{T}` has no activation restriction; the power
  test and the hidden card matter only at resolution). Human play offers legal blank activations by design (the
  Scepter precedent; the card's bracket note says so); the search gates on HideawayPlayLive (hidden card present AND
  total power >= 10 now), so it never branches on them.
- Oddities checked and dismissed: Arbor Elf's literal untap targets (opponent Forest-typed lands, duplicate Elf plans,
  a 571-plan menu) are HUMAN-ONLY (CollectActions `HumanPlayActive() && untap_target_land`), the search uses the mana
  abstraction; gi10's Greaves move was the player's own post-main plan 0 (replayed); gi4's `attached_to` is a card
  number, not an index.
- Verified by the players against cards.json: Primalcrux = green devotion (several boards), Forgotten Ancient cast
  counters and the upkeep divide frame, Mosswort Bridge hideaway + the free play at power 10, Indrik's mandatory ETB
  (took our own Exploration), Rancor +2, Greaves equip/haste, Hydra doubling, Exploration's extra drop, Utopia
  Sprawl's colour choice, Wild Growth, Kitchen Finks. NOT reached in the 16: Garruk (any ability), Overwhelming
  Stampede, Rancor's return -- targeted games follow.
- TARGETED games (same brief, the player picked the first seed whose opening 7 held the card):
  * Garruk, seed 778009 gi 9 (search T5; the player held creatures to reach the emblem, won T12): cast at loyalty 4,
    one ability a turn, +1 x3 (creatures to hand, rest to the bottom; bottom_order asked only with >= 2 non-creatures),
    -3 in a branch (Gigantosaurus put, sick; menu = green creatures + put nothing), -7 (Garruk binned; the emblem's
    tutor_etb at each creature cast over every library creature + fail-to-find, resolving before the spell, then a
    shuffle; an emblem-put Indrik ran its mandatory destroy; a duplicate Thrun met the legend rule). 0 flags.
    Cosmetic (human-only): bottom_order lists identical Forests separately.
  * Overwhelming Stampede, seed 779010 gi 10 (T7 = search): X = 10 read off Gigantosaurus, +10/+10 and trample,
    20 damage. 0 flags. Rancor's return was not reached (its unit tests cover it); Rancor was correctly absent from the
    T7 menu (only creature under Greaves' shroud).

## Stage 5f — slow games and the Utopia Sprawl colour fold (2026-12-21)

Diagnosis (agent; full text `logs/greenstompy/stage5/slow-diagnosis.md`, not committed):
- **The tail is the mulligan bottoming search** (no keep table yet: each mulligan plays every bottom candidate as a
  full d5 b20 trial game, 7 / 21 / 35 trials for 1 / 2 / 3 mulligans). 14 of 16 regression slow games mulliganed;
  trials are 98.9-99.9% of units in the worst games. **Cure: the mulligan profile (keep table), the next pipeline
  stage.** No engine lever proposed; the lossy `bottom_eval_*` setting is listed, not recommended.
- **The one big no-mulligan game (5063/58) was Utopia Sprawl's five-colour ETB fan** -- GreenStompyProvider had no
  EtbChoiceCandidates. T2 menu 431 plans over 52 distinct action lists; the pass hit the 25x ceiling and aborted (91%
  of the game's units wasted).
- Budget and meter: no defect (units over budget within the designed ceilings; 215-320 us/unit, in line with
  Creatureless Burn on this box).

**Fold (e970e8234, SOUND, default ON, no flag):** `GreenStompyProvider::EtbChoiceCandidates` returns green only.
Proof: every coloured pip the list pays is {G} or a green hybrid (Kitchen Finks {G/W}); Mosswort Bridge's play cost is
{G}. Re-checked at runtime over every zone of the controller's cards (`GreenStompyListSpendsNonGreen`: flat pips net of
green hybrids, phyrexian and twobrid colours, the hideaway play cost); broken proof -> full fan;
`MTG_UNPRUNE=etbcolor` opens it. Unit test in `test_greenstompy_indrik.cpp`. Full mtg-test 5388/5388.

| measure | before | after |
|---|---|---|
| 5063/58 game units | 494,859 | 153,522 (T2 142,860, no aborted pass; win T5 unchanged) |
| smoke searched (d3/d5) | | 0 slower / 0 faster, 14 same-turn line changes |
| regression searched | | 0 slower / 0 faster, 24 same-turn line changes |
| smoke d0 | 5.4500 | 5.3570 (78 faster, 3 slower) |
| regression d0 | 5.4370 | 5.3600 (66 faster, 2 slower) |
| backstop b0 rows | d3 6352 ms, d5 5969 ms | d3 1983 ms, d5 1614 ms |

The same-turn line changes are the fold working (gi3 / gi5: the T1 Sprawl is green, so T2 casts Rancor beside Kalonian
Tusker). No searched game slower, so no d8 b0 recovery is owed. GT accepted smoke + regression (fa5bbc2cc); the
overnight keys move at the next periodic overnight.

Same landing batch: the full pre-lease smoke on the rebased branch (312/314; the 2 were Modern Auras, moved by
Rancor's return -- d0 41 faster / 0 slower; 2HG d5 gi3 a same-turn line where Path to Exile on its own Rancor-enchanted
Scout returns Rancor, recast T6) accepted 4d5b0e040. Modern Auras' regression and overnight keys move on their next run.

## Checkpoint 2026-12-21 ~09:00 UTC

- LANDED 5dcc5d690 on phase-1-2-deck-analyzer 07:45 UTC (onboarding + Sprawl fold + GT + Shades ladder ledger). Lease
  smoke 314/314 byte-identical after the rebase onto upstream batch 5. Windows CI run 50753954345 GREEN
  (logs/greenstompy/ci-50753954345.log).
- verify_deck (no-network) on the landed tree: GATE PASS (logs/greenstompy/stage5/verify2.log).
- 5b: from accepted GT, s2002 d0 5.360 / d3 5.080 / d5 5.060 -- monotone, T5 clock plausible.
- 5e: MTG_SEARCH_ORDER oracle vs plain, 300 games d5 b20 seed 610000 (lane, 2 threads each): plain 5.2100, oracle
  5.2133; 1 game differs (gi268 plain T4, oracle T5) -- oracle never faster; cast order loses nothing. MTG_UNPRUNED=1 arm
  (same seeds/settings): 5.2200; 3 games differ (gi106, gi113, gi268: plain T4, unpruned T5) -- never faster, the
  slower ones are the wider fan diluting the same budget. The provider's prunes lose nothing at the shipped setting.
- 5c2: leaf_tiebreak_check, 12 blocks x 1000 at play settings (24,000 games, 8 threads, 07:46-13:05 UTC):
  NO SIGN AT THIS SAMPLE -- 2 of 12,000 paired games changed (0.017%), both BETTER by 1 turn (one per half,
  net -2). Not a pass per the skill; EXTENSION RUNNING: --seed-base 2200000 --blocks 109 (fresh seeds, so
  12 + 109 = the suggested 121), tag greenstompy-ext -> logs/greenstompy/stage5/tiebreak-ext.log,
  logs/leaf_tiebreak/greenstompy-ext.out. Combine both .out files for the final verdict.
- (superseded by the 2026-12-22 status below) NEXT: combined 5c2 verdict over 121 blocks; Stage 6 report with the 6a disclosure. The mulligan profile
  (keep table) is the next pipeline stage and the cure for the slow tail (bottoming trials).

## Status 2026-12-22 -- analysis PAUSED; everything landed

- **5c2 extension STOPPED by the USER**, verbatim: "Yes, this tie-break change sounds like a waste of time to me."
  The 109-block extension ran 15:55 -> ~23:50 UTC 12-21 and finished ~53K games, all of them base-arm (the
  manifest runs every base job before any leaf job), so it paired NOTHING. The 5c2 data is therefore the first
  12 blocks only: 2 of 12,000 paired games changed, both BETTER (s1400000 gi2 and s1800000 gi800: base unwon ->
  tie-break T8 win), net -2 turns, 0 worse. `GradesNoWinLeaf` stays at its default ON; no provider override.
  Not re-queued: the USER called the extension a waste of time. If it is ever wanted, it is far cheaper after the
  keep table exists (the bottoming trials dominate per-game cost today).
- **Mulligan profile NOT started**, USER verbatim: "The mulligan profile will need to wait for references and
  such." The keep table is the next pipeline stage and the cure for the slow tail (bottoming trials, Stage 5f).
- Stage 5 summary: 5a/5d (claude-play sweep) and verify_deck GATE PASS; 5b monotone (s2002 d0 5.360 / d3 5.080 /
  d5 5.060); 5c2 above; 5e oracles never faster (SEARCH_ORDER 5.2133, UNPRUNED 5.2200 vs plain 5.2100, 300 games);
  5f the Sprawl colour fold (sound, ON). Windows CI green on the landing.
- 6a disclosure (encoded heuristics and assumptions; every item orders or prunes only, the search still branches):
  the Utopia Sprawl green-only colour fold (sound, `MTG_UNPRUNE=etbcolor` opens it); Indrik's target order
  (USER ruling, implemented 0efdae554); Overwhelming Stampede ranked after creatures and Rancor; the Bridge
  activation last among activations; Garruk emblem candidates by projected power; Greaves' Indrik-target cost
  (next turn's hand haste only; Indrik's OWN lost attack is NOT counted -- open question 8); the Indrik non-creature impact constant 3; the emblem stored as a bool; and the six
  PROVISIONAL deferrals above. The open USER questions above are unchanged.
- Nothing running; no timers. Worktree `.claude/worktrees/greenstompy` (branch wip/greenstompy-analysis) is
  kept; its logs (`logs/greenstompy/`) and scratch (`build/scratch/greenstompy/`) are gitignored.

**Open USER questions are parked in `docs/design/open-questions-shades-greenstompy.md`** (USER 2026-12-22: answer
later, do not hold up new work); each runs on its stated default until answered.
