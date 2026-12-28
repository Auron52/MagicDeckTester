# Set7 fix group `vote`: the K=8 sampled-world vote and its tie rules

Agent s7fix-vote, 2026-12-28. Inference only: no builds, no engine runs, no unit-test runs. Every changed file passed
`g++ -fsyntax-only` (flags from ctl-int11's compile_commands.json). Base: `origin/wip/duel-fetchfix` 4ed09bb76 (the
int12a binary). Branch: `wip/s7fix-vote`.

Inputs: `logs/duel/set7-review/VERIFY-int12a.md` (check 1 FAIL), `EE-Stompy.md`, `Merfolk-Stompy.md`; traces in
`build/scratch/duel/set7/trace/` and `build/scratch/duel/int12a_rep/trace/`.

## 1. A plan that drops a declared cast keeps a tie (verification check 1) -- FIXED, two sites

### Mechanism

The verify note's inference ("each world's own proposal paid Brainsurge was never delivered") is right about the result.
Its premise needs one correction: at S7__Cyclone__Merfolk__00 r3 seq 43 (int12a), seven of the eight worlds found NO
winning line. A no-win full-line search returns no line, so those worlds proposed nothing (`<none>`). Only world 2
proposed anything. Its own search found `win T9` with the Lounge variant `#lsp3 #lsa-2` (Xander's Lounge fetched
tapped, Brainsurge unpaid) as the FIRST root option to reach T9. Every later option reads "no better than T9".

The defect is in FSLineWin's root loop (`TurnSolver.cpp`, FSLineWinBody):
- It keeps the first plan to reach a win turn.
- It searches every later plan with the strict cut `best - 1` (`cut_best()` -> `FsChildCut`).
- So no twin can TIE the incumbent. A crack-first twin that fetches an untapped land and pays Brainsurge could reach T9
  too, but it was cut at "no better than T9" and never compared.
- MoveOrderPlans orders by declared value, so the plan that declares Brainsurge without paying it (v=401) sits ahead of
  honest plans.

The previous fix's `MTG_DROPPED_LOSES_TIE` lives only in SolveWithLookahead's candidate loop, which this route never
reaches. The vote (AIEngine NC-K block) had no cost key either: its exact-tie order was the land key, then candidate
order.

The verify note's second case is S7__Cyclone__Stompy__02 r2 seq 23. Eight candidates tie exactly at
`nw nw T5 nw nw T5 nw nw`. Candidate 0 cracks the Tarn for an untapped Steam Vents, pays 2 life for it, and declares
an unpayable Seething Song. It beat `<pass>` (candidate 1) on candidate order alone, at 3 life for nothing.

### Fix

**(a) FSLineWin pass root** (`MTG_FS_DROPPED_LOSES_TIE`, DEFAULT ON, `=0` restores the old loop):
- At a pass root (`bp_root`, `g_fsline_nest == 0`), each root apply's `g_dropped_cast_count` delta is recorded. That
  covers the main apply, and for a breakpoint node child, the shared prefix plus its own resume.
- While the incumbent's apply dropped a declared cast, a plan whose apply dropped none is searched with the INCLUSIVE
  cut (`cut_best()` returns `best + 1`, the same mechanism as the ID-hint static tie). An equal win turn then replaces
  the incumbent (`drop_tie_wins`).
- This is order among equal win turns only:
  - a strictly better line still wins;
  - a dropping plan is kept when no clean plan ties it;
  - nothing is removed.
- Cost: the inclusive searches made while a dropping incumbent holds the root. Once a clean plan ties, the strict cut
  is back.
- Not covered:
  - a this-turn kill or an in-horizon verified win still returns at once (a verified win is a win);
  - the deferred breakpoint and group waves keep their strict test.
- **Classification:** a play change (tie order). It removes no line at any budget and is inert when no root plan drops
  a cast.

**(b) The vote's exact-tie order** (`nck::CostTieKey`, NcK.h). Within an equal land key (`LandTieKey`, unchanged), two
keys apply in this order:
1. `MTG_NCK_DROPPED_LOSES_TIE` (DEFAULT ON): a candidate whose root apply dropped a declared cast sorts after one that
   made every cast. This is the vote's twin of SolveWithLookahead's `MTG_DROPPED_LOSES_TIE`.
2. `MTG_NCK_WASTED_LIFE_TIE` (DEFAULT ON): a candidate that spent our life and did nothing with it sorts after one that
   did not (`nck::WastedLife`). "Did nothing" means: life lost > 0, no spell cast, and no declared action besides casts,
   the land and fetch cracks. This is the "paid shock whose life buys nothing" rule. It covers:
   - a crack-and-pay with nothing cast, against the pass;
   - a paid hand shock with nothing cast, against its tapped twin (both play the land, so the land key ties).

   It is deliberately narrower than the USER-owned `MTG_DUEL_LIFE_TIE`, which ranks ANY life spent. See the question at
   the end.

The keys read the candidate's line: `SearchLine::root_drops / root_life_lost / root_casts` (new fields, TurnSolver.h).
- FSLineWin stamps them from the root plan's own apply.
- -1 means not measured: a wave variant took the root, or another route built the line. That reads as "made every
  cast" (the old order).
- `PassLine` reads 0 / 0 / -1, so the idle pass is never "wasted".
- This is order among exact ties only. A difference in samples won or mean win turn always decides first. Every
  candidate is still scored.

### Expected change

- **seq 43 (Merfolk__00 r3):** world 2's own search keeps a crack-first variant that pays Brainsurge, if one reaches T9.
  The vote then plays it as the lone proposal.
  - If no paying twin reaches T9, the unpaid variant still plays. That would be a genuine result under the current
    objective, not a tie defect.
- **Stompy__02 r2 (int12a seq 23):** `<pass>` (key 0) beats candidate 0, whose key is 3 (dropped + wasted). The Tarn is
  held.

### Repro (combined build)

- S7__Cyclone__Merfolk__00, round 3, A main 1. Use `MTG_NCK_TRACE=1`, plus `MTG_DUEL_STOP_AFTER_ROUND=3` if your
  runner has it.
- Look at world 2's `[fd]` pass list: a `win T9` option without the tapped Lounge should replace the `#lsp3 #lsa-2`
  variant, or the list should show that no paying twin reaches T9.
- The played step casts Brainsurge, or at least does not fetch a tapped land in front of an unpaid Brainsurge.
- S7__Cyclone__Stompy__02, round 2, A main 1: `<= PLAYED` on `{<pass>}`, and no Steam Vents payment.

## 2. Bound cuts labelled "not playable on every world" -- FIXED (viewer/trace data only)

**Mechanism:** the vote table label (AIEngine.cpp, the `fd_vote` loop) tested `absent || cline[c].phases.empty()`
before `bounded[c]`. A bound-cut candidate is never handed a line, because the PassLine / `prop_lines` fill requires
`bounded[c] == 0`. So every bound cut read "not playable".

**Fix:** the labels now read:
- `absent` -> "not playable on every world";
- the bound -> "dropped by the sound bound";
- no line -> "dropped: no line to play";
- a re-scored candidate (item 3) also gets "(re-scored at a larger budget on world k)".

**Classification:** no play change.

## 3. One no-win world flips the vote (EE__Stompy__01 seq 28, Stompy__EE__01 seq 25) -- budget side FIXED, mechanism needs one replay

### What the traces show (set7)

At seq 28 (B = Stompy, r3), the cast line is candidate 1, `{Turntimber/back + Archdruid + Llanowar}`:

| world 0 (the side's own view) | result |
|---|---|
| own unrestricted search, pass 5 (d5, no leaf) | `<pass>` win T7 (the cutoff); every elf line "no win" |
| restricted to candidate 1 | no win at d1, d2, d3, d4, d5, and then at d5/rollout |
| every one-elf line, restricted | win T8, at d5/rollout (or d4/rollout) |
| Turntimber alone, restricted | win T8, at d3/d4/d5 rollout passes |

On worlds 1-7, candidate 1 wins T4-T5. The vote:

```
cand 0 {<pass>}  T7 T5 T4 T5 T6 T7 T5 T5          <= PLAYED (8/8)
cand 1           nw T4 T4 T4 T4 T5 T4 T4           (7/8)
```

- A d5/rollout pass that finds no win by T15, after adding two mana elves, while every one-elf line and the pass win
  in the same world, is not credible play.
- Its likeliest cause is budget. In the restricted search the leafless ladder runs d1..d5 first, then the rollout
  pass at d5.
  - A larger board is a larger tree (more attackers per combat, more mana, more castable subsets), and a rollout pass
    the budget cuts returns no-win: "a cut rollout only ever returns a no-win" (SolveWithLookahead's pass ceiling, and
    the FIT ladder's 25x overrun allowance).
  - The one-elf lines ran SEVERAL rollout passes (d3/d4/d5), so they were cheaper per pass. Candidate 1 ran exactly
    one (d5), which is consistent with that pass being cut.
- The same class was root-caused on `wip/duel-deathrank` (docs/design/duel-death-rank.md, "FIT allocation artefact"):
  per-world win turns are compared across fidelities and budgets.
- **Ruled out:**
  - **Budget exhaustion ORDER inside the decision.** The most-proposed candidate is the bound's leader and is scored
    FIRST on every world, so candidate 1 on world 0 was the first restricted search after the own searches.
  - **The opponent forecast reacting to our new elves.** The forecast is made BEFORE our turn. Its hits
    (`ForecastHit`) name our permanents as they were then, so a creature cast this turn is never a forecast target
    (DuelChannel.h ForecastBase).
- **Not ruled out:**
  - the priced decision ceiling (`decisionwork::PricedExceeded`, X=100) tripping during the K stage. It is one decision,
    so a trip starves every later search. In seq 28 later searches still found wins, so it did not trip there.
  - a genuine in-model effect of the standing attack policy on the larger board. Its combats are the provider's
    heuristic, not searched.

### Fix: the deciding-cell re-score

Flag: `MTG_NCK_RESCORE_NW`, DEFAULT ON, `=0` off. Knobs: `MTG_NCK_RESCORE_MULT` (4) and `MTG_NCK_RESCORE_CELLS` (2).

After the score pass and the completeness rounds, `nck::RescoreTargets` lists the no-win cells that DECIDE the vote. A
cell qualifies when its candidate:
- is not the current pick;
- is fully scored and playable everywhere;
- has at most `CELLS` no-win worlds;
- has a best case (those worlds a win this turn) that would beat or tie the pick.

The rules:
- Up to two such candidates per round (best best-case first), and two rounds.
- Each cell is searched once more by the same restricted search at `MULT` x the decision budget (`eval(c, k, mult)`:
  SearchBudget and the hybrid's `budget_ms` both scaled).
- A win replaces the no-win. Anything else keeps the old value, so a value only moves toward what a larger budget finds.
- Never at an unlimited budget.
- `<pass>` is never removed.

Cost is at most 2 rounds x 2 candidates x 2 cells x 4 budgets. It is zero when no single outlier world decides the
vote. `[nc-k] ... rescored=N` on the summary line counts it, and `[nc-k]   rescore cand c k=K xM: old -> new` traces
each cell under `MTG_NCK_TRACE`.

**Classification:**
- A re-pricing (the GOOD shape of the budget rule): inert at unlimited budget, monotone in budget below it, removes
  nothing.
- A play change: it needs the usual held-out A/B on the duel set.
- It is the narrow sibling of the deathrank branch's `MTG_NCK_COMMON_FIDELITY` (default OFF, ~2.9x K-stage cost). That
  lever re-scores every candidate below a world's deepest fidelity. This one re-scores only cells that can change the
  pick.

**It cannot fix:**
- an in-model no-win;
- the FIT shape where more budget only deepens the leafless probe and leaves the rollout pass shallow (the deathrank
  doc's MBurn case).

In seq 28 the probe had already reached the depth cap (d5 = `depths[0]`), so extra budget goes to the d5 rollout pass.

**Repro:**
- S7__EE__Stompy__01 round 3 B main 1 (and S7__Stompy__EE__01 round 3 A main 1), with `MTG_NCK_TRACE=1`.
- Expect `[nc-k]   rescore cand 1 k=0 x4: 16 -> T` (seq 25: cand 0, k=6).
- If T <= 15, the artefact is confirmed and fixed: candidate 1 has 8/8 and beats `<pass>` on mean win turn, so
  Archdruid + Llanowar is cast.
- If it stays 16, it is in-model. The next step is the restricted world-0 line with `MTG_FSW_LINE=1 MTG_FSW_TURN=3`
  (the d5 tail cast for cast) against the one-elf line's T8.

**Merfolk-Stompy finding 3:**
- **Game 6 seq 27** (`{Vial Master + Mistbinder}`): `T5 T5 T5 T5 T5 T4 nw T5` against `{Master}` at all wins. This is
  the same shape (one no-win world, best case beats the pick), so the re-score covers it.
- **Game 4 seq 9** is NOT this class. Its candidates differ in the LAND (Turntimber tapped vs Forest + dork), not by
  a superset, and world 6's T3 is a win, not a no-win. Nothing here changes it.
- "A pass that scored one option never compares siblings" is the FSLineWin strict-cut behaviour of item 1. A clean twin
  now competes only against a dropping incumbent. A general superset rule ("a superset never scores worse") is a
  valuation heuristic that is false against sweepers, so it was not added.

## 4. All-in attacks into a lethal crack-back with no search record -- not a vote defect; the fix exists, unintegrated

**Path** (S7__Stompy__Merfolk__01 seq 43; S7__EE__Stompy__01 seq 105):
1. All 8 worlds found no winning line, and the play fell to the no-win choice.
2. The attack was declared by `AIEngine::DeclareAttackers` -> `DeclareAttackerIndices` (Combat.cpp) ->
   `DecisionProvider::AttackWith` per creature. That is the standing attack exemption.
3. On a duel side, AttackWith's only hold is `ctrlblock::HoldBackAttacker`:
   - It holds back attackers the defender's block rule would kill for nothing...
   - ...unless its clock projection (`ProjectAttack`: "every candidate attacks now, every survivor keeps attacking")
     kills within 3 swings, or within 4 combats with light attrition.
   - That projection never models the defender's crack-back between our combats. A 20-power Merfolk board against our
     tapped team is invisible to it.
4. The attack was never a search branch, so it has no why record.

**Fallback vs objective:**
- **The fallback defect:** the attack set is the provider's heuristic, never searched.
- **The objective part:** even with "hold" offered, the no-win plateau ranks a line that dies on the opponent's
  notional turn as `kInvalid`, the same as one that survives. It needs `MTG_DUEL_DEATH_RANK` to prefer survival, and
  theme 1 (win%) to weigh it properly.

**The fix already exists, ruled ON by the USER, and is not in int11 / int12a:**
- `MTG_DUEL_ATTACK_HOLD` (the searched attack-hold fan, TurnSolver.cpp AppendSubdecisionAxes "DUEL: ATTACK vs HOLD TO
  BLOCK").
  - USER D-6, 2026-12-26: "I think we want a search for this pretty much regardless. Then the question is just how
    much we prune this."
  - It is DEFAULT ON on `wip/duel-ahprune` 61dc2f1a3. That branch's A/B was queued as bigq `21-ahprune`.
- `MTG_DUEL_DEATH_RANK`.
  - USER D-7: "Yes, staying on seems to make sense here. We should try to survive as long as possible."
  - It is DEFAULT ON on `wip/duel-deathrank` 878de135e.
- In 4ed09bb76 both are still DEFAULT OFF, and set7 ran them off (no heurarm in the manifest).

**Not cherry-picked here,** to keep this group's diff narrow. The integrator should fold `61dc2f1a3` (6 files, small)
and `878de135e`, or set both flags in the next duel manifest. Without both, a hold variant exists but cannot outrank the
attack on the no-win plateau.

## Files

- `src/ai/TurnSolver.h`: `SearchLine::root_drops / root_life_lost / root_casts`.
- `src/ai/TurnSolver.cpp`:
  - `FsDroppedLosesTieOn`, `ClearRootCost`;
  - FSLineWinBody root loop: the root-cost capture at the main apply and the node-child resume, `drop_tie`,
    `stamp_root_cost`, and the wave sites clear the stamp.
- `src/ai/NcK.h`: `CostTieKey`, `WastedLife`, `Cell`, `RescoreTargets`.
- `src/ai/AIEngine.cpp`, NC-K block:
  - `take_line` / `eval` hoisted out of `score` (unchanged except the budget multiplier);
  - the re-score pass;
  - the cost keys in the tie order;
  - the label order;
  - `rescored=` on the summary line.
- `test/unit/test_duel_nck.cpp`, two cases:
  - "an exact tie ranks a dropped cast, then life spent for nothing, after an honest twin";
  - "only a deciding no-win cell is re-scored, once".

## Flag defaults

| flag | default | kind |
|---|---|---|
| `MTG_FS_DROPPED_LOSES_TIE` | ON | tie order at the FSLineWin pass root, a correctness fix to the tie |
| `MTG_NCK_DROPPED_LOSES_TIE` | ON | vote exact-tie order |
| `MTG_NCK_WASTED_LIFE_TIE` | ON | vote exact-tie order (narrow: life with nothing cast) |
| `MTG_NCK_RESCORE_NW` (+ `_MULT` 4, `_CELLS` 2) | ON | budget re-pricing of deciding no-win cells |

All four are play changes: smoke / regression GT may move wherever an FSLineWin root tied a dropping plan (goldfish
included), and the duel set moves through the vote. Validate them as play changes. The duel set needs the A/B.
