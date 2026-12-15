# Shades fixer 5 handoff (2026-12-15)

Worktree /workspaces/MagicDeckTester/.claude/worktrees/shades, branch wip/shades-analysis.
Ledger: docs/design/analysis-Shades.md "Stage 5f, part 5" (results table, census, root cause).

## Done (commits)
- 683065a83 MTG_SHADES_TUTOR_PRUNE, MTG_SHADES_LILIANA_PLUS1, MTG_SHADES_LILIANA_NOIDLE, MTG_PLAN_WORK_COUNT (all default ON),
  package [tutor-chosen] diagnostic, unit tests (3 new TEST_CASEs in test/unit/test_shades_cards.cpp), ledger part 5.
  `mtg` built from this code (logs/shades/fix5/build1.log, EXIT 0). mtg-test NOT built, tests NOT run.
- 8b015ed50 WIP MTG_SHADES_LILIANA_M3_FOLD (default ON): ShadesProvider::OffersPumpShrinkTarget + a post-combat drop in
  OffersSwampsPumpShrink. UNBUILT, UNMEASURED. Updates the Liliana unit test (later-turn cases).

## A/B (d5 b20, 56-game wide manifest build/scratch/shades/wide5/wide56.json, 12 workers, cap 8 GB, binary of 683065a83)
Runner logs/shades/fix5/run_ab.sh, outputs logs/shades/fix5/wide/*.out|.tail|.tutor, compare logs/shades/fix5/cmp.py <dir> A B.
| arm | gi0-47 mean/med/max CPU s | all56 mean/med/max | turn sum 0-47/56 | wall | RSS |
| base (T,L,N off) | 26.3/7.3/174.4 | 41.3/11.1/174.4 | 268/318 | 256 s | 1.32 GB |
| T only | 15.2/4.5/91.7 | 23.1/7.1/91.7 | 267/316 | 144 s | 0.84 GB |
| L only | 23.7/6.6/172.2 | 39.4/11.0/172.2 | 268/318 (56/56 digests same) | 247 s | 1.34 GB |
| L+N | 20.9/7.0/148.8 | 34.4/11.9/148.8 | 266/315 | 227 s | 1.16 GB |
| all T+L+N | 13.6/4.4/84.1 | 21.1/6.5/89.0 | 265/314 | 126 s | 0.64 GB |
Turn changes vs base: T gi23 8->7, gi145 7->6. L+N gi18 6->5, gi34 7->5, gi145 7->6, gi35 5->6 (SLOWER). all: gi23 8->7,
gi34 7->5, gi145 7->6 (none slower). base vs base+MTG_PLAN_WORK_COUNT=0: 56/56 digests and units identical (count inert
when budgeted).
Tutor census, prune off (23 real resolutions): Gauntlet 0, Liliana 1, Swamp 6 (+1 Swamp+Swamp package), Dark Ritual 2
(+1 in a package), Ambition 2, Exsanguinate 4 (+1 pkg), Nirkana 4, Ghast 2.

## Unmetered cost root cause
Confirmed: plan-list price + package/extort waves bill only DecisionBudget(), nullptr at an unlimited root. Fixed by
CountPlanWorkAtUnlimitedRoot (gamework::Add, no cutting). The "s30131 245K units / 1,037 s" headline is a batch-summary
artifact: job units= omits the ABANDONED game (gi0 2M units / 917 s) while cpu= includes it. Real: 0.46-0.60 s/1K vs ~0.3.

## Remaining, in order
1. Build mtg (for 8b015ed50) then mtg-test: `MTG_BUILD_JOBS=4 flock /workspaces/MagicDeckTester/build/.heavy.lock ./build.sh`
   then `... ./build.sh release -- --target mtg-test`. Run: the Shades TU; filters Liliana/Visionary/Well/Revelation/
   flashback/Donate/Thoughtseize/extort/Ambition/tutor; test/unit/test_pirates_provider.cpp (confirms 50aa0a623 CI fix).
   Fix any failure in the new tests (they were never compiled).
2. A/B the M3 fold: run_ab.sh needs arms `all` (defaults, M3 on) and `allnom3` (MTG_SHADES_LILIANA_M3_FOLD=0; should equal
   the old `all` digests). Copy old wide/ outputs aside first (run_ab.sh overwrites wide/<arm>.out).
3. d8 b0 recovery for gi 35 (seed 23261250, game index 35): single game, `--depth 8 --budget-ms 0 --threads 1`,
   MTG_RSS_CAP_GB=2, base flags (T,L,N off) vs L+N on; root-cause the T5->T6 (L+N arm only; the all arm keeps T5).
4. Census for other prunes (goal 2) on slow seeds (gi 145/84/46/161 of seeds 23261215+gi) with MTG_AXIS_CENSUS=1 and
   MTG_TURN_CENSUS=<path>, single-threaded. Candidate noted, not built: Exsanguinate X fan below max (not provably
   dominated in general: a tutor continuation may want the mana).
5. Backstop re-screen (goal 4c): manifest build/scratch/shades/backstop2/manifest.json (copy of the old 60-job one:
   seeds 30001..30291 step 10, 5 games, d3 explicit + ignore_play_profile, d5, abandon_units 2M). Run with
   MTG_SLOW_GAME_MS=5000, --threads 12, under flock; stop once two disjoint seeds are clean at both depths
   (every game finishes, slowest < ~15 s). Report per-depth wall/units/slowest.
6. Ledger part 5 update + commit + push wip/shades-analysis.

## USER rulings (verbatim)
- "Please work to prune things for shades. You might need to prune the tutors in particular to get a doubler or an exsanguinate only. Nirkana Revenant is a good choice for doubler if we can spare the mana, since it can also hit the opponent. Crypt Ghast is the cheaper alternative."
- "Liliana should always +1 on the first turn unless -3 is lethal."
- "There is no point is keeping no activation for Liliana while it is available. That can be pruned. The +1 is pure benefit."
Coordinator constraints on the last: the idle pass stays offered at every root; implement as a dominance fold
("+1, then pass"); timing stays searched; unit test showing the pass is still offered (done in the Liliana TEST_CASE).

## Rules from the brief (verbatim essentials)
Box 12 threads / 10 GB. Builds ONLY `MTG_BUILD_JOBS=4 flock /workspaces/MagicDeckTester/build/.heavy.lock ./build.sh`
(unit tests `... ./build.sh release -- --target mtg-test`), run_in_background, never games during a build, never two
builds, never raw cmake. One big process at a time; wrap batches in flock on the same lock. Scratch under the worktree's
build/scratch/shades/. Never `timeout`; wait on PID (`while kill -0`) or DONE marker, never pgrep -f. Never
AskUserQuestion. Commit only on wip/shades-analysis; never push phase-1-2-deck-analyzer; never edit the primary checkout;
never touch references/; leave scryfall_reference.json alone. New code gated on Shades cards/ShadesProvider; anything
outside Shades-only paths must leave other decks byte-identical. Commit trailer: Co-Authored-By: Claude Opus 5.5
<noreply@anthropic.com>. Hand off at ~250K context, never above 400K.

## Other decks
New hooks default to no-op (OffersSwampsPumpShrink true, EndOfTurnLoyaltyFold -1 / Live false). The end-step call is one
virtual call per turn end for every deck, no state change unless Live (Shades). CountPlanWorkAtUnlimitedRoot runs only
where PlanListPricePer > 0 (Shades; Blood Sun's price is default OFF) and only touches gamework at an unlimited root.
Expected byte-identical; the coordinator should re-run smoke to confirm (GameEngine.cpp / TurnSolver.cpp end step touched).

## Running jobs
None (A/B chain PID 568817 finished; AB.DONE in build/scratch/shades/wide5/).
