# Mana redesign handoff to Claude — 2026-12-17

The user asked Codex to hand this work to Claude when there is a clean stopping point. This is a continuation of the active mana-redesign goal, not an adoption decision. Prototype A and the narrower search integration remain comparison-only. Do not change shared defaults, profiles, ground truth, reference games, or the shared branch without the user's decision.

## User's decision bar and schedule

The user wants to see **convergence in quality, CPU cost, and repair/code churn**. Integration alone is insufficient if each fix moves a loss to another deck or takes similarly long to repair. Aim to finish the redesign in under a month, but decide whether this design is on track in **two to three weeks at most**, preferably earlier. Current milestones: December 19 early readout; December 22 decisive quality/cost comparison or early rethink; around December 29 go/rethink decision; January 6 is the outside limit only if a small measured residual remains.

The adoption bar still applies: each A-later game must recover at exact `--depth 8 --budget-ms 0`; each deck's held-out net must be at most zero (`+1` is worse, not neutral); no A-only forecast divergence. Retain the useful A payment lines, including the 34 fresh A-earlier controls. Measure same-source, same-cohort CPU and deterministic search units. Demonstrate that the remaining defect list and retained code are shrinking, rather than accumulating special cases.

The user's latest direction, verbatim:

> One of the questions will be whether that code starts to converge. If it does, then it would be okay. I don't expect this work to only take a few days, but I do expect to start seeing very good progress through the list. We should aim to finish in under a month and in the worst case, not much over that. If that seems impossible we should probably rethink the design.

> For a decision target I don't think I want to go a full month. 2-3 weeks at most, but hopefully we can an idea before then. Again, we should see convergence that suggests it will meet the target or at least close to it.

## Worktrees and authoritative records

- Main evidence worktree: `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`. Last pre-handoff commit: `a75ebffeb` (pushed). This handoff is on that branch.
- Comparison source worktree: `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-compound-sidecar-20261217`, branch `wip/mana-proto-a-compound-sidecar-20261217`, commit `ccf8b83d6` (pushed), `HEAD:src` tree `3fe7765a3131ec2f6e7646254106e20f0d7fd395`. `build/PGO/mtg` was trained on the full suite and is the binary used for the current population screen. All new source switches default off.
- Read `CLAUDE.md` in the repository root; `.claude/skills/coding-conventions.md`, `mtg-ai.md`, and `regression-testing.md` for their applicable workflows. The live design/decision document is `docs/design/mana-proto-a-integration-rethink-2026-12-16.md`. Focused evidence and the population runners are under `logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/` in the evidence worktree.
- Earlier context: `docs/design/handoff-mana-redesign-to-codex-2026-12-14.md` and `docs/design/handoff-mana-redesign-to-claude-2026-12-12.md`. Do not repeat their completed experiments.

## Current evidence

The earlier fixed global depth-one schedule cost +10.50% paired CPU for +0.093% units and left three worse fresh held-out decks. Global depth two moved the published loss to nine decks. Several observed-slot and fixed-cadence probes also failed the focused controls. They are rejected.

A priced compound candidate recovered published Hydras seed 1541284 at T6 and retained all 34 fresh A-earlier play turns. Its complete 69-deck published screen had 8 better, 60 tied, **1 worse** deck versus published original; the new Mazes End seed 1541424 T5→T6 loss rejects that version. Its A-only CPU was +11.38% versus the separately run published original arm, a screening signal rather than a paired same-source estimate. Do not use that run to claim a CPU win.

The current isolated-walker sidecar separates early compound work from the original deferred walker. Focused replays retain Hydras T6 and Mazes End T5, keep eight other controls, and retain all 34 fresh A-earlier turns. Its source differs from frozen source by about +120/−8 lines in `TurnSolver.cpp`, including rejected comparison levers; this is **not yet** code-churn convergence. Published Goblins seed 1526322 T3 is still open at play settings. Exact-depth useful A lines remain a required check.

The complete [isolated-walker published screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_isolated_walker_sidecar/result.json) ran 69 decks × 1,000 seeds on the frozen PGO binary. It finished **7 better, 61 tied, 1 worse** deck versus published original. Only two game outcomes changed versus prior A: Hydras 1541284 T7→T6 gained, but Blood Sun 1541874 T6→T7 lost. Mazes End 1541424 remained T5. There was no new A-only forecast divergence. This fails the published no-new-loss gate: the fix moved the loss from Mazes End to Blood Sun. The current isolated-walker variant is rejected. Its A-only cost was 1,594,607,760 units and 76,493,864 ms thread CPU; that is **not** a same-source paired CPU estimate. Do not claim cost convergence from it.

## Completed run and immediate next step

The published sidecar screen completed with engine exit 0 on 2026-12-17 09:15 UTC:

```text
python3 logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/run-narrow-compound-isolated-walker-population.py published sidecar
scratch: /workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-compound-isolated-walker-published-sidecar/
engine PID during run: 1795627 (exited)
69 decks × 1,000 seeds; 6,900 jobs / 69,000 games; 32 workers
```

The analyzer validated all 69,000 rows, printed units, original comparisons, and forecast divergences. The evidence archive preserves the raw game rows and batch logs and has an independent verifier. The one-big-process slot is now free. The reference safety scan passed across 169 checkouts/worktrees at session close.

**Claude's first task:** trace Blood Sun 1541874 under the exact published flags, comparing prior A, compound sidecar on, and sidecar off with the same binary. Determine how the early candidate changes the finite-budget T6 decision even though its search allowance is refunded and the deferred walker is isolated. Add this seed to the focused gate alongside Mazes End 1541424, Hydras 1541284, both Storage seeds, Goblins 1526322, and the 34 A-earlier controls. Seek a structural rule preserving both Blood Sun and Mazes End without a deck/seed/turn exception. If the search boundary still transfers losses or needs unbounded special cases, recommend a rethink by December 22.

Do **not** run the long sidecar-off population or fresh held-out blocks for this rejected candidate. The source branch is a comparison artifact and should remain default-off. Any new candidate first needs focused controls, then a complete published no-new-loss screen before the paired cost and held-out measurements.

For a future candidate that passes published quality, adapt and re-freeze the population runner to that source tree, then run its feature-off A arm on the same PGO binary and cohort. Compare `a_cost_totals` and deck CPU/units to measure the incremental cost. To estimate the full A versus original premium on that source, include a same-binary original arm as well; the current runner only selects A jobs. Only then decide whether fresh paired held-out blocks are warranted. The current runner's held-out manifest has 13,800 jobs/138,000 games per arm, so this is a significant cost. Use exact-depth recovery and all known changed-win-turn witnesses as an additional quality gate. Keep one big engine process at a time, with the available affinity worker count and 30 GB engine RSS cap.

The screen's archive was produced with `archive-narrow-compound-isolated-walker-published.py sidecar` and verified with `verify-narrow-compound-isolated-walker-published.py published_isolated_walker_sidecar`; `SHA256SUMS` and `verify.py` cover the evidence directory. The evidence path is ignored by Git, so use `git add -f` for any future archived files. Update the design document's convergence table and conclusion after each measured result; commit and push the private evidence branch. Run `python3 scripts/check_references_safe.py` at session close, per `CLAUDE.md`.

## Decision rule for the next Claude session

This new published screen moved a loss again. A published pass from a future candidate permits cost measurement but does not prove convergence. By December 22, show fewer open useful deficits and displaced wins, a plausible falling CPU premium, and a smaller retained change after rejected levers are removed. If the next structural attempt also moves a loss, or cost and repair churn stay flat, recommend rethinking the integration boundary then. A positive path with only a small measured residual can continue to the December 29 decision, with January 6 as the outside limit.

## Update after the handoff was written

Codex mistakenly launched a background Claude session. The user clarified that Codex should leave a handoff and the user will launch Claude. Codex stopped that session (`a71c6f1d`) and its remaining PGO build on December 17. Do not treat the interrupted build as a test result.

Before it stopped, Claude traced Blood Sun 1541874 to an early sidecar probe writing post-apply state into the base loop's dedup set, causing the later T6 winning candidate to be skipped. Claude committed a proposed structural fix on private comparison branch `wip/mana-proto-a-pure-sidecar-20261217`, worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-pure-sidecar-20261217`, commit `fe300fd68` (`TurnSolver.cpp`, +11/−5 lines). The proposed fix has **not passed the focused replay or population gate**. Resume there by building and testing Blood Sun, Mazes End, Hydras, Storage, Goblins, and the 34 A-earlier controls before considering a population run. The source remains comparison-only and default-off.

To start a fresh Claude session, the user can run `claude` from the main evidence worktree and point it to this document. Codex's mana-redesign goal is paused while Claude owns the work.
