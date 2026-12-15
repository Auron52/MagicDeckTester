# Shades fixer 6 handoff (2026-12-15)

Worktree /workspaces/MagicDeckTester/.claude/worktrees/shades, branch wip/shades-analysis (pushed).
Ledger: docs/design/analysis-Shades.md "Stage 5f, part 6". Outputs: logs/shades/fix6/.

## Done (commits)
- 97687d1b4 unit-test fixes for the never-compiled part-5 tests (hand tutor axis = Plan::tutor_choice index; idle pass
  checked via TurnSolver::IdlePassWithAxes since the enumerator never emits the empty plan).
- 637286558 MTG_SHADES_GAUNTLET_BLACK (DEFAULT ON, sound) + unit test; commit message also records the M3 verification.
- 689d2e0d3 MTG_SHADES_OPP_DISCARD_FOLD (DEFAULT ON, sound) + unit test.
- (this commit) ledger part 6 + this handoff.
- 8b015ed50 (M3 fold, from fixer 5) is now built, tested and measured.

## Unit tests (build/Release/mtg-test built from 689d2e0d3)
Shades TU 21/21 (2,147 assertions); name filters Liliana/Visionary/Well/Revelation/flashback/Donate/Thoughtseize/extort/
Ambition/tutor/Hymn/discard 761/761 (46,383); files black_drain/bloodsun/clerics_well/elves_provider/wellwisher/x_hydras/
land_tap_bonus/pirates_provider 278/278 (pirates 20/20 = Linux confirmation of the 50aa0a623 CI fix). logs/shades/fix6/unit3.log.

## Measurements (wide A/B, d5 b20, 56-game manifest, 12 workers, cap 8 GB; logs/shades/fix6/wide/, cmp.py)
| change | digests | units | mean CPU s | turns | verdict |
| M3 fold (F) vs MTG_SHADES_LILIANA_M3_FOLD=0 | 56/56 same | 10.21M -> 9.89M (-3.1%, none up) | 21.2 -> 21.1 | 314 = 314 | sound, ON |
| (=0 arm vs fixer-5 `all`) | 56/56 same | | | | |
| Gauntlet black (G) vs =0 | 9 differ | 9.89M -> 9.06M (-8.4%) | 20.7 -> 18.3 | 314 -> 313 (gi18 T6->T5), none slower | sound, ON |
| Opp-discard (O) vs =0 | 56/56 same | 9.06M -> 8.71M (-3.8%) | 19.3 -> 17.7 | 313 = 313 | sound, ON |
Batch wall: 126 s (pre-G) -> 109 s (G) -> 109 s (G+O).
M3 card check: no dies trigger / creature count / devotion / toughness reader in the list; opposing creatures keep every
target; the entry-turn L rule is untouched. Disclosed assumption shared with N: the +1 shuffles (equal in expectation).

## gi 35 (seed 23261250, game index 35)
Single game: d5 b20 base T5, L+N T6, N-only T6, T-only T5. Liliana never appears in the real game; with the tutor prune
OFF the lookahead tutors Liliana (Diabolic Tutor drawn T4) and the N end-step +1 shuffles inside those lines, re-pricing
the T2 choice (crack Bauble vs cast the second) under budget. With T on (shipped) it is the base game.
d8 b0: base T5 79.5 s, L+N T5 79.6 s (same line), shipped all-on T5 2.7 s. RECOVERS. logs/shades/fix6/g35/.

## Census (step 4): build/scratch/shades/census6/ (turn_*.tsv, g*.err)
gi 145/84/46/161 d5 b20 single-thread (pre-G/O): 36.9/38.3/36.6/23.0 s, T6 each; plan-list price and lookahead candidates
dominate; worst decision 227K units vs 18K budget. Exsanguinate X<max NOT dominated (leftover mana funds a Myriad/Bauble
crack or a later cast): a lossy idea only, not built.

## RUNNING: backstop re-screen (final code 689d2e0d3)
- PIDs: backstop.sh 599196 -> flock 599198 -> time 599199 -> mtg.bs 599200 (holds build/.heavy.lock).
- Manifest build/scratch/shades/backstop2/manifest.json (60 jobs: seeds 30001..30291 step 10, 5 games, d3 explicit +
  ignore_play_profile, d5 play depth, budget 0, abandon_units 2M), MTG_SLOW_GAME_MS=5000, --threads 12, cap 8 GB.
- Output build/scratch/shades/backstop2/out.txt, err.txt; DONE marker build/scratch/shades/backstop2/DONE (rc in err.txt).
- Report: `python3 logs/shades/fix6/bs_report.py build/scratch/shades/backstop2` (clean = 5 played, no abandon, slowest
  SLOW-GAME < 15,000 ms). Note: job units= omits an abandoned game's units.
- Stop rule: it is an agent experiment; it may be stopped once two disjoint clean blocks exist at d3 AND at d5.
- At handoff (33/60 jobs; logs/shades/fix6/backstop_partial_at_handoff.txt): clean d3 = s30041 (5 g, 45.6 s, 189K units,
  slowest 15.0 s -- borderline), s30081 (19.6 s, 85K, slowest 9.4 s), s30091 (28.3 s, 126K, slowest 7.9 s);
  clean d5 = s30041 only (29.0 s, 166K units, slowest 11.4 s). d5 is the problem: of 27 d5 blocks reported, 9 abandoned
  a game at 2M units (s30011, 021, 051, 061, 101, 111, 121, 201, 211; s30251 and s30281 also abandoned a game, not yet
  reported), and the rest have games of 20-316 s (e.g. s30031 slowest 130 s, s30071 316 s). A second clean d5 block may
  not exist in 30001..30291; if none, report the per-block numbers rather than loosening anything.
- Recommendation so far: d3 s30081 + s30091 (cleanest; s30041 borderline); d5 s30041 + (none yet).

## Remaining, in order
1. Let the screen finish (or stop it once the stop rule is met); run bs_report.py; record per-block wall / units /
   slowest in the ledger part 6; name the recommended seeds (one block per depth per tier, disjoint).
2. If no second clean d5 block: report which games / units (abandons above), and consider a census on an abandoned
   d5 b0 game (e.g. --seed 30023 --game-index 2 --depth 5 --budget-ms 0 --threads 1, MTG_TURN_CENSUS) for more sound folds.
3. Coordinator: full smoke (GameEngine.cpp / TurnSolver.cpp end step and DecisionProviders.cpp touched; other decks
   expected byte-identical: G and O are ShadesProvider overrides only; FreeTurns.h include only), suite cost gate, tiers.

## USER rulings (verbatim)
- "Please work to prune things for shades. You might need to prune the tutors in particular to get a doubler or an exsanguinate only. Nirkana Revenant is a good choice for doubler if we can spare the mana, since it can also hit the opponent. Crypt Ghast is the cheaper alternative."
- "Liliana should always +1 on the first turn unless -3 is lethal."
- "There is no point is keeping no activation for Liliana while it is available. That can be pruned. The +1 is pure benefit."
Coordinator constraints: the idle pass stays offered at every root; N implemented as a dominance fold ("+1, then pass");
timing stays searched. Sound folds default ON; lossy narrowings default OFF and are proposals. No widths/caps.

## Open for the user
- Gauntlet of Power and Liliana are excluded from the tutor targets (the user named only Nirkana and Ghast) -- unchanged.
