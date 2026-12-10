# Donate perf -- handoff to Codex (from perf agent #6, 2026-12-10 ~10:45 UTC)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/donate`, branch `donate-analysis` (LOCAL ONLY -- never push it;
the parent session owns pushes). Ledger: `docs/design/analysis-Donate.md`, sections "PERF + DTT axis", "PERF, part 2"
.. **"PERF, part 6"** (read parts 4, 5 and 6 first).

Another agent works in `.claude/worktrees/donate-buckets` (branch `donate-buckets`) and REBASES onto `donate-analysis`:
keep `donate-analysis` history linear -- only add commits on top, never amend/rewrite existing ones. Do not touch
DecisionProviders' Donate bucket code or the provider ranking hooks (that agent owns them).

## What the work is
Make Donate's search cheaper so the deck can pass the suite's 3x cost gate (worst searched depth/budget shape, ms/game,
vs Hinata, same pooled run; budget-0 rows excluded; method in `scripts/suite_gate.py --cost`, table
`test/suite_cost.json`). Current lever under test: `MTG_XTURN_M2_FOLD` (heurarm slot XTURN_M2_FOLD, DEFAULT ON, `=0`
off), the main-2 cross-list transposition fold in `src/ai/TurnSolver.cpp` (namespace `xtfold`, ~line 2094, and the
serve site in `SolveWithLookahead`'s candidate loop, search `xt_served`).

## Commits on donate-analysis (newest last)
- `715becc01` `MTG_NESTED_EXH_PUTBACK` adopted DEFAULT ON (agent #5). Final.
- `3f381cb9b` fold, first form (skip + memo taint). Superseded.
- `733ed98b6` WIP: fold SERVING form (agent #5). Validated by me: unit tests 4764/4764 fold on; fold off 4763/4764 with
  the one failure a TmpDir collision between two concurrent `mtg-test` processes (passes alone); scenarios 722/722 both.
- `6f743de55` agent #5's handoff.
- **NEW (mine, on top): WIP commit "fold: reuse dedup key, replay hit trace, serve clean records only"** -- see the hash
  with `git log --oneline -3`. Built (`./build.sh release -- --target mtg`), NOT yet measured, unit tests/scenarios NOT
  yet run on it. Touches `src/ai/TurnSolver.cpp`, `src/ai/TranspositionTable.h` (new observational
  `TranspositionTable::t_store_refusals`), ledger part 6, this file.

## Fold verdict so far
The serving form (733ed98b6) is play- and unit-identical on every game measured, but it REMOVES NO WORK -- it ADDS
~1-2% instructions:
- Verify (6 games): all 269,786 served duplicates, re-rolled with the fold off, cost 0 units and moved no watermark --
  they were leaf-table HITS (the earlier rollout stored its clean result). A serve therefore saves only one BuildSimKey
  (~5.4K instructions) + one lookup.
- The fold built `BuildDedupKey` a second time for every armed main-2 candidate (2.33M builds for 270K serves).
  Callgrind: s5038 gi33 d3 b10 16.256G -> 16.434G Ir (+1.10%); s2014 gi12 d3 b10 100.398G -> 102.499G (+2.09%);
  `BuildDedupKey` inclusive 2.31G -> 4.42G.
- Also not a structural identity: `BuildSimKeyBase` bills one `workctr::kSimKey` to the PRICED meter the armed decision
  ceiling reads (`MTG_DECISION_PRICED_X`, default 100) and bumps `combatpin::t_reads`; the extra key build added both,
  and a serve skipped the hit's.
- The new WIP commit fixes all three (reuse the dedup key / muted where dedup is off; serve replays `kSimKey` +
  combat-pin read + TT telemetry; only CLEAN records served -- exactly the leaf table's store watermark incl. refused
  stores; `tt != nullptr`). Expected ~-1% Ir on g12. **If the measured saving is ~0 or worse, the fold has no work to
  remove (the leaf table already serves these duplicates): delete it (both forms, the heurarm slot, the verify flag)
  rather than keep a default-ON lever that buys nothing** -- an agent's own dead lever gets deleted (CLAUDE.md).

## Remaining, in order
1. Validate the WIP commit: `MTG_BUILD_JOBS=4 ./build.sh release -- --target mtg mtg-test`, then
   `./build/Release/mtg-test` with default and with `MTG_XTURN_M2_FOLD=0` -- run them ONE AFTER THE OTHER (two
   concurrent `mtg-test` processes collide in the keep-table TmpDir) -- and `SCEN_JOBS=2 bash test/scenarios.sh` both
   ways (from the worktree root).
2. 6-game verify on the new binary: copy `build/Release/mtg` to `build/scratch/claude-donate/mtg.xf4`, then
   `MTG_XTURN_M2_FOLD_VERIFY=1 MTG_ROLLOUT_STATS=1 MTG_SLOW_GAME_MS=1 mtg.xf4 --batch build/scratch/claude-donate/v3/V.json --threads 2`
   and the plain serving run on `v3/F.json` (same env minus VERIFY). Expect in the `[xtfold]` line: MISMATCH=0,
   servable_charged=0, servable_moved_marks=0, served ~269,786; units per game identical to A
   (g12 344,162 / g29 1,002,758 / gi15 2,111,639 / gi49 1,203,057 / gi33 d5 124,953 / gi33 d3 94,403; win turns
   6/5/8/7/6/6).
3. Callgrind, 1 thread, sequential: `valgrind --tool=callgrind --callgrind-out-file=<out> mtg.xf4 --batch
   build/scratch/claude-donate/cg/{A,F}_{gi33d3,g12}.json --threads 1` (gi33d3 ~3.5 min, g12 ~15-22 min each).
   Compare the `summary:` lines with part 6's (A 16.256G / 100.398G). Keep the fold only if F < A.
4. Pooled batch `build/scratch/claude-donate/x2/all.json` (READY: x1's jobs minus the two intractable `*_donate_b0_d3`
   jobs + Hinata at the regression tier's searched shapes, both arms: `hinreg_d3_s2002` 75 g d3 b10,
   `hinreg_d5_s2002` / `hinreg_d5_s3003` 150 g d5 b30, `hinreg2hg_d5_s2002` 75 g d5 b30 2HG; 308 jobs, 2,096 games).
   Run from the worktree root: `MTG_SLOW_GAME_MS=1 <bin> --batch build/scratch/claude-donate/x2/all.json --threads 4
   > x2/all.out 2> x2/all.err` (~2-3 h at 4 threads; check the `[batch] heartbeat` line is N/N busy in the first 10 min),
   then `python3 build/scratch/claude-donate/x2/pair.py x2/all.err x2/all.out` (per shape A vs F: units, ms, avg wt,
   digest, moved games). Every digest and unit count must match A vs F; any moved game = root-cause it.
   Donate/Hinata ratio: per searched (deck, depth, budget) shape, pool the seeds, ms/game; Donate's worst shape over
   Hinata's worst shape (hinata vs hinata2hg are separate shapes; Hinata's committed worst is hinata2hg d5 b30). Report
   wall AND units per game (the box is shared, wall is contended) for A and F.
5. Record in the ledger "PERF, part 6" (append below what is there); then either finalize the fold (a commit on top
   removing "WIP" from the story, DEFAULT ON) or delete it, per the verdict rule above.
6. Task 4 (second identity) -- judged not worthwhile: the main-1 re-roll of its main-2 pick's state is the same
   leaf-table key at matching sub_depth, so it is already a hit. Revisit only if step 3 shows a served key build is worth
   real instructions.
7. Next cost driver (part 4's attribution, still current): ~66% of the costliest candidates' units are `la_cand`, ~90% of
   it POST-COMBAT (main-2) lists at rollout nest 1 -- the every-turn searched main 2 runs one main-2 solve under every
   main-1 candidate of every rollout turn. The only lever that removes it wholesale is USER-owned
   (`MTG_DONATE_M2_ON_DAMAGE`, OFF; 0.67-0.74x units, slightly worse). A sound route must cut per-candidate cost of
   those lists (apply + key + unit) without changing what they return. Use callgrind (`callgrind_annotate --inclusive=yes`)
   on g12 for CPU attribution: `SimulateToEnd` is 88% inclusive; `BuildSimKeyBase` 4.5%, `BuildDedupKey` 2.3% of
   fold-off Ir. Propose a sound collapse first; a lossy lever goes behind a default-OFF flag with a held-out A/B.

## Running jobs
NONE. I stopped my own x2 probe (pre-fix binary `mtg.xf3`) after 48 min; its partial stderr is
`build/scratch/claude-donate/x2/killed_xf3.err` (ignore). Callgrind outputs are complete in
`build/scratch/claude-donate/cg/*.cg` (+ `.out`/`.err`, `cg/DONE`). v3 verify/serve runs complete (`v3/V.DONE`,
`v3/F.DONE`).

## Rules (verbatim from the briefs I was given)
- "RESOURCES (USER: Donate work gets 6 threads in total, and another agent holds 2): use at most 4 threads for builds AND
  runs. Build with `MTG_BUILD_JOBS=4 ./build.sh release`. `-- -jN` does NOT cap. Run batches with `--threads 4`. Batch
  scratch goes on the build volume, under build/scratch/claude-donate/; summaries go in the worktree's logs/donate/.
  Never touch the primary checkout /workspaces/MagicDeckTester2 or any play viewer. Never push; the parent owns pushes."
- "Waiters: use `run_in_background` keyed on the PID (`while kill -0 <pid>`) or on a DONE marker. NEVER use `pgrep -f`.
  Never wait by repeated polling turns."
- "Allowed and banned changes: sound collapses default ON; no lossy engine change, no generic caps, no deleting the idle
  pass, no unbudgeted-only gates. Leave USER-owned defaults alone: cast order, main-2 placement
  (`MTG_DONATE_M2_ON_DAMAGE` stays OFF), keep/mulligan policy."
- "never change mulligans/keep policy to pass the cost gate (USER 2026-12-05)"
- "USER adoption bar for lossy prunes: *\"if a prune is providing better quality overall, not cutting off lines that we
  cannot immediately recognize as clairvoyance and presumably helping performance then we can adopt it.\"*"
- "Judge it by work removed and soundness, not by wall time."
- "If it does not hold, root-cause it rather than drop it." (Root cause found: the duplicates were already leaf-table
  hits and the fold double-built keys; the WIP commit is the fix under test.)
- Batch manifests use ABSOLUTE deck paths and must run from the worktree root (cards.json is resolved against the cwd);
  a per-job `"flags"` entry must be a heurarm slot (`MTG_XTURN_M2_FOLD` is; `MTG_XTURN_M2_FOLD_VERIFY` is env-only).
- No timeouts on any command; only pooled `mtg --batch`; never edit a header mid-build or a running script.
- CONTEXT RULE (USER): past ~250K tokens, finish the current step, commit consistent WIP, refresh this file, stop.

## USER questions
None open from this work.
