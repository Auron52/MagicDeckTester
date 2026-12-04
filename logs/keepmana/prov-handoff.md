# Keep Mana provider agent -- HANDOFF (2026-12-04, ~11:00 UTC)

Brief: `logs/keepmana/prov-brief.md` (this tree). Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana-prov`,
branch `keepmana-prov` (LOCAL, never push). CPU: cores 0,4 (HZ2_DONE exists at
`/workspaces/MagicDeckTester2/build/wt/keepmana-perf/scratch/kmperf2/hz/HZ2_DONE`), never more than 2 threads.

## Commits
- `16786c497` WIP: discard KEEP buckets (MTG_KEEPMANA_DISCARD_BUCKETS, default ON) + main-2 deferral levers
  (MTG_KEEPMANA_M2_DEFER = variant A, MTG_KEEPMANA_M2_DEFER_OMNATH = variant B, both default OFF; B wins if both set),
  3 heurarm slots appended after BOTTOM_TRIAL_HORIZON, unit tests `test/unit/test_keep_mana_provider.cpp` (registered in
  CMakeLists.txt), write-up skeleton `docs/design/keepmana-provider.md` (design + soundness written; section 3
  "Measurement" empty). **NOT YET COMPILED** -- expect compile fixes.

## As built (full rules at the definitions, end of src/ai/DecisionProviders.cpp)
- Buckets (net of board): MANA lands quota 2 + 1/Exploration in play (blue source first while a Kruphix is in hand and
  none is ours; then Forest/Boseiju > Pool > Misty > Chamber > Myriad); ramp all while lands in play < 7; THREAT 1
  (Emrakul > Kozilek > Ulamog > live Eye); UNTAPPERS all; KEEPER 1 if none in play (Omnath > Kruphix > Stone); DEAD =
  2nd non-Eldrazi legend. Shed: DEAD > other > extra Emrakul > lands over quota > ramp over quota > extra keepers >
  Ulamog > Eye > Kozilek > quota ramp > lands beyond first > keeper > threat > first land > untappers. Full ranking via
  CleanupDiscardRankingCounted, index 0 decides (width 1, house precedent); ShedStable false.
- M2: main 1 drops Eldrazi casts + Eye TapTutorPut on a deferral turn (CollectedActionAllowed); restricted post-combat
  main opens iff a deferred action is payable (AvailableManaPool + floating_mana vs EffectiveSpellCost / Eye {7});
  menu = deferred actions, everything once a Kozilek (cast_trigger_draw) entered this turn. Variant B condition =
  Omnath not summoning sick (tapped ignored). Pre-combat Omnath bank left UNCHANGED (banks Pool/Chamber as G) -- losses
  listed in the doc (Chamber's {U}, Pool {U} for a Kozilek-drawn Kruphix, main-1 float leftovers).

## Running job
- Detached chain `/workspaces/MagicDeckTester2/build/scratch/kmprov/chain.sh` (PIDs ~948676/948682; log
  `.../kmprov/chain.log`): waits for build `logs/keepmana/BUILD_b3_DONE` (in keepmana-prov tree; build log
  `logs/keepmana/build_b3.log`, target mtg only, -j2 cores 0,4, started ~10:55 UTC, full build ~1h+), copies the binary
  to `build/scratch/kmprov/bin/mtg`, runs `mtg --batch build/scratch/kmprov/ab/ab.json --threads 2 --game-log-dir
  .../ab/logs` -> `ab.out` / `ab.err`, DONE marker `build/scratch/kmprov/ab/AB_DONE` ("rc=N", or "build failed").
  IF THE BUILD FAILS: fix the compile, rebuild (`logs/keepmana/build.sh <tag> 0,4 2 mtg` in keepmana-prov), rerun the
  batch the same way (chain.sh is a template).
- Manifest (`kmprov/mkab.py`): 6 arms base / disc / m2a / m2b / discm2a / discm2b (all three flags explicit per job) x
  d3 b10 (60 g, seed 81001, ignore_play_profile) / d5 b20 (40 g, seed 82001) / 2HG d5 b20 (20 g, seed 83001, life 30,
  2 heads). 720 games, est ~100 min on 2 threads. Analysis: `python3 kmprov/pair.py kmprov/ab/logs kmprov/ab/ab.out`.

## Remaining, in order
1. Build mtg-test (`build.sh <tag> 0,4 2 mtg-test`; ~377 test TUs, slow -- run after the A/B or on 1 core beside it)
   and run it; fix the new unit cases (risky ones: the Kozilek->Kruphix main-2 case depends on the payer keeping
   Breeding Pool untapped; the loop case under variant A). Run scenarios.
2. Read the A/B: avg win turn paired per arm, every slower game, units + thread-wall ms/game per shape.
3. Every slower game: single-game repro at `--depth 8 --budget-ms 0` (recipe:
   `build/wt/keepmana-perf/scratch/kmperf2/rep/run2.sh`: `--seed base+gi --game-index gi --games 1`, flags as env);
   if not recovered, shuffle salts 1-6 (`shuffle_salt` job field; see docs/design/keepmana-perf.md "Shuffle luck").
4. Fill docs/design/keepmana-provider.md section 3; commit; report. USER decisions to STATE (not adopt): which m2
   variant if any (default OFF); the bucket readings (Eye position, quota-card order, Omnath preferred keeper);
   the unchanged pre-combat bank vs the pure-{G} alternative.
Do not touch Eye/land prune code (sibling deletes MTG_KEEPMANA_EYE_CAST_EXCEPTION; parent rebases). Do not edit
docs/design/analysis-Keep Mana.md. Smoke is the parent's.

## USER quotes from the brief (verbatim)
- Discard: *"I would implement a simple bucketing anyway, because the search will find lines where it helps. I haven't
  seen your draft yet, but I think it is clear you want Mana, a threat or threat searcher, untapper(s) and at least one
  thing that that keeps mana."*
- Main 2: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when Omnath
  might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still potentially a
  solid way to handle this without any significant increase in the search cost."*
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."* The deck is
  over the 3x-Hinata suite cost gate; anything that raises cost must be reported per shape.

## Measurements so far
None (no binary yet). Reference costs from the sibling's ab1 (keepmana-perf, prunes ON): d3 b10 ~9.5 s/g, d5 b20
~14-16 s/g, 2HG ~27 s/g.
