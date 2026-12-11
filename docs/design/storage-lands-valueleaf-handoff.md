# Storage Lands value leaf -> handoff to Codex (2026-12-10 ~08:45 UTC)

Handed off by Claude session 77537465 at the USER's request: *"Let's hand off to Codex. I would like to use more of
its usage right now and get it working on a new deck. As long as this value-leaf is not way off finishing I will let
it do so prior to Codex starting on the new deck."*

Box: the 12-thread / 10 GB laptop (`nproc` 12). One big process at a time; every build is
`MTG_BUILD_JOBS=4 flock build/.heavy.lock ./build.sh ...`; export `MTG_BUILD_JOBS=4` for any generator. Never
`timeout`, never `pgrep -f`/`pkill -f`. **Leave `.vscode/settings.json` alone** (locally modified, never commit it).

## 1. What is running (do not kill it; it is a USER-requested run)

`logs/storage-lands/valueleaf_chain.sh`, **pid 724011** (`logs/storage-lands/valueleaf.pid`), started 2026-12-09 11:54 UTC:
PGO pre-build (done, rc=0 13:01) then `bash scripts/valueleaf.sh run "decks/Storage Lands"`.

* Status markers: `logs/storage-lands/valueleaf.status` (`valueleaf rc=` then `DONE` when the chain ends).
* Driver log: `logs/vlq_storage_lands/driver.log`; phase-A batch log `logs/vlq_storage_lands/rows.batch.log`;
  phase-A slowest games `logs/batch/heartbeat.txt` (stale once phase A ends); phase-C activity
  `logs/vlq_storage_lands/matrix.log` and `logs/vlq_storage_lands/slow_games.log`; progress
  `bash scripts/valueleaf.sh status "decks/Storage Lands"`.
* Queue frozen at commit 6f493b95e, `HEAD:src` b4e115767 (freeze.src in the queue dir).
* Wait on it by PID: `while kill -0 724011 2>/dev/null; do sleep 60; done` (Claude's waiter and status cron were
  stopped at handoff; arm your own).

**Where it is (08:30 UTC 12-10):** phase A (K=3 unbounded searched labels), 2,299/2,500 games, ~100 games/h, 12/12
workers busy, 6 GB free. 30 games abandoned at the 14,400 s wall cap; 38 games >= 2 h (3 still running).
**Original ETA (superseded by the observation below):** phase A ends ~11:00-14:00 UTC (the last stragglers may run up to the 4 h cap). Phases C0..E.8 took ~4.5 h
after phase A for Clerics on this box (logs/vlq_clerics/driver.log), so the run should COMPLETE ~16:00-19:00 UTC
12-10 (8-11 AM PST). Storage Lands may be slower in E.7.

**Codex observation 2026-12-10 15:09 UTC:** phase A passed its slow-game gate (45/2,500 at or above 7,200 s,
1.8%) and banked 16,077 rows; 15,237 unique Storage Lands rows trained the leaf. C0 kept the 1-ply leaf at
H3/H4/H5 (`K=none`). Phase C is live in PID 939528 under the same chain PID 724011: its manifest targets 832
chunks / 20,800 games, and the log has completed 150 chunks / 3,737 games. Eleven workers are using CPU and
win logs continue to appear; the earlier completion estimate is not a reliable ETA for this larger matrix.
Both phase-A and phase-C manifests name `Storage Lands.profile.json` and have no exhaustive-profile override;
`BatchRunner.cpp` auto-attaches the existing exhaustive keep sidecar, the live process has no
`MTG_EXHAUSTIVE_*` override, and that sidecar has `bottoming_enabled: true`.

**Codex status 2026-12-10 15:57 UTC:** `bash scripts/valueleaf.sh status "decks/Storage Lands"` reports
5,671/20,800 phase-C games (27%), no condemned cells, and approximately 73 core-hours remaining (~6.1 h at
12 fully busy cores). This is the driver's current projection, not a completion deadline; phase C and
the later E phases still have to finish. The batch PID remains 939528.

**Codex status 2026-12-10 21:05 UTC:** phase C completed all 832 chunks and recorded 20,566 played games
across all 52 cells, with no intractable cells. The final skip list has 18 distinct seed/index pairs. Phase C.5
reported **CLEAN**: union-filtering abandoned games did not change any verdict. Phase D wrote the staged value
metadata with `trust=UNSET` and crossover table `1->1 2->1 3->1 4->1 5->2 6->3 7->4 8->6`.
The outer chain PID 724011 is still live and advanced to E0 emulated-ladder calibration; no `valueleaf rc=` or
`DONE` marker exists yet. The matrix batch PID 939528 has exited normally.
E0 subsequently calibrated `emul_r=[232.53, 94.26, 55.41, 887.28]`; the chain entered phase E's 40-job,
40,000-game A/B and shape/trust batch at 21:06 UTC. That batch is live under PID 1035163. Do not treat the
phase-D staged metadata as an adoption decision; wait for the phase-E decision report.

**Codex status 2026-12-10 23:58 UTC:** Phase E finished all 40,000 games. Across 8,000 paired games, the
staged leaf improved average win turn from 6.24087 to 6.23038 (delta -0.01050, paired t -3.38), but used
1.380x the live work units, so E.5 left it staged as a cost/quality trade for the user. The emulated-ladder
arm improved by -0.01825 turns at 1.256x units (8/8 seed blocks better); leafless escalation improved by
-0.01125 at 1.243x units; leafless single-pass by -0.01213 at 1.487x units. All were dearer than live,
so none met the automatic adoption rule. E.7 play settings and E.6 escalation skip were skipped because
no leaf was installed. E.8 sparse-ladder comparison started at 23:58 UTC (16 jobs, 8,000 games) under the
same live chain; await its result and the outer `valueleaf rc=` / `DONE` markers before starting builds.

**Codex status 2026-12-11 00:20 UTC:** The full chain exited `rc=0` and wrote `DONE` and the driver
`COMPLETE` block. E.8 did not adopt sparse: over 4,000 paired games it saved work (0.9606x units)
but lost four net win turns, with six slower games. Depth-8 recovery was skipped because the net
quality gate had already failed; the original report incorrectly called the six games "unrecovered".
Its repro IDs are in `logs/vlq_storage_lands/sparse/report.txt`; root-cause investigation remains. No value sidecar was
installed. The user has been asked which of the dearer-but-better phase-E arms, if any, to adopt.
The approved overnight FULL-set baseline is now running with the seven `*.keepmodel.exhaustive.*`
artifacts saved in `logs/storage-lands/overnight_fullset_20261211/backup` and moved to its `aside`
directory. Both machine-scaling preparation commits have been cherry-picked into root (`1a5767ec6`,
`a6f47993d`); a 32-core reference measurement and local comparison are still needed.

**Codex check 2026-12-10 ~22:00 UTC:** The phase-E manifest supplies a `Storage Lands.profile.json` path for
each arm. `make_variant_deck` links the adopted `.keepmodel.exhaustive.profile.json.gz` into every variant
directory, and the batch process has no `MTG_EXHAUSTIVE_PROFILE` override. `BatchRunner` calls
`AttachExhaustiveSidecar` on each profile load, and the gzip sidecar contains an `exhaustive_keep` table. Thus
phase E is configured to use the adopted exhaustive mulligan profile in every arm. This checks the loader
path and files, not an individual game's hidden keep decision. The user chose to wait for the *entire*
Storage value-leaf chain before any Creatureless Burn build or unit test; static review may continue.

**Phase-A slow bar (passed):** valueleaf.sh fails phase A out when >= 2% of the 2,500 queued games (50) ran >=
7,200 s. The final count was 45 (1.8%), so the normal `run` chain advanced to C0 and C without `finish`.

## 2. On DONE (read `.claude/skills/value-leaf.md`, "Phase E.5" / "Installing is adoption")

1. Read `logs/vlq_storage_lands/DECISIONS.txt` and the COMPLETE block of the driver log. Report to the USER whether
   the leaf was ADOPTED (installed as `decks/Storage Lands/Storage Lands.value.json`, uncommitted) or STAGED (a
   dearer-but-better leaf is a TRADE for the USER to decide; a worse one is just not adopted). Also report E.6/E.7/E.8
   outcomes (play setting moves, escalation-skip allowance, sparse ladder).
2. If adopted (or E.6/E.7 changed the sidecar/profile): GT for the deck's smoke + regression keys moves. Run
   `bash test/regression.sh --deck=storagelands,storagelands2hg` and `bash test/regression.sh --smoke
   --deck=storagelands,storagelands2hg` (under the heavy lock, one at a time), inspect, then accept with
   `--accept` on the same command lines, then `python3 test/check_gt_logs.py`. The pre-value-leaf backup of
   `test/regression_gt.txt` and `test/gt_logs/` is at `logs/storage-lands/gt_before_valueleaf_20261210/`;
   `cmp` and full `diff -qr` passed. `logs/storage-lands/gt_backup/` holds the older pre-keep-table copy.
   Commit the sidecar (and any profile/allowance change) + GT keys + `test/job_cost.tsv` together.

## 3. Owed after the value leaf, in order

**(a) USER-approved storagelands overnight FULL-set resize.** USER 2026-12-09: *"yes, I suppose we should do that when
we are done with the value-leaf."* Deck-scoped only (not the periodic overnight). Procedure from
`.claude/skills/regression-testing.md`, "Sizing a deck's overnight rows":
1. `test/regression_cases.sh` now has the approved FULL set: d5 rows 4x**425** b20 (seeds
   4004/5005/6006/7007), d3 4004 **125** b10, and unchanged d0 rows. Its comment records the date and USER quote.
   Syntax and whitespace checks passed; the baseline and artifact runs still await the value-leaf exit.
2. Move the keep table (`decks/Storage Lands/*.keepmodel.exhaustive.*`, both .gz and uncompressed) AND the value
   sidecar aside (copy to `logs/storage-lands/` first; never delete), so play is as before adoption. Run
   `bash test/regression.sh --overnight --deck=storagelands,storagelands2hg`, inspect, `--accept` it.
3. Restore the artifacts exactly (cmp them), re-run the same command, run
   `python3 test/keep_adoption_attribution.py overnight storagelands` (0 unexplained required), `--accept`, then
   `python3 test/check_gt_logs.py`. Commit rows + GT.
   Cost: with local commit 6f493b95e a `--deck` overnight run builds only `mtg-regression-test` (not the full
   mtg-test), so each run is ~30-45 min on this box.

**(b) Machine-scaled phase-A wall cap + slow bar in `scripts/valueleaf.sh`** (do NOT edit that script while the
value-leaf run is alive: bash reads scripts incrementally). USER rulings 2026-12-10, verbatim:
* *"Realistically this machine should possibly use a different wall-clock limit for games, since it is so much slower."*
* *"I think we could potentially scale it less than the full difference, but it should be scaled somewhat either way,
  especially if this is causing us to fail anything."*
* *"It doesn't have to be the square root. Maybe just something like double it on this machine to minimize the
  differences, but we don't need to eliminate them entirely."*
* *"The other machines in the fleet should be about even per core I believe, but I haven't measured it."*

Design agreed: measure a per-box speed factor F (short fixed benchmark with all cores loaded vs a stored figure from
the 32-core reference box, cached per machine under `build/`); scale BOTH `ROWS_WALL_SEC` (14,400) and the slow bar
(half the cap) by `min(F, 2)`, treating F < 1.25 as 1 so noise cannot move the caps on even boxes; log the measured F.
On this box (~3.3x slower per worker per the overnight tier) that gives cap 8 h, bar 4 h. The 4 h cap rationale is in
the comment block above `ROWS_WALL_SEC` in valueleaf.sh; update it. The reference figure needs a run on the 32-core
box -- if none can be obtained, say so to the USER rather than inventing one. Storage Lands' 30 capped games ran at a
healthy 7.5-12.3K units/s when cut: huge games, not the stalled-walk pathology (an engine-speed lead for later:
`--seed 900003 --game-index 3 --games 1` is one repro).

**Codex progress 2026-12-10:** `scripts/valueleaf_machine_bench.py` is prepared as the fixed all-core phase-A benchmark. It runs 128 one-game Burn label jobs with K=3, uses the exact Git-tracked `decks/Burn` path for case-sensitive hosts, records aggregate units per worker-second and a row hash, and caches under `build/`. Its `--reference` comparison requires 32 active reference workers, rejects different source/input/work hashes, and reports F, the agreed 1.25 threshold / 2x cap, and the resulting `rows_wall_sec` and half-cap `rows_slow_bar_sec`. Syntax and synthetic 1.10x/1.50x/3.30x comparison checks pass; the benchmark itself has not run because Storage Lands still owns the machine. The 32-core reference result is still required; do not infer it from the overnight ratio. `scripts/valueleaf.sh` remains untouched while the live chain reads it.

The policy wiring is prepared on isolated branch `wip/storage-scale-prep` at `df13ad301` plus `c875888a7` (only `scripts/valueleaf.sh` and the benchmark script). Its phase-A path benchmarks only when rows are missing and a tracked `scripts/valueleaf_machine_reference.json` is present, logs measured F and the resulting cap/half-cap slow bar, preserves an explicit `ROWS_WALL_SEC`, and logs an unscaled 14,400 s baseline when no reference exists. A validated same-source reference/local ratio is cached at `logs/valueleaf_machine_calibration.json` and reused on the same host and worker count after later source commits; changing the reference invalidates that cache. `bash -n`, Python syntax, staged-diff, and synthetic 3.3x cap/reuse checks pass. Cherry-pick both commits only after the live chain exits, then add the real reference result and run the local comparison; this prepared code alone does not satisfy the measured scaling gate.
The old untracked root benchmark copy was moved to `logs/storage-lands/valueleaf_machine_bench.prepick.py` so the
branch's tracked benchmark file can be cherry-picked without an untracked-file collision. The live value-leaf chain
does not invoke that benchmark path in its current root script.

On the idle 32-core reference box, use the same source tree and committed Burn inputs, ensure its PGO binary is current,
then run `python3 scripts/valueleaf_machine_bench.py --force`. Transfer the resulting
`build/valueleaf_machine_bench.json` to this box as `logs/storage-lands/phase-a-bench-reference.json`. Once Storage's
chain releases this box, run `python3 scripts/valueleaf_machine_bench.py --reference logs/storage-lands/phase-a-bench-reference.json`;
the script verifies the matching work before reporting the factor. After validation, copy that reference result to
`scripts/valueleaf_machine_reference.json` and track it with the policy commit so future boxes read the same reference.

**(c) Land** everything through `scripts/push_queue.py` (CLAUDE.md "PUSH TO THE SHARED BRANCH"): join, keep working,
at your turn rebase (never merge), `check_references_safe.py`, `landing_scope.py` -> scoped smoke under
`push_queue.py hold`, `land`, then watch CI in the background. The current `CLAUDE.md` queue rule replaces the old
four-hour interval: join once when the integrated batch is ready, keep working until the lease opens, and keep the
lease <= 2 h. Use Release only (`MTG_PGO=0`). Local commits waiting to land (all on
`phase-1-2-deck-analyzer`): 3baf96b8e, **6f493b95e** (regression.sh --deck overnight builds mtg-regression-test only,
USER: *"it doesn't make sense to me that a deck-specific overnight update has to run all of the tests"*), 19149a238,
6fffeac62, facd1a4e0, c9d9c0e87, and this handoff. Batch them with (a)/(b) into one landing.

## 4. Then: the new deck

The USER wants Codex on a new deck after the value leaf finishes and explicitly authorized inference-heavy Burn
work and code edits while the leaf runs. Until DONE, do no build and no batch -- the box has ~6 GB free and a -j4
build needs ~4.5 GB. Follow
`.claude/skills/analyze-deck.md`; the deck must enter `test/regression_cases.sh` (3x Hinata cost rule) before any
mulligan profile or value leaf; generation order is profile -> mulligan -> value leaf, strictly serial.
Creatureless Burn work is committed in isolated worktree `.claude/worktrees/creatureless-burn`; its root checkout
decklist and older untracked ledger were preserved at `logs/creatureless-burn/prepick/` to clear cherry-pick paths.
The preserved decklist is byte-identical to the worktree's committed copy.

## 5. Other context

* Earlier USER rulings on Storage Lands play (kept for reference): *"I would not waste storage land mana on it in most
  cases. But yes, a land that we can afford to tap."*; *"Tinder Farm should be prioritized over 1-mana lands unless we
  don't have enough land drops my the penultimate turn. ... Also note that Burgeoning should go before Exploration."*;
  *"Late from board state should primarily imply total mana availability vs required to cast our Crackle/Emrakul. If we
  have a number of turns to go it might be worth keeping things that take more time to develop."*; *"For Worldfire I
  would be tempted to just prune that, but keeping extra counters is better than using all of them on a turn where we
  cannot go off."*; *"Hollow Trees and Rushwood Grove should merge and so should Mercadian Bazaar and Dwarven Hold."*
* Full history: `docs/design/clerics-analysis-checkpoint.md` (Storage Lands sections at the end) and
  `docs/design/analysis-Storage Lands.md`.
* No open USER questions at handoff.
