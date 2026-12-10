# Donate perf -- handoff (perf agent #5, 2026-12-10 ~08:50 UTC)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/donate`, branch `donate-analysis` (local only).
Ledger: `docs/design/analysis-Donate.md`, sections "PERF + DTT axis", "PERF, part 2" .. **"PERF, part 5"** (read part 5).

## Commits (agent #5)
- `715becc01` Adopt `MTG_NESTED_EXH_PUTBACK` DEFAULT ON (`EnvOn(..., true)`, `=0` off; heurarm + code comments cite
  the evidence). Unit tests 4764/4764, scenarios 722/722. THIS IS THE ADOPTION COMMIT.
- `3f381cb9b` `MTG_XTURN_M2_FOLD` first form (SKIP + m2-memo TAINT, main-1 pass 0 only). Tests passed (4764/4764,
  722/722 with the fold on and off). Sound (verify 0 mismatches / 0 incumbent violations) but COSTS units -- superseded.
- `733ed98b6` WIP: the fold's SERVING form (serves the earlier list's recorded rollout tuple; no taint, any depth) +
  ledger PERF part 5. Built (`build/Release/mtg` == `build/scratch/claude-donate/mtg.xf2`), measured on 6 games only.
  **Unit tests and scenarios NOT yet run on this form.**
- (`6d01f8aeb` on this branch is not mine: a ledger commit, USER resolves Q1.)
- HEAD `48cafe6bb` (agent #4's diagnostics) was validated first: 4764/4764, 722/722, nothing to fix.

## Remaining, in order
1. Validate the serving form: `MTG_BUILD_JOBS=4 ./build.sh release -- --target mtg mtg-test`, then
   `./build/Release/mtg-test` with `MTG_XTURN_M2_FOLD=0` and default, and `test/scenarios.sh` both ways (run from the
   worktree root; `SCEN_JOBS` so the total stays <= 4 threads). Fix anything, then amend/replace the WIP commit message.
2. ONE pooled A/F batch on the serving form: `build/scratch/claude-donate/x1/all.json` is ready (Donate s2002 30 + s5005
   50 games at d3 b10 / d5 b20, arms A = `MTG_XTURN_M2_FOLD: false` vs F = default, + 146 cross-deck regression shapes x 3
   games, seed 9301, each deck's profile). DROP its two `*_donate_b0_d3` jobs first (all 8 games abandon at 5M units in
   both arms -- d3 b0 is intractable for Donate). Run from the worktree root:
   `MTG_SLOW_GAME_MS=1 build/scratch/claude-donate/mtg.xf2 --batch <manifest> --threads 4 > out 2> err` (~2 h at 4
   threads), then `python3 build/scratch/claude-donate/x1/pair.py err out` (per shape: units, ms, avg wt, digest, moved
   games). Expected: every digest and unit count identical (the served rollouts cost no units on the 6 games); report
   wall. Any moved game = root-cause (the state key missing something the rollout reads).
3. Update the ledger part 5 with the batch, commit the fold as final (remove "WIP").
4. Optional: second identity (main-1 candidate re-rolls the post-(X, main-2 pick) state its main-2 list just scored).
   By analogy with the fold it will remove CPU only (those rollouts are unit-light / TT hits); the serving form's
   records already hold the pick's tuple for same-sub_depth reuse (only main-1 pass 0 matches depths).
5. Delete nothing else; `MTG_XTURN_DUP_CENSUS` / `MTG_XTURN_M2_FOLD_PROBE` are already gone (replaced by the fold and
   `MTG_XTURN_M2_FOLD_VERIFY`).

## Measurements so far (details + tables in ledger part 5)
- Probe (agent #4's, unsound: per-pass `reframe_seen` let a depth>=2 list skip its own earlier pass): units -0.5..-2.2%.
- Skip+taint form, pooled `x1/all.*`: Donate units 1.010x / 1.007x (s2002 d3/d5, no win turn moved), 1.033x / 1.099x
  (s5005 d3/d5: avg wt 5.520 -> 5.460 with 3 faster; 5.360 -> 5.380 with gi0 5->6). Cross-deck: 144/146 digests
  identical, niv d5 + shadowborn d5 moved with no win-turn change; units 1.0065x, shadowborn d3 1.44x at the same
  digest. Root cause: taint forfeits m2-memo stores (F solved 7% more main-2 lists); the skipped rollouts were cheap.
- Serving form, `v2/*`, 6 games: units + digests identical to fold-off in all 6; 269,786 rollouts served of 339,957
  duplicates; verify 323,562 full-tuple compares, 0 mismatches; wall per game at noise level (F 13.1/28.0/67.1/3.6/2.9/30.2
  s vs A 13.8/27.5/66.4/4.0/3.0/30.2).
- USER context (no action): under the known-top blind these hands average ~7.9-8.7 turns vs 5-7 clairvoyant.

## Running jobs
None. All batches finished (DONE markers: `build/scratch/claude-donate/{v1/DONE,v1/DONE2,v2/DONE,x1/DONE}`).

## Rules (verbatim from the brief)
- **CPU:** at most 4 threads in total. BUILD WITH `MTG_BUILD_JOBS=4 ./build.sh release` (plus `-- --target mtg mtg-test`
  as needed). `./build.sh release -- -j4` does NOT cap the job count. Batches `--threads 4`. Another Donate agent has the
  other 2 of this analysis's 6 USER-allotted threads.
- **Running engine work:** pooled `mtg --batch`. Put scratch under `build/scratch/claude-donate/`. Never wrap commands in
  `timeout`. Wait with `kill -0 <pid>` or a DONE marker, NEVER `pgrep -f`.
- **Allowed and banned changes:** sound collapses default ON; no lossy engine change, no generic caps, no deleting the
  idle pass, no unbudgeted-only gates. Leave USER-owned defaults alone: cast order, main-2 placement
  (`MTG_DONATE_M2_ON_DAMAGE` stays OFF), keep/mulligan policy.
- **Boundaries:** do not touch DonateProvider or the provider ranking hooks; another agent is working there, in
  `.claude/worktrees/donate-buckets`.
- **Commits:** commit on `donate-analysis`. Never push, never touch the primary checkout, never start or stop the play
  viewer, never commit to `phase-1-2-deck-analyzer`.
- **Ledger:** record your results in a "PERF, part 5" section.
- **Context limit:** past about 250K tokens, finish the current step, commit, and rewrite `logs/donate/perf-handoff.md`
  with: commits; remaining work in order; these rules verbatim; running jobs with PIDs and output paths; and
  measurements. Then stop. Stop by 350K; 400K is the never-exceed limit.
- Earlier rules carried from agent #4's handoff: never change mulligans/keep policy to pass the cost gate (USER
  2026-12-05); report every lever with wall + units + avg win turn on a fixed seed set, per-game diff for any play
  change; batch manifests use ABSOLUTE deck paths and must run from the worktree root (cards.json is resolved against
  the cwd); a per-job `"flags"` entry must be a heurarm slot (`MTG_XTURN_M2_FOLD` is; `MTG_XTURN_M2_FOLD_VERIFY` is
  env-only).

## USER questions
None open from this work. (`MTG_NESTED_EXH_PUTBACK` was adopted per the parent's brief under the USER's adoption bar.)
