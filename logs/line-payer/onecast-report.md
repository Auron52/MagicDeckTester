# Line payer: the one-cast demand, and the line-keep rung retired outside NC (2026-12-24)

Branch `wip/line-payer-onecast-20261224` (worktree `.claude/worktrees/line-payer-rollouts`), based on `7df633b72`
(the rollouts branch: line payer default ON in search, real play and the beyond-horizon rollouts). All arms
`MTG_PGO=0`, the same binary on both arms, one pooled `mtg --batch` per arm at each deck's shipped play settings,
serialised on `build/scratch/line-payer/bigrun.lock`. Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-onecast/`.

Bar (USER, verbatim): "+1 is not neutral. 0 is neutral." Every slower game must recover at `--depth 8 --budget-ms 0`.

## 1. What gi290 actually was

`MTG_LKX_TRACE` now also prints the innermost frame's plan and the bound line sequence. niv s8600291 gi290, the three
firings the rollouts report named (real T3, a rollout's T5):

```
[lkx] fired ctx=0 why=5 real_t=3 t=5 spell=Tandem Lookout line_unpaid={2}{U}{U} ... opens_unseen=1 ... bound=2
[lkx]   plan=0:Brainstorm seq=1|0:Tandem Lookout,0:Brainstorm
```

The apply's plan is `[Brainstorm]`: one cast, so `ApplyPlanDirect` marks it ineligible (`why` 4) and its frame records
nothing. Brainstorm opens a breakpoint, and its CONTINUATION `[Tandem Lookout, Brainstorm]` is applied inside that same
apply (`apply_continuation_plan`, with the continuation's own line bound: `ContinuationLineOwed` + `MTG_CONT_LINE_SEQ`).
So the `{U}` the rung kept for is the continuation's second Brainstorm: a known cast, in hand, of the same apply. With
the rung down, the per-cast payer pays the Lookout with the last `{U}` and that Brainstorm drops; the line backtracker
would repair exactly this drop, but the frame cannot restart.

## 2. The fix: the known rest of a line at a cast that cannot restart (`MTG_LINE_PAYER_ONECAST`)

`linepay::OneCastPay` (LinePayProbe.cpp), called from `apply_one` right after `CastPre` / `PinPay`:

* **Where:** a cast of an apply whose frame cannot restart -- a plan with fewer than two casts, a breakpoint prefix
  capture already holding a snapshot, an apply past its restart guard -- while the bound sequence (`g_line_seq`) holds a
  KNOWN REST after this cast: its later hand casts, matched by name to cards in hand now (the cast's own card excluded),
  stopping at the first action the walk does not model (`LinePayKnownRest`, shared with step 1c B's opener demand).
  No rest: one hand scan and out. Not for an Aura-host or awaken hold, a tap-ahead or a doubler cast (the cast site pays
  those its own way).
* **What:** the payer's own payment on a library-less scratch copy; then the rest's sequential walk from there, nothing
  recorded (pass 1). When it pays -- the common case -- the payer pays the cast as ever: nothing else is searched. When
  the walk strands, it is re-run recorded under a demand scope whose parent record is this one cast (pass 2), so the
  walk's HookA runs the line backtracker over this cast plus the rest: the payer's choice first, then the payer's own
  generic per-cast enumeration, the summed bound, never the mana oracle. Its first realised payment of THIS cast is
  applied to the board (`ApplyDelta`, as `PinPay` applies a pinned one). Not realised: the payer's payment stands.
  When the payer's payment fails outright, the cast is reported failed without paying it a second time.
* **No-greedy:** the demand is a constraint (keep the known line payable). It never picks among payments that all keep
  the line payable: native first, and the first payment in the payer's own enumeration order that realises the line
  only when native strands it -- the same semantics as HookA and step 1c B.
* **NC:** nothing already paid is re-chosen and nothing restarts, so no rewind and no fixed prefix are involved; the
  demand reads the line's known casts (matched to cards in hand NOW) and the visible board, never a library. It runs
  under the NC guard too. Unit test (`test_line_payer.cpp`, "one-cast demand"): off strands Lightstall Inquisitor's
  `{W}`, on keeps it payable, and under the NC guard with a different hidden library order the payment is identical.
* gi290 with the rung down everywhere outside NC (`MTG_LINE_PAYER_DROP=767`): T6 without the demand, **T5** with it.

## 3. The A/B: the rung down everywhere outside NC, with the one-cast demand

Arms (binary `mtg.o2` = commit `cf70eaf26`, one-cast default off): OFF = the branch default (rollout payer ON, the
line-keep rung live); ON = `MTG_LINE_PAYER_ONECAST=1 MTG_LINE_PAYER_DROP=767` (bit 512 `kDropLineKeepAll`: the rung down
everywhere outside NC). 15 decks x 400 games x 2 seed blocks (8600001, 8700001) = 12,000 games per arm, play settings.
Flag-off identity first: OFF is digest-identical on all 12,000 games to the rollouts report's `ab3.on` (the base's
default) and on the 520-game corpus (13 x 40, seed 7310001) to the base's `cs.d3.def`.

| deck | avg off | avg on | faster | slower | net | units | CPU off s | CPU on s | CPU | one-cast s | checks | strands | applied |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| accomplished_alchemist | 4.8900 | 4.8900 | 0 | 0 | 0 | -0.00% | 1831.7 | 1816.3 | -0.8% | 7.6 | 200,220 | 23,408 | 6,935 |
| bruna | 4.8438 | 4.8438 | 0 | 0 | 0 | +0.00% | 1060.9 | 1003.2 | -5.4% | 3.3 | 89,963 | 38,077 | 3,246 |
| burn | 4.3050 | 4.3050 | 0 | 0 | 0 | +0.00% | 87.7 | 84.9 | -3.1% | 0.2 | 17,137 | 0 | 0 |
| elves | 4.2150 | 4.2150 | 0 | 0 | 0 | -0.00% | 150.8 | 142.6 | -5.4% | 1.6 | 42,728 | 13,893 | 825 |
| five_colour | 4.7900 | 4.7900 | 0 | 0 | 0 | -0.00% | 2568.3 | 2472.2 | -3.7% | 2.9 | 111,181 | 35,099 | 945 |
| hinata | 5.4700 | 5.4700 | 0 | 0 | 0 | +0.00% | 9429.6 | 9166.2 | -2.8% | 56.2 | 2,536,463 | 798,165 | 14,497 |
| jumbo_cactuar | 4.0675 | 4.0675 | 0 | 0 | 0 | +0.00% | 349.6 | 329.5 | -5.7% | 1.0 | 37,695 | 12,598 | 0 |
| maze_s_end | 5.4162 | 5.4162 | 0 | 0 | 0 | +0.00% | 2020.2 | 2216.2 | **+9.7%** | **200.5** | 1,083,269 | 146,443 | 22,948 |
| nivmizzetcombo | 4.4900 | 4.4900 | 0 | 0 | 0 | +0.04% | 2392.5 | 2498.3 | +4.4% | 43.5 | 733,280 | 288,575 | 91,408 |
| sea_creatures | 5.7263 | 5.7263 | 0 | 0 | 0 | -0.00% | 1097.1 | 1117.2 | +1.8% | 0.0 | 0 | 0 | 0 |
| selesnya_lifegain | 4.5362 | 4.5362 | 0 | 0 | 0 | -0.00% | 249.8 | 238.6 | -4.5% | 0.4 | 5,684 | 1,323 | 333 |
| shades | 5.2862 | 5.2862 | 0 | 0 | 0 | +0.00% | 664.0 | 689.7 | +3.9% | 2.6 | 51,767 | 19,506 | 14 |
| stompy_surprise | 4.0488 | 4.0488 | 0 | 0 | 0 | -0.00% | 209.5 | 196.5 | -6.2% | 1.7 | 99,563 | 30,030 | 55 |
| unpredictable_cyclone | 4.6800 | 4.6800 | 0 | 0 | 0 | -0.04% | 3214.2 | 3124.4 | -2.8% | 43.3 | 3,639,198 | 721,027 | 37,575 |
| walls | 4.5900 | 4.5900 | 0 | 0 | 0 | -0.00% | 1039.4 | 1069.4 | +2.9% | 19.4 | 685,332 | 143,995 | 12,656 |
| **ALL** | 4.7570 | 4.7570 | **0** | **0** | **0** | -0.00% | 26365.2 | 26165.2 | **-0.8%** | 384.1 | 9,333,480 | 2,272,139 | 191,437 |

(CPU = summed per-job user CPU from the batch's job lines; `/usr/bin/time` user: 26,141.7 s off, 25,956.9 s on; wall
15:07 vs 14:50. "one-cast s" = `oc_us`, the whole one-cast step including its pass-2 backtracks.)

**Every deck net 0; no game faster or slower; wins identical.** Only 10 job digests moved (hinata 2, maze 1, niv 2,
sea 1, selesnya 1, cyclone 1, walls 1): a game's line changed without its win turn changing. Work units are within
+-0.04%. So there is no slower game, and nothing to recover at `--depth 8 --budget-ms 0`.

**CPU.** The one-cast step costs 384 s of 26,165 s (1.5%) over the suite. The per-deck CPU deltas of +-6% on decks
where the step costs ~0 (burn, elves, stompy, jumbo: 0.2-1.7 s) are the run-to-run noise of a 32-thread box; the step's
own timer is the signal. It is above 2% of a deck's CPU only in **Maze's End (9.0%)** and NivMizzet (1.7%). In Maze,
pass 2's backtracks take ~133 s of the 200 s (demand-context HookA time 8.3 s -> 141.5 s: 146K strands, ~51K of them
EXHAUSTED -- a full search that finds no payment keeping the line payable). A 16-game trace (`maze_ev.jsonl`) names the
lines: Guild Summit > Amulet of Vigor > Sylvan Scrying, Guild Summit > Sylvan Scrying, Burgeoning > Manabond and the
Manabond / Amulet / Exploration chains; ~79% of the exhausted searches' time is a REPEAT of an identical
(seed, turn, phase, line, native payment) search in the same game. That is exactly what the memo agent's per-game
memo of negative verdicts (`MTG_LINE_PAYER_MEMO`, `71d0cafa2`/`cbb342a40` on `wip/line-payer-perf-20261224`) folds, so
I did not build a second cache here (section 6 measures the two together).

## 4. NC

`MTG_NC_SEARCH=1`, bruna / elves / five_colour / selesnya_lifegain / stompy_surprise x 100 games, seed 8900001; OFF =
default, ON = `MTG_LINE_PAYER_ONECAST=1` (the NC guard on in both; under NC the rung stays live, so this measures the
one-cast demand alone).

| deck | avg off | avg on | faster | slower | net | units | CPU off s | CPU on s | one-cast s | checks | strands | applied |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| bruna | 5.0100 | 5.0100 | 0 | 0 | 0 | +0.00% | 10,967 | 10,331 | 14.9 | 421,423 | 95,280 | 5,124 |
| elves | 4.2300 | 4.2300 | 0 | 0 | 0 | +0.00% | 5,712 | 5,220 | 164.1 | 4,168,787 | 1,689,136 | 127,497 |
| five_colour | 5.0000 | 5.0000 | 0 | 0 | 0 | +0.00% | 15,524 | 14,770 | 11.5 | 340,733 | 48,399 | 425 |
| selesnya_lifegain | 4.5800 | 4.5800 | 0 | 0 | 0 | +0.00% | 2,616 | 2,199 | 1.9 | 29,809 | 2,266 | 14 |
| stompy_surprise | 4.0700 | 4.0700 | 0 | 0 | 0 | +0.00% | 3,743 | 3,268 | 7.1 | 467,085 | 91,703 | 18 |
| **ALL** | 4.5780 | 4.5780 | **0** | **0** | **0** | +0.00% | 38,562 | 35,788 | 199.5 | 5,427,837 | 1,926,784 | 133,078 |

All 500 games digest-identical: under NC the demand fires (133K payments applied in search) but changes no game.
Its cost is 0.6% of the ON arm (elves 3.1%: 4.2M checks). The OFF arm's CPU is inflated: my 2-core `mtg` build and a
2-core Maze probe ran in the small-job lane during it, so the -7% is contention, not a speed-up. The NC guard is
untouched (`NcGuardOn()` still gates the rung back ON under NC; the demand reads the bound sequence's casts matched to
the hand now and the visible board, and its unit test pins identity under a different hidden library order).

## 5. The deletion (commit `271fabff9`), re-measured as a play change

With the A/B at net 0 on every deck and no slower game, the line-keep rung's non-NC paths go:

* `MTG_LINE_PAYER_ONECAST` defaults **ON**.
* `linepay::LineKeepRetired()` = `LiveOn() && !NcGuardOn()`: wherever the line payer is live and the NC guard is off,
  `LineReducerKeepHold` (`ManaPayment.cpp`, `TapForCostSharedCore`) is never entered, in every context (search, real
  play, rollouts, walks). That was the payer's ONLY use of the oracle's `manaoracle::MinimalPayments`, so outside NC the
  payer no longer runs any oracle code. What is left of `MinimalPayments` outside the oracle: the rung under NC or with
  `MTG_LINE_PAYER=0`, and the observer audit in `AIEngine.cpp` (diagnostic, under `CopyApplyIsolation`).
* Removed: the drop bits `kDropCrit`, `kDropCritMulti`, `kDropRock`, `kDropSeqWalk`, `kDropLineKeep`,
  `kDropRolloutLineKeep`, `kDropLineKeepAll`; `RolloutRungDropped`, `GlobalRungDropped`, `t_bind_drop` /
  `BindDropScope` (and its two uses in `TurnSolver.cpp`, which now call `LineKeepBound` directly); the rung's per-sub-mode
  `RungDropped(kDropCritMulti)` / `RungDropped(kDropSeqWalk)` tests. `MTG_LINE_PAYER_DROP` keeps only the adopted bits
  16/32/64.
* Kept: the rung itself, for NC and for `MTG_LINE_PAYER=0` (the native payer). Under NC the line backtracker cannot
  re-choose a payment made before a hidden event, so the rung is still the forward-looking guard there.

Identity of the deletion binary (`mtg.x1`) against the measured config (`mtg.o2` + `ONECAST=1 DROP=767`):

| check | games | result |
|---|---|---|
| 12,000-game A/B set, x1 default vs o2 ON arm | 12,000 | digest- and unit-identical on all 30 jobs |
| 520-game corpus, x1 default vs o2 ON arm | 520 | identical |
| corpus with `MTG_LINE_REDUCER_KEEP_STATS=1` | 520 | identical; rung trials=0 fired=0 |
| corpus with `MTG_LINE_PAYER=0`, x1 vs o2 | 520 | identical (the native payer untouched) |
| NC (`MTG_NC_SEARCH=1`), stompy/bruna/selesnya x 20, x1 default vs o2 `ONECAST=1` | 60 | identical (the rung untouched under NC) |
| scenarios (x1) | 797 | 797/797 pass, and 797/797 with `MTG_LINE_PAYER_ONECAST=0` |
| full `mtg-test` unit target (built, run through `box_lane`) | 5,415 cases / 3,893,140 assertions | all pass |

So the deletion IS the measured ON arm: its re-measure as a play change is section 3's table (net 0 on every deck,
user CPU -0.8%). The unit target needed one change: 18 test cases in seven rung test files exercise the rung directly,
so they now pin `linepay::LiveForce native(0)` (the rung as it runs with the line payer off or under NC).

## 6. The cost with the memo (`MTG_LINE_PAYER_MEMO`), and what else could be cut

The memo agent's per-game memo of HookA's negative verdicts is landing separately (`wip/line-payer-perf-20261224`,
`71d0cafa2` + `cbb342a40`). To measure the one-cast cost on top of it, `wip/line-payer-onecast-memo-20261224`
(worktree `.claude/worktrees/line-payer-ocmemo`, pushed) = `cbb342a40` + this branch's commits through `cf70eaf26`
(two keep-both header/test conflicts, no code conflict). Binary `mtg.m1`, the same 12,000 games, OFF = default, ON =
`ONECAST=1 DROP=767`:

| deck | CPU off s | CPU on s | one-cast s (memo) | one-cast s (no memo) | demand HookA s on (memo / no memo) |
|---|---|---|---|---|---|
| accomplished_alchemist | 1789.0 | 1735.8 | 7.6 | 7.6 | 8.4 / 8.8 |
| bruna | 978.6 | 1103.1 | 3.2 | 3.3 | 1.6 / 2.4 |
| burn | 84.1 | 93.4 | 0.2 | 0.2 | 0.0 / 0.0 |
| elves | 128.4 | 137.0 | 1.8 | 1.6 | 0.5 / 0.5 |
| five_colour | 2185.1 | 2465.3 | 2.9 | 2.9 | 0.4 / 0.4 |
| hinata | 8853.3 | 8890.2 | 51.6 | 56.2 | 52.7 / 62.3 |
| jumbo_cactuar | 318.5 | 327.3 | 0.9 | 1.0 | 0.6 / 1.7 |
| maze_s_end | 2011.6 | 2095.1 | **157.1** | 200.5 | 97.2 / 141.5 |
| nivmizzetcombo | 2262.7 | 2239.5 | 36.5 | 43.5 | 109.4 / 172.5 |
| sea_creatures | 1068.6 | 1048.4 | 0.0 | 0.0 | 0.0 / 0.0 |
| selesnya_lifegain | 235.2 | 240.5 | 0.4 | 0.4 | 0.2 / 0.2 |
| shades | 624.5 | 614.2 | 2.1 | 2.6 | 2.9 / 15.1 |
| stompy_surprise | 194.1 | 199.9 | 1.7 | 1.7 | 0.2 / 0.3 |
| unpredictable_cyclone | 3049.8 | 3114.0 | 39.9 | 43.3 | 18.3 / 21.6 |
| walls | 975.7 | 989.3 | 17.1 | 19.4 | 3.1 / 4.3 |
| **ALL** | 24759.5 | 25293.1 | **323.1** | 384.1 | 295.3 / 431.6 |

(`/usr/bin/time` user 24,578.5 s off, 25,097.8 s on; wall 14:02 vs 14:14.) Again **0 faster, 0 slower, every deck net
0**, the same 10 job digests moved, and every job's average equals the no-memo runs on both arms (the memo is an
identity fold). With the memo the one-cast step costs 323 s = **1.3% of the suite** (Maze's End 7.5%, NivMizzet 1.6%,
walls 1.7%, everything else <= 1.3%). The +-10% per-deck CPU swings between the two arms on decks where the step costs
under 3 s (bruna, burn, five_colour) are box noise: another session's 836-job regression run and the lane shared the
box with parts of these runs. The step's own timer is the measurement.

The memo took Maze's step from 200 s to 157 s, less than the 79% repeat share in the 16-game trace suggested: many of
the repeats differ in the parts of the board the memo compares exactly. What is left in Maze is ~65 s of scratch
payment + pass-1 walk (1.08M checks at ~60 us) and ~90 s of pass-2 backtracking. I looked for an exact cut in the
backtrack and did not find a cheap one. Two ideas fail: skipping the native payment of this cast at level 0, or
searching only this cast's alternatives. The semantics require that native-plus-a-repaired-rest wins whenever it
realises, so the native subtree has to be explored, and an exhausted search is exactly the case where it is fully
explored. Checking the rest walk from the unpaid board is not a necessary condition either, because the backtrack also
re-chooses the rest's payments. The remaining routes all change play or duplicate the memo agent's work, so I left
them for a decision:
(a) extend the memo to the whole one-cast verdict (board + cast + known rest), the memo agent's mechanism;
(b) price the one-cast pass-2 nodes into the search budget (`ChargeDecisionUnits`), a re-price that is inert at
unlimited budget and needs a held-out A/B;
(c) skip pass 1's second native payment by carrying the scratch payment over. It saves ~1 payment per check, but the
real payment logs and moves cards in ways a mana-delta copy does not reproduce, so it is not byte-safe without more
work.

## 7. Recommendation

* **Adopt `271fabff9`**: one-cast demand ON, the line-keep rung retired outside NC. Every deck is net 0 on 12,000
  held-out games, the step is identical to the measured arm, and the payer no longer runs oracle code
  (`MinimalPayments`) outside NC. It fixes the one game bit 512 lost (niv gi290: T5 kept). The cost is a ~1.3-1.5%
  suite CPU increase concentrated in Maze's End (7.5% with the memo, 9.0% without). The rung itself measured no CPU, so
  the trade is CPU for convergence (one payment description, no oracle reuse), which the USER's "I would rather cost
  CPU than quality" covers. Maze is the deck to watch.
* Land it after (or with) the memo: the two compose cleanly and the memo cuts 16% of the step's cost (22% in Maze).
* Under NC nothing changes in outcomes (500/500 identical); the step costs 0.6% there (elves 3.1%). It could be
  switched off under NC for CPU alone, but I kept it on: it is non-clairvoyant by construction and it is the NC-side
  replacement the rung will eventually need.
* GT: it is a play change. Win turns are unchanged on all 12,000 games, but 10 of the 30 job digests moved (a game's
  line changed). So smoke/regression GT must be accepted when it lands. I did not accept it here, per the brief.

## 8. Files and commits

* `cf70eaf26` one-cast demand (default off) + unit test; `271fabff9` default ON + rung retired outside NC + test pins;
  this report.
* Code: `src/ai/LinePayProbe.{h,cpp}` (`OneCastPay`, `OneCastOn`, `LineKeepRetired`, stats `oc_*`),
  `src/ai/TurnSolver.cpp` (`LinePayKnownRest` / `LinePayWalkRest` / `LinePayOneCastRest`, the `apply_one` call),
  `src/ai/ManaPayment.cpp` (rung gate, `[lkx]` plan/seq trace line), `test/unit/test_line_payer.cpp`, seven rung test
  files (`LiveForce(0)` pins).
* Tools: `logs/line-payer/oc_stats.py` (per-deck one-cast cost from a run).
* Scratch (`build/scratch/line-payer-onecast/`): `ab.{off,on767,x1}`, `abm.{off,on767}`, `ncab.{off,on}`,
  `cs2.*`/`cs3.*`/`cs3o2.*` (corpus), `ncid.{x1,o2}`, `maze_ev.jsonl` (Maze trace), binaries `mtg.{o2,x1,m1}`.
