# Replace-gap probe: handoff (2026-12-20, ~09:35 UTC)

The first agent handed off at ~250K context, while batch 1 was still running, on the coordinator's instruction.

## Task (from the coordinator's brief, condensed)

Measure how far mana prototype A is from REPLACING the native mana payer, not how it plays as an add-on (AUGMENT).
Diagnostic only: change no source on any shared branch. Binary `build/scratch/mana-proto-a/inner/mtg.inner10`
(sha256 043d80b2..., built from HEAD:src 59f53dff, payfix worktree `.claude/worktrees/mana-proto-a-payfix`, branch
`wip/mana-proto-a-payfix-20261219`). No rebuilds, no PGO. Small lane only:
`scripts/box_lane.sh --slots 2 --cap-gb 6`, `--threads 2`.

Write the report to `logs/mana-proto-a/replace-gap/report.md` in this worktree (`git add -f`), commit on
`wip/mana-proto-a-20261210`, and push that wip branch. Rebase, never merge. Never push the shared branch.

Report items, as amended by the coordinator's later messages:
1. Per deck: asks at the gate and at consider; the share A answers (Payable / Unpayable) vs no verdict
   (Unmodeled / Capped); A-refuses-but-applier-pays; A-pays-but-applier-drops; CPU on/off; paired win-turn delta.
   Compare with the Dec ip500 / t1 tables (report §8, `docs/design/mana-proto-a-report.md` ~lines 250-340).
2. A categorized list of the remaining refusal and no-verdict causes (AUDIT_TRACE), each with its mechanic and a rough
   size of fix. Say which of the Dec-11 missing mechanics are fixed (Elf scaler, AA sentinel, Jumbo).
3. **(Amended: the MAIN deliverable.)** For each remaining refusal / no-verdict cause, and for at least two open native
   defects (Mirrorwing ENUM-GAP, Merfolk ORACLE-GAP, Beasts APPLY-DROP), how a fix would land in A vs in native: the
   files and functions touched, whether it is one local model change or several special cases spread across the chain,
   how it is verified, and a rough effort. Ground this in history: the native fix chain in Nov and A's fixes Dec 10-19.
   * Headline metric = **regressions per fix**.
   * Classify each fix as CONTAINED vs CHURN RISK and give the rework share.
   * Tag each defect or fix with a ROOT MECHANISM class: (a) two descriptions disagree; (b) integration seam;
     (c) payment re-decided after the search; (d) genuine missing mechanic; (e) cost/budget. Extend the classes if
     needed.
   * Give counts per class for each system and the share of effort per class.
   * Add a short section on which classes a design could eliminate by construction, with the evidence. Keep it
     factual: do NOT design the solution.
4. Line counts are secondary (one line). The bottom line must be a CLEAR call: does A beat native on development
   speed and convergence? Yes, no, or unproven, with the evidence and caveats. Also: is replacement reachable in about
   a week?

## USER quotes relayed by the coordinator (verbatim)

1. "we need to get something worthwhile if we are going to pay a heavy cost. Whether that worthwhile thing is quality or implementation simplicity is not clear, but we will need some notable wins or cut the cost."
2. "Simplicity is less about lines of code here and more about time to implement primarily. Certainly lines of code being less might help, but it is not as crucial." Earlier USER ruling on A: "It has to show a signficantly accelerated development effort and that we can converge toward a solution."
3. "i.e. The original reason for this new redesign." and "If it doesn't help that bar vs the original we should just discard it."
4. Dec 10, the velocity metric: "the biggest concern is that we struggle to support the new case without breaking something else ... The point is to keep things moving forward and not constantly churn on changes."
5. (Context for the class column) "we can't keep working on one solution for months and months, but we can't keep switching solutions constantly either. We need a design that actually addresses the problems we are facing."

## Done

* **Fix-history tables (both received and complete), written in this directory:**
  * `fix-history-native.md`: 40 native fixes, 2026-10-25 to 12-10. Classes, regressions, C/CR, rework.
  * `fix-history-protoA.md`: 53 A rows, Dec 10-19. Same columns, plus classes f (original-engine defect) and g
    (cache soundness).
  * Both helper agents have FINISHED. None is still running.
* **Static "deletable native code" analysis** (secondary). Tools are in `tools/`: `funcs.py`, `deletable.py`
  (name-level reachability), `diff.py`, `callers.py`. Outputs are `tools/dead_baseline.txt` and `tools/dead_gc.txt`.
  * Gate mana chain inside `EnumeratePlansCoreBody`'s `eval_and_push_body` lambda: TurnSolver.cpp 96383-97873
    (1,491 lines).
  * Consider mana chain inside `SolveUncachedBody`'s `consider` lambda: TurnSolver.cpp 70671-71224 (554 lines).
  * If A answered every gate + consider ask, these become unreferenced: 52 helper functions / 1,026 lines
    (TurnSolver.cpp 989, ManaPayment.cpp 37, ManaOracle.cpp 0), plus about 10 preamble variables.
  * Total deletable is therefore about 3,000 lines of ~31,000 native lines.
  * The payer (TapForCostShared*: TapForCostSharedOnceImpl alone is 2,983 lines, TapForCostSharedBody 1,496), the
    order decider (ApplyPayableCastOrder) and ManaOracle all stay. They are used by the applier, the executor, the
    providers and other enumerators. For example, OrderPaysSequentially is called from ~10 provider ArrangeCastOrder
    functions, and SubsetPayableSequential / SubsetPayableWithFilters have callers outside the two chains.
  * Caveat: the name-level graph merges overloads, so the counts are conservative.
* **Replacement-arm design** (read from `src/ai/manasolve/Play.cpp` in the payfix worktree).
  * `play::On()` = `MTG_MANA_SOLVER_PLAY && !AugmentOn()`, so replacement mode REQUIRES AUGMENT OFF. The arms are
    mutually exclusive by construction.
  * Arms (per-job heurarm flags, one pooled manifest):
    * R = `{PLAY:1, AUGMENT:0, AUGMENT_EXT:0}`: the Dec "on" arm; IDEAL_ORDER/PLAN_CERT off; PLAN_CERT is gated on
      AugmentOn anyway.
    * A = the S10 flag set (AUGMENT + PLAN_CERT + IDEAL_ORDER + NATIVE_TAIL + NONBINDING_BOUND + NO_PLAN_PRICE +
      LAZY_CAND_RESET).
    * O = native `{PLAY:0, AUGMENT:0, AUGMENT_EXT:0}`, identical to S10's original arm.
  * Base env: `s-later-inner10/env.sh`, then `MTG_RSS_CAP_GB=12` and `MTG_MANA_SOLVER_PLAY_STATS=1`.
  * `MTG_MANA_SOLVER_PLAY_AUDIT` is global (not per-job) and would also audit A's augment asks, inflating A's CPU.
    The audit therefore runs as a SEPARATE batch b2 (R only).
* **S10 reproduction check: PASSED.** The control (A) arm reproduces S10. Spot-check jobs
  `k1550000__trial__{Elves,JumboCactuar}_alpha_bloom_c0` gave digests 9ce4651e5da6b551 and cf0e610e162f2c30, equal
  to `s10-p100-pooled/batch.out`. The Sea check (expected 4c43514dc5631893) is still pending in b1.

## Running jobs (leave them running)

* Lane wrapper PID **2526811** (`box_lane.sh`, its parent shell is 2526808). It runs `chain.sh` (PID 2526828), which
  executes `b1/run.sh` and then `b2/run.sh`.
  * The b1 engine was PID 2526833 at handoff.
  * Scratch: `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/`.
* **b1** (`b1/manifest.json`, 123 jobs): 10 decks x arms R/A/O x 4 jobs of 5 games. Seeds and game indices
  1560000-1560019, paired across arms. Plus the 3 spot-check jobs.
  * Output: `b1/batch.out` (job lines with digest and cpu) and `b1/batch.err` (one `[mana-play]` line per game, with
    game_ns, wt, fp, and `gate=` / `consider=` = asks/pay/refuse/nover/memo/ns).
  * DONE marker `b1/DONE`. 66 of 123 jobs had finished at handoff (Elves, Jumbo, Gods, Hinata and AA done; Blood Sun R
    done; Blood Sun A/O, EDF, Niv, Sea and Snow remaining). Estimate: ~30-60 more minutes.
* **b2** (`b2/manifest.json`, 40 jobs): R arm only, the same 200 games, with:
  * `MTG_MANA_SOLVER_PLAY_AUDIT=1` (gate/consider fields gain `/pay_drop/pay_drop_cert/ref_eng_pays/audit_ns`)
  * `MTG_MANA_SOLVER_PLAY_AUDIT_TRACE=1000000` (`[mana-play-audit] REFUSES-ENGINE-PAYS|PAYS-ENGINE-DROPS ... why=...
    [cards]` lines)
  * `MTG_PAY_SITE_STATS=1` (`[pay-site]` lines: Apco/Tfcs native payer calls)
  * `MTG_MANA_SHADOW=resource` with `MTG_MANA_SHADOW_SAMPLE=256` (`[mana-shadow]` JSON with `v` and `why` for
    1/256 of site calls: the census of no-verdict reasons. Ask() itself does not record no-verdict reasons, and there
    is no other counter).
  * Starts automatically after b1. DONE marker `b2/DONE`, then `CHAIN_DONE`.
  * Check that b2's R digests equal b1's R digests: the audit and shadow should not change play. `analyze.py` prints
    "R digest same as b1".
  * If the shadow makes b2 too slow or its output too large, killing b2 is allowed: it is this agent's own
    experiment, not a USER run. Re-run it without `MTG_MANA_SHADOW`.
* Waiters: Bash background waiters on `b1/DONE` from the old agent. They die with that agent, so re-arm your own
  (PID- or marker-keyed; never pgrep -f).

## Measurements so far (b1 partial)

* AA, 20 paired games:
  * CPU: O 38 s / A 60 s / R 50 s (R +33% vs native, -16% vs S10's A).
  * Win turn 4.55 in all three arms; 0 paired differences.
  * R gate: 911,562 asks; A pays 36.0%, refuses 58.0%, no verdict 6.03%.
  * R consider: 162,503 asks; pay 69.3% / refuse 23.7% / no verdict 7.08%.
* Job digests show R identical to O (native) on most jobs: Elves 3/4, AA 4/4, Gods 3/4, Jumbo 2/4, Hinata 3/4.
  Replacement mode mostly reproduces native play.
* Blood Sun R: ~860 s CPU for 20 games (~43 s/game; S10 A arm 37.6 s, O 32.3 s per game in s10-p100).

## Key history findings (for items 3-4; details in the two tables)

| measure | native (Nov) | A (Dec 10-19) |
|---|---|---|
| regressions per fix | 23 of 40 fixes had a recorded regression or follow-up (0.58) | 0.38 seeds per fix over the ledger's 60; 8 break events |
| rework share | 47% of commits (69% excluding Worldfire's 65 per-line rules) | 45% overall: 25% on Dec 10-12, **75% on Dec 13-19** |
| main class of effort | c (payment re-decided) 58% / 35% ex-WF; a (disagree) 32% | d (missing mechanic) 26%, e (cost) 26%, c 19%, b (seams) 15% |
| regression rate by class | a 10/15, c 9/17 | b 6/9 rows broke, c 3 + 2 ambiguous, e 3/8, d 2 |

* A's MODEL fixes (class d) are contained and fast, about 1-2 h each, with few breaks.
* Since Dec 13, 0 commits touched ResourceSolver.cpp. All of the work and every recent defect is in integration
  (b/c/e). The certificate path has been reworked 11 times.
* Native's hard decks plateaued: 28/69 clean after 6 weeks; issue decks went from 31 to 41 between 11-16 and 12-10.
* None of the three named native defects moved under A. Mirrorwing ENUM-GAP 18/18, Merfolk ORACLE-GAP 52/52 and
  Beasts APPLY-DROP 236/236 are identical in both arms (coverage inventory). They are payer/oracle/policy defects,
  which A's gate answers do not touch.
* Dec-11 mechanics:
  * The AA sentinel is fixed (MTG_RESOURCE_UNTAP_LOOP default ON).
  * Elves was really haste grants (R15 bb2508658), and is fixed.
  * Jumbo is mostly fixed (UntapperGrowth + R15). The residual mode-1 loss of +0.014 was never root-caused.
  * Confirm all three with b1/b2.

## Remaining, in order

1. Wait for `b1/DONE`. Run `python3 tools/analyze.py` (paths are absolute; the copy in `tools/` here is the same
   file). It prints the per-deck table: CPU O/A/R, win turns, paired R-O and R-A, asks and the pay/refuse/nover split.
   * A win turn of -1 or 0 may mean a loss: check that `wt` is handled.
   * Check the Sea spot-check digest.
2. Wait for `b2/DONE`. Re-run `analyze.py` for the audit table: A-refuses-engine-pays and A-pays-engine-drops per
   deck and site.
3. Categorize causes:
   * the `[mana-play-audit]` lines' `why=` field and card lists, grouped by deck and turn;
   * the no-verdict reasons from the `[mana-shadow]` JSON `why` field where `v` is Unmodeled or Capped (site gate or
     consider);
   * map each cause to a hard_unmodeled string in ResourceSolver.cpp (grep `hard_unmodeled =`, ~32 sites).
   Give the mechanic and a rough fix size.
4. Compare with the Dec ip500/t1 tables in report §8.
5. Write `report.md` in this directory:
   * items 1-2 (tables);
   * item 3: per-cause A-vs-native landing, the native defects, the root-class counts and effort shares from the two
     tables, and the eliminable-by-construction section, factual only;
   * item 4: one line of line counts (~3,000 deletable of ~31,000; the payer stays);
   * the bottom-line call.
   The evidence so far points to **UNPROVEN, leaning no**: the model is fast and contained, but every recent defect is
   integration, and A has not converged the defect list either.
6. Commit with `git add -f logs/mana-proto-a/replace-gap/`, `git pull --rebase` if needed, and push
   `wip/mana-proto-a-20261210`.

## Commits

See `git log` for this file's commit (handoff + tables + tools). Earlier HEAD: b8be10080.

## Status 2026-12-20 ~11:00 UTC: COMPLETE (second agent)

* b1 and b2 analysed (`analysis-b1b2.txt`, `analysis-causes.txt`). A third small batch b3 was added (native play, 16
  of the same games, `MTG_MANA_SHADOW=resource` 1/4; `b3-run.sh`, `b3-manifest.json`; output
  `build/scratch/mana-proto-a/replace-gap/b3/`) to compare A with native's OWN gate verdict, because b2's audit compares
  A with the engine apply only. Table: `analysis-b3.txt` (`tools/native_vs_a.py`).
* Report: `report.md`. Bottom line: NO, A does not beat native on development speed and convergence.
* Nothing is running.
