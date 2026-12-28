# Check of scripts_b.md

Static check against the snapshot: nothing was built or run. Paths are relative to the snapshot. "Confirmed" means I read the cited code or repeated the count.
All 20 findings have a real core. Nine need corrections before anyone acts on them; items 4 and 19 change most.

## Corrections that change what to do

### 4. Scripts that set deleted flags: the list is right, "so their arms are identical" is mostly wrong
All eleven named flags, and `MTG_BP_CANON_CONT/_REC/_RECROOT/_ROLLOUT`, are absent as quoted names in `src/`. What then happens differs by script:

| Scripts | What really happens |
|---|---|
| `test/ab_overnight.sh`, `fd_overnight_ab.sh`, `fd_quick_ab.sh` | **The arms still differ.** The baseline arm sets `MTG_LEGACY_SEARCH=1`, which is live (`src/ai/AIEngine.cpp:580`; `TurnSolver.cpp:99226, 100053, 100468`). `MTG_FULL_DEPTH=1` is redundant because full depth became the default (comment at `AIEngine.cpp:573-579`). These are finished A/Bs, not broken ones. |
| `gen_canon_gate.py`, `gen_ef_gate.py`, `gen_soundrecipe_gate.py`, `gen_tight_gate.py`, `dig_choice_ab/make_dig_ab.py`, `make_twinlast_ab.py` | They write the flag into a job's `"flags"` block. `src/runner/BatchRunner.cpp:975-988` **throws** on a name that is not a per-job lever. The run stops loudly; it cannot read as "no effect". (For `make_dig_ab.py` only when the `fivecolour` extra arm is included.) |
| `test/discard_pick_bound.sh`, `test/probe_replicate_ab.py` | Identical arms, as reported. |
| `wall_probe.sh`, `units_probe.sh`, `lever_sweep.sh`, `dig_choice_ab/g1106_all.sh` | Environment flags, silently ignored, but most arms also set live flags. `lever_sweep.sh:37`'s "all" arm has four live flags and one dead. |
| `scripts/fungus_slowgame_profile.sh:108` | Only prints the flag in a hint. One-line text fix. |
| `scripts/stompy_order_counterexamples.py` | Reads old logs; sets nothing. |

**Missed:** `scripts/paysac_rank_sweep.sh` uses `MTG_PAYSAC_RANK`, also gone from `src/`. It is already on the item 6 list.

**The proposed guard needs an allow-list.** The warning covers every unknown `MTG_*` variable in the environment. The registry whitelists `MTG_BIN` (`cmake/FlagRegistry.cmake`), and `MTG_PGO` is quoted in `BatchRunner.cpp:1146`. But 22 script-side names are read by live tools and unknown to the engine, for example `MTG_PGO_REQUIRE`, `MTG_GEN_PGO`, `MTG_ALLOW_UNTESTED_DECK`, `MTG_HEAVY_LOCK`, `MTG_EXPLAIN_CAP`, `MTG_VLQ_ROWS_THREADS`. Failing on any `[flags] WARNING` would stop a legitimate run that exports one. Whitelist them in `FlagRegistry.cmake` beside `MTG_BIN` first.

### 19. Attic: do not move only two files, and the "dangling" examples are wrong
- `scripts/valueleaf.sh` uses **four** attic files, not two: `train_eval_gbdt.py` (:1073), `train_eval_model.py` (:1080), `valueleaf_depth_matrix.py` (:1154, :1191) and `valueleaf_table_to_metadata.py` (:1261, :1301). `hinata_valueleaf_pipeline.sh:195` also uses `valueleaf_score_rows.py`. Moving two and then cleaning the attic would still break the generator.
- All three examples of names that "no longer resolve" are bad. `valueleaf_table_to_metadata.py` and `ref_line_replay.py` exist in `scripts/attic/`; `tier_helper.py` appears only as a name inside `test/push_queue_test.py`. I did not recount the total of 54; treat it as unverified.
- Confirmed: 1,146 comment lines in `regression_cases.sh`, 887 in `valueleaf.sh`; 63 Python files (8,376 lines) in `docs/design/`; `GATED_CURRENCY = "ms"` (`suite_gate.py:155`) under a docstring of about 125 lines.

### 9. regression.sh: confirmed, slightly worse than stated, and the .diff fix is incomplete
- An aborted run leaves an empty results file (created before the batch). A later `--accept` passes the existence check at `:177`, rewrites the GT header with today's HEAD, **and installs the aborted run's binary as the baseline** (`:286-290`).
- Deleting `mtg.run.diff` at snapshot time is not enough. Accept copies the diff only if it exists and never removes an old `logs/snapshots/<mode>-baseline.diff`, so a stale one survives. Remove it there too.
- `explain_game.py:149-164` applies any `.diff` without reading `git_state`: confirmed. If the stale patch no longer applies, it raises instead, so the wrong-card-data case needs a patch that still applies.
- No `flock` in `regression.sh`: confirmed. Put the lock on the build volume rather than the 9p `test/logs`. `--both --accept` re-invokes the script per tier, so the parent must not hold it.

### 5. `test/` deletions: totals exact (323 + 1,371 + 1,086); four entries need care
- **Take `valueleaf_scale_ab.sh` (94 lines) off the list until someone decides.** It is a general tool for checking a staged value leaf on fresh seeds, sources `harness.sh`, and takes any deck. Unreferenced, but neither finished nor broken.
- `label_bench.sh` and `nowin_cache_check.sh` are also reusable correctness checks for the label path, by their headers. Deletable if nobody wants them, but not "finished A/Bs".
- `keepmodel_overnight.sh` defaults to the current per-deck layout (`decks/Slivers/Slivers.txt`), so "flat paths" does not describe it. Its chain driver and callers are dead, so it can go with them.
- Group a: the missing `exhaustive_chunked_gen.sh` is named by three of the five scripts, and also by `mulligan-profile.md` (known from the first review, tooling 12).
- No live code calls anything in a, b or c. `keepmodel_burn_confound.sh` is cited by the skill, as the report says.

### 16. Pooling the changed-game audit: right idea, omits the time limit
`explain_game.py:165-176` gives each single-game replay its own limit (`MTG_EXPLAIN_TIMEOUT_SECONDS`, default 90 s) because one Merfolk game hung a tier's audit. A pooled batch loses that. Use a per-job `abandon_units` ceiling or keep separate processes in a small pool, which is simpler. The baseline arm also needs its own `--cards-json` and replay environment; one manifest per binary allows that. The 540 s and 600 s figures were not re-verified.

### 13. viewer_checks.sh: five of the fourteen "missed" checks are not omissions
None of the fourteen is called by it: confirmed. But:
- `viewer_plan_space_check.py` has a header section "WHY IT IS NOT IN test/viewer_checks.sh" (minutes, not seconds).
- `viewer_step_latency.py` is a CPU-time measurement, not a pass/fail check.
- `viewer_cycle_seed_valve_check` and `viewer_menu_prefix_check` need two binaries (the report says so); `viewer_cycle_pin_check` documents a binary path as its argument.

So about nine are candidates. `--help` prints lines 2-26 while usage is at 81-84: confirmed. Missing tools do print SKIP in several places (for example `:189`, `:223`, `:516`); the silent case is a missing or renamed check file.

### 2. confound_gate_check.sh: confirmed; the suggested replacement citation has the same flaw
The unquoted `$ARGS`, mode 1 default, unchecked exit code and cache reuse are all as described. But the comment at `test/keepmodel_exhaustive_ab.sh:10` also tells the reader to set `MTG_CONFOUND_BOTTOM=1`. Correct that to 3 in the same change, or the skill will again point at mode-1 advice.

### 12. Client library: confirmed, nine importers, but not nine live ones
The nine files import it. One, `test/bloodsun_reference_firstturn.py`, is on this report's own deletion list (5c), and `scripts/cantrip_rec_diag.py` looks like a one-off diagnostic. About seven are live. The refactor still makes sense.

## Confirmed, with small notes

- **1.** `vol_stage.py:34` hard-codes `/workspaces/MagicDeckTester2/build/runs`. That directory does not exist here, `findmnt` gives `overlay` for `/workspaces` and `ext4` for `/workspaces/MagicDeckTester/build`, and the guard passes overlay. It is correct on a machine whose checkout is named `MagicDeckTester2`, so derive the path, do not just rename it. `test/combo_off_frames.py:30` and several one-off scripts carry the same name.
- **3.** The eleven files exist and no code runs them. `deck_case_resolution_check.py` is mentioned in a comment in `viewer_protocol_check.py:288`, not called. I found no engine use in the "engine-free" ones by grep and headers; I did not run them. `push_queue_test.py` builds throwaway git repos, so it is slower than the rest.
- **6.** Line counts match (6,798). `wall_probe.sh` and `units_probe.sh` are named in comments in `src/ai/EngineFlags.h` and `TurnSolver.cpp`; fix those when deleting. Nine `wk_` shell files `cd` to the primary checkout, not eight. `site9_post_gen_gates.sh` is broken here: it `cd`s to `MagicDeckTester2`.
- **7.** Confirmed: ground-truth win files have three columns, so `$4` is the new file's game index. The `oldWon` column is still right; everything using `$4`, including the verdict, is not.
- **8.** Confirmed: removal comment at `AIEngine.cpp:6545`; the skill still teaches it at `analyze-deck.md:834`. The two guardrails after the loop ("count is not cost", "blind d0 validates only information-adding rules") are general lessons. Keep them when removing the step.
- **10.** Confirmed: four scripts unpack exactly five fields and eight rows have six (seven in REGRESSION_CASES, one in OVERNIGHT_CASES), so a run over smoke rows only would not fail. The substring "in suite" test at `verify_deck.py:646` affects disclosure text only; the real gate at `:499-530` parses properly.
- **11.** Pattern confirmed. My looser counts were 29 (`.wins`), 36 (`[win]`) and 61 (`played=`) against 25, 28 and 64, so treat them as approximate. `h_wins_diff` skips unmatched games without a message: confirmed.
- **14.** Over all of `test/` and `scripts/` I count 182 files naming `build/Release/mtg`, 174 without a resolver (26 of those mention `MTG_BIN`). The report's 117/112 covers only its own range. `scenarios.sh` already honours `MTG_BIN`.
- **15.** Confirmed. The script's comment says it must use the run's binary, and it calls `harness_bin`. A user-set `MTG_BIN` should still win over the snapshot.
- **17.** Confirmed by reading: the pattern has no space, `test/lib/*.sh` includes the script itself, and `test/*.py` is not scanned.
- **18.** Second route confirmed: `phase_freeze` returns early once marked, `check_freeze` never builds, and `play_fingerprint` runs whatever `harness_bin` returns. It needs `MTG_PGO=0`, a failed PGO build, or a dirty `src/`; by default `harness_pgo_ensure` (`valueleaf.sh:1764`) rebuilds first. On the third lock: `box_lane.sh` names `claude_box.lock` only in comments and no committed script takes it, so this is a documentation conflict, not a third lock in code.
- **20.** Batch exit codes 1-127 are never reported, and measured cost overrides the Hinata weight: both confirmed. The weight still applies to a new Hinata row with no measurement, so it is a fallback, not dead code. 873 fixtures: confirmed in the shrines-rb worktree. The primary checkout's older timing file (797 fixtures) puts the top nine at 34% of the summed time, in line with the report.

## Not checked
Whether each finished A/B's lever still awaits a USER decision; the 540/600 s audit timings; the "about 48" paired-t count; group 5d.
