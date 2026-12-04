# Why the EE control replay is expensive, and what removes the waste (2026-12-04)

Status: fix 1 MEASURED, ready to land (branch `wip/ctrl-perf`); mechanisms 1-2 of 4.2 are open USER questions. Write-up and raw numbers: `logs/ctrl-perf/` on that branch.

## The USER's brief (2026-12-04, verbatim)

*"I don't know much about this, but it sounds unreasonable. We need an approach that is less costly so you can
do what needs to be done, but just cutting accuracy is not good enough. We need an actual solution."*

Out of bounds: fewer games or seeds, a subset, a lower budget or depth, or stopping a cell early (every cell runs
to max_turns 15, USER 2026-11-29).

## 1. What makes a late Hinata game expensive

Repro cells (frozen v4 binary `build/frozen/control-mode/1097c7d98be3/mtg`, 1 thread, small lane):
`XA__hinata__bd59a9110c__c15` gi 10 and `XA__hinata__0ca4073319__c15` gi 13.

The chain, read off the game trace and the turn census:

1. **Forbidden Orchard feeds the opponent one 1/1 Spirit per Orchard per turn** (modelled per the card:
   "assume the active player taps each Orchard every turn"). A goldfish Hinata game ends by round ~5.5 with
   ~6-10 Spirits. Under EE's exile loop Hinata never sticks, the game runs to round 15, and the opponent holds
   25-27 Spirits by round 14 (gi 10: 1, 3, 5, ... 27).
2. **Soulfire Eruption targets every opposing creature** and exiles one card per target, playable until the end
   of the next turn. With 27 Spirits a Soulfire stages ~21-27 cards: the gi 10 hand is 7 cards on round 14 and
   33 (21 staged) on round 15. The search meets the same boards inside its rollouts from round ~7 on, because
   it plays toward max_turns 15.
3. **The plan enumeration over a 30-card hand explodes in the two-stage walk's payoff side (Stage B).** The
   branch-shape census for gi 10 puts 99.98% of the game's enumeration odometer (6.6e9 positions over 111k
   calls, 59k per call) on plans landing on round 15, and the two-stage report counts 2.9e9 payoff lines of
   which **99.6% no mana line can fund**. Stage B built every one of those lines (a `Line`, its digits pushed
   to `pdig`, its aggregate folded) and only then dropped it with the whole-row skip. perf (census run):
   `EnumeratePlanPositions` 33% of cpu, the single largest function.

## 2. The three questions

(a) **Why a decision's work is not bounded by its budget.** By design, three allowances stack: the per-pass
overrun ceiling is 25x the budget (`kOverrunBudgetMult`, calibrated 2026-09-09; pass 0 is never armed); a
nested lookahead inside a rollout scores every candidate to completion (`enforce_budget=false`); and the priced
per-decision ceiling is 100 budgets of priced work (`MTG_DECISION_PRICED_X`, USER 2026-11-03). gi 10's
round-12..14 decisions bill 281-287k units against 27k (10.6x), inside the 25x ceiling; 80% of the game's units
are spent after the decision's own budget is exhausted (`units_after_budget_spent=0.80`). Tightening any of
these is a budget change, which the brief excludes and which is the USER's call.

(b) **Why units under-charge work.** Stage B's positions are billed nothing -- not a unit, not a priced event
(`workctr` prices only EMITTED selections, `kOdoVisit` at `eval_and_push`). So a decision whose cost is the
payoff odometer reads as cheap in units AND in priced work: gi 10's round-15 decisions bill 94k / 54k units and
69 s priced, against 439 s / 280 s wall (6.4x / 4.1x the priced estimate).

(c) **Redundancy in the X-spell / payment enumeration.** X is not the axis: the generic provider offers one X
(max affordable). The redundancy is the payoff x mana cross product: payoff lines no mana line can fund, built
and discarded one at a time. See fix 1.

## 3. Fixes

| # | commit | what | sound / lossy |
|---|---|---|---|
| 1 | 524f0b7d9 | `MTG_STAGEB_CUT` (default on): Stage B as a DFS from the most significant digit, refusing a block whose fixed high part already fails the row skip when nothing below can add mana, a discount, or negative cost | SOUND identity fold: same lines, same order, same emitted selections; no unit or priced charge moves |
| - | b8659075c | census columns `dupc_remand/pitch/copies/fireblast` | diagnostic only |
| 2 | not built (deferred) | emit-side Remand prefilter: skip, at the pair loop, selections that put a Remand variant on a line that also casts its target, replaying each caller's per-entry accounting | SOUND identity fold, but worth at most ~3-5% of a post-fix-1 Hinata game (see 4.3) |

## 4. Measurements

All runs: 1 thread, small lane (`scripts/box_lane.sh --slots 1`), the box shared with a 24-thread duel batch.
**User-time seconds are not comparable between runs that did not share a time window**: the same v4 census run of
gi 10 took 354 s user at 11:16 and 562 s at 16:04 (SMT contention). The hardware counters are not available under
WSL (`perf stat -e instructions:u` reports nothing), so the solid numbers below are perf SAMPLE SHARES within one
run. A truly census-off v4/fix-1 pair per cell is queued in the lane (`repro/h1{0,3}_{v4c,f1c}`).

**Tool defect found:** `tools/repro_run.sh` tested `NOCENSUS` before exporting its argument list, so every run
tagged `_nc` (Hinata, EDF, Beasts, Extra Turns, Snow, Alchemist) ran WITH the census. Fixed 2026-12-04. Both arms
of each Hinata pair ran with it, so the pairs are like-for-like; `MeasureManaSideCollapse` (census-only) is
subtracted below to estimate production cpu.

### 4.1 Fix 1 on the two Hinata cells

| cell | binary | units | digest | user s | census share | est. production s | Stage B self (`EnumeratePlanPositions`) |
|---|---|---|---|---|---|---|---|
| gi 10 | v4 | 1,045,768 | 69ba62b430a84231 | 561.7 | 27.1% | 410 | 29.4% = 165 s (40% of production) |
| gi 10 | fix 1 | 1,045,768 | 69ba62b430a84231 | 443.7 | 29.0% | 315 | 0.8% = 3.5 s |
| gi 13 | v4 | 2,350,679 | 5a028d5d937b043e | 791.3 | 25.6% | 589 | 28.3% = 224 s (38% of production) |
| gi 13 | fix 1 | 2,350,679 | 5a028d5d937b043e | 653.2 | 27.6% | 473 | 0.6% = 4 s |

Digests and units byte-identical. `[stageb-cut] blocks_refused` = 23.6M (gi 10), 30.8M (gi 13).

**Census truly off, both arms run concurrently** (`repro/h1{0,3}_{v4c,f1c}`):

| cell | v4 user s | fix 1 user s | change | Stage B share in v4 | digest |
|---|---|---|---|---|---|
| gi 10 | 398.4 | 280.3 | -30% | 41.0% | 69ba62b430a84231 both |
| gi 13 | 490.5 | 350.9 | -28% | 46.5% | 5a028d5d937b043e both |

**Compiler confound, which understates the fix:** the frozen v4 binary is a PGO+LTO build (`.lto_priv` clones), the
fix-1 binary a plain Release build (`build.sh release`). PGO is ~1.3x and more on these games (the goldfish sample
below ran 1.72x slower on the Release binary with identical digests). So the like-for-like A/B is the fix-1 binary
with `MTG_STAGEB_CUT=0` against itself (4.4).

### 4.2 The other slow v4 games: the mechanism per deck

From the census (per-decision units, budget, wall) and the perf profile of each (v4 binary, census on):

| cell | user s | units | units after budget spent | ms/unit | mechanism |
|---|---|---|---|---|---|
| Hinata gi 10 | 562 | 1.05M | 83% | 0.76 (round 15: 4.4) | Stage B cross product (fix 1) + budget overrun |
| Snow 73e8b23bc6 gi 13 | 446 | 2.16M | **92%** | 0.31 | **budget overrun**: rounds 6-9 each bill ~468k units against 18k (26x, at the 25x pass ceiling). Per-unit cost normal (combat keyword checks, lord bonus, greedy walk). Stage B 1.3%. |
| Alchemist 035c2f3f1f gi 15 | 181 | 1.16M | **88%** | 0.25 | **budget overrun**: round 4 bills 669k units against 18k (37x); per-unit cost normal (mana payment). |
| Beasts e2c3b1c2df gi 2 | 468 | 449k | 19% | 1.58 (round 13: 9.0) | **uncharged mana payment**: 55.8M pay calls; TapForCost* ~20%, UntappedManaUpperBound 3.5%, LineSpareSourceMask; late decisions near budget in units but 135-169 s wall. Not Stage B. |
| EDF 5f9c764a24 gi 16 | 118 | 7.5k | 0% | **21.5** (rounds 3-4: 270-690) | **uncharged payable-order search**: rounds 3 and 4 bill 298 / 116 units for 79 / 80 s; 12.35M pay calls; `SeqWalkFixedOrder` 12.5%, `PoAnyOrderSearch::Rec`, `EdfRangeAurasBehindUntappers`, TapForCost* ~14%. The rollouts reach the untapper-combo turn (round-5 hand of 21) and the order search over it bills nothing. |
| Extra Turns 60d11bd945 gi 10 | 71 | 262k | 7% | 0.38 | not slow; Stage B 8.3% (fix 1 removes it) |

So three distinct mechanisms remain after fix 1:
1. **Budget overrun by design (Snow, Alchemist, Hinata):** 83-92% of these games' units are spent after the
   decision's own budget is exhausted, inside the 25x pass ceiling / unbounded nested lookahead / 100x priced
   ceiling. Any change here is a budget-overrun-policy change: a USER decision, not taken here.
2. **Uncharged payment work (Beasts, EDF):** the payment and payable-order searches bill no units, so the budget
   cannot see them (EDF: 21 ms per unit against ~0.3 normally). Charging them correctly is in the brief's
   "allowed" list, but it moves budgeted play (decisions stop earlier), so it is a play change with a held-out A/B.
   Not started.
3. **Stage B (Hinata, some Extra Turns):** removed by fix 1.

### 4.3 Fix 2 (emit-side Remand prefilter): deferred

Census after fix 1 (`dupc_remand`): every duplicate-source rejection is the Remand clause (25.8M in gi 10, 13.1M
in gi 13; every other clause 0), confirming the mechanism. But the whole emit path now costs little: in the fix-1
profile of gi 10, `eval_and_push` 1.97% + `SubsetHasDuplicateSacSource` 0.65% + residual Stage B 0.79% = 3.4% of
cpu (~5% of production); gi 13: 1.3% + 0.3% + 0.6%. Fix 2 must replay two callers' per-entry accounting
(`EnumeratePlans` site 1 and `SolveUncached` site 0) to stay byte-identical, so the risk is out of proportion to a
<=5% gain in one deck's games. Deferred; the remaining cost is mechanisms 1 and 2 above.


### 4.4 Byte identity and the projection (195-game stratified sample, 3 per deck x 65 decks)

`sample_k3.json` (`tools/sample_make.py`, seed 20261204) draws 3 of each deck's pass-7 remaining games.
`tools/sample_compare.py` compares per-job digests and projects: games left per deck x the sample's mean cpu s/game.

**Identity: 195/195 EE games byte-identical** in every pairing (v4 vs fix 1, v4 vs fix 1 with `MTG_STAGEB_CUT=0`, cut
off vs on), units identical (10,786,008).

**Cost, same binary (fix-1 Release build), `MTG_STAGEB_CUT=0` vs default on** (`sample_f0` vs `sample_f1b`, 2 threads
each, overlapping in time):

| | cut off | cut on |
|---|---|---|
| sample cpu s | 1,101 | 598 (0.54x) |
| cpu s per EE game (projected over pass 7's 271,946 remaining games) | 2.60 | 1.83 |
| projected pass-7 remainder | 196 core-h (8.2 h at 24 threads) | 138 core-h (5.8 h at 24 threads) |
| Hinata s/game (994 left) | 232 | 89 |

Movers besides Hinata: Cyclone 18.0 -> 10.3, Shadowborn 5.8 -> 4.1, Merfolk Turns 5.9 -> 2.4, PD 4.4 -> 2.0,
Five Colour 3.2 -> 2.4, Extra Turns 10.4 -> 8.6 s/game; most other decks are unchanged within noise. These are
Release-build numbers; the PGO build that generation actually uses is ~1.3x faster on both arms. The sample is 3
games per deck, so the per-deck figures are noisy (Hinata's 3 include two 300+ s games); the totals are the
quantity to read. After fix 1 the largest remaining blocks are Hinata (25 core-h), Hydras (17), Alchemist (15),
Melira (11) -- the budget-overrun and uncharged-payment mechanisms of 4.2, not Stage B.

### 4.5 Goldfish identity

The same 195 games with the control injection stripped (`goldfish_k3.json`): **195/195 byte-identical** (v4 vs fix 1,
and cut off vs on); cpu 152 -> 142 s (-6%). No goldfish deck moves; smoke should confirm GT unchanged when fix 1 lands on the shared branch.
