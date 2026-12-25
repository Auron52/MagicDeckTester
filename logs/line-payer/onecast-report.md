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

(sections 5-8 below)
