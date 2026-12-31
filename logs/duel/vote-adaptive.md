# vote-adaptive: the NC-K vote's structure (super-majority, completeness gate, adaptive futures)

Branch `wip/vote-adaptive` off `origin/wip/ctl-int13i` 240fc0995b. Inference only: no build, no unit-test run, no replay.
**Syntax check NOT yet run:** `logs/duel/vote-adaptive-tools/syntax.sh test/unit/test_vote_adaptive.cpp src/ai/AIEngine.cpp
src/duel/DuelRunner.cpp` was queued in the small-job lane (log: `build/scratch/vote-adaptive/syntax1.log`) but the lane was
full for 80+ minutes (a 2-slot job at the head); the code was desk-checked instead. The parent's combined build compiles and
runs the tests.

USER rulings this work rests on (verbatim): K >= 8 floor (12-30). Item 13: *"Okay, that seems to make sense."* (for the
super-majority shortcut). Item 14: *"That could make sense, though I don't know what you mean by a completeness round. This
might actually make more sense for multiple futures as well. Even if we want to do 16 futures some of the time we could only
do that when we can't come to a reliable consensus."* Ponder: *"...this also makes me think we might need more than 8 futures.
Maybe 12 or something? I do want the lookahead to be relatively accurate."* Speed: *"Ideally the median would be closer to 5
seconds, but we can make do with 10 if needed. I also agree that we don't want it taking longer than a minute to make its
plays."* Determinism: *"It does need to maintain determinism."*

## For the USER: what a "completeness round" is

Each of the 8 futures first proposes the play it likes best, and every proposal is then scored in all 8 futures. A
completeness round asks each future again with those proposals crossed out ("what is your best play that is NOT one of
these?") and scores any new play it finds in all 8 futures too, so a play that is second-best everywhere, and so never
proposed, still gets a hearing. The rounds repeat until nothing new turns up or the time budget is spent.

## What was built (all three DEFAULT OFF; each is a play change, so adoption needs an A/B and the USER)

| lever | per-job slot | what it does |
|---|---|---|
| `MTG_NCK_SUPERMAJ` | `NCK_SUPERMAJ` | >= K-1 worlds propose the same plan and every other world's own search found no win -> play it, no vote |
| `MTG_NCK_COMPLETE_GATE` | `NCK_COMPLETE_GATE` | a completeness round runs only while no fully scored candidate wins every world; inert at an unlimited budget |
| `MTG_NCK_ADAPT_K` (+ `MTG_NCK_ADAPT_KMAX` 16, `_STEP` 4, `_MARGIN` 1) | `NCK_ADAPT_K` | after stage 2, while a rival is within 1 world won of the leader with a different set of won worlds, add 4 worlds (8 -> 12 -> 16) and re-vote over all |

Files: `src/ai/NcK.h` (pure helpers `SuperMajorityWorld`, `BestWinsEveryWorld`, `HasContender`, `ForecastCount`,
`AdaptCap`, `t_k_avail`, lever readers), `src/ai/AIEngine.cpp` (the vote), `src/ai/HeuristicArm.h` (3 slots),
`src/duel/DuelRunner.cpp` + `src/duel/DuelSplit.inc` (forecast count, `t_k_avail`), `test/unit/test_vote_adaptive.cpp`
(+ CMakeLists.txt). Analysis tools: `logs/duel/vote-adaptive-tools/` (`votes.py` parses the `[fd]` NC-K labels out of
trace JSONs, `analyze.py` the trigger rates, `kab.py` the K A/B; outputs `analyze-set7-10.txt`, `kab.txt`).

### 1. Super-majority (`MTG_NCK_SUPERMAJ`)

**"Found no win", precisely:** the dissenting world's OWN search -- the unrestricted one, with every root plan and the idle
pass at its root -- returned no line (`RootKey == "<none>"`: FSLineWin keeps a line only for a plan that wins inside the
horizon) or a line whose win turn is past `max_turns`. `nck::SuperMajorityWorld(own, win_turn, max_turns, K-1)` returns the
lowest world proposing a key that >= K-1 worlds proposed when every other world found no win; the played line is that
world's own line. AIEngine.cpp: computed after `lone`; the vote block is entered only when it is -1.

Why it is the vote's answer at an unlimited budget: on a no-win world no root plan wins (that search saw them all); on each
agreeing world the agreed plan is that world's best. So it wins the most worlds and the earliest on each; only an exact tie's
ORDER (death turn, land/cost keys) can differ -- the same argument as the existing all-agree shortcut. The idle pass is in
every world's own search (nothing there changed).

**What it adds to today's code:** the existing shortcut already plays world 0's answer when every world that found a win
agrees with it (any number of no-win worlds abstain). The super-majority covers the case today's code sends to a vote:
**world 0 itself found no win** (the `lone` vote) with K-1 others agreeing, and a dissenter whose line is past max_turns.

**Measured (set7-10 traces, 3,696 decisions):** triggers on **28 decisions (0.8%)**. The vote kept the majority plan in 24;
in the other 4 it played a plan winning the **same number of worlds** (e.g. S9__Cyclone__Stompy__01 seq 6: pass vs Seething
Song + Cyclone, both 8/8 after the re-score, the Cyclone line one turn earlier on two worlds). Lost worlds: 0. Saving: the
stage-2 units of those 28 votes (~1% of vote units in set9). Small, because the literal rule is narrow.

Not built (a broader rule, information only): **7 vs 1 where the dissenter FOUND a win** (225 decisions, 6%): the vote played
the majority in 113, another plan in 112, and in **22 of those (10% of the 225) a plan that won one more world**. A shortcut
there would lose those worlds, so I did not build it.

### 2. Completeness gate (`MTG_NCK_COMPLETE_GATE`)

**"Close" for completeness = no fully scored candidate wins every world.** Once one does, a plan nobody proposed can win no
MORE worlds (8 of 8 is the ceiling), only win some of them earlier, which the win-probability objective does not value.
Checked before every round (`nck::BestWinsEveryWorld` on the candidates scored on every world, playable on each), so a round
that finds an 8/8 plan also ends the rounds. Inert at an unlimited budget (`pool < 0`), so every root plan stays findable there.

**Measured from the set7-10 traces** (stage-2 values before the re-scores, i.e. what the gate sees before round 1; 1,825 votes,
1,143 with rounds; 17 votes played a round candidate that won one more world than the best stage-2 candidate -- set9 alone: 10,
the ledger's "11"):

| "consensus" definition (skip rounds when true) | rounds skipped (of 1,143) | round searches saved | ~vote units saved | +1-world gains lost (of 17) | win-turn-only picks changed |
|---|---|---|---|---|---|
| **leader wins every world (built)** | **555** | **57%** | **~14%** | **0** | 48 same-worlds + 15 identity twins |
| leader wins every world, or K-1 with margin >= 1 | 636 | 64% | ~16% | 1 | 54 + 16 |
| margin over runner-up >= 1 world | 469 | 39% | ~9% | 5 | 42 + 5 |
| margin over runner-up >= 2 worlds | 251 | 22% | ~5% | 2 | 22 + 3 |
| leader wins a strict majority | 912 | 83% | ~22% | 9 | 66 + 26 |

"vote units" = stage-2 `extra_units` (joined from batch.err); the round share is apportioned by search counts, so the unit
column is an estimate. Stage 2 is ~39% of set9's CPU (cost ledger), so the built gate is roughly **5% of total CPU** with
**no world-won gain lost**. The margin-based definitions lose real gains because a completeness candidate can lift a 7/8
leader to 8/8 (R13__MBurn__EE__02 seq 36, S9__EE__Cyclone__02 seq 83, S9__Merfolk__MBurn__01 seq 39).

### 3. Adaptive futures (`MTG_NCK_ADAPT_K`)

**"No reliable consensus" = a contender exists** (`nck::HasContender`): another fully scored candidate that wins at most
`MTG_NCK_ADAPT_MARGIN` (1) fewer worlds than the leader AND wins a different set of worlds. A rival winning exactly the same
worlds differs only in win turns (more worlds would not make it a win-probability difference); one 2+ worlds behind is clearly
behind. This is deliberately NOT the completeness test: "can an unproposed plan still win more worlds?" (completeness) and
"would more futures likely change which plan wins the most?" (escalation) are different questions.

**Mechanics (AIEngine.cpp, right after stage 2's `score(0)`, before the completeness rounds):** while K < cap and a contender
exists: worlds K..K+3 run their own search exactly as stage 1 does (blind view keyed by k, forecast k), their proposals and
land twins become candidates, every row grows, the sound bound restarts (a bounded candidate may beat the leader on new
worlds), the pool grows by one decision budget per world, and `score(0)` scores only the unknown cells. Every value already
scored is kept. Then completeness rounds, re-scores, death rank and the pick run once over all worlds.

**Determinism:** world k depends only on k (blind key `Mix(Key(state), 0x4B53414D50 + k)`; opponent hand = the k-th disjoint
segment of sample 0's permutation in `DeterminiseSample`; forecast k from `MakeForecast(..., k)`), so worlds 0..7 are today's
worlds and the escalation is a function of the state and seeds. No clock is read.

**Forecasts:** a world needs forecast k. With the lever on, the duel runner prepares `nck::ForecastCount(nc_k)` = 16
forecasts (DuelRunner.cpp RunDuel, DuelSplit.inc Half); an unread forecast is never played (S8FIX LAZYFC), so with no
escalation play is unchanged. `nck::t_k` stays the side's K, so every other K consumer (choosers, suspend vote, FoV) is
unchanged. `nck::t_k_avail` (the forecasts made) caps the escalation. Never fewer than K worlds.

**Trigger rate (set7-10 traces, stage-2 values):** contender at margin 1 in **686 votes = 18.6% of decisions** (16-21% per
set; 38% of votes), and those votes hold **51% of the vote units** (they are the expensive decisions). Margin 0 (a rival
winning as many worlds, a different set): 2.2% of decisions, 8% of units.

**Cost (K A/B, build/scratch/duel/int/kab, read-only: EE at K = 8/12/16, opponents at 8, 191 paired deals):** EE CPU per
decision x1.52 at K=12 and x2.07 at K=16 (stage-2 units x1.67 / x2.33). An escalated decision therefore costs ~x1.5 (to 12)
or ~x2.1 (to 16). Overall EE CPU, with w = the triggered decisions' share of CPU, between their count share (0.19) and
their unit share (0.51): **x1.10-1.27 if escalation stops at 12, x1.20-1.55 if it goes to 16**, against x1.52 / x2.07 for
always 12 / always 16.

**Against the speed target:** the median decision is untouched (about half of all decisions are the agreement shortcut, no
vote, no escalation). Escalation lengthens exactly the slow tail: set10's own (non-forecast) CPU per half-turn is median
86 s, p90 649 s, max 8,879 s single-threaded in the batch, already far over "a minute". On the human route the parallel-worlds
lanes (wip/duel-parworlds) run the added worlds' own searches and cells side by side, so the wall multiplier there is far
below the CPU multiplier on an 8+ core machine, while the completeness rounds stay serial. My recommendation: do not adopt
adaptive futures alone; pair it with the completeness gate (which pays back part of it) and the parallel lanes, and measure.

**K A/B result (information):** EE wins 74 (K=8), 72 (K=12), 76 (K=16) of 191 paired deals; 26 deals change winner each way.
No detectable win-rate difference from 12 or 16 worlds at these budgets, so the value of more futures is unproven here.

## Overlaps with wip/duel-parworlds (coordinate at integration)

* Their lanes are sized at the vote's start (`pw.emplace(K, ...)`, `views.resize(K)`): before the adaptive futures add
  worlds, join the lanes (`pw.reset()`) or size them to `k_cap`; my `views.reserve(k_cap)` avoids reallocation.
* Their lane capture must copy `nck::t_k_avail` (new thread_local, beside `t_k`).
* `ParWorldsPrefetch(nck_ctx.f, ...)`: with the lever on, `nck_ctx.f` holds 16 forecasts; prefetch only the first `nck::t_k`,
  or the prefetch plays forecasts nobody reads.
* Line overlaps: their hunks around the stage-1 loop, `score()`'s leader/main loop, the re-score and DR blocks and the
  `[nc-k]` summary; mine are around them (`K`/`k_cap` at the top, the land-twin lambda, `pool`, `line_k`'s sentinel, the
  block after `score(0)`, the completeness loop head, the fd note, a separate `[nc-k]   adapt` log line after the note). The
  adaptive futures run after `score(0)`, so a parallel `score()` serves them unchanged.

## A/B plan (for the parent; per-job flags on side A, one pooled batch)

1. Arms: control; `MTG_NCK_COMPLETE_GATE`; `MTG_NCK_SUPERMAJ`; `MTG_NCK_ADAPT_K`; all three. The small set, both seats (flags
   apply to side A, so swap the decks across jobs), fresh held-out deals, sized to see ~5 pp on win rate (~200 paired deals
   per arm, like KAB).
2. Report per arm: win %, CPU per decision (median, p90, max) and per game; `[nc-k]   adapt` lines give escalation rate and
   final K.
3. Gate and super-majority: expect win % unchanged and CPU down; check the changed decisions are win-turn-only.
   Adaptive futures: expect CPU up x1.1-1.5; adopt only with a win-% gain.
4. Large-budget check for the gate (it is inert at unlimited, so none needed there) and for the super-majority (d8 b0 / DPE on
   a few triggered decisions: does the vote at a large budget pick the majority plan?).
5. Single-game repros for the combined build (jobs in build/scratch/duel/set10/manifest.json, stop_after_round 1):
   * super-majority: **S10__EE__Cyclone__00 seq 9** (side A, T1; world 0 found no win, worlds 1-7 proposed
     `{land=Forest + 0:Utopia Sprawl(x1)@17}`). Today a `lone` vote plays that plan (833 k stage-2 units). With
     `MTG_NCK_SUPERMAJ=1`: the same plan, the replay note reads "super-majority", `[nc-k]   adapt ... smaj=1`, and the vote's
     score / completeness labels are gone. Default off: byte-identical to today.
   * completeness gate: a vote whose stage-2 leader wins 8/8 must log `cgate=1` and no "completeness round" label; one whose
     leader wins 7/8 must still run its rounds (set9's R13__MBurn__EE__02 seq 36 shape: a round candidate lifted 7/8 to 8/8).
   * adaptive futures: any vote with a contender logs `K=12` or `K=16` and "(adaptive futures)" world labels; worlds 0-7's own
     proposals are identical to the lever-off run (same keys, same win turns in the `own k=` trace lines).
   * identity: all three levers off (the default) -> digests unchanged on any set10 game; `MTG_NCK_ADAPT_K=1` on a game with no
     contender vote -> digest unchanged (16 lazy forecasts made, 8 read).

## USER questions

1. **Adaptive futures, the closeness test.** I used "a rival within 1 world won of the leader, winning a different set of
   worlds" (18.6% of decisions escalate; EE CPU x1.10-1.55). The alternative "the leader does not win every world" escalates
   26% of decisions, and "a rival winning as many worlds" only 2%. Default taken: margin 1, ceiling 16, step 4, all OFF until
   the A/B. Do you want escalation to go all the way to 16, or stop at 12 (your Ponder note said "Maybe 12 or something")?
2. **Super-majority scope.** Your ruling covers "the dissenter found no win", which triggers on 0.8% of decisions. The broader
   "7 of 8 agree, whatever the dissenter found" would trigger on 6% but would have lost one more world won in 22 of 225 such
   votes, so I did not build it. Default taken: the literal rule only.
