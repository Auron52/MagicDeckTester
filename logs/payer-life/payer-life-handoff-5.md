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
   **Default now OFF** (`EnvOn(..., false)`, uncommitted->committed in the handoff commit) because exactness is NOT shown
   (see 3b); the brief says default ON only once shown exact.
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
3b. **Live stats + mini identity (`v2.*`, `mtg.sh3`, 120 games x 2 arms, 2-slot lane):** digests identical on all 12
   jobs, BUT **work units differ on 5 of 12 jobs** (cmc c000 27,786 -> 27,426; Melira c000 645,449 -> 644,543; ...; the
   shadow arm always LOWER). Units = `gamework::Used()`. Folded lines have no gw/dw charge in the own line, so the
   suspect is the PRICED decision ceiling (`MTG_DECISION_PRICED_X`=100 reads `workctr::t_priced`): the fold replays an
   ESTIMATE of pass 0's priced work, taken from the cold own line, while the real pass 0 runs warm (caches the own line
   filled: VERIFY saw pay 1 vs 3, simkey 1 vs 2) -> the fold over-charges t_priced -> the ceiling trips earlier -> fewer
   units. Test queued: `v2px.*` = v2 with `MTG_DECISION_PRICED_X=0` on both arms (if units then match, confirmed).
   Exact priced equality is impossible for ANY fold that skips work whose price depends on cache warmth. Two ways out
   for the USER/next agent: (i) accept "decision-exact, work re-priced" (the attack release memo's own standard: its
   v_wdiff "a warmer cache; the work is re-priced, the decision not") and test digests at scale; (ii) a pricing
   CONVENTION in the release itself: a held pass is priced as the payer's own line (snapshot counters around each held
   pass, restore, add the own line's work) -- then fold and no-fold charge identically by construction, but the release
   arm's own pricing changes (a play change vs the current release; needs its own A/B + GT, and it hides the held
   passes' real CPU from the priced ceiling).
   CPU (v2, noshadow -> shadow, 20 games/deck, noisy 2-slot lane): CMC -0.7%, Selesnya -1.4%, Fungus +0.7%, EDF +2.0%,
   Elves +1.8% (no pain source: noise), Melira +4.2%. Cost split: copies 211 ms (448K, 0.47 us each), held payments
   478 ms (72K, 6.6 us), compares 77 ms; folded 22,738 x 44.7 us (mean pass 0) = ~1.0 s saved. **Net about neutral:
   the shadow as designed does not make the release faster.** Not-folded breakdown: budget = 8,798 lines, ALL with
   `budgetbind` reads+preads (PricedExceeded polls), 1,772 also gw/dw; uncovered 5,306; dead 32,432 (36K unequal held
   payments; pass 0 genuinely differs on 52K/117K).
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

## Running jobs (2-slot lane, queued behind other sessions' jobs at handoff)
* PID 2505767 `box_lane ... v2px.sh` -> `build/scratch/payer-life4/v2px.{out,err}`, DONE marker `v2px.DONE`.
  Read: `python3 logs/payer-life/shadow_compare.py build/scratch/payer-life4/v2px.out` (units equal => 3b confirmed).
* PID 2507388 `box_lane ... v3.sh` (mtg.sh4, kind=ckpt) -> `v3v.{out,err}` (VERIFY: `[life-shadow] ... verify n= BAD=`,
  BAD must be 0) then `v3.{out,err}` (live, both arms); DONE marker `v3.DONE`. Read `grep '^\[life-shadow' v3v.err v3.err`
  and `shadow_compare.py v3.out` (digests, units, CPU noshadow vs ckpt). In ckpt mode `shadows` = recorded payments,
  `equal/unequal` = pass-0 checkpoint matches, `folded` = pass 0 stopped early, `copy ms` = post-board copies.

## Remaining, in order
1. Read v2px (priced ceiling as the units cause) and v3/v3v (ckpt: BAD=0? units? CPU?).
2. Pick ONE kind (or neither) on the numbers; DELETE the loser and the `MTG_LINE_PAYER_LIFE_SHADOW_KIND` selector (no
   dead levers). If neither saves CPU, delete both and report the release cost as what the release genuinely needs:
   pass 0 on lines that differ (52K of 117K pass 0s here), passes 1/2, LifeRelBetter (~0.5 s / 120 games).
3. Resolve the work-pricing question (3b) -- (i) or (ii) is a USER call if (ii) changes the release's pricing; surface it.
4. Rebuild (`./build.sh` via the lane), regenerate `s1.json` (`logs/payer-life/make_shadow_manifest.py`, arms pinned
   explicitly now), run `s1.sh BIN` under the big lock (shared with other streams: it queues) -> identity (51 decks x 40,
   3 cost decks x 300; digests AND units) + per-deck CPU (off / noshadow / shadow, 300 games x 6 decks).
5. `cen.sh BIN` (census, same lock): DOMINATED-LIFE on light+heavy vs census1227's 10,411 (the -84% should hold: the
   fold is play-identical), and Melira with `MTG_ORACLE_DOM_REVEAL_LIFE=0` vs default (task 4's effect).
6. Build + run the life unit suite (`./build.sh release -- --target mtg-test` via the lane; run
   `mtg-test -tc='*life*,*Aura*'`); the new case is "life release shadow: the fold changes no applied line".
7. Report section 12 in `logs/payer-life/report.md`; per-deck CPU table (before the check / after / release off), identity,
   census. The USER then picks ON everywhere vs 1v1-only (`MTG_LINE_PAYER_LIFE_1V1_ONLY`); do not pick for them.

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
