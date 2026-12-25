# Line payer: the stand-down's two gaps closed, three more rungs retired outside NC (2026-12-25)

Branch `wip/line-payer-gaps-20261225` (worktree `.claude/worktrees/line-payer-rollouts`), based on the shared head
`3237607fc` (batch 3: nine rungs retired outside NC). All arms `MTG_PGO=0`, Release, one pooled `mtg --batch` per arm,
serialised on `build/scratch/line-payer/bigrun.lock`. Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-gaps/`.

Bar (USER, verbatim): "+1 is not neutral. 0 is neutral." Every slower game must recover at `--depth 8 --budget-ms 0`.

## 1. Root causes (traced, with the rungs retired)

The stand-down kept the scarce-colour hold mask (bit 8192) and line-spare generic-first + tight (bits 2048 + 8) live
because the full unit target failed with them retired. Reproduced by gating each on `linepay::RungsRetired()` and
building `mtg-test`; the probe's per-event output (`MTG_LINEPAY_PROBE_OUT`) and a temporary trace in `OneCastPay`
named the mechanism. Neither was the one the stand-down suspected.

### Gap 1: an ETB-untap cast's tap-ahead made its record unmodeled (scarce-colour hold, EDF)

`test_line_generic.cpp:107`, EDF {Wild Growth onto Mariposa / Brushland, Cloud of Faeries} off Mariposa Military Base,
Yavimaya Coast and a fresh Brushland. Every drop of Cloud of Faeries reached HookA and was refused at once:
`"res":"unmodeled","unmod_why":"Cloud of Faeries:tap-ahead"` (4 of 4 drops). Cloud of Faeries is an ETB-untap
creature (`etb_untap_lands`): its cast site taps lands AHEAD into the float before the payment
(`EtbUntapTapAheadIntoFloat`, the lands its ETB untaps make mana twice). That runs before `CastPre`, so the record's
board already holds native's tap-ahead, and the delta model (`Transfer`) cannot carry it onto a board an earlier
re-chosen payment left (a land the alternative tapped is a conflict). So every such cast was tagged unmodeled and no
line through it was ever repaired. The suspected cause (the land Aura's host hold) is modeled already: `CastPre`
releases the reserved host in the record, so the enumeration can pay off the host.

### Gap 2: a continuation's line sequence was bound in LIST order and cast in RANK order (line-spare, Auras Kor draw)

`test_mana_oracle.cpp:1172`, Auras: plan {Rancor on Kor Spiritdancer}; Kor's draw re-solves to the continuation
[Light-Paws, Rancor], cast in that order. The one-cast demand never even checked (`oc_checks=0`): at Light-Paws' cast
the bound sequence was `valid=0 next=0` over the list `[Rancor, Light-Paws]`. `MTG_CONT_LINE_SEQ` binds the
continuation's list in LIST order, its cast section sorts by `CastOrderLess` (Light-Paws first), and `NoteLineSeqCast`
invalidates a sequence the first out-of-order cast steps on. `LinePayKnownRest` therefore saw no known rest, so the
one-cast demand could not keep the {G} Rancor needs. The main cast section re-binds its sequence to the realised order
(`MTG_LINE_SEQ_ORDER`, `LineSeqRealisedOrder`) but a continuation's section did not. The "rest ends in a creature
Aura" shape was incidental: Auras rank after creatures, so the Aura listed first is cast last.

### Gap 3 (found by the full unit target once the two above were closed): the arrival bound paid moved creature pips as noncreature

`test_spirits_geist_wanderer.cpp:347`, Spirits {Lingering Souls, White Orchid Phantom} off Plains, Azorius Chancery,
Watery Grave and a Spirit-chosen Secluded Courtyard (rollout and executor worlds). With the scarce mask retired
(its `spirits_line` provider route), every drop was `root-infeasible` by an arrival proof. `RestBound`'s arrival
tightening moves a later cast's coloured pips into the split's payment but computed the bill's `for_creature` from the
casts up to the split only, so the Phantom's {W}{W} were paid as part of a noncreature bill and the Courtyard's
creature-only colour could not pay them: a false proof (Chancery + Grave pay the Souls, Plains + Courtyard the
Phantom). A sound bound must not refuse that, so this was a payer bug, not a rung's hole.

## 2. Fixes

(commit hashes in section 8)

* **Tap-ahead capture.** The three cast sites that tap ahead (ApplyPlanDirect's `apply_one` and both payability walks)
  bracket the tap-ahead with `linepay::TapAheadPre` / `TapAheadPost`. The cast's record keeps the board before and
  after it and the tap-ahead's inputs (count, reserve mask, pending bill, line cost), keyed on the frame, its record
  count and the spell so a cast that stops between its tap-ahead and its payment leaves nothing behind. The
  backtracker carries an alternative board to the tap-ahead's entry, runs the SAME `EtbUntapTapAheadIntoFloat` there,
  and carries the result on to the payment (`CarryTo`). The rest bound gives no proof across a later tap-ahead (native's
  colour commits are not a relaxation, and skipping the tap-ahead loses the float its ETB untap gives back); the verdict
  memo skips lines with a tap-ahead past their first cast (its key holds the payment boards, not the tap-ahead's). The
  cast is now modeled when its tap-ahead was captured; the untap ritual's tap-ahead (`untap_x_mana_sources`, Reality
  Spasm) stays unmodeled.
* **Continuation sequence order.** `LineSeqRealisedOrder` runs for a continuation's own cast section too
  (`&acts == &plan.actions || cont_line`, both cast-loop branches). Its guards are unchanged (the sequence must be the
  section's own list, valid and not stepped yet). This is a fix to native bookkeeping: it also changes what the native
  sequence readers (owed-float keep, `LINE_SEQ_REST`) see in continuations, under NC and with `MTG_LINE_PAYER=0` too.
* **Arrival bound.** The split's bill is for a creature when any moved part is (as in the summed bill).
* **Retired outside NC** (`linepay::RungsRetired()`): the scarce-colour hold mask (`ScarceColorHoldMask`, including the
  Spirits provider route), `MTG_LINE_SPARE_GENERIC_FIRST` and `MTG_LINE_SPARE_TIGHT`. `MTG_LINE_PAYER_DROP` (bit 16
  only was left) is deleted with `DropMask`, `LiveFrameDrop`, `t_cast_live` and `RungDropped`.
* **Tests.** `test_line_generic.cpp` EDF case: the line payer (default) casts both for both hosts with the mask retired;
  `LiveForce(0)` pins the mask's two native arms. The Auras Kor draw and Spirits cases are the regression tests for
  gaps 2 and 3 (they failed with the rungs retired). Three payer-level line-spare blocks in
  `test_dragonstorm_followups.cpp` (`TapForCostDirect` with the line cost bound by hand: no apply frame, so the line
  payer cannot act) pin `LiveForce(0)`, and a new apply-level test shows the line payer pays both boards
  ({Treasure Hunt x2} on Skerry + Needle; {Land's Edge, Treasure Hunt} on Skerry + two Bluffs + Tower) with the rung
  retired (one drop restart, one demand restart).

The two rungs the brief said to leave (scaled-land route, line-float tap-first) are untouched.

## 3. Unit target and scenarios

| check | binary | result |
|---|---|---|
| full `mtg-test` (gaps 1 + 2 fixed, the three rungs retired) | `mtg-test.g1` (`49ee49f8b`) | 5,412 / 5,416: the three payer-level line-spare blocks (pinned in the next commit) and the Spirits case (gap 3) |
| full `mtg-test` | `mtg-test.g2` (`8f9342561`) | **5,417 / 5,417 cases, 3,893,629 assertions, all pass** |
| scenarios (`MTG_BIN=mtg.g2 bash test/scenarios.sh`) | `mtg.g2` | **797 / 797** |

## 4. Held-out A/B (fresh seeds 9900001 / 9910001, play settings)

Base = `3237607fc` Release (`mtg.base`, built from the clean shared head), arm = `8f9342561` (`mtg.g2`), same box back to
back, one pooled batch each (`ab.json`: the 15-deck set x 400 x 2 blocks, plus the decks the retired rungs were written
for -- EDF, Auras, Spirits, Angels, Dragonstorm, Merfolk Turns, Dragons, Shadowborn Apostle x 300 x 2, Worldfire x 150 x
2). 17,100 games per arm. Mean turn with unwon = 9; net = game-turns summed over the deck's games; digests moved = jobs
(of 2) whose digest changed; CPU = summed per-job user CPU.

| deck | games | base | gaps | faster | slower | net | work units | digests moved | CPU base s | CPU gaps s | CPU |
|---|---|---|---|---|---|---|---|---|---|---|---|
| accomplished_alchemist | 800 | 4.8163 | 4.8163 | 0 | 0 | 0 | -0.01% | 1 | 1606.1 | 1577.9 | -1.8% |
| angels | 600 | 4.6100 | 4.6100 | 0 | 0 | 0 | -0.01% | 0 | 46.0 | 44.7 | -2.8% |
| auras | 600 | 4.0983 | 4.0983 | 0 | 0 | 0 | +0.00% | 0 | 102.7 | 99.4 | -3.2% |
| bruna | 800 | 4.8262 | 4.8262 | 0 | 0 | 0 | +0.01% | 1 | 929.6 | 903.7 | -2.8% |
| burn | 800 | 4.2800 | 4.2800 | 0 | 0 | 0 | +0.00% | 0 | 89.7 | 84.4 | -5.9% |
| dragons | 600 | 5.4333 | 5.4333 | 0 | 0 | 0 | +0.00% | 1 | 55.2 | 53.5 | -3.0% |
| dragonstorm | 600 | 4.2517 | 4.2517 | 0 | 0 | 0 | +0.01% | 2 | 140.0 | 138.4 | -1.2% |
| edf | 600 | 4.0783 | 4.0767 | 1 | 0 | **-1** | -0.38% | 2 | 1328.2 | 1308.8 | -1.5% |
| elves | 800 | 4.1800 | 4.1800 | 0 | 0 | 0 | -0.01% | 2 | 160.4 | 155.1 | -3.3% |
| five_colour | 800 | 4.7412 | 4.7412 | 0 | 0 | 0 | -0.00% | 0 | 2061.5 | 1976.1 | -4.1% |
| hinata | 800 | 5.4125 | 5.4125 | 0 | 0 | 0 | +0.03% | 2 | 8606.0 | 8444.2 | -1.9% |
| jumbo_cactuar | 800 | 4.0613 | 4.0613 | 0 | 0 | 0 | +0.00% | 0 | 302.4 | 285.9 | -5.4% |
| maze_s_end | 800 | 5.3650 | 5.3650 | 0 | 0 | 0 | +0.03% | 2 | 1981.6 | 1939.0 | -2.2% |
| merfolk_turns | 600 | 5.4433 | 5.4433 | 0 | 0 | 0 | +0.00% | 0 | 1270.0 | 1235.7 | -2.7% |
| nivmizzetcombo | 800 | 4.5050 | 4.5050 | 0 | 0 | 0 | +0.01% | 1 | 2676.3 | 2583.3 | -3.5% |
| sea_creatures | 800 | 5.7975 | 5.7975 | 0 | 0 | 0 | -0.00% | 1 | 998.0 | 973.2 | -2.5% |
| selesnya_lifegain | 800 | 4.5350 | 4.5350 | 0 | 0 | 0 | +0.00% | 1 | 226.1 | 211.5 | -6.5% |
| shades | 800 | 5.2925 | 5.2925 | 0 | 0 | 0 | +0.00% | 0 | 518.4 | 503.1 | -3.0% |
| shadowborn | 600 | 4.7417 | 4.7417 | 0 | 0 | 0 | +0.00% | 0 | 1331.8 | 1311.6 | -1.5% |
| spirits | 600 | 4.5400 | 4.5400 | 0 | 0 | 0 | +0.00% | 0 | 254.0 | 243.6 | -4.1% |
| stompy_surprise | 800 | 4.0512 | 4.0512 | 0 | 0 | 0 | -0.00% | 0 | 231.1 | 212.9 | -7.9% |
| unpredictable_cyclone | 800 | 4.7462 | 4.7462 | 0 | 0 | 0 | +0.10% | 2 | 3374.6 | 3153.4 | -6.6% |
| walls | 800 | 4.5525 | 4.5525 | 0 | 0 | 0 | -0.04% | 1 | 996.2 | 934.8 | -6.2% |
| worldfire | 300 | 4.2433 | 4.2433 | 0 | 0 | 0 | +0.00% | 0 | 533.0 | 501.0 | -6.0% |
| **ALL** | 17,100 | 4.7088 | 4.7088 | **1** | **0** | **-1** | +0.02% | | 29,818.9 | 28,875.3 | **-3.2%** |

(`/usr/bin/time` user 29,570 s base, 28,659 s gaps; wall 17:36 vs 16:49.) **Every deck net <= 0, no slower game, so
there is nothing to recover at d8 b0.** The one faster game is EDF s9910001 gi274 (T4 -> T3). Digests moved in 13 of
24 decks without a win-turn change (a line changed).

Where the work moved (`[linepay-live]` totals, every context):

| | base | gaps |
|---|---|---|
| EDF HookA drops refused as unmodeled | 60,273 | 12,762 (-79%: the tap-ahead casts are modeled) |
| EDF backtracks realised | 31,815 | 36,658 |
| one-cast demand checks (all decks) | 9.80M | 12.77M (+30%: continuations keep a valid sequence) |
| one-cast realised and applied | 219,375 | 273,935 |
| one-cast time | 272 s | 314 s (+42 s, 0.15% of total CPU) |
| backtracker time | 1,471 s | 1,431 s |

### CPU

The arm is not slower: -3.2% summed job CPU, and every deck moved the same way, including the eleven whose digests did
not move (equal work units). Part of that is the removed rung work (the scarce mask was computed for every payment of a
multi-cast plan; generic-first ran a nested held attempt on every colour-short generic pip), but a uniform -3% on
digest-identical decks is also within this box's +-3..5% run-to-run band (both arms shared the box with 1-3 lane jobs:
unit tests and scenarios). Read it as "no added cost": the only new work is the one-cast demand's +42 s (+0.15%), the
tap-ahead captures (EDF untapper casts only) and the arrival bound's correct (weaker) proofs, all inside the noise.

## 5. NC check (`MTG_NC_SEARCH=1`, seed 9300001, 100 games per deck, play settings)

The NC guard keeps every retired rung live under NC (`RungsRetired() = LiveOn() && !NcGuardOn()`), so the gaps arm
should leave NC play untouched. Measured that way:

| deck | games | base | gaps | faster | slower | digest | units | CPU base s | CPU gaps s | CPU |
|---|---|---|---|---|---|---|---|---|---|---|
| bruna | 100 | 5.1800 | 5.1800 | 0 | 0 | same | 180,789 -> 180,805 (+16) | 7,350.3 | 7,292.8 | -0.8% |
| elves | 100 | 4.1900 | 4.1900 | 0 | 0 | same | same | 4,918.4 | 5,003.1 | +1.7% |
| five_colour | 100 | 5.0800 | 5.0800 | 0 | 0 | same | same | 15,452.7 | 15,183.5 | -1.7% |
| selesnya_lifegain | 100 | 4.5300 | 4.5300 | 0 | 0 | same | same | 1,623.8 | 1,614.6 | -0.6% |
| stompy_surprise | 100 | 4.1400 | 4.1400 | 0 | 0 | same | same | 3,736.5 | 3,703.2 | -0.9% |
| **ALL** | 500 | 4.6240 | 4.6240 | 0 | 0 | 5/5 same | +0.01% | 33,081.8 | 32,797.2 | **-0.9%** |

(`/usr/bin/time` user 32,776 s base vs 32,488 s gaps; wall 23:41 vs 23:52.) All five digests match, so every NC game
played the same line. The only difference is +16 work units in bruna. Three of the changes are not rungs, so the NC
guard does not cover them: the tap-ahead model, the realised-order binding of a continuation's line sequence, and the
arrival bound's creature-pip fix. A change to the payer's backtracking can alter the units a search node is charged
without altering the line chosen. That is the +16.

## 6. Order independence (`mtg.g2`, `--threads 1` vs `--threads 4`)

| batch | games | `[win]` lines (sorted) | job digests | job units |
|---|---|---|---|---|
| `leak/snowfull.json` (snow d5 s3003) | 150 | identical | identical (`e763bfee5230de9c`) | identical |
| `leak/wide.json` (five_colour, alchemist, extraturns, niv) | 160 | identical | identical (4/4) | identical |

The tap-ahead capture and the memo skip are thread-local, as the rest of the line payer is. Game outcomes do not
depend on the worker count.

## 7. Per-deck CPU

Section 4 has the per-deck table: summed job CPU -3.2% on 17,100 games, and no deck rose. NC is -0.9% (section 5).
The only new work that can be measured is the one-cast demand's +42 s (+0.15%), because continuations now keep a
valid sequence and the demand reaches them. EDF's backtracker now models casts it used to refuse, and its time fell
anyway (1,471 -> 1,431 s summed over all decks).

## 8. Commits (branch `wip/line-payer-gaps-20261225`, on `3237607fc`)

| commit | content |
|---|---|
| `49ee49f8b` | tap-ahead capture (gap 1); a continuation's line sequence in its realised order (gap 2); scarce-colour hold and line-spare generic-first / tight retired outside NC; `MTG_LINE_PAYER_DROP` deleted; EDF test |
| `8f9342561` | arrival-aware rest bound keeps a moved creature cast's pips creature-paid (gap 3); the three payer-level line-spare tests pinned to `LiveForce(0)`; new apply-level Treasure Hunt test |
| (this report) | `logs/line-payer/gaps-report.md`, plan status |

Windows CI: run `51769561346` (`49ee49f8b`) FAILED in unit tests with exactly the 4 cases section 3 lists for g1
(fixed by `8f9342561`). Run `51773827616` (`8f9342561`): **PASSED** (Windows build and checks green).

## 9. Recommendation

Adopt. Both gaps are closed by general fixes: one models a mechanism the payer refused, one corrects the native
sequence bookkeeping, and gap 3 is a correctness fix to the payer's own bound. With them in, the three rungs retire
outside NC on these results:
- 0 slower games in 17,100, one faster, and every deck net <= 0;
- NC digest-identical;
- order independent, with unit 5,417/5,417 and scenarios 797/797;
- no added CPU (-3.2% measured, inside the box's noise band).

This is a play change: 13 of 24 decks' digests moved in the A/B. So it lands with smoke and regression GT accepted,
which is the parent's step. Twelve rungs are now retired outside NC. Two line-protection rungs are still live outside
NC: the scaled-land route and line-float tap-first (demands outside the line), which were left alone as briefed.
The untap ritual's tap-ahead (`untap_x_mana_sources`, Reality Spasm) stays unmodeled. It is the last
tap-ahead kind still refused. The 12,762 EDF drops that are still refused were not broken down by kind here; that
breakdown is the next place to look if EDF's payer coverage matters.
