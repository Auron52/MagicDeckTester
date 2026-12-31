# Check of scripts_a.md

Read-only check against the snapshot. Paths are relative to it. Nothing was built and no engine was run.
"Confirmed" means the code says what the finding says; no behaviour was reproduced by a run.

**Main results**
- Finding 2 has the wrong mechanism. The real defect is worse: every full `analyze_deck.py` run replaces the whole profile.
- Finding 13 misses that the user set the auto-adopt policy (2026-07-17), and one of its claims is false.
- Finding 18's truncation fix, as worded, would erase the old validation report on a refused run.
- Finding 4 is overstated: CLAUDE.md explicitly allows this build route.
- The deletion lists (6, 7, 8) hold up. One script should move to "judge first": `mine_play_patterns.py`.

## Verdicts

### 1. mullgen_progress: CONFIRMED (medium, not high)
- `mullgen.sh:105-106` builds KEY with `tr -c 'A-Za-z0-9._-' '_'`; `mullgen_progress.py:97` uses the raw folder name. With no log, `frozen` is None and l.81-83 prints 100%.
- A folder with a space triggers it, and so do variant folders (`decks/X/v1-y` has KEY `X_v1-y`).
- It is a display tool. The skill's use of it (the sub-cell R histogram, `mulligan-profile.md:465`) reads the journal and is not affected. That is why I rate it medium.

### 2. analyze_deck erases profile rules: CORRECTED (keep high, different bug)
- The `except: pass` at `analyze_deck.py:486-500` is real but almost unreachable with a damaged file. `Main` runs the C++ analyzer first (l.1424), and `src/analyzer/main.cpp:1080-1084` has already overwritten the same `<deck>.profile.json`.
- That overwrite is the defect:
  - `AnalyzerEngine::OptimizeMulligan` starts from a new `MulliganProfile` (AnalyzerEngine.cpp, "CARD-SCORES-ONLY baseline"); the existing file is never read.
  - `DeckProfileToJson` writes only version, mulligan, search_leaf_*, card_scores, hand_score_threshold, keep_model and exhaustive_keep. It never writes `value_play`.
- So re-analysing a deck that has a profile silently drops:
  - its hand-set mulligan rules;
  - the `value_play` generation keys that `derive_mullgen_setting.py:113-125` stores there when there is no sidecar. The next `mullgen.sh run` must then screen the setting again.
- `UpdateDeckProfile` then merges card scores into the file that was just replaced, so its "merge" protects nothing.
- `.constraints` files are separate and safe (`MulliganProfileIO.h:798-801`). Committed profiles can be recovered from git.
- **Change:** load the existing profile first and replace only `card_scores` and `hand_score_threshold`, or have the analyzer stop writing the file and let Python merge. Refuse on an unreadable file and write through a temp file. Fixing only the `except` leaves the loss in place.
- **Play impact:** the tool change moves no play, but it changes what the next re-analysis writes. Effort S-M.

### 3. _ShedCensus unlimited budget: CONFIRMED (medium)
- The job at l.1066-1070 has `depth` and no `budget_ms`. `ResolvePlaySettings` returns budget 0 when a depth is given and the budget is not.
- The evidence run (l.1178) and the outcome A/B (l.1277) both pass `budget_ms: 10`, so this is an omission.
- It runs only when 400 evidence games gave no labelled discard, for 40 games.

### 4. Raw cmake in analyze_deck: CORRECTED (low to medium)
- True: it calls `cmake --build` with no target, so it also builds `mtg-test`; it ignores `MTG_BUILD_JOBS`; it returns False when `build/` is missing.
- Overstated: CLAUDE.md's build section names this script and accepts the route ("rebuilds via the same multi-config `build/` tree (always optimized)"). There is no -O0 risk.
- "Every documented invocation passes `--no-rebuild`" is wrong. The skill's Stage 4 does. CLAUDE.md's Deck Analysis section ("to build and run") and the script's own usage text do not.
- The case for changing it is cost and memory (hundreds of test files compiled on a small box), not a rule breach. Update the CLAUDE.md sentence with it.
- `--games` in the docstring with no argument: confirmed.

### 5. Live pipeline code in the attic: CONFIRMED
- All five `valueleaf.sh` call sites and the 3,170-line total are right.
- The report misses one live site. `valueleaf.sh:1079-1080` runs `sys.path.insert(0, "scripts/attic")` and imports `train_eval_model` in inline Python. A grep for `attic/` (with the slash) does not show it. If it is not updated, staging fails after training and the deck is skipped.
- `attic/xover_cell_isolate.py:16` imports the matrix script; it goes with finding 6.
- No file under `.claude` contains "attic", so the skills need no path edit.

### 6. Rest of the attic: CONFIRMED
- 64 entries, four of them live. 7,149 - 3,170 = 3,979 lines.
- I compared every `MTG_*` name in the attic with `src`: the same 16 non-live scripts name a removed flag.
- Do it after 5, and after `hinata_valueleaf_pipeline.sh` goes, since that calls `valueleaf_score_rows.py`.

### 7. One-off scripts: CONFIRMED, with corrections
- 4,355 lines. I searched each name over src, scripts, test, tools, docs, `.claude`, CMakeLists.txt and `.github`. No runnable caller outside the list. The mentions in `mullgen.sh`, `GoldFishRunner.cpp` and `test/regression_cases.sh:2319` are comments.
- **Move `mine_play_patterns.py` to "judge before deleting".** Its header calls it the first stage of a heuristics loop by "user direction, 2026-08-12".
- `fungus_slowgame_profile.sh`: `MTG_UNIT_SITES` appears only in an echoed hint (l.108), so that does not break it. The hard-coded missing checkout (l.27) does. Still deletable.
- `mullgen_memwatch.sh`: the wrong-target kill is confirmed.
- `esc_train_gate.py`: keeping it with the engine gate is right; `TurnSolver.cpp:155899` names it.

### 8. Six experiment directories: CONFIRMED, minor corrections
- File and line counts match (3,961 lines).
- `run_batch.sh` exists four times, not three. Three use `--threads 6`; `burn_order_ab` uses 20.
- Hard-coded worktree or box-lock paths are in 41 files across four directories. `burn_volley_ab` and `depletion_hold_ab` have none.
- `depletion_hold_ab` must stay: `depletion-hold.md` says "adoption is the USER's" and lists the A/B as owed.
- `docs/design/enchanted-evening-parked.md:172-176` lists these scripts as places to update if that deck returns; trim it in the same change.

### 9. index_carry: CONFIRMED
- The eight unlisted files and the `TurnSolver.cpp` drift are there, so the guard always refuses.
- The removal list omits `src/core/Library.h:239-254, 336`. Every public library read (`front`, `operator[]`, `begin`) calls `indexcarry::Note*`, which loads a thread-local pointer and tests it, in every game, for a feature that cannot be switched on usefully. That strengthens the case. The cost is not measured.
- `RawAt` itself must stay or become plain access: it has callers in 12 files.
- It is the user's own idea (2026-10-13), so it is rightly put to the user.

### 10. audit_viewer_decisions: CONFIRMED, one error
- I recomputed the tables with a parser: 1,122 cards, 1,293 parameters, the same 20 uncovered names, the same four stale inert keys, `cant_be_countered` at 1970 and 2077, `is_equipment` in two tables.
- Wrong: the binary is not fixed. Line 57 is `os.environ.get("MTG_BIN", "./build/Release/mtg")`. Only the default is relative and skips the PGO choice.
- The per-deck guard is a hard failure, so an uncovered parameter cannot ship unnoticed in a deck that is audited. The gain is earlier detection: medium.

### 11. Decklist parsers: CORRECTED (the refactor stands)
- "Only `analyze_deck` maps alias names" is wrong: `audit_viewer_decisions.load_deck_cards` also maps `scryfall_name` to `name`. `keep_margin` and `keep_delta` do not.
- Confirmed: that function includes the `.txt` sideboard and excludes the `.cod` one.
- `keep_delta`'s `.txt` branch is worse than stated. A card on two lines is also appended to `order` twice, so the output list writes the last count twice.
- `combo_off_sweep` and `aa_combo_off_sweep` are deliberately independent oracles. Sharing only the deck reader is fine.

### 12. Batch output parsing: CONFIRMED, counts approximate
- My greps: 31 files with a `played=` parser, 12 with `[win]`, 15 with SLOW-GAME, 12 definitions of `read_wins`.
- Two of the three "byte-identical" copies are identical; the third differs only by a docstring.
- The loss constant 9 in `analyze_deck.py` is correct today: its manifests set no `max_turns`, and the default is 8 (`BatchRunner.cpp:871`). It is a trap, not a live bug.

### 13. auto_heuristics: CORRECTED
- "`--parse-file` also writes the ledger" is false. `evaluate()` sets `adopted` only when `parse_text is None`, so offline scoring never reaches `record_adoption`.
- The adopt-then-review policy is the user's: `docs/design/deck-onboarding-hardening.md:31-40`, "Heuristic policy (user, 2026-07-17): a heuristic that tests well auto-adopts -- no approval needed". CLAUDE.md's later rule (2026-10-04) and its summary of the heuristic skill point the other way.
- So this is two user rulings in conflict. Ask which one stands; do not delete on an agent's reading.
- Fair grounds for deletion if the user agrees: one registered experiment, no ledger, no adoption, and one tier run per variant.

### 14. Card cost audit: CONFIRMED
- The reference has 1,116 entries. The only cards missing from it are six costless tokens. Six cards have cascade.
- The user's 2026-12-04 arrangement is quoted in the script header, so it is their decision.
- Keep the "did not run" result for a card missing from the reference; an offline gate must not pass one silently.

### 15. Hard-coded paths: CONFIRMED
- `canon_audit.sh:25-26` and `hand_entry_census.sh:20-21` use `set -u` with no `-e` and an unchecked `cd` to a directory that is absent on this machine.
- CLAUDE.md's worktree rule names that same directory as the repo, so it may exist in another container. That is one more reason to use a relative `cd`.

### 16. Binary and thread choice: CORRECTED (list too long)
- Remove from the list:
  - `leaf_tiebreak_check.py` already uses `engine_bin()`; the match is its error text.
  - `audit_viewer_decisions.py` honours `MTG_BIN`.
  - `analyze_earliest_wins.py` and `defer_ab_report.py` only print a command.
- Really fixed: `board_exposure.py:137`, `keep_delta.py:45`, `mullgen_label_concentration.py:30`, `canon_audit.sh:33`, `hand_entry_census.sh:28`, `lever_sweep.sh:29`, `mine_heuristics.sh:40`.
- The `os.cpu_count()` sites are right. `tourney_*`, `ref_promote.py` and `ref_review.py` have the same pattern outside this range.

### 17. Box locks: CONFIRMED
- `box_lane.sh:4` names `build/scratch/claude_box.lock`, a third path beside the two in tooling 7.
- `heavy_run.sh` needs 13 GB available, so on an 11 GB box a tail never hands the lock on. The job is safe; the queue just waits longer.

### 18. mullgen.sh clean-up: CORRECTED (one fix is unsafe as worded)
- Confirmed: the backup path is logged and then erased by `: > "$REPORT"`. It still reaches stdout, so it is lost only from the file.
- Do not "truncate before the first log". The preflight can exit 3 after that point, and a refused run would then wipe the previous VALIDATION.txt. CLAUDE.md describes refusing before the report is truncated. Keep the truncation where it is and log the backup path again after it.
- Confirmed: `want` only ever holds depth and budget_ms, so the `k == "R"` branch is dead, and the text about R contradicts the comment above it.
- Confirmed: `membudget.sh` is comments and a `:`, sourced twice.

### 19. Opponent pool check: CONFIRMED
- No test, script, CMake file or workflow calls `--check`.
- Wired into a tier as a hard failure, it would fail on any edit to one of the 50 lists, and the refresh can move play. Make it advisory, or run it in the periodic overnight.

### 20. Smaller items: CONFIRMED, one correction
- Confirmed: the PermissionError case in `DeckLock`, `LoadCardEntry` reading the file twice per card, `discover_k` ignoring the return code.
- The staged path is written at well over seven places in `valueleaf.sh` (a grep gives about 17 code lines). "Seven" is copied from an old docstring in `deck_registry.py:134`, so budget for more.

## Against the first review
No finding only repeats it. 17 and 18 extend tooling 7, 1 and 2; 13 extends providers.md.

## Not checked
- The "last changed" dates, and the timing figures in 14 and 20.
- `CheckExistingCoverage`'s stated limitation (20).
- Anything that needs `decks/`, which is not in the snapshot.
- The bodies of most one-off scripts: like the reviewer, I relied on their having no caller.
