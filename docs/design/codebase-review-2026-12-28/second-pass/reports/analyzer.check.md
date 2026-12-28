# Check of `analyzer.md`

Checked against the snapshot by reading and grepping; nothing was built or run. The snapshot has no `decks/`, so deck counts were re-read from commit `4df8cc9d7` with `git show`.
None of the 19 items repeats the first review. Result: 10 confirmed, 9 corrected, 0 refuted. The corrections that change what to do are 3, 7, 9, 11, 13, 14 and 19.

## Corrections that change the advice

### analyzer-3: worse than stated, and the proposed fix (c) would not work
- **The documented route triggers it, not only a typo.** `scripts/analyze_deck.py:816-831` runs `mtg-analyze <deck> --cards-json ...` with no mode. The binary overwrites `<deck>.profile.json` (`main.cpp:1084`), and only afterwards
  does `UpdateDeckProfile` (`analyze_deck.py:486-498`) merge card scores into the already overwritten file. Re-analysing any of the 48 decks with a `value_play` block therefore drops it. In the two I opened (Walls, Blood Sun) that block holds `expected_buckets`, `mull_gen_depth` and `mull_gen_budget_ms`.
- **It has already cost a run.** `scripts/mirrorwing_overnight.sh:59-62` records a bare run replacing a staged deck's card scores on 2026-08-17.
- **Fix (c) as written still loses the block.** `DeckProfileToJson` (`MulliganProfileIO.h:480-516`) and the streaming branch of `SaveDeckProfile` never write `value_play`; the only uses of that key in the file are reads (717, 1384).
  Loading the profile, replacing `card_scores` and saving would drop it too. Merge at JSON level: parse the existing file, replace the computed keys, write to a temp file, rename. (Or add `value_play` to the writer, which also changes generated profiles.)
- **`--force` needs a matching change** in `analyze_deck.py`, or every re-analysis starts failing.
- The option-loop defect and the missing `--gen-mulligan` usage line are as described. Counts: 48 `value_play` blocks and three `keep_model` profiles confirmed; I count 96 play profiles, not 97.

### analyzer-7: the generic rules cannot express this predicate
- The report left this open. `BucketPolicy.h:74` defines eligibility as "at least one of `cards`, and for every `requires` key at least one listed card". `ConditionalAliasKey` then folds the members together.
- The Blood Sun predicate (`ExhaustiveKeep.cpp:2590-2625`) also needs **counts** (`capacity >= 3`, `normal >= 2`, `two_black`), **absence** (`h[sun] == 0`, no Fastbond) and an **OR** of two cases. `extra_vale_ok` keeps the first Vale and folds only the rest.
- So "has a generic replacement" is wrong. The choices are: extend the rule language, accept a narrower rule, or drop the alias. `Blood Sun.buckets.json` already exists (one `keep_apart` pair, one `merge` pair, no `conditional_merge`).
- Status "unfinished, not rejected" is right. The design doc calls it an opt-in route that avoids 123,346 of 528,756 cells, so deletion has a real cost. The "not ready to ship" quote is accurate (line 13).

### analyzer-9: one of the eleven is not scheduling-only, and several "old branches" are live fallbacks
- **`MTG_KEEP_SPEC_UNLATCH` can change the table.** Its comment (5960-5969) and `keepgen-barrier-free-2026-10-18.md:225` both say a run is "not byte-reproducible across schedules". The default follows a USER quote (2026-10-20), so the setting is decided, but `=0` is the only way back to the reproducible schedule. Treat it separately.
- **Fallback code that must stay when the flag goes:**
  - `pre_on` is also false when the cache would exceed 2 GB (5341-5342; the worker handles it at 5575).
  - `sub_spec_on` is also off under a rollout wall or the execution trace (5463).
  - `wave_async` is also gated on `sub_refine_on` (6077).
  - A one-rollout batch still takes the serial path when splitting is on (6016).
- **The two `_VERIFY` switches do not replace the A/B.** They prove a memo value equals a fresh roll. They say nothing about feed order, unlatching or the async wave.
- The design doc does call the feed and skip switches (E1-E3) byte-identical and measured it on one deck. The other ten can go, keeping the fallbacks above. Effort is M at least, and few whole branches disappear.

### analyzer-11: two of the five blocks do not "run instead of a generation"
- Replay, bench and retention verify do return early (`return; // diagnostic`, 3690, 3844, 4737). Together they are about 636 lines, and they are the easy first step.
- The progress monitor (`SlowMonitor`, started at about 2320) and the alias construction (2536-2733) run as part of a **normal** generation; the alias block returns only in count-only mode. They can still move, but not on the stated reasoning. The alias block fills state that `run_one` reads.
- Size confirmed: 5,004 lines inclusive = 3,408 code, 1,524 comment, 72 blank, with 68 lines containing `[&]`. The backlog doc's 1,548 is confirmed (line 272).

### analyzer-13: one `ParallelFor` is dead, not duplicated
- `grep ParallelFor src` finds calls only at `KeepModelTrainer.cpp:601, 636`. The copy at `AnalyzerEngine.cpp:88-109` has **no caller**, only a comment that mentions it. Delete it now, about 30 lines with its comment. If item 5 goes ahead, the other copy goes too.
- The nine hand-written pools are confirmed at the listed lines.

### analyzer-14: one function with that signature does not fit all eight sites
- Lines 1291 and 1311 use the raw standard error with no shrinking. 7331 uses the simulator's own `floorSD`. 5133 gets its value from `gse`. 7861 uses the floor count, not `n`. Use two helpers: `ShrunkSe(...)` and `FlipProb(distance, se)`.
- `se_prior = 8.0` is hard-coded in **four** merge places, not one: 7097, 7695, 7786, 7952.
- "Read it from the raw's stamped schedule" works for generated raws, but the merge output (8111-8125) stamps the rollout config and **not** the schedule config. A chained merge would find nothing, so the merge must check and re-stamp it.
- The tie difference matters at one site only (8005). At 8059 a tie has already been skipped by `V <= thr`.

### analyzer-19: "header first" would fail the byte check
- `keepgen_check.sh` compares the raw as text (its `norm` only masks `engine_fp`), and nlohmann writes object keys in sorted order: `buckets`, `meta`, `sizes`. A streaming writer must emit that order.
- The duplicate tree-plus-string cost is confirmed. The peak falls after the file has been truncated (see item 1), which is the better argument for this item. Readers of the raw were not checked, so their memory use may still bound what a merge can handle.

## Smaller corrections

- **analyzer-2.** Mechanism confirmed; severity is medium. From `mullgen.sh` most of the listed paths cannot happen: `max_mull` is fixed at 6, the recipes set R to 30 or 40, and the fail-out needs `MTG_KEEP_ROLLOUT_WALL_SEC`, default 0. Reachable are the mixed journal from a third engine and a failed profile or raw write.
  Add the merge's own aborts (7396 no inputs, 7606 nothing compatible), which also exit 0. The count-only and diagnostic returns must stay 0.
- **analyzer-8.** Confirmed, with one missed reader: `.claude/skills/analyze-deck.md:386` tells the agent to review `analysis.mulligan_flags`. Edit that line too. Also dead and not listed: `AnalyzerEngine::AverageWinTurn` (`AnalyzerEngine.cpp:116`, `.h:59`), which has no caller in `src` or `test`.
- **analyzer-10.** The 157 names and the 15 flags are confirmed. A sixteenth was missed: `MTG_EQUIV_SIG_OUT` (`main.cpp:977`). It is documented in code and useful for reviewing buckets, so keep it. `MTG_KEEP_FLIP_SWEEP` is default ON, unlike the others in its row.

## Confirmed as written

- **analyzer-1.** `ofstream` at 1523 truncates before `root.dump()` runs, there is no check after the write, and the journal is already gone (6912). Two refinements. Until 1523 the first safe raw is intact, but it carries an empty `play_digest`, so a crash in the report stage leaves a raw without its play identity.
  And because the dump happens after truncation, the memory peak falls inside the unsafe window. Severity high is fair.
- **analyzer-4.** One definition, no call; the remaining mentions are comments (2783, 4910) that should be updated. `rollouts_done` has no other reader. `Task` is used at 4870 and later.
- **analyzer-5.** No caller outside the four test scripts; the 956-line script total is exact. Also orphaned: `test/keepmodel_turnregret.py`, which only reads `keepmodel_overnight` output. The runtime reader must stay, as the report says: `deck_compare.py:65` and `deck-screening.md:311` describe Burn's `keep_model` as live. Asking the USER first is right.
- **analyzer-6.** Both modes open only the unzipped name; 84 tables are `.gz` and exactly the three named decks are unzipped. K = 0 does give an empty opening hand. `MTG_LOG_HAND` is also the worked example in `coding-conventions.md:34`, so replace that example.
- **analyzer-12.** The copies are equivalent in library removal order. Note that `MTG_SCORE_STABLE_PAIR_DRAWS` uses a different shuffle and `MTG_LOG_HAND` assigns card numbers before dealing; both differences vanish if items 6 and 10 are taken.
- **analyzer-15.** 49 in `.cpp` files, 36 `getenv` in `main.cpp`, both `env_int` lambdas and six `MTG_EQUIV_DEPTH` reads all confirmed. Invalid text changes meaning (`atoi` gives 0, `EnvInt` the default), which is an improvement.
- **analyzer-16.** Confirmed. `ExhaustiveKeep.h` is included only by `main.cpp` and `ExhaustiveKeep.cpp`, so removing the fields is safe.
- **analyzer-17.** Confirmed at 693 against 627.
- **analyzer-18.** Confirmed, but low impact. `derive_mullgen_setting.py`, `mullgen_label_concentration.py`, `mullgen_isocost.sh` and `mullgen_cost_probe.sh` pass both settings. `keep_delta.py:173-177` always passes depth but leaves the budget out when the caller gives none, so it is the one script that would change.

## Not checked
The claim that `process_tasks` lost its last caller in `b3b8d4975`, the seven-minute run time, and the concurrency behaviour of the pool.
