# One applier, step 3 handoff (after step 3d / 3e WIP, 2026-12-21)

Branch `wip/one-applier-20261221`, worktree `.claude/worktrees/one-applier`, HEAD `a91fc9335` (pushed). Earlier
handoff content (3c) is in git history; `step3-design-notes.md` and `step3-report-2.md` still apply.

## Done (hashes)
- `c868c01b4` **item 2 (recorded continuations), validated.** `TurnSolver::ApplyPlanLive` applies a plan that carries
  `breakpoint_actions` with a scratch `out_breakpoint` (the RECORDING world: sink stack live, so a plain cantrip inside
  a continuation resolves inline and nests its records, as when the committing apply recorded them). No playback was
  needed. Lever gate: committed searched + records -> `apply-rec`. The census copy uses ApplyPlanLive too and records
  `recm` (eq / keq / ne: does the copy re-make the committed records). `logs/one-applier/recm_summary.py`.
- `a91fc9335` **WIP, builds clean, NOT smoke-validated:**
  - item 2 MISS RULE: `apply-rec` only when an isolated copy apply (ApplyPlanLive + the copy hook) re-makes the
    records (`onecensus::RecTreeKey` equal); else verdict `rec-miss` (executor replays).
  - item 3: `TurnSolver::LiveResolveFn` / `LiveResolveScope` (TurnSolver.h); `bp_searched_plan` calls it for the
    live apply (`g_apd_depth == g_live_resolve_depth`, not in route walks) where the plan did not resolve the
    occurrence. AIEngine `live_resolve_impl` (TakeTurn): `ExecMirrorsUnreplayedBp` -> false (applier canon), depth 0
    -> false (item 4), else `SolveWithLookahead(blindsearch::View(s,_bsv,0x4250), pre, m_lookahead_depth, m_max_turns,
    &DecisionBudget(), true, m_search_post_combat, m_shared_tt)` under `SiteTag(kSiteBpResolve)`; real mode also sets
    `m_discard_choice_pin` / `m_vial_choice_pin` / `m_atk_release_pin`. The applier then adopts (ApplyPlanDirectBody
    optionals `live_rs_pay/sweep/lefp/dig`) the re-solve's payment pins, sweep, Land's Edge count, dig choice, plus
    `WritePostApplyStatePins`, `scripted_discard_choice`, `scripted_vial_charge`. Gate: `apply-fresh-pinned`,
    `apply-fresh-combo`, `apply-fresh-bp` (src "fresh", depth > 0) and `apply-cont` (commit or fresh). The hook is now
    installed for EVERY lever apply (so unverified committed lines re-solve like the executor). Census field `lr`
    ("<site>:r|m|0" per hook call).

## Measurements (step 3d binary = `c868c01b4`; scratch `/workspaces/MagicDeckTester/build/scratch/one-applier/`)
- Lever OFF + census + post-apply oracle (`smoke-s3d-off.log`, `s3d-off-census.jsonl`, `s3d-off-pa.jsonl`):
  **ALL PASS 311/311, 0 configs changed, 0 play-changed searched and d0**, makespan 11m58s.
- recm over 4,714 searched record phases: 4,706 re-make the records (858 eq + 3,848 keq), **7 ne** (hydras d3/2hg gi 3,
  snow gi 82 T4, mazesend gi 32, burn gi 417, an alchemist scenario). Census-DIFF record phases **232 -> 45**; hidden
  (fingerprint equal, GameState differs, mostly graveyard order) 598 -> 733; log-only 34 -> 30.
  (`logs/one-applier/step3d-recm.txt`)
- Lever ON (`smoke-s3d-on.log`, wins `wins-s3d-on`, `s3d-on-pa.jsonl`; NO pa_compare run yet): 63 configs changed;
  **searched 216 play-changed, 2 slower, 2 faster**; d0 1,107 (390 slower / 57 faster, unchanged step-2 classes).
  **0 unexplained** (`logs/one-applier/step3d-moves-lever-on.txt`). The 2 slower: hydras2hg d5 gi 3 (6->7) and
  hydras d3 gi 3 (5->6), both a `recm ne` phase (plan bp_choice@1 recorded Kalonian Hydra + Lightning Greaves; the
  recording-world apply records nothing) -> the miss rule in `a91fc9335` sends these to the executor. Searched classes:
  log-only both won 92 (alchemist), hidden ~73 (breaching, th, creature, gods, hinata), which-copy 14, kind 4 "recorded
  continuation re-derived" 9 (ne + morph), kind 4 "bp_choice re-derived outside solve context" 4 (item 3's target).
  Faster 2 not yet identified.

## Remaining, in order
1. Validate `a91fc9335`: `bash build/scratch/one-applier/chain-s3d.sh s3e` (build already done for this HEAD; the
   script rebuilds as a no-op, then lever-OFF census smoke + lever-ON smoke; 3rd arg = seconds to sleep first, for 9p
   lag after edits). Then `step2_moves.py wins-s3e-on test/gt_logs s3e-off-census.jsonl`, `recm_summary.py`, and
   `pa_compare.py s3e-off-pa.jsonl s3e-on-pa.jsonl`. Check: OFF byte-identical (the census copy now runs
   SolveWithLookahead under CopyApplyIsolation -- if OFF moves, that isolation is the suspect); `rec-miss` count;
   per-site `lr` vs executor for `apply-fresh-*` / `apply-cont` census diffs. Expected item-3 gaps to look at if they
   show: site 10 hand entry (executor does NOT re-solve there at depth > 0 -- the hook may need a site filter), the
   executor's reactive dig on non-committed paths (`UseSurplusLandAbilities`, `eom.dig_choice`) vs the applier's dig
   loop for `apply-cont`, landfall / cast-trigger target policy of a re-solve, `restart_main_preparation`, the tail
   (excluded). If a class does not converge, narrow the gate (e.g. keep `apply-cont` on the executor) rather than iterate.
2. Report `logs/one-applier/step3-report-3.md` (not written yet).
3. Step-1 log leftovers (Niv draw loop, hoisted equips, typecycling) as their phases reach the lever.
4. d0 breakpoint phases (hook returns false at depth 0 today).
5. NOT unless asked: d0 second-pass replacement; Cyclone / Fluctuator / Treefolk cycling ports.

## USER rulings (verbatim, as given in the brief)
- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to
  avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can
  hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple
  implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the
  incremental work."
- Play settings (searched depth) matter most; d0 barely counts. Judge by averages at play settings.

## Running jobs
None. (The s3e chain was stopped after its build finished, before any smoke; `build/Release` holds the `a91fc9335`
binary.) CI for this branch not checked this session: `gh run list --branch wip/one-applier-20261221 --limit 3`.

## Validation recipe (unchanged)
Lever OFF: `MTG_PGO=0 MTG_RSS_CAP_GB=30 bash test/regression.sh --smoke` (with `MTG_ONE_APPLY_CENSUS=1
MTG_ONE_APPLY_CENSUS_OUT=<f> MTG_POST_APPLY_ORACLE=1 MTG_POST_APPLY_ORACLE_OUT=<f>` it is also the census run). Lever ON:
add `MTG_ONE_APPLIER=1 MTG_POST_APPLY_ORACLE=1 MTG_POST_APPLY_ORACLE_OUT=<f> MTG_FD_ORACLE=1`. The new census emits
step-3 verdicts natively, so `step2_moves.py` needs no `--step3b`.
