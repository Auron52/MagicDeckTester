# Line payer step 1b: live line backtracker (2026-12-24)

Branch `wip/line-payer-20261224`. Commits c0bcbe4de, d8764a9b9, 551b9c991 (+ this report).
Flags: `MTG_LINE_PAYER=1` turns the live backtracker on in SEARCH and REAL play; `MTG_LINE_PAYER_ROLLOUT=1` also
turns it on inside beyond-horizon rollouts (USER: split to start). Both default OFF.

## What is live, and where
- **The one applier.** `ApplyPlanDirect` (TurnSolver.cpp) is now a wrapper over the old body (`ApplyPlanDirectOnce`).
  In an eligible frame, when a cast is dropped for mana (HookA), the backtracker runs the lazy generic enumeration over
  the earlier casts' payments (payer's own choice first), and if it finds payments under which the dropped cast is
  payable it throws `linepay::Restart`. The wrapper rewinds to its entry snapshot (state, breakpoint, passive events,
  drop counters, sinks, loggers) and re-runs the apply with those payments PINNED (`PinPay` applies the recorded payment
  only if the card/board key still matches; otherwise the payer pays as today = "stale"). Every cast is replayed for
  real by the one applier; the delta model is used only to propose. Search, rollouts and real play
  (`ApplyPlanLive`) all go through it.
- **Eligibility.** Not in a non-restartable context, not in a beyond-horizon rollout unless the rollout flag is on (real
  board is always eligible), no captured breakpoint snapshot, at least 2 casts. Past a breakpoint the payer pays as
  today (USER ruling: a line payer does not replace smart payment on smaller lines).
- **Never permutes cast order.** Order-needed failures are counted, not searched (USER: "I don't want to search every order").
- **CPU cuts.** (1) lazy best-first enumeration (`GenEnum::Next`) instead of eager generation; (2) arrival-aware
  rest bound (`ArrivalColours`: colours a later land/rock in the line can still bring). (3, lp2) frames that cannot
  restart record nothing (digest-identical, -6..-9% of the overhead).
- **Budget.** Caps (`CapsOn()`) only apply under a finite budget; at `--budget-ms 0` nothing is refused. Work is
  charged to `workctr::kPay` like the payer's other work. No unbudgeted-only gating.
- **Not done (next step):** the payability walks (`SubsetPayableAsExecutedImpl`, `SeqWalkFixedOrder`,
  `OrderPrepaysWholeTurnImpl`) and continuation sections (`BindContinuationLineSeeds`). Applier first, per the brief.

## Tests
- New `test/unit/test_line_payer.cpp`: stranded Remote Farm (Sol Ring > Righteous Valkyrie > Lightstall Inquisitor,
  Seraph Sanctuary, every line-keep rung pinned off). Flag off: Lightstall stays in hand. Flag on: cast, both in search
  `ApplyPlan` and real `ApplyPlanLive`, same board. Negative control without Sanctuary still drops. 2/2, 136 assertions.
- Full unit target (mtg-test.lp2): 5405/5405 pass flag off.
- With `MTG_LINE_PAYER=1` 4 test cases fail, all PINNED-DEFECT blocks that assert the drop with the old rungs switched
  off, which the backtracker now repairs: test_angels_cast_order.cpp:358 (LINE_SPARE_TIGHT/KEEP_ROCK/KEEP_CRIT off),
  test_mana_oracle.cpp:313-316 (Eldrazi Displacer APPLY-DROP; PAY_SHRINK/PREPAY_COLOURS/PAY_REFINE/LINE_KEEP_CRIT off),
  test_niv_payment_holes.cpp:239-240 (PREPAY_FLOAT_POOL/LINE_KEEP_CRIT_MULTI/FILTER off), :385-387
  (RAMP_FEED_ROUTE/LINE_KEEP_ROCK/LINE_KEEP_SEQ_WALK off). These are the first evidence of which rungs it subsumes.
- Scenarios: 796/796 pass in each arm (off, live, live+rollouts).

## Byte identity, flag off
Corpus (13 decks x 40, seed 7310001): flag off and probe-only are digest-identical to the step-1a binary. lp2 (frames
that cannot restart record nothing) is digest-identical to lp1 in all three arms.

## CPU (corpus, user s)
| arm | lp1 | lp2 |
|---|---|---|
| off | 612.5 | 569.6 |
| live (search) | 675.5 (+10.3%) | 617.4 (+8.4%) |
| live + rollouts | 712.8 (+16.3%) | 652.2 (+14.5%) |
(step-1a probe was +24-26%.) Held-out block 1 (6000 games, lp1): +7.45% search-only, +5.91% with rollouts (box noise
about +-7% between runs). The remaining overhead is mostly the entry snapshot and recording, not the backtracker
itself (~103 s of ~825 s on block 1).

## Held-out A/B at shipped play settings (same binary, flag off vs on)
15 decks x 400 per block, `MTG_PGO=0`, mean turn with unwon = 9.

### Block 1 (seed 8100001, binary lp1)
| deck | off | search-only | fast/slow | search+rollouts | fast/slow |
|---|---|---|---|---|---|
| accomplished_alchemist | 4.8800 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| bruna | 4.7775 | +0.0000 | 0/0 | +0.0025 | 0/1 |
| burn | 4.3400 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| elves | 4.1775 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| five_colour | 4.7625 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| hinata | 5.3875 | +0.0000 | 0/0 | -0.0075 | 2/0 |
| jumbo_cactuar | 4.0850 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| maze_s_end | 5.3775 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| nivmizzetcombo | 4.5600 | +0.0000 | 1/1 | +0.0025 | 1/2 |
| sea_creatures | 5.7475 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| selesnya_lifegain | 4.5625 | -0.0025 | 1/0 | -0.0025 | 1/0 |
| shades | 5.3300 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| stompy_surprise | 4.0750 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| unpredictable_cyclone | 4.6800 | +0.0000 | 0/0 | -0.0025 | 1/1 |
| walls | 4.5950 | +0.0000 | 0/0 | +0.0000 | 0/0 |
| ALL (6000) | 4.7558 | -0.0002 | 2/1 | -0.0005 | 5/4 |
Work units: +0.06% (search-only), -0.02% (with rollouts). CPU +7.45% / +5.91%.

### Block 2 (seed 8200001, binary lp2), search-only
| deck | off | delta | fast/slow |
|---|---|---|---|
| selesnya_lifegain | 4.4875 | -0.0025 | 1/0 |
| every other deck | | +0.0000 | 0/0 |
| ALL (6000) | 4.7552 | -0.0002 | 1/0 |
Work units -0.04%, CPU +5.09%.

### Block 2, search + rollouts
| deck | off | delta | fast/slow |
|---|---|---|---|
| bruna | 4.8675 | -0.0050 | 2/0 |
| nivmizzetcombo | 4.5425 | +0.0025 | 1/2 |
| selesnya_lifegain | 4.4875 | -0.0025 | 1/0 |
| unpredictable_cyclone | 4.7900 | -0.0050 | 1/0 |
| every other deck | | +0.0000 | 0/0 |
| ALL (6000) | 4.7552 | -0.0007 | 5/2 |
Work units -0.32%, CPU +11.48% (block-2 user s: off 9,505, search-only 9,995, with rollouts 10,605).

### Pooled, 800 games per deck (net turns, + = slower)
| deck | search-only | search + rollouts |
|---|---|---|
| bruna | 0 | -1 (2 faster, 1 slower) |
| hinata | 0 | -3 |
| nivmizzetcombo | 0 (1 faster, 1 slower) | **+2** (2 faster, 4 slower) |
| selesnya_lifegain | -2 | -2 |
| unpredictable_cyclone | 0 | -3 |
| all other 10 decks | 0 | 0 |
| ALL (12,000) | -2 | -7 |

## Slower-game recoveries (`--depth 8 --budget-ms 0`, on arm)
Block 1: search-only niv gi310 4->5 recovers (turn 4 = off). Search+rollouts: bruna gi134 6->7, cyclone gi220 4->5,
niv gi200 5->6, niv gi310 4->5 all recover (on arm reaches the off turn at d8 b0: 6, 4, 5, 4).
Block 2: search-only had no slower game. Search+rollouts: niv gi163 4->5 and gi370 4->5 both recover (turn 4 at d8 b0).
Every slower game in both blocks and both arms recovers.

## Oracle cross-check (6 decks x 20, `MTG_MANA_ORACLE=2`)
Probe arm: every class identical to step 1a. Live arm: **APPLY-DROP 43 -> 15**; APPLY-DROP-ORDER 47 unchanged (order is
never permuted); CONTINUATION-DIFFERS 110 -> 118 (per-plan diff: only 2 new entries, both elves gi1 T3 plans that do
not exist in the baseline because the game diverged); DROP-COVERED 285 -> 284; all other classes identical. Nothing new
in any class on a shared plan. `oracle_xcheck.py` now pairs X spells on `Card(xN)` (`XMatches`); live arm: realised
pairs with neither APPLY-DROP nor PHANTOM (probe arm: realised x APPLY-DROP 3).

## Extra-search sites (USER: list each, with firing rate and cost)
1. **HookA backtracker at an applier mana drop** in an eligible frame. Block 1 search context (drops / restarts / stale
   pins): alchemist 22,420/6,681/39; bruna 206,966/3,229/581; elves 67,376/2,944/424; five_colour 487,595/16,742/9;
   hinata 8.73M/3,613/333; niv 624,440/9,006/408; selesnya 10,566/2,790/0; walls 163,913/5,697/0; cyclone
   6.83M/5,037/1,188 (termination guard 4); maze 287 restarts, stompy 213, jumbo 70, shades 6, sea 2, burn 0. Real play:
   46 restarts from 1,375 real drops. Cost ~103 s user over 6,000 games.
2. **Lazy generic enumeration** inside (1): best-first, stops at the first payable proposal; arrival bound prunes.
3. **Restart re-apply**: one extra apply of the frame per restart (~56K restarts / 6,000 games). Included in the CPU above.
HookB (payability) is probe-only; no walk runs the backtracker yet.

## Line-keep "last" firings (activation / later phase)
Sample of 2,455 of the 3,035 (niv 1,716, alchemist 511, cyclone 216, elves 12). ~97% sit on a cast that opens a
breakpoint (Ponder, Preordain, Stroke of Genius, Brainsurge, Tandem Lookout, Gitaxian Probe, Brainstorm): the line goes
on in a nested continuation apply after the draw. To cover them the backtracker would need cross-frame lines (the parent
frame's casts plus the continuation's, restarting at the outer apply). That conflicts with the USER ruling that past a
breakpoint the payer pays as today, so it stays a later-phase rung unless the USER decides otherwise. ~2.5% protect an
activation (Generator Servant sac, Wirewood Lodge, Signet): needs activations in the line. No rung deleted.

## Recommendation
- **Search-only arm (`MTG_LINE_PAYER=1`) meets the bar** on 12,000 held-out games: no deck net > 0 (niv 1 faster /
  1 slower = 0, selesnya -2, everything else unmoved), the one slower game recovers at d8 b0, work units flat, CPU about
  +5..+8%. It repairs 28 of 43 oracle APPLY-DROPs and breaks nothing in any other class. Recommend adopting it as the
  default (USER decision), then running the walks and continuation sections behind the same flag.
- **Search + rollouts arm** is net better overall (-7 turns) but **nivmizzetcombo is net +2** (2 faster, 4 slower over
  800), so it does not meet "every deck net <= 0". All six slower niv games recover at d8 b0 (see the recovery section), so
  they are horizon noise, not lost lines; it also costs about twice the CPU of the search-only arm on niv/elves
  (+23..+31%). Recommend keeping rollouts OFF for now (the USER's split), and revisiting once the walks land.
- **First rungs to delete** (after adoption, one at a time with a regression check each, per the convergence ruling):
  the line-keep crit modes (LINE_KEEP_CRIT / _CRIT_MULTI), LINE_KEEP_ROCK, LINE_KEEP_SEQ_WALK, LINE_SPARE_TIGHT,
  then PREPAY_FLOAT_POOL and RAMP_FEED_ROUTE: each is switched off in a pinned unit block that the backtracker now
  repairs on its own. The line-keep "last" mode stays (breakpoint lines and activations are outside the line).
- **Remaining CPU** is mostly the per-apply entry snapshot and pin recording rather than the search; the next cut is
  to skip the snapshot in frames that cannot drop (e.g. every cast in the plan already affordable from the untapped
  pool), not yet measured.
