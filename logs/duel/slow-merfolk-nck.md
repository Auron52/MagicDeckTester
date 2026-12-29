# slow-merfolk: why Merfolk's own turns got 10-150x dearer between set8 (int12) and set9 (int13c)

Parent session 2026-12-29. Binaries: set8 = `build/scratch/duel/set8/mtg.kab` (wip/ctl-int12 f8d8f09d1), set9 =
`build/scratch/duel/set9/mtg.kab` (wip/ctl-int13 cc9aa4b3f). Case: `R13__Stompy__Merfolk__00` (Merfolk = side B,
deal identical to `S8__Stompy__Merfolk__00`). Replays (1 slot, small-job lane, set9 binary, `ctl-int11` tree):
`build/scratch/slow-merfolk/r1` (Merfolk side `b_flags {MTG_DUEL_LA_OPP_HOLDBACK: false}`) and `r2` (all defaults,
`MTG_NCK_TRACE=1`, the unit accounting). Patch: branch `wip/slow-merfolk` (pushed: f86266ada2 the two levers, 1ce5c3570e a comment fix -- the first commit's message
quotes the pool as 144,000; it is 720,000), worktree `.claude/worktrees/slow-merfolk`, syntax-checked only
(`g++ -fsyntax-only` on AIEngine.cpp and TurnSolver.cpp).

## TL;DR

* **The hypothesis (a finer NC-K root key splits worlds that used to agree) is NOT the cause.** The key axes that
  show up in the slow votes (`#sweep1`, ` dig`, `#refl...`) were already in set8 (set8's round-3 vote of the same game
  had 58 candidates over 7 completeness rounds, all with those tokens). `MTG_NCK_PASS_HOLD_KEY` never fired in this
  game (no `<pass> #refl` candidate) and `MTG_NCK_NEG_CAST_TIE` is a tie order (no search). `MTG_NCK_RESCORE_*` did not
  run (`rescored=0`).
* **The cause is the opponent model: s8fix-leaf item 1, `MTG_DUEL_LA_OPP_HOLDBACK` (608c1af4a1, default ON).** In
  Merfolk's lookahead the forecast Stompy side no longer attacks with every creature; it keeps home what the real
  declaration's team hold-back keeps. Its elves therefore stop dying in Merfolk's blocks, Merfolk's worlds read a kill
  one turn later (T5 instead of T4), the iterative deepening needs one more pass (d4 instead of d3, about 6x the work)
  or falls through to the rollout passes, and one world in eight fails to find the Master of the Pearl Trident win
  inside its budget -- so the 8 worlds DISAGREE where in set8 they agreed, and the NC-K vote (stage 2 + a completeness
  round) runs.
  * Replay r1, the same binary with only Merfolk's hold-back off: round 2 side B **agree0=8, no vote, 35.8 s
    (search ~0.6 s; the rest is the dev forecast)** against 1,130 s; round 3 side B agree0=8, 19 s against 1,273 s.
    Whole game: side B 118 s against 2,508 s, 0.44 M units against 3.83 M. (The r1 game diverged from round 2 side A
    on -- Stompy saw a different Merfolk forecast and attacked -- and Merfolk won on round 6 instead of 4: one game,
    no evidence either way about the lever's quality.)
* **Where the units go once the vote runs** (r2, a byte-faithful replay with `MTG_NCK_TRACE=1`, round 2 side B,
  `extra_units=1,929,404` against a pool of 720,000): stage-2 cells 556,728; the one completeness round 1,372,676
  (8 exclusion searches 249,088 + 62 cells 1,123,588). The pool is tested only BEFORE a round, so the round ran on
  556,728 < 720,000 and then spent 1.37 M. Of that round's cells, **666,453 units (59%) scored identity twins** of
  plans already scored: three `#sweep1` variants (provably inert in every duel deck of the small set) and the no-dig
  twin of a plan that could not dig. The two worlds whose own search fell through to the rollout passes (the
  hold-back's harder worlds) took 76% of all cell units.
* **The extra rounds bought nothing in this case and little in general.** Round 2 "changed" the pick to candidate 7
  `{Grove + MotPT #sweep1 dig}` -- the same executed line as the 7-world proposal (the sweep did nothing; life went
  20 -> 19 from the Grove tap in both builds). Across all 595 set9 votes, 61 played a completeness-round candidate:
  16 were such axis twins, 34 won the same number of worlds as the best stage-2 candidate and were at most 2
  summed win-turns better (one world one or two turns earlier: inside the noise of one budgeted restricted search),
  11 won one more world of 8.
* **Fixes, ranked:** (a1) sound fold, implemented, default ON: the end-of-main-1 sweep axis needs a gain engine;
  (a2) sound fold, designed: the NC-K exclusion round must still APPLY the excluded plans so the post-apply dedup /
  dig fold can skip their twins; (b) re-pricing, implemented, default OFF until its A/B: the completeness round is
  priced per candidate against the K-budget pool; (c) lossy, not proposed for adoption: listed with the data each
  would need.

## 1. Mechanism, step by step

### 1.1 The worlds got harder (the trigger)

Merfolk side B, round 1 (`Botanical Sanctum, Kumena's Speaker` in both builds), the 8 worlds' own proposals:

| | set8 | set9 |
|---|---|---|
| win found | T4 at d4 in 7 worlds | T4 at d4 in 2 worlds; T5 via the rollout passes (7 passes) in 5 |
| side B cpu | 20.8 s | 86.1 s |

Round 2 (`Waterlogged Grove, Master of the Pearl Trident`, attack with the Speaker -- the executed line is the same in
both builds):

| | set8 | set9 |
|---|---|---|
| own proposals | win T4 at d3 in 7 worlds, T5 at d4 in 1 | T4 at d3 in 1 world, T5 at d4 in 6, world 4 via rollout |
| world 2 | Grove + MotPT, win T4 at d3 | d1..d5 no-leaf all "no win", then the rollout passes: MotPT "no win", **land only "win T7"** -> proposes `{Grove dig}` |
| vote | none (all 8 agree) | 12 candidates, 1 completeness round, `extra_units=1,929,404` |
| side B cpu | 7.4 s | 1,130.6 s |

The matched 14 R13/S8 Merfolk games show the same drift over rounds 1-2: Merfolk own searches reach a rollout pass
48% of the time (set8 39%), turns-to-win 3.43 (3.25), and 668 restricted scoring searches against 407 (+64%) and 148
completeness searches against 97.

Why the hold-back moves the worlds: before 608c1af4a1 the lookahead's notional opponent turn
(`DuelChannel.cpp LookaheadOpponentCombatImpl`, `one_turn`) sent every untapped creature into our blockers; Stompy's
mana elves and 2/2s traded into Merfolk's lords every notional turn, so Merfolk faced an emptier board and its d3
search saw a T4 kill. With `ctrlblock::TeamHeldAmong` they stay home, block, and the kill moves to T5. **The model
change itself is right** (s8fix-leaf section "Item 1": it is the real declaration's own function, and in the real
set9 game Stompy did hold back where in set8 it attacked). Note the real game still ended in a Merfolk win on round 4
in both builds, i.e. one turn earlier than most set9 worlds forecast.

### 1.2 Why a disagreement now costs ~1,000 s

The NC-K decision (src/ai/AIEngine.cpp, the `s_nck > 1` block):

1. Stage 1: 8 own searches (one decision budget each: the in-duel turn budget `b_turn_budget_ms 100` -> 90,000
   units; `SearchBudget::NODES_PER_VIRTUAL_MS = 900`).
2. Stage 2 (`score(0)`): every proposal, the idle pass and the land-only twins, each searched on every world with
   the root restricted to it (`eval`, one decision budget per cell). Not bounded by any pool.
3. Stage 3 (completeness): `for (;;) { if (pool >= 0 && extra >= pool) break; <8 exclusion searches>; score(before); }`
   with `pool = K x Limit = 720,000`. **The pool is tested once per round, but a round costs K exclusion searches plus
   K cells per new candidate it finds.** Round 1 here found 8 new keys, so it scored 8 x 8 = 64 cells (minus the bound)
   after the test had passed: the decision spent 2.7x its pool (1,929,404 units).
4. With hold-back on, the restricted searches no longer find a T4 win at d3 and stop; they run d1..d4/d5 and the
   rollout passes on the hard worlds, so a cell there spends up to its whole budget (world 2's cells: ~65,000 units
   each against a 90,000 budget; see section 2), where in set8 there were no cells at all in this turn.

### 1.3 Half of the completeness round was identity twins (the waste)

The 8 keys round 1 added (worlds 0..7 searched with every scored key excluded):

| cand | key | what it is |
|---|---|---|
| 4 | `Grove + MotPT` | the **no-dig twin** of cand 0 (`... dig`); after MotPT both lands are tapped, Grove's `{1}` sac-draw cannot be paid, the base did not dig: same state |
| 5 | `Sink into Stupor/back + MotPT #rad1` | a real alternative (the MDFC land, paid untapped) |
| 6 | `Sink into Stupor/back #rad0` | a real alternative (land only) |
| 7 | `Grove + MotPT #sweep1 dig` | the **sweep twin** of cand 0: inert (see below) -- and the vote PLAYED it |
| 8 | `Stupor/back + MotPT #rad1 #sweep1` | sweep twin of cand 5 |
| 9 | `Grove + MotPT #sweep1` | sweep twin of cand 4 (itself a twin) |
| 10 | `Grove + MotPT #refl... dig` | a real alternative (an attack hold: keep the Speaker home) |
| 11 | `Stupor/back + MotPT #rad1 #refl...` | a real alternative |

Four of eight (4, 7, 8, 9) are the same executed line as a candidate already scored. Round 3 of the same game: 9 of 22
candidates are such twins (6 `#sweep1`, 3 no-dig). All set9 games: 42,569 restricted scoring searches, 28,321 (67%) on
completeness-round candidates, **7,734 (18%) on `#sweep1` twins** and 3,492 (8%) on no-dig twins (keys equal modulo
the token; the no-dig count is an upper bound since some digs are real), plus the exclusion searches that returned
them (11,820 completeness searches in all).

**Why the twins appear only in the exclusion round.** In an ordinary search a twin is free: both are
`PlanIsAxisVariant` (TurnSolver.cpp `PlanIsAxisVariantExceptOrder`: `sweep_choice >= 0`, `dig_choice == 0`), so the
post-apply dedup (`bp_seen_states`, FSLineWin) or the dig fold skips it against its base for one apply. The NC-K
exclusion filter (`nck::t_filter.Admit`, TurnSolver.cpp FSLineWin plan loop, `if (bp_root && g_rollout_nest == 0 &&
!nck::t_filter.Admit(p)) continue;`) drops the excluded base BEFORE its apply, so the dedup set never holds the
base's state, the twin is admitted, it wins the search (it IS the best line), and it comes back as a "new" root plan.
It is then scored on all 8 worlds, and since its cells are separate budgeted searches its values differ from the
base's by noise (cand 7 read T7 on world 2 where cand 0 read T8), which is exactly how the vote came to "change" its
pick to an identical line.

**Why `#sweep1` is always inert here.** The axis (TurnSolver.cpp "SEARCHED END-OF-MAIN-1 SWEEP") is emitted when
`state.dmg_events_armed`. In a duel every side whose own list holds a pain source is armed (DuelChannel.cpp
`PrepareDuelState` -> `OwnListArmsPainPay`, WP-L item 2, so the pain-aware payer runs). But pin 1 is read only by
`TapPainSourcesIfUseful`, which returns before tapping anything unless WE control a Purity
(`prevent_noncombat_to_self_gain`) or a Tamanoa (`noncreature_damage_lifegain`), and by `TapDripLandsIfUseful`, which
needs `OpponentLifegainUseful` (the drip branch the axis checks separately); `PainDeferQuery` reads only pin 0. No deck
of the small set holds either engine, so every duel search of a pain-land deck emitted a twin of every base plan.

## 2. Where the units go (r2: set9 binary, defaults, `MTG_NCK_TRACE=1`, round 2 side B)

The replay reproduced set9 exactly (`[nc-k] ... cands=12 rounds=1 dropped=3 pick=7 changed=1 extra_units=1929404`),
so it is a faithful repro. Decision budget 90,000 units (`b_turn_budget_ms 100`), pool = 8 x 90,000 = 720,000.

| part | searches | units | mean / search |
|---|---|---|---|
| stage 1: own proposals | 8 | (not in `extra`) | worlds 2 and 4 fell through to the rollout passes |
| stage 2: restricted cells, candidates 0-3 | 22 | 556,728 | 25,305 (max 92,426) |
| pool test before round 1 | | 556,728 < 720,000 -> round 1 runs | |
| round 1: exclusion searches | 8 | 249,088 | 31,136 |
| round 1: restricted cells, candidates 4-11 | 62 | 1,123,588 | 18,122 |
| **total `extra`** | 92 | **1,929,404** (2.7x the pool) | |

* **Identity twins (cands 4, 7, 8, 9) cost 666,453 units**: 59% of round 1's cells, 35% of the whole `extra`. The
  three `#sweep1` twins alone (7, 8, 9) cost 470,897; the no-dig twin (4) 195,556.
* **By world** (all 84 cells): world 2 (own search: no win to d5, then rollout) 719,677; world 4 (own search:
  rollout) 561,383; the other six worlds 4,673-122,158 each. The two worlds whose own search fell through to the
  rollout passes take 76% of the cell units: a restricted cell there re-runs d1..d5 no-leaf and the rollout passes
  for one plan. That is the hold-back's harder worlds showing up as cost.
* **What b1 would have done here:** at the round-1 test, extra 556,728 + 2 x 8 x 25,305 (one round of exclusion
  searches + one candidate's cells, at the stage-2 mean) = 961,608 > 720,000 -> no round: `extra` 556,728 instead of
  1,929,404 (-71%), and the vote is stage 2's (played: cand 0, the same executed line as the cand 7 actually played).
* **What a1 would have done here:** cands 7-9 never exist (the sweep variant is not emitted); round 1's exclusion
  searches then return the next plans down instead (not computable without the patched binary), so the saving is
  "up to 470,897 cells + whatever their exclusion searches cost", not a fixed number. a1 + a2 together remove all four
  twins (666,453 units of cells) from this round.

## 3. Did the extra rounds change the pick for the better?

* **This case: no.** Round 2's `changed=1` is cand 7, the sweep twin of the 7-world proposal; the executed line is
  identical (land Grove, MotPT, attack with the Speaker; life 20 -> 19 in both builds). Round 3's `changed=1`
  (`{land= + MotPT dig}`: hold the Sink into Stupor land drop) beat the 5-world proposal `{Stupor/back + MotPT #rad0
  dig}` only on world 7 (T6 against T8; T4 on the other seven for both). The real game won on round 4 in both builds.
* **All set9 votes** (595 votes, every deck; `build/scratch/slow-merfolk/margin.py`): 61 played a completeness-round
  candidate.
  * 16: an axis twin (sweep / no-dig) of an earlier candidate: no executed change.
  * 34: the same number of worlds won as the best stage-2 candidate, at most 2 summed win-turns better over 8
    worlds (one world one or two turns earlier). Under the duel objective (win %, not win turn) these are worth
    nothing, and a 1-2 turn difference on one world is inside the spread of two budgeted searches of the same line
    (cand 0 vs cand 7 above: T8 vs T7 on world 2, same line).
  * 11: one more world won of 8 (e.g. `S9__Cyclone__Stompy__01` seq 6, `S9__Merfolk__Cyclone__02` seq 29,
    `S9__Merfolk__MBurn__01` seq 39). These are the completeness rounds' real yield: ~2% of votes. Whether they are
    real or a budgeted no-win cell on the stage-2 side is not measured.

## 4. Proposed fixes, ranked

### (a) SOUND folds (default ON allowed)

**a1. The sweep axis needs a gain engine (`MTG_SWEEP_AXIS_ENGINE_GATE`, default ON; implemented, `wip/slow-merfolk`
f86266ada2, TurnSolver.cpp sweep axis).** On an armed board the "sweep anyway" variant is emitted only when a card
with `noncreature_damage_lifegain` or `prevent_noncombat_to_self_gain` is on the battlefield (any controller) or in our
hand / library / graveyard / sideboard / the exile zone. Without one, pin 1 cannot change any state this turn (the
function returns before its first tap), so the variant is a guaranteed identity twin: the gate removes a duplicate,
never a line, at every budget. The drip branch (`OpponentLifegainUseful` + a drip land) is unchanged; a goldfish
Prevent Damage board (Tamanoa / Purity in the list) is unchanged. Effect: every duel search of a pain-land deck
(Merfolk's Waterlogged Grove; any Horizon land) loses one apply per base plan, and the NC-K votes lose the `#sweep1`
candidates (18% of set9's scoring cells, plus their exclusion searches). Play moves only where a sweep twin was
played or tipped a bound (16 set9 votes played a twin); it is a play change to validate the usual way (unit tests,
smoke/regression GT), not a lever needing an A/B. Owed: a unit test (an armed duel state without an engine emits no
`sweep_choice` variant; with a Tamanoa in the library it does) -- not written, inference-only brief.

**a2. The exclusion round must apply what it excludes (designed, not implemented).** In FSLineWin's root plan loop,
under an EXCLUDE filter (`nck::t_filter.active && !include`), an excluded plan should still be applied and its
post-apply key recorded in `bp_seen_states` (and the dig fold's memo armed), then skipped without scoring; the
`continue` at the filter site moves to after the dedup-record block. Then any `PlanDupSkippable` variant that lands on
an excluded plan's state is skipped exactly as in the unfiltered search, so the completeness search returns the next
genuinely different plan instead of a twin. Sound by the same state-identity argument the dedup already makes: an
excluded plan was scored on every world, and a plan with the same post-apply state on a world has the same value
there; a twin that is NOT inert on some world j is not skipped on j and stays findable. Covers every axis
(`#sweep`, dig 0/1, land_slot, look-top, putback, ...), not just the sweep. Care points for whoever implements it:
the node-host path between the apply and the dedup (the pending breakpoint base whose children are scored and can
`return` a win, TurnSolver.cpp ~140842-141102) must not run for an excluded plan; the same filter sits in the wave /
tranche loops (`t_filter.Admit` at ~141691, 141922, 142046) and they need the same treatment; the extra applies are
charged to the budget (a re-pricing of the exclusion search, inert in what it can find). Expected effect on this case:
round 1 would have proposed 5, 6, 10, 11 (and whatever lies below them) instead of 4, 7, 8, 9.

### (b) Budget RE-PRICING, inert at an unlimited budget (the preferred shape)

**b1. Price the completeness round per candidate (`MTG_NCK_COMPLETENESS_PRICE`, default OFF; implemented,
`wip/slow-merfolk` f86266ada2, AIEngine.cpp).** Makes stage 3 do what its comment says ("while the cross-evaluation
has spent less than K decision budgets"): a round starts only if the pool left pays its K exclusion searches and one
candidate's K cells (estimated from the mean cost of the cells scored so far), and it admits the most-proposed new
candidates (then discovery order) that the pool left can score on every world; the rest are not candidates at this
budget. `pool < 0` (unlimited) never reads it, so every root plan stays findable and a larger budget admits
proportionally more. "Do nothing more" is untouched (the idle pass is a stage-2 candidate, always scored on every
world); the vote still branches over what it admits. For this case it caps round 2 side B at roughly the 8 own
searches + stage 2 + 8 exclusion searches (see section 2 for the units it would have kept), against 1.93 M today.
Default OFF because it moves shipped-budget play a lot (it removes most completeness scoring, the source of the 11
one-more-world picks above): needs a held-out A/B on the small set before the USER decides.

**b2 (idea, not implemented).** Fold a pass-count signal into the start gate: a world that reached its win only in a
rollout pass is the expensive case; its restricted cells could inherit the world's own committed depth as a ceiling
instead of re-running d1..d5 no-leaf first. Needs reading FullSearchLineHybrid's pass schedule before it is worth
writing.

### (c) LOSSY prunes (need data + the USER's agreement; none recommended now)

* **c1. Reverting / weakening `MTG_DUEL_LA_OPP_HOLDBACK`.** It is the cost driver, but it is a model correctness fix
  (the real declaration's own function); not proposed. Data that would matter: a pooled small-set A/B of win % with
  the Merfolk/Stompy/Cyclone/EE/MBurn sides' hold-back off vs on, and the per-node cost of `TeamHeldAmong` (a perf
  profile of one slow turn) -- if the fixpoint (rule blocks + `ProjectFrom` clock) is a large per-node cost, a cache
  keyed on the mirrored board is a sound speed-up, not a prune.
* **c2. A super-majority shortcut** (play the proposal when >= 7 of 8 worlds agree and the dissenter found no win for
  it inside its budget). Removes the vote exactly in this case, but it is a heuristic narrowing of the vote: needs a
  held-out A/B and a d8 b0 / large-budget check that the skipped votes do not hold the best line.
* **c3. A cap on completeness rounds** (e.g. 1). b1 already does the budget-faithful version; a fixed cap would be
  lossy at large budgets and is not proposed.

## 5. Open questions for the USER (none blocks the patch)

* **a1 default ON:** I shipped `MTG_SWEEP_AXIS_ENGINE_GATE` default ON as a sound identity fold (the variant provably
  cannot change a state without an engine). Default if you do not answer: ON, validated as a play change (unit +
  smoke/regression GT).
* **b1 adoption:** `MTG_NCK_COMPLETENESS_PRICE` is OFF pending a held-out A/B on the small set (win %, cost per game).
  The data says completeness rounds change ~10% of votes, about a fifth of them by one more world won.
