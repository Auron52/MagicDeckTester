# Gods: back under the suite cost bar (started 2027-01-02)

**Goal (USER 2027-01-02):** *"For Gods it turns out that the deck no longer makes the bar for usage in the test suite. Another agent is
removing it temporarily. I would like you to pick up the work to get it back in."* The other agent measured Gods at **1.18x Hinata**; the bar
is **0.65x** (`suite_gate.py --cost`, wall, same run, shipped settings d6 b20 against Hinata d5 b30). *"Which means we'll need any of the
changes you are putting through and potentially even more to get it under the bar."* Search and per-node work only: no change to
keep policy or to the play settings.

- Branch `gods-cost-20270102` (worktree `.claude/worktrees/gods-cost`) = the 25 `gods-pbs-20261231` commits replayed on
  `533d16c726`. It tracks the shared branch, so push it ONLY as `git push origin HEAD:gods-cost-20270102`.
- The removal from the suite was not on origin when this started (only Cantrips, on `wip/suite-shrink-20270102-claude`). This branch does not
  touch `test/regression_cases.sh`; putting the rows back is the last step.
- **What the budget stop is worth:** 0.603x units, 0.565x CPU on Gods (550 pairs, older source). 1.18 x 0.565 = 0.67, so alone it is
  about at the bar, not clearly under it. It is quality-neutral only with the dredge leak open (-0.0036); with the leak closed +0.0893 (SE 0.0286)
  under rule 4. Under the USER's rule (15) that is not measured yet.
- RUNNING: `build/scratch/claude/gods-cost/probe.sh` (build, then `p1`/`p2`): 40 Gods play games (seeds 2002+i, d6 b20) for `base` (stop off),
  `pbs`, `rule` (rule 15, keep 3, leak closed, stop off), `rulepbs`, with 24 Hinata games (d5 b30) in the same run. `cmp.py` prints wall, units
  and CPU ratios. The cost is a tail, so 40 games give a direction, not the verdict.
- PAUSED with SIGSTOP (resume with `pkill -CONT -f 'binX --batch.*/b4.json'`): four of the dredge-rule comparison runs (`chainX.sh`).
- NEXT: (1) read the probe; (2) profile the slowest games and find wasted branches; (3) settle the dredge rule and the budget stop together,
  quality and cost; (4) the formal gate on an empty box; (5) put the rows back under the push lease.
