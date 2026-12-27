# Bucket-bottoming confound work: handoff

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/bucket-bottom-20261227`, branch `wip/bucket-bottom-20261227`
(pushed). Design doc: `docs/design/bucket-bottoming-test-lever.md` (sections "Confounded reading" onward).

## USER quotes (verbatim)
- 2026-12-27: "We should be checking whether the games that are worse in our bottoming are because of clairvoyance by
  confounding them. If the bottoming still wins then we should analyze them using inference to see if there is anything off."
- 2026-12-27: "And, to be clear, it doesn't need to be 100% as good as the lookahead even after confounding, but it would be
  preferable if it were at least close if this is to be the default going forward."
  (So the verdict number is A_c vs C_c, i.e. confounded shipped vs confounded bucket, with its se.)
- Earlier: "How much effort are we saving by skipping lookahead bottoming and how negative is that in terms of quality? We may
  be okay with some losses on bottoming quality if it does indeed speed things up, but it is important to avoid heavy losses
  because they make the play way too different from the eventual result with the mulligan profile."
- The Cantrips buckets (`cantripsbuckets`, src/ai/DecisionProviders.cpp ~89678) are USER-owned: propose amendments with
  evidence, never change the policy.

## Done (commits)
- 80cc287a3: `MTG_CONFOUND_BOTTOM3` heurarm slot (per-job mode 3; unset = env, byte-identical) + manifest `confound_salt`
  (>0 re-keys the confound; with force_mulligan = blind-EV probe). Refusals: slot beside env MTG_CONFOUND_BOTTOM; salt without
  confound. Unit test in test/unit/test_bottom_via_discard.cpp (all 4 routes + salt). 5 cases / 542 assertions pass.
  Byte identity verified (unset and false == d23e6d021 baseline digest 082e3888aa40659f, per-game wins identical).
- Docs commits after it: method, re-read table, verification (HEAD a18d075c9 at the time of writing, plus later doc commits).
- Task 2 confounded re-read DONE: build/scratch/bucket-bottom/confound/reread/ (table in the design doc). Losers lose the
  shipped advantage under confound; shipped still beats bucket on gi 2, 14, 17 (one draw each).
- Wild Pair combined branch `wip/bucket-bottom-wildpair-20261227` (LOCAL ONLY, not pushed: brief allows pushing only
  wip/bucket-bottom-20261227), worktree `.claude/worktrees/bucket-bottom-wildpair`: my 4 commits cherry-picked onto
  wip/wildpair-20261225-claude 374b6af0c (HeuristicArm.h / CMake list conflicts resolved: kept HEAD slots, added only the
  BOTTOM_* / CONFOUND_BOTTOM3 slots) + f6823d63e opt-in. Built; binary frozen at build/scratch/bucket-bottom/wildpair/mtg.wp.

## Running jobs (as of 2026-12-27T16:55Z)
- **Cantrips sized A/B: DONE 16:50Z (rc=0)**; final table in the design doc ("Sized A/B ... FINAL"). Text below kept for paths.
- **Cantrips sized A/B** (big, holds claude-box.lock; owner line in build/claude-box.lock.owner): run.sh pid 213854, mtg pid
  213858 (flock pid 169590). Dir build/scratch/bucket-bottom/confound/abig/ (ab.json 224 jobs, ab.out, ab.err, wins/, trace/).
  Started 13:56:57Z; 98/224 jobs done at 15:18Z; heartbeat 32/32 busy. DONE marker abig/DONE ("rc=N <time>").
  Binary build/scratch/bucket-bottom/confound/mtg.new (80cc287a3 src). Seeds BASE 271228000 + 0..319; ONLY mulligan seeds run
  (97/320, same set std and 2HG: prepass/mulls.json). Arms A ship, B blind (seeds < 160 only), C bucket, D rollouts=0; each
  unconfounded (u) and MTG_CONFOUND_BOTTOM3 (c3); std + 2HG (starting_life 30, opponent_heads 2); d5 b20; MTG_PGO=0, RSS cap 12.
  Analyse: `python3 build/scratch/bucket-bottom/confound/analyze_ab.py build/scratch/bucket-bottom/confound/abig build/scratch/bucket-bottom/confound/prepass/mulls.json`
  (population delta = mulligan-game delta x mulligan rate; non-mulligan games are identical in every arm).
- **Wild Pair sized A/B: RUNNING since 16:50:24Z (run.sh pid 254107, holds claude-box.lock)**; was flock waiter pid 217596 on claude-box.lock, starts when the Cantrips batch releases it (flock is not
  FIFO; another session's big job may get in first). Dir build/scratch/bucket-bottom/wildpair/abig/ (464 jobs; 98/600 mulligan
  seeds per format, BASE 271229000; all four arms on all seeds). STARTED / DONE markers there. Binary wildpair/mtg.wp.
  Analyse: `python3 build/scratch/bucket-bottom/wildpair/analyze_ab_wp.py build/scratch/bucket-bottom/wildpair/abig build/scratch/bucket-bottom/wildpair/prepass/mulls.json`
- Both were launched as run_in_background tasks of the session that ran this agent. If they are gone, relaunch with
  `flock /workspaces/MagicDeckTester/build/claude-box.lock bash <dir>/run.sh` (run.sh writes the owner line); the Cantrips one
  overwrites ab.out, so move a partial run aside first (or add `--resume` with --game-log-dir).

## Measurements so far
- Task 2 re-read and Task 4 probe: DONE, in the design doc (probe: gi 15 real defect -0.37+-0.13; gi 2 -0.30+-0.16 and gi 17
  -0.17+-0.08 probable defects; gi 14 and 23 bucket right). Amendment proposals A (keep Bolt while no threat is kept),
  B (pre-game affordability against the kept lands), C (mana quota scaled to kept-hand size) are in the doc for the USER.
- Cantrips A/B INTERIM at 98/224 jobs (about 1/3 of mulligan games; do not quote as final). Per mulligan game, d vs A (se):
  std u: B +0.27 (0.19), C +0.18 (0.11), D +0.18 (0.09); std c3: B -0.05 (0.17), C -0.06 (0.11), D -0.09 (0.05).
  2HG u: B +0.27 (0.19), C +0.27 (0.12), D +0.09 (0.09); 2HG c3: B -0.05 (0.22), C -0.03 (0.13), D -0.06 (0.16).
  Wall per mulligan game: A ~320-370 s, B ~375-400 s, C 11-30 s, D 22-28 s (32 threads, contended).
  So far: the whole unconfounded shipped lead is clairvoyance; under the confound bucket is level with shipped.

## Remaining, in order
1. DONE (Cantrips final report in the doc).
2. Inference on every game where A_c beats C_c (traces abig/trace/bba_*_A_c3_gi*.json vs *_C_c3_*): hand, both bottoms, outcome.
   Count how often each mechanism (A: Bolt shed with no threat kept; B: pre-game affordability; C: 3-land quota in a 5-card
   keep) appears. For any new recurring pattern run a probe: `gen_probe.py` spec (K 20-50, force_mulligan + confound_salt),
   in the lane (`scripts/box_lane.sh --slots 2 --cap-gb 4`), binary mtg.new.
3. DONE: Wild Pair final table in the doc (A_c vs C_c std -0.002+-0.009, 2HG -0.008+-0.009 per game). Inference on its A_c>C_c games still optional (the provider is on wip/wildpair-20261225-claude; the combined branch here
   is local only).
4. Final message: the numbers above, the verdict list, and the USER questions: amendments A-C (USER-owned buckets).
