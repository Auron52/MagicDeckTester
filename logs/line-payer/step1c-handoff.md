# Line payer step 1c: handoff (2026-12-24)

Branch `wip/line-payer-20261224`, worktree `.claude/worktrees/line-payer`. Report so far: `logs/line-payer/step1c-report.md`.
Never push `phase-1-2-deck-analyzer` (the parent lands). Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer/`.

## Done (commits)
- `62456cb11` A (payability walks run the backtracker, `MTG_LINE_PAYER_WALKS` default 2 under `MTG_LINE_PAYER`), B scaffold
  (`MTG_LINE_PAYER_DEMAND`, default 0 in that commit), pooled frames/records/entry snapshot (overhead item).
- Next commit (see git log): DemandScope (a rest is walked only when one exists), duplicate-number pass-2 skip (exact),
  NC guard + hidden-info counters (`HiddenKinds`, `after_hidden` fixed prefix, `MTG_LINE_PAYER_NC_GUARD`, `t_nc_force`,
  `NoteHiddenEvent` epoch for 1v1), NC unit test, NC comment on the demand rest. NOT YET BUILT INTO A TESTED mtg-test.

## Running / queued jobs (one big process at a time; launched in order by waiters)
- chain A (`chain_a.sh`, pid in `chain_a.pid`): corpus c2.*, oracle oc2.*, held-out ab3.{w0,w2} (A: walks off vs on).
- chain B (`chain_b.sh`, pid in `chain_b.pid`, starts after chain A): builds c3 from the CURRENT tree (`build_c3.log`,
  `mtg.c3`), then corpus `c3.{off,w0,w2,d1,d2}` (identity vs `k2.*.dig` / `c2.*.dig`, overhead CPU), held-out
  `ab3c3.{w0,w2,d2}` (overhead CPU vs `ab3.w0`; B = d2 vs w2), oracle `oc3.d2`. Marker `chain_b.DONE` / `chain_b.FAIL`.
- chain NC (`chain_nc.sh`, starts after chain B): `nc1.{off,on,ong0,onb}` with `MTG_NC_SEARCH=1` on every arm,
  15 decks x 100, seed 8400001 (ong0 = guard lifted, measurement only). Marker `chain_nc.DONE`.
- Compare: `python3 logs/line-payer/ab_compare.py <off_prefix> <on_prefix>`; walk/demand/hidden counters are in each
  arm's `.err` `[linepay-live] job=<deck>@{search,real,walk,demand}` lines (w_*, d_*, h_* fields).

## Remaining, in order
1. Read chain B: identity (c3.off == k2.off digests; c3.w0 == k2.live digests = the pooling is byte-identical);
   overhead CPU (c3.w0 vs c2.w0 and ab3c3.w0 vs ab3.w0, MTG_PGO=0 both); B (d1 counts = demand strands realisable;
   ab3c3.d2 vs ab3c3.w2 per deck, slower games -> d8 b0 recoveries with `make_recovery_manifest.py` / `run_rec.sh`).
   If chain B FAILED (compile), fix, rebuild, relaunch chain_b.sh then chain_nc.sh.
2. Build mtg-test (`./build.sh release -- --target mtg-test`, lane / no big run beside it) and run
   `test_line_payer.cpp` (flag-off and the forced cases are in-test). The NC test's manual frame may not strand
   without the applier's line scopes: if `CHECK_FALSE(pay("Lightstall Inquisitor"))` fails, bind the applier's
   scopes (LineUnpaidCostScope over the three bills) in PayFarmLine.
3. NC: read the h_* counts (clairvoyant corpus/ab3c3 and nc1). The guard shipped is rule 1 + "native pays before an
   event" (fixed prefix). If the hidden-event restart count is not ~0, add rule 2's up-front world-robust choice
   (sampler interface: register a K-world sampler that never reads the real hidden order; none exists on this branch;
   1v1's is on origin/feature/control-mode docs/design/duel-nc.md -- do NOT merge it; define the interface).
4. Rung deletions (step C), measured in ONE pooled batch: `make_arms_manifest.py OUT 400 8500001
   'crit=MTG_LINE_KEEP_CRIT;critmulti=MTG_LINE_KEEP_CRIT_MULTI;rock=MTG_LINE_KEEP_ROCK;seqwalk=MTG_LINE_KEEP_SEQ_WALK;sparetight=MTG_LINE_SPARE_TIGHT;floatpool=MTG_PREPAY_FLOAT_POOL;rampfeed=MTG_RAMP_FEED_ROUTE'`
   run with `MTG_LINE_PAYER=1 MTG_LINE_PAYER_DEMAND=2`; `arms_compare.py PREFIX`. Each arm net <= 0 per deck,
   slower games recover at d8 b0. Adopted deletions: gate the rung off under `linepay::LiveOn()` (flag-off identical).
   Also `MTG_PAY_ROLLBACK` (docs/design/mana-payment-rollback.md; its dig-reveal site is NC-unsound unless dominant).
5. Adoption batch per the USER decision below: flag default ON (search + real), rollouts OFF, demand ON if B passes,
   ready deletions ride along. Parent runs smoke/regression GT. Update the 4 PINNED-DEFECT unit tests that assert
   drops under the flag (step1b-report "Tests").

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
