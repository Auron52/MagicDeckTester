# orchard-walk-cost handoff (2026-12-28, agent 2 -> agent 3)

**Codex update, 21:35 UTC:** c7on and c7nc both returned rc 0, T6, digest `050af4c1dc7cbac1`, 680,487
units. Compaction took 277.144 s wall / 276.313 s CPU; disabling it took 2,067.286 s wall / 2,060.306 s CPU
(7.46x CPU speedup). The A/B's 2,740 paired games across 85 decks are all play-identical; `report.md` has the
table. The full `mtg-test` / `mtg-cantrips-test` build finished rc 0. Focused tests passed 696 cases / 694,243
assertions; the separate Cantrips target passed 117 cases / 175,793 assertions. The old `buildtest.DONE` is rc 2
because Claude interrupted that earlier unit build. The 11-job compaction exactness batch finished rc 0: all
2,000 games matched the c6 A/B on-arm logs byte for byte (`ab/exact-check.txt`). The stream is ready for landing
validation once the push-queue head is available.

Worktree `.claude/worktrees/orchard-walk-cost`, branch `wip/orchard-walk-cost-20261228` (base origin 149964dc3).
Scratch `build/scratch/orchard-walk-cost/` (probe.sh, t1probe.sh, chain*.sh, keystat*.py, ab/).
Report draft: `logs/orchard-walk-cost/report.md` (fill the A/B, recovery, unit-test and compaction sections).

## Brief rules (verbatim from the coordinator's brief)
"never push `phase-1-2-deck-analyzer`; never touch/revert/delete anything under `references/`; no `timeout`;
no `pkill -f`/`pgrep -f` (kill by PID); build only with `./build.sh`, never PGO; wait ~200 s after source edits
before building (9p lag); no `rm -rf` with shell variables. Commit attribution:
`Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Any change that is a USER-owned decision (cast order,
a lossy lever's default) is a proposal, not adopted."
Also from the brief: no lossy narrowing; do not remove the scry twins; do not build on MTG_CAST_SCRY_OPT_IN
(rejected as a greedy pick); "The mana system NEVER adds branches" (USER); big runs (>4 cores) take
`flock build/scratch/line-payer/bigrun.lock`; lane jobs `scripts/box_lane.sh --slots <=2`; push ONLY the wip branch.
Adoption bar for a play-moving change: every slower game recovers at d8 b0 (manifest depth 8, budget_ms 0,
ignore_play_profile, seed = case seed + gi, game_index = gi; only clear clairvoyance excepted, check MTG_NC_SEARCH=1),
and every deck's aggregate net <= 0 on the held-out sample (seed 88101).

## Done (commits on the wip branch, none pushed yet)
- b060a350a  MTG_OWC_STATS census; SPS memo scry-twin fold (MTG_SPSX_SCRY_FOLD); Orchard prep fold (MTG_ORCHARD_PREP_FOLD)
- d20f66c70  heurarm slots for both folds; dprog prints priced_ms and the unit limit
- abb671d23  MTG_BP_PRICED_STOP_WALK (default ON, heurarm slot) + MTG_BP_COMPACT_PROBE diagnostic
- 9431b78d9  MTG_BP_CACHE_KEEP_CURRENT v1 (superseded by the next)
- 2b7c83790  keep-current v2: per-entry used_epoch + pool_bytes, evict entries the current decision has not touched
- e38ac0694  MTG_BP_STORE_COMPACT (default ON): exact prepared-action compaction of stored bp lists. UNMEASURED.

## Mechanism (the multiplier), measured on h102 (seed 3105 gi 102, play settings d5 b30)
1. Decisions hit the PRICED ceiling (limit 27,000 units -> 67,500 priced ms): T1 priced 67,501; T3/T4 136,1xx (2x).
2. Inside a breakpoint-continuation derivation, MTG_BP_DERIVE_PRICED_STOP refuses each subset but did NOT stop the
   walk: 268,145,546 refused visits (~80% of the game's derivation odometer), each still billed as kOdoVisit.
   Fixed by MTG_BP_PRICED_STOP_WALK (sets enum_priced_stop). T3 priced 136k -> 67.6k, wall 97 -> 54 s same load.
3. Default 3.2 GB plan pool: bp continuation cache clear-on-full thrash. T5: 3,721 big derivations of 586 distinct
   lists (6.2 GB working set, each re-derived 6-9x); T4: 238 of 504 big derivations re-did lists T3 had derived.
   With MTG_PLAN_CACHE_KB=10 GB: T5 400 s (vs ~3,800), digest+units identical. Keep-current v2 + compaction target this.
4. Scry twins are 82% of stored plans; Orchard walks in derivations are 96% repeats of the same board (owc census).
- Twins (25402952e) multiply the Orchard odometer and the lists; the folds cut per-emit cost (prep fold exact;
  SPS fold verdict-exact but moves priced counts by a few units: T1 605,121 -> 605,114 in the c4+ builds).

## h102 numbers (digest 050af4c1dc7cbac1 in EVERY run below; box heavily loaded, walls noisy)
| run | config | wall s | units |
|---|---|---|---|
| offfull (prev agent) | origin | 4,826 | 680,496 |
| c1big2 | origin, 10 GB pool | 1,246 | 680,496 |
| c1onbig | both folds, 10 GB pool | 529 | 680,484 |
| c4sw0 | folds, stop-walk OFF, 3.2 GB | 3,276 | 680,487 |
| c4on | folds + stop-walk, 3.2 GB | 3,200 | 680,487 |
| c6on | + keep-current v2 | RUNNING (T3 33 s, T4 103 s vs c4on 54/163) | |
Pre-regression (twins off): T5 win, 53-63 s, 163,618 units, b13668255bdb1fc6.
T1 is priced-ceiling bound (~46 s unloaded) in every config.

## Running jobs (all mine)
- A/B: `ab/run_ab.sh` (pid 2615135) -> batch pid 2616694, 32 threads, under bigrun.lock, binary mtg.c6
  (= commit 2b7c83790, NO compaction). Manifest ab/ab.json (174 jobs, 5,680 games, play settings, seed 88101):
  scry decks 200/arm, Orchard-only decks 100/arm, every other suite deck 10/arm (stop-walk screen);
  arms on / off (SPSX fold + stop-walk off) / ident (Orchard decks, 50 games, + prep fold off; must equal off).
  Markers: ab/status, ab/DONE; out ab/ab.out, ab/ab.err, game logs ab/gl/. Analyse: `python3 ab/analyze.py ab/gl ab/replay.json`
  (writes the d8 b0 replay manifest of the on-arm's slower games; run it as ONE lane/big batch with mtg.c6).
- c6on probe: pid 2611438 (probe.sh 2611436), marker c6on.DONE, out c6on.out/.err. Expect digest 050af4c1dc7cbac1.
- Lane unit-test build (chain6 pid 2605957): `./build.sh release -- --target mtg-test`, log buildtest.log, marker
  buildtest.DONE. It links the build6 TurnSolver.o (no compaction).
- chain7 (pid 2623588): waits for buildtest.DONE, then `./build.sh` (Release, with compaction) -> mtg.c7, then
  c7on (compaction on) and c7nc (MTG_BP_STORE_COMPACT=0); markers build7.DONE, chain7.DONE. c7on must give digest
  050af4c1dc7cbac1 and the same units as c7nc (680,487 expected); compare wall.

## Remaining, in order
1. Read c6on; then c7on/c7nc (compaction identity + wall). If compaction is not exact, revert e38ac0694.
2. Unit tests from the lane build: run mtg-test with doctest source filters for test_hinata_cast_order,
   test_hinata_crackle_count, test_cast_scry_search, test_mana_payment, test_observed_continuation,
   test_creature_giving_discard, test_rfx_pipeline, test_restrictor_order, test_accomplished_alchemist,
   test_boars_fetch_rank, test_karoo_*, test_manual_tap_sources, test_triad_permissions, test_tutor_merit_rules,
   test_vampires_payer, jumbo spsx tests, test_cantrips (separate mtg-cantrips-test target), and the prep-action /
   lazy-cands tests (compaction). Rebuild mtg-test after chain7 (incremental) so compaction is covered.
3. A/B analysis: per-deck table, ident == off check, stop-walk screen (any non-scry deck moved?), slower games ->
   d8 b0 replay (both arms; at b0 the levers are inert, so on == off there). Keep-current and compaction are
   wall-only and on in both arms.
4. Report (logs/orchard-walk-cost/report.md, git add -f), commit, push ONLY wip/orchard-walk-cost-20261228.
5. Surface to the user: SPSX fold + stop-walk are play-moving re-pricings of waste (default ON pending the A/B);
   MTG_BP_DERIVE_METER (unpriced derivations) remains a USER decision -- not touched.

## Addendum (at stop)
- Windows CI for 4fcb24bc1: run 52366953516, still in progress at stop; a watch writes
  /workspaces/MagicDeckTester/build/scratch/orchard-walk-cost/ci.log (ends with `rc=N`).
  Check it again with `gh run view 52366953516`.
- At stop, all four jobs were alive: A/B batch 2616694 (heartbeat 32/32), c6on 2611438,
  chain6 2605957 (mtg-test build), chain7 2623588 (compaction build + c7on/c7nc).
