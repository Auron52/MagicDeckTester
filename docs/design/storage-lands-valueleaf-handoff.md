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
The approved overnight FULL-set baseline was then running with the seven `*.keepmodel.exhaustive.*`
artifacts saved in `logs/storage-lands/overnight_fullset_20261211/backup` and moved to its `aside`
directory. Both machine-scaling preparation commits have been cherry-picked into root (`1a5767ec6`,
`a6f47993d`); a 32-core reference measurement and local comparison are still needed.

**Codex status 2026-12-11 ~02:00 UTC:** The no-table FULL-set overnight baseline finished all 11 jobs / 9,827
games and was accepted with a recorded no-table attribution note. All seven exhaustive artifacts were restored
from `aside` and compared byte-for-byte to `backup`; the current GT therefore temporarily describes the no-table
arm until the table-on FULL-set run is accepted. The original sparse stage's six one-turn losses replayed exactly
with the adopted table. Its second, disjoint 8-seed x 500-game comparison at seeds 25,705,000..25,775,000 gave
**2 earlier / 0 later** (net -2), 0.9565x units; the original +4 net loss did not reproduce on these seeds.
Turning off sparse aspiration (`_xab`) recovered all six original losses, but used 0.9953x units on the fresh set
and produced no turn moves. Decision traces locate the failure in bounded pass 1's cache-cheap cost: the default
cache price can refuse pass 2, and the subsequent growth ratio can divide pass 2's cost by pass 1's raw 3-5
units and refuse pass 3. A gated `_pbc` correction in `src/ai/TurnSolver.cpp` recovered all six original losses
in focused Release replays. Its full original-plus-fresh 8,000-game validation is running under the heavy lock
(`logs/vlq_storage_lands/sparse/pbc_validation/`); no sparse sidecar has been installed. The two 500-game Release
ladder controls matched the archived PGO results exactly in digests and units. The table-on overnight run, machine
benchmark/reference, and Burn build remain pending.

**Codex sparse verdict 2026-12-11 ~02:40 UTC:** The `_pbc` corrected arm completed both 4,000-game sets. Against
the bare ladder, original seeds gave 8 earlier / 1 later, net -7 turns at **1.00618x units**; independent fresh
seeds gave 7 earlier / 0 later, net -7 at **1.00339x units**. It recovered the original six slower games but
created a new later game at seed 7,755,000 index 72 (T6 -> T7). Therefore it fails the sparse adoption bar on
both work and the original set's new slower game. Current sparse was 0.96059x units but +4 net turns on original
seeds, and 0.95652x units / -2 net turns on fresh seeds. The original aggregate loss did not reproduce, but its
six individual undersearch cases were deterministic. `_pbc` remains an opt-in diagnostic code path only; no
Storage value sidecar was installed. Depth-8 recovery for those seven cases is queued after a matched Hinata
cost probe. Keep the shipped bare ladder while deciding whether to accept a dearer phase-E alternative.

**Matched Hinata cost probe (2026-12-11):** `logs/storage-lands/hinata_matched_cost/` finished 8 jobs / 800
games: four common 100-game seed blocks, depth 5 / budget 20 / max turn 8, both decks on the same Release
binary with `ignore_play_profile=true` (their adopted mulligan tables and value sidecars still attach). Storage's
staged learned leaf used 29,020.7 units and 5,056.9 CPU-ms per game; Hinata used 52,452.2 units and 16,403.7
CPU-ms. Storage/Hinata = **0.5533x units, 0.3083x CPU** at these matched settings. This answers the user's
speed question more directly than the accepted Hinata suite rows, which use budget 30.

**Depth-8 recovery:** `logs/vlq_storage_lands/sparse/pbc_recovery.log` completed seven one-game replays at
depth 8 / unlimited budget with the suite's 2M-unit backstop. Each of the six original sparse slower games
recovered the ladder win turn, as did `_pbc`'s new seed 7,755,000 index 72 loser; none was abandoned. This
confirms the losses arise from budgeted search-depth choices, not an unreachable win at greater depth.

**Approved overnight FULL-set table-on run:** The second 11-job / 9,827-game batch completed in 9m39s,
against the accepted no-table baseline. Its four 425-game depth-5 rows average **6.233525** win turn and
**21,236.6 units/game**, versus baseline **6.453525** and **79,002.9 units/game**. All eleven row digests
changed with the restored exhaustive profile, including the d3/d5 one-game canaries. The required
`python3 test/keep_adoption_attribution.py overnight storagelands` is now replaying both sides with per-game
traces; its final zero-unexplained verdict is required before accepting the table-on GT. The no-table off
replay has reproduced the s7007 and s4004 depth-5 blocks exactly in digest and units so far.

**Attribution investigation 2026-12-11:** Both full 9,827-game replays reproduced their respective
recorded results, but `keep_adoption_attribution.py` exited 1 with five same-kept-hand play divergences
(s4004 gi55 at d3 and d5; s5005 gi30, 112, 268 at d5). No table-on GT was accepted. All five have
identical mulligan decisions, physical bottomed card, and opening hand. A separate ten-job forced-mulligan
batch with the same five seeds and recorded bottom cards makes table-on and table-off identical in win,
digest, and units. This localizes the divergence to work done by the no-table lookahead bottomer before
real play. An opt-in `MTG_BOTTOM_POST_CLEAR` experiment now clears game-level search caches at that boundary
without resetting work counters; it is unbuilt, and must be tested before any adoption or GT promotion.
The original-seed 4,000-pair `_xab` aspiration-off sparse comparison is running under the heavy lock; its
fresh-seed control was quality-even at 0.9953x units and its focused replays recovered all six original losers.

**Aspiration-off verdict:** The original-seed 8,000-game batch completed (`logs/vlq_storage_lands/sparse/xab_original/`):
against the ordinary ladder, 1 earlier / 0 later over 4,000 pairs, **0.99487x work units**, **0.9860x CPU**,
3,991/4,000 play digests identical. The disjoint fresh set was 0 earlier / 0 later, 0.99531x units; its CPU
measurement was contended. Thus disabling aspiration recovers the six deterministic sparse losses while still
saving about 0.5% of the ladder's work on BOTH held-out sets. The engine now has a per-deck
`value_play.sparse_aspiration=false` setting (default true for the five other shipping sparse decks).
Its shipping path reproduced the `_xab` diagnostic arm.

**Shipping-path and cache checks (2026-12-11):** The new `sparse_aspiration=false` sidecar path
reproduced all seven decisive `_xab` games exactly in win and per-game play digest. The post-mulligan
cache clear, first at `MTG_BOTTOM_POST_CLEAR=1` and then as the default, made all five same-hand
table-on/off attribution pairs identical in win and play digest. The `=0` legacy control reproduced
the five original divergences exactly. Release builds passed. The cache clear is now default-on with
`=0` as a temporary A/B hatch. The fresh 11-job / 9,827-game no-table overnight run under this binary
completed. Its four depth-5 rows had three games one turn later and one one turn earlier than the old
no-table baseline; all three slower games recovered the baseline turn at 4x or 16x budget, and two
found an even faster win. The depth-0 rows were unchanged. The temporary no-table ground truth was
re-accepted with that classification recorded. The table-on replay then matched all eleven rows of
the earlier table-on run exactly in digest and work units. The separate full off/on attribution
under `logs/keep_attr/overnight_storagelands_postclear/` finished with both 9,827-game baselines
reproduced and **zero unexplained differences**: 5,858 changed mulligan counts, 678 changed bottoms
at the same count, six digest-only bottom-order changes, and 3,285 unchanged games. The table-on
overnight GT was accepted and committed at `def429b7b`. Other shipping sparse decks retain their
default aspiration setting.

**User decision, 2026-12-11:** Do not choose the ordinary heuristic ladder for Storage on the current
results. A ladder-like choice would require the sparse ladder's undersearch defect fixed and measured.
The aspiration-off variant fixes the six deterministic cases but yields only a small measured work
saving versus the ordinary ladder, so it is not an adoption decision by itself. A direct matched-cost
comparison of emulated Storage against Hinata is queued before choosing the play shape.
The user also requested a fixed-sparse quality comparison at approximately emulated cost. The matched
calibration and fresh paired comparison below resolved that request; both work units and CPU were tracked.

**Direct emulated/Hinata matched-cost probe:** Four 100-game common seed blocks at depth 5, budget 20,
max turn 8, using the current Release binary: emulated Storage averaged 29,223.1 units and 3,866.1
CPU-ms per game; Hinata averaged 52,452.2 units and 16,919.7 CPU-ms. Emulated/Hinata = **0.5571x
units, 0.2285x CPU**. The Hinata play digests and units matched the earlier learned-leaf/Hinata probe;
the CPU estimate differs slightly with machine load. This is a cost comparison between different decks,
not a win-quality comparison. Higher-budget fixed-sparse calibration on these same four 100-game blocks
measured: sparse 20 ms = 21,196.6 units / 3,329.2 CPU-ms / 6.2375 average win turn; 30 ms = 28,385.6
units / 4,612.0 CPU-ms / 6.2225; 40 ms = 33,355.0 units / 4,374.3 CPU-ms / 6.2225. Emulated 20 ms
was 29,223.1 units / 3,866.1 CPU-ms / 6.2300. The 400-game quality deltas are too small to select a
winner. The subsequent fresh 8-block x 500-game paired comparison tested emulated 20 ms, fixed sparse
25 ms (near CPU parity), and fixed sparse 30 ms (near work-unit parity) over 12,000 games.

**Equal-cost verdict (fresh 2026-12-11 run):** `logs/storage-lands/sparse_emul_cost_quality/`
completed 24 jobs / 12,000 games on eight disjoint 500-game seed blocks (28,800,000..28,870,000),
all with the adopted exhaustive mulligan sidecar. At depth 5, max turn 8: emulated 20 ms averaged
6.23200 turns / 29,075.9 units / 4,142.8 CPU-ms per game; fixed sparse 25 ms averaged 6.24025 /
25,984.6 / 3,302.7; fixed sparse 30 ms averaged **6.23150 / 29,053.9 / 3,796.9**. Against
emulated on identical games, sparse 30 ms was two scored turns faster across 4,000 pairs (46 earlier,
47 later; delta -0.00050, 0.99924x units, 0.91649x CPU, eight-block t=-0.135). Sparse 25 ms was
33 turns slower (32 earlier, 63 later; delta +0.00825, 0.89368x units, 0.79721x CPU). Thus a
**30 ms fixed-sparse** setting is quality-even with emulated in this held-out sample at virtually
identical search work and about 8.4% less CPU; 25 ms loses quality. This is an empirical comparison,
not a proof of equality. The fixed sparse 30 ms sidecar is installed for Storage solo play with
`sparse_aspiration=false` and `one_head_only=true`; the smoke, regression, and overnight play rows
now request 30 ms, including 2HG where the ladder shape is suppressed but its budget still applies.
`report.py` in that log directory reproduces the per-game and cost totals.

The seven focused 30 ms replays in `logs/storage-lands/sparse30_focused/` recovered all six
original sparse one-turn losses (T6, T5, T6, T7, T6, T6) and retained the previously earlier
T4 game. The seven-game replay through the installed profile path in
`logs/storage-lands/sparse30_shipping_focused/` matched their win turns and digests exactly.

**Shipping verification:** The combined smoke/regression batch played 2,237 games, passed its unit
gate and all 711 scenarios, and passed the strict viewer check (451 okay, 611 repaired, one beaten;
zero drift or contract failures). Seven games won earlier and none later, improving eight scored turns;
the scoped GT was accepted after play-line review. The overnight batch played 9,827 games and passed
its unit gate. Its four depth-5 rows (1,700 games) had 31 earlier wins and one later win, improving
33 scored turns (0.01941 turn per game); all other rows were unchanged. The one later win, seed 5005
game 26, recovered its old T6 at 4x and 16x budget, so it was classified as budget churn. All 139
changed games were traced again through the installed profile path: every win turn and digest matched
the overnight batch, every old result matched the prior GT, and every old/new pair had identical
mulligan sequence, opening hand, card numbering, and seed. The changes begin in play. The scoped
overnight GT was accepted, and `test/check_gt_logs.py` reported 1,653 consistent logs, none stale or
missing. See `logs/storage-lands/sparse30_shipping_smoke_regression.log`,
`logs/storage-lands/sparse30_shipping_overnight.log`, and
`logs/storage-lands/sparse30_changed_trace/report.txt`.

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

**Codex progress 2026-12-11:** `scripts/valueleaf_machine_bench.py` is prepared as the fixed all-core phase-A benchmark. It runs 128 one-game Burn label jobs with K=3, uses the exact Git-tracked `decks/Burn` path for case-sensitive hosts, records aggregate units per worker-second and a row hash, and caches under `build/`. Its `--reference` comparison requires 32 active reference workers, rejects different source/input/work hashes, and reports F, the agreed 1.25 threshold / 2x cap, and the resulting `rows_wall_sec` and half-cap `rows_slow_bar_sec`. Syntax and synthetic 1.10x/1.50x/3.30x comparison checks pass; the benchmark itself awaits the Storage post-run suite. The 32-core reference result is still required; do not infer it from the overnight ratio.

The policy wiring was integrated locally at `1a5767ec6` and `a6f47993d` (only `scripts/valueleaf.sh` and the benchmark script). Its phase-A path benchmarks only when rows are missing and a tracked `scripts/valueleaf_machine_reference.json` is present, logs measured F and the resulting cap/half-cap slow bar, preserves an explicit `ROWS_WALL_SEC`, and logs an unscaled 14,400 s baseline when no reference exists. A validated same-source reference/local ratio is cached at `logs/valueleaf_machine_calibration.json` and reused on the same host and worker count after later source commits; changing the reference invalidates that cache. `bash -n`, Python syntax, staged-diff, and synthetic 3.3x cap/reuse checks passed. The real 32-core reference result and local comparison remain outstanding; prepared code alone does not satisfy the measured scaling gate.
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
