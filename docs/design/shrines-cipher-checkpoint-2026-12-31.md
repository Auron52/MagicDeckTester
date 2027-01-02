# Shrines / Cipher / Panglacial Ramp checkpoint (Claude, from 2026-12-31 08:50 UTC)

Picks up `handoff-codex-to-claude-2026-12-31.md`. Owner: one Claude session. Worktree `.claude/worktrees/shrines-land`,
branch `shrines-int`, pushed as `origin/wip/shrines-int-20261231`. `origin/shrines-land` (2551cd976) is the untouched
pre-integration copy.

## Done
- **Integration.** `shrines-land` squashed onto the current shared branch (it was 194 commits behind). 66 conflict hunks:
  both sides' crossing pins, folds and ability modes kept; `ForcedDiscardMode::OpponentChooses` folded into the shared
  branch's identical `OwnerChooses`; the ladder-aspiration game check dropped because `p18ab` is now cleared per game.
- **Cipher, fourth combat copy.** `kCombatDigMaxOrdinals` 3 -> 4. The pin is an int32, so four 4-bit ranks fit below the
  proliferate half at bit 16. On the WIP branch the focused suite passed 18/18 cases, 565 assertions. The fix and its fixture
  are ported here (not yet run here): `test_cipher.cpp` is on the shared branch now, so nothing waits on the Cantrips branch.
- The Cipher *viewer* commits (98bc291f1, 9a841d6c4, 275f95006, a1a8ad2b7) stay with the active owner of
  `wip/cantrips-ckpt-20261228`; they are not on the shared branch and are not duplicated here.

## Shrines cost: what the 0.715x is made of
The gate is wall time (USER 2026-12-27 / 12-28), so 0.715x is a real failure; the 0.332x units ratio does not excuse it.
- A few games carry it. Regression d5 b20, mismatch-sweep wall: seed 2006 gi 4 2,123 s, seed 3007 gi 4 889 s,
  seed 2013 gi 11 371 s, of about 5,180 s for all 50 games.
- Seed 2013 gi 11 (old source): one turn-1 pass took 120.7 s of about 130 s and was then ABORTED at the priced ceiling. It
  refused 101.5M subset visits after that ceiling had tripped. The shared branch now ends such a walk
  (`MTG_BP_PRICED_STOP_WALK`, 2026-12-28); Hinata had the same waste, so the ratio has to be re-measured, not inferred.
- About 38% of that game is `CastDominanceFold`, mostly its payability questions.

## State at 2026-12-31 ~09:55 UTC
- Merged Release build passes. Unit tests on it: `mtg-cipher-test` 13/13 (452 assertions, fourth copy included),
  `mtg-shrines-test` 256/256 (44,943 assertions).
- Baseline, 50 gated d5 b20 games, merged source before the two cuts below (`build/scratch/claude/shr50_int1.out`, binary
  `mtg.int1`): 65.8 CPU s/game (unit tests compiled alongside), 47,468 units/game. Seed 2006 gi 4 is 30%, seed 3007 gi 4 13%;
  eight games are about 80%.
- Two cuts, verified below (`src/ai/TurnSolver.cpp`):
  1. `MTG_CASTDOM_CHAIN` (default ON): in `CastDominanceFold`, a plan already dropped by a payable plan needs no payer question
     of its own (dominance is transitive). Seed 2013 gi 11 asked 826,154; the fold was 44% of that game.
  2. `FanEdgeStop`: `BoundaryChooseByRollout` and `BoundaryChooseCrossingLandsByRollout` stop after the first crossing when
     `ProvenNoWinThrough` holds before the crossing. The end-step crossing is about 35% of seed 2006 and 64% of seed 3007.
- Seen, not touched: `linepay` is about 33% of seed 3026 gi 23. Shared payment code; the USER leaves it to the mana agent unless
  it is a regression, and nothing shows that it is.

## Result of the two cuts (2026-12-31 10:32 UTC, source `65f3225c22`, binary `mtg.int2`)
- 50 gated d5 b20 games: 65.8 -> 43.0 CPU s/game, 47,468 -> 47,452 units/game, average win turn 6.640 both ways, no win turn
  and no play digest moved. The "before" run shared the box with a compile, so the real gain is smaller, estimated ~20%.
- 24 fresh d3 b10 games (seeds 7100+g) with both verifiers on: `[edge-bound]` 47,954 checked, UNSOUND=0; `[castdom-verify]`
  2,203,181 answers and 183,917 folds checked, ANSWER_MISMATCH=0, FOLD_MISMATCH=0; chain_extra=68 (a count, not an error).

## cost30: not passed (stopped 2026-12-31 ~13:45 UTC), and why
- Release, source `5feb890f7d`: Shrines 129.2 s/game against Hinata's ~177-183, so 0.71-0.73x with one Hinata game unfinished.
  Stopped by the agent: only an outlier of 3.3 h in that game could have reached 0.65x. Raw output: `build/scratch/claude/gate30_raw/`.
- The same 50 Shrines games took 43 s/game without Hinata, at identical units. Cause: the shared plan-cache pool
  (`plancache`, 619 MB on this 10.9 GB / 12-thread box) was held by Hinata's games. Shrines needs ~13 MB a game, got nothing,
  and re-derived its continuation lists on every visit. Direct test: a 64 KB pool takes seed 2015 from 4.3 s to 27.5 s and
  seed 2023 from 9.0 s to 31.4 s, same digests and units; a 50 MB pool does not bind.
- Fix (`d9eaac6098`): each worker owns a floor of the pool and only holdings beyond it compete (`MTG_PLAN_POOL_FLOOR`, default ON;
  `membudget::PoolAdmits`), and the pool is sized from what tier 1 really reserves (`MTG_PLAN_CACHE_TIER1`, default ON:
  619 MB -> 1,134 MB here; a 23.5 GB / 32-worker box and big-RAM boxes keep their size). Wall-only: no unit or digest moved.
- Unit tests on it: `mtg-cipher-test` 13/13, `mtg-shrines-test` 260/260 (4 new, `test_plan_pool_floor.cpp`).
- Mixed check (`mix.json`: the 50 games beside six heavy Hinata games): 49 games 2,008 s, against ~4,700 s for the same games in
  cost30 and 1,694 s alone; pool peak 1,085 of 1,134 MB. Seed 2006 gi 4 was still running when this was written.

## cost31: PASS (2026-12-31 18:09 UTC)
- Release, source `12f19a8a95`, whole box: Shrines 90.2 s/game (d5 b20, 50 games) against Hinata 160.6 s/game (d5 b30, 300 games)
  = **0.561x wall** (0.564x CPU, 0.330x units; limit 0.65x). `logs/shrines/cost31.log`; recorded in `test/suite_cost.json`.
- The same run is a regression tier for the two decks: Hinata 6/6 identical to ground truth, 8 new Shrines rows, not accepted yet.
- Scenarios 932/932 (`build/scratch/claude/scen31.log`).
- Full mixed check (50 Shrines games beside six heavy Hinata games): 3,023 s total, against 6,460 s in cost30; no digest or unit moved.

## Tie-break: default ON kept (2026-12-31 23:24 UTC)
1,000 fresh pairs at play settings: net -7 turns, 20 better, 13 worse, both halves negative (`logs/shrines/tiebreak32.log`).

## Merged onto the Planeswalkers / Curses / Triple Triad landing (2027-01-01)
- The branch is ONE commit on top of `ff56655c50`; its step-by-step history is `wip/shrines-int-20261231`, the merged copy is
  `wip/shrines-merged-20270101`. 19 conflict regions, all additive except the cast-dominance guard (both conditions kept), the
  search-order switch (both kept) and the empty Vivid land's colour (upstream's table; same answer).
- On the merged source: Release builds, `mtg-cipher-test` and `mtg-shrines-test` pass.
- Before the merge, smoke showed `buyback2hg` d5 s1001 gi 16 playing another line (unwon both ways, average unchanged). Not the
  dominance chain, the plan pool, or the `HeuristicArm` identity switches. Compare it again in the run below.

## Running
The pooled `--both` run died at 2027-01-01 04:54 UTC when the container was stopped and restarted (kernel log: clean stop and start
5 s apart, VM-wide `oom_kill` 0). 26 rows had finished (`build/scratch/claude/both34.batch.log`): 21 match ground truth, four Panglacial
Ramp rows move, and `grozoth_regression_d5_s3003` changes its digest at the same average (to attribute).
Now: `build/scratch/claude/tiers35.sh` (`tiers35.status`, `smoke35.log`, `regression35.log`; holds `build/.heavy.lock`): smoke, then
regression, every deck, each with `--resume-batch`. After another restart, run the script again: finished games are reused.

## Next
1. Audit it: Shrines rows are new; Panglacial Ramp moves with the USER's bucket bottoming; attribute everything else. Accept.
2. `verify_deck.py`, then the push queue (join, rebase, land). Full overnight GT is the periodic run's.
3. Panglacial Ramp: `mullgen.sh run 'decks/Panglacial Ramp' fast`, then `valueleaf.sh run 'decks/Panglacial Ramp'`.
4. Modern Auras mulligan profile (USER 2026-12-31): `mullgen.sh run 'decks/Modern Auras' fast`.
5. Cipher: no mulligan profile or value leaf (USER). Its ledger is updated for the fourth copy.

## Tier audit on the merged source (2027-01-01)

Runner: `build/scratch/claude/tiers36.sh` (smoke, then regression; resumable; rerun it after a container restart).
`MTG_BUILD_JOBS=2` is exported there: uncapped 12-job builds ran this box out of memory on 2026-12-31.

- `gods2hg_smoke_d5_s1001` gi3 (T8 both ways): `MTG_PAY_SPARE_COUNTER` (4ecdbb0ee2). With it at 0 the game equals GT.
- `buyback2hg_smoke_d5_s1001` gi16 (no win both ways): `MTG_PAY_AURA_WASTE` (same commit). With it at 0 the game equals GT.
- `panglacial*`: expected from `MTG_PANGLACIAL_BUCKET_BOTTOM` (USER-adopted); replay with it at 0 running.
- `grozoth_regression_d5_s3003`: changed digest, same average; not attributed yet (Gemstone Mine deck, so
  `MTG_PAY_SPARE_COUNTER` is the first suspect).
- 15 more changed smoke games (Alchemist, Cipher, Wild Pair): all equal GT with both payment rules at 0. Slower:
  `alchemist2hg` gi2 (T7 -> no win), `wildpair2hg` gi15 (T6 -> T7); faster: `cipher2hg` gi2 (T5 -> T4). The two slower ones
  must recover at d8 b0 before GT is accepted (running: `build/scratch/claude/bis/d8.*`).
- `beasts2hg_smoke_d5_s1001` gi5 (T5 both ways): no switch explains it. Likely the unswitched land-Aura walk fixes
  (c87f8e834d, c05e805bc6, 00d1cd8df1), not proven.
- `panglacial2hg` and `panglacial` d5: equal GT with `MTG_PANGLACIAL_BUCKET_BOTTOM=0`. d3 replay running.
- Replay tools: `build/scratch/claude/bis/changed.py <tier> <out.json>` lists changed games and writes a manifest;
  `bis/arm.sh <tag> <manifest> <threads> [ENV=..]` plays it. A depth override needs `"ignore_play_profile": true`.

### Smoke finished 09:24 UTC: 319 equal, 34 changed, 4 new (Shrines)

- d8 b0 recovery: `alchemist2hg` gi2 T7, `wildpair2hg` gi15 T6, `edf_smoke_d5` gi69 T5. All three slower searched games outside
  Panglacial recover. Panglacial: every row equals GT with `MTG_PANGLACIAL_BUCKET_BOTTOM=0` and `..._BUCKET_DISCARD=0`.
- With both payment rules at 0, 460 of the 506 changed games equal GT. Of the other 46 (same build series, rules off), 33
  change between mtg.9 and mtg.10 (2026-12-27 19:02 and 20:12 UTC): c05e805bc6, each land Aura on the scratch board gets its
  own number (a fix: two land Auras made the walk refuse a payable line), by elimination. 2 more changed by mtg.9; 9 differ
  from GT on every pre-merge build tested, so their base moved upstream after those builds.
- Smoke is ready to accept. Accept it together with regression.

### Rebased onto c4700e7518 (2027-01-01 10:50 UTC)

Upstream landed play changes (scry twins, several reviewed cast orders) and new GT, so the regression run on the old base was
stopped at 4 rows and both tiers rerun on the new one. Grozoth gi3 (T5 both ways) was attributed first: `MTG_PAY_SPARE_COUNTER`.
- Runner: `build/scratch/claude/tiers37.sh` (build at 2 jobs, Cipher + Shrines unit tests, smoke, regression). Status:
  `tiers37.status`; logs `build37.log`, `smoke37.log`, `regression37.log`. Rerun it after a restart; finished stages are skipped.
- Old-base smoke results, for telling new changes from known ones: `build/scratch/claude/audit1/`. Pre-rebase tag `shrines-int-prerebase2`.
- Next: audit what differs from `audit1`, accept both tiers, `test/check_gt_logs.py`, `verify_deck.py` for Shrines, push queue.

### Rebased again onto 6467931b9a (2027-01-01 12:40 UTC)

Upstream ported the USER's Panglacial buckets from this work unchanged (d9d06dd2fa) and accepted its GT, so Panglacial rows should no longer
move. The merge had duplicated their declarations in `DecisionProviders.h` and `HeuristicArm.h`; removed.
- Runner is now `build/scratch/claude/tiers38.sh` (`tiers38.status`, `*38.log`), replacing tiers37. Audit with
  `python3 build/scratch/claude/bis/audit2.py <tier> <out.json>` (known = same play as `audit1/`).
- 13:02 UTC: build OK. This session is head of the push queue and HOLDS it until landed (USER 2027-01-01: "I would rather block the queue if we
  have to over spinning uselessly"). `push_queue.py keepalive --pid` runs beside tiers38; if the chain stops, renew by hand within 45 min.
- Binary for tracing this base: `build/scratch/claude/mtg.int6`; replay script `bis/arm6.sh`.
- Smoke started 13:16 UTC, nothing reused; another session has waited behind us in the queue since 14:06.
- `buyback2hg_smoke_d5_s1001`, no win before or after: gi16 equals GT with both payment rules at 0. gi7 is NOT traced: it differs from GT with all
  16 non-Shrines switches off. mtg.9 and mtg.10 both play it as the GT before f3844bdbf5 (the reviewed cast orders), so it is an unswitched
  change of ours that shows only with those orders.
- Plan: after smoke, regression on the changed decks plus Shrines before landing, the remaining decks right after.

### Smoke accepted 16:20 UTC; scoped regression running

- Smoke: 321 equal, 32 changed, 4 new. 505 of 514 changed games equal the audited old-base result; of the other 9, 2 equal GT with the payment rules
  off and 7 (buyback gi7 in 3 rows, 2 buyback d0, 2 beasts d0) are untraced with the same win turn. No new slower game.
- Two sessions wait behind us, so the full regression was stopped within a minute and replaced by `build/scratch/claude/tiers39.sh`
  (status `tiers39.status`, log `regression39.log`): the decks in `sel.txt`, 18% of the tier's work. NOT run before landing: the decks in `rest.txt`.
- Before the rest run: move `test/logs/regression/wins/hinata_regression_d{3,5}_s30001.abandoned` aside (old markers, 2026-12-31) so those rows are played.
- After landing: rest of regression, `verify_deck.py` in full, Shrines overnight entry rows, then the Panglacial Ramp mulligan profile.

### NOT landable: EDF depth-0 cost (found 2027-01-01 19:45 UTC). Queue released (requeued at the back)

- `edf_regression_d0_s2002`: gi775 did not finish in 1.5 h; gi601 25 min, gi938 22 min, gi941 8 min. Builds up to 2026-12-20 play gi775 in 1.5 s;
  later upstream builds take 55 s (2026-12-27 build), ours over 1.5 h: nearly all of it is ours.
- OUR part: c05e805bc6 (each land Aura on the payment walk's scratch board gets its own number). Same play, 2.3-4x the CPU: gi971 11.4 s on mtg.9,
  39.8 s on mtg.10. The walks now reach the line backtracker (pass 2): 4,062 -> 20,911 second passes, 20,733 -> 396,932 nodes. 3,460 restarts, of
  which 3,445 drop again at a later cast. No switch avoids it. The fix itself is right (two Wild Growths + Sanctum of All was unpayable without it).
- Wanted: the same verdicts for less work. Repro: `build/scratch/claude/bis/em971.json` (35 s), `em24.json`, `em411.json`.
- Scoped regression otherwise finished (105 of 106 rows). One slower searched game: gods d5 s2002 gi46 T6 -> T7 (both formats); equals GT with both
  payment rules at 0; d8 b0 recovery replay running. Results kept as the next audit baseline in `audit1/{smoke,regression}_wins`.
- `verify_deck.py` Shrines: viewer, mismatch and play-invariant gates all pass.

### The EDF fix, in progress (2027-01-01 20:30 UTC)

- v2 (built, tested; saved as `build/scratch/claude/TurnSolver.v2.cpp`): `AuraLineProvablyShort` handles hybrid pips and land untappers. It refuses
  600-1,000 lines a game with 0 verify mismatches, but is only 3-7% faster.
- v3 (being built by `build/scratch/claude/b40.sh`, binary `mtg.int7`): when a walk fails on payment, the same proof is asked about that exact cast
  order; if the order is provably unpayable, the second pass (the line backtracker) is skipped. Off: `MTG_AURA_LINE_BOUND=0`. Check:
  `MTG_AURA_LINE_BOUND_VERIFY=1` (must print VERIFY_MISMATCH=0).
- Accept v3 only if: `bis/ab.sh` shows the same play as mtg.int6 at near mtg.9's time; gi775 takes about a minute; all Shrines and Cipher unit tests pass.
- Then: commit, take our queue turn, rebase, build, smoke, scoped regression (`sel.txt` decks), audit, accept, land, watch Windows CI.

### v3 works; rebased onto 533d16c726, tiers rerunning (2027-01-01 21:12 UTC)

- First v3 run had 91 wrong skips: the filter-aware walk pays the land Auras first, and the proof was given the plain cast order. Fixed, with a test on
  both walks. Now 0 wrong skips in ~23,700, play identical, about 1.5x faster than mtg.int6 on gi971 and gi411, still 1.15-1.75x mtg.9.
- This session holds the push-queue lease. Runner: `build/scratch/claude/tiers40.sh` (`tiers40.status`; logs `build40t.log`, `smoke40.log`,
  `regression40.log`): build, Cipher + Shrines unit tests, full smoke, regression on the `sel.txt` decks. Binary `mtg.int8`.
- The earlier smoke acceptance was dropped in the rebase (GT = upstream's); smoke must be accepted again. Audit with `bis/audit2.py` against `audit1/`.
- Landing needs gi775 (`edf_regression_d0_s2002`) to finish in reasonable time and the Gods gi46 d8 b0 replay to win on T6.
- tiers40 was STOPPED at 21:14 UTC: gi775 still ran over 40 min with that build. The proof gave no answer on lines with five or more land Auras and on
  lines that also activate a creature (Displacer, Essence Depleter): 20,142 of 24,591 second passes were left on gi24. Both are now handled
  (build running; `b40.sh`, then `bis/ab.sh`, then gi775 by `bis/t775.sh`). Relaunch `tiers40.sh` once gi775 is fine.

### EDF fixed; tiers40 running on the final code (2027-01-01 23:57 UTC)

- The numbering fix now applies only to lines with at most two new land Auras (`NumberWalkAura`); longer lines are as before our work (gap and remedy:
  `land-aura-lines-of-three.md`). With it gi775 54 s, gi601 56 s, gi938 46 s, gi941 51 s, all playing as mtg.9 does. 0 wrong skips.
- Gods gi46 T6 -> T7: no d8 b0 recovery, and that is not ours: d4 and d5 b0 find no win on the 2026-12-27 build either, d3 b0 wins on T5 everywhere
  (`gods-unbudgeted-misses-win.md`). Say so in the accept note.
- Running: `tiers40.sh` (see above), this session holding the lease. Then: audit, accept both tiers, `check_gt_logs.py`, land, watch Windows CI.

### Both tiers accepted; landing (2027-01-02 05:10 UTC)
- Full smoke (357 rows: 30 changed, 4 new) and regression on the 25 affected suite keys (106 rows: 36 changed, 10 new) on HEAD:src
  `75c21d2311`. 487 scenarios pass; 1,176 references, 0 drift.
- Every changed game not already explained was replayed: 14 smoke + 97 regression games equal GT with
  `MTG_PAY_AURA_WASTE=0 MTG_PAY_SPARE_COUNTER=0`; 12 edf d0 s2002 games come from the two-land-Aura payment fix (11 equal GT on the
  build just before it, 0 just after). No slower searched game beyond the known ones (gods d5 s2002 gi46 std + 2hg, wildpair2hg gi15,
  alchemist2hg gi2).
- **Not run before landing:** regression on the other suite decks (`build/scratch/claude/rest.txt`; Gods and Coin Flip are
  leaving the suite, USER 2027-01-02). Then the Shrines overnight entry rows and `verify_deck.py`.
- After that: Coin Flip speed (`origin/wip/coinflip-gods-speed-20270102-claude`, Coin Flip only), Panglacial Ramp keep table and value
  leaf, Modern Auras keep table.
- Found on the way: `extra-turns-slowdown-2027-01-02.md`.
