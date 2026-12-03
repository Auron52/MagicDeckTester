# Handoff to Claude: integrate Boars breakpoint-search memory fix (2026-11-17)

## User direction and repository state

The user wants this change integrated, but **does not want the Boars value-leaf generation running now**: run individual tests only. Do not restart `scripts/valueleaf.sh run decks/Boars` as part of this handoff. The earlier request was to diagnose and fix the memory growth, rather than lower the production worker count.

The implementation is committed as `4d8ab5f23` on local branch `fix/boars-devseq-memory`, in worktree `/tmp/mdt-boars-devseq`. The branch is also on origin, but both agents share this repository; no fetch is needed. The implementation and detailed measurements are in `docs/design/boars-valueleaf-memory-2026-11-17.md` in that worktree. It is not merged into the shared branch or adopted as ground truth.

The primary checkout `/workspaces/MagicDeckTester2` is on `phase-1-2-deck-analyzer` and has unrelated changes from other work, including untracked `references/Merfolk_Turns/`. Preserve those files. Use a clean integration worktree or carefully cherry-pick only `4d8ab5f23`; do not reset or clean the primary checkout. This handoff document itself is intentionally in the primary checkout so Claude can find it immediately.

The frozen generation worktree is `/workspaces/MagicDeckTester2/.claude/worktrees/sunday-boars` at source commit `245c26f2a`. Its generated Boars profile and exhaustive keep table are the test inputs. Its saved rows are `logs/vlq_boars/rows/all.rows` (9,942 lines at handoff). Phase A is incomplete; its source code has not been changed, and no value-leaf or batch simulator process was running at handoff. Never mix rows from a new source revision into that frozen bank without an explicit compatibility decision.

## Why this change exists

Boars phase A was OOM-killed once. With 12 busy workers in the first attempt, total RSS grew from 3.6 GB at ten minutes to 18.1 GB at 80 minutes while the tracked FSL and plan pools stayed small. Isolated game `boars_rows_00000_115` (seed 900115, game index 115) ran for over five minutes with breakpoint deviation sequences on, but finished in about five seconds with `MTG_BP_DEV_SEQ=0`. Jemalloc attributed roughly 170 MB of live heap to breakpoint continuation derivation and 63 MB to growing wave vectors. This is actual search expansion.

The label ladder called `FSLineTail` directly, bypassing `FullSearchLine`'s two-pass compound-deviation search. A losing candidate could therefore expand a large compound wave before the ladder checked another candidate with a win at the same horizon.

Commit `4d8ab5f23` makes three related changes in `src/ai/TurnSolver.cpp`:

1. The earliest-only label ladder first probes the ordinary tree across the horizon for a witnessed win, then uses a suppressed first pass and dirty-cache handoff before compound search on unresolved candidates.
2. `BpWaveWalker` frees retired wave slots while retaining stable slot IDs and ordinary-slot duplicate guards.
3. The breakpoint continuation cache is capped at 128 entries during unbounded offline label search; ordinary play retains its 8,192-entry default, and `MTG_BP_ENUM_CACHE_CAP` remains an upper bound.

## Evidence already gathered

- Forty matched single-game Boars comparisons produced **190/190 identical value rows as a multiset and 40/40 identical game outcomes and play digests**. Row file order differed because jobs completed in a different order. The manifest is `/tmp/boars_fixcheck40.manifest.json`; logs and rows are `/tmp/boars_fixcheck40{,_base}.{log,rows}`. The new arm used the repaired Release binary; the baseline used the frozen PGO binary, so do not interpret their wall times as a speed A/B.
- An isolated seed-115 probe with the repaired code and cap 128 used about **81 MB RSS after seven minutes**, versus about **230 MB after eight minutes** for the original code with the same cap. Neither long-running arm finished during that probe. The frozen-profile single-game manifest is `/tmp/boars_mem_probe_frozen.manifest.json` (use this absolute-path manifest, not `/tmp/boars_mem_probe.manifest.json`, whose relative profile can select the wrong input from another worktree).
- The two Goblins compound-deviation witnesses, gi144 seed1330145 and gi3447 seed1343448 at depth 8 with unlimited budget, still won on turn 3.
- The 128-entry cache cap alone reproduced 46/46 rows and ten digests in a matched Boars sample and was about 20% faster than the old 8,192-entry default on that sample. A 16-entry cap also matched but was slower.
- `./build.sh release` completed for the new simulator, and `git diff --check` passed. The broad `mtg-test` build was stopped when host available memory dropped below 3 GB; focused breakpoint unit tests have **not** run against this commit. The full regression suite has **not** run. The commit is a validated WIP, not an adoption verdict.
- The repository reference-safety scan completed after the commit: 99 worktrees scanned, no unprotected reference games at that time. Recheck the current primary checkout before any worktree cleanup or session end.

## Integration work for Claude

1. Read `CLAUDE.md` and the applicable `.claude/skills/{mtg-ai,regression-testing,coding-conventions}.md`. Inspect `4d8ab5f23` and the detailed investigation document. Focus code review on the label ladder's cache handoff, early-win proof, and stable wave-slot IDs.
2. Build via `./build.sh` in a clean integration worktree when host memory permits. Run **focused individual** breakpoint tests from `test/unit/test_bp_dev_seq.cpp` and `test/unit/test_dev_seq_tail_skip.cpp`; do not launch a broad value-leaf job. If the unit binary needs a full compile, wait for enough host memory rather than trading the generator's worker count for a workaround.
3. Re-run only individual games needed to resolve any code-review or test failure. The frozen-profile seed-115 manifest above is the pathological memory repro. A one-game repro can use `MTG_DUMP_VALUE_ROWS=<scratch.rows> MTG_EVAL_ROWS_K=3 MTG_EVAL_ROWS_ROLLOUT=0 <binary> --batch /tmp/boars_mem_probe_frozen.manifest.json --threads 1`, with a wall/RSS guard. The 40-game manifest is existing evidence, not a request to repeat it by default.
4. Integrate the fix into the shared branch only after the focused tests and the repo's required regression/adoption checks. Read every changed game before accepting ground truth. Keep the frozen row bank separate; do not resume or regenerate the value leaf under the current user instruction.

The narrower `MTG_LABEL_HORIZON=2/3` alternatives were explored and are recorded in the investigation document. Horizon 2 moved 5 of 109 comparable labels later, so it was not adopted as a substitute for this fix.
