# Line payer step 1c: handoff (2026-12-24)

Branch `wip/line-payer-20261224`, worktree `.claude/worktrees/line-payer`. Report so far: `logs/line-payer/step1c-report.md`.
Never push `phase-1-2-deck-analyzer` (the parent lands). Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer/`.

## Done (commits; see git log on wip/line-payer-20261224)
- A (walks run the backtracker), overhead pooling, B (demand across a breakpoint), NC guard (fixed pre-event prefix;
  bug fix: nothing fixed when no event), NC unit test (passes), hidden-info counters, MTG_LINE_PAYER_DROP (rung
  stand-downs inside live frames), MTG_PAY_ROLLBACK deletion (byte-identical), adoption batch `57d87a322`
  (MTG_LINE_PAYER default ON, demand 2, drop = kDropAdopted = all but PREPAY_FLOAT_POOL).
- Report `logs/line-payer/step1c-report.md` holds every measurement so far (A, overhead, B, NC counts, rule-2 design +
  1v1 sampler interface, rollback deletion, C table, combined, adoption identity). Plan Status updated.
- Scenarios 796/796 on the batch binary (default). Line-payer unit tests 4/4 (c4 era).

## Running / queued (scratch /workspaces/MagicDeckTester/build/scratch/line-payer/)
- `nc2.off` (MTG_NC_SEARCH=1, flag off, 11 decks x 60, seed 8400001, binary mtg.c4) inside the old run_c (pid 120117).
- `chain_nc3.sh` (log chain_nc3.log): waits for nc2.off.DONE, kills the old run_c's next arm, then runs
  `nc2.onb` (NC + line payer + demand = the shipping config under NC; drops are inert under NC) and `nc2.ong0b`
  (same, guard lifted: bounds what rule 2 can recover), then `ab5off` (clairvoyant flag-off on ab5, so the full
  adoption arm `ab5.all` can be compared with flag off). Marker chain_nc3.DONE. NC is SLOW (~1-2 h per arm).
- mtg-test build in the lane (`build_t8.log`, -j2, slow under the 32-thread NC run); `run_unit8.sh` then runs the full
  unit target on it -> `unit8.log` (+ `unit8.DONE`). Scenarios on the batch binary: 796/796 default, 796/796 with
  MTG_LINE_PAYER=0 (`scen8_def.log`, `scen8_off.log`).
- NC speed: 11 decks x 60 games take ~2-3 h per arm at 32 threads (five_colour games run near an hour each under NC).

## Remaining, in order
1. Read `unit8.log` (full unit target, adoption-batch tree); fix failures (the four native-hole blocks already pin
   `linepay::LiveForce(0)`; any other block asserting a native drop needs the same pin).
2. NC A/B: `ab_compare.py $S/nc2.off $S/nc2.onb --moved ...` (net per deck, slower games, CPU); slower games at d8 b0
   WITH MTG_NC_SEARCH=1 (make_recovery_manifest.py + run_rec1.sh, binary mtg.c8, env MTG_NC_SEARCH=1). ong0b vs onb =
   the guard's cost (rule-2 value). Write the report's "NC A/B" section.
3. `ab5off` vs `ab5.all`: the full adoption vs flag off on 6,000 held-out games; slower games -> d8 b0 (c5 + env
   MTG_LINE_PAYER=1 MTG_LINE_PAYER_DEMAND=2 MTG_LINE_PAYER_DROP=223).
4. Final report to the parent: per-step results; USER questions (rule 2 build or not; PREPAY_FLOAT_POOL stays).

## USER rulings (verbatim)
- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used to significantly speed up convergence."
- "a full line payer does not replace smart payment on smaller lines. This is especially true for the non-clairvoyant player using the viewer and non-clairvoyant 1v1 play"
- "Most cases we want to be solved without any extra search." and "If there are ordering issues I think we can take those up explictly. I don't want to search every order."
- The mana oracle stays a separate implementation: the payer must not reuse oracle code.
- "With the extra search I think it could be okay under some circumstances, but I would want to review them because we want to keep this to a minimum."
- "I would rather cost CPU than quality" and "the biggest concern is that we struggle to support the new case without breaking something else."
- "I would probably split them to start, since our primary target is the search. Then we can make a call on whether the rollouts should be impacted based on the data and on other costs."
- Adoption bar: "+1 is not neutral. 0 is neutral."
- NC rollback: "I guess if we roll back and then take the future possibilities into account and choose based on the combination that could work. Otherwise, I'm not so sure."
- NC rollback (supersedes the previous for the shape): "Though we do have a set of problems that don't require knowing extra information. In that case the rollback would be safe." and "But realistically we cannot really look forward and then decide after if we can roll back. We need to make the tricky payment decision before we reveal the new cards."
- NC: "Even if we are looking at possible futures ahead to do so." and "Importantly we cannot look at our actual future first."
- Adoption: "If we address these issues and it still seems to be working well then let's go with it. I already had pitched the idea of some kind of rollback in the past and I think there was some kind of implementation for it. But we want to take the non-clairvoyant case seriously since initial 1v1 work is already underway on a branch."

## Parent rulings / instructions (verbatim where given)
- B: when the search HAS a known continuation line across the breakpoint (`BindContinuationLineSeeds`, what line-keep
  protects today), the line payer may carry that line as its demand across the breakpoint; with no line, native pays
  as today. Activations in the line (~2.5%): note the size, do not build unless cheap.
- Overhead: make the fixed per-apply cost pay-on-demand; byte-identical to lp2 flag-on and flag-off; report CPU
  before/after; do it before the rung-deletion A/Bs.
- NC: under NC carry only what is the same whatever is drawn; restart only with no hidden-info event since entry;
  pre-reveal payments decided up front over K sampled worlds (NC search's own resampling, never the real order; the
  real world is not one of the K; no filtering by the real trial); the trigger computable before the reveal; one
  applier for search and real play; K and extra work re-price only under a finite budget; clairvoyant byte-identical
  to lp2 flag-on; ship rule 1 + native-before-event first if the hidden-event class is ~0. Unit test: two boards
  identical except the hidden library order give identical pre-event payments and trigger decisions under NC.
- NC A/B of the search-only arm (`MTG_NC_SEARCH=1` both arms) plus with B; NC slower games recover at d8 b0 with
  `MTG_NC_SEARCH=1`. Own report section each for NC A/B and for restart hidden-info counts.
- Opponent decisions count as hidden-info events (hook: `linepay::NoteHiddenEvent()`).
