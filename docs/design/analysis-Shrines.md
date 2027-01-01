# Shrines: deck analysis ledger

## Cast and activation order accepted (USER, 2026-12-29)

The user accepted the fifteen-card cast order with **Wild Growth before Utopia Sprawl**. Wild Growth can supply the green mana for Sprawl; the nearest payable-order fallback may put Sprawl first when its chosen colour is needed and its host would be tapped before that mana could be used. The other ranks remain as listed in the handoff. `ShrinesProvider::CastOrderRank` records this preference. A narrow Shrines pair domain in `LandAuraOrderDomain` admits the payable-order rescue; its order test covers a Forest/Forest/Plains line in which Sprawl must provide black for Stone Fangs. The post-order Release build passed, and the two new order tests passed 2/2 cases and 68/68 assertions (`logs/shrines/order18-test.log`).

Main-phase activations follow the casts. Shattered Heights' searched discard, when useful to put a Shrine in the graveyard for Sanctum of All, runs before Sterling Grove's tutor; Grove is the last main-phase activation and also retains its separate upkeep option. Sanctum of Tranquil Light's tap ability is inert against the goldfish opponent and remains unmodelled with the user's approval. Shattered Heights' ordinary damage activation is pruned in the goldfish, while its graveyard setup line remains available. No change to the Sphere of Safety deferral was requested.

## Payment-bound regression triage (2026-12-28, Codex)

The `bff5a3ec4` payment cuts expanded `MTG_AURA_LINE_BOUND` to the filter and executor payers. In the 12 `shr_base_d5_s101..112` verification games, the expanded sites falsely refused payable lines on a turn-6 board with two floating mana and an Aura target already tapped. Turning `MTG_AURA_BOUND_ORDER` off still reproduced the mismatch. Turning `MTG_AURA_BOUND_PAYERS` off completed all 12 games with **0 mismatches / 126,759 refusals**. The landing branch now defaults the expanded payer sites off, preserving the earlier bound sites and the executor memo. The dedicated mana agent can use `logs/shrines/ver15.err` and `logs/shrines/ver15_order0.err` for the false-refusal board; this deck batch does not attempt a new proof.

The rebuilt default (`mtg.16`) passed all 120 verification jobs: Aura bound **0 / 495,891** false refusals; cross-enumeration memo **0** mismatches on 201,482 hits; cast dominance **0** answer mismatches on 189,861 answers and **0** fold mismatches on 13,371 folds (`logs/shrines/ver16.{out,err}`). The static deck gate passes coverage (33/33 full), card fields (after adding Paradox Haze's `Enchant` keyword), viewer wiring and provider policy. The remaining gate items are the recorded three sweep flags and ground truth for the three suite tiers.

The rebuilt Shrines-related unit subset passed **254/254 cases and 45,038/45,038 assertions** (`logs/shrines/unit16.out`). Scenarios passed **877/877** (`logs/shrines/scenarios16.log`). The baseline analyzer completed all 1,000 card-score games on seed 20261228 in about 6 h 20 min and wrote `decks/Shrines/Shrines.profile.json` with 33 card scores, a disabled hand-score gate (`-1e18`), and the existing land window 1..5. Its cost diagnostic returned `NO_COST_INTERACTIONS`. The wrapper then started an additional 400-game discard study, which was stopped after the baseline profile had been saved so the queued build and deck validation could proceed. This is the baseline card-score profile, not an exhaustive mulligan keep/bottom table or value leaf.

The card scores can inform bottoming, but the disabled hand-score gate leaves the two example keep decisions from the handoff unchanged: the seven-card Forest/Catacombs/Harvest/Stomping Ground/Haze/Sphere/Haze hand fails the `two_drop` curve check, and a five-card hand with only Serra's Sanctum can pass after two mulligans because that curve check is skipped. Review candidate static keep rules with paired outcomes before changing the shipped profile.

A fresh 40-seed paired keep-rule pilot at shipped depth 5 / budget 20 compared the baseline (`two_drop`, `min_lands=1`) with `curve_check=none`, `min_lands=2`, and both (`logs/shrines/keep_ab/ab40.out`). The baseline and combined arms completed all 40 pairs: combined was faster on three seeds (9 T7→T6, 26 T8→T6, 35 T7→T6), slower on none, for four turns saved; its billed work rose 8.4% over the baseline. The other two arms each completed 38 pairs before four extreme outlier jobs were interrupted: curve-only gained on six seeds but lost on 10 T5→T8, 29 T8→T9, and 38 T6→T7 (net two turns saved); `min_lands=2` alone changed no win turn. A 12-game depth-1 trace batch (`keep_ab/trace_changed/`) showed all three curve-only slow seeds kept a one-land seven-card hand, while baseline, `min_lands=2`, and combined mulliganed to the same two-land hand. **No keep-rule change is shipped from this small sample.** The combined candidate needs fresh validation and the pooled real-ms cost gate before adoption.

Seed 9111's saved turn-6 viewer replay on `mtg.16` reached `main_phase` with 2,460 plans in **27.73 CPU s / 36.95 wall s** (`logs/shrines/menu9111_16.{out,err}`). This is below the viewer's 120 s timeout, but above the handoff's 20 s target, so the performance flag remains open. The user asked that payment work go to the dedicated mana agent unless a regression; this batch records the measurement and continues deck validation.

List: `decks/Shrines/Shrines.cod` (60 cards, USER's list of 2026-12). Branch `shrines-analysis`, worktree `.claude/worktrees/shrines`,
cut from origin bbe256c68. USER 2026-12-27: "Yes, we should be analyzing Shrines on the side." Artifact generation (mulligan profile,
value leaf) is not part of this work until the USER says so.

## Coverage (2026-12-27)
14 cards missing: Honden of Infinite Rage, Honden of Night's Reach, Honden of Life's Web, Honden of Cleansing Fire, Paradox Haze,
Serra's Sanctum, Sphere of Safety, Vivid Meadow, Sanctum of Fruitful Harvest, Sanctum of Calm Waters, Sanctum of All,
Sanctum of Stone Fangs, Sanctum of Tranquil Light, Sanctum of Shattered Heights. Everything else is full.
Oracle data as fetched from Scryfall: `logs/shrines/research/scryfall.json`.

## Design areas (one research file each under `logs/shrines/research/`, then ONE integrator)
- A `upkeep.md`: the four Hondens, Paradox Haze (extra upkeep), Sanctum of All (search/graveyard put, trigger doubling at six Shrines).
- B `firstmain.md`: Sanctum of Fruitful Harvest (mana), Calm Waters (draw X, discard), Stone Fangs (drain).
- C `rest.md`: Serra's Sanctum, Sphere of Safety, Tranquil Light, Shattered Heights, Vivid Meadow, legend rule, the two-Aura lands,
  provider sketch and viewer decisions.

## Checkpoint 2026-12-27 04:45 UTC
- Research agents A, B, C launched. No code written yet.

## Design decisions (parent, 2026-12-27)
- Research copied to `docs/design/shrines/{upkeep,firstmain,rest}.md`. Where `upkeep.md` and `firstmain.md` differ on the search pin, use
  firstmain.md's ONE shared Shrine digit (`scripted_shrine_crossing`) for Infinite Rage targets, Sanctum of All's put and Calm Waters.
- Integration is serial: part 1 = card data, both trigger functions, the shared pin; part 2 = Serra's Sanctum payment, Vivid Meadow,
  Shattered Heights, legend-rule fold, Sterling Grove, ShrinesProvider.

## USER decisions, open (default taken)
1. Cast order: resolved 2026-12-29 as recorded above; Sanctum of All remains rank 5.
2. Honden of Night's Reach can lock the opponent (free turns, like Sire of Insanity). Provisional: yes.
3. Sanctum of All's preference order beyond the horizon (`shrines/upkeep.md` section 10). Provisional: as drafted.
4. Calm Waters discard order (orders only, prunes nothing). Provisional: as drafted.
5. Viewer: Fruitful Harvest's colour is chosen when first spending the mana. Provisional: yes.
6. Deferrals: Sphere of Safety's attack tax remains provisional. The user approved pruning Sanctum of Tranquil Light's tap ability in goldfishing on 2026-12-29.
7. Grove targets: only legends already in play or in hand are dropped. Land / fetch order, no fetch holding, Sprawl colour fully searched. Provisional.

## Checkpoint 2026-12-27: part 1 integrated
Commits `e058c518d` (card data), `2bcbb96b2` (engine, viewer, tests), then the test follow-ups.
- Done: 14 cards; upkeep Shrines with Paradox Haze; first-main Sanctums; the shared pin `scripted_shrine_crossing`; viewer prompts;
  `test/unit/test_shrines.cpp`; ten `test/scenarios/shrines_*.json`.
- Data only until part 2: Serra's Sanctum, Shattered Heights' ability, Vivid Meadow. The viewer audit's self-guard therefore still
  fails on Shattered Heights' `discard_damage_*` and Serra's Sanctum's `mana_per_own_enchantment`.
- Until part 2 the list selects EnchantedEveningProvider, and nothing prunes the crossing fan. Part 2's ShrinesProvider owns
  `ShrineDamageFaceOnly` and `ShrineTutorOrder`.
- OPEN, performance: with no keep table, single games at depth 3 / 10 ms took 17 s (seed 1), 22 s (seed 2) and 280 s (seed 3); seed 4 was stopped unfinished after about 6 min. Cause
  not diagnosed; a sampled profile was spread over plan enumeration, mana payment and rollouts. Do this before the suite cost gate.
- Passed: all 866 scenarios; 300 unit tests in the 15 most affected files.
- NOT run: smoke / regression (shared code moved: StampMain1Hand's position, sizeof(GameState) and Plan +8), `MTG_MANA_ORACLE`, the
  fd-diverge / nonconv harnesses, a full `mtg-test`, the viewer prompts by hand.
- General defect found, not fixed (it would move other decks): `SecondMainUnproductive` and the empty-second-main shortcut do not test
  `HornUncoveredPending`, so Herald's Horn, kinship and Forgotten Ancient take their front option unsearched there.
- Puca's Mischief's searched exchange was dead in real play (`UpkeepPinExpiry` cleared its pin first): fixed in 2ec48ef09, its own commit; it moves the Donate deck.

## Slowness diagnosis (part 2 step 1, 2026-12-27; binary 017abc6a1, d3 b10, one game per seed, box shared with a smoke tier)
Instruments: `MTG_TURN_CENSUS`, `MTG_BRANCH_SHAPE`, `MTG_BRANCH_STATS`, `MTG_BRANCH_HEAVY`, `MTG_ROLLOUT_STATS`, `perf`, and a `--batch`
run for its `bottom_work=` split. Wall figures are contended (part 1's idle-box seed 1 was 17 s, here 44 cpu-s); units are exact.
- **Seeds 3 and 4 are slow in the mulligan.** Every census row of the first minutes carries `probe=1`: bottom-trial games (no keep table),
  each a full game. Seeds 1 and 2 keep seven cards: `bottom_work=0`, 40,989 and 68,907 units. The cost bar excludes bottoming, but
  the same two multipliers below run inside both.
- **Multiplier 1, the playout's subset walk (wall, not billed).** Seed 1: 1,306,258 subsets scored by the greedy solve, 1,296,861 of
  them on turn 6 (beyond the horizon), and 100% of them payable. By then every card in hand is castable at once (Fruitful Harvest,
  Auras, eight-plus lands), so n cards give 2^n subsets that all pass; the full set is the only one that matters. Turn 4's one
  decision: 2,296 walks, 464 subsets each, 456,947 payment calls, 49 s for 27,690 units (1.8 ms a unit).
- **Multiplier 2, crossings x plans (billed).** Same decision: 16 boundary fans, 596 crossings (37 each: Sanctum of All's names x Infinite
  Rage's targets x Calm Waters' discards), about 31 plans after each = 18,581 of its 27,690 units. Neither factor is large alone.
- **Overrun.** Budget 9,000 units; one identity pass costs 27,690 and is not cut inside, so the decision ends at 3.1x budget.
- Smaller: duplicate hand copies are separate option groups (the two Sanctum of All; interchangeable-copy fold priced at 1.65x of the
  search odometer); Utopia Sprawl emits 5 colours x hosts x 2 (up to 528 combinations, but only on turns 1-2, 2,749 billed units).
  Not drivers: Sterling Grove targets, Harvest colours (no game branch), the Aura host fold (1.09x).
Fixes that follow: (a) cast-dominance premise for the list (existing `CastDominanceFold`) and the same premise in the greedy walk, full
set first; (b) provider prunes of the crossing options; (c) the duplicate-legend fold. Baseline units: s1 40,989; s2 68,907.

## Part 2 (2026-12-27): in the tree
Built and tested. The draft's "cast everything first" playout is gone; the playout's walk now has an exact value bound
(`MTG_GREEDY_VALUE_BOUND`, checked by `MTG_GREEDY_VALUE_BOUND_VERIFY=1`). `ShrinesProvider` owns the cast order and the prunes.

Findings of the first test run, and what each was:
- Unit "idle pass missing" (5 checks): the test read the bare enumeration. With the land drop spent it never lists the pass, for any deck;
  every searched host appends it (`IdlePassMissing`). The tests now read the root menu a host scores, and also check that no fold removes
  the enumeration's own pass while the drop is open. `shrines_idle_pass_drop_spent` checks it in play.
- Three scenarios one turn late (Grove, Shattered Heights, Serra's Sanctum growth): fixture error. They resumed in main 2, which this deck
  does not play. They now resume in main 1. `shrines_all_decline_prune_on` had only Plains for a {2}{U} card.
- Behind the Heights fixture was a real gap: its target is our own creature, so discarding before combat costs an attacker, and the
  line "attack, then discard" was unfindable at any budget. `RestrictedSecondMainLive` opens a second main for that activation only.
- `ShrineTutorMenu(human)` let the provider narrow a person's menu when only a chooser was bound: fixed.
- The value bound had two defects, found by its verify mode (1,937 of 68,141 solves): it kept "nothing" where the walk takes a selection
  worth 0, and it could take the second of two identical Groves without the first.
- The cast-dominance fold missed every plan holding a Grove sacrifice or a Shattered Heights cast (seed 1, turn 4: 225,540 units).

## Chain 8 and the held-out comparison (2026-12-27, build of 6abbc212b; "before" is mtg.6, two builds earlier)
**Cost: not settled, probably over the bar.** Bar about 51.6K units a real game at d5 b20, bottoming excluded.

| Sample | Games | Units/game | Standard error |
|---|---|---|---|
| Cost seeds 101-124 | 24 | 46,709 | 9,472 |
| Held-out seeds, no mulligan | 200 | 59,993 | 8,204 |

- The cost seeds alone read as a pass; the larger sample does not. It holds only games without a mulligan, and those cost more in the 24 too
  (53,499 against 38,685), so neither figure is the deck's average. A few games carry it: the five dearest are 27% of the 200-game total
  (seeds 2033, 2231, 2168, 2134, 2135). 59 of the 200 are over the bar.
- CPU, held-out: 191 s a game (median 26), from 358 (median 128). Cost seeds with bottoming included: 452 s a game.

**Quality, paired held-out:** 200 seeds from 2005 to 2276, d5 b20: 14 a turn faster, 1 slower (seed 2184, T7 to T8), net -13 turns,
mean -0.065 (se 0.019), sign test p 0.001. Only games without a mulligan, so it says nothing about bottom choices. 60 games changed play.
Seeds 103 and 118 of the cost set are still a turn slower. Seed 2184 has no large-budget replay.

**Checks, all on this build:** units 215 of 215 (11 Panglacial); scenarios 873 of 873; edge bound 5,663 proofs checked, 0 unsound; value bound
34,720 solves, 0 diffs; mana oracle MISS 0, ORACLE-GAP 0; fd / nonconv 24 games, 0 lines; viewer-decision audit PASS (stand-in empty profile:
the deck has none).

**Seed 103 (T6 to T7) is budget, not the edge bound.** In every pass that ran, the bound gives the same estimate for all five turn-1 openings. It
makes the first pass cheaper, so b20 affords a second one, where the two Wild Growth openings tie at T7 and the first listed is taken. Without the
bound, b60 picks the same. At d3 with no budget limit the T1 dumps are identical and both arms win on T6.

**CPU no unit bills** (seed 103: 72K units, 406 CPU s). Turn-6 lists: 3.4M plans built, 118K kept. Each Utopia Sprawl offers every Forest-type
land times five colours, each combination is payment-checked, and the dedup then ignores which land was enchanted. The existing identical-host
fold rarely applies because the lands have different names. eac49644a (integrator 9) folds this earlier; not measured here.

**Not done:** the prune on/off comparison and the Panglacial bucket comparison (both wait for mtg.9); seed 118's cause; seed 114's turn 2
(83K units in one decision on mtg.7).

## Prune comparison on the Aura-fix build (2026-12-29, `mtg.17`)

`logs/shrines/cmp17.out`: 288/288 jobs, 24 matched seeds at each of depths 3 and 5, budget 20 ms, baseline profile present. The table gives mean billed units per game with each prune enabled (base) and disabled. All 24 depth-5 games won on the same turn in every arm. At depth 3, Grove trailing enabled won seed 2286 on turn 7 while disabled won on turn 8; the other 23 pairs tied. The depth-5 pair for that seed tied on turn 7. Thus no completed pair has a slower win with a prune enabled, so there is no slower-ON seed requiring the depth-8/budget-0 replay specified in the handoff.

| Prune disabled | Depth 3 enabled / disabled units | Depth 5 enabled / disabled units | Differing digests, d3 / d5 |
|---|---:|---:|---:|
| Cast dominance | 23,304 / 36,947 | 40,769 / 56,116 | 4 / 6 |
| Trigger | 23,304 / 23,293 | 40,769 / 43,945 | 1 / 3 |
| Duplicate legend | 23,304 / 23,723 | 40,769 / 44,859 | 3 / 3 |
| Grove trailing | 23,304 / 48,681 | 40,769 / 47,142 | 3 / 4 |
| Greedy value bound | 23,304 / 23,241 | 40,769 / 40,769 | 0 / 0 |

These are small paired samples, and billed units are not elapsed CPU. The trigger prune saved CPU at depth 3 despite near-identical billed units; the cast-dominance arm had more billed units but less CPU when disabled. Preserve the current default flags pending the held-out cost and quality check.

## Held-out baseline on the Aura-fix build (2026-12-29, `mtg.17`)

`logs/shrines/held17.out`: 199/199 games, fixed seeds 2005-2276 excluding 2168, depth 5 / budget 20 ms, no mulligan; the committed baseline profile is present. Every game has the **same win turn** as `mtg.10`, mean 6.558. Two play digests changed (2033 T8 and 2263 T6); neither changed the outcome. Mean billed units rose from 45,204 to 47,582 (+5.3%). This batch ran beside two builds, so its 124 CPU seconds/game versus 98 on `mtg.10` is not a controlled runtime comparison and does not decide the suite's real-ms cost gate.

Against the earlier `mtg.8`, five games improved by one turn (2039, 2092, 2184, 2203, 2234) and three slowed by one turn (2090, 2098, 2226): net two turns faster across 199. Seed 2184 is back to T7, matching `mtg.10` and `mtg.6`; its `mtg.8` T8 was transient. Against `mtg.6`, 17 games improved and two slowed (2098, 2226), net 15 turns faster. The three `mtg.8` slowdowns remain to classify with larger-budget replays; no payment inference follows from these aggregate results. Keep current prune defaults pending the pooled real-ms cost gate and those quality checks.

## Profile-backed verification on the Aura-fix build (2026-12-29)

The static deck gate on `mtg.17` reports 33/33 cards at full coverage, all six viewer decision types mapped, and provider policy clean (`logs/shrines/verify_profile17.log`). A networked rerun (`logs/shrines/verify_static_network17.log`) also passed the Scryfall mana-cost audit and the card-field snapshot (1,127 cards checked, 24 existing allowlisted divergences). It still reports missing suite ground truth in all three tiers and the open seed-9111 menu timing target. The live viewer auditor drove 20 games, seeds 9301–9320, with the committed profile and surfaced every expected type: `choose_color`, `dig`, `discard`, `land_entry`, `target`, and `tutor_etb` (`logs/shrines/viewer_audit17.log`; Stage 5h PASS). Its oracle-text cross-check only listed the existing disclosed inert/deferred choices and implemented target, discard, and search effects.

The separate play-protocol invariant sweep on the same `mtg.17` binary passed 8 games / 264 decisions on seed bases 7001 and 8001, with no hard violations or advisories (`logs/shrines/play_invariants17.json`). This covers replay determinism, decision integrity, and game progress; the mismatch arms and full one-command `verify_deck.py` gate remain separate.

The first arm of the 36-seed multi-depth sanity sample (seeds 280100–280135) completed at depth 0: 22/36 wins, capped mean turn 8.139, median 8, range 6–9 (`logs/shrines/sanity17_d0.out`, `sanity17_d0_games/*.wins`). This small depth-0 arm used the one-core lane while the pooled cost batch held the heavy lock. The batch `avg` assigns a capped turn to losses, so the per-game `.wins` files are required to count wins.

On the post-order Release binary, the same seeds at depth 3/budget 10 won 34/36, capped mean turn 6.806, median 7, range 5–9 (`logs/shrines/sanity18-d3.log`, `sanity18-d3-wins/*.wins`). Thirty seeds improved from depth 0, six tied, and none became slower. Depth 5/budget 20 also won 34/36, capped mean turn 6.778, median 7, range 5–9 (`logs/shrines/sanity18-d5.log`, `sanity18-d5-wins/*.wins`). Compared with depth 3, one seed won one turn earlier and 35 had the same result; no seed became slower. Seeds 280105 and 280131 did not win by the turn-8 limit at either depth 3 or 5. The depth comparison is a small sanity sample, not the suite quality gate.

I replayed both depth-5 losses with game logs. Seed 280105 keeps Wild Growth, Paradox Haze, two Sphere of Safety, Tranquil Light, and two lands; it casts Sanctum of All on turn 8 after building mana and defenses (`logs/shrines/sanity18-loss5/`). Seed 280131 opens with Sprawl, Honden of Infinite Rage, Haze, and lands, draws two Wild Growths, and has the opponent at 3 life at the end of turn 8 (`logs/shrines/sanity18-loss31/`). Both are plausible turn-9 wins beyond this sample's limit; the logs show no apparent order violation. The sole depth-5 improvement over depth 3 is seed 280127, turn 6 to turn 5.

A bounded `perf record` of the current `mtg.17` seed-9103 viewer menu completed with the expected decision return code 70 in 56.0 seconds under sampling (`logs/shrines/perf_menu9103_17.log`; 3,784 samples, no lost samples). `DiscardDamageTargets` was the largest self-time symbol at 7.72%, down from 14.92% in an older menu profile. This identifies a target-enumeration cost, but no single narrow change there can account for the full 20-second menu target from the unsampled 36.88-second replay. No code or payment change follows from the profile alone; the same-run deck cost gate remains pending.

The **pre-order** pooled suite cost gate completed 14/14 jobs (`logs/shrines/cost17c.log`, rc0): Shrines' shipped d5/b20 play used 90,324.5 real ms/game over 50 games, versus Hinata's shipped d5/b30 155,927.3 over 300, a 0.579× ratio below the 0.65× limit. Bottoming time was zero in both measured rows. This is a baseline on the earlier binary, and the final long Hinata game overlapped the focused test and compiler work. The post-order current-source gate is queued to run after the full test build, without that overlap; its result decides the suite cost requirement. The d3/b10 comparison in the baseline was 0.741×, reported only, not the shipped-play gate.

The **post-order** pooled run finished 14/14 jobs at 18:18 UTC (`logs/shrines/cost19.log`, rc4): Shrines used 97,315.5 real ms/game over 50 shipped-play games, Hinata 147,213.9 over 300, **0.661×, failing the 0.65× gate**. Bottoming time was zero in both rows. Shrines' real search units/game were 47,790, slightly fewer than the pre-order 48,527; its measured wall time per game rose 7.7%, while Hinata's fell 5.6%. This result requires a narrow search/per-node performance improvement and a new same-run pooled measurement before suite admission. Keep the accepted play order, play settings and mulligan policy fixed. A prior viewer-menu profile identified `DiscardDamageTargets` as a hot path; the pending source change uses an allocation-free existence check for Shattered Heights liveness while preserving target enumeration and order. It is not yet built or measured. The local full `ctest` is running on the cost19 binary.

GitHub Actions run `52414463421` on the Aura-fix commit `0d45fe6ed` passed the Release build, full `ctest` unit target (`mtg-test`), and viewer checks. Later landing commits added the reviewed Shrines order and its payable-order test; that source still needs a new full unit/CI gate. The local focused Apex regression passed 1/1 case and 37/37 assertions, and the pre-order Shrines subset passed 254/254 cases; scenarios passed 877/877. The post-order Release engine build and scenario suite passed 877/877 (`logs/shrines/scenarios18.log`). Its focused order tests passed 2/2 cases, 68/68 assertions. The first complete focused subset exposed three failures (253/256 cases, 44,908/44,931 assertions): two stale Sprawl-first test expectations and one real ordinal coupling in bucket bottoming (`logs/shrines/unit18-focus-run.log`). `shrineshed::IdOf` cast the new order rank into an enum still numbered Sprawl before Growth; fixing the enum and preserving the separate cast-dominance spare-card ranking is landing commit `9b01532ac`. On the rebuilt Release binary, all three affected cases pass separately (bucket 3,287/3,287 assertions, rank 130/130, rescue 381/381); the complete focused rerun also passed **256/256 cases and 44,931/44,931 assertions** (`logs/shrines/unit19-full.log`, rc0). The full `mtg-test` build remains in progress. The own-death mutation check against the saved pre-fix archive fails the new test as intended (1 case, 4 failed assertions), while the current subset passes it (`logs/shrines/mutant17/owndeath_run.log`). The fold and Shattered Heights mutation check also failed both targeted tests as intended (2 cases, 4/246 assertions failed; `logs/shrines/mutant17/fold_heights_build.log`). The pre-order Shrines subset passes both.

## Current-source Codex-play sweep (in progress, 2026-12-29)

Same-type Codex players benchmarked shipped depth 5 / budget 20, then drove 15 distinct external-play seeds against the current source. All 15 won with no verified legality or state-transition flags. Search won earlier on eight seeds (nine turns total) and tied the other seven; no Codex-play game beat the search. The correctness sweep is complete. The menu performance observation below remains open against the handoff's 20-second target.

| Seed | Search win | Codex win | Flags | Choices |
|---|---:|---:|---|---|
| 9401 | T7 | T8 | none | `1,0,1,0,0,0,0,0,2,0,0,0,2,3,0,0,0,-1,0,2,36,1,0,0,0,2,6,1,0,0,0,0,7,0,1,-1,-1,0,0,0,0,2` |
| 9402 | T9 | T9 | none | `0,0,1,6,5,2,-1,-1,0,0,2,-1,-1,0,1,-1,-1,0,-1,-1,0,-1,-1,0,-1,-1,0,4,10,0,-1,-1,0,4,114,11,-1,-1,0,0,1,0,0,0` |
| 9403 | T8 | T10 | none | `1,1,0,0,3,1,0,0,0,0,0,0,0,0,0,0,0,0,0,3,0,0,0,2,3,3,1,0,0,0,-1,0,0,17871,0,-1,-1,0,0,0` |
| 9404 | T14 | T14 | none | `1,0,1,1,-1,-1,6,-1,-1,2,1,2,-1,-1,1,0,-1,-1,0,-1,-1,0,0,-1,-1,0,-1,-1,0,1,0,-1,-1,0,3,-1,-1,0,-1,-1,0,19,-1,-1,0,124,-1,-1,0,155,-1,-1,0` |
| 9405 | T6 | T6 | none | `0,1,1,7,6,1,-1,-1,37,9,-1,-1,1,0,0,-1,-1,2,-1,-1,0,52,7,-1,-1,0,1,0,1` |
| 9406 | T6 | T7 | none | `1,1,6,1,-1,-1,4,0,1,-1,-1,5,1,-1,-1,0,0,-1,-1,0,6,1,-1,-1,0,0,1,0,-1,-1,0,1,0,0,0` |
| 9407 | T7 | T7 | none | `0,1,2,0,4,1,1,-1,-1,3,1,4,-1,-1,8,0,-1,-1,0,-1,-1,0,0,2,-1,-1,0,1,0,-1,-1,0,1,0,0` |
| 9408 | T7 | T8 | none | `1,0,5,0,0,0,0,1,0,0,-1,0,0,0,-1,0,1,0,0,-1,0,0,0,0,0,-1,0,0,0,1,-1,-1,0,0,1,-1,0,2,0,1,0,0,0,0,0,0,0,0` |
| 9409 | T5 | T6 | none | `1,8,6,1,-1,-1,2,1,2,-1,-1,2,-1,-1,0,0,1,-1,-1,0,0,1,0,-1,-1,0,1,0,0` |
| 9410 | T8 | T8 | none | `1,0,1,2,0,0,0,1,0,0,0,0,0,14,-1,-1,14,0,0,14,-1,-1,0,0,3,38,0,0,0,0,0` |
| 9411 | T7 | T7 | none | `1,0,1,3,-1,-1,2,1,-1,-1,0,5,0,-1,-1,0,0,0,0,0,-1,-1,0,0,0,0,4,1,-1,-1,0,0,0,2,3,-1,-1,0,1` |
| 9412 | T7 | T8 | none | `1,1,6,0,-1,-1,0,4,1,-1,-1,5,0,1,-1,-1,0,-1,-1,0,0,-1,-1,0,0,-1,-1,0,0,0,5,1,-1,-1,0,0` |
| 9413 | T6 | T7 | none | `1,1,0,0,0,0,0,0,-1,1,0,0,-1,34,0,-1,-1,0,-1,34,0,-1,-1,0,1,-1,0,-1,-1,0,0,0,0,1` |
| 9414 | T5 | T6 | none | `1,0,1,-1,-1,19,-1,-1,0,0,2,1,-1,-1,0,0,0,1,-1,-1,0,1,0,-1,-1,0,0` |
| 9415 | T7 | T7 | none | `1,3,1,0,0,0,1,0,0,-1,2,1,0,0,-1,1,0,-1,0,3,1,0,0,0,11,-1,-1,0,0` |

Seed 9403 T9 frame 33 took 60.37 wall seconds to return. The viewer's plan-space valve reduced 834,176 theoretical positions to 59,584, reported one dropped group named Sterling Grove, and produced 18,067 plans of which 200 were displayed; none of those 200 showed activation of the on-board Grove. Replaying with `--full-enum '8:Sterling Grove'` took 85.09 wall seconds, produced 22,768 plans, and restored 71 displayed Grove activation plans, including a legal sacrifice of Grove #36 for {1} to tutor Paradox Haze. The viewer's documented “Play it anyway” override reaches the action; this is a menu cap/performance observation, not a state-transition defect. The frame remains above the handoff's 20-second target but below the viewer's 120-second timeout.

## Claude-play sweep
- commit: `6abbc212b`
- seeds: 9101-9116 games: 16
- flags: 1 unresolved

Driver: Claude agents, four agents with four seeds each, 2026-12-27. All 16 games were won. No comparison against the search was run, so this
sweep says nothing about whether the search plays these seeds better or worse. Per-game notes: `logs/shrines/sweep/s91NN.md` (not in git).

| Won on | Seeds |
|---|---|
| T6 | 9108, 9109, 9111, 9115 |
| T7 | 9101, 9102, 9103, 9104, 9105, 9107, 9110, 9112, 9113, 9116 |
| T8 | 9114 |
| T9 | 9106 |

9109 had one free turn and 9111 one mulligan.

**Unresolved:**
- **Turn menus too slow with a big hand** (9101, 9103, 9105, 9111, 9114). CPU on mtg.9 at the viewer's settings: 9103 T7 284 s, 9111 T6 87 s, 9114 T9
  28 s; the viewer gives up at 120 s. Cause: every cast order of every cast set was played out on a copy of the board (533,226 orders at 9103).
  Fix in the commit that adds this section: over 256 orders for one land choice, each cast set is listed once, in an order that makes every cast.
  The player's own order still applies (`--cast-order`; the viewer always sends it). Built replay on mtg.17 from the saved choice streams:
  seed 9103 T7 returned the main-phase menu (`rc=70`, 200 displayed plans, 13,328 orders folded) in 36.88 wall seconds; seed 9114 T9 returned
  (`rc=70`, 200 plans, 4,288 orders folded) in 9.08 seconds (`logs/shrines/replay_slow_menus17.log`, `menu{9103,9114}_17.out`). The earlier mtg.16
  seed-9111 T6 replay took 36.95 wall seconds. These replays are below the viewer's 120-second timeout, but 9103 and 9111 still miss the
  handoff's 20-second target, so the timing flag is not cleared.
  Retimed 2027-01-01 on the merged build (src a68dbc0722), same choice streams, two replays at once: 9103 4.7 s, 9111 6.9 s, 9114 1.6 s. Each
  returns the same menu as before (equal `plans_total` and `orders_folded`), so these three meet the target. 9101 and 9105 have no saved stream
  and were not retimed. Still open: seed 9403 T9 from the Codex sweep, 32 s (was 60 s). It has 18,067 distinct plans after folding 8,325 orders,
  and its profile is flat (largest symbol 5.4%), mostly payment.

**Fixed:**

| Flag | Seeds | Commit | Replayed |
|---|---|---|---|
| Utopia Sprawl and Sanctum of All in one line lost {W} from Serra's Sanctum | 9101 T5 | c87f8e834, 00d1cd8df, c05e805bc | mtg.10: {W}{W}{W} left |
| Vivid Creek spent a counter it did not need | 9102 T4 | 4ecdbb0ee, 87300df3f | mtg.10: both counters kept |
| Vivid Meadow spent its last counter with a free {U} available | 9105 | 4ecdbb0ee | mtg.9 |
| A {1} cost tapped the enchanted Breeding Pool before the bare one | 9112 T6 | 4ecdbb0ee | mtg.9 |
| Two Wild Growths on Plains and Swamp not offered | 9107 T4 | 00d1cd8df, c05e805bc | mtg.10: offered |
| Sterling Grove still asked in the upkeep after the game was won | 9102, 9105, 9110, 9116 | 3e249e510 | mtg.10, 9116 only |
| Aura host in the library shown as "#14" | 9116 | 3e249e510 | mtg.10: host named |
| "7 damage to a creature" logged for a Rage trigger with no target left | 9112 | 3e249e510 | no |
| Shattered Heights offered after casting the last discardable card | 9113 T9 | 3e249e510 | mtg.16: seven plans, none cast Stone Fangs and activate Heights together (`replay9113_heights16.out`) |
| Own death in the upkeep did not end the turn | 9105 T8 | 3e249e510 | mtg.16: Rage puts us at 0, game ends as a loss before main (`replay9105_own_death16.out`) |

mtg.9 is the scratch build of b786c2d64, mtg.10 of 525c25a24. The other 3e249e510 fixes have no unit test.

**Not a defect here:** a dead Spirit token stays listed in our graveyard (9108, 9113). Known engine-wide modelling, described in
`SpellEffects.h`; no effect in these games. No rules flags: 9104, 9106, 9109, 9114, 9115.

## Cost optimization check (2026-12-29)

The post-order official pooled gate failed at 0.661× against its 0.65× real-ms limit (`logs/shrines/cost19.log`, `cost19.rc=4`). Search units per Shrines game were lower than the pre-order run despite higher wall time. Commit `3c88f5b14` removes temporary target-vector construction in two Shattered Heights liveness callers while preserving target legality and actual enumeration. The optimized full Release build passed (`logs/shrines/opt20-build.rc=0`), and focused Shattered Heights tests passed 7/7 cases and 936/936 assertions (`opt20-focused.rc=0`). A controlled old/new replay of saved seed 9103 yielded byte-identical menu output (SHA-256 `10418b95...d10b8306e9`) with exit 70 on both and about 2.1 seconds wall time per binary. The official same-run pooled cost rerun is active as `cost20`; no performance claim will be made until its final verdict. Optimized-source Windows CI run `52585096978` passed its build and checks on commit `3c88f5b14`.

The optimized-source official pooled rerun `cost20` finished 14/14 jobs at 23:05 UTC (`logs/shrines/cost20.log`, rc4): Shrines d5/b20 102,911.3 real ms/game over 50 games, Hinata d5/b30 146,817.5 over 300, **0.701× and FAIL** against 0.65×. Bottoming time was zero for both. Shrines units/game remained 47,790 (Hinata 144,128), so the narrow allocation change did not reduce billed search work and did not cure the per-unit cost. A reference-safety script inadvertently ran for about 10 seconds during the final Hinata game and was stopped; this brief overlap is documented in the handoff. It cannot establish a pass from the 0.701× result. Search/per-node profiling and another optimization are required before suite admission; keep the accepted cast order, play budget and mulligan policy fixed.

The optimized-source full `ctest --test-dir build -C Release --output-on-failure` passed 1/1 test, 0 failures, in 1052.68 seconds (`logs/shrines/ctest20b.log`, rc0). A current-source `perf record` run is underway on ten depth-5/budget-20 games (seed 3003, indices 15–24) to identify the remaining search/per-node cost. It uses the shipped profile and no alternate play setting.

The current-source profile21b sampled ten shipped d5/b20 games (seed3003 indices15–24, 16,906 task-clock samples, zero lost). Exclusive hot symbols were state-key construction 4.48%, allocation 3.92%, state copy 3.51%, payment 3.08%, subtype checks 3.03%, `memcmp` 2.68%, library shuffle 2.63%, and `memmove` 2.26%; no single land-Aura-order symbol dominated. A same-binary, same-seed ten-game d5/b20 diagnostic with the accepted Aura-order rescue on versus `MTG_PO_LAND_AURA_ORDER=0` yielded 171,902 versus 167,975 CPU ms (2.3% change), 339,319 versus 340,122 work units and different play digests. The off arm is diagnostic only: it loses the payable Sprawl-first fallback and is far too small to close the 0.701× versus 0.65× cost gap. The code and setting remain unchanged. Because `CLAUDE.md` specifies PGO+LTO for long runners and the official same-run gate uses the harness-selected binary, the next attempt builds PGO from the frozen committed source and reruns both candidate and Hinata in one pooled PGO gate; the prior Release result remains a failure.

The official pooled PGO cost23 gate finished 14/14 jobs on the committed current source (`logs/shrines/cost23.log`, rc4): shipped Shrines d5/b20 was 65,407.4 real ms/game (47,790 units/game, 50 games), and shipped Hinata d5/b30 was 93,561.1 real ms/game (144,128 units/game, 300 games), with zero bottoming time. The same-run ratio was **0.699×, FAIL** against the <=0.65× requirement. Release cost20 was 0.701×; PGO lowered absolute latency for both but did not close the relative gap. Side reference replay and suboptimal checks passed. Search/per-node optimization is required before suite admission, using controlled exact-work/digest checks before another full pooled gate; accepted play order, budgets, and mulligan policy remain fixed.

Two narrow Shrines-only CPU changes are committed as `811370787`: repeated Shrine and Forest subtype checks now use once-resolved subtype IDs, and `shrineshed::LandRank` compares 18 once-interned land names. Both preserve search work and results in the fixed ten-game d5/b20 seed-3003 manifest: digest `f00c817c20d8afcf`, 339,319 units, and 6.8 average turns. The subtype change reduced CPU from 178,766 to 168,428 ms in the forward pair (5.78%) and 181,522 to 171,959 ms in the reverse pair (5.27%). With that change in both arms, the land-rank change reduced CPU from 165,019 to 160,927 ms forward (2.48%) and 166,616 to 160,628 ms reverse (3.59%). A per-land `MakesOf` cache slowed both pairs and was reverted; vector reservation's apparent forward gain disappeared in reverse and was also reverted. No cast order, play budget, or mulligan setting changed. The committed source needs current-source correctness tests and the official PGO same-run pooled cost gate before claiming the <=0.65× requirement.

The committed source passed a full Release `mtg-test` build (448/448 actions, `logs/shrines/unit29-build.rc=0`), focused `Shrines*` tests (50/50 cases, 10,008/10,008 assertions, `unit29-focused.rc=0`), and full `ctest --test-dir build -C Release --output-on-failure` (1/1 test, zero failures, 1,216.96 seconds, `unit29-ctest.rc=0`). The frozen-source full-suite PGO+LTO build has started; exact-game digest replay and the official pooled Shrines/Hinata cost gate are queued behind it. These checks do not yet establish a cost-gate pass.

Windows Actions run `52728742609` passed its build and checks on source commit `811370787`. The same frozen-source PGO build, digest replay, and pooled cost verdict remain pending.

The official current-source **PGO cost29** gate completed all 14 jobs / 2,462 games on 2026-12-30 (`logs/shrines/cost29.log`, rc4). At shipped play settings, Shrines used 87,851.3 real ms/game and 47,790 units/game over 50 d5/b20 games; same-run Hinata used 122,912.1 real ms/game over 300 d5/b30 games. The ratio was **0.715×, FAIL** against the <=0.65× requirement. The two optimizations in `811370787` preserved the selected ten-game digest and work and improved paired Release CPU, but the full PGO cost gate is still too slow. The full 50-game sample includes a costly Shrines seed2006/index4 game (1,460,189 ms, 693,134 units). A controlled old/current Release replay of that exact game is in progress to separate a source-specific slowdown from seed and host effects. Keep the accepted cast order, play settings, and mulligan policy fixed; do not admit Shrines to the suite on this result.

The same official seed2006/index4 was replayed with the saved pre-optimization and current Release binaries in both orders. Every arm performed exactly 693,134 units, ended unwon, and the batch arms emitted the identical per-game play digest `873b30960f8af6fa`, matching the official cost29 game. In the old→current CLI pair, user CPU was 559.67 versus 507.61 seconds (current 9.3% faster); in the current→old batch pair, user CPU was 516.25 versus 512.63 seconds (current 0.7% slower). This timing reversal is evidence that host or run-order variation is large on the costly seed; it does not justify a source rollback or a new pass claim. A current PGO profile of the same seed is now running to identify remaining search/per-node cost.

The subsequent exact-seed diagnostics found two expensive `FullSearchLineHybrid` iterative-deepening passes (turn 4 horizon 4 and turn 5 horizon 3), each consuming about 170,000 work units before the priced per-decision ceiling stopped it. The ordinary work overrun and game-work ceilings did not fire. Payment/pricing investigation belongs to the dedicated mana agent. A trace-only source edit was reverted; the clean Release binary was rebuilt byte-for-byte (`ab5cb17780697b07755dd20a4db635bfbf7b1dfedee382f6606ffbbe689fa9a3`). A tested per-fold cache did not improve paired CPU and was also reverted. No additional source optimization or play-setting change was accepted. The official cost29 failure remains binding.

Current-source PGO verification on 2026-12-31: the 24-game smoke mismatch check (12 games at d3/b10 and 12 at d5/b20, seed1001) recorded zero `[nonconv]` and zero `[fd-diverge]` lines. The later full Shrines/Shrines2HG smoke and regression sweep covered all 14 pooled rows and 2,132 games with both `MTG_FLAG_NONCONV=1` and `MTG_FD_ORACLE=1`; it passed with zero `[nonconv]` and zero `[fd-diverge]` flags (`logs/shrines/regression-mismatch44.*`, rc0). Its four smoke and ten regression results are NEW keys because no Shrines ground truth has been accepted yet, so this is an oracle/mismatch pass, not a ground-truth comparison or admission. The strict viewer protocol recorded 472 ok, 690 repaired, one beaten, zero drift/contract flags, and both REQUIRE-BEAT games strictly beaten. The live viewer decision audit drove 20 Shrines games on seeds9301–9320, surfaced all six expected interactive decision types, and passed without hard misses, self-guard failures, or driver failures.

The paired horizon tie-break quick sample at shipped PLAY settings completed 800 games / 400 paired seeds (`logs/shrines/tiebreak44.*`, rc0): 12 pairs changed (3.0%), with net +2 turns. The protocol verdict is **NO SIGN AT THIS SAMPLE** because fewer than 20 pairs changed; neither an opt-out nor default-ON acceptance follows. A larger fresh-seed sample remains open. The official PGO cost29 gate still **FAILS at 0.715x** against the <=0.65x limit, so Shrines ground truth is not accepted. A read-only `scripts/check_references_safe.py` scan passed across 41 checkouts/worktrees; all modified or untracked reference games are protected on origin or autosave. These results are also recorded in the Codex handoff.

**The cost gate PASSES (cost31, 2026-12-31): 0.561x Hinata in wall time** against the 0.65x limit, on Release source `12f19a8a95`: Shrines 90,169.8 real ms/game over 50 d5/b20 games, Hinata 160,629.9 over 300 d5/b30 games (`logs/shrines/cost31.log`). This supersedes the cost29 failure above. Play settings, cast order and mulligan policy are unchanged. Two things moved it: cheaper cast-dominance and edge-bound work in the search, and a plan-cache pool that guarantees each worker a floor, because Hinata's games had been holding the whole pool and Shrines re-derived its continuation lists on every visit. Neither changed a win turn or play digest in the 50 gated games. All 932 scenarios pass on the same build.

**No-win tie-break: the default (ON) stays.** 1,000 fresh pairs at play settings (`logs/shrines/tiebreak32.log`, 2026-12-31): 33 games changed, 20 better and 13 worse, net -7 turns, both halves negative. This settles the earlier "no sign" sample.
