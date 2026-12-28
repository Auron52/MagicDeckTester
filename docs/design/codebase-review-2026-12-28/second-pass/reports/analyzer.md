# Analyzer (`src/analyzer/*`)

Read-only review of the snapshot. Nothing was built or run, so every item comes from reading and grepping.
12,520 lines, of which `ExhaustiveKeep.cpp` is 8,166 and `RunExhaustiveKeep` alone is 5,003 (2061-7064).

All of this code links only into `mtg-analyze`, so no item can move a smoke, regression or overnight digest. "Output identical" below refers to the generated
profile and raw table. The check for that already exists: `test/lib/keepgen_check.sh` (about 7 minutes; compares generation, merge, carry, probe, resume byte for byte).

**Order I would do it in:** 1, 2, 3 (small safety fixes), then the deletions 4-7, then the structure items.

## Safety and correctness

### analyzer-1. The last step of a generation truncates the only copy of the raw table, after the journal has been deleted (bug, high, S)

- **Read:** `ExhaustiveKeep.cpp:6883-6911`, `7035-7037`, `1432-1526`.
- **What happens.** At 6888 the raw is written safely: temp file, close, check, rename, retried for 2 hours. Only then is the journal removed (6912). The comment at
  6874-6878 explains why that care is needed. Next, at 7036, `WriteRawSidecar` opens **the same path** with `std::ofstream f(cfg.out_raw)` (line 1523), which truncates it, and
  only then builds the whole JSON string with `root.dump()`. It checks `if (f)` before the write, never after, and prints "raw poolable table written" either way.
- **Consequence.** A dropped mount, a full disk, an out-of-memory kill or a Ctrl-C in that window leaves an empty or partial raw and no journal. The profile
  is normally written just before (7035), so a shippable table may survive, but the poolable and resumable data does not. Below R=10 there is no profile either.
- **Why two writes exist.** `write_raw_atomic` (4018-4065) stamps an empty `play_digest` and omits `sub_target`, `engine_fp`, `card_defs`, `provenance` and `touched`; the second writer adds them.
- **Change.** One function, `BuildRawJson(..., kind)`, and one atomic writer. Write the full version at 6888, inside the retry loop, before the journal is removed. Delete the second write. The `provenance_note` block
  (7005-7034) moves above it. Use the same writer for the merge output at 8161, which has the same unchecked `ofstream`.
- **Size and risk:** removes about 60 duplicated lines and one full serialisation of a large table. Output identical. Low risk; `keepgen_check.sh` covers it.

### analyzer-2. Aborted generations exit with status 0 (bug, high, S)

- **Read:** `RunExhaustiveKeep` returns `void` (`ExhaustiveKeep.h`), and `RunExhaustiveKeepMode` then always does `return 0` (`main.cpp:430-431`). `RunKeepMergeMode` does the same (906-907).
- **Paths that abort but report success:** invalid `max_mull` (2073), cap R too low (2087), a mixed journal from a third engine "ABORTING before anything is written" (4372),
  and "FAILED OUT ... NO PROFILE WAS WRITTEN" (6956). Failed profile and raw writes only print `WARNING` (1423, 1525, 8163).
- **Consequence.** `scripts/mullgen.sh:709-712` relies on the exit status, then on `[ -e "$PROF" ]`. With an older unzipped profile already in place, an abort is logged as "gen complete" and the old table is validated.
  This is separate from tooling 1 in the first review (the `.gz` comparison), and makes it worse.
- **Change.** Return an enum or bool: done, diagnostic done, aborted. Map aborted and failed writes to a non-zero exit. About 25 lines. Output identical, low risk. Check callers that treat a deliberate low-R "REFUSING to write a profile" as success (`keepgen_check.sh` runs R=3); that one must stay 0.

### analyzer-3. A mistyped option silently runs the default mode, which overwrites the deck's profile (bug, high, S)

- **Read:** `main.cpp:1011-1039` and `1076-1091`.
- The argument loop runs `i < argc - 1`, has no final `else`, and never complains about an unknown option. `mtg-analyze deck.txt --gen-mulligan` (value missing), `--gen_mulligan fast` and `--gen-mulligan=fast` are all ignored.
  Control then reaches the default card-score run, which writes `<deck>.profile.json`.
- `OptimizeMulligan` starts from an empty `MulliganProfile` (`AnalyzerEngine.cpp:315`), so the write drops everything the analyzer did not compute. 48 of the 97 committed play profiles hold a `value_play` block
  (counted with `git grep`), and three hold a `keep_model`. The write is also a direct truncating `ofstream` (`MulliganProfileIO.h:807`).
- **Change.** (a) Reject unknown options and missing values, step by two. (b) List `--gen-mulligan` in `PrintUsage`; it is absent today (33-45). (c) In default mode, load the existing profile and replace only `card_scores`, the threshold
  and the curve check, or refuse to overwrite without `--force`. About 40 lines.
- (a) and (b) cannot change any valid run. (c) changes what a re-analysis keeps, which is the point, so state it in the analyze-deck skill.

## Dead and retired code

### analyzer-4. `process_tasks` is never called (dead code, high, S)

- `ExhaustiveKeep.cpp:3859-3936`, 78 lines. `grep -ow process_tasks` over the comment-stripped file finds one occurrence, its definition. It is the old wave runner; `b3b8d4975` (2026-08-09) removed its last caller, `run_refine_waves`.
- Delete it with its comment, and `rollouts_done` (3856, 6935): nothing reads that once the function is gone. Keep `struct Task` (3858), which the sub-table feed uses.
- Output identical, no risk.

### analyzer-5. The interpretable keep-model trainer and its test scripts are a retired mode (dead code, high, M; confirm with the USER)

- **What it is:** `KeepModelTrainer.cpp` (1,285 lines), `KeepModelTrainer.h` (60), `RunKeepModelOnlyMode` (`main.cpp:64-129`), `BUILD_KEEP_MODEL` and its block (`AnalyzerEngine.cpp:59-67`, `373-391`).
  It fits a tree, a score and a hybrid model of the keep decision. The exhaustive table replaced it.
- **Evidence it is unused:**
  - Three committed profiles contain a `keep_model`: Anti-Lifegain, Burn, Hinata. All three also ship an exhaustive table, and `AIEngine::KeepHand` (from line 1746) uses the table first. The model is reached only for a hand the table does not cover, or when a test switches the table off.
  - No script under `scripts/` and no skill calls it. `MTG_KEEP_MODEL` and `MTG_KEEP_FORM` appear nowhere outside `src/` except in design docs. `MTG_KEEP_MODEL_ONLY`, `_SPLIT`, `_BASELINE`, `_POLICY_ITERS` and `_REACH_EPS` appear only in four old test scripts.
  - Two of those scripts name decks at paths that no longer exist (`decks/Slivers.txt`, `decks/burn.txt`; `keepmodel_score_ab.sh:21-22`, `keepmodel_fix_probe.sh:13-15`). Decks have lived in folders for months.
  - It is also wrong today: `RunKeepModelOnlyMode` never attaches the value sidecar, so it would train on play the deck does not use. That is the bug fixed in the other modes at `main.cpp:175` and `:489`.
- **Delete:** about 1,450 lines of C++, and these scripts, 956 lines in total: `test/keepmodel_{overnight,overnight_chain,score_ab,score_ab_chain,fix_probe,select,ab_widseeds,3way_ab,insample_ab,burn_3way,burn_bottom_3way,regression_audit}.sh`.
  The two `burn` ones use `decks/test_deck.*`, also a dead path. Update the two design docs that cite `keepmodel_select.sh`.
- **Keep:** `keepmodel_exhaustive_ab.sh`, `keepmodel_early_stop.py`, `keepmodel_pool_ab.py` (all used by `mullgen.sh`), and `keepmodel_burn_confound.sh`, which the mulligan skill cites but whose deck path also needs fixing.
- **Leave the runtime reader** (`KeepModel.cpp` keep features, `AIEngine.cpp:1771-1782`) for a second step. Removing it could move play for those three decks on a hand outside the table, so it needs a smoke run of the three.
- Deleting the trainer cannot change play. Why ask first: it is mulligan tooling, and the USER owns that policy.

### analyzer-6. Two diagnostic modes no longer work with zipped tables (dead code, medium, S)

- **`MTG_LOG_HAND`** (`main.cpp:778-865`) and **`MTG_MULL_EV`** (`704-776`) look only for the unzipped `.keepmodel.exhaustive.profile.json` (lines 788 and 712). 84 tables are committed as `.gz`; only Kithkin, Midrange Burn and Red Elementals have an unzipped one.
- For every other deck both fall back silently to the default profile. `MTG_LOG_HAND` then has zero buckets, so it plays every game from an **empty hand**. `MTG_MULL_EV` measures the default profile instead of the deck's.
  `RunScoreCompsMode` was already fixed for exactly this (comment at 441-444); these two were missed.
- **References:** neither appears in any script. `MTG_LOG_HAND` is mentioned in `coding-conventions.md:34` as an example and in `keepgen_check.sh:45` as not covered. `MTG_MULL_EV` appears only in the pruning backlog's flag list.
- **Change:** delete both, about 165 lines and 8 flags. `--scenario`-style tooling and `MTG_SCORE_COMPS` cover the need. If the USER wants the hand logger, load it the way `RunScoreCompsMode` does and refuse when K is 0.
- No effect on any other mode.

### analyzer-7. The hard-coded Blood Sun alias has a generic replacement (dead code, medium, S-M; settle Blood Sun first)

- `ExhaustiveKeep.cpp:2564-2664` holds a 101-line predicate for one deck: twelve card names, a required K of 19, and an exception for one search miss. The generic `conditional_merge` rules in `<deck>.buckets.json` (2665-2733, `BucketPolicy.h`) run the same mechanism, and Walls uses them.
- Around it: the digest fold (877-878), the exclusivity check (2541-2546), `AliasGroup::extra_vale`, and the `ALIAS_REUSE` / `ALIAS_EXTRA_VALE` bench branches (3733-3755, 3790-3800). About 160 lines, 4 flags: `MTG_KEEP_BLOODSUN_CONDITIONAL_ALIAS`, `MTG_KEEP_BLOODSUN_ALIAS_COUNT_ONLY`,
  `MTG_KEEP_BENCH_ALIAS_REUSE`, `MTG_KEEP_BENCH_ALIAS_EXTRA_VALE`. The last three appear nowhere outside `src/analyzer`.
- **Status:** `docs/design/blood-sun-conditional-bucket-bias-2026-12-01.md` says it is "not ready to ship", and Blood Sun has no keep table yet. So this is **unfinished, not rejected**. I did not check whether the generic rules can express its colour and timing conditions.
- **Change:** when Blood Sun's table is next worked on, either express the rule in `Blood Sun.buckets.json` or drop it, then delete the special case. No committed table uses it.

### analyzer-8. Leftovers of the deleted mulligan optimiser (dead code, low, S)

- `RequiredPieceFlag`, `AnalysisResult::mulligan_flags`, `OptResult::flags` and their JSON (`AnalyzerEngine.h:12-29, 74`, `AnalyzerEngine.cpp:411-425`): the list is always empty, since `OptimizeMulligan` returns `{profile, {}}` (344). `grep mulligan_flags` over src, scripts, tools and test finds no reader.
- `recommended_thr`, `hs_mean`, `hs_std` (335-337) are computed and discarded, along with the block that computes them (252-281), because the threshold is fixed to `NO_GATE`.
- `opt_seed` and `OPT_SEED_OFFSET` (302-303) are unused. "Color source analysis helpers" (287-291) is an empty heading. The comments at 361-365 and 381 describe a joint land and threshold grid that no longer exists.
- Remove about 75 lines and rename `OptimizeMulligan` to `ComputeCardScoreProfile`. The profile is identical; the stdout JSON loses an always-empty key.

### analyzer-9. Settled schedule switches in the continuous pool (dead code, medium, M)

- Eleven default-ON switches keep the pre-October schedule alive: `MTG_KEEP_PRECOMPUTE` (5341), `_PRECOMPUTE_REFINE` (5354), `_SKIP_FROZEN` (5356), `_BATCH_SPLIT` (5441), `_SUB_SPEC` (5463), `_SLOWEST_FIRST` (5198), `_SUB_WAVE_ASYNC` (6077), `_REFS_DOPT_UNLOCKED` (5767), `_SPEC_UNLATCH` (5969), `_FEED_BOUNDED` (6296), `_FEED_RR` (6304).
  None is used in test, scripts, tools or skills; each has one or two mentions in design docs.
- The comments I read (5320-5356, 5430-5463) say they change scheduling only, never the table; check the other five as you go. The repo already has the principle for this in `docs/design/keepgen-no-off-switches.md`.
- `_PRECOMPUTE` was kept on purpose as the switch that proves byte identity, but `_PRECOMPUTE_VERIFY` and `_SUB_SPEC_VERIFY` prove it directly and are stronger. Keep those two and drop the eleven, with the old branches.
- I did not trace every off-branch, so I give no line count. Run `keepgen_check.sh` before and after.

### analyzer-10. Flags with no reference outside `src/` (tests-tooling, low, S)

Searched as `MTG_[A-Z0-9_]+` over test, scripts, tools, `.claude`, docs, `CLAUDE.md` and build files. Of the 157 distinct names in `src/analyzer`, these 15 occur nowhere else:

| Flag | Suggestion |
|---|---|
| `MTG_KEEP_BENCH_ALIAS_REUSE`, `_EXTRA_VALE`, `MTG_KEEP_BLOODSUN_ALIAS_COUNT_ONLY` | go with item 7 |
| `MTG_KEEP_BENCH_WAIT_S`, `_SEQ`, `_DUMP`, `MTG_KEEP_SKIP_DIGEST`, `MTG_KEEP_REPLAY_PICK`, `MTG_KEEP_FLIP_SWEEP`, `MTG_KEEP_MONITOR_S` | working diagnostics; keep if used, and list them in the mulligan skill |
| `MTG_KEEP_ALIAS_COUNT_ONLY` | keep: cheap pre-check for a new `conditional_merge` |
| `MTG_SCORE_HANDS_FILE`, `MTG_SCORE_ROLLOUT_LOG`, `MTG_SCORE_STABLE_PAIR_DRAWS`, `MTG_SCORE_R_START` | one-off Blood Sun pair studies by their comments; delete unless that work resumes |

The names `MTG_KEEP_PROBE_CARRY`, `MTG_KEEP_NO_PROBE_CARRY`, `MTG_KEEP_MAXMULL`, `MTG_KEEP_R_FLOOR`, `MTG_KEEP_CHECKPOINT_SEC`, `MTG_KEEP_CONTINUOUS` and `MTG_KEEP_NO_FLOOR_SPEC` survive only in comments about removed switches. They are harmless: `cmake/FlagRegistry.cmake:34` collects quoted names only, so setting one still earns the
"not a flag this binary reads" warning.

## Structure

### analyzer-11. `RunExhaustiveKeep` has grown back to 5,003 lines (refactor, high, L in small steps)

- `docs/design/code-pruning-and-refactor-backlog.md` records it brought down to 1,548 lines and "harnessed, safe". It is now 2061-7064: about 3,400 code lines and 1,520 comment lines, in one scope with dozens of `[&]` lambdas.
- **Blocks that can leave first, because each runs instead of a generation and returns:**

| Block | Lines | Size |
|---|---|---|
| Replay of one rollout or a slow-log list | 3439-3691 | 253 |
| Bench | 3693-3845 | 153 |
| Retention verify | 4507-4737 | 230 |
| Progress counters and slow monitor | about 2115-2320 | 200 |
| Alias group construction | 2536-2733 | 198 |

- That is about 1,030 lines, all testable as they stand. Put the diagnostics in `KeepDiagnostics.cpp`.
- **What makes it possible** is one object holding what every block captures: deck, rollout profile, tables, work list, `work_idx`, labels, `bucket_of`, config, `run_one`. Make it an owning struct with member functions; the backlog doc warns that
  `[&]` lambdas built inside a helper would outlive its parameters.
- Then move journal reading and writing (2965-3190, 4109-4470) into a `KeepJournal` class, and the pool (5286-6957) last.
- Output identical at each step. Medium risk for the journal and pool, low for the rest.

### analyzer-12. One rollout-setup function instead of four copies (refactor, medium, S)

- "Build a game, set required pieces and card scores, pull this bucket composition from the library, shuffle with salt `0x5EED5`" is written out at `ExhaustiveKeep.cpp:3198-3216`, `main.cpp:634-659` and `main.cpp:820-832`; the first half repeats at `main.cpp:738-741`, `EquivalenceDiscovery.cpp:59-63` and `KeepModelTrainer.cpp:646-651`.
- The copies have drifted in ways that mattered: value sidecar missing in some modes, `.gz` handling in one of three, an index error found by a segfault (`main.cpp:639-641`).
- **Change:** `KeepRollout.h` with `MakeRolloutState(deck, profile, seed, on_play)` and `DealComposition(state, bucket_of, comp)`, plus `LoadAnalyzerProfile(deck_path, {value, exhaustive})` for the profile and sidecars. After items 5 and 6, three users remain.
- The order of library removals must stay exactly as it is or every table changes; `keepgen_check.sh` catches that. Saves about 60 lines.

### analyzer-13. One worker-pool helper (refactor, low, S)

- `ParallelFor` is defined twice, identically apart from comments (`AnalyzerEngine.cpp:88-109`, `KeepModelTrainer.cpp:77-98`). The claim-an-index, spawn, join pattern is written by hand in nine more places (`std::vector<std::thread>` grep: `AnalyzerEngine.cpp:161`, `EquivalenceDiscovery.cpp:136`, `main.cpp:682, 760`, `ExhaustiveKeep.cpp:829, 3621, 3761, 3909, 4627`).
- An exception in any hand-written worker ends the process with `std::terminate` and no message. One helper with a per-worker setup callback can catch it, join, and rethrow. Items 4-6 remove four of the copies.
- The main pool (5900) is a real scheduler and stays separate.

### analyzer-14. The flip-probability gate is written out several times (refactor, medium, S)

- The formula (shrink the variance by `se_prior`, take the standard error, then `0.5 * erfc(d / (se * sqrt 2))`) is written at eight places (`grep 'erfc('`): `ExhaustiveKeep.cpp:1291, 1311, 5133, 5476, 7331, 7861, 8005, 8059`. That covers the report, the sub-table marking, the freeze test, the offline simulator, the synthetic rebuild and both prune emits.
- The merge copies hard-code `se_prior = 8.0`, "matches ExhaustiveKeepConfig::se_prior default" (7952), so a run with another `MTG_KEEP_SE_PRIOR` is pruned by a different rule. They also use 0 where `freeze_hit` uses 0.5 for an exact tie with zero error.
- **Change:** one `FlipProb(mean, sumsq, n, threshold, vg, se_prior)` beside `KeepValWith`, and read `se_prior` from the raw's stamped schedule config. Moves no generation; can move a prune set in the rare tie case. Decide the tie rule once.

### analyzer-15. Numeric options are parsed by hand in about 50 places (style, low, S)

- `grep 'const char\* s = std::getenv'` gives 49 matches in `src/analyzer/*.cpp`; `main.cpp` alone has 36 `getenv` calls and two private `env_int` lambdas (140, 917). `EnvInt` exists. `MTG_EQUIV_DEPTH` is parsed in six places, `MTG_ANALYZE_DEPTH` and `MTG_ANALYZE_SCALE` in two each.
- Add `EnvDouble`, `EnvU64` and `EnvStr` to `EnvFlags.h`, and use them with explicit minimums. About 80 lines shorter. Same values for valid input.

### analyzer-16. Parameters that can only have one value (style, low, S)

- `bottoming_enabled` is always true from both callers (`main.cpp:226`, `905`), and CLAUDE.md says there is no off switch, yet the config and `RunKeepMerge` default it to **false** (`ExhaustiveKeep.h`). Remove it from both; keep writing `bottoming_enabled: true` in the artifact, since the checks and the play-time A/B read it.
- `max_mull` defaults to 3 in the struct, against the fixed 6 in `main.cpp:216`. Make it a constant.
- In `ExhaustiveKeep.h` the comment on `gen_cache` runs on into three lines about an expected bucket count, a field that was removed.

## Small correctness and cost items

### analyzer-17. `units_per_rollout` is halved when scoring one side (bug, low, S)

- `main.cpp:693` counts `items * 2 * R` rollouts, but `MTG_SCORE_PD=0|1` (627) runs only one side. The printed `rollouts=` is then double and `units_per_rollout` half the real figure. No script sets the flag today; one design doc mentions it. Count rollouts in the worker.

### analyzer-18. `MTG_SCORE_COMPS` defaults to fixed settings rather than the deck's (docs, low, S)

- `main.cpp:504, 510` default to depth 5 and budget 20 whatever the deck's `value_play` says, while the recipe path resolves them from the profile (330-347). Calling it without the two flags scores a policy the deck may not play. Default to the deck's settings, or print where each value came from, as the generator does. This changes unpinned scoring output.

### analyzer-19. The raw table is built as one JSON tree (inefficiency, medium, M)

- `write_raw_atomic` and `WriteRawSidecar` each hold a full JSON tree plus a full string copy. `SaveDeckProfile` was changed to stream for this reason: its comment puts about 789,000 entries at roughly 5 GB, enough to run a 10 GB machine out of memory. The raw has the same entry count and more fields per entry.
- Stream it: header first, then one entry at a time, as `SaveDeckProfile` does. Do it together with item 1, so there is a single writer to change. The merge writer (from 8132) should share it.
- Values identical; key order must be kept if the byte check is to pass. I did not measure the memory.

## Healthy, leave alone

- Resume and pooling gates: which field refused is printed, a rejected journal is renamed rather than overwritten, and wrong-setting pools are refused (`CompareRolloutCfg`, `PlayIdentityAllows`).
- `BucketPolicy.h`, `EquivProbe.h`, `ProbeCarryGate.h` and `SlowRollouts.h` are small and focused; the bucket policy has unit tests.
- `EquivalenceDiscovery.cpp` is clear, and the review mode follows the generator's own path.
- Merge-time tools that look unused but are not dead: `MTG_KEEP_SYNTH_*` (mulligan skill, `keep_reconstruct_ab.sh`), `MTG_MERGE_BOTTOM_FLOOR`, `MTG_KEEP_BOTTOM_SHRINK` (used for FiveColour), `MTG_KEEP_PRIOR_RAW` (adopted), `MTG_KEEP_RETAIN_*`.
- `MTG_KEEP_ROLLOUT_WALL_SEC` and the fail-out behind it do nothing at the default of 0. The comment records a USER ruling and says the switch is kept deliberately, so it is not a deletion candidate without asking.

## Coverage

- **Read closely:** `main.cpp`, `AnalyzerEngine.cpp`, `EquivalenceDiscovery.cpp`; in `ExhaustiveKeep.cpp` 2061-2735, 3195-3300, 3439-3860, 4018-4082, 5286-5480, 6864-7037, 1376-1526, 7885-8100; `KeepModelTrainer.cpp` 565 to about 960.
- **Skimmed (structure and greps only):** `ExhaustiveKeep.cpp` 1-1376, 1527-2060, 7064-7880; `KeepModelTrainer.cpp` elsewhere; `ExhaustiveKeep.h`; `BucketPolicy.h`; `mullgen.sh`.
- **Not reached:** the journal replay (4109-4500), the pool's producer, planner and worker (5480-6860), so no concurrency review; the offline simulator's arithmetic (7073-7388); `ProbeCarryGate.h` and `EquivProbe.h` in detail.
