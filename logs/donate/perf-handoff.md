# Donate perf -- handoff (perf agent #4, 2026-12-10 ~04:00 UTC)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/donate`, branch `donate-analysis` (local only).
Ledger: `docs/design/analysis-Donate.md` sections "PERF + DTT axis", "PERF, part 2", "PERF, part 3", **"PERF, part 4"**.

## Commits
- Earlier: `1d27c3bfe` DTT take axis; `222c11a94` MTG_DONATE_M2_ON_DAMAGE (OFF); `bd608949e` MTG_NESTED_EXH_PUTBACK (OFF);
  `de9d48a0f` ledger; `4550a5452` (agent #3) MTG_ID_PROJ_ABORT + trace + part 3.
- Agent #4: `c9e99143f` deletes MTG_ID_PROJ_ABORT / _P2 (refuted); MTG_IDPROJ_TRACE kept print-only (every root
  candidate, plan + axis pins + per-site units under MTG_P17_LEDGER). Unit tests 4764/4764, scenarios 722/722.
- Agent #4, second commit (see `git log -1`): ledger part 4 + this file + print/probe-only diagnostics:
  `[idproj-hist]` (nested lists under each costly root candidate, MTG_IDPROJ_TRACE), `MTG_XTURN_DUP_CENSUS` (print-only),
  `MTG_XTURN_M2_FOLD_PROBE` (a PRICING probe that skips without memo taint -- never a lever; delete it or replace it with
  the real fold). These diagnostics compiled and ran (census units identical to the recorded games) but unit tests and
  scenarios were NOT re-run after them -- run both before building on this tree.

## Results (part 4; details in the ledger)
- Task 3: the 4 slower MTG_NESTED_EXH_PUTBACK held-out games. gi15 d5 and gi49 d5: recovered with the lever ON at
  b200 (6 and 6; A gets worse with budget). gi33 d3+d5: not recovered by budget (N = 6 at b20/100/200) but recognisable
  as clairvoyance: T1 tie (both 6), A's T5 rests on unknown cards; under the known-top blind (20 salts) N is BETTER
  (d5 7.85 vs 8.15, d3 8.20 vs 8.35). So: no lost line that is not clairvoyance. Adoption is the USER's call.
- Side finding: under the known-top blind these hands average 7.9-8.7 vs 5-7 clairvoyant -- Donate's numbers lean
  heavily on clairvoyance (fetch reshuffles, dig spells).
- Task 2: the costliest pass-1 root candidate is usually the FIRST scanned (no incumbent to cut it), any plan. Its cost
  is nested SolveWithLookahead candidates (la_cand 66%, rollouts 30%), ~90% of them in the every-turn searched MAIN-2
  lists under every main-1 candidate of every rollout turn; 36% are Brainstorm put-back clones. 42.6% of main-2
  candidates (1.40M of 3.29M) transpose onto a state an earlier main-1 candidate of the same list already reached.

## Remaining, in order
1. Price the cross-list main-2 transposition fold: binary already built at `build/Release/mtg` (copy as
   `build/scratch/claude-donate/mtg.p10`; manifests `build/scratch/claude-donate/p10/m.json` = probe arm,
   `p11/m.json` = census arm, the 4 games g12/g29/A_d5_gi15/A_d5_gi49). Run `MTG_XTURN_M2_FOLD_PROBE=1` on p10 and
   compare units to p9 (`p9.out`: 620,548 / 1,482,002 / 2,140,935 / 1,781,503). If it buys real units, build the real
   fold (ledger part 4 "Candidate SOUND collapse": key by state+depth+max_turns+ko, scope one main-1 list, TAINT the
   m2 search memo store in SearchedSecondMainMemoized, heurarm slot, default ON), verify win-turn identity (d3 b0 on a
   few games, and a held-out A/B with per-game diff), unit tests + scenarios. Then delete the probe.
2. Second identity candidate (unmeasured): the main-1 candidate re-rolls the post-(X, main-2 pick) state its main-2
   list already scored (ApplySecondMainInSearch). Reuse when depth and cutoff match.
3. USER/parent: adopt MTG_NESTED_EXH_PUTBACK (evidence now complete per the bar: better overall, the one unrecovered
   game is clairvoyance, 0.57-0.62x units).

## Rules (verbatim from the briefs)
- Work ONLY in the worktree; never touch the primary checkout, never start/stop the play viewer, never push, never
  commit to `phase-1-2-deck-analyzer`.
- Sound collapses default ON. Lossy narrowing only as a DonateProvider restriction, default OFF until a held-out A/B,
  never in human play / MTG_UNPRUNED. Never a generic cap. Never delete the idle pass. No unbudgeted-only gates.
- Report every lever with wall + units + avg win turn on a fixed seed set, per-game diff for any play change.
- USER-owned decisions (cast order, main-1 vs main-2, keep/mulligan policy) stay at their defaults. Never change
  mulligans/keep policy to pass the cost gate (USER 2026-12-05). `MTG_DONATE_M2_ON_DAMAGE` stays OFF.
- **THREADS: at most 4 in total (parent, 2026-12-09 ~22:50 UTC): builds `MTG_BUILD_JOBS=4 ./build.sh` (NOTE:
  `./build.sh release -- -j4` does NOT cap it -- build.sh passes -j$(nproc) first), batches --threads 4.** A second
  agent (`.claude/worktrees/donate-buckets`) holds the other 2 of the 6 allotted cores and owns DonateProvider and
  the provider ranking hooks -- leave those alone.
- Pooled `mtg --batch` only; no timeouts; PID / DONE-marker waiters, NEVER `pgrep -f`. Scratch under
  build/scratch/claude-donate/. Use `./build.sh` only; unit tests + scenarios before any src commit.
- Context: hand off past ~250K, stop by 350K, never exceed 400K.

## Running jobs
- None (the last build finished before this handoff). Batch manifests use ABSOLUTE deck paths (the batch runs from
  scratch dirs). Game traces: `--game-trace-dir`; per-game logs `glog.py a.json [b.json N]` diffs two arms.
