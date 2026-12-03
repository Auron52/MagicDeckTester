# beasts-payer handoff (2026-12-03, agent 1 -> fresh agent)

Task (from the coordinator): decide whether the walk's "payable" for {Utopia Sprawl -> Stomping Ground, Garruk's
Harbinger} on the Beasts T4 board is a PAYER bug; if so fix per `.claude/skills/mtg-rules.md`, add a unit test, build
only via ./build.sh (`--target mtg-test` for tests), run unit tests; do NOT run smoke (parent lands). Say whether the
deleted colour checks (SPWF colour half, ef-total colour half; see docs/design/beasts-keepgen-cpu-cuts-2026-12-02.md)
would now be sound. Box: small lane only (`bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- <cmd>`), never `timeout`,
no `rg`. Push wip/beasts-payer only, never the shared branch. Hand off past ~250K context.

Worktree: /workspaces/MagicDeckTester/.claude/worktrees/beasts-payer, branch wip/beasts-payer (from wip/beasts-cost
203ae31e5). build/ -> /workspaces/MagicDeckTester/build/wt/beasts-payer. Scratch: /workspaces/MagicDeckTester/build/scratch/beasts-payer/.
No jobs running.

## Established (with evidence)

1. THE GAME: Beasts smoke d5, seed 1028, game-index 27 (`beasts_smoke_d5_s1001` gi=27). The board is a T4 SEARCH
   WORLD, not the executed game (the real T4 board differs: Sprawls on Stomping Ground #39). Board: Forest #12 tapped
   (Utopia Sprawl #46,#47, green), Contested Cliffs #5 tapped (Wild Growth #50,#52), Stomping Ground #40 untapped,
   Garruk Primal Hunter, Beast token, Krosan Warchief, Kaheera; {C} floating; hand Utopia Sprawl + Garruk's Harbinger
   (Warchief: {G}{G}). By the rules this pair is NOT payable: green supply is Stomping Ground's one {G}; Sprawl's bonus
   (CR 605.1b triggered mana ability) only rides a tap of the host made while Sprawl is on it, and Stomping Ground is
   the only source for Sprawl's own {G}. {C} pays no coloured pip (CR 106/107.4). So the colour checks were RIGHT.
2. IT IS A PAYER BUG on the shipped path. HEAD+detector run (TapForCostDirect `[cdiag]`, below) logged 40 payments in
   that game where a floating {C} paid a coloured bill with no generic: {G} for Utopia Sprawl (line hold {1}{G}{G}{G}
   or {1}, Stomping Ground held tapped as the Aura's host) and {G}{G} for Harbinger (cre=1, line {1}).
   Old dbgcol trace (scratch rep/seq.txt line ~266222): `pay Utopia Sprawl {G} float c1 ... aura target=40 reserved=40`
   then `pay Harbinger float c0 avail *2` -> the {C} paid Sprawl's {G}.
3. NOT the mana cache: MTG_MANA_CACHE=0 still 15 mismatches; MTG_MANA_CACHE_VERIFY=1: 0 stale hits.
4. ISOLATED unit calls do NOT reproduce (the two tests appended to test/unit/test_beasts_cards.cpp pass: bare
   TapForCostDirect {G} with lines {}, {1}{G}{G}{G}, {1}, {G}{G}{G}; and EnumerateMainPlans has no pair). So the bug
   needs in-game thread-local context (prepay record / plan traits / line seq), not just the board.
5. THE TRACE (rep6/err.txt, first [cdiag] = Harbinger {G}{G}, cre=1): outer OnceImpl float drain leaves {G}{G} with
   c1 (correct); a NESTED TapForCostSharedOnceImpl re-entry with the same cost then drains c1 -> remaining {G}. The
   only self re-entry is ManaPayment.cpp ~4885: `if (!credit_retry && PrepayWildDeferOn() && pwt_gen0.HeldTotal() > 0
   && <coloured pips>) { credit_retry = true; TapForCostSharedOnceImpl(...) }` (MTG_PREPAY_WILD_TRUE / defer). Under
   credit_retry, `WildTrueCreditScope _credit(credit_retry || t_float_only)` around SpendFloatingTowardCost (~2228).

## Hypothesis

A stale/foreign `prepay_wild_true` record (HeldTotal()>0) on the scratch board arms the credit retry, and the credit
mode of SpendFloatingTowardCost (SpellEffects.h ~54042, the `t_wild_true` branch / t_wild_true_credit_allowed) lets a
{C} unit (or a phantom record unit) pay a {G} pip. Check: PrepayWildTrueLoad stamp vs the scratch board's turn/phase;
what the record holds on this board; whether credit mode can spend `colorless`.

## Remaining, in order

1. Print `state.prepay_wild_true` (+ its stamp) and the cost inside the nested call (extend the `[cdtrace]` lines in
   ManaPayment.cpp: `after float drain`), rerun the repro, confirm the credit retry is the culprit.
2. Fix per mtg-rules (a {C} unit/record unit must never pay a coloured pip; a record must be honoured only in its
   stamped turn+phase). Make the unit test reproduce it (set the same prepay_wild_true record on BeSprawlHarbBoard),
   then strip ALL TEMP DIAG code (TurnSolver.cpp: `MTG_TMP_AURAPAY_DIAG` blocks in SeqWalkFixedOrder and
   TapForCostDirect; ManaPayment.cpp: `CdTrace` struct + 4 `_cdt` lines + the `after float drain` print).
3. `./build.sh release -- --target mtg-test` in the lane; run the unit tests. Rerun the repro: no `[cdiag]`.
4. Report: which smoke decks could move (any deck whose prepay records `wild_true` units -- check
   PrepayWildTrueOn/DeferOn users); whether the ef-total / SPWF colour checks are now sound (rerun the dbgcol-style
   verify on gi=27 after the fix: expect 0 mismatches), noting they were worth ~0.45% and SPWF's was net-negative.

## Repro

```
cd /workspaces/MagicDeckTester/.claude/worktrees/beasts-payer
bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- env MTG_RSS_CAP_GB=4 MTG_TMP_AURAPAY_DIAG=1 \
  /workspaces/MagicDeckTester/build/wt/beasts-payer/Release/mtg decks/Beasts/Beasts.cod \
  --profile decks/Beasts/Beasts.profile.json --seed 1028 --game-index 27 --games 1 --depth 5 --budget-ms 20 \
  --threads 1 2> err.txt > out.txt     # ~2 min; grep '^\[cdiag\]\|^\[cdtrace\]' err.txt
```
(MTG_DBG_SEQ=1 adds the walk trace -- huge; filter with awk as in build/scratch/beasts-payer/rep2.sh.)
The original verify binary is build/scratch/beasts-cost/bin/mtg-dbgcol (+ MTG_EF_TOTAL_CEIL_VERIFY=1
MTG_SPWF_SUPPLY_VERIFY=1 gives the 15 MISMATCH lines on this game).

## RESOLUTION (agent 2, 2026-12-03): NOT a payer bug -- the hypothesis is refuted

Instrumented the record on re-entry (rep7, `build/scratch/beasts-payer/rep7/err.txt`): on the flagged board
`prepay_wild_true` is LIVE, not stale -- stamp=21 == PrepayCStampNow (T4 main 1), gheld[G]=2, gtot=1 == float total.
Its writers in the same lineage: Krosan Warchief {2}{G} drained a float of {G}x5 {C} (Forest under two green Sprawls
+ Contested Cliffs under two Wild Growths) with its generic taking {G}{G} (the {C} held back), leaving {G}{G}{C}
(gheld G=2, gtot=3); then Kaheera (Cat Beast, Warchief-reduced to {G}{G}) took {G}{G} -> float {C}, gtot=1.
The credit retry's give-back (SpendFloatingTowardCost step 2b, MTG_PREPAY_WILD_DEFER, default ON) re-assigns the
Warchief's generic to the {C} that was in that float all along and hands the freed {G} to the new pip. That is a legal
alternative payment (CR 601.2g-h, 106.1b), so the board IS payable: Warchief {C}{G}+{G}, Kaheera {G}{G}, Sprawl {G}
from the float onto Stomping Ground (a Forest, green chosen), Stomping tap -> {G}+{G} (CR 605.1b) -> Harbinger {G}{G}.
8 mana of 8, 6 green pips of 7 green. The earlier "one green source" analysis missed the reassignable generic.
=> The deleted colour pre-checks (SPWF colour half, ef-total colour half) were UNSOUND: they ignore DEFER credits.
No engine change; diagnostics stripped (src identical to 203ae31e5); the two board tests were rewritten to pin the
credit semantics (credit live -> payable; no credit / gtot changed / stale stamp -> not).
