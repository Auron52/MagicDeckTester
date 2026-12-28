# payer-life handoff 5 (2026-12-28)

Branch `wip/payer-life-20261227` (worktree `.claude/worktrees/payer-life`). Push ONLY the wip branch (force-with-lease
after a rebase); never push `phase-1-2-deck-analyzer`; subagents never push the shared branch.

## What was built (this session)
1. **The payment-level shadow, exactly as designed in report section 11** (`MTG_LINE_PAYER_LIFE_SHADOW`, heurarm slot
   `LINE_PAYER_LIFE_SHADOW`, default ON; TurnSolver.cpp "THE PAYMENT-LEVEL SHADOW", `lifepay::ShadowPay`; the outermost
   `TapForCostShared` routes to it while `lifepay::t_shadow > 0`). During the payer's own line each outermost payment that
   moves `t_alt` is paid again under the hold from the same board (state swapped on the same object, so address-keyed
   contexts match), compared (`ok`, `available`, `GameState ==`); all equal and no uncovered `t_alt` move => pass 0 is
   folded (own end board stands, pass 0's work replayed as done work = own work - own payments + held payments).
   Third-pass gate: `lifepay::t_p2would` (greedy pip + prepay decline sites count, outside the hold, where the hold's
   pass 0 would bump `t_p2sig`). Budget reads / meter charges in the line or a shadow => not folded.
2. **VERIFY** (`MTG_LINE_PAYER_LIFE_SHADOW_VERIFY=1`, diagnostic): runs pass 0 anyway wherever the fold would skip it.
   Result on 120 games (6 decks, seed 9740001 c000/c010, `mtg.sh1`): **BAD=0** (every predicted "same" was same),
   **P2DIFF=0**; WDIFF=6,799/24,357 is a verify artefact (the real pass 0 then runs with caches the shadow warmed:
   real pay=1/simkey=1 vs predicted 3/2).
3. **But it did not pay as built** (`mtg.sh1` stats): copies 449,635 (every outermost payment with a painful source up,
   ~1 us each), shadows 73,764 (0.67 s, ~9 us each), folds 24,357 of 70,893 armed lines (pass 0 is 37 us) -> ~0.9 s
   saved vs ~1.0 s spent. Not-folded: dead (an unequal held payment) 32,432; uncovered (t_alt moved outside an outermost
   payment: the joint prepay's LifeSignal) 5,306; budget (the line read the budget / charged a meter) 8,798.
4. **The checkpoint variant** (`MTG_LINE_PAYER_LIFE_SHADOW_KIND=ckpt`, diagnostic selector while the two are measured):
   no pre-copy; the own line RECORDS each outermost payment that moved `t_alt` (ordinal, result, post-board copy, work,
   t_p2would); pass 0 runs and CHECKS at those ordinals; when the last one matches, pass 0 is stopped by a `LifeAbort`
   exception (thrown at depth 0 after the payment returns; a catch-all that swallows it is detected via
   `t_abort_pending` and pass 0 is re-run unchecked), the own end board + outputs restored, the remainder's work
   replayed, `t_p2sig` bumped if the remainder's `t_p2would` moved.
5. Oracle (task 4): `MTG_ORACLE_DOM_REVEAL_LIFE` (default ON, checker-only) in ManaOracle.cpp `dominance_ok`: a
   DOMINATED-LIFE candidate on a line that drew/looked does not dominate when it taps a card taken off the top
   (`TapsHiddenCard`). Built in `mtg.sh2`+; census not yet run.
6. Unit test appended to `test/unit/test_line_payer_life.cpp` ("life release shadow: the fold changes no applied line";
   uses `lifepay::t_folds`). NOT yet built/run (mtg-test target).

## Binaries / runs (`build/scratch/payer-life4/`)
* `mtg.sh1` shadow; `mtg.sh3` shadow + cost diagnostics; `mtg.sh4` + checkpoint kind (see build4.log).
* `v1.*` verify run (sh1); `v2.*` live stats, both arms (sh3); `v3.sh` -> `v3v.*` ckpt verify + `v3.*` ckpt live (sh4).
* `s1.json` / `s1.sh BIN`: the pooled identity + CPU batch (51 suite decks x 40 games seed 8800001 noshadow vs shadow;
  six decks x 300 games off/noshadow/shadow in 10-game chunks seed 9740001), under
  `flock build/scratch/line-payer/bigrun.lock`. NOTE the kind selector is an ENV var (process-wide): for ckpt run
  `MTG_LINE_PAYER_LIFE_SHADOW_KIND=ckpt` on the whole batch.
* `cen.sh BIN`: census (light Selesnya 40 + heavy EDF/Fungus/Landfall Elementals/Melira 20, seed 7310001) + Melira with
  the life reveal rule off. Base for the -84%: census1227 (10,411 DOMINATED-LIFE on these decks).
* `logs/payer-life/shadow_compare.py OUT`: identity per job + per-deck CPU table.

## Remaining, in order
(filled in at the end of the session)

## USER rulings (verbatim)
* "The mana system NEVER adds branches."  * "best way to pay turn with plan X is not something that should add branches."
* "the search informs the mana system."
* NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so."
* CPU: "Remember that we still need to be careful about the non-clairvoyant case... I do expect to pay some cost for
  this no matter what we do and 15% is not totally out of the realm of expectation."
* CPU is minimised, never justified by headroom.
* Release: "Yes, this is not something urgent for goldfishing, but will be relevant when we get to 1v1. So at some
  point we'll need to clean it up."
* Release (12-28): "I'm okay with making it 1v1 specific potentially but I think we first evaluate if we can make it faster."
