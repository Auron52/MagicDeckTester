# Step 2.0 -- the enumerator's payability walks ask the one applier (`MTG_LINEPAYS_WALKS`)

Branch `wip/step2-walks-20261227` (from `wip/step2-scope-20261227`). Default OFF. Flag-off is byte-identical
(25 decks x 12 games: every digest and every unit count equal to the census1227 binary).

## What is built

`lpwalk::Route` sits at the top of the three enumerator walks (`SubsetPayableSequential` = SPS,
`SubsetPayableWithFilters` = SPWF, `SubsetPayableAsExecuted`). Inside `EnumeratePlansCoreOnBoard` only (outside
it, and inside an apply, a Solve, human play, a deferred Karoo branch, or a trial, the native walk answers), the
verdict comes from `LinePaysWalkRoute`: the subset applied as a plan on a scratch board through
`ApplyPlanDirectLinePay` (the engine's own order chain, the line payer live). Yes = no cast drop and no
activation drop (the mana oracle's own sinks, `g_play_dropped_cast_sink` and `g_act_drop_sink`). A yes/no verdict
on a plan the enumerator already produced: no search branch, no cast-order enumeration. Under the NC guard, a
trial that consumed hidden information answers nothing (the native walk does). Memoised in the walks'
cross-enumeration memo (`SpsCrossEnumMemo`, salted apart). The order deciders (`PayableCastOrderCoreImpl`,
`OrderPaysSequentially`, `SeqWalkFixedOrder`) and `Solve::consider` are untouched.

Modes (value-carrying flag):

| mode | meaning |
|---|---|
| 0 | off (default) |
| 1 | FULL: the trial answers every routed walk (rescues AND vetoes) |
| 2 | native first, trial only where it refused (rescues only) |
| 3 | SHADOW, diagnostic: the trial runs, the native verdict is kept |
| 4 | CONFIRM: native first, trial only where it admitted (the applier vetoes the walk's phantom yes) |

Cost cuts in place: the walk's own sound supply pre-test (`SpwfProvablySupplyShort` / `SeqWalkProvablyShort`) runs
before a trial (cut 1.56M of 2.46M trial candidates on the cmp5 probe); FAIL-FAST (the trial stops at its first
cast drop, `MTG_LINEPAYS_WALKS_FAILFAST`, default on); a warm per-thread scratch board and the enumerated board as
the applier's rewind entry (two GameState allocations fewer per trial); optional pricing
(`MTG_LINEPAYS_TRIAL_UNITS`, default 0).

(Sections below are filled in from the measurements.)

## CPU: where the trial's cost goes

| probe | arms | result |
|---|---|---|
| ab1 (v2, 25 decks, 8000 games, 32 threads) | off vs FULL, no pre-test, no fail-fast | net +5 turns (4 faster, 9 slower); CPU +40.2% total; EDF +189%, Jumbo +154%, Sea +153%, AA +97%, Beasts +84%, Hinata +57% |
| cpu1 (v4, 8 decks x 48, 32 thr) | FULL / native-first / no fail-fast / 2 units per trial | +70.6% / +92.3% / +77.1% / +37.2% (Jumbo still +180%) |
| cpu2 (v5, +pre-test) | FULL; SPS-only | +25.3% (EDF +76%, Beasts +36%, Jumbo +31%, AA +30%); SPS-only +18.2% (EDF +47%) |
| lp1 (v6, cmp5 = 5 decks x 24, 1 thread, arms concurrent) | SHADOW | +133.7% CPU, **every digest identical** (the trial leaves no trace on play); trial_ms 277.6 s = the whole excess; 1.80M trials at ~154 us |
| lp2 (v7, cmp5, 1 thread, concurrent) | FULL | +35.7% (EDF +62%, Jumbo +46%, Beasts +42%, AA +21%, Sea +20%) |
| lp2 (v7) | CONFIRM | **+14.7%** (EDF +31.1%, Sea +14.4%, Beasts +11.3%, Jumbo +10.8%, AA +8.2%); 134K trials, 86% confirm the walk, 14% veto |

The excess is the trial itself (the shadow run proves it: identical play, CPU = trial time). A trial is the full
apply: the engine's order chain (`PayableCastOrderCore` -> `SeqWalkFixedOrder` / `OrderPaysSequentially`, i.e. the
walks themselves), `BatchPrepayMainCasts`, two board copies (one removed in v7), the memo key, and the fail-fast
unwind (~13% of a trial's samples). ~150 us against a walk's ~10-20 us. The memo hits ~20-27%.

## CMP (cmp5, v5 then v7): the trial against the native walk, per walk kind

v5 (before the companion fix): SPWF both-no 2.02M, lp-only 201K, native-only 26.6K, both-yes 132K; SPS both-no 341K,
lp-only 4.1K, native-only 294, both-yes 986. The lp-only (trial yes, walk no) SPWF verdicts were dominated by
**Kaheera to hand on T1**: the applier's CompanionToHand branch dropped an unpaid {3} fee with a bare `continue`, so
neither the trial nor the mana oracle saw a drop. v7 reports it (and v8 an equip that neither attached nor was
attached); lp-only fell to ~43K. v7's CMP still shows BOUND-VIOLATIONs (the pre-test says short, the trial pays) on
Beasts T3 {Chariot of Victory x2 + equips, Arbor Elf, Utopia Sprawl}: an equip drop the v7 build still could not see.

## Play A/B at play settings (v8, chain8: ab.json, 25 decks, 8000 games, seed 8910001, 32 threads, MTG_PGO=0)

Flag-off identity: ab8.off digests equal ab1.off on 25/25 jobs.

CONFIRM (mode 4): CPU **+5.6% total**, but **EDF +56.9%, Jumbo Cactuar +29.1%** (over the +25% kill line);
Treasure Hunt +18.5%, Wellwisher +17.7%, Sea +14.5%, Beasts +12.3%, others within about +/-9%. Play: **net +14 turns
(2 faster, 16 slower)**, most of it **Maze's End +13 (1 faster, 14 slower)**; Hinata +1, Walls +1, EDF -1.
FULL (mode 1): CPU **+54.9% total**, net +3 (5 faster, 8 slower). Stats: FULL 78.7M trials, 6,913 s of trial time;
CONFIRM 3.94M trials, 549 s.

Neither mode meets the bar: both fail the CPU kill criterion, and CONFIRM is net worse in play (Maze's End).
The Maze's End slower games are not yet checked at --depth 8 --budget-ms 0 (`/workspaces/MagicDeckTester/build/scratch/step2-walks/ab8.m4.moved.tsv`).
Default stays OFF; no walk deletion.
