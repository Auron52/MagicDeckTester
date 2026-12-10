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
  slowest games `logs/batch/heartbeat.txt`; progress `bash scripts/valueleaf.sh status "decks/Storage Lands"`.
* Queue frozen at commit 6f493b95e, `HEAD:src` b4e115767 (freeze.src in the queue dir).
* Wait on it by PID: `while kill -0 724011 2>/dev/null; do sleep 60; done` (Claude's waiter and status cron were
  stopped at handoff; arm your own).

**Where it is (08:30 UTC 12-10):** phase A (K=3 unbounded searched labels), 2,299/2,500 games, ~100 games/h, 12/12
workers busy, 6 GB free. 30 games abandoned at the 14,400 s wall cap; 38 games >= 2 h (3 still running).
**ETA:** phase A ends ~11:00-14:00 UTC (the last stragglers may run up to the 4 h cap). Phases C0..E.8 took ~4.5 h
after phase A for Clerics on this box (logs/vlq_clerics/driver.log), so the run should COMPLETE ~16:00-19:00 UTC
12-10 (8-11 AM PST). Storage Lands may be slower in E.7.

**Phase-A slow bar:** valueleaf.sh fails phase A out when >= 2% of the 2,500 queued games (50) ran >= 7,200 s.
Projection ~44, so it should pass. If it FAILS OUT: per the USER ruling in section 3 this box's bar should be 2x
(>= 4 h). Recount the slow games against 14,400 s (`grep SLOW-GAME logs/vlq_storage_lands/rows.slow.txt`); if that
is under 2%, accept the banked rows with `MTG_BUILD_JOBS=4 bash scripts/valueleaf.sh finish "decks/Storage Lands"`
and tell the USER you did so and why.

## 2. On DONE (read `.claude/skills/value-leaf.md`, "Phase E.5" / "Installing is adoption")

1. Read `logs/vlq_storage_lands/DECISIONS.txt` and the COMPLETE block of the driver log. Report to the USER whether
   the leaf was ADOPTED (installed as `decks/Storage Lands/Storage Lands.value.json`, uncommitted) or STAGED (a
   dearer-but-better leaf is a TRADE for the USER to decide; a worse one is just not adopted). Also report E.6/E.7/E.8
   outcomes (play setting moves, escalation-skip allowance, sparse ladder).
2. If adopted (or E.6/E.7 changed the sidecar/profile): GT for the deck's smoke + regression keys moves. Run
   `bash test/regression.sh --deck=storagelands,storagelands2hg` and `bash test/regression.sh --smoke
   --deck=storagelands,storagelands2hg` (under the heavy lock, one at a time), inspect, then accept with
   `--accept` on the same command lines, then `python3 test/check_gt_logs.py`. Back up `test/regression_gt.txt` and
   `test/gt_logs/` first (`logs/storage-lands/gt_backup/` holds the pre-keep-table copy; make a new one).
   Commit the sidecar (and any profile/allowance change) + GT keys + `test/job_cost.tsv` together.

## 3. Owed after the value leaf, in order

**(a) USER-approved storagelands overnight FULL-set resize.** USER 2026-12-09: *"yes, I suppose we should do that when
we are done with the value-leaf."* Deck-scoped only (not the periodic overnight). Procedure from
`.claude/skills/regression-testing.md`, "Sizing a deck's overnight rows":
1. In `test/regression_cases.sh` (overnight block, ~line 1706) change storagelands to the FULL set: d5 rows 4x**425**
   b20 (seeds 4004/5005/6006/7007; currently 300), d3 4004 **125** b10 (currently 25), d0 rows unchanged. Update the
   comment above them (ENTRY -> FULL, date, USER quote).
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

**(c) Land** everything through `scripts/push_queue.py` (CLAUDE.md "PUSH TO THE SHARED BRANCH"): join, keep working,
at your turn rebase (never merge), `check_references_safe.py`, `landing_scope.py` -> scoped smoke under
`push_queue.py hold`, `land`, then watch CI in the background. Slow box: join at most once per 4 h (last land was
60faad9b2 at 11:54 UTC 12-09), lease <= 2 h, Release only (`MTG_PGO=0`). Local commits waiting to land (all on
`phase-1-2-deck-analyzer`): 3baf96b8e, **6f493b95e** (regression.sh --deck overnight builds mtg-regression-test only,
USER: *"it doesn't make sense to me that a deck-specific overnight update has to run all of the tests"*), 19149a238,
6fffeac62, facd1a4e0, c9d9c0e87, and this handoff. Batch them with (a)/(b) into one landing.

## 4. Then: the new deck

The USER wants Codex on a new deck after the value leaf finishes. Until DONE, do only work that runs no build and no
batch (research, card data reading) -- the box has ~6 GB free and a -j4 build needs ~4.5 GB. Follow
`.claude/skills/analyze-deck.md`; the deck must enter `test/regression_cases.sh` (3x Hinata cost rule) before any
mulligan profile or value leaf; generation order is profile -> mulligan -> value leaf, strictly serial.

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
