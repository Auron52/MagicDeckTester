# The CPU cost of the Sea ENUM-GAP walk retries (2026-12-09)

Context: `MTG_WALK_LINE_SEQ` / `MTG_SPWF_LINE_HOLD` (522f23d8d, 5691523c9, e78b98beb; branch
`wip/sea-enumgap-20261209`) close three Sea Creatures ENUM-GAPs by binding the apply's line context
(sequence, hold, Aura-host scopes) in the two payability walks, but only on a RETRY of a walk the plain
pass refused. Against both levers off, e78b98beb cost Sea +51%, EDF +86% and Jumbo Cactuar +90% CPU
(300 games per arm, seed 32500000); Jumbo's play is identical in every arm, so its share is pure overhead.
This note records what the third agent measured and cut. Every cut below is EXACT: play is byte-identical
to e78b98beb (per-game digests, see "Validation").

## Where the cost is

* About 98% of retries stay refused (EDF, 32 games: `SubsetPayableWithFilters` 241k retries, 4.9k pay;
  sequential walk 274k, 627 pay). A retry costs 3-6x a plain walk.
* Inside a retry the cost is the line-keep rung (`LineReducerKeepHold`, ManaPayment.cpp), and inside the
  rung it is the **walk-mode no-fire search**: Jumbo seed 32500049 gi 500049 (one game, 12 s with both
  levers off, 37 s with them on) spends 19.4 s of its 22.2 s of rung time in 337,792 "strand-nofire"
  searches, every one in walk mode (`line-keep-walk amount=443547`: the summed amount pre-test failed and
  the rest "makes mana", so the hold-out and table search run with an in-order rest walk per option).
  About one no-fire search per retry.
* In that search (g49 profile): the payment table (`manaoracle::MinimalPayments`) 9.2 s of 19.4 s, the
  rest walks (`LineSeqRestPaysOn`) most of the remainder, then the amount bound, GameState copies and
  the greedy trial payments.
* Typical no-fire (Jumbo, MTG_LK_NOFIRE_DUMP sample): T1 `{Utopia Sprawl -> Forest, Wild Growth -> Forest}`
  on that one Forest; T2 `{Utopia Sprawl, Overgrowth, Chariot of Victory}` with Arbor Elf up. The same
  first payment of the same board is asked once per order of the subset and once per subset starting
  with it.

## Repeat census (diagnostic, removed after use)

64 games per deck, seed 32500000, keys built muted:

| question | Jumbo | Sea | EDF |
|---|---|---|---|
| SPWF retry, full mid-turn key + context + actions | 18% repeat | 46% | 20% |
| sequential-walk retry, same key | 5% | 1.3% | 5% |
| rung no-fire search (board + bill + context + rest of line) | 26% | 55% | 40% |
| **rung payment table (board + bill + payer context + ask)** | **92%** | **83%** | **75%** |

So the retry-level memo the brief proposed first (direction a) would reach at most a fifth of the
sequential retries; the table is where the repeats are. (The SPWF census also found 2 verdict mismatches
on EDF with a key of MidTurnStateKeyOfPayment + context alone: any retry-level memo needs the full
SPSX key, LibSig included.)

## What was cut (all exact; each a default-ON lever in HeuristicArm.h, `=0` restores the old path)

1. **`MTG_LKR_TABLE_MEMO`** (`manaoracle::LineKeepTable`, ManaOracle.cpp). The rung's table memoised per
   game on RefinePayment's key (MidTurnStateKeyOfPayment of the board, PayFieldsDigest, PayContextDigest,
   the bill, the paying-identity bits of subtype / big-spell / typed-Cavern sources) plus the ask
   (creature mode, creature ability, the no-sac route scope, the option cap) and the oracle's
   opponent-life keying; cleared per game and on a lever-arm change. The key is built muted; a hit replays
   the work counters and combat-pin reads the make recorded (the table's own payments are nested,
   `t_pay_nest > 1`, so they consult no cross-call cache). A make that moved budget units is not stored.
   `MTG_LKR_TABLE_MEMO_VERIFY=1`: 0 mismatches (Jumbo 635k hits, Sea 164k, EDF 279k; 64 games each).
2. **`MTG_LINE_KEEP_SEQ_WALK_HOST_GATE`** (`LineSeqRestAmountBound`). The walk's amount bound attaches every
   hosted land Aura up front; it no longer credits an Aura whose host every payment of this bill must tap
   (the board without it cannot cover the bill: UntappedManaUpperBound in both creature modes), because
   the walk untaps nothing and the bill is paid before the Aura resolves. Off wherever anything can re-tap
   a land (an untap-target-land source such as Arbor Elf, an untap-cost source, an ETB untapper in the
   line). Small: Jumbo g49 bound cuts 542,503 -> 552,445 (Arbor Elf disables it on most Jumbo boards).
3. **`MTG_SPSX_ISO_TABLE`** (`SpsCrossEnumMemo`). The game-scoped SubsetPayableSequential memo kept ONE
   table, so every isolated (bit-63) epoch -- play's own lookahead isolation, P18EpochIsolate -- cleared
   it on entry and the next play walk cleared it again. Isolated epochs now get their own table (flagged
   by the oracle-leak agent).

## Tried and dropped

* **Greedy-twin skip** (skip a table option whose board equals the greedy's, already refused): exact, it
  skipped 334k of 1.3M option walks on g49, but the walks it skipped fail fast and the GameState
  comparisons cost as much: no-fire time 11.75 s -> 11.56 s. Removed.
* **Retry-level memo** (direction a): not built; the census above caps it at 18-46% of SPWF retries and
  1-5% of sequential retries, below the table memo's reach, and the table memo already takes much of the
  same repeated work.
* From the previous agent: a summed joint-bill bound (UNSOUND on EDF), a sequence-reader reach cut (exact,
  useless), the no-choice cut (kept), and `MTG_WALK_RETRY_PLAYOUT_OFF` (lossy, a USER decision, default OFF).

## Measurements

Pooled batch `build/scratch/sea-enumgap-cpu4/` (b0f2e24ac, 300 games per arm, seed 32500000 gi 500000; arms in ONE
batch: `on` = shipped, `off` = both ENUM-GAP levers off, `nocut` = the three cuts off (= e78b98beb's play and cost),
`offnocut`). Process CPU (user+sys) per arm:

| deck | e78b98beb overhead (nocut vs offnocut) | now (on vs off) | the cuts' saving (on vs nocut) |
|---|---|---|---|
| Jumbo Cactuar | +77.8% | **+56.9%** | -15.1% |
| Eldrazi Displacer Flicker | +81.9% | **+46.9%** | -19.0% |
| Sea Creatures | +45.6% | **+22.7%** | -13.9% |
| Accomplished Alchemist | +10.9% | **+11.9%** | -0.4% |
| Beasts | +10.6% | **+3.5%** | -10.0% |

Digests: `on` == `nocut` and `off` == `offnocut` in every deck (play identical). Units identical except EDF `on`
3,329,214 vs `nocut` 3,326,266 (+0.09%, digest unchanged): attributed to MTG_SPSX_ISO_TABLE (a table-memo-only binary
kept EDF's c64 units exact; an SPSX hit replays the FIRST walk's counters, which need not equal a fresh walk's).
Jumbo seed 32500049 gi 500049 (the game that carried Jumbo's overhead): rung 22.2 s -> 14.4 s, table time 9.2 -> 1.8 s.
Repros (MTG_MANA_ORACLE=3): s30137005 T6, s30130115 T3, s30130893 T5 read MISS 0 with the levers on, 1 with both off.
Held-out identity run vs e78b98beb (ab3 manifest, 13 decks): `build/scratch/sea-enumgap-ab4/` -- see the handoff.

The target (a few percent on Jumbo) is NOT reached: the overhead left is the no-fire search itself (below).

## Pre-existing defects found on the way (not caused by these cuts)

* `MTG_SPS_XMEMO_VERIFY=1` on Sea (64 games, seed 32500000): 62 verdict mismatches (memo refused, walk pays; T4), the
  same with `MTG_SPSX_ISO_TABLE=0`. The SPSX key misses an input on this branch; first suspect: the retry's rung reads
  `TurnSolver::InRolloutPlayout()` (MTG_LKR_PLAYOUT_OFF), which is not in the key. Not yet checked with the levers off.
* `MTG_LINE_KEEP_SEQ_WALK_BOUND=0` + `MTG_LINE_REDUCER_KEEP_STATS=1` on EDF (64 games): 25 `[walk-bound-bad]` (why=3,
  the residual test), the same with the host gate off: the existing walk bound refuses walks that fire (e.g. T2
  {Wild Growth, Trace of Abundance} on Brushland + Wild Growth). Jumbo and Sea: 0.

## What is left

The remaining overhead is the no-fire search's rest walks, its amount bound and the greedy trial
payments, spread thin (no single function above ~30% of the rung). The next candidates, not built:
* A memo of the whole no-fire search result (26-55% repeats; the key must hold the rest of the line in
  full, the host scopes and every line global the rest walk reads).
* An exact pre-test that a bill has only ONE payment (then no repair exists), cheaper than the table.
* Whether the rest walk could share work between the options of one search (they differ only in which
  sources one payment tapped).

## Fourth agent (2026-12-10): stopped before any cut, route deprioritised

The USER deprioritised the incremental mana route in favour of a payment-solver redesign, so this pass stopped
after the first measurement. No cut was built, and play is unchanged.

* **g49 now** (Jumbo seed 32500049 gi 500049, HEAD f07b7e785, `MTG_LINE_REDUCER_KEEP_STATS=1`, one thread): 33.1 s of wall.
  The rung (keep_all, every call in crit mode) takes 15.3 s. Of that, strand-nofire is 328,747 searches and
  12.4 s (~38 us each, all in walk mode). The table now takes 1.8 s (9.2 s before MTG_LKR_TABLE_MEMO). Per no-fire
  search there are ~2 hold-out tries (657,651 held_try, 416,614 paid) and ~4 table options made (1,305,109 opt_try).
  The amount bound cut 552,445 walks.
* **Profile** (perf, same game, inclusive): LineReducerKeepHold 42.9%, LineSeqRestPaysOn 21.2% (LineSeqPayOn 16.6%,
  TapForCostBacktrack ~10%), GameState copies (operator= 11.3%, memmove 8.8% self), LineSeqRestAmountBound 5.2%,
  LineKeepTable 5.5%, MidTurnStateKeyOfPayment 3.9%. So the rest walks and the per-option board copies are most of
  what is left. That points at candidate 3 (sharing walk work between the options of one search) and at a walk-level
  memo, more than at candidate 2.
* **Census NOT run.** `MTG_LKR_NOFIRE_CENSUS=1` (WIP commit on this branch, diagnostic only and default off; it builds
  but has not been run) times every walk-mode no-fire search and every rest walk, and counts repeats with hashed
  keys: of the whole search per game, of each walk within its search, and of each walk across the game. It also
  splits the time into hold-out loop, table and option make, and counts outcome mismatches as a check on the key.
  To resume, run it on the c64 manifests (`build/scratch/sea-enumgap4/census.sh <bin> cen MTG_LKR_NOFIRE_CENSUS=1`)
  and on g49 before building either memo. Remove it (and its TurnSolver.cpp per-game hook) once read.
* Unchanged: CPU vs both levers off is still the d515e7e86 numbers above (Jumbo +56.9%, EDF +46.9%, Sea +22.7%,
  Alchemist +11.9%, Beasts +3.5%).
