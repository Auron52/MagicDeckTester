# Review: build, tests, tooling and process
Snapshot: worktree `review-1227` at 4df8cc9d7. Read-only: no builds, no tiers, no games. Line numbers are from that tree.
MEASURED = computed from logs already on the box (`.ninja_log`, `batch.log`, `regression_result_*.txt`, the `push-queue` branch history, `gh run list`) or from a tiny throwaway repo in /tmp. READ = read in the code. INFERRED = my conclusion, not demonstrated by a run.

## Where the time goes (MEASURED, 12-thread box unless stated)
| Where | Number |
|---|---|
| Full smoke, game batch | 89 min (12-12, 291 rows), 114 min (12-21, 314), 142 min (12-25, 322), 157 min (12-27, 326) |
| What grew | The 291 rows common to all four runs did slightly LESS work (220M -> 191M units). Their CPU rose 1,011 -> 1,181 min because each unit got dearer (276 -> 370 us; contention or engine, not separated here). The 35 rows added since 12-12 cost 559 of 1,740 CPU-min (32%). |
| Concentration (12-27) | top 10 rows 31%, top 20 47%, top 40 67%; the cheapest half is about 6% |
| Core compile | about 2,000-2,400 compiler-seconds over 24-25 objects; TurnSolver.cpp is one 420-700 s object when the box is not badly contended, 1,700-5,200 s when it is |
| Leases, whole queue history (38 days, all boxes) | 300 landings: median 25 min, p75 63, p90 104, max 319; 24 over 2 h. 51 requeues burned 57 lease-hours, against 223 for the landings |
| Windows CI, last 100 runs (since 12-08) | 85 finished: 69 green, 16 red (19%). Median 95 min, max 176. In the run I timed, the build step was 102 of 109 min |

Smoke, not compilation, dominates a landing on this box. Splitting TurnSolver.cpp helps the edit loop, not the lease.

---
## Ranked recommendations

### 1. A keep-table regeneration is checked against the static rules, not the shipped table, and the "live" table is not the one loaded
**Kind:** bug (wrong gate, wrong artifact measured).
**Evidence (READ):**
- 84 of 87 committed keep profiles exist only as `.profile.json.gz`; the plain name is gitignored (`.gitignore:98`).
- `scripts/mullgen.sh:666` saves the incumbent only when the PLAIN file exists: `if [ -e "$PROF" ]; then cp -f "$PROF" "$PREV"`. Ten lines later the same script does handle a gzipped-only incumbent, but only to reuse its buckets.
- With no `$PREV`, `validate()` takes the FIRST VERSION branch (keep vs static, then confounded bottoming). The old-vs-new A/B (`KM_MODE=versus`, line 441) never runs.
- The engine looks for the `.gz` FIRST (`src/ai/MulliganProfileIO.h:1138`). The generator writes the plain file, so with the old `.gz` beside it the deck keeps playing the OLD table. `run_regression` then measures the old table, and the script prints "`$PROF` is live".

**Path:** any clean checkout or new worktree, a deck with a committed table, `mullgen.sh run decks/<Deck>`. Nothing upstream unpacks the incumbent.
**Refutation tried:** a plain copy left from an earlier local generation avoids the first half, not the second. The October refresh worker did log new-vs-old verdicts (`docs/design/slow-generation-jobs.md:230-254`), so it had some other route; the documented command does not. I found no local log of a regeneration through this command, so no bad adoption is shown.
**Cost:** a table worse than the incumbent can be accepted, since beating the static rules is easy ("it shouldn't even be close"). The regression report describes the wrong table.
**Change:** resolve the incumbent as plain-or-`.gz` once at the start and unpack it to `$PREV`. After generation move the old `.gz` aside, or write the new table as `.gz`, so the file under test is the file the engine loads. Have `validate` assert that the engine's resolved path is `$PROF`.
**Benefit:** the regeneration gate asks the question it documents. **Risk:** none to play or GT by itself; it changes which tables get adopted. **Effort:** S.
**Verify:** a scratch deck folder holding only a `.gz`, with the generator stubbed; assert the REGENERATION branch and the resolved path. **Conflicts:** none found in the branches checked.

### 2. mullgen: a malformed table stays live, and a tier that never ran is reported as "GT moved -- EXPECTED"
**Kind:** bug (failure reported as success).
**Evidence (READ):**
- The artifact check ends in `|| exit 1` (`scripts/mullgen.sh:383`), not `quarantine`. On a first generation the rejected table (malformed, or under-sampled bottoming) keeps its live filename. A re-run then saves it as the "incumbent".
- `run_regression` treats only the scenario abort as "did not run". `test/regression.sh` also exits non-zero before or without a full batch on a unit build failure, a unit test failure, a play-row check failure and a dead batch (exit 3). All of those reach line 321, "GT moved -- EXPECTED when a mulligan profile is adopted", followed by the `--accept` hint and "VALIDATION PASSED".
- `scripts/suite_gate.py` was fixed for this same confusion on 2026-12-10 (comment in `_run_tier`: a stale 7.61x verdict); mullgen was not.

**Change:** call `quarantine` on an artifact-check failure. Treat the regression as having run only if this run wrote a `Result:` line; otherwise log DID NOT RUN and do not print PASSED.
**Benefit:** closes a path to accepting GT from a run that never happened. **Risk:** none to play. **Effort:** S.
**Verify:** feed a truncated table; stub `regression.sh` with each exit path. **Conflicts:** none; do it with item 1.

### 3. Worktree cleanup deletes generation journals and value-leaf rows without a word
**Kind:** safety (data loss).
**Evidence:**
- MEASURED: in a scratch repo, `git worktree remove` WITHOUT `--force` deleted a worktree holding a gitignored `x.journal` and returned 0.
- READ: `scripts/worktree_audit.py` says "ignored files do not count: build/ and logs/ are rebuildable scratch" and removes with `--force`. `scripts/safe_worktree_remove.sh` scans only `references/`.
- READ: journals and their backups are gitignored (`.gitignore:103-111`); `logs/` is too, and it holds `vlq_*/rows/all.rows` and staged models.
- MEASURED: such files exist now in the worktrees bruna-gen-resume (backups of about 339 MB each), redelem, shades and zombies-analysis. Those four look superseded; the next one may not be.

**Cost:** CLAUDE.md calls a journal "days of compute and the only copy". A worktree whose commits are all pushed and is idle for 2 days counts as STALE even with a paused generation in it.
**Change:** one shared check used by both tools: list ignored files matching `*.journal*`, `logs/vlq_*/rows/*`, `logs/eval/*.STAGED.json`, `*.keepmodel.exhaustive.*json`; report KEEP / refuse, with an explicit per-path "superseded" acknowledgement.
**Benefit:** the journal rule becomes a gate. **Risk:** fewer worktrees auto-pruned. **Effort:** S. **Verify:** extend the scratch-repo test above. **Conflicts:** none found.

### 4. The regression unit target compiles without the memory pool that the full target has
**Kind:** performance (build), near one-line.
**Evidence:**
- READ: `CMakeLists.txt:761-775` caps concurrent test compiles by RAM because each takes over 1 GiB, but sets `JOB_POOL_COMPILE` on `mtg-test` only. `mtg-regression-test` includes the same precompiled header and has no pool.
- MEASURED (`.ninja_log`, same 31 objects):

| Worktree | Peak concurrent compiles | Compiler-seconds | Span |
|---|---|---|---|
| panglacial-next | 4 | 1,162 | 329 s |
| greenstompy | 12 | 6,139 | 602 s |
| cipher | 12 | 7,052 | 685 s |

- `test_accomplished_alchemist.cpp`: 75-80 s at low concurrency, 522-636 s at 12. The tier's own stamp for this stage on greenstompy was 643 s.
- INFERRED: the cause is memory pressure on the 10.9 GiB box; other load at the time is not excluded.

**Change:** put `mtg-regression-test` in the same pool. Consider making `MTG_BUILD_STAGED` (build.sh; the two largest objects first) automatic below about 16 GB.
**Benefit:** roughly 5 min off a cold regression on the small box, less swapping beside other work. **Risk:** none to play. A 32-core box with enough RAM gets a pool larger than the target. **Effort:** S.
**Verify:** one clean build of the target, compare the `.ninja_log` span. **Conflicts:** CMakeLists.txt is edited by shrines-analysis and most wip branches (source lists, not this block).

### 5. A tier can pass on a binary that does not contain the change
**Kind:** bug (gate that checked something else).
**Evidence (READ):**
- `harness_bin` checks freshness for PGO only. For Release it returns `build/Release/mtg` if the file exists (`test/lib/harness.sh`).
- `regression.sh` never builds `mtg`. The regression tier builds only the unit target, so the unit tests can be fresh while the games run on an old engine.
- `mtg.run.meta` records `git_hash` = HEAD at RUN time, so the provenance names a commit the binary may not come from.

**Path:** edit or rebase, forget `./build.sh` (or have it fail in a chain that ignores its status), run smoke. If the change was meant to be play-neutral the result is ALL PASS for code that never ran.
**Refutation tried:** a play change with new GT would fail loudly, and overnight builds PGO first. The neutral-refactor case has no catch. Several design docs mention stale-binary confusion.
**Change:** have `build.sh` write a stamp beside the binary (HEAD:src plus a hash of the dirty `src/` diff). `regression.sh` compares it, refuses on mismatch, and copies it into `mtg.run.meta`. `MTG_BIN` stays the explicit override.
**Benefit:** "smoke passed" becomes a statement about this tree. **Risk:** none to play. **Effort:** S-M.
**Verify:** touch a source line without building; the tier must refuse. **Conflicts:** wip/duel-* and wip/ctl-* edit build.sh.

### 6. Report mismatches while smoke runs, and let `land` require a stamp for the validated tree
**Kind:** process / performance.
**Evidence:**
- READ: `report_mode` compares against GT only after the whole batch, though each job's digest is streamed as it finishes. On this box a wrong digest is announced up to 157 min late.
- MEASURED: 51 requeues held the lease for a median 65 min each, 57 h in total. (32 of the 51 came from one id, `a7c2d36c718e:phase-1-2-deck-analyzer`.) I did not establish why each was requeued.
- READ: `push_queue.py land` checks queue position and ancestry, not that anything was validated.

**Change:** (a) a small reader on the batch stream prints `MISMATCH <key>` as each job lands, with an opt-in `--stop-on-mismatch` for landings expected to be neutral. (b) On ALL PASS write a stamp keyed by the tree hashes of the gated paths; `land` refuses without a matching stamp or a `SCOPE none` verdict, and a stamp from before the lease counts when the rebase changed no gated path.
**Benefit:** failed validations release the lease sooner; no repeat smoke of an identical tree. **Risk:** no effect on play or GT. (b) needs a defined path for `--urgent` fixes. **Effort:** S for (a), M for (b).
**Verify:** corrupt one cheap key in a scratch GT (`REGRESSION_GT`); extend `test/push_queue_test.py`. **Conflicts:** none found.

### 7. Two different "one heavy job at a time" locks are in use
**Kind:** safety (memory).
**Evidence:**
- READ: `scripts/heavy_run.sh:34` locks `build/heavy.lock`. `.claude/skills/regression-testing.md:83` says `build/.heavy.lock`.
- MEASURED: 37 mentions of the dotted name in agent scripts under `build/scratch`, none of the undotted; agent memory also uses the dotted one. Both files exist in the primary `build/`. The two do not exclude each other.
- READ: `regression.sh`, `mullgen.sh`, `valueleaf.sh` and `build_pgo.sh` take neither.

**Cost:** CLAUDE.md records containers lost to several big processes at once. A `heavy_run` job and a `flock build/.heavy.lock` job can run together today.
**Change:** pick one path (the dotted one has the usage) and have `heavy_run.sh` take both during a transition. Name `heavy_run.sh` in CLAUDE.md's CPU section, which says "serialise on a lock" without saying which.
**Benefit:** the rule holds across sessions. **Risk:** a script nesting both would deadlock; check first. **Effort:** S. **Verify:** hold one lock, confirm the other route waits. **Conflicts:** none; wip/ctl-int10 and wip/routefix edit box_lane.sh only.

### 8. The value-leaf freeze can call play "unchanged" on almost no evidence
**Kind:** bug.
**Evidence (READ):**
- `play_fingerprint` (`scripts/valueleaf.sh:809`) runs smoke with `|| true`, then only checks that `test/results/smoke.env` exists. `regression.sh` empties that file at the start and fills it in `report_mode`, so an abort (scenario failure, dead batch) leaves it present and empty.
- The fold then holds only the queue deck's 24 depth-3 probe games. If the freeze and the resume both abort, the two match, the log says "PLAY UNCHANGED -- keeping every game", and all matrix chunks are re-stamped to the new source.
- `finish` guards against a live run with `pgrep -f "valueleaf_regen_queue.sh run"` (line 1754). No such script exists; it is now `valueleaf.sh`. The guard can never fire, so `finish` beside a live run marks phase A done. `vlq_supervisor.sh` and `vlq_heartbeat.sh` use the same dead name, and the supervisor's restart line would fail.

**Refutation tried:** a failing fixture at both ends is needed, or one at the freeze and one at the resume. Uncommon, but smoke's output goes to /dev/null, so nobody would see it.
**Change:** require one digest per smoke case, else return "unavailable" (which already falls back to the safe branch). Replace the `pgrep` with a PID file in the queue directory. Delete or repair the two `vlq_` helpers.
**Benefit:** no mixing of two engines in one fitted table. **Risk:** none to play. **Effort:** S. **Verify:** stub smoke to abort; expect "PLAY CHANGED/unavailable". **Conflicts:** none found.

### 9. Unit-test breakage is found by CI about 95 minutes after landing, and CI is red one run in five
**Kind:** process.
**Evidence (MEASURED):** 16 of 85 finished runs were red. I looked up the failing step for 14: 12 failed in "Unit tests", 2 in the build (`test_panglacial_wurm.cpp`, MSVC-only errors). From 12-24 05:03 to 10:18 four consecutive runs were red. CLAUDE.md still says "It rarely fails after all" (USER, 2026-10-21); that was the premise for not waiting.
**Constraint respected:** the USER ruled that smoke, regression and the lease must not build the full unit target. This does not ask for that.
**Change:** (a) a grep-level aid in `landing_scope.py`: list the `test/unit` files naming any flag or function whose definition the batch removed or changed, so the agent builds those few before joining. (b) Run the full `mtg-test` in the background AFTER `land` on a box with spare capacity; an engine-only `.cpp` edit just relinks it. (c) Update the sentence in CLAUDE.md.
**Benefit:** INFERRED: most of the 12 look catchable on Linux, since they are assertion failures rather than MSVC errors; I did not reproduce them. **Risk:** none to play. **Effort:** S (a, c), M (b).
**Verify:** replay (a) over the commits behind the last 12 unit failures and count how many it names. **Conflicts:** none for (a).

### 10. "NEW" keys pass, so lost ground truth reads as ALL PASS
**Kind:** bug (narrow).
**Evidence:**
- READ: a case with no GT key is NEW and never fails. GT is loaded with `source "$GT" 2>/dev/null || true`.
- MEASURED: sourcing a file with conflict markers stops at the first marker and silently leaves every later key unset, which would make them NEW. `check_gt_logs.py` reads line by line, so it would not notice.
- MEASURED today: 1,929 cases, 1,916 keys, 13 missing (all `buyback_overnight_*`), 0 orphans, 0 stale. Smoke and regression are complete.

**Change:** `check_gt_logs.py` fails on conflict markers and on a `.wins` file or a suite case without a key; `regression.sh` stops if sourcing GT returns non-zero. Allow NEW only for decks absent from GT in that tier, or behind an explicit flag.
**Benefit:** a bad rebase of the GT file cannot turn the gate off. **Risk:** adding a deck needs the flag on its first run. **Effort:** S. **Verify:** the four-line conflict file I used. **Conflicts:** none in these files.

### 11. mullgen's A/Bs run at budget 20 whatever the deck ships
**Kind:** bug (measurement setting).
**Evidence (READ):** `test/keepmodel_exhaustive_ab.sh:51` defaults `KM_AB_BUDGET` to 20 and writes it into every job; `mullgen.sh` never sets it. A job's `budget_ms` overrides the deck's `value_play` budget (`src/runner/BatchRunner.cpp:1032-1039`). MEASURED: 17 of 46 value sidecars carry a different budget (nine b30, four b40, one each b14, b60, b80, b120).
**Cost:** the script calls this "the shipping condition"; for those decks it is not. The regression rows had this same defect and were fixed on 2026-10-27. The effect on past verdicts is unknown and probably small for the wide keep margins; the lookahead-bottoming arm is the one a budget changes most.
**Change:** omit `budget_ms` when `KM_AB_BUDGET` is unset, so `value_play` supplies it. **Benefit:** the gate tests what ships. **Risk:** costlier validation on the high-budget decks; no GT effect. **Effort:** S. **Verify:** the `[play]` stderr line shows the shipped budget. **Conflicts:** none; do it with item 1.

### 12. CLAUDE.md is about 104,000 characters, and parts are stale
**Kind:** process.
**Evidence (MEASURED):** 1,200+ lines loaded into every session and subagent. The push-queue rule alone is about 10,200 characters, the suite cost rule about 6,700. Specific defects:
- "six-source `mtg-regression-test`" (twice): it now has 30 sources (`CMakeLists.txt`).
- The push-queue rule states "STILL BATCH YOUR CHANGES" twice, in two separate bullets.
- The persistent repo is called `/workspaces/MagicDeckTester2` in the worktree rule and `/workspaces/MagicDeckTester` elsewhere.
- The journal rule says to match the recipe to the journal's R (fast = 30, complete = 40) or be refused. Since 2026-10-19 the driver carries rollouts across recipes and does not check R (`mullgen.sh`, preflight).
- "CI ... rarely fails" (item 9). `mulligan-profile.md` names `test/exhaustive_chunked_gen.sh`, which does not exist.
- `regression-testing.md` gives smoke as "< 15 min"; the 12-thread figure (89-157 min) is absent.

**Change:** keep each rule's imperative and the USER's quote in CLAUDE.md; move the incident history to one linked file per rule. Fix the defects above first. Add a small check that every script path named in CLAUDE.md and the skills exists.
**Benefit:** less context spent per agent, fewer missed rules. **Risk:** a ruling could be softened in the move, so the USER should review the diff. **Effort:** S for the fixes, M for the split. **Verify:** each USER quote present before and after. **Conflicts:** many wip branches edit CLAUDE.md; do it when they have landed.

---
## For the USER to consider (rulings that cost a lot)
- **Smoke row floor.** The floor (never fewer play-row games than Hinata, 100 in smoke) applies to smoke as well as the larger tiers. MEASURED on 12-27: depth-5 smoke rows of 100+ games were 689 of 1,740 CPU-min. Halving Hinata's smoke row and the floor with it would save about 340 CPU-min, near 30 min of wall on 12 threads. Cost: a smaller per-landing sample; regression and overnight unchanged. It moves smoke GT.
- **What a new deck adds to smoke.** The cost bar limits cost per game, not the tier's total. New rows added about 47 min of 12-thread wall in 15 days.

## Smaller notes
- `verify_deck.py` prints "GATE PASS: every blocking check is green or signed off" when the play sweep was never run: an absent sweep is SKIP, and SKIP does not block. It is disclosed above that line, so this is wording: say "PASS with N checks not run".
- The queue id is `<hostname>:<branch>`. Two detached worktrees in one container share `<host>:HEAD` and would both believe they hold the lease. That id has been used (4 queue commits), with no collision seen.
- A finished-looking 21 MB journal is tracked in git for Dragonstorm, so `mullgen.sh run` there skips the settings screen and tries to resume it.

## Checked and found sound
- `regression.sh`: anchored result parsing, filtered accepts, dead-batch handling, scenario failure stopping the batch, binary snapshot per run.
- `push_queue.py`: compare-and-swap updates, atomic land, refusal when gated commits appear, computed closure of tier scripts.
- `landing_scope.py`: defaults to FULL for anything unproven.
- Journal writer: held records on write failure, two rolling backups, rename instead of truncate, deletion only after the raw is written.
- `unit_par.sh` proves every case ran; `build_pgo.sh` writes its stamp last; `scenarios.sh` counts a missing result as an error.
- Already tried, so not recommended: a precompiled header for the two big engine files (parsing is 12-17 s of their compile, `compilation-profile-2026-11-30.md`). Splitting TurnSolver.cpp is already in the refactor backlog, with its inlining risk stated.

## Limits
I skimmed `valueleaf.sh` (phases A-E bodies), `deck_compare.py`, `verify_deck.py` and `suite_gate.py` by grep rather than reading them whole, and did not review the viewer checks. None of the suspected bugs was reproduced by running the tool itself.
