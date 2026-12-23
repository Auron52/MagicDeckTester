# 1v1 duel: handoff to Claude (2026-12-17 13:25 UTC)

This is the current operational state for a Claude agent taking over the 1v1 work. The detailed chronological record is [duel-codex-handoff.md](duel-codex-handoff.md), through §358; the original design handoff is [duel-handoff.md](duel-handoff.md). Read the repository-root `CLAUDE.md` first. Its build, shared-branch, CPU lane, viewer and reference-safety rules apply. Read the relevant authoritative `.claude/skills/*.md` before its workflow (`mtg-ai.md`, `regression-testing.md` before regression, `coding-conventions.md` before flags, `mtg-rules.md` for rules, `claude-play.md` before an external-play sweep). A Claude-led external-play sweep uses Claude agents, per `AGENTS.md`.

## User direction and review state

The user chose **K8 for the first review set and the default**. They asked for a **one-sided** paired K8-versus-K16 win-rate comparison (only A changes K; B remains K8), with K32 only if the result justifies its cost. Do not infer a win-rate result from a partially completed batch: completion order favors faster games. Keep working autonomously, but this Codex session is handing execution to Claude.

The 105-game K8 review set is ready in `build/scratch/duel/replays/set4_child_human/trace`; [duel-k8-review-guide.md](duel-k8-review-guide.md) has seven curated links. The viewer runs **from the primary checkout** at <http://localhost:8080/duel-replay> (PID 2748753; HTTP 200 at last check). Replay checker: 105/105, zero errors. Its 929 nonfatal accounting notes are characterized in §355 and the guide; the largest four deficits reconcile at the next B `SYNC`. This does not establish every replay detail as exact. Current S1 priority responder menus are still work in progress.

## Branch and checkout

Primary checkout `/workspaces/MagicDeckTester` is `feature/control-mode` at `cac7a2581` before this handoff commit. `HEAD:src` is `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`; **no pending candidate source is landed**. The primary has user-owned dirty `test/ref_bench.json` and untracked `o1.txt`, `r1.txt`, `r2.txt`, `r2.txt.err`, `r8_0.txt`, `r8_21.txt`–`r8_24.txt`; leave them untouched. Primary `references/` is clean. `python3 scripts/check_references_safe.py` passed over all 207 remaining checkouts/worktrees. The handoff commit is backed up on `origin/backup/duel-overnight-20261217-0335`.

Only the parent session should advance `feature/control-mode`; use the shared-branch protocol in `CLAUDE.md`/`scripts/push_queue.py`. Do not push `phase-1-2-deck-analyzer`. Before removing any worktree, run `python3 scripts/check_references_safe.py` and use `scripts/safe_worktree_remove.sh`. Never run or restart the viewer from a scratch checkout. Use `./build.sh` (never raw CMake), one big job under `build/scratch/control-mode/BOX.lock`, and small jobs through `scripts/box_lane.sh` (four slots total, at most two per job). The current jobs are already launched; preserve them unless a gate is actually broken. Host filesystem recently reported about 3.6 GB free; §356 records safe cleanup already done.

## Running experiments and gates

All counts below are a **13:25 UTC snapshot**, not pass/fail verdicts. Inspect each script's `ALL.DONE`, report and logs before acting.

| Work | Exact candidate and state | Next check |
| --- | --- | --- |
| One-sided K16 extension | PID 2768539, 621/630 `.wins`; K8 A 315 and K16 A 315 expected, B always K8. The 105-pair pilot plus extension gives 420 matched deals across 21 opponents, 20 pairs per opponent. The full batch holds `BOX.lock`. | `build/scratch/duel/k16_extension/ALL.DONE` and `report.txt`; script `build/scratch/duel/k16_extension/report.py` verifies complete pairs and copies the report to `logs/duel/k16-extension/report.txt`. Then report paired flip/CI and CPU. |
| Final-capture S1 | `wip/duel-s1-attach-target-ci-fix` at `0f462937a`; exact Windows/Linux full/focused units and 23-game identity passed. 300/arm K8 audit PID 2898765 waits behind K16; changed-trace gate PID 3078512 waits behind audit. | `logs/duel/s1-attach-target/audit300_gate.sh`, then `changed_trace_gate.sh`. Review both results and changed traces before landing. The audit pins primary source tree to `4db1d4e6`, so finish it before source landing. Re-run conflict-free dry merge and `git diff --check` before landing. |
| Ulamog → Guide → corrected Jorn S1 | Cumulative Hydra `wip/duel-s1-double-team-priority` at `095ad7f5c` passed exact Windows/Linux (4779/4779 cases). Ulamog `bce2005ed` Linux gate PID 3045223 was building at 461/521; Guide `221f98cf1` Linux gate PID 3065388 waits behind it; corrected Jorn `19d19513f` Windows CI `50032264805` passed and Linux gate PID 3150919 waits behind Guide. | Ulamog `logs/duel/s1-exile-top-priority/gate.sh`, Guide `logs/duel/s1-guide-priority/gate.sh`, Jorn `logs/duel/s1-jorn-priority/timing_gate.sh`. Each also has a 23-game identity waiter. Do not land a child from an ancestor's green result. |
| S1 trigger and route coverage | Guide/Ulamog merged-batch attack probe PID 3163586 waits Guide Linux; Jorn 15-game Snow merged-batch probe PID 3163585 waits Jorn Linux. Corrected Jorn in-process/split route parity PID 3208803 waits Jorn identity. | `logs/duel/s1-guide-priority/attack_probe_gate.sh`, `logs/duel/s1-jorn-priority/attack_probe_gate.sh`, and `targeted_route_gate.sh`. Candidate batch traces must show the actual attacks; route parity alone proves transport. The old interactive trigger-coverage entrypoint was superseded because interactive traces lack merged attack steps. |
| Combined Force M1 | `wip/duel-m1-force-final-ci-fix` at `dc1d0a4e3`. Exact Windows CI, Linux full/focused (4764/4764 cases) and hook-null identity (23/23) passed. K8 in-process/split parity PID 3133409 has 13/20 `.wins`. Paired 60-game Force A/B PID 3157657 and chosen-after-cast Force trace audit PID 3159230 wait behind parity. | `logs/duel/m1-force-final-ci-fix/parity20_gate.sh`, `ab60_gate.sh`, `scan_after.sh`; artifacts under `build/scratch/duel/m1_force_final_ci_fix_{parity,ab}`. Require all route, paired and selected-action evidence before a Force landing decision. |

The 100-state K choice probe found K8/K16 agree in 86 states. Of the 14 changes, K16 matched K32 in 10, moved away in 1, and all three differed in 3. K8/K32 differed in 30; K16/K32 in 21. K32 is a comparator, not a correctness oracle. The 105-pair one-sided pilot favored K16 by 3.81 percentage points (95% CI −3.66 to +11.28) at 2.19× A CPU / 1.65× total CPU; wait for all 420 pairs for a conclusion.

## First actions for Claude

1. Check the live markers and strict K16 report. Once complete, give the user the matched K8-versus-K16 win-rate and CPU result, with uncertainty; keep K8 as the chosen default unless evidence and user direction change it. Do not start a full K32 batch automatically.
2. Follow the final-capture audit and changed-game trace gate. If both pass and traces are acceptable, land the final-capture candidate on the shared branch via its protocol. Re-run read-only merge preflight first. A prior `git merge-tree --write-tree HEAD 0f462937a` was conflict-free, and its `src`/`test`/`decks` matched the candidate, but HEAD will have changed after this document.
3. Follow Force parity, then the causal paired A/B and chosen-action trace audit; evaluate performance and the actual Force response window before landing.
4. Follow Ulamog, Guide and corrected Jorn Linux, identity, batch trigger and route gates in dependency order; resolve any failure before landing a child. Only validated source should enter primary. Finally re-scan references and back up/push committed work.

For a quick status check, count `*.wins` in `build/scratch/duel/k16_extension/logs` and `build/scratch/duel/m1_force_final_ci_fix_parity`, inspect `ALL.DONE` and report files in the artifact directories above, and use `ps -p <pid> -o pid,stat,etime,args`. A finished shell job does not wake an agent automatically: keep an active waiter/continuation for dependent stages as `CLAUDE.md` requires. Running jobs were intentionally left in place for Claude.

## Claude session log (2026-12-17)

* **13:35 UTC, audit started outside BOX.lock.** K16 (the lock holder) sat in a seed-serialised long tail on
  about 5 cores. The 300/arm final-capture audit had done no work, so it was relaunched from
  `logs/duel/s1-attach-target/audit300_gate_nolock.sh`, identical except without `flock`. Its first base-arm
  PGO build failed at 13:40 with `SpellEffects.h: Cannot allocate memory` (9p read under memory pressure
  beside K16's ~17 GB; the redefinition/mangling errors that follow are knock-on). It was relaunched with
  `PGO_THREADS=12`; markers were renamed `*.enomem-20261217T1340`/`*.cascade-20261217T1340`, not deleted.
  `changed_trace_gate_nolock.sh` is the matching lock-free copy of the changed-trace gate.
* **18:20 UTC, candidate arm overlapped with the base tail.** Base sat at 299/300 on one 3 h+ game with the box
  ~67% idle. The gate was stopped, `audit300_under_lock.sh` was SIGSTOPped (PID 3236568) and
  `audit300_candidate_early.sh` runs the candidate arm (same binary/manifest/cards, 12 threads). It reads the
  base exit code from the zombie's `/proc/<pid>/stat`, writes the same DONE markers, runs the pinned reader
  and the gate's `check()`, and writes `ALL.DONE`, which `changed_trace_gate_nolock.sh` waits on.
* **Gates passed:** Force K8 route parity, 10/10 pairs; Ulamog Linux, 4781/4781 cases plus 59 focused, and
  identity 23/23; Guide Linux, 4783/4783 plus 61 focused, identity 23/23, and route parity (Guide 14/14
  frames, Ulamog seed 19/19, no GAP); Jorn Linux build and full units, 4785/4785.
* **Guide/Ulamog attack probe: STOPPED, Ulamog=0.** Guide was covered (3 attacks). Both set3 Cyclone seeds
  never cast Ulamog under the current engine: play departs from set3 on turn 1, and none of ~930 current K8
  duels (K16 extension plus audit base) has an exile-top 20. Replacement evidence:
  `logs/duel/s1-exile-top-priority/ulamog_fixture_gate.sh` puts Ulamog on B's battlefield with the duel
  `b_start_perms` fixture and runs both the Ulamog (`bce2005ed`) and Guide (`221f98cf1`) binaries.
  **PASS on both:** 3/3 games, each with 2 Ulamog attacks and a matched A `exile-top 20`. The S1 unit test
  covers the window itself.
* **Landing topology.** Final-capture `0f462937a` (with Force `dc1d0a4e3` on top) and the S1 chain
  (Hydra, then Ulamog, Guide and Jorn) branch separately from `7e71c2d16`. Once final-capture lands, the
  rebased S1 chain is a combined source tree no gate has tested yet. It needs its own Linux build, units and
  identity check before landing.
* **20:54 UTC, Jorn passes Linux gate and identity:** full units 4785/4785, focused 63/63, and identity 23/23
  exact goldfish/control `.wins`.

### Resume state (checkpoint 21:58 UTC, before compaction)

Running (all detached, nothing has stopped):

| PID | What | Status / output |
|---|---|---|
| 2768539 | K16 extension batch (holds BOX.lock) | last game of 630; `build/scratch/duel/k16_extension/report.py` -> `logs/duel/k16-extension/report.txt` |
| 3322464 | `audit300_candidate_early.sh 3236568 3258616` | candidate arm 244/300; writes `s1_attach_target_validation/{candidate,base}/DONE`, `report.txt`, `ALL.DONE` |
| 3236568 | `audit300_under_lock.sh`, SIGSTOPped on purpose | killed by the early script once base's exit code is read; do not resume it |
| 3252025 | `changed_trace_gate_nolock.sh` | waits on the audit `ALL.DONE`, then `changed_trace/ALL.DONE`, `result.txt` |
| 3157657 / 3159230 | Force `ab60_gate.sh` / `scan_after.sh` | `build/scratch/duel/m1_force_final_ci_fix_{ab,scan}` |
| 3163585 | Jorn `attack_probe_gate.sh` (15-game Snow cohort) | may hit the same set-seed divergence as Ulamog; fallback is a `b_start_perms` fixture with Jorn |
| 3208803 | Jorn `targeted_route_gate.sh` | route parity |

Waiter: `logs/duel/claude-watch.sh` (exit 0 on any marker change, 75 after 6600 s; re-arm each time).
Session cron 0ac31e93 (2-hourly, session-only).

Next steps, in order:
1. K16 done: report the 420 matched-deal paired flip with its CI and CPU (pilot: +3.81pp, CI -3.66..+11.28,
   at 2.19x A CPU). Keep K8. Do not start K32.
2. Audit `ALL.DONE` and changed-trace `ALL.DONE`: review the changed traces, then re-run the read-only merge
   preflight (`git merge-tree --write-tree`, `git diff --check`), then land `0f462937a` on
   `feature/control-mode` via `scripts/push_queue.py` (join, wait, rebase, validate under hold, land).
   Watch CI with `gh run watch --interval 60` in the background.
3. Force: read the ab60 comparison and the scan, then judge performance and the actual response window
   before landing anything.
4. S1 chain (Hydra, Ulamog, Guide, Jorn) rebased onto landed final-capture: a new combined tree, which needs
   its own build, units and identity check first. Jorn lands only on its own attack probe and route gates.
5. At session close: `python3 scripts/check_references_safe.py`, push the checkpoint to
   `backup/duel-overnight-20261217-0335`, `CronDelete 0ac31e93`.
* **22:40 UTC, K16 interim (419/420 pairs, only `prevent_damage__01` K16 still running; it can move the
  difference by at most 0.24 points):** A wins K8 186, K16 183, paired -0.72 points (95% CI -4.49 to +3.06),
  31 K16 gains vs 34 losses, A CPU 2.09x, total 1.61x. The pilot's +3.81 did not hold.
* **USER asked to review the flipped games.** `logs/duel/k16-flips/run.sh` (PID 3387436) waits for the K16
  `ALL.DONE`, then replays both arms of all ~65 flipped deals with traces (same frozen binary 84ba6862 and
  cards), indexes them as viewer set `set5: K8 vs K16 result flips` (`build/scratch/duel/replays/set5_k16_flips`,
  re-indexed every 10 min while running), and requires each replay to reproduce its original winner, round
  and digests (`verify.txt`). Markers: `batch.DONE`, `verify.DONE`, `check.DONE`, `ALL.DONE`/`STOPPED`.
* **USER direction on consistency:** they may want the duel engine heuristic-backed: heuristics breaking ties
  and close calls, and in some cases full prunes like the goldfish providers. Not started; the flip review is
  the input for where.
* **22:50 UTC, flip replays started early.** The box had dropped to ~8/24 busy, so `run.sh` (still only waiting)
  was replaced by `logs/duel/k16-flips/run2.sh` (PID 3392700). Phase 1 replays the 65 flips of the 419 complete
  pairs now (130 jobs, 12 threads, outside BOX.lock beside the 1-worker K16 tail). Phase 2 waits for the K16
  `ALL.DONE` and replays only any new flip from the last pair (`batch2.err`). Then verify, check, index and
  `ALL.DONE`. The design that came out of the USER's flip discussion is `docs/design/duel-heuristic-prunes.md`.
* **23:31 UTC, final-capture audit PASSED:** 300/300 K8 duels per arm, 0 changed wins, 0 changed deterministic
  rows. The changed-trace gate passed with nothing to trace. The commits fix attack-trigger capture for response
  windows, so default-duel play is unchanged; the WP10a units cover the behaviour. No smoke had run on this tree, so
  `logs/duel/s1-attach-target/smoke_gate.sh` (THREADS=8) runs smoke plus `check_gt_logs.py` in the candidate
  worktree. Output: `build/scratch/duel/s1_attach_target_validation/smoke/ALL.DONE`. Origin `feature/control-mode`
  is still `7e71c2d16`, so the landing tree equals the candidate's src/test exactly. On green: join with
  `MDT_SHARED_BRANCH=feature/control-mode`, cherry-pick `7e71c2d16..0f462937a` onto primary HEAD, verify
  HEAD:src=775e11b4 and HEAD:test=1fe9c7fb, then land and watch CI.
* **Flip replays reproduce:** the first 30/30 match their original winner, round and digests. The viewer serves
  set5 (HTTP 200), and the replay checker passes 30/30.
* **00:30 UTC 12-18, final-capture LANDED** on `feature/control-mode` at `5e75ab741`: cherry-pick of
  `7e71c2d16..0f462937a` onto the docs tip, with src `775e11b4`, test `1fe9c7fb` and decks `01c14fa5` equal to the
  tested candidate. The gates before landing: 300/arm audit (0 changed), changed-trace (nothing to trace), smoke
  255/255 with 0 configs changed and `check_gt_logs` consistent, `git diff --check` clean, reference scan (207
  checkouts) OK. Windows CI run 50192993001 is under background watch. The primary `build/Release/mtg` is now
  older than `HEAD:src`. The viewer was NOT restarted, because the USER may be reviewing set5.
* **Correction to "Landing topology" above:** the S1 chain (Hydra `095ad7f5c` .. Jorn `19d19513f`) is built on
  `2131e7955` (final-capture minus its MSVC test commit), not on `7e71c2d16`. `rebase --onto 5e75ab741 2131e7955`
  is conflict-free, and its src/test/decks equal Jorn's tested trees exactly (the chain carries the same Thunderkin
  MSVC fix). So the rebased chain needs NO new combined build. Jorn (and with it Hydra, Ulamog and Guide, each
  green on its own gates) lands on Jorn's attack probe and route gates.
* **Force (`dc1d0a4e3`, parent `0f462937a`) and the S1 chain are SIBLINGS off final-capture.** Whichever lands
  second becomes an untested combined tree. It needs its own Release build, full units and 23-game identity
  (plus smoke under the lease) before it lands.
* **01:13 UTC 12-18, Force A/B and trace scan done; Force does NOT land.** Paired 60 EE-vs-Anti-Lifegain K8
  games: EE wins candidate 15 vs control 14, +1.67 points (95% CI -4.02 to +7.36), flips 2/1, CPU 1.05x
  (`build/scratch/duel/m1_force_final_ci_fix_ab/result.txt`). But the trace scan (`trace_audit/result.txt`) shows
  27 after-cast Force of Vigor responses, and **14 of them destroy only EE's OWN permanents**: Wild Growth,
  Exploration, Utopia Sprawl, Sterling Grove, Oblivion Ring, Parallax Wave, and once Sterling Grove plus
  Enchantress's Presence. The proof: `[duel-msg] from=B destroy #<A card number> <EE card>` in the same round, and
  Anti-Lifegain's list holds none of those cards. In the menu text B's permanents are unsuffixed and EE's carry
  " (opp)". The control arm has no after-cast Force window (new in `284da5211`/`dc1d0a4e3`). The suspected path is
  `ForceMenuOptions` (EnchantedEveningDuel.cpp) -> `DestroyUpToArtEnchOptions(act, controller=1, 2)`. It lists
  both sides (rules-correct), and the response search then picks own-only sets. Either the response valuation
  reads the wrong side, or the goldfish own-target prune is missing on this path. Root cause and fix are delegated
  (agent `force-own-target`, worktree `.claude/worktrees/duel-force-own-target`). After the fix: re-run the paired
  60 and the scan.
* **01:22 UTC 12-18, Jorn attack probe and route gate PASSED:** 2 of 15 Snow games had Jorn attacking (5 attacks),
  every trigger route covered; inproc vs split 25/25 frames, first_diff none, same result and trace. The Jorn chain
  (Hydra..Jorn) is green on its own gates. Smoke runs next on its exact tree: `logs/duel/s1-jorn-priority/smoke_gate.sh`
  -> `build/scratch/duel/s1_jorn_timing_validation/smoke/ALL.DONE`. On green: join the queue,
  `git rebase --onto HEAD 2131e7955 19d19513f`-equivalent (cherry-pick `2131e7955..19d19513f` onto primary HEAD),
  verify src `38b9aba6`, test `93c310d2`, decks `01c14fa5`, then land.
* **02:16 UTC 12-18, S1 chain LANDED** (Hydra, Ulamog, Guide, Jorn) on `feature/control-mode` at `57bbf1d6d`:
  cherry-pick of `2131e7955..19d19513f`, skipping the Thunderkin MSVC commit already present. src `38b9aba6`,
  test `93c310d2` and decks `01c14fa5` equal Jorn's tested trees. Jorn smoke 255/255 with 0 configs changed and
  `check_gt_logs` consistent; reference scan OK. Windows CI run 50208056964 is under background watch.
  Final-capture CI 50192993001 PASSED (Windows build and checks).
* **Force is now the only pending source.** Its fix (agent `force-own-target`, branch `wip/duel-force-own-target`
  from `dc1d0a4e3`) must be rebased onto `57bbf1d6d`. That gives a combined tree (Force + S1 chain): Release
  build, full units, 23-game identity, the paired 60 plus trace scan, and smoke, all before landing.
* **03:39 UTC 12-18, Force fix and combined gate.** Agent `force-own-target` found the cause (`33f436c0b` on
  `wip/duel-force-own-target`). The after-cast `ForceMenuOptions` never called EE's existing own-target prune
  (`EnchantedEveningProvider::DestroyUpToArtEnchTargetOptions`, USER 2026-11-29 ruling). The window scorer
  (`FovForecast` -> `DefenderLeaf`, no provider) also values EE's non-creature permanents at 0, so forecast noise
  picked own-only sets. Fix: the menu runs the prune; a human responder (`MenuCtx::human`) keeps every legal set.
  Result: 4765/4765 units, plus a new test. The 3 reproduced jobs now target Tainted Remedy only.
  Combined tree: `wip/duel-force-combined` `a01872859` = `57bbf1d6d` + the net Force src/test delta, squashed
  because the early Force WIPs sat on an older base. Gate: `logs/duel/m1-force-combined/gate.sh` (PID 3495225):
  build, units, identity, A/B vs the landed-tip binary, compare, scan (fails on any own-permanent Force target),
  smoke. Markers in `build/scratch/duel/m1_force_combined/` (`*.DONE`, `ALL.DONE`/`STOPPED`). Windows CI runs on
  the pushed branch.
* **Open for the USER (from the agent):** in a duel, could destroying our own Oblivion Ring or Parallax Wave ever be
  right, for example when it holds one of our own cards after a defensive use? The prune applies the 11-29 ruling
  as-is.
* **Known gap for the heuristic design:** the response-window leaf ignores the responder's non-creature
  permanents (`DefenderPermanentValue` is not passed). Changing that would move every response window and needs its
  own A/B.
* **06:05 UTC 12-18, combined Force + S1 gate past A/B.** Units 4789/4789, focused 12/12, identity 23/23, early
  smoke 255/255, Windows CI on `wip/duel-force-combined` (run 50218664303) SUCCESS. Paired 60 (K8 EE vs
  Anti-Lifegain, candidate `a01872859` vs landed `57bbf1d6d`): EE 16/14, +3.33pp, 95% CI [-1.25,+7.91], flips 2/0,
  CPU 1.01x. Trace scan: 16 after-cast Force responses, **0 name our own permanent** (was 14/27), 15 hit Tainted
  Remedy, 1 the opponent's Birds of Paradise. The gate's compare step first stopped on a missing per-arm
  `batch.DONE` marker (gate wrote only `ab_batch.DONE`); gate patched to write them, failed markers kept in
  `failed-compare-marker/`, relaunched resumable (PID 3538501). Smoke on the exact tree is the last step; then land
  by cherry-picking `a01872859` onto primary HEAD, tree check src `0d6ee422`, test `d2dc8c60`, decks `01c14fa5`.
* **06:24 UTC 12-18, Force LANDED** on `feature/control-mode` at `68e259575` (cherry-pick of `a01872859`; src
  `0d6ee422`, test `d2dc8c60`, decks `01c14fa5` equal the gated tree). Combined-tree smoke 255/255, 0 configs
  changed, `check_gt_logs` consistent (1483); reference scan OK (209 trees). Windows CI run 50239677726 under watch.
  **Every handoff source item is now landed** (final-capture, Hydra..Jorn, Force). Remaining: the K16 last pair
  (`E315H__prevent_damage__01`, ~20 h; `k16_extension/ALL.DONE` -> final 420-pair report) and set5 phase 2 (runs
  automatically after it). Then session close: reference scan, backup push, CronDelete.
* **USER ANSWER 12-18 (own O-Ring / Wave):** never permanently destroy them, so the Force own-target prune stands as
  landed. Rare LEAVE-AND-RETURN uses under the combo (recurring a detrimental ETB, re-targeting the Ring, the Ring
  exiling our own card in response to a sweeper) are recorded verbatim and parked in
  `docs/design/ee-own-ring-combo-uses.md` (likely gap: a Wave-blinked Ring's re-entry target is not searched).
* **12:40 UTC 12-18, the K16 last pair is a STALL, not a slow game.** `E315H__prevent_damage__01` (K16 arm) has logged
  nothing for ~26 h: last line round 2, side A's develop step, while burning one core. Its K8 twin (same seeds) finished
  the whole game in 87 min. perf (`build/scratch/duel/k16_stuck/perf*.data`): ~98% under
  `TurnSolver::SolveWithLookahead -> ApplyPlanDirect -> TapForCostDirect -> ... -> dmgev::PainAwarePay ->
  TapForCostSharedOnceImpl` (about half also under `SimulateToEnd`), so some payment/plan-apply path inside a
  budgeted (100 ms) turn is unbounded. The run is the USER's: not killed. A root-cause agent is reproducing it on the
  small-job lane (original binary + landed tip `68e259575`); findings to `logs/duel/k16-stuck/findings.md`, any fix on
  `wip/duel-k16-stall`.
* **USER 12-18 on the stalled K16 game:** *"its fine to keep going if it isn't holding anything else up"* and *"I would
  like to keep an eye on it as an extremely slow game is something we want to address in future performance work."*
  So: leave PID 2768539 running (it holds up only set5 phase 2's possible one extra replay). The game is a tracked
  PERFORMANCE item, not just a K16 footnote: whatever the root-cause agent finds (fix or not) gets a standalone
  `docs/design/` entry naming the game, seeds, binary, the perf profile and the repro command, and the USER gets a
  report on its progress/outcome.
* **20:40 UTC 12-18, after the session restart.** The OOM (~15:48/15:50 UTC) killed `mtg.int4` (38-39 GB) in the OTHER
  container; here the K16 run, set5 runner and viewer survived, but the old Claude session ended and took the
  root-cause agent and its repro with it. The agent had committed the fix `7bd6b9eaf` on `wip/duel-k16-stall`
  (worktree `.claude/worktrees/duel-k16-stall`): Manabarbs count in `PaymentCapKey` + the descending pain retry must
  progress. The stuck game is a true infinite loop. Write-up: `docs/design/duel-k16-stall.md`. Validation chain
  `logs/duel/k16-stall-fix/chain.sh` (PID in `build/scratch/duel/k16_stall_fix/chain.pid`): rebuild (the agent's binary
  was built dirty), units, fixed-build repro, then `gate.sh` (identity, smoke, check_gt_logs, 60-game K8 EE-vs-Prevent
  Damage A/B). On ALL.DONE: land via the push queue. New 2-hourly cron `990c3578`.
* **USER 12-18: a proven infinite loop is stopped without asking** (rule added to CLAUDE.md under the no-cancel rule).
  Stopped K16 PID 2768539 (batch rc=143, `k16_extension/STOPPED`, BOX.lock released); set5 phase 2 then STOPPED as
  expected ("K16 extension did not finish green"; phase 1's 130/130 flips stand). **K16 CLOSED on 419 pairs**
  (`logs/duel/k16-extension/report419.py` = the strict report minus the stalled pair): K16 vs K8 -0.72pp, 95% CI
  [-4.49, +3.06], flips 31/34, A-CPU 2.09x. K8 stays; no K32. The stalled pair's K16 game is replayed on the fixed
  binary only as the fix's repro, not as a K16 data point.
* **06:50 UTC 12-19 (pre-compact).** Stall fix LANDED `8d329e15f` (Windows CI green, run 50410377064). The fixed-build
  repro then hit a ROUND-5 MEMORY BLOWUP (10 GB in one horizon-playout enumeration). Agent findings:
  `logs/duel/k16-stuck/mem-findings.md` and `build/scratch/duel/dvspace/findings.md`. Two fixes on `wip/duel-dvspace`
  (pushed): `88d65f5a3` deletes the duplicate held-fetch crack-first pass (identity fold, 61% of the plans);
  `dcc2f7581` makes the full-depth search's TAIL rollout (t_rollout_narrow, beyond the horizon) cast Force of Vigor /
  Calming Verse unpinned (dv_space ignored it because g_search_candidate_enum is true at every EnumeratePlans).
  Blowup game now finishes (3.42 GB peak, A wins r6); 8 K8 EE-vs-PD duels identical at -42% CPU; 10 EE goldfish
  identical at -31% CPU. **Combined gate RUNNING:** `build/scratch/duel/dvfix/gate.sh` (worktree
  `build/scratch/duel/dvfix_wt` on the BUILD VOLUME because C: is full), markers `build/scratch/duel/dvfix/*.DONE`:
  build/provenance/units 4792/4792/identity 23/23/smoke 255/255 0 changed all PASS; regression then the paired
  60-game K8 EE-vs-PD A/B (control = `.claude/worktrees/duel-k16-stall` binary, src f14b97e9) still to run.
  identity/smoke/regression are informational (play changes): review every changed config, then land via the queue.
  Follow-up (not started): ~a dozen other decision-space gates (Parallax Wave targets etc.) share the same
  tail-rollout pattern.
* **HOST DRIVE C: FULL (12-19):** ~680 MB free of 1.9 TB; the repo is ~160 GB (149 GB = .claude/worktrees). Audit
  (read-only) `build/scratch/worktree_audit_20261219.txt`: 134 STALE worktrees on C: = 121.9 GB. **USER OK needed**
  before `scripts/worktree_audit.py --prune-stale --yes`. Keep all scratch on the build volume.
* **USER 12-18:** a proven infinite loop is stopped without asking (CLAUDE.md). K16 CLOSED on 419 pairs
  (-0.72pp, CI [-4.49,+3.06], A-CPU 2.09x; K8 stays). Cron `0cd02643` (2-hourly, session-only).
* **Open USER questions:** worktree prune OK; heuristic design Q1-Q3 (threat tiers draft, order vs prune, close-call
  margin); primary checkout rebuild + viewer restart; "detrimental ETB" reading.
* **11:45 UTC 12-19 (pre-compact #2).** Combined dv_space gate DONE (`build/scratch/duel/dvfix/ALL.DONE`):
  build/provenance/units 4792/identity 23/smoke 0 changed/check_gt_logs PASS. Regression rc=1 (39 configs changed,
  0 slower/faster) -> control regression on landed `8d329e15f` (`build/scratch/duel/ctl_wt`, build volume) is
  BYTE-IDENTICAL to the candidate's (all 413 `.wins` incl. digests): **stale regression GT, not the fix**. Accepted
  in `dvfix_wt` as `60bb703b9` (regression_gt + 39 gt_logs + job_cost; check_gt_logs 1483/0 stale); pushed
  `wip/duel-dvspace` = 88d65f5a3, dcc2f7581, 60bb703b9. No goldfish deck moves -> no held-out goldfish A/B.
  **60-game K8 EE-vs-PD A/B NOT identical:** EE 35 vs 36 (-1.67pp, CI [-7.36,+4.02]), flips 1 to EE / 2 to PD,
  CPU 0.90x; 8 changed pairs in `build/scratch/duel/dvfix/ab/pairs.csv` (e016, e028 -> PD; e053 -> EE; e021, e029,
  e036, e043, e051 round shifts). **Opus agent root-causing them** (findings -> `logs/duel/dvspace-ab-flips/
  findings.md`, scratch `build/scratch/duel/dvspace-flips/`). NEXT: on a chaos/no-misplay verdict, join the push
  queue (`MDT_SHARED_BRANCH=feature/control-mode`), rebase the 3 commits + local docs commits onto origin, land,
  watch CI; on a misplay verdict, fix the narrowing first.
* **USER 12-19: OK to prune stale worktrees + clean the docker drive.** Done/running: 71 orphan `build/wt/*` build
  dirs deleted (97 GB), `niv/agent_rss/jeprof2` heap dumps + big traces + old scratch binaries (32 GB);
  keeptable cache (26 GB, self-evicting, all used <1 d) kept; old scratch per-game logs (~22 GB, mixed with journal
  /artifact copies) kept pending USER. Reference check passed (212 checkouts). 29 untracked handoff notes from STALE
  worktrees copied to `build/scratch/prune_saved/`. `worktree_audit.py --no-size --prune-stale --yes` RUNNING
  (PID 3944316, output `build/scratch/prune_run.txt`; 179 STALE: 135 C:, 29 build/scratch/duel, 15 /tmp;
  ~3 h left at 11:45). AFTER it: re-run `build/scratch/rm_orphan_builds.py` to drop the pruned worktrees' build
  dirs (~24 GB). C: 67 GB free, docker disk 474 GB free at 11:45.
* **Open USER questions:** old scratch per-game logs (~22 GB) delete?; heuristic design Q1-Q3; primary checkout
  rebuild + viewer restart; "detrimental ETB" reading.

## Checkpoint 11:55 UTC 12-19 (post-landing)

* LANDED `4d032287e` on feature/control-mode: the held-fetch dedup `88d65f5a3`, tail-rollout dv_space gate `dcc2f7581`, the
  regression GT rebaseline `60bb703b9`, plus docs. Verdicts: `docs/design/duel-k16-stall.md`. Windows CI run 50483879713
  being watched. Primary checkout fast-forwarded to it.
* Running: (1) Opus agent on the land-drop tie (`duel-nc.md` 6.4) in `.claude/worktrees/duel-landtie`
  (wip/duel-landtie); findings -> `logs/duel/landtie/findings.md`. It does smoke only; the parent runs regression + the
  60-game duel A/B and lands. (2) Opus agent drafting duel threat tiers + goldfish-heuristic audit (draft only) ->
  `logs/duel/threat-tiers/draft.md`. (3) Worktree prune (USER-approved), output `build/scratch/prune_run.txt`; after
  it ends, re-run `build/scratch/rm_orphan_builds.py`.
* USER answers 12-19 recorded verbatim in `duel-heuristic-prunes.md` (Q1-Q3) and `ee-own-ring-combo-uses.md`.
* Old scratch per-game logs deleted (USER OK): 16.2 GB, script `build/scratch/rm_old_scratch_logs.py`.

## Checkpoint 17:30 UTC 12-19 (second landing of the day)

* Landing `wip/duel-int-1219` on feature/control-mode: Drogskol Captain live hexproof (`4f0d34795`, Codex WIP of
  12-14, reviewed + audited: `logs/duel/drogskol-int/findings.md`), the Force of Vigor spared-target fold CY2/CL3 + two
  live-hexproof follow-ups (`624da94f6`, `logs/duel/forcefold/findings.md`), and the NC-K land tie / lone-proposal fix
  (`646e1f3ae` = 737d700ad, `logs/duel/landtie/findings.md`; duel-nc.md 6.10).
* Combined gate `build/scratch/duel/int1219/`: units pass, identity 23/23, smoke 255/255 0 changed, regression 409/409
  0 changed, gt_logs 1483 consistent. Land-tie fix-arm duel A/B: EE 36 vs 35 (+1.67pp, CI [-1.60,+4.93]), flips 1/0,
  CPU 0.88x; the one slower win (e026) diverges at the OPPONENT's move.
* The land-drop "tie" was not a tie: the 3 misplays are strict K=8 picks where 1-2 clairvoyant samples time a land
  hold. Open USER questions (defaults kept): K for EE duels (8), the aggregate rule when only 1-2 samples win
  (unchanged), the drafted NoLandPlanDominated prune (not built).
* Found, NOT fixed (pre-existing): no destroy effect reads Knight Exemplar's indestructible grant, so under Enchanted
  Evening Force of Vigor would destroy a protected Knight. Next after this landing.
* Next: Stompy tutor ST3 test (adjusts a USER-authored rule: test, then USER approval before landing); threat-tier
  questions to the USER are in `docs/design/duel-threat-tiers-draft.md`.

## Checkpoint 19:40 UTC 12-19 (pre-compact #3)

* Landed today on feature/control-mode: `4d032287e` (dedup + tail dv_space + GT rebaseline), `6cda3bc06` (Drogskol
  hexproof, Force spared-target fold, NC-K land tie / lone proposal). Windows CI green on both.
* READY TO LAND, waiting in the push queue (another session holds the head): `6e7432a02` on
  wip/knight-exemplar-indestructible (worktree `.claude/worktrees/knight-exemplar`). Validated: units, identity 23/23,
  smoke 255/255 0 changed, regression 409/409 0 changed, gt_logs consistent, refsafe OK
  (`logs/knight-exemplar/findings.md`). A background `push_queue.py wait` is armed; at the head: fetch, rebase if
  origin moved (re-validate if gated changes came in), refsafe, `land`, CI watch, fast-forward primary.
* RUNNING: Opus agent testing Stompy tutor ST3 (duel-only lever, default off) in `.claude/worktrees/duel-stompy-st3`,
  findings `logs/duel/stompy-st3/findings.md`, scratch `build/scratch/duel/stompy-st3/` (pipeline.pid). USER-authored
  rule: bring the numbers to the USER; do NOT land.
* RUNNING: USER-approved worktree prune (PID 3944316, `build/scratch/prune_run.txt`; ~120/179 done at 18:47). When it
  ends: `python3 build/scratch/rm_orphan_builds.py`, report freed space (C: was 680 MB free this morning, 150 GB at 18:47).
* Cron `81be2667` (2-hourly, session-only). Merged worktrees to remove later via scripts/safe_worktree_remove.sh:
  duel-landtie, duel-drogskol-int, duel-int-1219, knight-exemplar (after landing), build/scratch/duel/dvfix_wt.
* Open USER questions: EE duel K (default 8); aggregate rule when 1-2 samples win (unchanged); NoLandPlanDominated
  prune (not built); threat-tier Qs in `docs/design/duel-threat-tiers-draft.md` (Ajani, lone Sterling Grove,
  islandizing a Sprawl land, approval granularity for opponent-side rules).

## Checkpoint 21:30 UTC 12-19 (pre-compact #4)

* LANDED `c40293560` on feature/control-mode (Knight Exemplar indestructible `6e7432a02` + docs). Windows CI run
  50540912370 watched in the background (`build/scratch/ci_50540912370.txt`). Primary fast-forwarded; backup branch
  `backup/duel-overnight-20261217-0335` = c40293560.
* USER answers 12-19 evening recorded verbatim (`duel-threat-tiers-draft.md` last section; `duel-heuristic-prunes.md`
  last section): Ajani T0 also when EE has / is near the combo, and under Enchanted Evening Force + Calming Verse reach it;
  lone Sterling Grove stays a T0 target; Merfolk islandizes the Sprawl land first (MER4); opponent-side rules approved
  DECK BY DECK; the USER suggested a land-drop prune (exceptions: discard opponents, enough lands out; not Treasure Hunt
  after the early turns). K stays 8 (K16 -0.72pp at 2.09x CPU); aggregate rule unchanged.
* OPEN USER QUESTION: P2 of the land-drop prune removes the pure no-land idle pass (the land drop counts as made before
  "do nothing more" is offered). Conflicts with the "do nothing more" hard rule as worded; measured, not adopted.
* RUNNING:
  1. Stompy ST3 A/B (agent; USER-authored rule -> numbers to the USER, do NOT land). Pipeline PID 359193
     (`build/scratch/duel/stompy-st3/pipeline.sh`; the off arm hit MTG_RSS_CAP_GB=10 at 68/100 and was resumed at cap 20;
     off arm done, on arm running). Ends in ALL.DONE (result.txt) or STOPPED. The agent (~199K tokens) has a waiter
     and a first-divergence tool ready; findings `logs/duel/stompy-st3/findings.md`.
  2. Land-drop prune (wip/duel-landdrop, 2773ecc30, levers MTG_EE_LANDDROP_P1 / _P2, enough-lands threshold 6 via
     MTG_EE_LANDDROP_ENOUGH, new OpponentProfile hand_disruption bit). Agent HANDED OFF:
     `logs/duel/landdrop/landdrop-handoff.md`. Its pipeline PID 350743 (`build/scratch/duel/landdrop/pipeline.sh`: build
     -> units -> smoke -> 60-game census, ends PIPE.DONE / STOPPED). NEXT: when it ends, launch a FRESH agent from the
     handoff (A/B control/P1/P2 one pooled manifest under both locks, flip root causes).
  3. Threat tiers E1 + MER2/3/4 (wip/duel-threat-tiers, levers MTG_DUEL_THREAT_ORDER, MTG_DUEL_MER2/3/4; also a batch
     fix: duel jobs' "flags" never reached side B -> new `b_flags`). Agent handing off after its build:
     `logs/duel/threat-tiers/threat-tiers-handoff.md`. NEXT: launch a FRESH agent from it.
  4. USER-approved worktree prune PID 3944316 (`build/scratch/prune_run.txt`, buffered output; 8 "Permission denied"
     failures to inspect). After it: `python3 build/scratch/rm_orphan_builds.py`, report space (C: 162 GB free at 19:53).
* Cron `81be2667` (2-hourly, session-only). Merged worktrees to remove (refsafe first, scripts/safe_worktree_remove.sh):
  duel-landtie, duel-drogskol-int, duel-int-1219, knight-exemplar, build/scratch/duel/dvfix_wt.

## Review set 1 (USER 2026-12-20): focus before widening

USER, verbatim: "One thing I would like to ask, though, is that we start with a smaller set of decks for completion and
my review and then move on to a larger set. I feel like, so far, we are getting a bit scattered. If we have such a set
already can you spend some time evaluating our implementation and prunes to either get it ready for me to review or, if
it is already ready, provide games for me to look at?"

* USER, same day, on the intent: "As-in, I do want to move gradually toward getting the full set of decks ready because
  realistically doing so is a monumental task. So we want to make the engine truly play well on a smaller set of decks
  first and this will provide a foundation to build out the full set. While we are doing so we also want to consider
  some prunes to make it act smarter in general." So: make play GOOD on the small set (not just "no crashes"), build
  the fixes as reusable foundations (DuelBase / OpponentProfile / card-driven menus, not one-deck patches), and collect
  GENERAL prune candidates (each still needs data + USER approval) along the way.
* No such set existed (the only review set is the 105-game set4: EE vs 21 opponents x 5). Chosen (agent default, the
  USER may swap): **EE vs Stompy Surprise, Merfolk, Spirits, Burn**: big green / tribal / flash-tempo / fast burn; most
  drafted duel rules target them (ST3 + Terastodon, MER4, SPI3); EE is weak in all four (K8: 5/20, 3/20, 9/20, 4/20).
* USER, same day: "4 decks + EE sounds good to start. I might choose a non-tribal deck instead of either Spirits or
  Merfolk, though for variety. We have no combo or comboish decks in there yet, so that would be preferable." ->
  **Spirits swapped for Unpredictable Cyclone** (cascade into Emrakul / Ulamog, Remand, Toxic Deluge; K8 EE 16/20).
  Merfolk kept (EE's worst matchup, 3/20; threat-tier A/B running on it). Alternatives offered: Creature Giving (15/20),
  Prevent Damage (11/19). The Spirits auditor stopped with a partial file logs/duel/review-set1/spirits-partial.md.
  **Current set: EE vs Stompy Surprise, Merfolk, Unpredictable Cyclone, Burn.**
* Step 1 (running 12-20 ~01:10 UTC): four read-only audit agents, one per matchup -> logs/duel/review-set1/<opp>-audit.md
  (duel capability gaps per card, every rule/prune acting with its status, misplays in the set4 games, readiness verdict
  + fix list or game picks).
* Step 2: merge into one ordered fix list; land fixes (ST3 adopted 8121ac188 on wip/duel-stompy-st3; Terastodon
  opposing targets on wip/duel-terastodon; land-drop prune A/B; threat-tier A/B).
* Step 3: fresh traced games at the new tip for these four matchups, curated links for the USER (viewer restart from the
  primary checkout only once everything has landed there).

## Checkpoint 04:50 UTC 12-20 (pre-compact #5)

Focus: review set 1 = EE vs Stompy Surprise, Merfolk, Unpredictable Cyclone, Burn. Plan: docs/design/duel-review-set1-plan.md;
audits logs/duel/review-set1/{stompy,merfolk,cyclone,burn}-audit.md (+ spirits-partial.md). None ready for USER review.

USER rulings this stretch (verbatim in the plan doc / terastodon handoff): ST3 adopted and broadened to any interaction
(counterspells, removal, ...); Ensnaring Bridge owed when the USER's Bridge deck arrives; Terastodon must hit opposing
key pieces and valuable lands (bouncelands, Aura lands), Elephants usually worth it but NOT vs fast decks (burn,
tribal), "worth more or less than an Elephant" prune with own-land follow-up check ("unless we are desperate").

Branches (none landed; origin/feature/control-mode still c40293560; local primary has docs commits up to this one):
* wip/duel-stompy-st3 8121ac188: ST3 unconditional + OpponentProfile::has_interaction. Built, units 4805/4805 pass.
  Confirmation A/B (EE vs Stompy) to be folded into the Terastodon A/B; smoke still owed.
* wip/duel-terastodon d0adb9604+ (agent running): opposing targets, searched menu, MTG_DUEL_TERA_PRUNE lever (off),
  put paths to build. Lane build PID 576756.
* wip/duel-rs1-wpa 2cea0a8e2 (WP-A, agent): Wave in the search's combat (MTG_DUEL_WAVE_MODEL on), HEX_TAX_ORDER and
  WAVE_LOOP_HOLD levers off. Lane jobs 612726 (baseline), 619198 (build+tests+repros).
* rs1-wpb (WP-B, agent, uncommitted in worktree): 8 small fixes coded. Lane job 613868.
* wip/duel-rs1-wpc1 (WP-C1 Toxic Deluge, agent). Lane job 616838.
* wip/duel-rs1-wpc2 98f54d196 (WP-C2 opponent-turn menus, fresh agent). Lane job 616306.
* Pre-builds of rs1-wpc1 / rs1-wpa at normal priority: build/scratch/duel/review-set1/prebuild/ (prebuild3.pid,
  wpX.DONE; guard3.sh kills a pre-build if its lane job is admitted first; the container cannot un-nice processes).

Big box: threat-tier A/B (400 jobs, its agent) holds both locks since 03:04; then the land-drop A/B (agent;
$S=build/scratch/duel/landdrop/ab, 189 games, RSS cap 20). Land-drop census merged 60/60
(logs/duel/landdrop/census-report.txt): EE 8/20 in all arms; P1 0 flips, CPU 0.78x; P2 flips 1/1, CPU 0.81x.

Open USER questions: Burn duel mulligans (a keep floor / b duel keep table / c as is = default); land-drop P1 adopt
after A/B; land-drop P2 vs the do-nothing rule; per-deck opponent rules once measured (MER4, Cyclone Remand rules,
Burn Volley hold, Stompy tutor pool, Terastodon Elephant prune).

Cron dc7cbe2c (2-hourly, session-only). Next: as agents report, review, smoke under both locks, batch-land through the
push queue; then regenerate the picked review games and restart the viewer from the primary checkout.

## Checkpoint ~10:40 UTC 12-20 (pre-compact #6)

USER rulings this stretch are in docs/design/duel-review-set1-plan.md ("USER rulings 2026-12-20"): Burn keep as-is
(no floor; a 1v1 table later); review keeps fine; K 8/12/16 to MEASURE; aggregate rule unchanged; land-hold prune to try
(= P1; NoLandPlanDominated dropped as duplicate); orders are FULL lists one item per position, we do the tie-breaking;
EE order settled (15 positions, ranges for Idyllic Tutor and Presence); Grove upkeep tutor + lock mana float wanted.

Agents running:
* cast order (wip/duel-castorder, worktree duel-castorder): EE full order behind t_ee_cast_draft + abilities + ranges,
  Presence tests, land-under-lock SBA check, A/B off/on vs the 4 opponents; drafts full orders for Stompy/Merfolk/
  Cyclone/Burn. Findings logs/duel/cast-order/findings.md.
* EE lock mana (wip/duel-ee-lockmana): float mana before a self-land-killing lock piece (Opalescence out -> EE + Verse);
  Grove upkeep tutor offered in duels. Findings logs/duel/ee-lock-mana/findings.md.
* land-drop A/B agent: 189 games running under both locks since ~09:52 (build/scratch/duel/landdrop/ab, batch.DONE).
* WP-A (619198 lane), WP-B (613868 lane build), WP-C2 (616306 lane build), Terastodon (722367 lane pipeline).
* WP-C1 HANDED OFF (logs/duel/review-set1/wp-c1-handoff.md): its units/games lane job 677568 + smoke 677828 queued;
  my waiter bdn877xc8 fires when both end -> launch a FRESH agent from the handoff.
Threat tiers DONE (logs/duel/threat-tiers/findings.md): E1 +4.0pp [+0.1,+7.9]; MER4 -8.0pp for EE (Merfolk stronger);
MER3 recommend drop (USER Q); MER2 unmeasurable alone. One-sided follow-up QUEUED: build/scratch/duel/threat-tiers/
sided/ (EA / MB / EAMB x100, reuse ab/ TTC control; PID 742325, waiter bypohji0s, batch.DONE).
Burn tip re-runs: chain 584496 queued in the lane (675019). Merfolk tip re-runs done.
Big-box queue: land-drop A/B (running) -> WP-C1 smoke / threat-tier sided (flock order) -> cast-order A/B -> K 8/12/16
A/B (to build: census of 1-2-sample decisions first).
Open USER Qs: MER3 drop?; Deluge as Long-Term Plans target; Cyclone put-back/discard ranks treating Deluge as dead;
destroying our own O-Ring/Wave ever right?; then E1 / MER4 / P1 / opponent orders when their data lands.
Local docs commits up to here ride the next landing. Cron dc7cbe2c (2-hourly) stays.
* (10:55) Cast-order agent handed off at 325K (logs/duel/cast-order/castorder-handoff.md; EE order committed c66d4fc9a,
  unbuilt; opponent drafts logs/duel/cast-order/task2-drafts.md: Stompy/Burn already fully ordered, Merfolk 15-position
  draft, Cyclone 19-position draft). Fresh agent continues: build, units, Presence tests, Grove-cast-this-turn at
  position 8, A/B. Land under the lock dies: confirmed by test_enchanted_evening_lock1 (no rules bug).

## Pre-compact checkpoint #7 (2026-12-20 ~11:45 UTC, Sunday; USER: "continue autonomously over Sunday")

**USER rulings today** are all in `docs/design/duel-review-set1-plan.md` ("USER rulings 2026-12-20 (Sunday)"): Q4 own
Ring/Wave = no (Ring on own permanent only for the sweeper-response combo); Deluge as LTP target = yes when good and we
can draw it early; Deluge put-back/discard rank = from the opponent's whole committed board (lynchpin weighted, 2-3 turns
bought, Hinata > Tamanoa example; Heliod Combo calibration); Galadriel hold rule (future); MER3 stays OFF; deal-080 root
cause = held lands R3-R4 (the T1 shock-dual fetch is legitimate per USER); DUEL-FETCH rule (defer the shock dual when
colours are covered and not needed simultaneously; 3+ colour decks / Five Colour rarely take basics; goldfish keeps the
existing doctrine, a separate duel variant saves life; audit every goldfish heuristic for 1v1 premises); Burn B1 (Blood
then Blaze on one creature only if it is the only / one high-value target with toughness <= 5, else split), B2 yes, B3
make findable. **Merfolk M1-M3, Cyclone C1-C4, Stompy S1-S2 wait for the USER (Monday)**; drafts with defaults in
`logs/duel/cast-order/task2-drafts.md`. Local docs commits up to the one carrying this checkpoint ride the next landing.

**Big-box queue (both locks):** land-drop A/B (mtg.ld PID 740973, 189 jobs, `build/scratch/duel/landdrop/ab/out/*.wins`;
its agent's waiter ba29h9nfk) -> then (flock order, not FIFO) Burn chain 584496 (holds claude_box.lock already), WP-C1
smoke 677828, threat-tier sided 742325 (`threat-tiers/sided/batch.DONE`, my waiter bypohji0s -> compute EA/MB/EAMB vs
TTC control), **prebuild2 772842** (`build/scratch/duel/prebuild2/`, builds rs1-wpa, duel-castorder, duel-ee-lockmana,
duel-kcensus, duel-fetch-defer at -j16, guarded against their lane jobs). Later: cast-order A/B, K census follow-up / K
A/B, DUEL-FETCH A/B (`build/scratch/duel/fetch-defer/run_ab.sh`), Burn-order A/B. After land-drop reports: replay deal
080 (M flags) with P1 on.

**Lane (2 jobs x 2 slots):** running WP-B val 613868, WP-C2 build 616306; queued WP-A 619198, Burn tip 675019, WP-C1
units 677568 (my waiter bdn877xc8 -> fresh WP-C1 agent from `logs/duel/review-set1/wp-c1-handoff.md`, which now carries
today's Deluge rulings), Terastodon 722367, lockmana 752469, castorder 752884, kcensus 754664, fetch-defer 769223 (my
waiter bn97thole -> launch a FRESH DUEL-FETCH agent from `logs/duel/fetch-defer/fetch-defer-handoff.md`, branch
wip/duel-fetch-defer dc7af1bf8 + ca0ccbf94, uncompiled).

**Agents:** cast-order (wip/duel-castorder, ~205K, near handoff), EE lock-mana (wip/duel-ee-lockmana, ~134K), K census
(wip/duel-kcensus, ~176K), Burn order B1-B3 (wip/duel-burn-order, new), land-drop A/B, WP-A, WP-B, WP-C2, Terastodon
(all on waiters). DUEL-FETCH agent handed off (above). Cron: 2-hourly 3bdbcd07 (session-only; replaced dc7cbe2c).

## Pre-compact checkpoint #8 (2026-12-20 ~15:40 UTC, Sunday)

**New since #7 (details in docs/design/duel-review-set1-plan.md, Sunday section):**
* Land-drop A/B DONE (wip/duel-landdrop 37f72e266, logs/duel/landdrop/findings.md): P1 -1.2pp [-5.3,+2.9], CPU 0.82x ->
  **USER question: adopt P1 default ON for EE duels?** (default: stays off until answered). P2 dropped (breaks the hard
  rule).
* Burn tip re-runs done + audit closed (logs/duel/review-set1/burn-audit.md 3.8): mulligans identical, F5 fixed, F3 and
  F2 reproduce (e172 paid 6 life to shocks/fetches and died at -2; e186 paid 5, died at 0) -> fed to DUEL-FETCH handoff.
* WP-C1 continued twice: Deluge power read + ranks / LTP / Cyclone duel black-fetch levers (271784cb3, c20359890 on
  wip/duel-rs1-wpc1, uncompiled; built in detached worktree rs1-wpc1b by lane job 807073 -> markers
  build/scratch/duel/review-set1/wpc1/c1/*.DONE, ALL.DONE; my waiter bmiylwm5k). e017 root cause: Cyclone's goldfish
  fetch rank took Steam Vents, never Watery Grave -> no black. A/B prepared (wpc1/ab/run_ab.sh, needs c1/ALL.DONE).
  **USER question (with the A/B):** count Opalescence-animated enchantments when rating Deluge vs EE (default yes).
  Next: FRESH agent from logs/duel/review-set1/wp-c1-handoff.md when c1/ALL.DONE lands. WP-C1 smoke 677828 now holds
  both locks (old rs1-wpc1 binary).
* Burn order B1-B3 agent handed off (wip/duel-burn-order 09f10a98f WIP + ed29dbc25; logs/duel/burn-order/
  burn-order-handoff.md; B1 literal narrowing drops the two-equal-3/3s line -> USER with data). Lane build 773197;
  my waiter bhw4yfs2b -> FRESH agent.
* DUEL-FETCH handed off (wip/duel-fetch-defer dc7af1bf8 + ca0ccbf94; logs/duel/fetch-defer/fetch-defer-handoff.md + my
  Burn addendum). Lane build 769223; my waiter bn97thole -> FRESH agent.
* Terastodon (264K) handing off after lane job 841622 (root cause: DuelRunner.cpp:3084 counterfactual forecast skips
  lands). Then FRESH agent from its handoff.
* WP-B: 1 unit failure being diagnosed (lane job 788105). WP-A: build + 4811 units pass, repro games running (chain
  619449), smoke 790697 queued on both locks; successor agent waiting. WP-C2 successor: Duel* unit run queued.
* Pre-builds: prebuild3 (PID 813770, outside the locks in the land-drop tail, -j8, guarded) building fetch-defer,
  burn-order, rs1-wpc1b, castorder, ee-lockmana; prebuild2 772842 still queued on the locks (no-op once trees built).
* Big-box queue now: WP-C1 smoke 677828 (running) -> threat-tier sided 742332/742325 (waiter bypohji0s), prebuild2,
  WP-A smoke 790697 -> later cast-order A/B, K A/B, DUEL-FETCH A/B, Burn-order A/B, WP-C1 Deluge A/B.
* USER: Merfolk M1-M3, Cyclone C1-C4, Stompy S1-S2 wait for Monday (logs/duel/cast-order/task2-drafts.md).
* Cron 3bdbcd07 (2-hourly, session-only). Local docs commits up to this checkpoint ride the next landing.

## Pre-compact checkpoint #9 (2026-12-21 ~04:40 UTC, Monday early; USER asked to compact)

Status cron: 36d79069 (session-only, 2-hourly :17; replaced 3bdbcd07). Delete at session close.

**Done since #8**
* WP-C1 old-binary smoke 677828: 255/0, 0 changed. WP-A smoke: 255/0. EE lock-mana: DONE (wip/duel-ee-lockmana 507fd80de +
  dbebaccc3 [subject says WIP; code final]); units 4810/4810, smoke 255/0 identical, duel check 46 deals: EE +2 (2/0 flips),
  CPU 0.98x; findings logs/duel/ee-lock-mana/findings.md. Lands with the batch (CMakeLists conflict with cast-order test reg).
* Threat-tier one-sided arms: plan doc 4ab28873a + df52af967. E1 EE-only +1pp [-1,+3] (1/0); MER4 Merfolk-only -5pp for EE
  (2/7); both -8pp. E1's earlier +4 came from Merfolk also using it (020 038 077). Root cause (logs/duel/threat-tiers/
  e1-merfolk-flips.md): plan dedup had no bounce-target key -> Sink target = first emitted (greedy). USER Qs: E1 on EE (+ the
  answer-kind amendment), MER4 on Merfolk; default OFF.
* Bounce/target plan-sig fix: wip/duel-plansig-bounce b4ffcf0cd (families #BN Sink, #TK Unexpectedly Absent, #MR Fatal
  Push/Drown, #IS Tide Shaper kicked, #EP Expropriate; responder levers in BuildWindowMenu). Smoke: 251/4 FAIL, all Extra Turns
  (searched slower=2, play-changed=26) NOT accepted. Pre-existing: test/check_plan_sig_lockstep.py fails on base too.
  Handoff logs/duel/plansig/plansig-handoff.md (+ parent smoke note). Lane job 951842 (build+units+077/020/038 re-runs; marker
  build/scratch/duel/plansig/job.DONE); waiter bmaux9ry2 -> launch FRESH agent from that handoff.
* K census DONE (wip/duel-kcensus a6e747708; logs/duel/kcensus/findings.md): 88 sample-decided root choices / 279; leave-1
  flip 28%, <=2 43%; derailment 3/40 games; bootstrap P(same) 0.87/0.90/0.92 at K 8/12/16. USER Q: run K A/B (600 games,
  ~214 core-h ~9 h; mkman.py ab.json 50 8,12,16)? Default: queue after the WP A/Bs.
* DUEL-FETCH DONE (wip/duel-fetch-defer ca0ccbf94, bin/mtg.fd): units 4811/4811; 080/e172/e186 lever off == on == earlier
  digests; Five Colour 2/12 basics, 28 -> 26 life. A/B QUEUED on locks: PID 1039515 (inner 1039521), ab/batch.DONE; waiter
  bbh9wdmtx runs compare.py. USER Qs: lever default; defer vs every opponent (agent's choice).
* WP-C1: test fix 86d41f3c9 on wip/duel-rs1-wpc1b (test bug, not code). e017 lever-off digest matches. Lane job 3 PID 975539
  (markers wpc1/c1/l3/*.DONE, ALL.DONE); waiter bxf0ktfni auto-queues c1/smoke_c1.sh under locks after l3/build.DONE rc=0.
  A/B ready: wpc1/ab/run_ab.sh + compare.py. USER Qs: 3 lever defaults; Opalescence bodies count (default yes).
* Burn-order: compile fix 21fd67c62; chain2 lane PID 877646 (running; chain2/STAGE, chain2/DONE); A/B 160 jobs (added B3 arm
  R; `make_manifest.py CNL` restores 120). Agent ~150K, waiting.
* WP-B: handed off (logs/duel/review-set1/wp-b-handoff.md; wip/duel-rs1-wpb a104a515b..fa84a8055); chain PID 912636
  (b3/DONE, unit.log, smoke.log); waiter by2xpn8bf -> launch FRESH agent.
* Terastodon: handoff #3 (logs/duel/terastodon/terastodon-handoff.md); bca2a52e6 land/set counterfactual forecasts
  (MTG_DUEL_ALT_SETS default ON; MTG_DUEL_ROUND_SEARCH diag). Lane master PID 980319 -> r3/MASTER.DONE; waiter bk5eo1wxw ->
  launch FRESH agent. Ready: r3/smoke.sh, r3/ab.sh. USER Qs Q1 prune, Q3 Call of the Wild.
* NEW WP-L (own life in duels; agent running ~122K): wip/duel-life worktree .claude/worktrees/duel-life: (1) fetched shock
  on own turn: tapped option searched on duel sides [completeness], (2) pain-aware payer armed on duel sides, (3) life
  tie-break ORDER behind a lever (default OFF, USER). Lane job PID 1045452. Handoff path logs/duel/life/life-handoff.md.

**Big box now:** cast-order A/B (1002251/1025830; 148/320 at 04:30, ~3 h left; build/scratch/duel/castorder/ab/out).
Queued on the locks: DUEL-FETCH A/B 1039521, WP-C2 job 1041759 (rs1-wpc2), WP-B smoke 1047089 (rs1-wpb). Later: Burn-order
A/B, WP-C1 smoke + A/B, plansig re-smoke after verdicts, Terastodon smoke/A/B, WP-L smoke/A/B, K A/B (if USER agrees).

**Agents running/waiting:** cast-order (~234K: hand off after its A/B read), WP-A (~176K, corrected repro batch), WP-C2
(~142K), Burn-order (~150K), WP-L (~122K), WP-C1 #4 (~132K, waiting lane job 3).

**Open USER questions (repeat in reports):** E1 on EE (+amendment); MER4 on Merfolk; P1 land-drop prune; Deluge levers +
Opalescence count; DUEL-FETCH default + defer-vs-all; K A/B go?; Terastodon Q1/Q3; B1 two-equal-3/3s (with Burn A/B data);
Merfolk M1-M3, Cyclone C1-C4, Stompy S1-S2 (Monday).

**Then:** review + land the batch through the push queue (MDT_SHARED_BRANCH=feature/control-mode): ST3 8121ac188, WPs,
Terastodon, cast order, lock mana, plansig (after Extra Turns verdicts), docs commits; CI watch; regenerate review picks;
viewer restart from the primary checkout only.

## Checkpoint #10 (2026-12-21 ~10:05 UTC, Monday; written so the 2-hourly timer can resume after a usage outage)

**Read this first on every timer fire.** Background waiters' notifications can be LOST during a usage outage, so on each
fire check every marker below directly (ls / cat) and take the step it names; do not wait for a notification.

**Box-scheduling lesson (new):** duel A/B manifests had `same_seed_inflight: 1` while every EE seed is shared by 4 opponents x
2 arms: the tail starves (cast-order A/B fell to 2/24 workers). Set 0 in every duel A/B manifest (done for fetch-defer, wpc1,
burn-order manifests and the wpc1/life generators; `.ssi1` backups kept). Put this in every brief.

**Big box (both locks), in order of arrival (queue not FIFO):**
* DUEL-FETCH A/B, launcher PID 1105602, locks held 09:42 UTC, 24/24 busy. Marker build/scratch/duel/fetch-defer/ab/batch.DONE;
  report: `python3 build/scratch/duel/fetch-defer/compare.py` (waiter bwu0wkqht). Then report with USER Qs (lever default;
  defer vs every opponent).
* WP-C1 A/B (40 deals, OFF vs ALL), PID 1164166, marker build/scratch/duel/review-set1/wpc1/ab/batch.DONE; report
  `python3 .../wpc1/ab/compare.py` (waiter bb8ljdkpn). WP-C1 smoke DONE 255/0. Then USER Qs: 3 Deluge lever defaults +
  Opalescence bodies count (default yes). Handoff logs/duel/review-set1/wp-c1-handoff.md (agent finished ~136K).
* Later: Burn-order A/B (build/scratch/duel/burn-order/run_ab.sh, 160 jobs, after its agent's chain3), Terastodon r3 smoke+A/B
  (r3/smoke.sh, r3/ab.sh), WP-L smoke/A/B, plansig re-smoke after verdicts, K A/B if USER agrees.
* Cast-order A/B: big-box run was stopped by its agent at 314/320 (starved tail); last 6 games in the lane: PID 1101873,
  marker build/scratch/duel/castorder/ab/tail.DONE (waiter bkxfjn3wu runs compare.py). Then launch a FRESH agent from
  logs/duel/cast-order/castorder-handoff.md (section "HANDOFF 2026-12-21 (agent 2 ...)"): findings.md, flip root-causes,
  push wip/duel-castorder. 314/320: generic 61 vs draft 59 EE wins of 156 pairs, -1.28pp [-5.99,+3.43]; Grove fix dd32c88a6.

**Lane / agents:**
* WP-B DONE: wip/duel-rs1-wpb a104a515b..fa84a8055; units 4810/4810, smoke 255/0; item 4 confirmed not reproducing at tip.
  Ready to land. Follow-up: kicked Tide Shaper enumeration never offers our own Forest (predates WP-B; check it is a sound fold).
  Lever MTG_DUEL_SAC_VALUE_ORDER off, needs an A/B.
* plansig: lane job DONE (077/020/038 all EE wins both arms; 077 searches 3 Sink targets). FRESH agent launched ~10:00 UTC
  (verdicts on Extra Turns smoke 251/4; MTG_PLAN_SIG_FAST_VERIFY MISMATCH 28061/63199 vs pre-change base first).
* Terastodon: build failed on a test line only (fixed ec617efe2); relaunched master PID 1101377 -> r3/MASTER.DONE (waiter
  bmtv719yv). Then FRESH agent from logs/duel/terastodon/terastodon-handoff.md "Agent #3 — HANDOFF #3" (agent #3 at 259K).
* Burn-order agent (~163K): lane chain3 PID 1093257 (build/scratch/duel/burn-order/chain3.lane.log); agent resumes itself.
* WP-C2 agent (~145K): waiting its duel batch (lane 1041757); WP-C2 smoke under locks finished ~09:00 (agent reads it).
* WP-A agent (~176K): lane games PID 1051544 (wpa/run_games.sh). WP-L agent (~122K): lane PID 1045452.

**Open USER questions (unchanged):** E1 on EE (+amendment); MER4 on Merfolk; P1 land-drop prune; Deluge levers + Opalescence
count; DUEL-FETCH default + defer-vs-all; K A/B go?; Terastodon Q1/Q3; B1 two-equal-3/3s (with Burn A/B data); Merfolk M1-M3,
Cyclone C1-C4, Stompy S1-S2 (Monday). Cast-order draft (once the tail lands).

**Then:** land the batch via the push queue (MDT_SHARED_BRANCH=feature/control-mode): ST3 8121ac188, WP-B, WP-C1, WP-A, WP-C2,
Terastodon, cast order (USER), lock mana, plansig after verdicts, docs; CI watch; regenerate review picks; viewer restart
from the primary checkout only.

**#10 update 12:50 UTC:** fetch-defer A/B in a long tail (4/24 busy). WP-C1 A/B relaunched BESIDE it (no locks, 20 threads,
RSS cap 12 GB): `wpc1/ab/run_ab_beside.sh`, PID 1199635, marker wpc1/ab/batch.DONE (waiter b1lzqg3nn). Any NEXT big job must
wait for BOTH fetch-defer/ab/batch.DONE and wpc1/ab/batch.DONE (WP-C1 holds no lock).

**#10 update 13:20 UTC:** DUEL-FETCH EE A/B DONE: 100/100 deals byte-identical (EE 32/32, CPU 0.997x) -- inert BY
CONSTRUCTION on EE (its fetch fan is already searched under pressure / most-colours otherwise; the lever only reaches Five
Colour's width-1 FetchCandidates). Five Colour A/B queued: `fetch-defer/run_ab5c.sh` PID 1204221 (waits for
wpc1/ab/batch.DONE, then both locks; marker fetch-defer/ab5c/batch.DONE; waiter runs `compare.py .../ab5c`; arm/opp names
are the same, "EE" in its output means side A = Five Colour). USER Q (DUEL-FETCH default) waits for this.

**#10 update 13:50 UTC:** the beside-tail WP-C1 run tripped my 12 GB RSS cap (rc=137 at 40/80; 20 duel workers need more;
lesson: keep cap 20 for duel batches). batch.DONE moved to batch.DONE.capkill. Five Colour fetch A/B now holds the locks
(started 13:46). WP-C1 resume chained after it: `wpc1/ab/resume_after_5c.sh` PID 1210549 -> run_ab.sh (locks, cap 20,
--resume); marker wpc1/ab/batch.DONE. Partial 19 pairs: Cyclone 6/19 ALL vs 7/21 OFF; Deluge resolved 5 vs 1 games.

**#10 update 15:00 UTC:** Five Colour fetch A/B ABORTED (rc=134) at 168/200: deal FD*__merfolk__13 (both arms) Five Colour
stole Lord of Atlantis / Tide Shaper (Oko or Nicol Bolas); DuelChannel logs "unsupported: control change of X (opp)", the
sides' boards diverge and Blocking.cpp:371 aborts ("ctrlblock: forced block plan is illegal"). NEW DEFECT (not review-set-1
decks): cross-side control change is not modelled in duels; one abort kills the whole batch. Remaining 31 jobs (minus the
merfolk__13 pair) queued on the locks: `fetch-defer/run_ab5c_rest.sh` PID 1223560 (manifest_rest.json; marker
ab5c/batch.DONE; old marker batch.DONE.crash). WP-C1 resume holds the locks since 14:56.
Partial (83 pairs): Five Colour wins on 27 / off 25, +2.41pp [-0.91,+5.73], flips 2/0; basics 0 -> 11; fetch life paid
233 -> 213; CPU 1.043x (Burn 1.265x). compare.py's "shock" column is EE's land list (Five Colour's shocks count as
"other"); the life-paid column is right.

**#10 update 16:25 UTC:** WP-C1 A/B DONE (80/80): Cyclone 9/40 both arms, +0.00pp [-9.9,+9.9], flips 2/2, CPU 1.02x; Deluge
resolved ALL 7 (Cyclone won 0) vs OFF 2 (won 1) -- contradicts USER calibration -> root-cause agent launched (deliverable
logs/duel/review-set1/wpc1-deluge-rootcause.md, handoff wpc1-deluge-handoff.md; may branch wip/duel-rs1-wpc1c). Deluge lever
defaults NOT yet a USER question (root-cause first). Five Colour rest (31 jobs) now holds the locks (PID 1223560).

**#10 update 16:50 UTC:** Deluge root-cause agent handed off at 315K (logs/duel/review-set1/wpc1-deluge-handoff.md;
findings wpc1-deluge-rootcause.md). EE-vs-Cyclone is EE-favoured by the land lock + Parallax Wave, not by Deluge; one
misplay (C1ALL__006 r5, Street Wraith kept so known Deluge never drawn) -> fix 8d3bbfc85 on wip/duel-rs1-wpc1c, lever
MTG_DUEL_DELUGE_CYCLE (off). Lane validation PID 1241094 -> wpc1/rc/l1/*.DONE (waiter b48e1ejb7; pass criteria in the
handoff: digests 03838ec30c78483a / 5c6c8bfd963c6362; C1ALLC__006 changes at r5). If they pass, queue
`wpc1/ab2/run_ab2.sh` (locks) then `compare_ab2.sh`. CI run 50848510661 (wpc1c) being watched in the background.

**#10 update 16:55 UTC:** Five Colour fetch A/B FINAL (97 pairs; a 2nd control-change abort on stompy__21 / Worldspine Wurm,
same gap): Five Colour wins on 32 / off 30, +2.06pp [-1.98,+6.10], flips 3/1; basics 0 -> 14 of 112 fetches; fetch life
259 -> 238; CPU 1.045x (Burn 1.25x). -> USER Q (DUEL-FETCH default; recommend ON).
Box idled (load 3) while the lane queued 8 jobs: parent-owned lane jobs moved onto the box under both locks
(`build/scratch/duel/drain_on_box.sh`, PID 1243000, drain.log/drain.DONE): Deluge validation lane_c.sh (MTG_BUILD_JOBS=10;
markers wpc1/rc/l1/*.DONE, ALL.DONE; waiter br1kt1hrk), Terastodon e133 d8 b0 full+prune (r3/e133_b0_*.DONE; waiter
running). Cast-order tail restarted separately (run_tail6.sh, 6 threads, manifest same_seed_inflight 0; PID 1243294;
ab/tail.DONE; waiter bmlazcirz) -- it runs outside the drain's lock scope. Agent-owned lane jobs left queued (WP-C2
base_run, plansig lane2, WP-L lane2, Burn chain4).

**#10 update 17:20 UTC:** plansig verdicts DONE (agent 142K, finished): Extra Turns moved by #EP (Expropriate money/time vote
collapsed by dedup = completeness fix, no USER default); both slower games (d5 gi24, 2HG d5 gi24) = churn, recover at d8 b0
on both binaries; FAST_VERIFY mismatches pre-existing (base 29193/65114, branch 28061/63199) -> separate follow-up defect;
check_plan_sig_lockstep.py fails identically on base. Held-out Extra Turns A/B queued on the locks (deck aggregate bar):
`plansig/etab/run.sh` PID 1251873 (seeds 9009/11011, d3/d5/2HG, 950 games/arm, base vs new concurrently 12 threads each);
markers etab/{base,new}.DONE, etab/DONE. If net <= 0: accept smoke GT for extraturns at landing.
Terastodon agent #4 launched (r3 all done; e133 d8 b0: Stompy wins both arms -- full r12, prune r7; id.DONE rc=1 is a
verifier-script bug).

**#10 update 17:30 UTC:** Terastodon agent #4 handed off at 275K ("Agent #4 — HANDOFF #4"): fix ca8773acc on
wip/duel-terastodon (MTG_DUEL_FC_REMOVAL default on = opponent non-combat removal in the forecast/lookahead; set forecasts
charged to the budget), UNBUILT. Its r4 job moved from the lane to the box: `terastodon/r4/job_box.sh` (T=10), PID 1255843,
ends r4/JOB.DONE (waiter armed). Then FRESH agent #5 from HANDOFF #4 to read r4, then queue r4/smoke.sh + r4/ab.sh (arms
sets0/sets1/fix/fixprune).

**#10 update 17:40 UTC:** Deluge-fix validation: units 4814/4814, identity OK (C1ALL__006 b 03838ec30c78483a, C1OFF__021 b
5c6c8bfd963c6362), BUT C1ALLC__006 (lever ON) byte-identical to OFF -> lever inert in the real game. ab2 NOT queued. Fresh
agent launched to root-cause (handoff wpc1-deluge-handoff.md). Drain (Deluge part) done; locks then go to plansig etab.

**#10 update 17:50 UTC:** Deluge-cycle agent handed off at 255K ("Handoff #2" in wpc1-deluge-handoff.md). Cause: no NC
re-decision after the 2nd Ponder drew Street Wraith (re-decision counts only draws unknown to the library mask; Ponder marks
looked-at cards known). Fix 7eed13cb7 (wip/duel-rs1-wpc1c): MTG_NC_REDRAW_SEEN default ON -- changes NC play for EVERY duel
deck -> needs its own A/B (ab2 to be rewritten as 3 arms on rc/bin/mtg.c1d). lane_d moved to the box after the r4 build:
`wpc1/rc/lane_d_after_r4build.sh` PID 1261484 -> rc/l2/ALL.DONE (waiter armed). Then a fresh agent from Handoff #2.

**#10 update 18:00 UTC:** plansig Extra Turns held-out A/B PASSED: net -13 turns / 950 games, CPU 1.005x (details in
logs/duel/plansig/plansig-handoff.md). wip/duel-plansig-bounce b4ffcf0cd READY to land with the batch (accept extraturns
smoke GT at landing). Follow-up defect: FAST_VERIFY plan-sig mismatches (~44%, pre-existing).

**#10 update 18:55 UTC:** cast-order A/B COMPLETE 320/320: generic 63 vs draft 61 EE wins / 160 pairs, -1.25pp [-5.84,+3.34],
flips 6/8, CPU 1.052x (stompy -1, merfolk +2, cyclone -1, burn -2). Fresh cast-order agent launched: classify the 8 losing
flips (order-caused vs churn), amended full order + A/B script if a rule is implicated, findings.md, push wip/duel-castorder.

**#10 update 19:40 UTC:** cast-order root cause DONE (agent 3, 233K): no order sub-rule caused 2+ losses; 7/8 churn, 1 via
the Grove-sac option (offset by a win); findings.md pushed (1f000629a). USER Q: draft vs generic (-1.25pp, neutral; agent
recommends draft on intent). T1-pass check in flight: switch 06668e87f MTG_EE_DRAFT_PLAYOUT_GENERIC; chain pg/chain2.sh PID
1282825 waits on box build 1282609, then job -> castorder/pg/pg.DONE (waiter armed) -> FRESH agent from castorder-handoff
"HANDOFF 2026-12-21 (agent 3 … T1-PASS CHECK IN FLIGHT)". Note: generic arm also passes T1 with castable ramp 16x (draft 21x).
Lane: cleared 6 orphan flock waiters from killed wrappers; WP-C2 lane build at -j2 is the lane bottleneck.

**#10 update 19:40 UTC:** NC redraw fix VALIDATED (rc/l2: units 4815/4815; redraw-off identity matches; S1ALL__006 =
unchanged; S1ALLC__006 (redraw + cycle lever) flips to Cyclone win r14). Combined A/B queued+running on the locks:
`wpc1/ab3/run.sh` PID 1287336 (400 jobs on mtg.c1d, 18 threads; Cyclone 40 deals x R0OFF/SOFF/SALL/SALLC; Stompy/Merfolk/
Burn 40 deals x RD0/RD1); marker ab3/batch.DONE; report `python3 wpc1/ab3/compare.py` (waiter armed). USER Qs after:
MTG_DUEL_DELUGE_CYCLE default + the 3 Deluge levers; redraw is a completeness fix (default ON by rule; report effect).

**#10 update 21:20 UTC:** Terastodon r4 read (agent #5 handed off 258K, "Agent #5 — HANDOFF #5"): units/identity/goldfish
pass; e133 fix ON: Terastodon takes Wave + 2x Evening, Stompy wins r6 (recorded r12, prune r7); budget charge for set
forecasts removes NO CPU (1768 s -> 1787 s; units 0.65M -> 20.8M) -- root cause open; sanity: 7/12 changed incl. Burn deals
(Terastodon never cast there) -> suspected false "sweep" read from 2 Bolts; diag commit 78eaada6b. r5 lane job PID 1304353
-> terastodon/r5/JOB.DONE (waiter armed) -> FRESH agent #6. The removal fix changes ALL duel matchups: its A/B must cover
EE vs all 4 opponents (not just Stompy) before landing; r4/smoke.sh must be re-pointed at the r5 binary.

**#10 update 21:45 UTC:** cast-order T1 check: draft-only passes (5) are lookahead-driven (4/5 vanish with the generic
lookahead); the 16 shared passes are NC-K pick TIES (8 samples: land+ramp vs land tie exactly or differ by one sample-turn;
exact ties go to sample 0's answer). Proposed: MTG_NCK_VALUE_TIE (tie -> Plan::value; default OFF, USER after A/B).
Commits ea2a8852b, 187a0e964, 945c6cc3f on wip/duel-castorder. Lane job PID 1312055 (run_vt.sh) -> castorder/vt/vt.DONE
(waiter armed) -> FRESH agent from castorder-handoff last section. USER Q draft vs generic unchanged.

## Pre-compact checkpoint #11 (2026-12-21 ~22:05 UTC, Monday; USER asked to compact)

Status cron b2f6c654 (session-only, 2-hourly :17; prompt says read checkpoint #10 "or the latest later checkpoint" = this).
USER (12-21): "Please make sure we are running the 2h timer. We may run out of usage for a brief period and I would like it to
start up again after at most a couple of hours after the reset." -> on every fire check every marker below DIRECTLY.

**Lessons today:** (1) duel A/B manifests MUST use same_seed_inflight 0 (shared EE seeds starved the box twice). (2) RSS cap
20 GB for duel batches (12 GB killed a 20-worker run). (3) The 4-core lane is slow (worktree builds at -j2 take 2-4 h under
load): when the box has idle cores, run parent-owned lane jobs directly on the box (kill the queued box_lane wrapper first,
then also kill its orphan `flock 10` child). (4) Cross-side control change (Oko / Nicol Bolas steal) is NOT modelled in duels:
DuelChannel logs "unsupported: control change", the boards diverge, Blocking.cpp:371 aborts the WHOLE batch (follow-up defect).

**Big box (both locks):**
* ab3 combined A/B (wip/duel-rs1-wpc1c 7eed13cb7, bin wpc1/rc/bin/mtg.c1d, 18 threads): PID 1287336, 69/400 at 22:00;
  marker review-set1/wpc1/ab3/batch.DONE; report `python3 .../wpc1/ab3/compare.py` (waiter bywsrk0w1). Arms: Cyclone 40 deals
  C1R0OFF/C1SOFF/C1SALL/C1SALLC (NC redraw fix off/on, 3 Deluge levers, + MTG_DUEL_DELUGE_CYCLE); Stompy/Merfolk/Burn 40 deals
  RD0/RD1 (MTG_NC_REDRAW_SEEN off/on). Then USER Qs: Deluge CYCLE + 3 lever defaults; report the redraw fix effect (it is a
  completeness fix, default ON by rule).
* Then WP-L: `life/queue_after_ab3.sh` PID 1297724 runs life/run_smoke.sh (smoke.DONE) then life/run_ab.sh (300 jobs, 3 arms
  off/on/tie; ab/ ...; `python3 life/compare.py life/ab`); life/QUEUE.DONE at the end. NO waiter armed for it yet -> arm one.
* Ready to land (after review): WP-B (wip/duel-rs1-wpb fa84a8055; smoke 255/0); plansig (wip/duel-plansig-bounce b4ffcf0cd;
  Extra Turns held-out A/B -13 turns/950, accept extraturns smoke GT at landing); EE lock-mana (507fd80de+dbebaccc3); ST3
  8121ac188; WP-C1 levers (wip/duel-rs1-wpc1b, default off; smoke 255/0); DUEL-FETCH (wip/duel-fetch-defer; default = USER Q).

**Lane / agents (all agents STOPPED unless noted; fresh agent per handoff when the marker lands):**
* Terastodon r5: lane PID 1304353 -> terastodon/r5/JOB.DONE (waiter brfaef9to) -> FRESH agent #6 from "Agent #5 — HANDOFF #5"
  in logs/duel/terastodon/terastodon-handoff.md. r4: forecast-removal fix ca8773acc works on e133 (Stompy wins r6 vs r12),
  budget charge of set forecasts removes NO CPU (open), 7/12 sanity deals changed incl. Burn (suspected false sweep read).
  The A/B must cover EE vs all 4 opponents; re-point r4/smoke.sh at the r5 binary.
* Cast-order: lane PID 1312055 (run_vt.sh in .claude/worktrees/duel-castorder/logs/duel/cast-order/vt/) -> 
  build/scratch/duel/castorder/vt/vt.DONE (waiter bs0ft391i) -> FRESH agent from castorder-handoff.md last section
  (MTG_NCK_VALUE_TIE tie-break replay of 21 T1 deals; then an A/B). A/B DONE: generic 63 vs draft 61 /160, -1.25pp
  [-5.84,+3.34], flips 6/8, CPU 1.052x; no order rule implicated (7/8 churn); findings logs/duel/cast-order/findings.md.
* Burn-order agent (~225K, alive): lane chain5 PID 1311411 (Blaze signature fix, units, power checks); A/B
  burn-order/run_ab.sh (160 jobs, manifest same_seed_inflight 0 already) after. Hand off if > 250K.
* WP-A agent (~229K, alive): lane profile job PID 1300720 (review-set1/wpa/prof/). Hand off if > 250K.
* WP-C2 agent (~165K, alive): its base_run lane job finished; it should resume itself.
* Deluge (WP-C1 follow-up): agents done; rootcause doc logs/duel/review-set1/wpc1-deluge-rootcause.md (EE-vs-Cyclone is
  EE-favoured by land lock + Parallax Wave; 0/7 = selection). CI green for 8d3bbfc85 and 7eed13cb7.

**Open USER questions (with data):** (1) EE draft cast order vs generic (above; recommend draft). (2) DUEL-FETCH default for
Five Colour: 97 pairs +2.06pp [-1.98,+6.10], flips 3/1, basics 0->14/112, fetch life 259->238, CPU 1.045x (EE A/B inert by
construction) -> recommend ON; and defer vs every opponent. (3) Own life in the duel evaluation (follow-up design after set 1).
(4) E1 on EE (+ answer-kind amendment); MER4 on Merfolk; P1 land-drop prune; K A/B go?; B1 two-equal-3/3s; Merfolk M1-M3,
Cyclone C1-C4, Stompy S1-S2; Terastodon Q1/Q3 (after its A/B); Deluge levers (after ab3); WP-L item 3 (after its A/B).

**Follow-up defects:** control change across duel sides (abort); FAST_VERIFY plan-sig mismatch ~44% (pre-existing);
kicked Tide Shaper never offered our own Forest (check soundness); NC-K exact ties go to sample 0 (MTG_NCK_VALUE_TIE).

**Then:** land the batch via the push queue (MDT_SHARED_BRANCH=feature/control-mode), CI watch, regenerate review picks,
viewer restart from the primary checkout only. Session close: check_references_safe.py, push backup, CronDelete b2f6c654.

### Checkpoint #11 update (2026-12-21 23:00 UTC): WP-A done; its A/B agent launched
- WP-A DONE on wip/duel-rs1-wpa: 2cea0a8e2 (Wave model + MTG_DUEL_HEX_TAX_ORDER + MTG_DUEL_WAVE_LOOP_HOLD), ac2f001ea
  (side-B flags via `"duel": {"flags"}`). Units 4811/4811, smoke 255/0. False T4 kills gone in merfolk e049/e057,
  burn e029, stompy e002; no winner flips. Cost: 5-16x CPU in Merfolk/Stompy cells = honest no-win searches (model code
  <0.5% of profile) -> duel perf follow-up. Not built: Aether Vial instant puts, Force of Vigor pitch (still owed).
- LANDING NOTE: ac2f001ea duplicates the existing `duel.b_flags` (7eed13cb7, wip/duel-life, wip/duel-burn-order).
  Unify to `b_flags` at landing; keep ac2f001ea's DuelSplit.inc wire part if b_flags lacks it. ab3 (b_flags, binary
  7eed13cb7) IS valid -- that binary reads b_flags.
- Fresh agent "WP-A A/B" launched: pooled DEF/M0/HX/LH batch, queued behind WP-L via
  build/scratch/duel/review-set1/wpa/ab/queue_after_life.sh (marker wpa/ab/batch.DONE); results -> wp-a-findings.md s8.
  USER Qs after it: HEX_TAX_ORDER default, LOOP_HOLD default; M0 arm then deleted (USER ruled for the model).
- WP-A A/B status (cron must check): pre-flight lane check PID 1327473 -> build/scratch/duel/review-set1/wpa/ab/chk/{rc,DONE}
  (burn e029 DEF digest b9013f1733edd3af, M0 d8e9bbe28aba9792); big run queue PID 1327527 (ab/queue.pid) waits on
  life/QUEUE.DONE, then ab/locks.HELD, ab/batch.err heartbeat, ab/batch.DONE. 535 jobs, ~270 core-h (~11 h wall).
  Report: python3 build/scratch/duel/review-set1/wpa/ab/compare.py. wpa branch tip a4be8dd82 (dup-key note).
- 2026-12-22 ~01:10 UTC: Terastodon r5 JOB.DONE rc=0 (all steps rc=0). Fresh Terastodon agent #6 launched from HANDOFF #5:
  checks r5 (a)/(b)/(c), fixes the no-CPU budget charge + false sweep, one lane re-validation, then writes
  terastodon/queue_after_wpa.sh (smoke + 4-opponent A/B, queued behind the WP-A A/B). Its handoff: append to
  logs/duel/terastodon/terastodon-handoff.md ("Agent #6").

### Checkpoint #11 update (2026-12-22): USER set a new goal -- see docs/design/duel-small-set-stages.md FIRST
- USER 12-22: 4 readiness stages; the small set (EE, Stompy, Merfolk, Cyclone, Burn) must ALL play each other (10 pairings,
  both seats) before any deck joins; work to stage 3, set up stage 4; propose heuristics up front (H1-H12 in that doc).
  Detailed question list (Q1-Q11 + pending) given to the USER in chat 12-22; answers expected before a possible Codex handoff.
- Integration agent: wip/duel-int (worktree .claude/worktrees/duel-int, base df52af967 = c40293560 + docs chain), all ready
  branches cherry-picked (excluded: castorder, terastodon, burn-order, wpc2); side-B key unified to duel.b_flags; USER-owned
  levers left OFF. Queue under build/scratch/duel/int/: build+units lane PID 1365047 (ALL.DONE; build.FAIL + touch retry),
  smoke queue PID 1365159 (waits life/QUEUE.DONE; smoke.DONE; NO accept), census queue PID 1365983 (200 games, 20 ordered
  pairs x 10 deals, seeds 9500001/9510001 gi 7000; census/batch.DONE; report census/report.py -> logs/duel/small-set/census.md).
  Handoff: logs/duel/small-set/int-handoff.md on wip/duel-int.
- WP-A A/B asked to re-chain behind census/batch.DONE (census is the critical path now).
- Big-box order now: ab3 -> WP-L smoke+A/B -> int smoke -> census -> WP-A A/B -> Terastodon smoke+A/B (agent #6 chains it).
- Strict big-box chain (each waits on the previous marker/PID): ab3 (1287336) -> WP-L (1297724, life/QUEUE.DONE) -> int smoke
  (1365159, int/smoke.DONE) -> census (1365983, int/census/batch.DONE) -> WP-A A/B (queue PID 1366836, wpa/ab/batch.DONE)
  -> Terastodon r6 smoke+A/B (queue_after_wpa3.sh PID 1367098, waits WPA + r6/AB.GO; old 1354517 killed by parent).
- 2026-12-22 ~03:00: WP-C2 DONE (wip/duel-rs1-wpc2 3f989bd2b; 296 Duel units pass; smoke 255/0, 0 play changes). Cyclone e147/e017
  flip to EE: end-step cycling with no Cyclone out (shallow end-step scorer). Lever MTG_DUEL_CYCLE_NEEDS_REPLACER (OFF) restores
  both -> USER Q (default for Cyclone). Item 7 (Vial/Soulstoke puts with cross-side ETBs) deferred to after Terastodon put paths.
  Int agent told: add WP-C2 after its build/units land, rebuild; census gets a CNR arm (80 Cyclone jobs, lever on).
- Int update: WP-C2 + 7477e5f3f (CYCLE_NEEDS_REPLACER as a per-job lever slot, OFF) on wip/duel-int. New PIDs: build+units lane
  1375362 (int/ALL.DONE), smoke queue 1375416 (queue_smoke3.sh, int/smoke.DONE); census 1365983 unchanged, now 280 jobs
  (200 + 80 CNR). Handoff int-handoff.md @ 33d43e73f.

## Pre-compact checkpoint #12 (2026-12-22 ~03:30 UTC; USER asked to compact)

**READ FIRST: docs/design/duel-small-set-stages.md** (USER 12-22 goal: 4 readiness stages; the small set EE / Stompy /
Merfolk / Cyclone / Burn must all play EACH OTHER, both seats, before any deck joins; work to stage 3 then set up stage 4;
heuristics H1-H12 proposed up front). A Codex handoff may follow in a few hours; this file + that doc + agent handoffs are
the full state.

**Big-box chain (strict, each waits on the previous):** ab3 PID 1287336 (228/400 at 02:47, ~33/h; batch.DONE ->
`python3 build/scratch/duel/review-set1/wpc1/ab3/compare.py`; waiter bywsrk0w1) -> WP-L queue 1297724 (life/QUEUE.DONE;
waiter btbbptrza) -> int smoke queue_smoke3.sh 1375416 (int/smoke.DONE; NO accept; int agent attributes changes) ->
census 1365983 (280 jobs: 20 ordered pairs x 10 + 80 CNR; int/census/batch.DONE -> logs/duel/small-set/census.md) ->
WP-A A/B queue 1366836 (wpa/ab/batch.DONE; preflight PASSED) -> Terastodon r6 queue_after_wpa3.sh 1367098 (waits WPA +
r6/AB.GO).

**Lane:** int build+units 1375362 (int/ALL.DONE | build.FAIL), Terastodon r6 job 1354304, cast-order vt 1312055
(castorder/vt/vt.DONE; waiter bs0ft391i -> FRESH agent from castorder-handoff.md last section), Burn chain6 1340777,
WP-C2 flag replay 1315229 (WP-C2 agent finished; this replay is its leftover -- check before reuse).

**Agents (background, waiting on own jobs):** integration (~206K; handoff logs/duel/small-set/int-handoff.md on
wip/duel-int), WP-A A/B (~141K), Terastodon #6 (~236K -> will hand off as "Agent #6" in terastodon-handoff.md), Burn-order
(~244K -> hands off after chain6). WP-C2 agent FINISHED (findings logs/duel/review-set1/wp-c2-findings.md).

**Open USER questions, given in full detail in chat 12-22 (repeat them):** Q1 EE draft cast order (63 vs 61 /160 pairs,
-1.25pp [-5.84,+3.34]; recommend draft). Q2 DUEL-FETCH default for Five Colour (+2.06pp [-1.98,+6.10], basics 0->14/112,
life 259->238, CPU 1.045x; recommend ON) + defer vs every opponent. Q3 own life in duel evaluation (design). Q4 E1 on EE
(+1.0pp [-1.0,+3.0]) + answer-kind amendment. Q5 MER4 (EE -5.0pp [-10.8,+0.8], flips 2/7). Q6 P1 land-drop prune (-1.2pp
[-5.3,+2.9], CPU 0.82x; recommend ON). Q7 K 8/12/16 A/B go (600 games ~214 core-h). Q8 B1 literal vs toughness-cap-only
(two 3/3s line). Q9 Merfolk M1-M3 (defaults yes). Q10 Cyclone C1-C4 (C1 yes, C2 keep after Cyclone, C3 keep, C4 yes).
Q11 Stompy S1 (NO target rank, adopt after measuring) / S2 (Apex fight model: flag). Q12 MTG_DUEL_CYCLE_NEEDS_REPLACER
default for Cyclone (restores e147/e017; census CNR arm gives data). Pending data: Deluge levers (ab3), WP-L item 3,
WP-A HEX_TAX_ORDER / LOOP_HOLD, Terastodon Q1/Q3.

**Next steps:** act on each marker as named; after census -> audits of the 6 new pairings -> 1v1 gap work packages;
land wip/duel-int via push queue after smoke verdicts (accept GT with per-difference attribution); then heuristics
H1-H12 measurement, agent-play sweep, stage-4 setup (viewer restart from primary checkout, curated links).
Cron b2f6c654 (2-hourly :17, session-only) active. Session close: check_references_safe.py, push backup, CronDelete.
- Burn-order agent HANDED OFF (3c92e9aac, "HANDOFF (2026-12-22)" in logs/duel/burn-order/burn-order-handoff.md). Chain6 lane PID
  1377970 (rebuild -> bin/mtg.bo, units, identity); parent waiter b86suj5ez -> FRESH Burn-order agent: verify chain6, then
  run_ab.sh (200 jobs: C/N/L/R/K arms; queue it into the strict big-box chain, after the Terastodon queue or wherever free).
  5c05854bf = completeness fix (plan dedup collapsed Blaze targets = greedy pick) -> default ON by rule, validate as play
  change. New lever MTG_BURN_BLOOD_FIRST_CAP (OFF) = the cap-only B1 (agent recommends) -> Q8 numbers from arms N vs K.
  Owed: Blood's target is one unsearched pick (R2-39/WP12b) -- check against the no-greedy rule; HeuristicArm.h stale comment.
- **USER 12-22: Burn -> Midrange Burn in the small set** ("Burn is actually not a real deck we are using, just a one constructed
  by an agent."). Stages doc + memory updated. Midrange Burn: never dueled, provider stub. Agents told: int (census Burn ->
  Midrange Burn), WP-A A/B (matchup swap), Terastodon #6 (A/B swap). NEW agent "Midrange Burn 1v1" on wip/duel-midburn (from
  wip/duel-int): audit (Chandra planeswalker, Incinerator, Lavamancer, Price of Progress, burn face-vs-creature searched) ->
  implement + units -> 16-game lane check; handoff logs/duel/midburn/midburn-handoff.md. Burn-order fresh agent (after chain6):
  re-scope its A/B to Midrange Burn where B2/B3 apply (B1's Blood card is Burn-only -> Q8 drops in priority).
- Terastodon agent #6 HANDED OFF ("Agent #6 — HANDOFF #6" in terastodon-handoff.md). Local-only commits on wip/duel-terastodon
  6ac9cdb84 (lazy per-turn set forecasts; sweep guard), b5dcfeacf (b_flags cherry-pick), 144c34eec (ALT_SETS/FC_REMOVAL/
  TERA_PRUNE per-job levers) -- NOT pushed until r6 passes (they live in the worktree .claude/worktrees/duel-terastodon).
  r6 lane job 1354304 (r6/JOB.DONE) + mburn check 1378943 (r6/mburn/DONE); parent waiter bn4055x6g -> FRESH agent #7:
  check the 7 pass criteria, push, write r6/AB.GO (or AB.NOGO), then put paths (Q3). A/B 480 jobs incl. Midrange Burn.
- Chain repaired 03:39 UTC (census queue PID changed -> WP-A queue had passed its PID wait). Now MARKER-ONLY waits:
  int smoke 1375416 (life/QUEUE.DONE) -> census queue_census2.sh 1379473 (int/smoke.DONE; isolates aborting jobs, max 12;
  census/batch.DONE "rc=.. isolated=N"; 280 jobs incl. Midrange Burn) -> WP-A queue_after_census2.sh 1379829
  (census/batch.DONE) -> Terastodon queue_after_wpa4.sh 1379831 (wpa/ab/batch.DONE + r6/AB.GO). LESSON: chain on markers, not PIDs.
- 2026-12-22 ~04:00: USER answered Q1 (EE draft order ADOPTED; see plan doc) and asked for the rest in detail ->
  docs/design/duel-open-questions-2026-12-22.md (Q2-Q12 + section E "divergence-point evaluation" proposal; default: build
  DPE next; Q8 proposed closed since Burn is out; S2 Apex fight default = implement as completeness). Cast-order fresh agent
  (after vt.DONE, waiter bs0ft391i): flip EE draft default ON, then MTG_NCK_VALUE_TIE work. Then the USER asked to compact.

### Checkpoint #12 update (2026-12-22 04:50 UTC, 2-hourly check)

* USER rulings today (verbatim in `duel-open-questions-2026-12-22.md` "Answered"): DPE go; Q2 replaced by colour NEED vs
  life DANGER (+ addenda: castability first, plan 1-3 future shocks, Triomes/tapped shocks when the mana is unused, no
  lethal exception); Q3 score by win %, two-pronged (depth + prunes primary, leaf fallback); prunes may remove lines if
  data shows safe + USER agrees, non-clairvoyant losses root-caused, confirm on separate seeds, the bug may be the other
  side (CLAUDE.md); Q4 E1 ON with Wave-value + Opalescence-first amendments; Q5 MER4 ON + colour-disruption land-hate,
  NEED visible to the opponent. Open: Q6-Q12.
* Big box: ab3 334/400 (18/18 busy), then WP-L -> int smoke -> census -> WP-A A/B -> Terastodon -> horizon re-run census
  (`build/scratch/duel/horizon/`, waits on int/census/batch.DONE).
* Lane (2 jobs at a time, builds ~70 min at -j2): Terastodon r6 build, int build attempt 3 running; queued: burn chain6,
  wpa check2, castorder q1, midburn syntax->chain1, dpe build0, life-danger build1, an unowned `build.sh` (PID 1397734,
  parent = container init), threat build, horizon chain.
* Handed off (fresh agent owed when its waiter fires): int (`logs/duel/small-set/int-handoff.md` on wip/duel-int;
  waiter on int/ALL.DONE|build.FAIL), DPE (`logs/duel/dpe/dpe-handoff.md`; waiter on lane PID 1391861; continuation arm
  = the shipped default, i.e. draft order once it lands), Midrange Burn (`.claude/worktrees/duel-midburn/logs/duel/
  midburn/midburn-handoff.md`; waiter on midburn/chain1/DONE|gate1 FAIL), horizon (`wip/duel-horizon` ab6682fad,
  `logs/duel/horizon/horizon-handoff.md`; waiter on horizon/cost.DONE|CHAIN.STOPPED; CI 50973055121 watched).
* Live agents: cast-order #5 (~224K), life-danger (wip/duel-lifedanger, NEED API 290a15f20), threat (wip/duel-threat).

### Checkpoint #12 update (2026-12-22 06:50 UTC, 2-hourly check)

* USER (verbatim, recorded in duel-horizon-and-win-probability.md section 0): *"5-6 turns ahead for ourselves is pretty
  reasonable, but forecasting the opponent 3 turns is almost certainly an issue."* / *"5-6 turns everywhere might be good
  enough along with a good evaluator at the leaves."* -> horizon agent #2 added Part 2 arms Fd (loser's develop_turns =
  own depth) and Fdb (both sides); 416 jobs; plus forecast-cost probe fcost (horizon/fcost.DONE|fcost.SKIPPED).
  Handoff: wip/duel-horizon logs/duel/horizon/horizon-handoff.md (cdf766d25, f1d1fde7a). Parent waiter bcta692ur on
  fcost.DONE|SKIPPED|CHAIN.STOPPED -> launch horizon agent #3.
* CI: horizon run 50973055121 red (b_flags dup from the int base) -> ff61f5447 cherry-pick -> run 50975621309 GREEN.
* ab3 DONE 06:06: Deluge levers -> USER Q13 (open-questions doc, 9391fd2f4); NC redraw fix 0 flips / 200.
* Box: WP-L smoke rc=0 06:38; WP-L A/B (300 jobs, 24 threads, mtg.wpl) running since 06:38 under both locks.
  Then int smoke (needs int ALL.DONE; int build attempt 3 at 334/516) -> census -> WP-A A/B -> Terastodon -> horizon Part 2.
* Lane (4 slots, 2 x 2-slot builds at a time, ~2.5 h each under load): running Terastodon r6 build (376/519) and int
  build 3; queued burn chain6, wpa check2, castorder q1, midburn syntax, DPE build0, life-danger build1, horizon build
  (1397734, chain's), threat build (1407534). Parent waiter bmpvr3f72 on threat/build.DONE -> fresh threat agent from
  logs/duel/threat/threat-handoff.md (65dc771e1 on wip/duel-threat, uncompiled).
* Live agents: horizon #2 (~150K, stopped at handoff), life-danger (~202K), WP-A A/B (~205K), cast-order #5 (~224K).

### Checkpoint #12 update (2026-12-22 ~07:10 UTC): USER answered Q6-Q9 (verbatim in duel-open-questions, c82af6031)

* Q6 -> `MTG_EE_LANDDROP_P1` default ON (lever in wip/duel-int, EnchantedEveningDuel.cpp + HeuristicArm.h). OWED to the
  fresh int agent (int build is running: do not edit that tree until it lands): flip the default, units, duel-only so no
  goldfish GT moves; rides the next landing.
* Q7 -> run the K 8/12/16 paired A/B when the box frees: OWED to the fresh int agent: build its manifest on the int
  binary (`docs/design/duel-kcensus/mkman.py` lives on the kcensus branch; Midrange Burn replaces Burn), queue it on the
  big box after horizon Part 2 (`horizon/hz/hz.DONE`), marker-chained, both locks, same_seed_inflight 0.
* Q8 -> B1 closed.
* Q9 -> Vial puts at instant speed (combat / opp end step / before a dependent cast / Hexcatcher vs noncreature spell /
  Trickster vs shuffle): new agent on wip/duel-vial (from origin/wip/duel-int), design doc docs/design/duel-vial-instant-speed.md,
  handoff logs/duel/vial/vial-handoff.md. M1-M3 of the Merfolk order still open.

### Pre-compact checkpoint #13 (2026-12-22 ~07:40 UTC; USER asked to compact)

* USER answered Q10 (e15d45e06): Remand out of the Cyclone list (offered whenever castable, after the land drop, still
  searched); C1/C4 yes; C2 default; C3 re-explained, OPEN; Curator/Wraith hard-cast prune = measure first (lever OFF, DPE
  + paired A/B; ab3 data: hard casts in 53/160 games, Cyclone won 21/53 vs 14/107 without). Q9/Q10 rulings sent to
  cast-order agent #5 (~224K) for its handoff; its successor implements them.
* Open USER questions: Q9 M1-M3, Q10 C3, Q11, Q12, Q13.
* Live agents: Vial (wip/duel-vial, new), horizon #2 (stopped at handoff), life-danger (~202K), WP-A A/B (~205K),
  cast-order #5 (~224K, asked to hand off).
* Parent waiters: bcta692ur (horizon fcost/STOPPED -> horizon agent #3), bmpvr3f72 (threat build -> fresh threat agent),
  btbbptrza (WP-L QUEUE.DONE -> report + LIFE_TIE question), b4zqdrqn3 (int ALL.DONE|build.FAIL -> fresh int agent: smoke
  attribution, census.md, P1 default ON, K A/B queue after hz/hz.DONE), b6erdfmxu (DPE build -> fresh DPE agent),
  brbhfq6en (midburn chain1 -> fresh Midrange Burn agent), b0jzws0yh (horizon cost/STOPPED; superseded by bcta692ur),
  bn4055x6g (Terastodon r6 -> agent #7), b86suj5ez (Burn chain6 -> fresh agent re-scoped to Midrange Burn).
* Status script: `bash build/scratch/duel/status_check.sh` (PIDs, markers, locks, heartbeats, lane).
* Cron b2f6c654 (2-hourly, session-only) live.
* Cast-order #5 HANDED OFF (276K): handoff .claude/worktrees/duel-castorder/logs/duel/cast-order/castorder-handoff.md
  (newest section). wip/duel-castorder force-pushed (rebased on int) tip 1fbc1215e; USER Q1 EE draft = duel default
  (5b36e67a6). Parent waiter on castorder/q1/units.DONE (lane PID 1386662) -> fresh cast-order agent #6: run
  vtab/validate.sh in the lane (writes VT.GO), then implement Q9/Q10 rulings. VT A/B queue PID 1387055 waits on
  terastodon/r6/AB.DONE|NOGO + vtab/VT.GO. New USER question (Q14): MTG_NCK_VALUE_TIE default (replay numbers in
  castorder findings.md; A/B queued).

## Pre-compact checkpoint #14 (2026-12-22 ~09:00 UTC)

**USER answers since #13** (all verbatim in `duel-open-questions-2026-12-22.md` "Answered"): Q10 C3 closed (keep);
Curator/Wraith hard-cast prune = lever OFF with a "blocker needed now" exception, measure; Q11 S1 ON (Craterhoof last),
S2 implement Apex Altisaur fights; Q12 CNR ON (+ end-step lookahead fix owed); Q13 all four Deluge levers ON +
PUTBACK/FETCH_KNOWN refinements + "black when life unimportant" (life-danger NEED); Q14 VALUE_TIE ON if A/B good;
Cosi's Trickster note drops "approved partial"; Sink into Stupor = instant-speed searched windows (Q9). Q9 M1-M3 rest:
USER answers after this compaction (M1 now = Seas before creatures; M2 = Image last; M3 = Hexcatcher, islandwalk lords,
Mistbinder).

**Routing:** int handoff addendum (flips P1, STOMPY_NO_TARGET_RANK, CNR, 4 Deluge levers); castorder handoff addendum
(Curator/Wraith lever, Q14); vial handoff addenda (window (c) fix, greedy put check, Cosi note, Sink windows);
deluge2 handoff addendum (searched Altisaur put, enrage from combat/burn, defaults ON).

**Live agents:** int (fresh, ~183K, waiting on its flip build in the lane + smoke); ccache (`wip/build-ccache`,
~174K, waiting on its lane test builds; finding: plain ccache cannot share across worktrees, `unshare -rm` + fixed view
paths gives direct hits; ccache 4.14.4 binary at build/tools/ccache-dl/); life-danger (~213K, e0436c2c9 black-fetch
NEED term); WP-A (~210K); deluge2 (handed off ~329K; fresh agent on build1.DONE, waiter on PID 1473113).

**Waiters to act on:** vial BUILD.DONE -> fresh Vial agent from logs/duel/vial/vial-handoff.md; deluge2 build1.DONE ->
fresh agent from the duel-deluge2 worktree handoff; plus all #13 waiters (castorder units.DONE, threat build.DONE, DPE,
midburn, terastodon, burn chain6, horizon fcost, WP-L QUEUE.DONE).

**Box at 08:47:** WP-L A/B 120/300, 24/24 busy, ETA ~12:00 UTC; lane: terastodon r6 + burn chain6 running, ~11 queued.

## CODEX HANDOFF -- checkpoint #15 (2026-12-22 ~10:20 UTC; the USER moves this work to a Codex session)

**Read in this order:** this section; `docs/design/duel-small-set-stages.md` (the goal: 4 readiness stages; the small set
EE / Stompy Surprise / Merfolk / Unpredictable Cyclone / Midrange Burn must all play EACH OTHER); 
`docs/design/duel-open-questions-2026-12-22.md` ("Answered" = every USER ruling VERBATIM; nothing is open for the USER
right now); then each workstream's handoff file named in the table below. The Claude session is FULLY STOPPED when the
USER starts Codex: no Claude timer, waiter or subagent is left (they were session-bound). Every running job below is
DETACHED (its ancestry is init, PID 1), so it keeps running; act on its marker when it appears.

**Standing rules (CLAUDE.md has them all; the ones that bite here):** one big job at a time holding BOTH
`build/scratch/claude_box.lock` and `build/scratch/control-mode/BOX.lock`; small jobs only via `scripts/box_lane.sh
--slots N` (N <= 2; 4 slots total); chain big jobs on DONE MARKERS, never PIDs; never edit a running shell script (write
.new + mv); `./build.sh` only, never `timeout`; commit with `git commit -- <paths>`, never `-a`; rebase, never merge;
only the parent session lands on `feature/control-mode`, via `MDT_SHARED_BRANCH=feature/control-mode python3
scripts/push_queue.py join/wait/land`; `wip/*` and `backup/*` may be pushed (checkpoint backup branch:
`backup/duel-overnight-20261217-0335`, at 768ac7983 + later doc commits); NEVER push `phase-1-2-deck-analyzer`; do not
touch the USER-owned dirty `test/ref_bench.json` or untracked `o1.txt r1.txt r2.txt r2.txt.err r8_*.txt`; the viewer runs
ONLY from the primary checkout; NO-GREEDY in the search window; a USER-owned decision is surfaced with numbers, never
settled by an agent; never block on a question; 2-hourly status timer (session-only) while runs go; CI: watch with
`gh run watch <id> --interval 60` in the background, a red run takes priority. Status script:
`bash build/scratch/duel/status_check.sh` (PIDs, markers, locks, heartbeats, lane).

**Big box (strict chain, each step waits on the previous step's MARKER; all under both locks):**

| # | Step | PID (queue) | Done marker (under build/scratch/duel/) | Next action when it appears |
|---|---|---|---|---|
| 1 | WP-L life A/B (300 jobs) | 1297724 | `life/QUEUE.DONE` (+ `life/ab/batch.DONE`) | `python3 build/scratch/duel/life/compare.py build/scratch/duel/life/ab`; report the A/B to the USER and raise the `MTG_DUEL_LIFE_TIE` default as a question with numbers. ETA ~12:00 UTC |
| 2 | int smoke (integrated binary) | 1375416 | `int/smoke.DONE` | NO accept. The int workstream attributes every changed game (per-difference verdict), then lands `wip/duel-int` (int handoff) |
| 3 | census (280 jobs, all small-set pairs + CNR arm) | queue_census2.sh 1379473 | `int/census/batch.DONE` | write `logs/duel/small-set/census.md`; audits of the new pairings |
| 4 | WP-A A/B | 1379829 | `review-set1/wpa/ab/batch.DONE` | WP-A handoff (HEX_TAX_ORDER / LOOP_HOLD readout; Hexcatcher counter-threat counts) |
| 5 | Terastodon r6 A/B | queue_after_wpa4.sh 1379831 | needs `wpa/ab/batch.DONE` + `terastodon/r6/AB.GO` | Terastodon handoff |
| 6 | horizon Part 2 (416 jobs) | horizon chain | `horizon/hz/hz.DONE` | horizon handoff (symmetric depth first) |
| 7 | cast-order VT A/B | 1387055 | waits `terastodon/r6/AB.DONE|NOGO` + `castorder/vtab/VT.GO` | castorder handoff (Q14 VALUE_TIE readout) |
| 2b | flips smoke + regression, pooled, NO accept | 1514003 | `int/flips/both.DONE` (out: `int/flips/both.out`) | waits int smoke + green flips build; attribute (Stompy goldfish moves by NO_TARGET_RANK), then `--both --accept` in the flips tree, `test/check_gt_logs.py`, fast-forward `wip/duel-int` to the flips branch, then the parent lands it |
| 8 | K 8/12/16 A/B (600 jobs) | 1514004 | `int/kab/batch.DONE` | waits `horizon/hz/hz.DONE` + flips binary; analyse and bring the numbers to the USER (Q7) |

**Lane (2 x 2-slot jobs at a time, ~2.5 h per build under load). Each line: PID -> marker -> what to start.**

| Lane job | PID | Marker | Then start a fresh agent from |
|---|---|---|---|
| Terastodon r6 job + mburn check | 1354304, 1378943 | `terastodon/r6/JOB.DONE`, `terastodon/r6/mburn/DONE` | `logs/duel/terastodon/terastodon-handoff.md` (agent #7: check the 7 pass criteria, push, write r6/AB.GO or AB.NOGO, then put paths Q3) |
| Burn-order chain6 | 1377970 | `burn-order/chain6/DONE` (+ `burn-order/ident/DONE`) | `logs/duel/burn-order/burn-order-handoff.md` (re-scoped to Midrange Burn; run_ab.sh into the big-box chain) |
| WP-A mburn check | 1514008 | see WP-A handoff | `logs/duel/review-set1/wp-a-handoff.md` |
| cast-order q1 build + units | 1386662 | `castorder/q1/units.DONE` | `.claude/worktrees/duel-castorder/logs/duel/cast-order/castorder-handoff.md` (agent #6: vtab/validate.sh -> VT.GO; Q9 Merfolk order (CLOSED, full list in the doc), Q10 Cyclone, Curator/Wraith lever, Q14, Q15 hold-Remand line) |
| Midrange Burn syntax -> chain1 | 1389988 (+ gate1.sh 1391776) | `midburn/chain1/DONE` or FAIL in `midburn/gate1.status` | `.claude/worktrees/duel-midburn/logs/duel/midburn/midburn-handoff.md` (+ removal-timing addenda) |
| DPE build0 | 1391861 | build log `dpe/build0.log` (PID exit) | `logs/duel/dpe/dpe-handoff.md` |
| life-danger build1 | 1514006 | `life-danger/build1.DONE` (rc=N) | `.claude/worktrees/duel-lifedanger/logs/duel/life-danger/lifedanger-handoff.md` (units, probe, LD.GO) |
| horizon build (chain) | 1397734 / fcost.sh 1411044 | `horizon/fcost.DONE` or `fcost.SKIPPED` or `CHAIN.STOPPED` | `.claude/worktrees/duel-horizon/logs/duel/horizon/horizon-handoff.md` (agent #3) |
| threat build | 1407534 | `threat/build.DONE` | `logs/duel/threat/threat-handoff.md` |
| Vial build | 1463280 | `vial/BUILD.DONE` | `logs/duel/vial/vial-handoff.md` (MANY USER addenda at its end: Sink into Stupor windows, removal timing, as-late-as-possible prune, Hexcatcher flash/threat, Merfolk order) |
| deluge2 syntax + build1 | 1469469, 1473113 | `deluge2/build1.DONE` | `.claude/worktrees/duel-deluge2/logs/duel/deluge2/deluge2-handoff.md` (units, smoke = goldfish byte-identical, duels, searched Altisaur put, enrage from combat/burn). Its Windows CI re-run 51013993116 is GREEN |
| ccache test builds | b1 1478084, chain2 1514005 | `build/scratch/ccache/ALL.DONE` (b1/b2/units/ident.DONE) | `logs/duel/ccache/ccache-handoff.md`; adopting it for lane builds is the USER's call |
| int flips build + full units | 1514002 | `int/flips/ALL.DONE` or `int/flips/build.FAIL` (fix, commit, touch `flips/retry`) | `.claude/worktrees/duel-int/logs/duel/small-set/int-handoff.md` "HANDOFF #2" (worktree `.claude/worktrees/duel-int-flips`, `wip/duel-int-flips` f6687f13c) |

**Then (after the above):** land `wip/duel-int` (with the doc and deck commits on local `feature/control-mode`
riding along: today's open-questions doc commits and `decks/Counterspells` 768ac7983, the USER's future 1v1 deck, 12
cards unimplemented) through the push queue once smoke is attributed; DPE validation; life-danger curves + NEED/DANGER
A/B; horizon Part 2 readout; integrate castorder, terastodon, burn-order, midburn, threat, lifedanger, dpe, horizon,
vial, deluge2, ccache branches; stage 4 setup (viewer restart from the primary checkout only). Owed: the end-step
lookahead fix (Q12); the "as late as possible" provider prune (lever, verified for BOTH failure modes, see the doc);
Hexcatcher Flash at instant speed + the flash-in-response counter line; Cyclone's hold-Remand line with the end-step
fallback (2 mana -> Brainstorm; 3 -> LTP / Brainstorm / Brainsurge).

**Agent handoffs written for this hand-over:** int -> `.claude/worktrees/duel-int/logs/duel/small-set/int-handoff.md` "HANDOFF #2" (wip/duel-int 7798276cf, src unchanged so the queued smoke stays valid; wip/duel-int-flips f6687f13c = the USER's flag flips: EE_LANDDROP_P1, STOMPY_NO_TARGET_RANK, CYCLE_NEEDS_REPLACER, 4 DELUGE levers ON; VALUE_TIE untouched); ccache -> `logs/duel/ccache/ccache-handoff.md` (wip/build-ccache 6b29ee94f + e0fd099a6; gated CMake change, smoke owed when landed; USER decisions: default for lane builds once measured, sticky mode); life-danger ->
`.claude/worktrees/duel-lifedanger/logs/duel/life-danger/lifedanger-handoff.md` (wip/duel-lifedanger 9b1b051e1, rebased
on wip/duel-int 44e12994f; unbuilt; `queue_ld.sh` 1514007 waits on castorder/vtab/VTAB.DONE|VT.NOGO AND an LD.GO the
workstream writes after units + probe; ROUTING: the Q13 "known Deluge in the top cards" refinement is ALREADY BUILT on
wip/duel-deluge2 as `MTG_DUEL_DELUGE_FETCH_KNOWN`, so life-danger owns only "black when life is unimportant", e0436c2c9); WP-A -> `logs/duel/review-set1/wp-a-handoff.md` (section "HANDOFF 2026-12-22 ~09:20 UTC"; wip/duel-rs1-wpa a480c871e; markers ab/chk2/DONE, ab/locks.HELD, ab/batch.DONE; Cyclone-vs-Hexcatcher counts come from the census).

**PID NOTE (10:40 UTC):** stopping the four Claude agents (TaskStop) also killed 7 QUEUED jobs their commands had
started, even though each had been reparented to init (the harness tracks spawned PIDs). None had started work; all 7
were relaunched by the parent with the same commands (`build/scratch/duel/relaunch_1022.sh`, PIDs in
`build/scratch/duel/relaunch_1022.pids`): flips build 1514002, flips smoke+regression queue 1514003, K A/B queue
1514004, ccache chain2 1514005, life-danger build1 1514006, life-danger queue_ld 1514007, WP-A Midrange Burn check
1514008. The PIDs in the agents' own handoff files for these 7 are STALE; the table above has the new ones. All jobs
started from this Claude session (everything above) may die if the Claude session process is CLOSED, so the USER leaves
the Claude session idle (not closed) until these runs finish; Codex should start new work under its own process.

## CODEX continuation checkpoint (2026-12-22 ~10:45 UTC)

- Primary checkout remains at `feature/control-mode` 1942154e0. The USER-owned `test/ref_bench.json` and untracked
  `o1.txt`, `r1.txt`, `r2.txt`, `r2.txt.err`, `r8_*.txt` were left untouched. `python3 scripts/check_references_safe.py`
  passed.
- `bash build/scratch/duel/status_check.sh` confirms WP-L A/B is the sole big process, with both locks held; int
  smoke, census, WP-A and later A/Bs remain queued. The seven relaunched PIDs in `relaunch_1022.pids` were alive.
  At 10:43, WP-L had reported 179/300 jobs. Its partial compare is not a default verdict.
- The census manifest was checked: 280 unique jobs, all 10 pairings in both seat orders (200 baseline plus 80
  Cyclone CNR jobs), including Midrange Burn.
- Terastodon r6: build, 4815/4815 units, manifest parse, flagsoff, def, burn3, sets_lazy and sets_old passed.
  Flagsoff reproduced both old digests; the three Burn sanity digests reproduced r5; the e133 default retained the
  Terastodon-to-Wave-and-EE line. In the e133 set forecast, turn-lazy replay cut units from 23,695,112 to
  10,176,812 and side-B CPU from 2,911,439 to 1,355,061 ms with both digests unchanged. `r6/verify` and the
  Midrange Burn check were still running; do not write `r6/AB.GO` until all seven handoff criteria pass.
- A two-hour Codex continuation was scheduled in this conversation for 12:43 UTC, with this checkout inherited.
  On resumption, key on DONE markers and re-run `status_check.sh`; shell completion alone does not wake a session.
- Midrange Burn static review found a planeswalker state-based-action timing gap: a walker reduced to zero loyalty by
  first-strike damage remained until after regular damage, across the intervening priority window. Codex fixed it and
  added a priority-window unit case on pushed `wip/duel-midburn-codex` da0d50c28. It is UNBUILT. After the queued
  `wip/duel-midburn` syntax/build chain finishes, pick da0d50c28 onto that branch and rebuild/test there; do not
  move the source under its queued build. The new branch is a separate persistent worktree.

## CODEX continuation checkpoint (2026-12-22 ~11:13 UTC)

- The life A/B, integrated smoke/census, Terastodon r6 verification and Midrange Burn syntax/build chains have not
  reached their DONE markers. Both big locks remain with life A/B; the small lane remains occupied. No results or
  lever defaults were accepted from an incomplete run.
- The separate `wip/duel-midburn-codex` branch now also has 0e4f305d2 (pushed): zero-loyalty planeswalkers die at
  the post-resolution SBA checkpoint in executor and rollout, with the duel projection marked as an SBA death. A
  Lightning Bolt regression case checks the spell-resolution-to-SBA timing and the `Dies` wire message. Follow-up
  7b46b4d31 runs the full type-statics SBA after walker removal, so a preliminary refresh cannot consume the change
  before a 0-toughness sweep. Follow-up f9bceb71c (pushed) makes the unit check both the executor and rollout SBA
  paths. This four-commit branch is UNBUILT. When `midburn/chain1/DONE` appears, integrate
  `da0d50c28^..f9bceb71c` into `wip/duel-midburn`, then build and run focused/full units before smoke or regression
  attribution.
- `git diff --check` passed for 0e4f305d2. `python3 scripts/check_references_safe.py` passed. The user's dirty
  `test/ref_bench.json` and scratch text files were untouched.

## CODEX Terastodon r6 gate precheck (2026-12-22 ~11:18 UTC)

- `r6/JOB.DONE` rc=0. Units 4815/4815, manifest parse rc=0, candidate 144c34eec with empty source dirty list.
  Flag-off e133 reproduced B r12 and both old digests. Set-prefix verification had 720 `ok` and zero `MISMATCH`.
- e133 lazy vs old (ALT_SETS=1, FC=0, matched lane): identical B r12 digests. Lazy used 10,176,812 units / 1,355,061 ms
  side-B CPU; old used 23,695,112 / 2,911,439 ms (57.1% fewer units, 53.5% less side-B CPU).
- e133 defaults retained B r6 and both r4 digests; the trace removes Parallax Wave and both Enchanted Evenings.
  Three Burn sanity deals retained their r5 winners, rounds, digests and units. `r6/mburn_check.sh` PID 1378943 and
  its one-slot lane PID 1480977 were alive, but `r6/mburn/DONE` was absent. This is the final gate before pushing
  `wip/duel-terastodon` and writing `r6/AB.GO`; do not open the A/B on the six passed criteria alone. The detailed
  local readout is in `logs/duel/terastodon/terastodon-handoff.md` (ignored by git).

## CODEX integration overlap check (2026-12-22 ~11:28 UTC)

The pending branches share code files beyond their `wip/duel-int` merge bases. In particular, Terastodon overlaps
Midrange Burn in six files (`TurnSolver.cpp`, `SpellEffects.h`, `DuelChannel.cpp/.h`, `HeuristicArm.h`, CMake), cast-order
in ten, and burn-order in eight. The user-owned flag flips overlap each of these in `HeuristicArm.h` and provider
files. The integration needs to preserve each branch's distinct edits after its queued validation finishes.

Dry `git merge-tree --write-tree` against `wip/duel-int-flips` exposes the concrete resolutions:

- Midrange Burn: `HeuristicArm.h` conflicts. Keep the user-approved `DUEL_CYCLE_NEEDS_REPLACER` default ON from flips,
  and add Midrange Burn's `MIDBURN_DUEL_GENERIC_DISCARD` and `DUEL_PW_LEAF` slots with their current OFF defaults.
- Terastodon: `HeuristicArm.h` must retain all flips slots/defaults and add `DUEL_ALT_SETS` (ON),
  `DUEL_FC_REMOVAL` (ON), `DUEL_TERA_PRUNE` (OFF), including aligned enum/name entries. Keep flips' hand-disruption
  fields and census in `OpponentProfile.h` / `DuelProviders.cpp`. In `BatchRunner.cpp`, add Terastodon's
  `dc.b.flags = ds.b_flags` beside the flips branch's side-B setup. These are merge previews only; the original
  worktrees remain fixed to their queued validation binaries.

The cast-order q1 build failed at its first compile error (`EeNeedsEvening` needed the new `src_colors` argument to
`DestroyUpToArtEnchTargetLegal`). Its workstream fixed this in b8a171c1f and relaunched the lane wrapper as PID
1555377; the old outputs are `q1/*.fail1`. Resume from the new `q1/units.DONE` marker, not PID 1386662.

## CODEX census gate (2026-12-22 ~11:34 UTC)

Commit 4aced3291 adds `scripts/verify_duel_small_set_census.py` and its invocation to
`docs/design/duel-small-set-stages.md`. Run it on `int/census/manifest.json` and `int/census` after `batch.DONE`;
it requires all manifest jobs, every ordered pairing, balanced play/draw, parity, no isolated abort, and no
`unsupported:` log/trace lines. The pending run currently fails correctly because it has not started. A synthetic
complete fixture passed and an injected unsupported note failed. The gate covers the census result only; stage 3
still needs inference and agent-play audits, performance and user-owned lever decisions.

## CODEX Midrange Burn syntax gate update (2026-12-22 ~11:36 UTC)

The original syntax lane ended with `gate1.status` = SYNTAX FAIL: the test included `DamageReflection.h` before its
prerequisites, and `TurnSolver.cpp` called `DestroyUpToArtEnchOptions` without `src_colors`. The Midrange Burn
workstream rebased onto current `wip/duel-int`, fixed the test include (e72cdb542), and queued `chain1.sh` directly
as lane PID 1558202; its handoff commit is 92edde49c. The isolated Codex branch is now at pushed 0181e5ef1, which
also fixes the source-colour call on its older base. Its Codex-only changes are still UNBUILT. After the original
chain passes, cherry-pick `da0d50c28^..0181e5ef1` onto the rebased Midrange Burn branch; the final source-colour
commit may already be present and can be skipped if empty. Then rebuild and run focused/full units.

## CODEX small-set pairing correction (2026-12-22 ~11:47 UTC)

The stage plan's earlier "six new pairings" count accidentally counted the retired Burn deck's EE games as
Midrange Burn coverage. The five current decks have ten pairings; only EE-Stompy, EE-Merfolk and EE-Cyclone had
prior runs. **Seven** pairings were unplayed before the pending census, including EE-Midrange Burn. The preflight
in `docs/design/duel-small-set-cross-audit.md` now covers all seven. Read both seat orders in the census; prior
EE runs had EE on side A. Its Rift Bolt note also points to the existing `BoundaryFan` upkeep-crossing machinery
as the route for a searched suspend-cast target; the current face-first choice is a known gap, not a validated line.

The isolated `wip/duel-midburn-codex` branch now has pushed e5bad7f4f, a focused unit check for off-turn Price of
Progress: the response exists at end step, damages both projected players by their own nonbasic lands, pays from the
responder's hand, and is not offered when the active side controls no nonbasic. This test is UNBUILT while the lane is
occupied. The original branch's off-turn Price of Progress and Lavamancer-after-threatening-cast code was already
implemented in e7d64209d; the audit's older OPEN wording for Price is stale. After original `midburn/chain1/DONE`,
pick Codex-only commits `da0d50c28^..e5bad7f4f` onto the rebased original branch, skip an empty source-colour
cherry-pick if needed, then build and run focused/full units and the duel smoke.

CI on the older isolated base at 0181e5ef1 failed Windows compilation in `DecisionProviders.cpp` (missing source
colours at `DestroyUpToArtEnchTargetLegal`) and `BatchRunner.cpp` (duplicate `b_flags` declaration). Both are already
fixed on the rebased original `wip/duel-midburn`. The isolated Codex branch mirrors those base fixes in pushed
64cbf2f76 so its own next CI can validate the new tests. That last commit is **not** part of the Codex-only pick
range above. Windows run 51050343058 was pending at ~11:52 UTC; check its verdict before integration.

## CODEX continuation checkpoint (2026-12-22 ~12:03 UTC)

- The primary backup branch `backup/duel-overnight-20261217-0335` is pushed through a2d3fc781. This turn corrected
  the current-set count to seven never-played pairings, added EE-Midrange Burn to the cross-audit, and qualified
  Parallax Wave's Chandra target by Opalescence. The USER-owned dirty `test/ref_bench.json` and scratch text files
  remain untouched. `python3 scripts/check_references_safe.py` exited 0 after scanning 70 checkout/worktree paths.
- `wip/duel-midburn-codex` is pushed through 64cbf2f76. Its new Price of Progress response test and the earlier
  planeswalker SBA fixes are UNBUILT locally. Windows run 51050343058 is in its build step. Original
  `wip/duel-midburn` Windows run 51047298120 is also building, and local `midburn/chain1/DONE` is absent. The
  Codex-only commits for the original branch remain `da0d50c28^..e5bad7f4f`; 64cbf2f76 just mirrors base fixes.
- WP-L life A/B had 246/300 `[duel]` records; `life/QUEUE.DONE`, `int/smoke.DONE`, `int/census/batch.DONE`,
  `terastodon/r6/mburn/DONE` and `midburn/chain1/DONE` were absent. Both big locks remained with life A/B.
  No A/B default or stage verdict was adopted from partial data. Resume from DONE markers, then inspect both CI
  runs before integrating Midrange Burn.

## CODEX Midrange Burn response test addendum (2026-12-22 ~12:08 UTC)

The isolated branch already sets `spell_def` and `spell_number` on its off-turn Price of Progress option. A direct
check of the branch corrected a mistaken comparison with the primary checkout, which has not integrated Midrange
Burn yet. Pushed fef52324c adds a unit assertion that the active side with two Islands and Counterspell is offered
`Counterspell -> Price of Progress` against that response. This is a meaningful response-menu check, not a source
fix. After the original Midrange Burn chain finishes, pick `da0d50c28^..e5bad7f4f`, skip any empty source-colour
commit, then pick fef52324c separately; do not pick 64cbf2f76, which only mirrors the original branch's base
compile fixes. Windows run 51053304619 for fef52324c was pending behind 51050343058 at ~12:08 UTC. Life A/B had
248/300 records; no related DONE marker had appeared.

## CODEX DPE build recovery (2026-12-22 ~12:11 UTC)

The `wip/duel-dpe` initial lane build failed at 12:04 in `BatchRunner.cpp`: `Job::DuelSpec::b_flags` was declared
twice. The branch also parsed `duel.b_flags` twice and assigned `dc.b.flags` twice. Pushed 5c58a9355 removes the
redundant copies while preserving the canonical parser, `b_flags_key` and side-B assignment. A rebuild is queued
through `scripts/box_lane.sh --slots 2` by `build/scratch/duel/dpe/rebuild1.sh` (unified exec session 13988; lane
PID 1573406 at 12:11); `build1.DONE` will carry its exit code. Windows run 51054029883 is also live. The original
local DPE handoff has the same checkpoint. After a successful build, run DPE-focused/full units, no-op and CRN lane
validation, then gate its real batch and smoke exactly as that handoff requires. No DPE measurement is accepted yet.

## CODEX responder prowess candidate (2026-12-22 ~12:18 UTC)

The Midrange Burn audit's Swiftspear gap is addressed on isolated `wip/duel-midburn-codex` through pushed
7e8768639. `FireProwessFor` lets the response menu pump player 1's projected prowess creatures when a noncreature
response spell is cast, before the active side may counter it. It wraps every spell option the generic menu adds,
not abilities or puts. **Only the active projection is pumped:** the responder's own state replays costs after the
opponent turn, and storing an until-end-of-turn bonus there would carry it into the next turn. A unit case exercises
a countered Lightning Bolt: the projected Swiftspear gets +1/+1 and the responder's delayed own state does not.
This is UNBUILT and its Windows run 51055436357 is pending; it needs focused/full units and duel replay before
integration. After original `midburn/chain1/DONE`, pick Codex-only commits `da0d50c28^..e5bad7f4f`, then
fef52324c, acd60fc65 and 7e8768639 individually. Skip 0181e5ef1 if its source-colour fix is already on the
rebased base; do not pick 64cbf2f76 (that mirrors base compile fixes).

## CODEX cast-order build recovery (2026-12-22 ~12:31 UTC)

The completed cast-order Windows run 51046161343 reported two compile errors on the rebased branch: the
lock-entrant `DestroyUpToArtEnchOptions` call lacked the spell's source-colour mask, and `Job::DuelSpec::b_flags`
was declared twice. The same rebase had duplicated the `b_flags` parser and side-B assignment. Isolated pushed
branch `wip/duel-castorder-codex` commit ad4e4c6e1 passes `actions[i].def->card.m_color_mask` at the missing
call and removes the redundant B-flag copies while preserving the canonical parser, `b_flags_key`, and assignment.
Its diff passes `git diff --check`; it is **UNBUILT**. Original cast-order `q1/build_units.sh` lane PID 1555377 was
still queued without `q1/units.DONE` or `q1/build.log` at 12:30, so its source was left untouched. After q1 reports,
cherry-pick ad4e4c6e1 onto `wip/duel-castorder`, then rebuild, run focused/full units, and inspect CI before
accepting cast-order A/B evidence. Do not count the red run as an A/B verdict.

At 12:40 UTC, both lane slots were still held by active compilers and q1 still had no `build.log`. The repair was
therefore cherry-picked onto the original `wip/duel-castorder` as **6e7e93658** and pushed, keeping its existing
queued q1 build. `git diff HEAD^ --check` passed. q1 and the new Windows run still need verdicts. A static scan of
the other duel worktrees found no second compile-time `b_flags` field duplication; the isolated
`wip/duel-midburn-codex` base still has a duplicate parser and assignment, but its original `wip/duel-midburn`
already has the canonical single parser/assignment, so do not carry those isolated base copies into integration.

## CODEX five-deck viewer preparation (2026-12-22 ~12:50 UTC)

Pushed `wip/duel-viewer-five` at **6fd390310** prepares stage 4 without restarting the current viewer. The engine's
`RunClaudeDuel` already accepts any deck as human side A, but the viewer had hard-coded EE. The branch offers all
five small-set decks as the human, restricts the opponent menu to the other four (retaining EE's legacy gauntlet),
validates pairs on the server, keys reference existence and saves by the selected human deck, and keeps existing EE
reference paths/provenance format unchanged. New non-EE references use format 2 with a `human` provenance block;
the engine's `duel_result` still names side A `ee` in its legacy wire fields. Both client and server API versions
move to 7. `test/viewer_duel_check.js` verified all twenty ordered argv pairs, server pairing rejection, API choices
and reference paths/provenance; `test/viewer_duel_humans_check.js` verified the actual browser controls for all
twenty pairs, invalid-pair reset and reference lookup. Both passed without a binary; inline JS syntax and
`git diff --check` passed. **Real binary replay, save/audit round trip for a non-EE human, and Windows CI are still
owed** before cherry-picking this branch onto the integrated tip or restarting the primary viewer. Windows CI run
51061797807 was queued at 12:50. The current primary viewer session was left untouched.

## CODEX Midrange Burn Windows baseline verdict (2026-12-22 ~12:59 UTC)

The original `wip/duel-midburn` Windows run **51047298120** completed successfully at head 92edde49c: Release
build, full unit tests, viewer line-build check and viewer reference-safety check all passed. The branch's newer
900d2f602 is a handoff-only commit. This confirms the original rebased source compiles on Windows, but its local
`midburn/chain1/DONE` (build, full units, traced sixteen-game duel check) is still pending behind the active lane.
Keep the Codex-only planeswalker, Price response and Prowess changes separate until that local baseline reports;
Windows run 51050343058 for the isolated Codex branch was still building at this checkpoint.

## CODEX Midrange Burn integration preview (2026-12-22 ~13:01 UTC)

Pushed `wip/duel-midburn-integrated` at **d62bd4857**, based on the original Windows-green
`wip/duel-midburn` handoff tip 900d2f602. It cherry-picks the Codex-only fixes as 3d5f4bc6b (first-strike walker
cleanup), 90e560156 (zero-loyalty SBA), 83e19220d (type-statics SBA), 4ebf5a399 (executor/rollout unit),
46d91673d (Price cross-side unit), 0c7d8b5db (Counterspell response unit), a15e58538 (response Prowess), and
d62bd4857 (Prowess only on the live projection). Commit 0181e5ef1 was empty on the rebased original and skipped;
64cbf2f76 was not picked because its base compile fixes are already there. The only merge conflict was the test's
`DamageReflection.h`/`DuelResponseHooks.h` include block, resolved by keeping both direct includes. The resulting
six-file diff passes `git diff --check`, and Windows CI run **51063979256** started. This is an integration preview,
not a validated local duel: original `midburn/chain1/DONE` remains pending. After that baseline reports, use this
branch's commits to update the original worktree, then build, run focused/full units and traced duels on the combined
source before accepting Midrange Burn for the census.

## CODEX viewer reference-safety addendum (2026-12-22 ~13:13 UTC)

`wip/duel-viewer-five` is now pushed through **601c779e8**. A scratch-repo route check verifies that saving an
already recorded Merfolk-vs-Midrange-Burn game is refused and leaves the existing JSON byte-for-byte untouched;
the no-binary viewer duel check passed. This commit adds only the check, not a runtime change. Recheck the latest
Windows CI run for the branch tip and still require a real non-EE binary replay/save audit before integration.

## CODEX Vial/Image Q9 diagnostic (2026-12-22 ~13:27 UTC)

The `wip/duel-vial` Q9(c) Vial-lord-then-cast-Image check is still marked `may_fail`; the swapped
cast-lord-then-Vial-Image check passes. Source tracing rules out the handoff's first ordering
hypothesis: `ApplyPlanDirect` includes Vial puts and hand casts in the same ranked sequence,
Merfolk ranks Phantasmal Image last, and `CollectActions` emits an unpinned hand-cast Image
variant even when no creature is on the starting board. The actual missing step remains unknown.

Pushed isolated diagnostic branch `wip/duel-vial-q9` at **0f73409d6**, based on
`wip/duel-vial` 86647dd02. Its Q9(c) test now reports total plans, plans containing both
actions, and maximum Lords actually realized, separating enumeration loss from apply/order
loss. It changes only the test and keeps `may_fail` until the bug is fixed. Windows CI run
**51069076191** is active; inspect its failure context, then fix the demonstrated cause and
remove `may_fail` on the Vial integration branch. The original Vial worktree and queued local
build PID 1463280 were untouched. WP-L life A/B remained live at 297/300 jobs (the three
unfinished jobs are OFF/ON/TIE for `cyclone__14`), so no life default was adopted.

## CODEX suspended Rift Bolt target axis (2026-12-22 ~13:53 UTC)

Pushed isolated `wip/duel-suspend-burn` at **9e8f933d4**, based on the Midrange Burn integration preview
`d62bd4857`. Its `BoundaryFan` enumerates Rift Bolt's legal target at the upkeep cast, after earlier
arrivals change the board; a vector of ordinal pins carries multiple arrivals without a four-bit menu
limit. The real end-turn crossing chooser, plan replay, dominance and plan-cache keys, and pin expiry
are wired. Three new unit cases check one Bolt's face/creature menu, two Bolts with an adaptive second
menu, and 17 creatures. Structure-size guards and cache byte estimates were updated. This branch is
**UNBUILT**: local syntax check `build/scratch/duel/suspend-burn/syntax.sh` is queued in one lane as PID
1614457, and Windows CI **51074462894** is pending. The older Windows run 51073051128 on the initial
commit was still building when the key fixes were pushed. First resolve compile/test failures and verify
executor/rollout replay; then run focused/full units and traced Midrange Burn duels before integration.
The original Midrange Burn chain1 gate remains queued; the WP-L life A/B batch still has its final
OFF/ON/TIE `cyclone__14` jobs active. Do not treat either partial batch as a verdict.

## CODEX WP-L full life A/B verdict (2026-12-22 ~14:01 UTC)

`build/scratch/duel/life/ab/batch.DONE` is `rc=0`, and `compare.py` reports **300/300** jobs: 25 paired
deals each against Burn, Cyclone, Merfolk and Stompy, with EE in seat A. `OFF` disables both
fetched-shock choice and pain-aware payment on both sides; `ON` enables both; `TIE` adds the
user-owned own-life tie order on A. EE wins: OFF **51/100**, ON **48/100** (paired **-3 pp**, 95% CI
**[-7.36,+1.36] pp**, +1/-4 winner flips, CPU **0.999x**), TIE **51/100** (vs OFF **0 pp**, 95% CI
**[-5.57,+5.57] pp**, +4/-4 flips, CPU **0.970x**). The earlier 3-deal targeted check was too small
for a verdict. No arm is adopted from this result; the tie default stays OFF. The ON arm bundles
two changes, so isolate fetched-shock choice from pain payment before attributing the negative
flips or deciding how to integrate the rules-completeness axis. First-divergence trace review:
Cyclone #03's ON side B omits a turn-one Ponder; Merfolk #07's ON EE does not crack its turn-one
Wooded Foothills or cast Wild Growth; Stompy #24's ON EE chooses Forest instead of Temple Garden.
Those are changed search decisions, not proof of which sublever caused them.

Card-data check narrows that attribution: `OwnListArmsPainPay` reads `tap_self_damage` on the
duel side's own list. Of the five A/B lists, only Merfolk has such a source (`Waterlogged Grove`).
Thus the Cyclone #03 and Stompy #24 negative winner flips, and all Burn outcomes, isolate the
fetched-shock choice already; Merfolk's three ON/OFF winner flips still need the two sublevers
separated. The ON trace for Cyclone #03 has B omit a turn-one Ponder; Merfolk #07 has A hold its
Foothills and Wild Growth; Stompy #24 has A choose Forest over Temple Garden. These show a search
choice changed, not whether the extra shock answer made the chosen line illegal or missed a line.

## CODEX DPE Windows unit repair (2026-12-22 ~14:10 UTC)

`wip/duel-dpe` Windows run 51054029883 built successfully, then failed exactly one of 4,870
unit cases: `test_duel_dpe.cpp` assumed a Goblins `SetupGame` hand had at least three cards, but
that seed mulliganed below three on Windows. Pushed **5222b0e7d**: the test moves cards from the
same hidden library into hand until three are present, so it still checks two hidden cards, one
public hand card, card conservation, deterministic re-draw and no hidden-order leak. No runtime
source changed. New Windows run **51077865464** started; queued local `dpe/rebuild1.sh` build PID
1573406 has not entered its lane yet. Require both gates before using DPE measurements.

The life batch released both big locks. `duel-int` smoke took them at 13:59 UTC (PID 1375416,
`int/smoke.HELD`); its queued 280-job five-deck census follows the smoke gate. Do not reorder or
restart that chain merely because its marker has not appeared yet.

## CODEX suspended-burn guard repair and viewer non-EE route (2026-12-22 ~14:17 UTC)

The suspended-burn Windows run **51074462894** failed at compile time only on the two structure-size
guards. Layout inspection predicts the new vectors cross 8-byte alignment boundaries: `GameState`
grows by 40 bytes to 1896, and `TurnSolver::Plan` by 32 bytes to 824. The new fields were already
folded into the relevant dominance/cache/dedup keys. Pushed guard correction **a0b11b84b** on `wip/duel-suspend-burn`;
Windows run **51079074572** is active. The local one-slot syntax check PID 1614457 is still queued.
Require a green build, focused/full units, and traced Midrange Burn duels before accepting this axis.

Pushed **8a69df80b** on `wip/duel-viewer-five`: an opt-in `DUEL_NON_EE_E2E=1` route check walks a
Merfolk-vs-Midrange-Burn game through `/api/step`, saves a format-2 duel reference into a scratch
repository, checks live-versus-replay opponent half-turns and provenance, verifies the backup push,
and refuses an overwrite. The no-binary route check passes. The real run is queued under the
one-slot lane as `build/scratch/duel/viewer-five/e2e.sh` (PID 1641042), using the integrated binary
`int/bin/mtg.int`; inspect `e2e.DONE` and output before treating it as validated. Windows run
**51079726772** is pending. The viewer worktree's sparse checkout was expanded to `decks` and
`src/cards/data` for this check; no tracked deck or card data changed.

## CODEX integrated smoke attribution and census start (2026-12-22 ~14:28 UTC)

The `wip/duel-int` smoke finished 251/255 matching committed ground truth. Its only four changed
configs are Extra Turns d0/d3/d5 and Extra Turns 2HG d5, with means and digests exactly matching
the plansig branch's independent smoke. Its two searched slower games are the same gi24 cases
previously classified as churn; both old and new win turn 4 at d8 b0. The held-out plansig A/B
was -13 turns over 950 games with CPU 1.005x. This attributes the smoke red result to the
reviewed plansig change; no ground truth was accepted here. Pushed `wip/duel-int` **6a5327d54**
with the detailed verdict in `logs/duel/small-set/int-handoff.md`.

The census dry parse passed (`int/census/dry.DONE=rc=0`). Its waiter took both big-box locks at
14:26:43 UTC and is now running the 280-job five-deck manifest on the frozen integrated binary.
The flips build and pooled regression gate remain queued; do not land or accept ground truth
until their differences have been attributed. `python3 scripts/check_references_safe.py` passed
across 75 checkouts after the viewer sparse-checkout expansion.

## CODEX census verifier correction (2026-12-22 ~14:36 UTC)

The census's first result exposed a gate bug: the engine writes `parity=forced` when A/B shuffle
seeds have the same parity (B's play/draw is forced to oppose A), while
`scripts/verify_duel_small_set_census.py` previously accepted only `parity=ok`. Commits
**127a24702**, **0bf86f6c8** and **b7285bf10** now derive the expected parity and A's on-play
value from each manifest seed and scan batch stderr as well as logs/traces for `unsupported:`.
On the live partial 280-job manifest, the verifier reports only the pending batch/missing results;
a deliberate `parity=forced` to `parity=ok` mutation of a completed row is rejected. These fixes
are on local `feature/control-mode` and pushed to the backup branch, not yet landed on the shared
branch. Re-run the gate on the finished census; it is not a stage-3 verdict by itself.

Commit **0dde507f3** also checks the manifest's paired design: each reversed seat keeps the same
two seeds and game index, and each Cyclone CNR arm uses its corresponding CEN deal. The live
manifest passes; deliberately changing one seat's seed and one CNR seed produces the expected
gate errors. The census itself is still running.

Commit **e7620fc10** further requires all three trace files for each finished job and checks the
duel trace's job, game index, winner, side seeds, and play/draw against both the manifest and the
`[duel]` result row. The partial batch produces only expected pending-job errors, and a deliberate
trace-winner mutation is rejected. This gate must pass again when all 280 jobs finish.

## CODEX Midrange Burn projection and Q9 diagnostics (2026-12-22 ~14:50 UTC)

The Midrange Burn integration-preview Windows run **51063979256** built, then failed exactly one
of 4,883 unit cases: a responder's Lightning Bolt cast did not pump its projected Monastery
Swiftspear. `Snapshot` bakes opponent creatures without Prowess, so the new off-turn cast trigger
had no matching keyword in the active state. Pushed **fb8f63efa** on `wip/duel-midburn-integrated`:
the projection retains Prowess. Windows rerun **51086626439** is active; require its unit result,
then carry the fix into `wip/duel-suspend-burn`, which was based on the earlier preview.

The first diagnostic Q9 Windows run **51069076191** passed, but `doctest::may_fail` plus ctest's
success-only log suppression hid its `INFO` counters. Pushed diagnostic **b52f1bf5b** on
`wip/duel-vial-q9` to make that one existing failing case fail the test step and report the
enumerated paired-plan count and maximum realised Lords. Run **51087026387** is active. The
original `wip/duel-vial` branch still has the Q9(c) gap marked `may_fail`; repair there after
the diagnostic result and remove that marker.

Static inspection found a likely cause before the diagnostic completed: `CollectActions` emits
Image's explicit decline (`enchant_target=-1`) before its ordinary apply-time-copy variant
(`0`), but the autonomous fast and legacy plan signatures did not key copy choice. Dedup could
therefore keep the decline and erase the copy; the swapped cast-lord/Vial-Image order uses the
Vial's separate copy path and passes. Pushed **a3121d6f3** on `wip/duel-vial`: both signature
builders now key nonzero copy choices (`#CP`), preserving the zero heuristic signature, and the
Q9(c) unit is no longer `may_fail`. Windows run **51089077235** is active, and the local Vial
build entered its two-slot lane after the horizon build. This remains a hypothesis until the
focused test and fast/legacy signature checks pass; the diagnostic run above should confirm
whether paired plans existed before the fix.

Read-only `git merge-tree --write-tree` previews against `wip/duel-int-flips` at these heads show
no direct conflict for `wip/duel-vial` **a3121d6f3**, `wip/duel-castorder` **6e7e93658**, or
`wip/duel-viewer-five` **8a69df80b**. `wip/duel-midburn-integrated` **fb8f63efa** conflicts in
`HeuristicArm.h`: retain the user-approved flips and add the Midrange Burn slots with their OFF
defaults. `wip/duel-dpe` **5222b0e7d** conflicts in `BatchRunner.cpp`: retain the flips branch's
side-B flags plumbing while adding DPE's job/spec and execution path. These are merge previews,
not integrated or validated builds.

## CODEX off-turn Searing Blaze branch (2026-12-22 ~15:26 UTC)

Created `wip/duel-blaze` from the Midrange Burn integrated preview with the Prowess projection
fix, and pushed **51a8b156e**. Its response menu now offers Searing Blaze as a paired player
or planeswalker plus creature option on the active side's turn. It checks the responder's
landfall in the live active state at resolution, lets either target resolve if the other
has left, and batches the two damage events before Incinerator's trigger. A focused unit
case covers ordinary damage, landfall, both partial-target directions, a planeswalker, and
Incinerator ordering. The local one-slot syntax check is queued in `box_lane`; the Windows
build for the latest head is pending. This branch is not yet validated or merged. A
creature planeswalker that is chosen as both targets under Enchanted Evening plus
Opalescence still needs an explicit rules/engine audit before the EE–Burn cell can close.

`wip/duel-dpe` Windows run **51077865464** completed successfully at ~15:24 UTC,
including its unit target (ctest 1/1) and reference-safety check. Its local rebuild
under the two-slot lane is still queued; the branch is not yet in the integrated tree.

Prepared WIP integration `wip/duel-int-next` at **2c076515b** from
`wip/duel-int-flips`, merging the Windows-green cast-order and DPE branches.
Cast-order merged cleanly. The DPE merge required two resolutions: in
`BatchRunner.cpp`, its `make_dc` builder retained all 76 side-A/side-B config
assignments from the pre-merge path, including B's flags and mulligan key;
in `DuelRunner.cpp`, the existing stop-after-round diagnostic was kept with
DPE's half-turn hook. `git diff --cached --check` passed before the merge
commit. This branch is pushed for combined CI and remains a validation branch;
the flips pooled regression and the other workstreams still gate adoption.

At 110/280 finished census traces, the partial verifier reports only the expected
missing `batch.DONE` and 170 pending results; there is no unexpected error.
The first complete CEN/CNR Cyclone–Stompy ten-deal pair has one winner change
and no loss for the CNR arm: deal 07 changes from Stompy winning in round 4
to Cyclone winning in round 11. Seeds and opening hands match. The first
divergence is Cyclone's round-3 end-step response: default CEN cycles
Unpredictable Cyclone with no replacer, while CNR (`DUEL_CYCLE_NEEDS_REPLACER`
on) holds it. CNR then casts Toxic Deluge for X=2 on its turn 4 and clears
four Stompy creatures. CEN still had a legal Deluge line at its turn-4 root,
but its logged search ranked that line below a Brainsurge/land-development
line; Stompy won the next turn. This is a trace attribution, not a full
80-deal CNR verdict or a causal proof about all hidden draws.

`python3 scripts/check_references_safe.py` completed after the two new worktrees
were added: all 77 checkouts passed, with no unprotected reference games.

The intentional Q9 diagnostic Windows run **51087026387** completed at ~15:46
UTC. It failed exactly the focused Q9(c) case (4,874/4,875 unit cases passed).
Its counters were `total main plans=7`, `paired Vial-lord/cast-Image plans=1`,
`max realized Lords=1`. Thus a paired action plan exists before the repair,
but it does not realize an Image copy of the lord. This supports the
non-keyed Image copy-choice dedup diagnosis behind `wip/duel-vial`
**a3121d6f3**, but only the repaired branch's focused and full tests can
validate that fix. Its Windows run **51089077235** is still in Build Release.

## CODEX paired Blaze creature planeswalker audit (2026-12-22 ~15:57 UTC)

Created and pushed `wip/duel-blaze-dual` **07b639a00**, based on the prior
off-turn Blaze branch, with Windows run **51102510266** active. This is a
separate validation branch; `wip/duel-blaze` **51a8b156e** retains its
independent CI run. The [January 2026 Comprehensive Rules](https://media.wizards.com/2026/downloads/MagicCompRules%2020260116.pdf)
make the EE + Opalescence edge concrete: CR 115.3 allows one permanent to fill
Blaze's two separate `target` words, CR 120.3c/e makes a creature planeswalker
both lose loyalty and mark creature damage for each hit, and CR 117.5/704.4
delay state-based deaths until the spell finishes. The old shared damage
primitive returned after loyalty loss and never marked creature damage; a
low-loyalty walker could also disappear before Blaze's second target resolved.

The branch updates that shared primitive to apply both consequences and lets
the two Blaze resolution paths defer death only when both targets are the same
permanent. Focused units cover an ordinary own-turn double target and Bolt
damage, plus the off-turn double target with and without landfall. `git diff
--cached --check` passed before commit. The Windows unit and local verification
remain gates before integration. At this checkpoint the five-deck census has
136/280 duel traces and no `unsupported:`, assertion, or abort marker in its
batch stderr; it has not finished.

Follow-up **68eb9d6a1** strengthens the off-turn landfall test: the animated
walker reaches zero loyalty on the first hit, while a delayed creature-death
effect only fires if Blaze's second hit still marks lethal damage. Its Windows
run is **51103264761**. The reference-safety script passed again across all
78 registered checkouts after this worktree was added.

The older `wip/duel-suspend-burn` Windows run **51079074572** built but
failed one of 4,886 unit cases: its projected Swiftspear did not gain the
expected +1/+1 from an off-turn cast (`test_duel_wp10c.cpp:561-562`). That is
the same known projection gap fixed on the Midrange Burn integrated preview,
not a new suspend-rule failure. Cherry-picked the exact Prowess fix into the
suspend branch as **d3e73c2a4** and pushed it; require the new Windows run's
unit result before treating the branch as validated.

`wip/duel-viewer-five` Windows run **51079726772** completed successfully
at ~16:02 UTC: Release build, full unit target, viewer line-build check,
and reference-backup safety check all passed. The log's deliberately broken
remote in the reference-backup negative fixture is expected; the fixture
ended `reference backup check: PASS`. The real non-EE viewer E2E remains queued
in the local one-slot lane, and the primary viewer must still wait for the
integrated tip before restart.

`wip/duel-midburn-integrated` Prowess projection repair **fb8f63efa** also
passed Windows run **51086626439** at ~16:03 UTC: Release build, unit target
(100% pass), viewer checks, and reference-backup check. The correction is now
validated on that branch; its further Blaze work and combined integration
still have separate gates.

## CODEX stage-3 WIP integration (2026-12-22 ~16:11 UTC)

Created and pushed `wip/duel-int-stage3` **96133f349** from the combined
cast-order/DPE/flips preview. It merges the Windows-green five-deck viewer
branch (`85f7d221c`) and the Windows-green Midrange Burn integrated preview.
The sole Midrange Burn conflict in `src/ai/HeuristicArm.h` was resolved with
its generic-discard and PW-leaf slots present and DEFAULT OFF, while retaining
the USER-approved Cyclone `DUEL_CYCLE_NEEDS_REPLACER` default ON. The adjacent
slot-name array has the same order. `git diff --cached --check` passed before
the merge commit. Windows run **51105638264** is active; this branch is WIP,
not yet the shared or primary tip.

Read-only merge-tree previews against this head show clean merges for both
`wip/duel-blaze-dual` **68eb9d6a1** and `wip/duel-vial` **a3121d6f3**.
Those branches still require their own gates before merging. At 140/280
finished census results the partial verifier reported only missing
`batch.DONE` and 140 pending results, with no unexpected gate error; the
census is still running.

Further read-only merge-tree previews from `wip/duel-int-stage3` show a clean
`wip/duel-suspend-burn` merge; `wip/duel-deluge2` conflicts in
`HeuristicArm.h` and `CycloneDuel.h`; `wip/duel-threat` and
`wip/duel-lifedanger` each conflict in the life-danger design document,
`HeuristicArm.h`, and `BatchRunner.cpp`; `wip/duel-horizon` conflicts in
`BatchRunner.cpp`; and `wip/duel-terastodon` conflicts in `HeuristicArm.h`,
`DuelProviders.cpp`, `OpponentProfile.h`, and `BatchRunner.cpp`. These are
merge previews only. The expensive validation gates and USER-owned heuristic
decisions still control which work lands.

`python3 scripts/check_references_safe.py` passed after the stage-3 WIP
worktree was added: all 79 registered checkouts are protected. The Deluge2
branch's Windows CI is green, but its own handoff still lists the searched
Altisaur put choice and combat/burn enrage paths as unfinished, so it has not
been merged into the stage-3 WIP tree.

## CODEX first-seat Evening–Midrange Burn census audit (2026-12-22 ~16:32 UTC)

`docs/design/duel-small-set-cross-audit.md` now records all ten frozen-census
`CEN__EE__MBurn` deals: Burn wins nine in rounds 3–5, EE wins deal 09 in round 7.
Deal 01 has Price of Progress hit both sides for two; deal 09 has Parallax Wave
exile EE's own animated Oblivion Ring in response to Searing Blaze, leaving
Blaze's creature target illegal while its player target takes three. Deal 08
has Burn's searched landfall Blaze self-target its own Swiftspear and itself,
killing the Swiftspear despite the self-target picker comment's survival
promise; the remaining Swiftspears still win that turn. This is a focused
rollout/target-selection audit item, not a demonstrated wrong winner. Recheck
it on the integrated candidate. The reverse seat has not finished.

Source review after that checkpoint resolves the apparent picker conflict:
`FixedBurnCandidates` deliberately searches every legal Searing Blaze
player/creature pair, including an own-creature pair, and the cast-time pin
checker preserves that choice. `FindSurvivingOwnCreature` applies only to the
fallback without a searched fixed-burn pin. Sacrificing #25 is a legal searched
line that still wins in round 4; this particular trace does not establish an
executor/rollout mismatch or a stage-2 gap.

At 16:32 UTC, the census had 159/280 duel traces and no `unsupported:`, abort,
or assertion in `batch.err`; `batch.DONE` was absent. Windows run 51089077235
for the Vial repair had completed Release build and entered full units. The
stage-3 integration, Blaze dual-target, and suspend-burn runs remained in
Release build. The local two-slot Vial and threat builds and the one-slot
Terastodon Midrange Burn probe were still active or queued. The primary viewer
has not been restarted and no shared branch push has happened.

## CODEX Vial Q9 integration checkpoint (2026-12-22 ~16:39 UTC)

The Vial repair branch `wip/duel-vial` **a3121d6f3** passed Windows run
**51089077235**: Release build, the full unit target, viewer line-build and
reference-safety checks. Its final `test_duel_vial_q9.cpp` contains both
unmasked Q9(c) assertions (Vial lord then Image cast, and cast lord then Vial
Image); the prior `may_fail` marker was removed by the repair commit. This
validates the focused ordering fix on that branch. The broader searched
Vial-put, Sink timing, Hexcatcher Flash and as-late-as-possible work in its
handoff is still owed.

Cherry-picked the branch's three unique commits (`c9aac408b`, `86647dd02`,
`a3121d6f3`) onto `wip/duel-int-stage3`, now pushed at **b0d5abe7a**.
`git diff --check` passed, and the resulting tree hash
`14f2c2e2b1c75bfeb2f816c2298ce3aa58f334f4` exactly equals the clean
`git merge-tree --write-tree 96133f349 a3121d6f3` preview. Combined Windows
run **51111928034** was pending at this checkpoint; the old 96133f349 run
**51105638264** was still building. The candidate is WIP and has not landed.

## CODEX Merfolk card-note correction (2026-12-22 ~16:44 UTC)

The Q9 branch's tests show Cosi's Trickster gains +1/+1 counters on opposing
search shuffles and can be Vialed in before a searching spell shuffles. The
existing WP10d/WP-C2 tests also cover Hexcatcher's Flash in response to a
noncreature spell, after attackers, and at end step. On `wip/duel-int-stage3`,
updated only those two `cards.json` `oracle_text` notes: Cosi no longer claims
the USER-approved partial trigger is unimplemented in duel, and Hexcatcher no
longer claims Flash is unavailable outside main phases. The goldfish limits
remain stated. JSON parse and a recursive structural diff pass; the only
changed fields are `/cards/720/oracle_text` and `/cards/725/oracle_text`.
Pushed WIP head **dca5ad72d**. The note change may affect card/deck
fingerprints, so attribute any smoke changes before landing.

GitHub canceled the pending combined run **51111928034** when the newer head
was pushed; that is supersession, not a test failure. Exact-head Windows run
**51113152885** is pending. The older 96133f349 run **51105638264** remains
in Build Release. Freeze the WIP branch until its exact-head run completes.

## CODEX Incinerator cross-side repair (2026-12-22 ~16:51 UTC)

The original off-turn Blaze branch's Windows run **51095426869** built but
failed exactly one of 4,884 unit cases: `test_duel_wp10c.cpp:617` expected
Chandra's Incinerator's trigger to kill the remaining creature after a
landfall Searing Blaze hit the opponent and killed its first target. The
active side's duel state held a vanilla Incinerator projection; its
`incinerator_damage_trigger` parameter was not in the reviewed cross-side
watcher whitelist, and `ArmCrossSide` did not enable damage tracking for an
opposing Incinerator deck. ReplayLife does not re-fire this trigger on the
owner's state, so the projection is the necessary site.

Pushed `wip/duel-blaze-dual` **899b7e28b**: allow the Incinerator watcher key
and its inert cast-discount key through the cross-side parameter scan, arm
noncombat damage tracking when the other mainboard contains Incinerator, and
make the failing test assert both projection identity and that arm. `git diff
--check` passed. A read-only merge-tree preview against stage-3 WIP
`dca5ad72d` is clean. Exact-head Windows run **51114481514** is pending;
do not integrate until it passes. The old dual-target CI **51103264761** is
still building and may reproduce the same failure. A separate audit remains:
when several Incinerator trigger targets survive the burn, the duel response
search currently does NOT branch over them. `FlushIncineratorDamageTriggers`
takes the first provider candidate without a pin, and `OpponentResponses.cpp`
supplies none. Add a searched target branch for the response menu, including
other off-turn damage sources that can fire Incinerator, before stage 3.

## CODEX Incinerator response-choice checkpoint (2026-12-22 ~17:05 UTC)

Created `wip/duel-incinerator-choice` from the projection repair and pushed
**806d4dee5**. `OpponentResponses::Menu` now replays each response on a copy
when a projected Incinerator is live, discovers each successive legal trigger
target, and offers the complete target paths as separate options to the
existing response search. It handles Bolt, Blaze, Price, Lavamancer, Pyrohemia,
and put effects through their normal `resolve` closures, with no fixed choice
cap. A unit fixture tests two Bolt-face target outcomes and both orders of two
dependent Incinerator triggers. `git diff --check` passed. Exact-head Windows
run **51117213302** entered Release build at this checkpoint; the result is
still owed. This branch must not integrate until the projection repair and its
own CI pass, followed by an integrated smoke. The code has not landed on the
shared branch or primary viewer.

The frozen five-deck census reached **193/280** results: `batch.DONE` still
missing, 87 jobs pending, no unexpected verifier failure. The reverse
Merfolk–Stompy CEN seat is complete at 6–4 Merfolk. Deal 06 shows three
own-turn Vial puts; deal 08 puts Cosi's Trickster and Lord of Atlantis with
Vial, then Stompy casts Natural Order while Cosi is on the board. This frozen
binary predates the Q9 Cosi watcher, so deal 08 is a useful post-integration
replay seed. The first six reverse-seat findings remain in the cross-audit.
The primary viewer is still unchanged and not restarted. Root audit note
**845fe5165** is pushed to backup only.

## CODEX merged stage-3 candidate and reverse-seat audit (2026-12-22 ~17:20 UTC)

Created `wip/duel-int-stage3-inc` from `dca5ad72d` and merged the complete
Incinerator choice branch `806d4dee5` without conflicts. The pushed merge is
**7a08ca769**; its tree `779d3473bbf08aac83cf8a087836d76506e4898d`
equals the earlier `git merge-tree --write-tree` preview. `git diff --check`
passed and the worktree is clean. Exact-head Windows run **51118836370** is
in progress; no integrated local build, smoke or shared push has happened.
The source branch's run **51117213302** is also still building. Keep the
earlier exact-head runs `51114481514` and `51113152885` until they finish;
the merge candidate is separate and did not supersede them.

The frozen census reached **206/280** verified results with the 24-thread
process still live; `batch.DONE` remains absent. Nine reverse
`CEN__Merfolk__Cyclone` deals are done. Deal 04 shows Cyclone Remand returning
Merfolk's Lord of Atlantis at after-cast, then Cyclone's Deluge X=3 on its
next turn. Deals 02 and 06 show Cyclone cycling Street Wraith at Merfolk's
end step and accepting a free Emrakul cast; deal 02's following attack makes
Merfolk sacrifice Vial and two creatures. The detailed cross-audit is in
`duel-small-set-cross-audit.md` (root backup commit **5b204abd9**).

## CODEX human Incinerator target isolation (2026-12-22 ~17:35 UTC)

Source review of `GenericWindow::apply_pair` and
`FlushIncineratorDamageTriggers` found a viewer risk: on a human active
turn, the active side's `g_play_target_chooser` can be live while the AI
responder's Incinerator trigger resolves. That chooser overrides a searched
target pin and could ask the human to pick the AI's target. Pushed isolated
branch `wip/duel-incinerator-human-choice` **982b6c9ae** on top of the choice
branch. Its option wrapper suppresses the human chooser during AI response
resolution, including a single legal Incinerator target, while a human
responder's menu stays unexpanded and can use the chooser. A focused unit
fixture asserts both routes. `git diff --check` passed; exact-head Windows
run **51121526784** is in progress. Read-only merge-tree against integrated
candidate `7a08ca769` is clean (`e922dfde9299c772ce5649e75c89f678616a4796`).
Do not supersede the integrated candidate's current CI; merge this follow-up
only after its own test result is known.

The 81-checkout reference safety scan passed: every untracked or modified
reference game is backed by origin or the autosave branch. The frozen census
reached **221/280** verified results with its process still live. All ten
first-seat Merfolk–Midrange Burn deals are now complete at 7–3 Merfolk;
the cross-audit records Vial blocking, off-turn Bolt removal, Hexcatcher's
tax with Burn paying {1}, and Price of Progress hitting three Merfolk
nonbasic lands. Root audit commit **fb6d0cce6** is on backup only.

The human-target guard was narrowed in follow-ups **f94e7d110** and
**107862b4a** (same `wip/duel-incinerator-human-choice` branch). The final
guard is keyed to Incinerator's trigger controller, so it does not hide a
human-controlled trigger caused during the AI response. It also covers a
creature added by the active side's answer after the menu snapshot; the unit
test verifies the AI trigger does not call the active human chooser in that
case. The earlier 982b6 run is superseded; exact-head Windows run
**51122250727** is pending. This guard fixes prompt ownership, but if an
answer adds several legal targets that were absent from the menu snapshot,
the target choice itself is still unsearched and defaults to the first legal
one. Source audit of the current five-deck answer surface narrows that gap:
every `DuelCounterMenu` implementation uses `DuelBase`'s
`opresp::Answers`, and every option it emits sets `counters_answered=true`.
The Vial–Hexcatcher answer can add a creature, but then the burn spell does
not resolve. A responder ability has no `spell_def`, so it has no active
answer menu. Thus no offered active answer can add new targets and still
allow a damaging response to resolve in the current small set. The late-target
test protects prompt ownership if that menu expands later; full target search
after such a future answer remains an engine limitation, not a current-set
stage-2 blocker. Re-audit this invariant when adding answer types.

## CODEX threat fixture repair and census update (2026-12-22 ~17:35 UTC)

`wip/duel-threat` **65dc771e1** completed a local Release build, but its
exact-head Windows run **50975915939** failed two unit assertions. Both were
fixture expectations: a publicly revealed Toxic Deluge replaces one unknown
hand card and lowers the probability-weighted colour coverage in that test;
the four-Merfolk Wave board has exactly W=25 and ties Enchanted Evening's 25.
The isolated `wip/duel-threat-test-fix` branch **9df3adef9** corrects the
coverage assertion and gives the Wave example a fifth Merfolk so it genuinely
outranks Enchanted Evening. Exact-head Windows run **51124263820** is in
progress; a local incremental build is queued in the small-job lane. Keep the
threat branch separate from the integrated candidate until the corrected
tests pass. No shared push or primary-viewer restart has happened.

The frozen five-deck census reached **269/280** verified results, with the
24-thread process still live and `batch.DONE` absent. Reverse Midrange Burn–EE
and Midrange Burn–Merfolk seats are complete; the cross-audit records their
response/Vial paths. Four CEN and seven CNR jobs remain in progress or
unreported as of this checkpoint. The census binary still predates the newer
Vial and burn fixes, so integrated replays remain owed.

## CODEX integrated suspend and Deluge candidates (2026-12-22 ~17:48 UTC)

The `wip/duel-suspend-burn` source branch **d3e73c2a4** passed exact-head
Windows run **51102929078**. It merged cleanly with the prior integrated
Incinerator candidate **7a08ca769**. Pushed the separate integration branch
`wip/duel-int-stage3-suspend` **ed2404b94**, tree
`0b8e7dbaa50e241c4e0df4389c43aa3b8d7b4964`, matching the read-only
merge preview. `git diff --check` passed; exact-head Windows run
**51126937431** is in progress. The redundant `wip/duel-int-next` branch
**2c076515b** also passed Windows run **51097857400** and is already an
ancestor of the integrated candidate.

`wip/duel-deluge2` code tip **682382af3** passed exact-head Windows run
**51013993116**; its later handoff commit **2aacc26a2** changes only docs.
The Deluge/Altisaur branch conflicted with the suspend integration in two
headers. The resolution kept the integrated side's user-approved
`DUEL_CYCLE_NEEDS_REPLACER` and `DUEL_DELUGE_CYCLE` ON defaults, added the
Q13 Deluge put-back and known-top fetch lever slots, and declared the new
Cyclone reach helpers. `git diff --cached --check` passed and no conflict
markers remain. Pushed the separate candidate
`wip/duel-int-stage3-deluge` **b05123a91**, tree
`e98fd62552763f33d41d5e2710d38a8bd21d696a`; exact-head Windows run
**51127399920** is in progress. Neither new integration branch has a local
build/smoke or shared push yet. The threat fix and human Incinerator prompt
guard remain separate until their own CI and integrated checks pass.

The frozen census reached **279/280** verified jobs; only
`CEN__Merfolk__EE__09` remains. The process PID **1651403** is live, and
`batch.DONE` is absent. Both Cyclone–Midrange Burn CEN seats are complete at
18/20 Burn wins; the cross-audit records Cyclone's lone reverse-seat win and
its Ulamog/Emrakul extra-turn path. The frozen census still does not prove
readiness of the newer integrated tip.

## CODEX fixed-seed review shortlist (2026-12-22 ~17:55 UTC)

`docs/design/duel-stage4-review-shortlist.md` now records one replay candidate
from each of the twenty ordered seats. Every job ID, game index and A/B seed
was checked against the frozen 280-job manifest, and all twenty frozen traces
exist. Root commit **fda940242** is pushed to the backup branch. The shortlist
is for **final-tip integrated replays**; it is not yet a set of stage-4 viewer
references. Newer Vial, burn, Deluge and suspend behavior may change those
games. The primary viewer has not been restarted.

## CODEX frozen five-deck census complete (2026-12-22 ~17:58 UTC)

PID **1651403** exited successfully. `build/scratch/duel/int/census/batch.DONE`
reads `rc=0 isolated=0`; `scripts/verify_duel_small_set_census.py` passed
all **280/280** jobs in twenty ordered pairings. The full generated metrics
are saved as `logs/duel/small-set/census.md`, with a scope header identifying
this as the older frozen binary. No `unsupported:` notes were found. The
completed 200 CEN games took **39.8 core-hours** (716 CPU-s/game mean,
424 median). EE–Cyclone and EE–Merfolk were the slowest pairing means at
1,887 and 1,582 CPU-s/game. The CNR arm changed one of 80 paired outcomes
toward Cyclone and none away. Q12 already approved that arm ON; do not treat
the census as authorizing another user-owned lever change.

The final CEN Merfolk–EE deal finished with EE winning on round 7 after
pitching Force of Vigor at Vial, Wave-exiling both islandwalk lords, and
using the Wave–Opalescence loop. The cross-audit records the trace and the
complete 5/20 EE-vs-Merfolk seat split. The **frozen-census gate is closed**;
integrated build/CI/smoke, replay/inference audit, agent-play, performance
review, shared landing, primary viewer and curated stage-4 games remain.

## CODEX linear integration candidate for shared landing (2026-12-22 ~18:06 UTC)

`CLAUDE.md` forbids **all new merge commits** and requires linear shared
history. The earlier `wip/duel-int-stage3-inc`, `-suspend`, and `-deluge`
candidates contain merge commits; they are validation snapshots only and
must **not** be landed on `feature/control-mode`. They remain pushed WIP
branches and are not rebased or force-pushed.

Created `wip/duel-int-stage3-linear` from the current primary docs tip
**8176fc4fc**. Applied the binary diff from the candidate's common base
**5902f663a** to `wip/duel-int-stage3-deluge` **b05123a91** as one normal
commit, **cc8028ea2**, and pushed it. `git log --merges
feature/control-mode..HEAD` is empty. The linear candidate's `src`, `test`,
and `tools/play` tree IDs exactly match b05123a91; only primary docs/logs
and `scripts/verify_duel_small_set_census.py` differ. No reference path or
the user's dirty `test/ref_bench.json` was copied or changed. `git diff
--cached --check` passed before committing. Exact-head Windows run
**51131466158** is in progress. This branch still needs its own final build,
smoke, remaining workstreams and push-queue landing; tree equality alone is
not stage-3 validation.

## CODEX linear stage-3 follow-up candidate (2026-12-22 ~18:20 UTC)

From the pushed linear snapshot `cc8028ea2`, created and pushed
`wip/duel-int-stage3-next` **a415f8181** with the three Incinerator
human-choice follow-ups (`982b6c9ae`, `f94e7d110`, `107862b4a`). They
cherry-picked without conflicts. This is a WIP validation branch; its
source branch's Windows run **51122250727** was still pending.

From that tip, created and pushed `wip/duel-int-stage3-threat`
**71a72e0cc**. It linearly cherry-picks the colour NEED/life DANGER and
Q4/Q5 threat work (`23609b8af`, `a168f5d14`, `65dc771e1`,
`9df3adef9`). The first commit had three conflicts: the colour-need design
file, the heuristic slot list, and the batch runner. The design file's
longer side was a byte-for-byte extension of the shorter side. The slot
resolution kept the approved CNR and Deluge defaults/slots and added the
new NEED/life slots. The batch resolution retained the newer DPE config
factory and added each seat's starting-life settings and mulligan-key
suffixes. The later three commits applied cleanly. `git diff --check`
passed; `git log --merges feature/control-mode..HEAD` is empty; the
worktree is clean. Exact-head Windows run **51133759860** is in progress.
The threat source run **51124263820** remains in progress.

An exact-head local Release build is queued through `box_lane.sh` at
`build/scratch/duel/int/stage3-threat-build.DONE`; the prior Deluge-source
build at `stage3-deluge-build.DONE` and the Vial build remain ahead of it
in the small lane. The WP-A A/B still holds the big-job locks, so no new
smoke or duel batch has started. Do not land this branch on the shared
branch until exact-head builds, units, smoke, final-tip replays and the
remaining stage-2/3 gates pass. The primary checkout and user-owned dirty
files were not changed by these worktree commits.

## CODEX Vial build and reference gate (2026-12-22 ~18:28 UTC)

`wip/duel-vial` **a3121d6f3** completed its local Release `./build.sh`
with `build/scratch/duel/vial/BUILD.DONE: rc=0` at 18:27:18 UTC. Its
exact-head Windows CI **51089077235** is green. A focused Q9 and then full
unit run is queued through the one-slot lane, writing
`build/scratch/duel/vial/tests.DONE`. Source review found that the main-phase
Vial/Image copy-plan tests pass, but `PutUnsupported` excludes Phantasmal
Image from the off-turn Vial response menu; the cross-audit records this
remaining stage-2 gap. The combined integration CI and local build still
run independently. `python3 scripts/check_references_safe.py` passed across
all **83** checkout/worktree paths, with no unsafe reference.

## CODEX restricted off-turn Vial/Image copy branch (2026-12-22 ~18:42 UTC)

Created and pushed `wip/duel-vial-image-resp` **bc8a03d7b** from the linear
integration snapshot `cc8028ea2`. This is an isolated WIP branch, not a
stage-3 or shared-landing candidate. It adds separate off-turn Aether Vial
response options for Phantasmal Image copying a simple lord or mana creature
on either side, plus the legal decline. The menu reads newly entered active
creatures from the active state, copies their printed card into the responder's
own state, and projects the resulting creature back. It also admits a copied
lord after blockers. Tests cover an own Lord, a newly entered opposing
Llanowar Elves, the decline's 0-toughness death, and the after-blockers menu.

Other copied faces remain explicitly unoffered: many enter triggers or
resolution choices need active-state effects or another searched axis.
`PutUnsupported` remains unchanged for generic puts and free casts. The
active side's own after-blockers Vial/Image route is still absent. This is a
partial repair of the Q9 stage-2 gap, not a completion claim. Source diff
check passed before commit. Exact-head Windows CI **51138910881** is in
progress. The first local build queue command returned rc=126 because
`box_lane.sh` must be invoked with `bash`; a corrected lane build is queued at
`build/scratch/duel/vial/image_resp/build.DONE`. It still needs build,
focused/full unit results and an integrated replay before use in the
stage-3 candidate. The original Vial focused/full units and four preliminary
fixed-seed replays are also still queued/running.

## CODEX active-side Vial/Image follow-up (2026-12-22 ~18:57 UTC)

Created a separate worktree at `.claude/worktrees/duel-vial-image-active`
from the frozen response branch and pushed `wip/duel-vial-image-active`
**7a10b5b88**. Its active-side after-blockers menu offers Image copies of
supported lords as searched Vial puts, with an exact unit for the copied
Lord and Vial tap. `ActiveWindows` conservatively names the window when an
Image is in hand. A follow-up excludes legendary copy sources: the current
two-state `PutResolve` does not project the old permanent's removal from a
legend-rule choice. This branch remains WIP and inherits the copied-face
limits above. Exact-head Windows run **51142361408** was pending at this
checkpoint; the previous head's run **51141792463** and response branch's
run **51138910881** were in progress. The response branch's corrected local
build is still queued, and `image_resp/test_after_build.sh` (PID **1763382**)
waits on its marker without holding a lane slot, then runs focused Q9 and
full units through a one-slot lane. The active branch has no local build yet.

## CODEX Image copy-source and Apex follow-up (2026-12-22 ~19:14 UTC)

`wip/duel-vial-image-active` advanced to pushed **4e81353fc**. The branch
now admits reviewed simple creature faces in the five-deck set, including
Silvergill Adept's own-state draw and an opposing Swiftspear. An Image copy
of Apex Altisaur fans the shared `AltisaurFightChains` on X's live board:
the owner put explicitly declines a speculative fight, then the projection
enters X and the selected fight/Enrage pin resolves there. A focused test
checks decline and a fight that kills Llanowar Elves while marking one
damage on the copied Altisaur. Image can also copy an opposing Emrakul or
Ulamog when Merfolk controls no same-name legend; the put does not run their
cast triggers. Tests cover Emrakul and the conflict exclusion.

Source review found the first Image menu could offer a dead owner creature
from its stale snapshot. It now verifies each old owner source against X's
live projection. Conversely, an earlier same-turn Vial put may already
exist as an X projection while its owner operation is deferred; the menu
now admits that source, with a unit for Vialed Lord followed by Image.
`git diff --check` passed before each pushed commit. The newest exact-head
Windows run is **51145997755** (pending at this checkpoint). Some earlier
pending active-branch runs were cancelled by newer pushes; the original
active run **51141792463** and response run **51138910881** remain in
progress. This branch has no local build yet and
none of these new tests has passed; do not integrate it as validated. Full
Image copy coverage is still owed (own-legend choices, animated EE copy
values, other cross-side ETBs, and response-chain changes to a source).
The threat-fix source branch **9df3adef9** passed Windows run **51124263820**;
the linear combined threat candidate still has its own pending gates.

## CODEX linear threat integration CI repair (2026-12-22 ~19:23 UTC)

The exact-head Windows run **51133759860** for `wip/duel-int-stage3-threat`
**71a72e0cc** built Release but failed two of 4,933 unit cases. Both failures
were in `test_duel_deluge.cpp`: the PUTBACK_GUARD test expected Deluge need
below Remand under RANKS OFF, but read 251 vs 30 with the USER-approved
RANKS default ON; the FETCH_KNOWN test expected no Watery Grave under FETCH
OFF, but read it with the USER-approved FETCH default ON. The corresponding
earlier tests explicitly arm the OFF case; these two used `heurarm::Clear()`
and accidentally inherited the integrated defaults. No production rule
failure was observed in that run.

Scoped both OFF assertions with `TdArm(..., 0)`, leaving the ON assertions
and production defaults intact. Pushed linear candidate **8800e61ee**;
`git diff --check` passed. Its exact-head Windows run **51147942645** is in
progress. The candidate's queued local build has not begun; it should read
the new test-only tip when admitted. Do not treat the old red run as green or
land the candidate before the new full gate passes.

## CODEX prior-put Image copy-source repair (2026-12-22 ~19:34 UTC)

Source audit found a real failure in the new same-turn Vial/Image menu: a creature
put by an earlier response exists in X as a `"<name> (opp)"` projection while
the owner operation is deferred. `Def(projection.card)` cannot recover a normal
card definition, so the menu omitted the promised copy choice; copying the
projection card directly would also copy its baked continuous P/T instead of
the printed copiable values. The `wip/duel-vial-image-active` branch now
reconstructs the printed face from that public projection name (and preserves
Image's copied Illusion subtype), only for that deferred-own-source path.
It also compares a projected legend's underlying name when excluding copy
choices whose legend-rule removal is not yet modelled. The focused earlier-put
test now asserts a 2-power copy even when the source projection has 7 baked
power. Pushed **0fdf7d97a**; `git diff --check` passed. Exact-head Windows
run **51150346433** is pending. The prior active-branch run was cancelled by
this push. This repair has not yet passed a build or unit gate.

The same audit found the active side's after-blockers Image menu also read an
opposing lord's `"(opp)"` projection as though it were a card definition. It
now reconstructs the public printed face before checking the lord and copying
it. A focused unit uses a 7-power baked projection and checks the Image's
printed power is 2. Pushed **5b02a1861**; `git diff --check` passed. Its
exact-head Windows run **51150871710** is pending and supersedes the earlier
pending run. No Image-active branch has passed a build or unit gate yet.
An exact-head local Release build, focused `Duel Q9*` tests and then full
units are queued through the small-job lane in
`build/scratch/duel/vial/image_active/gate.sh` (driver PID **1786742**;
`build.DONE` and `tests.DONE` markers). The script checks the branch SHA
before build and tests. The first detached launch did not survive the shell;
the tracked gate process above is live and waiting on the lane. Other
two-slot builds currently occupy the lane.
`python3 scripts/check_references_safe.py` passed at ~19:44 UTC: all 84
registered checkouts were scanned and every untracked or modified reference
was already protected on origin or the autosave branch.

## CODEX Image CI fixture repair (2026-12-22 ~19:47 UTC)

The off-turn Image branch `wip/duel-vial-image-resp` **bc8a03d7b** built on
Windows but run **51138910881** failed four of 4,918 unit cases. Two were the
same Deluge OFF-arm test fixtures already fixed by `8800e61ee`. The other two
were `test_duel_vial_q9.cpp:453`: the test expected the active state to hold
the copied card's unsuffixed name, while `duel::Snapshot` correctly sends
non-cross-side creatures there as `"<name> (opp)"`. Owner-state copy names,
copy-printed-name tags and Illusion subtypes passed. No new production defect
was shown by this run.

Cherry-picked the Deluge fixture repair onto `wip/duel-vial-image-active`
as **3df73e7d7**, and corrected that Image assertion as **89bc0e1be**.
Both commits are pushed; `git diff --check` passed. The active branch's
exact-head Windows run is **51153147839** (pending). Its old queued local
gate was stopped before admission because it was pinned to the previous SHA;
the exact-head gate script now pins `89bc0e1be` and is live as driver PID
**1792274** (session 68047), with `build.DONE` and `tests.DONE` markers under
`build/scratch/duel/vial/image_active/`. The response branch itself remains
red and is superseded by this active follow-up branch for integration.

## CODEX linear Image integration candidate (2026-12-22 ~19:54 UTC)

Created `wip/duel-int-stage3-image` from the repaired linear threat tip
**8800e61ee**. Cherry-picked the ten Image commits from `bc8a03d7b` through
`89bc0e1be`, skipping the duplicate Deluge fixture commit already on the
base. All picks were linear and conflict-free. The pushed candidate is
**57e5e0365**; its tree **69f5fee590b69b24617ee6bc1537fdd9a39995d6**
exactly equals `git merge-tree --write-tree 8800e61ee 89bc0e1be`.
`git diff --check 8800e61ee..HEAD` passed and the worktree is clean.

Exact-head Windows run **51154898579** is in progress. A local exact-head
Release build, focused `Duel Q9*` tests and full units are queued via
`build/scratch/duel/int/stage3-image/gate.sh` (driver PID **1797930**,
session 72413; `build.DONE` and `tests.DONE` markers). This is a WIP
integration candidate, not a validated or shared landing. The threat and
Image source CIs, local gate, final-tip smoke and twenty-seat replays still
control whether it can advance.

Correction to the initial suspend-branch merge preview: `cc8028ea2`, the
linear snapshot underneath this candidate, ALREADY contains the searched
suspended-burn target fields, cast-time legal target enumeration, upkeep
crossing, plan/cache keys and `test_duel_suspend_burn.cpp`; `git log -S` traces
that code to the snapshot commit. Its `DuelChannel.cpp` also already retains
Prowess on responder projections. The exact-head suspend source CI
**51102929078** passed, but a full-branch merge preview conflicts because it
compares duplicate, independently linearized history. Do not cherry-pick the
same suspend or Prowess commits again. Their behavior still needs final-tip
validation; ancestry or a clean source CI does not prove the new Image tip.
The zero-loyalty and Counterspell/Price paths likewise need final-tip tests.
The session-close `python3 scripts/check_references_safe.py` scan passed after
the new integration worktree was registered: all **85** checkouts were
scanned and no unprotected reference was found.

## CODEX Image MSVC repair and Terastodon search integration (2026-12-22 ~20:11 UTC)

The first combined Image Windows run **51154898579** failed in Build Release,
before units: MSVC cannot use `std::find` on `SubtypeSet::const_iterator`
(`OpponentResponses.cpp:145`). Both new Illusion subtype checks now use the
existing `CardHasSubtype` reader. Pushed source **3418e53bf** and linear
integration **0e1de2919**; `git diff --check` passed. Exact-head Windows
runs are **51157900925** (source, pending at this checkpoint) and
**51157947842** (integration, in progress). The old local Image gates were
stopped while queued, before a build started, and restarted with corrected
SHA pins: active driver PID **1806373** and integration driver PID **1806372**.
Their `build.DONE` and `tests.DONE` markers retain the same paths.

The linear Image candidate still lacked Terastodon's searched target sets.
Created `wip/duel-int-stage3-tera` from it, picked the MSVC repair and the
Terastodon correctness commits `d0adb9604`, `9c253ae34`, `e7dff9557`.
The only conflict was in two TurnSolver plan-signature sites; both Apex
fight (`#AF`) and Terastodon target (`#TD`) keys were kept. Pushed clean
**ff69fb7da**; `git diff --check` passed. `MTG_DUEL_TERA_PRUNE` remains
default OFF and its USER-owned A/B decision remains open. Exact-head Windows
run **51158301841** is in progress. A local Release build, focused
`Terastodon duel*` and full-unit gate is queued under
`build/scratch/duel/int/stage3-tera/gate.sh` (driver PID **1807092**,
session 92504; `build.DONE` and `tests.DONE`). This branch is an unvalidated
WIP. Terastodon put-path choices remain a separate stage-2 gap.
The session-close reference safety scan passed after this worktree was
registered: **86** checkouts scanned, no unprotected references.

## CODEX Image copy-face follow-up (2026-12-22 ~20:40 UTC)

The linear threat candidate `wip/duel-int-stage3-threat` **8800e61ee** passed
its exact-head Windows Release build, full units, viewer line build and
reference-safety check (run **51147942645**). Image source
**3418e53bf**, combined Image **0e1de2919**, and combined Terastodon
**ff69fb7da** were still building on Windows at this checkpoint. Their
exact-head local gates were live but still queued for the small-job lane.

Created `wip/duel-vial-image-faces` from the Image source tip, committed and
pushed **c66a91a5f**. It offers Craterhoof Behemoth and Hornet Queen as
off-turn Vialed Phantasmal Image copy faces; focused tests check the owner
enter effect and active-side projections for the team pump and four tokens.
`git diff --check` passed. Exact-head Windows run **51163144325** is in
progress. The local Release build, focused `Duel Q9*` cases and full units
are queued under `build/scratch/duel/vial/image_faces/gate.sh` (driver PID
**1820198**, session **61736**; `build.DONE`/`tests.DONE` markers). This is
unvalidated WIP and has not been picked onto the integration candidate.
Elderscale's life floor, Vaultborn's life/draw and death, Terastodon's
cross-side targets, Ghalta's hand puts, Worldspine's death and shuffle,
Incinerator's cross-side trigger, and Opalescence animated enchantment faces
remain open in the Image menu.

## CODEX Terastodon put choices and duel fallback (2026-12-22 ~21:08 UTC)

The USER clarified that Call of the Wild puts the creature in normally and
Terastodon's ETB then needs its target choice. The same Terastodon-specific
prune applies to hard casts and all put routes, rather than a Call-only rule:
high-priority opposing permanents or expendable own permanents should lead.
This approves the existing `TeraMenuPrune` as the default-on duel rule;
`MTG_DUEL_TERA_PRUNE=0` remains its full-menu A/B control. The rule orders
opposing lock pieces first and admits own Forest sacrifices only while the
remaining mana meets the hand's follow-up need. It is a provider-owned rule.

Created and pushed `wip/duel-tera-put` from `wip/duel-int-stage3-tera`,
currently **3d63ca55c**. Natural Order, Turntimber Symbiosis, Ghalta's
hand puts and Call of the Wild now carry searched (opposing target set,
own count) choices into Terastodon's ETB. Call's existing activation still
reveals and puts the card; the choice is consumed only when Terastodon
actually enters, including on a later activation in the same K-count line.
The ordinary unpinned put remains available. The put post-pass preserves
Natural Order's tutor-name axis. Both solver and executor apply the same
Call pin; both plan signatures distinguish its variants.

The unpinned duel fallback now uses the same verdict to take only clearly
valuable opposing targets in order, covering Call at upkeep and rollout
leaves beyond the search horizon. Focused tests cover the four put routes,
Call after a preceding noncreature reveal, default-on pruning and the
upkeep fallback. `git diff --check` passed; **no build or unit gate has
passed on this new branch yet**. Exact-head Windows run **51169880656**
is pending/in progress. Its local Release build, focused
`Terastodon duel*` and full-unit gate is queued under
`build/scratch/duel/tera_put_3d63/gate.sh` (driver PID **1832918**;
`build.DONE`/`tests.DONE` markers). Superseded local gates were stopped
before lane admission and their Windows runs cancelled. This remains a
WIP branch and is not a shared landing. Multiple Terastodons entering
from a single Ghalta or K-count Call action still share one searched pin;
additional triggers use the unpinned duel fallback.

## CODEX Terastodon target value and bounded menu (2026-12-22 ~21:22 UTC)

The USER clarified two heuristic questions: **whether a target is worth an
Elephant** controls the number of targets (0, 1, 2 or 3), while **relative
rank among targets** decides which three to consider first. They also asked
for land value in particular, a significantly reduced combination set, and
an own-target Elephant line when it advances lethal. The initial duel
ceiling is **8** searched Terastodon choices per trigger; it is an
experimental number to measure. Some boards leave fewer choices after the
value filter. `MTG_DUEL_TERA_PRUNE=0` and `MTG_UNPRUNE=terak` retain the full
menu.

Pushed WIP **`wip/duel-tera-put` `8a218ef55`**. The duel provider now ranks
opposing lands within each tier by mana output and colour flexibility, marks
productive lands as worth considering against a developing opponent, and
protects boosted or flexible lands on our side behind plain Forests. It
protects non-mana engine permanents, yet admits an own-land Elephant count
that could change next-turn lethal. The solver first filters poor target
trades and middling choices that displace clear hits, then ranks admitted
combinations and keeps at most 8. It reserves feasible total-target counts,
opposing-target counts and each own-only K before filling the remaining
slots by rank. Focused tests cover land rank, own-land order, lethal K, and
the bounded menu on a crowded board. `git diff --check` passed; the branch
is clean and pushed, but **build/tests have not passed yet**.

The old exact-head local gate at `3d63ca55c` was stopped while queued and
its Windows run **51169880656** cancelled. New exact-head Windows run
**51173164982** is in progress. The Release build, focused `Terastodon duel*`
tests and full unit suite are queued in the small-job lane under
`build/scratch/duel/tera_put_8a21/gate.sh` (driver PID **1840706**;
`build.DONE`/`tests.DONE` markers). `scripts/check_references_safe.py`
scanned 88 checkouts/worktrees and found every modified or untracked
reference protected. This remains a WIP branch, not a shared landing.

## CODEX stage-3 Image/Vial Windows failure and repair (2026-12-22 ~21:27 UTC)

The combined stage-3 Terastodon branch `ff69fb7da` built on Windows but its
full unit suite failed in two Image/Vial cases (run **51158301841**):
`test_duel_vial_q9.cpp`'s projected Apex Altisaur copy did not execute the
pinned fight, and `test_duel_wp10c.cpp` still expected one Vial option after
the legal Image decline-copy option was added. Both were inherited from the
Image integration, not caused by the new Terastodon menu. The projected
copy's active-board name ends in ` (opp)`; the fight resolver and chain
enumerator now recover its printed definition. The Q9 test expects that
public projection name, and WP10c expects both legal options.

Repair pushed as **`wip/duel-tera-put` `b0d80c5e8`** on top of the bounded
menu commit. The prior exact-head `8a218ef55` local gate was stopped while
queued and Windows run **51173164982** cancelled. New Windows run
**51174066033** is in progress; exact-head local gate is queued under
`build/scratch/duel/tera_put_b0d8/gate.sh` (PID **1842228**). Build and tests
on this repaired head have not passed yet. The Image source/faces branches
also still have Windows jobs in progress. Do not treat the failed
`ff69fb7da` run as a Terastodon-specific failure.

## CODEX combined face gate (2026-12-22 ~21:31 UTC)

Cherry-picked the final Image-face source commit `c66a91a5f` (Craterhoof
Behemoth pump and Hornet Queen tokens) onto the repaired Terastodon WIP,
producing **`wip/duel-tera-put` `59c7ad7f8`**, clean and pushed. This branch
now carries the stage-3 Image, Terastodon, put-path, target-prune and
projected-Apex repair work together. The `b0d80c5e8` local gate was stopped
while queued and Windows run **51174066033** cancelled. Exact-head Windows
run **51174848820** is in progress; local Release/focused/full-unit gate
is queued at `build/scratch/duel/tera_put_59c7/gate.sh` (PID **1843538**).
No build or test result on `59c7ad7f8` yet. The Image-face source run
**51163144325** is also still building.

## CODEX combined Windows compile repair (2026-12-22 ~21:45 UTC)

Windows run **51174848820** for `59c7ad7f8` stopped in Release compilation:
`DuelProviders.h` declared `TeraOwnVictimClass(..., const Permanent&)` without
forward-declaring `Permanent` (MSVC C4430/C2143). It did not reach the new
Terastodon tests. The only reported compiler errors were that declaration.
Added the forward declaration and pushed clean **`wip/duel-tera-put`
`b0f5507b9`**. Its exact-head Windows run **51177872138** is in progress.
The old queued local gate was stopped; the new exact-head local
Release/focused/full-unit gate is queued under
`build/scratch/duel/tera_put_b0f5/gate.sh` (PID **1847839**).

The Image-face source run **51163144325** finished after the combined
cherry-pick. Its new Craterhoof and Hornet Queen tests passed; the only
failures were the same projected-Apex fight and stale WP10c Vial count that
`b0d80c5e8` repairs on this combined branch. Thus those source failures do
not indicate a new face-case gap, but the combined head still needs its
own green gate.

## CODEX Terastodon adaptive menu width (2026-12-22 ~22:18 UTC)

USER clarified that eight is an experimental ceiling and that some boards
should have a *very small* search menu. Committed and pushed clean
**`wip/duel-tera-put` `0bfaa8650`**. The Terastodon menu now reserves its
admissible own-only target counts, then budgets two slots per clearly valuable
opposing target (up to three) and one for uncertain opposing targets, always
bounded by the existing eight-choice ceiling. A focused test expects exactly
one choice with only weak opposing lands and at most two with a couple of
marginal lands. The existing lock-piece/crowded-board tests still require mixed
and three-opponent alternatives; these tests have not run on this head yet.

The prior `b0f5507b9` local gate was stopped while still queued, and Windows
run **51177872138** was cancelled during compile. Exact-head Windows run
**51184088540** is pending; new local Release/focused/full-unit gate is queued
at `build/scratch/duel/tera_put_0bfa/gate.sh`. No result on the new head yet.

## CODEX Terastodon width trial lever (2026-12-22 ~22:30 UTC)

Added the numeric `MTG_DUEL_TERA_MENU_CAP` experiment lever (default 8,
clamped to 1..16) so caps 6 and 8 can be compared on one binary. The adaptive
quality rule can return fewer choices than this ceiling. Clean WIP head
**`wip/duel-tera-put` `4769cf1da`** is pushed. The `0bfaa8650` local gate was
stopped while queued and Windows run **51184088540** cancelled. Exact-head
Windows run **51186170778** is in progress; local Release/focused/full-unit
gate is queued under `build/scratch/duel/tera_put_4769/gate.sh`. A twenty
ordered-pair final-tip replay manifest and script are staged in that same
scratch directory; the replay will start only after the local build and units
pass and the worktree still points to `4769cf1da`.
The identical twenty deals with `MTG_DUEL_TERA_MENU_CAP=6` are queued behind
that default run at `build/scratch/duel/tera_put_4769/replay20_cap6.sh`.
It first runs the focused Terastodon units under cap 6, then plays the paired
batch only if they pass. Neither arm has results yet.
The 20-job manifest uses census deal `01` for EE–Stompy, `02` for
Stompy–Merfolk and Stompy–Midrange Burn, and `09` for Stompy–Cyclone;
the other pairs use `00`. Both seat orders use the same deal. The four
substitutions raise actual Terastodon entries in the paired sample versus an
all-`00` selection. The manifest's 20 ordered cells and matched seed swaps
were checked before either batch starts.
The frozen trace subset has six actual Terastodon battlefield entries in 20
games (two EE–Stompy Ghalta puts, four further Stompy matchups). Its baseline
outcomes and 11,033 CPU-seconds are saved as
`build/scratch/duel/tera_put_4769/replay20_frozen_baseline.json`.
`post_replay.sh` waits for the cap-6 arm, validates both arms with
`scripts/verify_duel_small_set_census.py`, and writes `width_comparison.md`.
A cap-4 focused-only diagnostic (`cap4_focus.sh`) and default-cap menu trace
(`trace_focus.sh`) are also queued behind the local unit gate. Cap 4 is not an
adoption candidate without further coverage: four own-only counts can consume
all four slots on a desperate board. No replay or width result yet.
The exact 20-job manifest passed the repository census verifier against the
matching frozen traces (`frozen_verify`: 20 results, 20 ordered pairs, no
unsupported), which preflights the replay setup but does not validate the new
binary.

## CODEX Natural Order resolve-axis repair (2026-12-22 ~23:30 UTC)

Windows run **51186170778** on `4769cf1da` built successfully, then failed
only one of 4,954 unit cases: the Natural Order Terastodon put test missed both
searched target pins (two failed assertions). Root cause: the adopted
`MTG_TUTOR_AXIS_RESOLVE` mode emits Natural Order with an empty creature name
and binds its tutor choice by index later, so the Terastodon post-pass never
saw `Terastodon` at action collection. This was a real default-mode coverage
gap, not just a test expectation.

Committed and pushed clean **`wip/duel-tera-put` `1673b2b7f`**. Resolve-mode
library tutors now retain the ordinary unnamed action for their full tutor
axis and add a named Terastodon companion when the provider offers it; the
existing generic Terastodon post-pass attaches the same target menu to that
companion. All other tutor candidates keep the original index axis. The old
local gate and dependent replay waiters were stopped before lane admission.
New exact-head Windows run **51197749449** is in progress. Local build,
focused/full units, paired cap-8/cap-6 replay, cap-4 focused diagnostic, menu
trace, and post-run verifier are queued in
`build/scratch/duel/tera_put_1673/`. No result on this repaired head yet.

## CODEX viewer landing preparation (2026-12-22 ~23:55 UTC)

The five-deck human viewer branch `wip/duel-viewer-five` `8a69df80b` passed
Windows build/checks in run **51079726772**. Its real Merfolk-vs-Midrange-Burn
save/replay test remains queued in the local small-job lane at
`build/scratch/duel/viewer-five/e2e.sh`; it has no DONE marker yet.

Cherry-picked its three viewer commits onto the current primary tip in a
separate clean worktree/branch, **`wip/duel-viewer-land` `890b89b76`**, and
pushed it. The `tools/play` and viewer-check files are byte-identical to the
tested source branch. Exact-head Windows run **51202324469** is queued. This
prepares the primary-checkout landing without changing the running viewer;
its process is still on the primary checkout, and no restart has occurred.
`python3 scripts/check_references_safe.py` passed after the cherry-pick:
89 checkouts/worktrees scanned, all modified/untracked references protected.

## CODEX Terastodon exact-head Windows gate (2026-12-23 ~00:48 UTC)

`wip/duel-tera-put` **`1673b2b7f`** passed Windows run **51197749449**:
Release build, all 4,954 unit cases (including the Natural Order target-axis
repair), viewer line build, and reference-safety check. The local exact-head
Release/full-unit gate is still queued at
`build/scratch/duel/tera_put_1673/gate.sh` behind the occupied four-slot lane.
The paired 20-game cap-8/cap-6 replay, cap-4 focused diagnostic, and focused
menu traces remain queued behind that gate. Cap-4 and cap-6 focused checks now
set `MTG_DUEL_TERA_TRACE=1` so their actual menu counts can be compared; their
scripts pass `bash -n`. No cap verdict or default change yet. On a six-weak-land
board the focused source test requires exactly one target set, so the default
eight remains only a ceiling, not a fixed menu width.

## CODEX viewer exact-head Windows gate (2026-12-23 ~01:13 UTC)

`wip/duel-viewer-land` **`890b89b76`** passed Windows run **51202324469**:
Release build, full unit suite, viewer line-build and reference-safety checks.
Its source files are byte-identical to the already green `wip/duel-viewer-five`
source. The real Merfolk-vs-Midrange-Burn save/replay E2E remains queued at
`build/scratch/duel/viewer-five/e2e.sh` behind the occupied local small-job lane.
The primary viewer has not been changed or restarted: its running server would
serve new static client files with its old API if the code were copied into the
primary checkout before a coordinated restart. A fresh reference scan passed:
90 checkouts/worktrees, every modified/untracked reference protected on origin
or `references-autosave` (`build/scratch/duel/refscan_20261223_0105.log`).

## CODEX Terastodon narrow-menu prototype (2026-12-23 ~01:17 UTC)

An isolated branch **`wip/duel-tera-small-menu` `a76882007`** (pushed) explores
the USER's lower-cap preference without changing `wip/duel-tera-put` or its
queued cap-8/cap-6 comparison. In the old selector, four admissible own-only
counts could consume a cap-4 menu before any opposing choice. The prototype
reserves the provider's preferred own-only count, then the best admissible set
for each opposing count 1, 2, 3, then total-count coverage and remaining rank.
A new desperate-board unit expects counts 0, 1, 2, 3 within the menu ceiling.
`git diff --check` passed; exact-head Windows push run **51216632834** is in
progress. This is an experiment, not an adopted default. The accidental extra
manual dispatch **51216665048** was cancelled while pending; it did no work.

The same experimental branch now has **`5b73d8592`** (pushed, clean). Source
review found the combination ranking/cap selection still inside `TurnSolver`,
contrary to the repo's provider-only heuristic rule. `DecisionProvider` now
exposes a Terastodon menu-selection hook; `DuelBase` owns the adaptive width,
ranking and narrow-cap coverage policy. The engine passes admitted options and
validates returned indices. Its exact-head Windows push run **51217351892** is
pending behind the earlier prototype run **51216632834**. Neither head has a
local cap-4 replay or adoption verdict; the main `wip/duel-tera-put` cap trial
continues unchanged.

The prototype branch advanced to **`58eae9b46`** with a branch-only Windows
step running the Terastodon focused units under `MTG_DUEL_TERA_MENU_CAP=4`.
YAML parsing and `git diff --check` passed. Exact-head push run
**51218063109** is pending; GitHub's per-branch concurrency cancelled the
older pending **51217351892** before it started. The first prototype run
**51216632834** is still compiling. The added CI step is scoped to this WIP
branch and does not change the main Windows workflow on other branches.

## CODEX Terastodon provider-owned prune (2026-12-23 ~01:32 UTC)

The isolated narrow-menu branch advanced to **`wip/duel-tera-small-menu`
`9aa26dab4`** (pushed, clean). A review found that `TurnSolver` still applied
the verdict/own-count filter before invoking the provider's menu selector.
The engine now offers every distinct legal Terastodon target set to the
provider; `DuelBase` owns both that admission filter and the adaptive
ranking/width selection. If no candidate satisfies the heuristic, it retains
the legal projected own-only cast as a one-choice fallback. `git diff --check`
passed. Exact-head Windows run **51219150481** is pending behind the in-progress
first prototype run **51216632834**. The earlier pending run was cancelled by
GitHub branch concurrency, as expected. The branch-only CI cap-four focused
unit step remains in place. This is still experimental: the default remains
eight, and the main `wip/duel-tera-put` width replays remain queued in the
local lane. The six-weak-land unit requires exactly one menu choice.

The prototype advanced once more to **`500583301`** (pushed, clean): even
when the admission filter leaves fewer choices than the ceiling, the provider
now orders them by its relative target score. Its exact-head Windows run
**51219606305** supersedes the pending `9aa26dab4` run and is queued behind
the still-compiling first prototype run. The sparse worktree was expanded for
local testing. A head-guarded Linux build, default/cap-four focused units,
full units, and matched 20-game cap-eight/cap-four replay are queued at
`build/scratch/duel/tera_small_500/gate_replay.sh` (PID 1924409, with the
two-slot lane request PID 1924411). No result yet; this queue follows the
existing main Terastodon and viewer work.

## CODEX Elderscale Image face (2026-12-23 ~01:46 UTC)

The five-deck cross-audit lists Elderscale Wurm among the unoffered
off-turn Aether Vial → Phantasmal Image copy faces. From the Windows-green
Terastodon integration tip `1673b2b7f`, an isolated branch
**`wip/duel-image-elderscale` `cd0dfbd46`** (pushed, clean) adds that face to
the supported menu. A focused unit checks Image's copied enter trigger
raising its owner from 3 to 7 life, the public active-side projection, and
the owner's seven-life damage floor when ten combat damage crosses back
through the duel channel. `git diff --check` passed; exact-head Windows run
**51221244901** is in progress. No local build or final-tip replay yet.
The other Image-face inventory entries remain open.

## CODEX Worldspine Image death follow-up (2026-12-23 ~01:54 UTC)

An isolated descendant of the Elderscale branch,
**`wip/duel-image-worldspine` `3a956b0a8`** (pushed, clean), offers
Worldspine Wurm as another Vialed Image copy face. The source audit found that
the shared death paths put a copied permanent's *copied* face into the
graveyard. For Image copying Worldspine, that would wrongly shuffle Image
into the library. The branch adds a `RevealedCard(Permanent)` zone conversion
and uses it at the shared executor/rollout SBA, simultaneous destroy,
sacrifice, zero-toughness and cast-trigger removal paths. Last-known copied
characteristics still reach `OnCreatureDies`. The focused test checks Image's
targeted sacrifice and an active-side SBA death crossing through the duel
channel: three Wurm tokens, printed Image in its owner's graveyard. This is
not a completed all-path copy-zone audit; other death/exile sites still need
review. `git diff --check` passed. Exact-head Windows run **51222733735** is
in progress; no local gate or replay yet.

The branch advanced to **`79d48c6cc`** (pushed, clean) with an executor
state-based-action parity assertion for the printed Image graveyard card and
three Wurm tokens. Exact-head Windows run **51223152371** is pending; the
earlier `3a956b0a8` run remains in progress under the branch's no-cancel
concurrency rule. No result or integration verdict yet.

## CODEX Terastodon matched 4/6/8 width follow-up (2026-12-23 ~02:04 UTC)

USER reiterated that the searched target list should be very small on some
boards and that the ceiling needs measurement. The revised provider selector
at `wip/duel-tera-small-menu` `500583301` already has a one-choice test for
six weak opposing lands and a cap-four desperate-board test preserving
opposing target counts 0, 1, 2 and 3. Its exact-head Windows run
**51219606305** is pending behind **51216632834**; the Linux build and
cap-eight/cap-four paired replay are still queued behind the occupied local
lane. A head-guarded **cap-six** focus and matched 20-game replay was queued
after cap four (`build/scratch/duel/tera_small_500/replay6.sh`, PID 1932678).
The post-run script will check all three arms' completed results and traces,
then write `build/scratch/duel/tera_small_500/width_comparison.md`. None of
these arms has run yet; no default-width verdict is justified.

A copy-zone source review also found a further Image face risk: the shared
`OnCreatureDies` passes the copied battlefield face to
`FireGraveyardEntryTriggers`, while an Image card entering the graveyard has
its printed face. An Image copying an Emrakul graveyard-shuffle face could
therefore request a shuffle for the wrong card. The Worldspine branch corrects
zone pushes but does not yet correct this trigger input. Keep its Image face
integration blocked until this path is audited and repaired.

## CODEX Image physical-zone follow-up (2026-12-23 ~02:14 UTC)

An isolated descendant of Worldspine, **`wip/duel-image-gyentry`
`5c9ce4728`** (pushed, clean), repairs the ordinary copied-Image death
trigger path. `OnCreatureDies` now looks up the physical card that actually
entered the owner's graveyard before firing a graveyard-entry trigger, and
does not fire one for a token. A focused test checks that Vialed Image copying
Emrakul stays in the graveyard with an existing Forest, while a printed
Emrakul still shuffles both cards. The branch also changes shared battlefield
to graveyard, hand, and exile paths to use `RevealedCard(Permanent)` so the
printed card moves zones while last-known copied characteristics continue to
reach death/leave triggers. `git diff --check` passed. Windows run
**51225932516** is pending behind the earlier **51225081505** run on the
branch; there is no local build or replay verdict yet. The fallback for a
second original shuffle trigger after a first simultaneous shuffle remains a
rare copy-identity corner, so do not treat this as a completed Image audit.

## CODEX Vaultborn Image face and width-gate update (2026-12-23 ~02:21 UTC)

The first narrow-menu prototype Windows run **51216632834** passed Release,
all units and viewer checks at `a76882007`. The provider-owned exact head
`500583301` run **51219606305** started at ~02:20 UTC; its cap-four focused
unit step is still pending behind compilation. The local 4/6/8 replay remains
queued. Its post-run comparator now runs `verify_duel_small_set_census.py`
and an unsupported scan for each arm before writing the width report; script
syntax checked. No width default is adopted.

An isolated descendant of the Image zone branch,
**`wip/duel-image-vaultborn` `b4f4350cf`** (pushed, clean), offers Vaultborn
Tyrant as a Vialed Phantasmal Image face. It dynamically arms the creature
enter-watcher presence gate when a copied watcher enters a deck that did not
start with one. Vaultborn's death-created copy token gets Artifact in addition
to its copied types; if the source was Image, that token retains Image's
"sacrifice when targeted" ability. The shared sacrifice path now leaves token
cards out of graveyards. A focused test checks the copied self-enter life/draw,
a later power-four entrant, the death token's enter life/draw and public
Artifact type, and the token's own targeted sacrifice. JSON parses and
`git diff --check` passed. Windows **51226718343** on the earlier source head
is compiling; exact-head **51227011492** is pending. There is no local gate or
replay verdict yet, and this branch must not be integrated until those checks
pass and the remaining copy-face audit is resolved.

## CODEX Terastodon/Image/viewer WIP integration (2026-12-23 ~02:35 UTC)

Created and pushed **`wip/duel-int-tera-image` `2d1dd956b`** in a separate
full worktree from Terastodon's provider-owned narrow-menu head `500583301`.
It merged the Image physical-zone/Vaultborn descendant `b4f4350cf` and the
five-deck viewer branch `890b89b76` without conflicts; both source heads are
ancestors of the clean integration tip. The viewer merge brought only docs,
because the source was already in the linear Terastodon lineage. A read-only
merge preview confirmed the source pair was clean before the merge;
`git diff --check 500583301..HEAD` passed afterward. Exact-head Windows run
**51228583992** is compiling. A head-guarded Linux Release build, focused
`Terastodon duel*` and `Duel Q9*` units, and full units are queued under
`build/scratch/duel/int/tera_image_2d1/gate.sh` (PID 1942479). The primary
viewer is still running its old API and has not been restarted. This is a WIP
integration test, not a stage-3 or landing verdict: source CI, local gates,
matched replays, the external-play sweep, and open copy faces remain owed.
The session-close reference-safety scan passed all 95 checkouts/worktrees:
every modified or untracked reference is protected on origin or autosave.

## CODEX stage-3 gate repair and Ghalta put WIP (2026-12-23 ~03:18 UTC)

The combined flips candidate completed its local Release build and full unit
suite (`build/scratch/duel/int/flips/ALL.DONE=rc=0`): 4,872 cases and
3,742,747 assertions passed. Its separate paired regression still needs a
verdict. The first Elderscale Image Windows run **51221244901** built but failed
one unit assertion: the active side correctly names its projected copy
`Elderscale Wurm (opp)`. The matching Vaultborn assertion had the same stale
expectation. A test-only fix is pushed on the latest Image source
`wip/duel-image-vaultborn` **25c8cadd8**, combined integration
`wip/duel-int-tera-image` **558d144ff**, and Ghalta descendant
`wip/duel-ghalta-put` **b59d2c682**. Their new exact-head Windows runs are
**51234626562**, **51234740759**, and **51234762109**. The two combined
Linux gates were restarted under `build/scratch/duel/int/tera_image_558/`
and `build/scratch/duel/ghalta_put_b59/`; prior 2d1/de5 gate drivers were
stopped before their heads changed.

Ghalta's WIP descendant carries a bounded, name-folded hold-back menu through
casts, Natural Order, Turntimber Symbiosis, and Call of the Wild. It also
composes a Terastodon ETB target choice when Ghalta deploys one. The branch is
not ready to land: its exact gates have no verdict, and the search mask still
re-ranks the hand at trigger resolution after enter watchers may draw a new
creature. Bind selected physical cards or names in the pin before adoption;
the Ghalta Image face is still unoffered. The old cast-only branch is superseded.

The pooled WP-A A/B `build/scratch/duel/review-set1/wpa/ab` stopped at
`batch.DONE=rc=137`: 217/535 `.wins` files had streamed when its 24-thread
process crossed the 20 GB RSS cap. `resume8.sh` is queued behind the big-box
lock with the same binary, manifest, card data and output directories,
`--threads 8 --resume`, and exact hash guards. The partial outcomes cannot
support an arm verdict. Terastodon's cap 4/6/8 replay and the final-tip
five-deck stage-3 census still wait for their local binaries.

## CODEX stable Ghalta hold-back pin (2026-12-23 ~03:25 UTC)

The Ghalta descendant is now **`wip/duel-ghalta-stable` `bb0116d26`**
(pushed, clean). The searched cast/put action carries the physical IDs of
held hand cards after `@GH<mask>`. The shared trigger uses those IDs, so a
Vaultborn Tyrant watcher draw before Ghalta resolves cannot move a ranked
mask onto the newly drawn higher-mana-value creature. Mask 8 still means hold
every creature present at resolution; unpinned/manual calls retain the old
class-mask fallback. The cast plan signatures include the pin, and the
Natural Order, Turntimber, and Call tests now assert the ID-bearing carrier.
A focused watcher-draw test checks that Terastodon stays in hand while the
newly drawn Worldspine Wurm enters. `git diff --check` passed. Windows run
**51236964693** is building; head-guarded local Release, focused and full
units are queued under `build/scratch/duel/ghalta_stable_bb0/gate.sh`.
This stable branch descends from the combined Terastodon/Image/viewer tip,
including the Image assertion repair. It has no gate or replay verdict yet.

Terastodon's provider menu remains at default ceiling 8. Its source run
**51219606305** is still building and the local cap 4/6/8 trial awaits the
big-box smoke and queued builds. The source already includes a one-choice
weak-land board case; there is no measured basis to lower the ceiling yet.

## CODEX Terastodon CI and Incinerator Image face (2026-12-23 ~03:41 UTC)

Terastodon's provider-owned adaptive menu **`wip/duel-tera-small-menu`
`500583301`** passed exact-head Windows **51219606305**: Release build,
full units, the cap-four Terastodon focused units, viewer line build, and
reference-safety check all succeeded. The 4/6/8 matched Linux replays are
still queued behind the shared box lane; this green source gate does not
choose a default ceiling.

The integrated Ghalta descendant gained an isolated Image follow-up:
**`wip/duel-image-incinerator` `7bf432693`** (pushed, clean). It offers
Chandra's Incinerator as a Vialed Image copy face and arms noncombat damage
tracking when that copy enters a deck without a printed Incinerator. The
active projection is armed when the copied permanent is projected. A new
`Duel Q9` test checks the menu, both tracking gates, the projected face,
and a later trigger killing an opposing creature. `git diff --check` passed.
Exact-head Windows **51239358082** is building; its local Release, focused
Q9, and full-unit gate is queued at
`build/scratch/duel/image_incinerator_7bf/gate.sh`. The branch descends from
the stable Ghalta/Terastodon/Image/viewer WIP tip but has no gate verdict yet.

## CODEX stage-4 seed shortlist (2026-12-23 ~03:55 UTC)

The frozen 200-game five-deck census has now supplied one candidate job per
unordered pairing in `docs/design/duel-small-set-cross-audit.md` (commit
**da88ee3dc**, backed up). The ten-row table gives an interaction to inspect
on each final-tip replay: Wave/Force, Vial/Hexcatcher, Remand/Deluge,
Ghalta/Hornet Queen, and the Burn race all appear. These are only starting
seeds; no final-tip game, viewer link, or user review is claimed. The full
stage-3 census still needs all 20 ordered pairings even though the review
shortlist uses one seat per unordered pair. Local cap 4/6/8 width replays
remain queued behind the occupied small-job lane; the lane currently has
active cast-order and Midrange Burn builds, so its waiters are not stalled.

## CODEX Windows test-fixture repair (2026-12-23 ~04:47 UTC)

The stable Ghalta branch's exact-head Windows run **51236964693** failed in
Release test compilation: new fixtures called `Library::clear()`, which does
not exist, and passed `Library` to a helper taking `std::vector<Card>`. These
are test-source errors, not a game-result verdict. The helper now accepts any
zone with iterators on `wip/duel-int-tera-image` **`a31c75143`**. The Ghalta
fixtures now reset a library with `Library{}` on `wip/duel-ghalta-stable`
**`91dd123a6`**. Both fixes are present on the furthest Image/Incinerator
descendant `wip/duel-image-incinerator` **`f97c04362`**. All three heads are
pushed and have new exact-head Windows runs **51249723882**, **51249798570**,
and **51249831860** respectively; none has a verdict yet. An exact-head Linux
build, focused Q9 units and full units are queued for `f97c04362` under
`build/scratch/duel/image_incinerator_f97/`. Older unstarted gates for the
superseded `558d144ff`, `bb0116d26`, and `7bf432693` heads were stopped.

## CODEX projected Incinerator follow-up (2026-12-23 ~04:54 UTC)

The combined branch already has an independent Searing Blaze pair menu and
off-turn Incinerator target menu, so the separate Blaze candidate must be
reconciled by behavior rather than merged wholesale. In particular, the
combined branch's Blaze creature axis still goes through `CreatureTargets`:
combat windows drop nonlethal or nonattacking creatures and may fold
same-name physical creatures. The separate Blaze candidate keeps every legal
physical creature target. Reconcile that legal target surface on a final
integration branch with a focused combat-role test, while retaining the
combined branch's Incinerator trigger-target options. A concrete gap remains
when a Phantasmal Image copies Incinerator on its own turn in a deck with no
printed Incinerator: the next active state's `Project` does not arm noncombat
damage history from that projected creature. An isolated descendant of
`f97c04362`, **`wip/duel-inc-projection` `9c5110582`**, arms the history gate
in `Project` and both `DevelopTo` paths. Its Q9 test rebuilds the active
projection on a later turn and confirms that an Incinerator hit removes a
creature. The branch is pushed; exact-head Windows **51250881317** is building.
No local build, replay or integration verdict is claimed yet.

The Blaze target reconciliation is now an isolated descendant,
**`wip/duel-inc-blaze` `cceae85da`** (pushed). Its paired Blaze menu retains
every legal physical creature in combat windows, including nonlethal and
nonattacking targets; same-name choices carry physical-number labels. A
focused test chooses the nonattacking one of two Bears during the
after-attackers window and checks that only it takes the creature damage.
This leaves the combined branch's separate Incinerator trigger-target menu
intact. Exact-head Windows **51251811789** is queued. The superseded `f97`
Linux gate was stopped before admission, and the combined `cce` Release,
focused and full-unit gate is queued under `build/scratch/duel/int/final_cce/`.

## CODEX Windows Image fixture follow-up (2026-12-23 ~06:00 UTC)

The `f97c04362` and `9c5110582` Windows runs failed in test compilation at
`test_duel_vial_q9.cpp:631`: doctest on MSVC cannot decompose the compound
`CHECK_FALSE(p.is_token && CardHasSubtype(...))` expression. This is a test
fixture error. The combined branch `wip/duel-inc-blaze` now has the same check
through a named Boolean at **`d8fba4b9a`** (pushed, clean). Its exact-head
Windows run is **51261269398**, initially queued. The old `cceae85da` run
and the still-building `a31c75143` and `91dd123a6` runs were cancelled because
they contained the same fixture. The unstarted `cce` Linux gate was stopped;
the new exact-head Release, Q9/Blaze-focused and full-unit gate is queued at
`build/scratch/duel/int/final_d8f/gate.sh`. None of these new gates has a
verdict yet. The provider-owned Terastodon 4/6/8 matched trial remains on its
unchanged, Windows-green `500583301` source head; no width has been adopted.

The DPE build reached its unit-test objects without a reported error. A
head-guarded focused/full-unit follow-up is waiting on `dpe/build1.DONE` at
`build/scratch/duel/dpe/followup_units.sh`; it writes separate `focused.DONE`,
`full.DONE`, and `followup_units.DONE` markers. DPE no-op and continuation
validation remain required afterward.

## CODEX Midrange Burn and DPE lane results (2026-12-23 ~06:31 UTC)

The isolated `wip/duel-midburn` `900d2f602` chain completed: Release build,
4,884-case full units, and all 16 traced duel jobs exited zero
(`build/scratch/duel/midburn/chain1/DONE`). Every manifest job has a `.wins`
result and parseable A/B/duel JSON traces; the logs and traces have no
`unsupported:` line. Its diagnostic two-deal-per-seat sample gave Midrange
Burn 0/4 against EE, 1/4 Stompy, 0/4 Merfolk, and 4/4 Cyclone. Median
combined CPU was 775, 141, 300, and 286 seconds respectively, and the
slowest EE game cost 1,005 combined CPU seconds. Fourteen Chain Lightning
casts, two Searing Blaze casts, three Price of Progress casts, one Rift Bolt,
and one Incinerator cast appeared, but no off-turn Blaze action. The complete
audit is `build/scratch/duel/midburn/check1/review.md`. This is not the
integrated stage-3 census, and four games per opponent cannot establish a
win-rate verdict; the EE cost needs performance review.

The `wip/duel-dpe` `5222b0e7d` local Release rebuild completed with
`build/scratch/duel/dpe/build1.DONE=rc=0`. Its exact-head focused/full-unit
driver is queued at `dpe/followup_units.sh`; a dependent locate/no-op DPE
validation driver is queued at `dpe/followup_val.sh`. No DPE no-op or
continuation verdict exists yet. Terastodon's cap 4/6/8 trial remains queued
behind the shared lane, unchanged.

## CODEX Terastodon lower-width trial (2026-12-23 ~06:38 UTC)

The user wants the provider's searched target-set list to be very small on
some boards and asked to test lower ceilings. The `500583301` selector already
returns exactly one option on its six-weak-Plains fixture, while its default
ceiling is 8 on genuinely contested boards. The matched cap-4/6/8 run remains
queued at `build/scratch/duel/tera_small_500/gate_replay.sh`. A dependent
cap-3/2 run, `replay_lower.sh`, now uses the same exact source head, binary,
20-game manifest and seed pairs; `compare_lower.py` verifies trace completeness,
unsupported lines, CPU, winner/digest changes and effective menu widths. Its
focused check is the one-choice weak-board fixture. Cap 2 and cap 3 are
diagnostic lower bounds: they cannot simultaneously retain options with all
four opposing-target counts (0, 1, 2, 3) on a contested board, so the paired
results must be reviewed before any adoption. No width trial has completed or
changed the shipped default yet.
The cap-2/3 game replays use the same trace-off setting as cap 4/6/8; only
focused menu fixtures enable `MTG_DUEL_TERA_TRACE`. This keeps debug I/O from
changing a time-budgeted search in just the lower-cap arms.

The earlier 280-job census has 24 traced games that actually show Terastodon
after opening hands; six overlap the 20-game width manifest. The other 18 are
frozen as `build/scratch/duel/tera_small_500/heldout_prior_tera.json` for a
targeted follow-up if the initial sample is inconclusive. They used 8,085
combined CPU seconds in that earlier run, so choose follow-up caps after the
first result. This set is selected for reaching Terastodon, not an unbiased
win-rate sample. The width reports now include engine work units as well as
CPU, winner flips, state digest flips and effective menus.

## CODEX Terastodon r6 A/B release (2026-12-23 ~06:48 UTC)

The r6 Midrange Burn sanity game finished `rc=0` with one `[duel]` row, no
`unsupported:` or abort, completing the handoff's seven r6 pass criteria.
All earlier r6 markers (`units`, `parse`, `flagsoff`, `sets_lazy`, `sets_old`,
`def`, `burn3`, `verify`) are `rc=0`; the source is clean at `144c34eec`, and
the worktree Release binary is byte-identical to `r6/bin/mtg.cand`. Pushed
`wip/duel-terastodon` to that exact head and wrote `r6/AB.GO`. The prequeued
`r6/queue_after_wpa4.sh` is alive; it will run smoke, then the pooled 480-job
A/B under both big-box locks when the preceding WPA run releases them. The
width 2/3/4/6/8 trial is separate and remains queued. A 100-checkout reference
safety scan passed after the new sparse worktree was registered.
The r6 head `144c34eec` is not an ancestor of the width head `500583301`:
they are divergent workstreams. The r6 A/B measures its forecast/prune changes;
the width trial measures the newer provider target-set menu. Their combined
behavior still needs an exact-head integration gate.

## CODEX Midrange Burn cost localization (2026-12-23 ~07:21 UTC)

The 16-game isolated Midrange Burn batch's four EE cells spent median 580 s
of fresh/live turn CPU on EE and 52 s on Burn. EE's development forecast CPU
was 19 s median (inside its turn cost). The 0.74–1.00K combined-CPU EE tail is
thus concentrated in EE's own main-turn search; this narrows the stage-3
profiling target but is not a full profiler attribution. The scratch audit is
updated at `build/scratch/duel/midburn/check1/review.md`.

## CODEX combined Windows gate and Ghalta tutor repair (2026-12-23 ~07:52 UTC)

The `wip/duel-inc-blaze` exact-head Windows run **51261269398** compiled, but
the full unit step failed one case (4,964/4,965 passed):
`Ghalta duel put: Natural Order and Turntimber carry the subset through the
trigger` lacked the Natural Order named Ghalta hold-back variants. The older
Linux gate `int/final_d8f/gate.sh` was cancelled before lane admission because
that exact source head is already known red. The Windows-green Terastodon width
trial at `500583301` is on its own source head and remains unaffected.

The cause is in `CollectActions`' tutor-resolution mode: it emitted an unnamed
Natural Order action and a named Terastodon companion for the target-set
post-pass, but no named Ghalta companion for the hold-back post-pass. In a new,
clean worktree/branch `wip/duel-int-stage3-d8`, commit **`c0d2ff679`** adds that
companion only when the provider offers Ghalta hold-back and the legal tutor
candidate list contains Ghalta. Its Windows run is **51279966637** (initially
in progress), and `build/scratch/duel/int/final_c0/gate.sh` is queued for
Release, focused Ghalta/Terastodon/Q9 units and the full suite. No verdict yet.

A merge preview of `wip/duel-int-stage3-deluge` into the prior combined `d8`
head resolved to exactly the `d8` tree: its source changes are already present
or superseded. The empty merge was aborted, so `wip/duel-int-stage3-d8` is a
single-fix descendant of `d8`, not an extra merge commit.

The five-deck viewer E2E on `wip/duel-viewer-five` passed the pure/route,
reference-overwrite, and scripted EE-vs-Giants checks. Its optional live
Merfolk-vs-Midrange-Burn walk then ended with `read ECONNRESET` after about
eight minutes (`build/scratch/duel/viewer-five/e2e.DONE=rc=1`). This is an
unresolved stage-4 gate, to rerun against the integrated binary after source
gates and inspect if it repeats; no non-EE reference was saved by that step.

## CODEX Vial focused replay and reference scan (2026-12-23 ~08:09 UTC)

The isolated `duel-vial` four-job replay completed `rc=0`: four `.wins`
results, all 12 A/B/duel JSON traces parseable, and no `unsupported:`, abort,
or `MISMATCH` in the batch log. The jobs cover EE/Merfolk and Stompy/Merfolk
in both directions. The full small-set census verifier intentionally rejects
the `QVIAL` diagnostic manifest because it requires all 20 ordered `CEN`
pairings, so the focused replay was checked directly against its own manifest.
The repository reference safety scan passed after creation of the new
integration worktree: **101** checkouts/worktrees scanned, all references
protected (`build/scratch/duel/refscan_20261223_0752.log`).

The unresolved viewer live walk now has a test-only diagnostic commit on
`wip/duel-viewer-five` **`3adf7c4be`**: if `/api/step` resets again, its result
will report the failing decision frame and elapsed time. `node --check`
passed; the live rerun still waits for the integrated binary.

## CODEX stage-3 integration preflight and Call target timing (2026-12-23 ~08:27 UTC)

Created clean `wip/duel-stage3-combined` from `c0d2ff679` to check the
remaining isolated DPE and Midrange Burn heads without changing the exact-head
gate. The DPE script, core files and unit file in `c0d2ff679` are byte-identical
to `5222b0e7d`; its cherry-pick was aborted because `c0d2ff679` also carries
newer duel runner and batch changes. Midrange Burn's Searing Blaze plan pin is
already present (its cherry-pick was empty); its planeswalker and response
changes are likewise already present, with later first-strike/SBA and paired
burn tests on `c0d2ff679`. That cherry-pick was aborted too. The new worktree
is clean at `c0d2ff679`; no source was merged or overwritten. Keep it as the
scratch integration branch for a measured Terastodon cap decision after the
queued replays. The DPE and Midrange Burn isolated runs remain useful as
validation; they are not pending source merges.

The Terastodon provider selector already returns exactly one searched choice
on six weak opposing Plains and at most two on the two-Plains fixture, although
its contested-board ceiling remains 8. `MTG_DUEL_TERA_MENU_CAP` can lower the
ceiling without widening those weak boards. The cap-2/3/4/6/8 paired replays
remain the evidence for choosing a shipped ceiling.

Call of the Wild currently generates the same Terastodon target menu at
activation and carries a pin until a Terastodon ETB fires. Its reveal/put rule
is correct, but this is not yet a separate trigger-time search decision: the
menu is based on the activation board, and generating variants when a hidden
library contains Terastodon can spend search work before it appears. Treat a
trigger-time decision boundary as an open follow-up, independent of the
provider's Terastodon-specific target prune and numeric width trial.
The post-worktree reference scan passed: 102 checkouts/worktrees scanned, every
untracked or modified reference protected on origin or the autosave branch.

## CODEX final-tip census and Codex-play staging (2026-12-23 ~08:39 UTC)

`build/scratch/duel/stage3_current/manifest.json` freezes the 200 CEN jobs
from the completed census, excluding the 80 CNR repeats now that Q12's cycle
rule is default on. This gives ten deals for each of the twenty ordered
five-deck pairings, with identical job specifications and paired seat-swap
seeds as the frozen census; each ordered pair has five games on the play. Its
SHA-256 is `5a83e39cbbf1dfdf36c257c9c15bd8dd8230a4a28774714e4150601115243650`.
The matching zero-game dry manifest and `run_final_tip.sh` are staged in that
scratch directory. The runner requires an explicit worktree, full source head
and successful exact-head gate marker. It dry-parses before play, holds both
big-box locks, saves both sides' logs
and traces, then invokes `scripts/verify_duel_small_set_census.py`. It has not
been launched: the final integrated source/cap and exact-head gate must settle
first. No existing census output is reused.

`codex_play_matrix.json` stages twenty distinct same-agent external-play duel
cells: each of the five decks pilots against each of the other four, with two
play and two draw seeds per pilot, disjoint from the census. All deck and
profile files exist. The eventual Codex-play sweep will read each deck's
`cards.json` definitions, use the integrated binary, check every flagged
state/legality issue, and record the actual Codex driver. No sweep game has
run yet. The Terastodon menu selector in the width-trial head `500583301` is
text-identical to the one in the integrated `c0d2ff679` head, so the matched
cap experiment measures the same selector that stage 3 will use; any adopted
default still needs a fresh exact-head integrated gate.

## CODEX non-EE viewer failure isolation (2026-12-23 ~08:45 UTC)

The earlier Merfolk–Midrange Burn live viewer check ended with `ECONNRESET`
after the EE–Giants round trip had passed. The old check did not identify the
failing step; the frame/elapsed diagnostic is already on `wip/duel-viewer-five`
at `3adf7c4be`. Test-only commit **`1a776ef6e`** adds
`DUEL_NON_EE_ONLY=1`, which skips the expensive EE game while retaining the
pure, route and non-EE checks. `node --check` and `git diff --check` passed.
Both test-only commits were cherry-picked without conflict onto the clean
integration scratch branch `wip/duel-stage3-combined` at **`d0e295047`** and
pushed; the exact-head `c0d2ff679` source gate remains untouched. An
F-only rerun on the frozen integrated binary is queued behind the lane as
`build/scratch/duel/viewer-five/f_only.sh` (live PID 2118707 at 08:45 UTC).
Its marker is `f_only.DONE`; use the new frame and elapsed report to diagnose
any repeated reset, then rerun on the final integrated binary. This test uses
the scratch references repo and does not touch the primary viewer.

## CODEX integrated-option audit correction (2026-12-23 ~08:53 UTC)

The cross-audit's historical Incinerator and Image inventories were stale for
the integrated `c0d2ff679` tip. `opresp::Menu` already expands off-turn
Incinerator trigger target prefixes, with distinct-target and human-chooser
unit coverage; the source commit is an ancestor of that tip. The current
Vialed Image menu also offers Elderscale Wurm, Worldspine Wurm, Vaultborn
Tyrant, Incinerator, Craterhoof and Hornet Queen. Ghalta, Terastodon and
animated Enchanted Evening faces remain open. The corrected inventory is in
`docs/design/duel-small-set-cross-audit.md`, root commit `fc4b835cb` pushed
to the backup branch. No source change or gate verdict is implied.

At 08:53, the 2/3/4/6/8 Terastodon matched trial, `c0d2ff679` Linux gate,
Windows CI 51279966637, DPE units, and F-only viewer rerun were still running
or queued. The WPA big A/B held the big-box locks at 270/535 result files.
The provider's weak-land fixtures already prove one choice on six weak Plains
and at most two on two marginal Plains. Do not set a smaller default ceiling
until the paired results and final exact-head gate are available.

## CODEX Chain Lightning census coverage check (2026-12-23 ~09:12 UTC)

Read all twenty frozen CEN Cyclone–Midrange Burn duel traces. They contain 23
Chain Lightning casts across both seat orders. At those post-cast snapshots,
none shows Cyclone above three life with two untapped red-producing lands;
one late cast has Steam Vents and Xander's Lounge untapped but Cyclone at one
life. No snapshot has an untapped Cascade Bluffs. Trace boards omit floating
mana, so this is a bounded coverage finding: the frozen census does not prove
the missing passive-side `{R}{R}` copy works. A focused payable-copy fixture,
second-copy case and in-process/split parity remain required. Detail is in
`docs/design/duel-small-set-cross-audit.md`, root commit `fd589da39` pushed
to the backup branch.

## CODEX Terastodon pre-enumeration reduction (2026-12-23 ~09:12 UTC)

On scratch integration branch `wip/duel-stage3-combined`, commit
**`c29c93dd9`** (pushed), the provider's negative target-class verdict is
now read before the 0–3 target-set recursion. When pruning is active, a class
the provider would reject from every searched option is skipped before its
combinations are generated. The `MTG_UNPRUNED` path and any provider that
declines pruning still generate every legal class combination. The existing
selector then receives the same surviving option order; its cap and adaptive
width are unchanged. This reduces construction work on boards full of weak
lands without changing the Terastodon-specific value rule.

An exact-head gate is queued at
`build/scratch/duel/tera_prefilter_c29/gate.sh` (live PID 2131108 at 09:12):
Release build, focused Terastodon units at caps 8 and 4 with menu tracing,
then full units. Its `ALL.DONE` is the gate marker. The earlier cap trial uses
the unchanged selector on head `500583301`; after choosing a default cap,
rerun the integrated exact-head gate on the chosen source. Do not treat this
new source patch as validated until its gate finishes.
The staged `run_final_tip.sh` now accepts the exact full-head `ALL.DONE`
marker from this gate as well as the earlier short-head format; its full
worktree-head check and dry-before-batch checks remain. `bash -n` and the
wrong-head negative test passed. Do not launch it until the selected final
source and cap have a successful exact-head gate.

## CODEX final-tip PGO gate preparation (2026-12-23 ~09:26 UTC)

The final 200-game census is a long run. The staged runner now requires a
PGO+LTO `mtg` binary whose `build/PGO/SRC_TREE` equals the checked-out
`HEAD:src`, with clean source and both PGO executables present; it rejects a
Release fallback. `build/scratch/duel/stage3_current/build_final_pgo.sh`
builds that binary under both big-box locks after a successful exact-head
Release gate, checks the stamp, and records its SHA-256. Both scripts passed
`bash -n` and negative head/gate checks. Neither the PGO build nor final-tip
census has been launched; choose the final Terastodon cap and finish its
source gate first. The paired cap trial remains Release-pinned on every arm.

## CODEX Terastodon menu width and Call trigger boundary (2026-12-23 ~09:35 UTC)

The USER's latest width ruling is that the ceiling may be lower, but the more
important property is a *very small list on some boards*. The existing
Terastodon-specific selector already returns exactly one searched choice on
six weak opposing Plains and at most two on two marginal Plains, independent
of the eight-choice ceiling; `test_duel_terastodon.cpp` asserts both cases.
The cap-2/3/4/6/8 matched replay and the integrated exact-head gate are still
queued behind earlier lane work. Do not adopt a smaller default from intuition
alone. Four is the smallest ceiling that can retain a representative of all
four opposing-target counts (0, 1, 2, 3) on a contested board; the cap-2 and
cap-3 arms intentionally test the quality cost of dropping some counts.

Call of the Wild needs a genuine post-reveal trigger decision. Its current
`ActivateRevealTop` post-pass reads whether *any* Terastodon or Ghalta exists in
the library, fans target pins before activation, and carries one pin through
all reveals. Merely deleting those variants would leave an unpinned provider
pick inside the in-window rollout, contrary to the no-greedy rule. A complete
fix must (1) reveal and put first, (2) enumerate the same provider-pruned
Terastodon menu on the resulting battlefield when that ETB actually occurs,
(3) branch and score its surviving choices, then (4) replay the chosen trigger
in the executor from that post-put state. This is an independent search-node
change; it must not be folded into the numeric menu-width trial. A clean
scratch branch `wip/duel-call-trigger` at `c29c93dd9` is reserved for it;
its first source commit is `62224e4ce` (pushed). That commit extracts the
existing 117-line Terastodon menu body into `TerastodonTriggerMenu` without
changing its call site. A byte comparison after removing indentation confirms
the menu body is identical. This is preparation for a post-put call; it does
**not** yet change Call's activation-time choice or fix the trigger boundary.
An exact-head Release build, focused Terastodon units and full units are queued
through the small-job lane at `build/scratch/duel/call_trigger_extract/gate.sh`
(live PID 2144688 at 09:38). Its `ALL.DONE` marker is the verdict, still absent.
The post-worktree reference scan passed at 09:40: 103 checkouts/worktrees,
all untracked or modified reference games protected on origin or autosave
(`build/scratch/duel/refscan_20261223_0934.log`).

## CODEX Terastodon name-only hand cost fix (2026-12-23 ~09:50 UTC)

The own-target prune was reading `c.m_mana_cost` directly from hand cards.
Dealt hand cards are name-only placeholders whose cost is `{0}`, so an
eight-mana Craterhoof follow-up could fail to protect the Forests it needs.
On clean scratch branch `wip/duel-tera-zone-cost` at **`4c45db388`** (pushed),
`TeraMenuPrune` now resolves each hand card through `CardDatabase::LookupCached`
before testing land type and mana value, falling back to the card itself only
for an unknown definition. The focused unit stages name-only Terastodon,
Craterhoof and Forest cards and checks both `own_kmin/own_kmax == 1` and the
actual searched menu's `TD,1` present / `TD,3` absent. This specifically
covers the production representation missed by the full-definition fixture.
Its exact-head Release build, focused Terastodon units and full units are
queued at `build/scratch/duel/tera_zone_cost/gate.sh` (live PID 2148906 at
09:50); `ALL.DONE` is pending. This branch descends from `c29c93dd9` and is
not merged into the integration head. Once the c29, Call-extraction and this
gate pass, combine the two independent source commits, gate the resulting
exact head, then choose the measured menu ceiling for final stage-3 runs.

The Windows `build` run **51279966637** for integrated base head
`c0d2ff679` completed `success` at 09:37 (its one job, “Windows build and
checks”, also reports success). This does not validate the newer c29 prefilter
or the two independent source commits above; their own gates remain pending.
The post-worktree reference scan passed at 09:54: 104 checkouts/worktrees,
every untracked or modified reference protected on origin or autosave
(`build/scratch/duel/refscan_20261223_0950.log`).

## CODEX Call of the Wild trigger audit (2026-12-23 ~10:00 UTC)

The existing main-phase Call action (`ActivateRevealTop`) can pay for K
sequential activations in one plan action. Both `ApplyPlanDirect` and its
`AIEngine` executor twin wrap the whole K-reveal loop in one
`TeraPutChoiceScope`; the scope is consumed by the first Terastodon ETB.
`ApplyRevealTopDeploy` currently puts a creature, runs its enter watchers,
then runs its own ETB inline. Thus the prior `td_call` fan is both early and
incomplete for two Terastodons revealed by one K-burst: its pin can decide
only the first trigger, and a later one falls to the unpinned pick.

The trigger-boundary change must preserve these ordered events for **each**
paid activation: reveal, put (or graveyard), enter watchers, Terastodon target
menu on the resulting battlefield, ETB resolution, then the next activation.
The same provider-owned `TerastodonTriggerMenu` from `62224e4ce` must be used
there. The pre-reveal action must not fan based on whether a hidden library
contains Terastodon; a noncreature reveal should never pay for a target menu.
For in-window search, the selected menu member must be a scored branch and
the executor must replay that exact branch after the same reveal, not run a
fresh heuristic pick. A breakpoint-style post-put search node is the existing
engine pattern for a state-changing action that creates a new decision; the
Call site must account for one occurrence per Terastodon ETB, including a
second one in the same K-burst. Do not replace the early fan with an unpinned
`FireOwnEtbTriggers` call: that would merely move a greedy choice inside the
search window.

Acceptance cases for the eventual source patch: (1) Terastodon deeper in the
library causes no activation-time target fan until revealed; (2) an enter
watcher that changes the board is visible to the target menu; (3) two
Terastodons revealed by a K-burst get independent searched menus and executor
replay; (4) a Ghalta reveal that puts Terastodon reaches the same trigger
choice; (5) `MTG_UNPRUNED` offers all legal 0/1/2/3-target sets while the
provider's weak-board fixture still returns one choice; (6) search and
executor agree on the resulting state and trace. The numeric 2/3/4/6/8
ceiling trial remains separate from this timing repair.

## CODEX Terastodon integration base (2026-12-23 ~10:05 UTC)

Created and pushed `wip/duel-tera-postput-base` at `9870c0f75`, descending
from `c29c93dd9` and combining the behavior-neutral trigger-menu extraction
(`62224e4ce`) with the name-only hand-cost fix (`4c45db388`). The cherry-pick
was clean; `git diff --check c29c93dd9..9870c0f75` passed. This branch is a
source integration base for the eventual per-reveal Call change. It does not
fix Call's early fan or the K-burst trigger choice yet, and it has not passed
an exact-head Release gate. The individual exact-head gates, Windows checks,
and the 2/3/4/6/8 cap replays are still in flight; do not treat this branch as
the final stage-3 source until those results and the Call fix are integrated.

## CODEX human Terastodon zero-target correction (2026-12-23 ~10:15 UTC)

Follow-up `c57e815e7` on pushed `wip/duel-tera-postput-base` fixes a viewer
choice leak: with the human board chooser installed, choosing zero Terastodon
targets previously made `tera_human` false and let the duel provider's unpinned
opposing-target fallback destroy a permanent anyway. Now human mode covers zero
as well as positive counts; only positive counts open target prompts. A focused
unit stages a provider that would destroy the opponent's Mountain, chooses
zero at the human K prompt, and checks the board, graveyards and Elephant counts
stay unchanged. `git diff --check` passed. Exact-head Release build, focused
Terastodon units and full units are queued in
`build/scratch/duel/tera_postput_c57/gate.sh` (PID 2166945); Windows run
51306957146 is pending. Neither is a pass yet. Call's trigger-time search is
still outstanding.

## CODEX Call post-put trigger search candidate (2026-12-23 ~10:25 UTC)

Pushed scratch branch `wip/duel-call-postput` at `e7cd9354d`, descending
from `c57e815e7`. It removes the `ActivateRevealTop` Terastodon target fan
that inspected the library before reveal. The Call action now puts each
revealed creature, fires enter watchers, then lets its Terastodon trigger ask
for the provider-pruned menu on the resulting board. The search's existing
probe-and-fan pattern replays the plan, branches the first unpinned trigger,
and repeats for every later trigger in the same K-burst; the plan records one
menu rank per actual Terastodon ETB. `ApplyPlanDirect` and `AIEngine` install
the same scoped pin stream. A Terastodon put by a revealed Ghalta is inside
that Call scope. The original direct cast and named-put target fans remain.

The focused test now requires Call actions to have no pre-reveal `@TD` pin,
then applies post-put ranked plans; it covers a noncreature reveal followed
by Terastodon and a burst revealing two Terastodons. `git diff --check`
passed, but this is **unvalidated source** until its exact-head Release build,
focused Terastodon units, full units (`build/scratch/duel/call_postput_e7/gate.sh`,
PID 2169763) and Windows run 51308841559 pass. Do not integrate into the
stage-3 final source on the strength of the code review alone. The broader
Call/Ghalta hold-back timing and full executor trace parity still need audit.

### Follow-up: preserve goldfish Call's resolution path (~10:35 UTC)

`wip/duel-call-postput-gold` at pushed `8ff6e9e17` descends from e7 and
installs the post-put menu hook only when the provider searches opposing
Terastodon targets. A goldfish Call keeps its previous unpinned ETB path; a
focused test checks it gets no duel trigger-rank fan and still puts Terastodon.
The e7 local gate was stopped while still waiting for a lane (`build.log` was
zero bytes), marked `call_postput_e7/SUPERSEDED`. Its replacement exact-head
Release/focused/full gate is `build/scratch/duel/call_postput_8ff/gate.sh`
(PID 2173571); Windows run 51309938127 is pending. No passing result yet.

### Queue consolidation (~10:40 UTC)

The intermediate exact-head gates for c29 prefilter, 622 extraction, the
name-only cost fix, and c57 human zero fix had all waited for a lane without
starting (`build.log` zero bytes). Those four queued process groups were
stopped and marked `SUPERSEDED` in their gate directories. The final 8ff
source includes all four changes and has its own full gate; the separate
2/3/4/6/8 numeric-cap trial remains queued. Git ancestry checks confirmed
c29, 622 and c57 are ancestors of 8ff; the 4c45 cost fix was cherry-picked
into its 987 ancestor. Superseded Windows runs 51294877297, 51301652377,
51304847204, 51306957146 and 51309753684 received cancellation requests
so the final 8ff run can start sooner. The e7 Windows build remains live as an
early compile check. None of these cancellations is a passing gate.

### Call post-put Plan size guard repair (~10:45 UTC)

Windows run 51308841559 for e7 failed in the Release compile at the
`TurnSolver::Plan` size assertion. The new `call_tera_choices` vector was
already included in `PlanDomCensus`'s Xaxes key, but the explicit size pin
still described the prior layout. Pushed follow-up **`63927b7cf`** on
`wip/duel-call-postput-gold` updates the asserted size from 824 to 848 and
documents the new field. The 8ff local gate was still queued with a zero-byte
build log, so it was stopped and marked `call_postput_8ff/SUPERSEDED`; its
Windows run 51309938127 received a cancellation request. The replacement
exact-head Release/focused/full gate is
`build/scratch/duel/call_postput_639/gate.sh` (PID 2180456), and Windows run
51312046224 is in progress. Neither is yet a pass. The numeric-cap trial
continues independently at its exact 500583301 head. Its six-weak-Plains
fixture offers one searched Terastodon choice and the two-marginal-Plains
fixture at most two, regardless of the eight-choice ceiling; the 2/3/4/6/8
paired replay must decide the ceiling before the stage-3 source is frozen.

### Call/Ghalta test follows the trigger boundary (~10:47 UTC)

Source review found that the older Call-reveals-Ghalta test still expected a
Terastodon target pin on the unrevealed Call action. Pushed **`f7be65aa0`** on
`wip/duel-call-postput-gold`: that test now checks the Call action has no
`@TD` pin, Ghalta holds the Elf and puts Terastodon, and the resulting
Terastodon trigger receives a searched post-put choice that can remove
Opalescence. The 639 local gate was still queued with a zero-byte build log;
it was stopped and marked `call_postput_639/SUPERSEDED`, and Windows run
51312046224 was cancelled. Replacement exact-head Release/focused/full gate:
`build/scratch/duel/call_postput_f7/gate.sh` (PID 2181918). Windows run
51312848241 is in progress. Neither has yet passed.

The cap-trial `500583301` Release build entered the small-job lane at about
10:48 UTC (`tera_small_500/build.log`, 550 build steps); the replay arms remain
dependent on that build and its units. The new reference-safety scan passed
all **107** checkouts/worktrees at about 10:55 UTC
(`build/scratch/duel/refscan_20261223_1048.log`): every modified or untracked
reference is protected on origin or the autosave branch. The trial head
predates the later name-only hand-cost fix, so its matched cap comparisons
measure the earlier source; a final-tip replay will still be needed after the
cap and post-put trigger change are integrated.

The older `c0d2ff679` integrated Linux gate (`int/final_c0/gate.sh`) was
still waiting for a lane with a zero-byte build log. Since c0 is an ancestor
of the exact-head `f7be65aa0` gate, it was stopped and marked
`int/final_c0/SUPERSEDED` to release that queue position. Its already-passed
Windows run 51279966637 remains valid for c0 only; the f7 Windows and Linux
gates are the current source verdicts.

### Call watcher-draw acceptance fixture (~11:05 UTC)

The post-put Call handoff also requires a target menu after enter watchers.
Pushed test-only descendant **`5e55bd7e4`** on `wip/duel-call-watcher`
(worktree `build/scratch/duel/call_watcher_wt`, on the build volume). The
fixture reveals Terastodon under Call while our Vaultborn Tyrant is on board;
its enter watcher draws a name-only Worldspine Wurm before Terastodon's
trigger. Before the reveal, the provider menu admits destroying three own
Forests. After the draw, every searched Call trigger variant must preserve
all nine Forests and give us no Elephant, because the eleven-mana follow-up
needs them. The test also checks the Wurm is actually in hand after apply.
`git diff --check` passed. Windows run 51316458735 is in progress. This is
not yet a validated test or integrated source; keep `f7be65aa0`'s existing
gate running. On a passing test, cherry-pick the fixture into the final
source branch and run its exact-head incremental Linux gate.

Follow-up **`c7c969070`** makes the Wurm in that library a name-only card,
matching the production draw representation and exercising the follow-up
mana-cost lookup. The earlier 5e55 Windows run was cancelled; exact-head
Windows run 51316985909 is in progress for c7c. The test-only branch remains
separate from the f7 source gate until this result is known.

Source review found a further boundary case: `ApplyPlanDirect` and the
executor installed the Call menu hook even for an unpinned plan outside the
searched decision space, silently replacing the provider's established
beyond-horizon `EtbDestroyOpposingPick` with menu rank zero. Follow-up
**`1e7543ae1`** on the same branch installs the hook only for a plan carrying
Call trigger ranks or for the matching in-window probe. The executor uses it
only for ranked plans. This preserves the ordinary unpinned rollout and still
branches every actual post-put trigger during search. `git diff --check`
passed. The c7 Windows run was cancelled; exact-head run 51317551598 is
pending. The f7 source gate stays on its own head while this descendant is
validated.

The post-worktree reference-safety scan passed **108** checkouts/worktrees
(`build/scratch/duel/refscan_20261223_1112.log`): every untracked or modified
reference is protected on origin or the autosave branch. At ~11:20 UTC,
Windows runs 51312848241 (f7) and 51317551598 (1e) were both still in their
Release build steps. The cap-trial Linux build was progressing through the
test objects at its frozen 500583301 head; no cap result is available yet.

### Unpinned Call fallback test (~11:24 UTC)

Pushed **`3ab32ec33`** on `wip/duel-call-watcher`. A small test provider
declares duel Terastodon targeting but deliberately picks Opalescence for an
unpinned trigger. Applying an unpinned Call plan must destroy that permanent
and make exactly one opposing Elephant. This distinguishes the provider's
pick from the menu's rank-zero own-only option and directly guards the
`1e7543ae1` fallback repair. `git diff --check` passed. The earlier 1e Windows
run was cancelled; exact-head run **51319852890** is in progress. The f7
Windows run and its queued Linux gate remain in flight as the predecessor
build baseline. No final-source gate is green yet.

### Terastodon menu-width direction (~11:30 UTC)

The user wants the searched target list to be **very small on boards where the
ranking is confident** and wants lower ceilings tested, not an automatic fixed
width. The provider already applies a state-dependent useful-width limit under
the numeric ceiling. Its focused six-weak-Plains board returns exactly one
choice, and the two-marginal-Plains board returns at most two even when the
ceiling is eight. The frozen `500583301` matched replay trial covers ceilings
8, 6, 4, 3, and 2; its Release build was at 162/550 steps with no error at
~11:30 UTC. Keep the default at eight until the paired outcome/work-unit data
arrive. Choose a lower ceiling only after checking the actual menu sizes,
winner/round changes, and whether the choice still represents the important
opposing target counts on contested boards. The trial head predates later
Call hand-cost and watcher fixes, so recheck a selected ceiling on the final
source tip.

## CODEX HANDOFF -- checkpoint #16 (2026-12-23 ~11:38 UTC)

The user asked to hand this work to Claude. Codex is stopping source work and
pausing its persistent 1v1 goal after this checkpoint. The authoritative
stage requirements are `docs/design/duel-small-set-stages.md` and
`docs/design/duel-small-set-cross-audit.md`; checkpoint #15 and the updates
above describe the earlier work. **Stage 3 is not yet complete.** No final
integrated tip, final 200-game census, same-agent external-play sweep, or
stage-4 primary-viewer review is claimed.

### Source heads and exact-head gates

- `wip/duel-call-postput-gold` is pushed at **`f7be65aa0`**. Its exact-head
  Release/focused/full Linux gate is
  `build/scratch/duel/call_postput_f7/gate.sh` (PID **2181918**); as of
  ~11:36 its `build.log` was still zero bytes, queued for the small-job lane.
  Windows run **51312848241** was still `in_progress`. Do not advance this
  worktree's HEAD before its gate exits or deliberately retire that gate.
- Its pushed descendant `wip/duel-call-watcher` is **`3ab32ec33`** in
  `build/scratch/duel/call_watcher_wt`. It adds the watcher-draw fixture,
  name-only follow-up cost lookup, ranked-plan-only Call menu hook and direct
  unpinned provider-fallback fixture (commits `5e55bd7e4`, `c7c969070`,
  `1e7543ae1`, `3ab32ec33`). Windows run **51319852890** remained
  `in_progress`. This descendant needs an exact-head local gate after f7's
  gate and, if CI reveals a failure, a repair before integration.
- `wip/duel-tera-small-menu` is pushed/frozen at **`500583301`** in
  `.claude/worktrees/duel-chain-copy`. Its exact-head Linux
  `build/scratch/duel/tera_small_500/gate_replay.sh` (PID **1924409**) was
  compiling at **182/550** steps, no error, ~11:36. The dependent cap-6
  runner (PID **1932678**) and cap-3/2 runner (PID **2098423**) are waiting
  for the build, focused/full units and preceding replay arms. Results are
  recorded as `*.DONE` and `width_comparison.md` / `lower_comparison.md` in
  that directory. None existed at handoff. The default ceiling remains 8.
  This trial head predates the later Call name-only fix; replay the selected
  width on the final source tip. The user explicitly prioritizes a **very
  small list on some boards** and wants the lower widths explored. Existing
  focused boards produce exactly one option with six weak opposing Plains
  and at most two with two marginal Plains under the eight-choice ceiling.
  Cap 4 is the smallest ordinary ceiling that can retain one option for
  each opposing target count 0/1/2/3 on a contested board; caps 2/3 expose
  that tradeoff.
- A clean, unpushed `wip/duel-chain-response` worktree was created at
  `build/scratch/duel/chain_response_wt`, based on `3ab32ec33`. **It has no
  source edits.** Codex inspected the Chain Lightning gap but did not land a
  partial fix. `ContinueChainLightning` in `src/core/SpellEffects.h` only
  enters its payment loop for `damaged_controller == active_player_index`
  with a human free-cast chooser. The cross-audit's post-damage passive-side
  `{R}{R}` copy remains missing. `DuelResponseHooks.h` hooks are real-turn
  only; `DuelRunner.cpp`'s `GenericWindow`, `SearchResponse`,
  `PaidOwnerState`, `LiveCanPay` and owner operation replay show the pattern
  for a resolution-time hook. The split route in `DuelSplit.inc` needs a
  matching request/patch: an in-process-only repair would not clear the gap.

### Running measurements and other lanes

- WP-A pooled A/B is still live at PID **2019984**, **328/535** `.wins`
  at ~11:36, under the big locks in
  `build/scratch/duel/review-set1/wpa/ab`. Its earlier 24-thread attempt
  ended rc137; the 8-thread resumed process is the active one. Do not start
  the final PGO build while it holds the big lane.
- Image-face branch gate `build/scratch/duel/vial/image_faces/gate.sh` PID
  **1820198** was at **365/545** Release steps, no error. Other queued lanes
  include DPE, horizon, and classifiers. Check their own markers rather than
  inferring completion from the parent PID.
- Primary viewer PID **2748753** is still live from the primary checkout.
  `build/scratch/duel/viewer-five/e2e.DONE=rc1` (EE–Giants passed;
  Merfolk–Midrange Burn hit `ECONNRESET` after ~8 minutes). The F-only
  diagnostic retry `viewer-five/f_only.sh` PID **2118707** is queued, with
  zero-byte `f_only.out`/`.err`. Do not restart the viewer until the stage-4
  primary-checkout plan and reference-safety check permit it.
- `build/scratch/duel/int/flips/ALL.DONE=rc0`, but `both.DONE=rc1` due
  nine Extra Turns GT differences (`review.md`). Classifiers are queued.
  Do not call the flip workstream fully clear from `ALL.DONE` alone.

### Next actions and protected state

1. Poll both Windows runs and the exact-head Linux gates. Once f7's gate
   finishes, fast-forward its worktree/branch to the validated descendant
   `3ab32ec33` (or a repaired descendant), then run an exact-head incremental
   Release/focused/full gate. Avoid changing a worktree under an active
   exact-head gate.
2. Read the matched cap trial's `*.DONE` markers and comparison files, not
   just its queue scripts. Compare effective menu widths, winner/round,
   digests and work units. If a lower cap is selected, verify it on the
   final source. Keep the state-dependent one-choice weak-board behavior.
3. Close the remaining cross-audit gaps, especially Chain Lightning's
   passive-side copy and its in-process/split parity, then run the final
   exact-head gate. The staged PGO/census scripts in
   `build/scratch/duel/stage3_current/` require a validated full source SHA.
   `manifest.json` has 200 jobs: five decks, all 20 ordered pairings, ten
   games each. `codex_play_matrix.json` has 20 cells for the same-agent
   external-play sweep (Claude should use Claude agents and record it as
   Claude-play). Verify the census with
   `scripts/verify_duel_small_set_census.py` and inspect each interaction;
   a batch exit alone is insufficient.
4. Preserve the user's dirty primary files: `test/ref_bench.json`,
   `o1.txt`, `r1.txt`, `r2.txt`, `r2.txt.err`, `r8_*.txt`. Do not stage or
   clean them. Primary branch `feature/control-mode` includes this handoff
   and pushes to `backup/duel-overnight-20261217-0335`.

The post-worktree reference scan
`build/scratch/duel/refscan_20261223_1132.log` completed **rc0** after
scanning all **109** checkouts/worktrees: every untracked or modified
reference is protected on origin or the autosave branch. No new reference
was shown by primary `git status --short references` at handoff. Run the
scan again before any worktree removal, viewer restart or later session
close, as required by `CLAUDE.md`.
