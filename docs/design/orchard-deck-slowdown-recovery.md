# Orchard-deck slowdown recovery: Hinata and Stuffy Doll (2026-12-13)

Owner: Codex (`wip/orchard-recover-claude`; resumed 2026-12-14). Sibling for Creature Giving: `wip/cg-orchard-claude` /
`wip/cg-orchard-chain-edit`.

## The question

The Coin Flip landing (511b8c344; GT accept a92f296d1) moved every Hinata and Stuffy Doll row slower. Most of
it was attributed to the Forbidden Orchard rules correction: the pre-Coin engine created an illegal Spirit on
Orchard entry and at every turn start; the corrected engine creates one only when an Orchard is tapped for
mana (plus the legal "last-priority" tap before our untap step, `MTG_ORCHARD_LAST_PRIORITY_TAP`).

USER: *"We should not be accepting Hinata and Stuffy being slower..."*, *"There is no logical reason for them
to be slower"*, and for these two decks *"I don't think we should see any changes like that from Stuffy or
Hinata"*. Stuffy: *"If we need the mana in main 1 we create the token then. If we don't we create it at the
beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."* Rules
point: *"magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present"*,
and *"The token should be created before we cast and pay for the costs."*

So the bar is: zero slower games. A legal tap each turn reproduces the old Spirit count by every main phase,
so any game that is slower is a hole until shown otherwise.

## Apparatus

* OLD = 8513f5506 (pre-Coin tip; Hinata/Stuffy decklists, profiles and GT identical back to 25c36677a, the
  Coin branch base). Its Release build reproduces the pre-Coin `.wins` for all 101 slower games, digests
  included. NEW = 511b8c344 (src tree a374c31cc); reproduces the landed `.wins` for the same 101, digests
  included.
* Single-game manifests: `build/scratch/claude-orchard/mkman.py` (seed = row seed + gi, `game_index` = gi,
  identical job keys to `test/regression.sh`). Whole-tier manifest for the two decks: `mktier.py` ->
  `hs_tier.json` (22 jobs, 5,245 games; verified key-for-key against the harness manifest).
* Trace tools: `tr.py` (per-phase summary), `div.py` (first draw / action divergence), `spiritcheck.py`
  (Orchards tapped in a phase vs Spirits created in it).

## The slowdown, game by game (landed GT vs pre-Coin GT)

Searched rows (d3/d5, 2HG): 30 slower games, 8 faster. d0 rows: 71 slower (Hinata 53, Stuffy 18).

| row | slower | faster |
|---|---|---|
| hinata_smoke d3 s1001 | 30, 39 | 46 |
| hinata_smoke d5 s1001 | 39 | 11, 70, 89 |
| hinata_regression d3 s2002 | 13, 26, 40, 70 | 52 |
| hinata_regression d5 s2002 | 13, 26, 29, 70, 86 | 3 |
| hinata_regression d5 s3003 | 24, 70 | 4, 110 |
| hinata2hg_regression d5 s2002 | 17, 45, 70 | - |
| stuffy_smoke d5 s1001 | 7, 27 | - |
| stuffy2hg_smoke d5 s1001 | 7 | - |
| stuffy_regression d3 s2002 | 23, 27 | - |
| stuffy_regression d5 s2002 | 23, 101 | - |
| stuffy_regression d5 s3003 | 56, 94, 148 | - |
| stuffy2hg_regression d5 s2002 | 3, 23, 73 | - |

## Mechanism 1 (general engine bug): joint-prepay Orchard taps made no Spirit -- FIXED 2f6686ff4

`spiritcheck.py` over the 101 slower games' NEW traces flagged 94 of 2,382 phases where an Orchard went
untapped -> tapped and no Spirit appeared. Example: Hinata s2002 gi70 T2, Gamble paid `{R}` from the Orchard,
no Spirit. Cause: the joint line prepay (`BatchPrepayMainCasts`, `OwedActsJointPrepay`), used by both the
executor and the rollout, pays through `TapForCostBacktrack` directly, outside `TapForCostShared`'s
Orchard-trigger accounting, so the tap's trigger was never resolved. The opponent got fewer Spirits than the
rules give, and Act / Chain Reaction / Hinata's per-target discount saw fewer creatures.

Fix (commit 2f6686ff4, `OrchardPaymentTriggerScope`, ManaPayment.h/.cpp): every payment entry point
(`TapForCostShared`, `BatchPrepayMainCasts`, `OwedActsJointPrepay`) opens a scope that records the active
player's untapped Orchards; on a successful payment each one that ended tapped and whose tap site did not
already resolve its trigger (`OrchardTapTrigger` registers it) makes its Spirit. Nested scopes defer to the
outermost; a failed or unwound payment makes none. The combo-route TapLand site and the human pre-tap site
call `OrchardTapTrigger` directly. Verified: on gi70 the T2 Spirit appears and `spiritcheck` flags 0 phases.

## Mechanism 2 (rules ordering): an Orchard tapped while paying Blasphemous Act -- folded (fix 2)

USER: *"The token should be created before we cast and pay for the costs"* ... *"(to pay the higher cost for
Blasphemous Act)"*. Act's cost counts the creatures on the battlefield and is locked at CR 601.2f, before mana
is paid; a Spirit made by an Orchard tapped during the payment (601.2g) comes too late. The search already had
the legal alternative (a plan's Orchard `BankManaTap` runs before the plan's casts, `IsOrchardPreCastTap`,
and `SubsetPayableAsExecuted` credits the discount), but a plan that cast Act without that bank tap still let
the payer tap an Orchard during payment and lose the discount.

Fix (`OrchardPreTapForCreatureCost`, ManaPayment.cpp; `MTG_ORCHARD_COST_PRETAP`, DEFAULT ON): just before
either caster pays a printed-cost `cost_less_per_creature_on_battlefield` spell (`CastSpellFromHand` and the
rollout's `apply_one`, lockstep), the payment is dry-run on a copy; the Orchards it would tap (all untapped
ones when the bill is not payable as it stands) are tapped for mana BEFORE the cast through the engine's
pre-tap pipeline, which makes the Spirit, provided the discounted bill then pays on a second copy. Soundness:
the before-tap line taps the same Orchards, makes the same Spirits and pays a cost lower or equal, so it
dominates the during-payment line; the payment route is the standing mana-payment exemption, not a choice
inside the search window. Human play keeps the human's own taps. Chain Reaction needs nothing: its X counts
the creatures at resolution, and the payment's Spirit (fix 1) resolves before it.

Instant check (USER: *"If the spells were instants it would be possible to cast in response to the
trigger"*), from `cards.json`: Stuffy's creature-count payoffs, Blasphemous Act and Chain Reaction, are both
sorceries. Hinata (`decks/Hinata/Hinata.cod` against `cards.json` `types`): the sorceries that can target a
Spirit, for Hinata's {1}-per-target discount or more targets, are Crackle with Power, Distorting Wake and
Soulfire Eruption. Its target-count instants (Icy Blast, Reality Spasm, Magma Opus) could legally be cast with
the Orchard trigger on the stack, but a Spirit made before the cast is equally legal for them, so the engine's
one "tap before the cast" route serves both. No sorcery line in either deck can count a Spirit made after it is
cast.

## Hinata's Orchard pre-tap prune -- reader gate (fix 3, a completeness fold; no measured effect)

`MTG_HINATA_ORCHARD_TAP_PRUNE` (Hinata provider, `CollectedActionAllowed`, default ON) refused every Orchard
`BankManaTap` in autonomous search (its two default-OFF exceptions aside). The pre-cast tap is the only legal
way to have a Spirit on the battlefield while a later spell's targets are chosen (CR 601.2c) or its cost is
locked (601.2f); a Spirit made by the payer is too late. So the prune can remove a legal line (Soulfire
Eruption or Crackle taking the Spirit as one more target), which the completeness rule forbids.

Fix 3 (`MTG_HINATA_ORCHARD_READER_GATE`, DEFAULT ON) replaces the blanket refusal with a sound fold: an
Orchard pre-tap is admitted while the hand holds a READER, a spell whose cost or targets can count one more
opposing creature: Hinata's per-target discount spells with a variable cap or a cap above the always-present
opposing faces, Soulfire Eruption, or a creature-count cost. Without a reader the pre-tap is dominated. When
the plan needs the Orchard's mana, the payer taps it for the same mana and the same Spirit. Otherwise the
Orchard stays untapped, and its last-priority tap makes the same Spirit before our next turn without wasting
the float. A reader drawn mid-phase is seen by the breakpoint re-solve, which collects again on the new hand.

**Correction (2026-12-13, handoff 2).** An earlier version of this section said the whole Hinata tier was
byte-identical with the gate. That was measured on `build/scratch/claude-orchard/mtg-fix3`, which is NOT
f2a3d38f4: a binary built from exactly f2a3d38f4 (plus an inert print) gives different results and digests on
gi26, gi45 and gi516. The claim is withdrawn. The gate does admit pre-taps (per HAND: once a reader is in hand,
every Orchard prefix is paired with every plan), and the Hinata census below shows the cost of that. The HEAD
numbers are in "Tier after the folds" below.

An earlier reading also had the prune as gi26's cause, because `=0` turns gi26 from T7 into T6. That reading was
wrong: the `=0` game diverges at T3 on a pre-tap with NO reader in hand, which is exactly the dominated kind.
On HEAD, gi26 is T6 (= pre-Coin) both at row settings and at d8 b0.

## The incremental chain (USER: "an incremental change to the original ... then work from there")

Arms from the Creature Giving sibling (`build/scratch/claude-cg-orchard/arms/<arm>/{mtg,cards.json}`, run with
its `run_arms.sh` over `hs_tier.json`, all 22 Hinata/Stuffy smoke+regression rows, 5,245 games):

| step | slower | faster | note |
|---|---|---|---|
| OLD (25c36677a) vs pre-Coin GT | 0 | 0 | reproduces GT |
| OLD -> MAIN (b1fec9f78: the Spirit at the start of the main phase instead of the turn start) | 0 | 0 | all 22 row digests identical |

(later steps: as the sibling's arms are built)

## After fixes 1-3 on `mtg-fix3` -- INVALID (that binary is not f2a3d38f4; kept only as history)

**Everything in this section was measured on `mtg-fix3`, which is not HEAD** (see the correction in the fix 3
section). The rows, the slower-game counts and the d8 b0 table below do not describe any commit. In particular,
the two "persists at d8 b0" games recover on HEAD: Hinata s2002 gi26 is T6 at d8 b0 (pre-Coin T6, 49 s) and
Hinata2HG s2002 gi45 is T5 at d8 b0 (pre-Coin T5, 196 s). The valid numbers are in "Tier after the folds".

Rows vs pre-Coin GT / landed GT / fix3 (full table: `logs/orchard-recover/fix3_rows.txt`): Hinata d3 s2002
5.6000 / 5.6400 / 5.6267; d5 s2002 5.3933 / 5.4200 / 5.4200; d5 s3003 5.6733 / 5.6733 / 5.6667; smoke d3
5.4800 / 5.5000 / 5.5200; smoke d5 5.4000 / 5.3800 / 5.3900; 2HG d5 s2002 5.3333 / 5.3733 / 5.3467. Every
Stuffy searched row equals landed. Searched games slower than pre-Coin: Hinata 16, Stuffy 13.

d8 b0 (`ignore_play_profile`, one pooled batch over the 23 distinct slower games):

| class | games |
|---|---|
| (b) recovers at d8 b0 | Stuffy: all 13 (2HG s2002 gi3 at T7 = pre-Coin). Hinata: s2002 gi13, gi19, gi29, gi70, gi86; s3003 gi24; smoke s1001 gi22, gi30, gi39 |
| persists at d8 b0 | Hinata s2002 gi26 (T6 -> T7), Hinata2HG s2002 gi45 (T5 -> T6) |

(On HEAD both "persisting" games recover at d8 b0; see the top of this section.)

## Hinata2HG s2002 gi45: the T1 tutor target, a budget miss (class b)

The pre-Coin T5 line is legal on the new engine. A claude-play replay (env `MTG_START_LIFE=30
MTG_OPPONENT_HEADS=2`) wins T5: T1 Gamble -> Forbidden Orchard; tap the Orchard every turn (five Spirits by T5
main 2); Soulfire Eruption RRR on nine targets; Crackle with Power X=3 at both heads. Bisect at row settings:
with T1 Gamble -> Orchard forced, `--budget-ms 30` then the engine's own play wins T5. So the one decision the
row budget misses is T1's tutor target (the search picks Sol Ring). d8 b0 finds it (T5, 196 s on HEAD).

## The Orchard branching censuses (13 slower Stuffy games, 17 Hinata games; 1 thread, `MTG_BF_CENSUS=1`)

Stuffy (`build/scratch/claude-orchard/census/{old,head,b4}`; b4 = the Stuffy reader fold):

| census | units | decisions | candidates | mean width | max width | top action |
|---|---:|---:|---:|---:|---:|---|
| OLD | 215,430 | 11,317 | 55,282 | 4.88 | 126 | Loran's Escape 20,636 |
| HEAD (f2a3d38f4) | 1,640,270 | 27,192 | 628,866 | 23.1 | 1,581 | Forbidden Orchard 702,430 |
| Stuffy fold (b4) | 278,325 | 13,283 | 66,504 | 5.01 | 156 | Loran's Escape 23,282 (Orchard 3,337) |

On the fold, 12 of the 13 games equal OLD's turn; the exception is stuffy_regression_d3_s2002 gi23 (T5 against
OLD T4), checked at d8 b0 below. Fixes 1-3 do not touch Stuffy search (HEAD equals fix 1 per game).

Hinata (`census/{hold,hhead}`, the 17 games of `hin_slow.json`):

| census | units | decisions | candidates | mean width | max width | Orchard candidates |
|---|---:|---:|---:|---:|---:|---:|
| OLD | 1.34M | 48,804 | 514,625 | 10.5 | 19,042 | none |
| HEAD (f2a3d38f4) | 7.25M | 86,335 | 5,093,160 | 59.0 | 327,057 | 7,178,458 |

The Hinata reader gate admits per HAND, not per PLAN, so the explosion was still there: with a reader in hand,
every Orchard prefix (each Orchard, each colour) was paired with every plan on its board, reader or not.

## Stuffy Doll: the Orchard reader fold and the Chain Reaction credit (efd82c039)

* `MTG_STUFFY_ORCHARD_READER_FOLD` (DEFAULT ON, a sound fold; proof at `StuffyOrchardTapHasReader`,
  DecisionProviders.cpp). USER: *"If we need the mana in main 1 we create the token then. If we don't we create it
  at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."* An
  explicit Orchard pre-cast tap is collected only when a sweeper (Blasphemous Act, Chain Reaction) could be cast
  this phase, and kept only in a plan that casts one. A plan that taps and casts no sweeper is dominated by the
  same plan without the tap: the payer can tap the same Orchard for the same mana and Spirit, and otherwise the
  untapped Orchard still makes that Spirit before the next sweeper or at last priority.
  **Correction (2026-12-13, this branch): as first landed the fold was NOT sound.** Loran's Escape (in the list)
  targets any artifact or creature, either side, so a pre-cast tap can create the Spirit that Escape then targets.
  The plan without the tap cannot do that, because Escape's target is chosen before the payer's tap makes its Spirit.
  An Escaped Spirit survives a main-2 Blasphemous Act into the next turn (one more opposing creature for the next
  sweeper), so that plan is not dominated. The existing unit test *"Orchard prefix admission: Escape can target the
  Spirit a real selected tap creates"* caught it: it had never been built against the fold, because the mtg-test
  target was not rebuilt after efd82c039. Escape now counts as a reader in all three hooks: the tap is collected
  whenever Escape is in hand (either main) and kept in any plan that casts Escape. New unit test *"Stuffy Orchard
  reader fold: a sweeper or Loran's Escape keeps the tap, anything else drops it"*. The other Spirit-targeting
  effects in the list are not readers of their own: the Shaman en-Kor pull rides a sweeper (already a reader), and
  Guilty Conscience hosts only our creatures. Hinata's fold has no such gap: its main-deck non-readers that can
  target a Spirit (Distorting Wake, Icy Blast, Memory Lapse, Remand) are goldfish-inert or target spells, and Dregs of
  Sorrow and Aether Gale are sideboard only. The Hinata unit test *"Hinata automatic payoff preparation restricts
  pre-Hinata banks to selected Soulfire"* had a stale expectation (it assumed nothing was restricted with the payoff
  prep off). It now pins the fold explicitly and checks it.
* `MTG_STUFFY_ORCHARD_CHAIN_CREDIT` (DEFAULT ON, greedy only: the d0 runner and the beyond-horizon playout). A
  selection casting Chain Reaction is credited 3 per opposing creature its Orchard prefix adds; without it the
  greedy (bare Orchard tap priced -1) always left the Orchards to the payer and cast a smaller Chain Reaction (d0
  gi204: X 8 instead of 10, the kill a turn later).
* Both are per-job manifest levers (`HeuristicArm.h`).

## Hinata: the plan-level Orchard reader fold

`MTG_HINATA_ORCHARD_READER_FOLD` (DEFAULT ON, a sound fold; proof at `HinataOrchardReaderFoldOn`,
DecisionProviders.cpp). The reader gate (fix 3) decides per hand; this fold decides per plan. An Orchard pre-cast
tap is kept only in a plan that casts a READER (`HinataOrchardReaderDef`, now shared with the gate: a per-target
discount spell with a variable cap or a cap above the opposing faces, Soulfire Eruption, a creature-count cost).
Plan A (pre-tap, no reader) is dominated by plan B (no pre-tap): B's payer can tap the same Orchard for the same
mana and Spirit (fix 1); otherwise B's untapped Orchard keeps any colour and its Spirit can still come before a
later reader (a later phase's pre-tap, a breakpoint continuation after a mid-phase draw, or the last-priority tap);
no spell in A reads the Spirit, and goldfish Spirits never block or attack. It acts through the existing provider
hooks (`CollectedOrchardTailAllowed`, applied early by `CollectedOrchardTailSelectionAllowed` inside each
prefix's tail enumeration, and `SelectedPrefixActionsAllowed` for the greedy's selected prefix), so the searched
menu, the depth-0 runner and the beyond-horizon playout read the same fold. The do-nothing plan carries no tap and
is untouched.

Interaction with the Hinata main-2 branch (`wip/hinata-main2-claude` d8649e70d: `RockXCredits` and the subset
credit under `MTG_HINATA_ALL_MAIN2`; not merged here): that branch touches no Orchard tap. Its main-2 plans that
pre-tap an Orchard for a Soulfire or Crackle cast a reader, so the fold keeps them; a main-2 plan that pre-taps and
casts no reader is dropped exactly as in main 1. `MTG_HINATA_PAYOFF_ORCHARD_PREP` keeps its own tail/selection
logic after the fold's test (with Hinata in play it uses automatic preparations, which the fold does not touch).

(Tier numbers, d8 b0 and the depth-0 classification follow as they are measured.)

## Hinata s2002 d5 g29: root-caused (no executor divergence, no in-window greedy)

Fold arm T7; pre-Coin T6; HEAD f2a3d38f4 T6; d8 b0 on the fold binary T6. T1 hand: Icy Blast, Hinata, Forbidden
Orchard, Gamble, Reality Spasm, Irencrag Feat, Remand. The fold plays T1 Orchard + Gamble -> Sol Ring, and the
random discard takes the Sol Ring.

The earlier reading ("the root prefers hold, projects T5, yet Gamble is committed from an untraced layer") was a
misread of the two root dumps. Backtraces under gdb (`__fprintf_chk` on the `[fs-root] tail` line) show that both
dumped root searches come from the SAME `FullSearchLineHybrid -> FullSearchLine` call, from two call sites of the
emulated ladder's `run_pass` lambda. `MTG_TRACE=search` prints `T1 emul pass=1 V done win=5 cost=65 leaves=26
ch=28568` and no further T1 pass. So:

1. **Block 1 is the value-leaf warm-up pass at depth 1 (V).** Its "hold" tail is T5. The emulated ladder never
   commits a value warm-up line: "The committed line must be the HEURISTIC's at the depth the heuristic ladder
   would have committed" (TurnSolver.cpp, the `while (last_done >= 1 && !ran_h[last_done])` fallback).
2. **The start gate stops the ladder at depth 1.** The budget is 30 virtual ms = 27,000 units
   (`NODES_PER_VIRTUAL_MS` 900). Pass 1's heuristic-equivalent cost is `ch[1]` = 28,568 units (65 units plus the
   learned R, about 1,096 units per leaf, times 26 leaves). The pass-2 estimate is `6.0 x 28,568` = 171k units,
   far past `1.10 x` the remaining budget. So `gate_fits(2)` fails.
3. **Block 2 is the heuristic replay of depth 1, and it is the committed line.** Its root scores: Gamble (first
   breakpoint child) T7, "Orchard, cast nothing" (hold) T7, defer-the-land T9. That is a tie on win turn.
   Root ties go to the incumbent, i.e. the plan scanned first. Plans are scanned in provider order (Gamble, val
   100, before hold, val 0), so Gamble is committed. That is ordering, which the NO-GREEDY rule allows: both
   plans were searched to the same win turn.
4. **Why hold reads T7 with the fold but T6 without it.** Without the fold, hold's tail is a TT hit on the T2
   state already solved under the bare-tap plan (T6). That subtree's T6 comes from T2 `Gamble + Orchard pre-tap
   -> Izzet Boilerworks`, Boilerworks bouncing the tapped Orchard, and then the beyond-horizon greedy from T3
   (`MTG_FS_ROOT_DUMP_SIM=1`). With the fold, the same T3 state (Boilerworks in play, Orchard in hand) plays out
   T8 instead of T7, because the greedy playout reads the fold too:
   * NOFOLD greedy: T3 m2 bare Orchard tap, T4 m1 bare tap (the Orchard's mana floats unused, so Hinata waits),
     T5 Hinata, T6 Ponder (sees Crackle with Power), T7 kill.
   * FOLD greedy: no bare taps (last-priority taps make the same Spirits), Hinata a turn EARLIER (T4 main 2),
     Ponder a turn earlier (T5). That Ponder's three-card window misses Crackle, which arrives T8.

   The difference is draw luck in a single beyond-horizon greedy playout (when Ponder is cast decides which
   window it sees). The fold makes the greedy's mana use strictly better here, but that does not make the luck
   better. This is the permitted greedy site (beyond the horizon), so it is not a NO-GREEDY defect. It is not a
   rules defect either: last-priority taps are modelled in the rollout (`PerformOrchardLastPriorityTaps`, lockstep
   with `GameEngine::UntapStep`), so the Spirit counts match.

**Verdict:** a budget-ordering effect, not a defect. At the row budget the T1 decision is searched to depth 1 only.
At that depth hold and Gamble tie on a noisy greedy estimate, and the provider order breaks the tie. At d8 b0 the
search reaches hold's real T6 and the game is T6, so it recovers (class b).

## Hinata depth 0: the greedy's Orchard collection prefix (MTG_HINATA_ORCHARD_HOLD_EVAL)

d0 rows vs pre-Coin GT (a92f296d1~1). Means and the turn sum count a non-win (not won by turn 8) as 9; an earlier
draft used 21 for the turn sum, which overweighted non-wins:

| arm | smoke d0 s1001 | regression d0 s2002 | slower | faster | net games | turn sum |
|---|---:|---:|---:|---:|---:|---:|
| pre-Coin GT | 6.7380 | 6.7870 | | | | |
| landed GT (a92f296d1) | 6.7610 | 6.8080 | 53 | 13 | +40 | +44 |
| f2a3d38f4 behaviour (folds off) | 6.9070 | 6.9510 | 313 | 38 | +275 | +333 |
| fold (78a6eb890) | 6.8050 | 6.8510 | 150 | 28 | +122 | +131 |
| fold + `MTG_HINATA_ORCHARD_READER_GATE=0` (old blanket prune) | 6.7590 | 6.8070 | 48 | 11 | +37 | +41 |
| **fold + hold eval (`mtg-b7`, 8dd5a4195)** | **6.7590** | **6.8070** | 49 | 12 | **+37** | **+41** |

Hold eval vs landed GT: Hinata d0 net -3 games, turn sum -3. The hold eval and the blanket prune give the same
result on 998 of 1000 games in each row. Stuffy d0 (identical on `mtg-b6` and `mtg-b7`): net -7 games, turn sum
-13 vs pre-Coin (landed GT: +9 / +14), so it is better than both.

**Mechanism.** In the 57 traced slower games (all 17 non-wins plus 40 one-turn losses), the first divergence from
pre-Coin is the same every time: the new game taps Forbidden Orchard (`ABILITY`) in a main phase where pre-Coin
cast its reader straight away. The greedy's `SolveCrackFirst` scores every collected Orchard prefix (each Orchard,
each colour face) with `SolveUncachedBody` on the post-tap board, and adds the prefix's bank value (+2 per Orchard,
the default `BankManaTapEval`) to the tail's value (`AttachCollectedOrchardPrefix`). When the plain tail and the
prefix tail tie on `wins_this_turn`, the +2 per tap decides, so the greedy pre-taps whenever any tail is admitted.
Two failure shapes follow:

* **Unpayable colour face (the non-wins).** d0 smoke gi81 T6: both Orchards are tapped for W (the first colour face
  of the tie), then Reality Spasm `{U}{U}` is COLOUR-short (`MTG_AFFORD_AUDIT=2`: pool W2 R1 + Izzet Boilerworks +
  Mountain), Irencrag Feat and Crackle follow it down, and the same thing repeats every turn until turn 20. The
  colour-blind projection (`supply=17 >= mv 16`) scored the tail as a win on the W board.
* **Stranded flexible source (the one-turn losses).** d0 regression gi176 T4: Orchard tapped for R before Soulfire
  Eruption (a legal reader: one more exile target). That R pays Soulfire. After Soulfire's reveal, the Reality
  Spasm chain that pre-Coin ran in the same main phase is no longer payable, because the Orchard was the second
  blue source. T5 instead of T4.

**Fix (greedy heuristic site, permitted; search only re-ordered).** `MTG_HINATA_ORCHARD_HOLD_EVAL` (DEFAULT ON) prices
a Hinata Orchard pre-cast tap at -1, the twin of Stuffy's `MTG_STUFFY_ORCHARD_HOLD_EVAL`. A collected prefix then
wins the greedy only when its tail is worth more than the plain tail. In search the pre-tap plans are all still
enumerated and scored; only their order moves.

**The residual: all 49 games slower than pre-Coin on `mtg-b7` (hold eval) are pre-Coin illegal Spirits.** Traced
old vs new (`build/scratch/claude-orchard/d0b7/tr`, `etbclass.py`). Two classes:

* **46 games: the free turn-start Spirit.** Pre-Coin made each Orchard's Spirit at the start of the turn in which the
  Orchard would be tapped. Its main-phase payment tap then made none (e.g. regression gi171: old has 2 Spirits at the
  T2 draw, new has 1 until the T2 main-1 payment tap). Every Spirit therefore existed before any main-phase reader, at
  no cost. Legally, a Spirit that early needs an explicit pre-cast tap, which commits a colour face and a float that
  empties at the phase end. Whether these are "justified losses" is the USER's call (open question).
* **3 games (smoke gi64, gi331; regression gi826): Soulfire Eruption targeting the Spirit its own payment tap
  creates.** That is illegal: targets are chosen before costs are paid (CR 601.2c/h). Example, gi64 T5: old cast
  Soulfire with 4 targets for {2}{R}{R}{R}, including that Spirit, then Reality Spasm, untap, and Crackle for the
  kill. New made 3 targets for {3}{R}{R}{R} and could not pay the follow-ups. Here a legal twin gives the same board:
  pre-tap the Orchard, then cast Soulfire with 4 targets. The greedy had that prefix and declined it (hold eval -1,
  and the tail cannot see the extra target). **Fix (greedy only, 2672383cf):** under `MTG_HINATA_ORCHARD_HOLD_EVAL`,
  `GreedyPrefixValueAdjustment` credits 2 per generic mana a selected Orchard prefix saves a selected Soulfire under
  Hinata (the JOINT_EVAL arm's formula; JOINT_EVAL's lossy collection prune stays off). Measurement on `mtg-b9`:
  pending (see handoff4).

**Last-priority taps (USER 2026-12-13: "we should still tap orchards before the end of turn when goldfishing with
these decks").** `PerformOrchardLastPriorityTaps` (default ON) taps every untapped Orchard of the active player just
before our untap step. It is called at the same point by the executor (`GameEngine` UntapStep, the d0 path) and by
the rollout's turn transition (TurnSolver, for searched lines and the playout). So the reader folds are
timing-identity folds: a Spirit that is not made pre-cast is made at end of turn, and the next turn's board is the
same. Checked on the 49 traced b7 d0 games: in 70 turn-ends with an untapped Orchard, every one gave its Spirit at
last priority, and none was missed. An extra opposing creature is never worse in these goldfish decks. The
opponent's creatures never block or attack. Every reader only gains: Chain Reaction X, Blasphemous Act's cost,
Soulfire's targets (optional, any number), Crackle and Reality Spasm discounts. The Spirit-targeting non-readers
(Distorting Wake, Icy Blast) are goldfish-inert.

**Unit tests and scenarios on `mtg-b8` (ba933fafa):** all 4902 unit cases pass. `unit_par` exits 3 because one
case ("An attempted draw from an empty library is unsatisfied", test_gods_dredge.cpp) ran and passed but a stderr
diagnostic split its duration line. That is a counting artifact, unrelated to Orchard. Scenarios: 726/726 pass.

## Session 5 (Claude, 2026-12-13): binaries, the Soulfire target credit, and the greedy's Orchard branching

**Binaries.** `mtg-b9` = 2672383cf (hold eval + Soulfire generic credit). `mtg-b10` = b87cf8f72: b9 + e96f4eb3b (Soulfire
TARGET credit, below) + the two Creature Giving commits cherry-picked from `wip/cg-orchard-claude` (119e90506 = 9919fc478,
the whole-turn prepay's Orchard taps now make their Spirits; b87cf8f72 = c3d4aca2e, a selected Orchard-tap plan must be
payable as executed with its pinned face). Every measurement from b10 on includes both CG commits; b9 and earlier do not.

**The 49 d0 residual games, re-read.** `pretapcheck2.py` (scratch) finds, per game, the first phase where the old and new
traces differ in actions OR in our own board/hand, and the Spirit gap there. 39 games: the gap is no larger than the
number of Orchards pre-Coin itself tapped in that same phase ("SAME"), and in all but a handful the phase's first
differing action is a Soulfire Eruption with one or two fewer opposing creatures, i.e. fewer exiled cards, a different
library and a different game from there. The legal twin of pre-Coin's phase is to tap those same Orchards for {R}
before the Soulfire: the float pays one of Soulfire's {R}{R}{R} and the Spirit is one more target. 6 games ("EXTRA"):
the gap is covered by untapped Orchards, but pre-Coin used fewer of them in that phase, so a pre-tap commits Orchard
mana that pre-Coin spent in a later phase. 4 games ("NOGAP"): the 3 own-payment-Spirit games (gi64, gi331, gi826) and
gi267 (an Orchard played that turn: pre-Coin's ETB Spirit; the legal twin is the same R pre-tap before T7's Soulfire).

**The Soulfire target credit (e96f4eb3b, `MTG_HINATA_ORCHARD_SOULFIRE_TARGET_CREDIT`, default ON under the hold eval,
greedy only).** The hold eval prices a bare Orchard pre-tap at -1, and the tail's value cannot see an extra exiled
card, so the greedy never took the R pre-tap. `GreedyPrefixValueAdjustment` now credits 2 per Spirit the prefix adds
that a RED float pays for (with or without Hinata), when the selection casts Soulfire. Net +1 per such tap.

**Census b6 vs pre-Coin (17 Hinata games), read for what the units hide.** Search candidates are lower than pre-Coin
(la_cand 413,663 vs 477,913), but the GREEDY scored 10.5M subsets against pre-Coin's 1.2M (8.7x), and search subsets
936K vs 536K. Units do not count greedy subsets (`bf_scored`), which is why units read +10% while per-game CPU read
+50% (150 s vs 100 s). The greedy carries each Orchard twice: as an odometer group in the ordinary walk (each Orchard
multiplies every subset by 1 + its demanded faces, priced on the PRE-tap board) and again in the collected-prefix walk
(`ForEachOrchardCollectionPrefix`, which scores each tap sequence's tail on the real post-tap board).

## Session 6 (Claude, 2026-12-13): where the searched Orchard branching comes from

**Bisect of the 17-game Hinata census** (`build/scratch/claude-orchard/census/h<bin>`, 1 thread per game, `MTG_BF_CENSUS=1`):

| binary | units | searched subsets | greedy subsets | Orchard searched cands | CPU s |
|---|---:|---:|---:|---:|---:|
| pre-Coin | 1.34M | 0.54M | 1.20M | 0 | 100 |
| b6 (78a6eb890, plan-level reader fold) | 1.47M | 0.94M | 10.5M | 109K | 150 |
| b7 (8dd5a4195, + Hinata hold eval) | 2.43M | 3.99M | 7.3M | 375K | - |
| b9 | 2.43M | 3.96M | 7.2M | 376K | - |
| b10 | 1.91M | 2.59M | 8.4M | 259K | - |
| b11 | 1.97M | 3.21M | 3.74M | 304K | 188 |
| b12 | 2.22M | 2.67M | 3.58M | - | 182 |

The searched jump is at b7, the hold eval. It only changes the Orchard tap's action eval (2 -> -1), and the searched
walk never prunes on value, so the plan set at any one state is the same. What changes is the MOVE ORDER: at -1 every
Orchard pre-tap plan sorts behind its untapped twin, and the lookahead finds its strong lines later and cuts less.
Hinata s3003 d5 g70 plays the identical game on b6 and b7 (same digest) with 23,707 vs 94,644 units and 4,533 vs
74,576 searched subsets; `la_cand` 7.7K -> 39K, `la_bp_wave` 1.4K -> 31K. Fix: `MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY`
(default ON): the Hinata and Stuffy hold evals apply only inside the greedy picker (`TurnSolverInGreedySolve()`,
now raised for the whole `SolveUncached`, so the collected-prefix walk's tap prices are greedy too). Order only.

**The searched enumerator carries every Orchard twice.** `EnumeratePlansCore` runs the ordinary walk WITH the flat
Orchard bank candidates (selected-prefix subsets, priced on the pre-tap board) and then the collected-prefix walk,
which re-enumerates a full tail on each real post-tap board. Counters (`MTG_ORCH_ENUM_DIAG`, TEMP) on b12, 17 games:
ordinary plans 827K, of which 376K carry an Orchard tap; prefix plans 620K. `MTG_SEARCH_ORCHARD_FLAT_FOLD=1` (TEMP
lever: the ordinary walk drops its flat Orchard taps) cuts searched subsets 2.58M -> 1.10M and CPU 166 s -> 121 s,
with every game's turn equal except smoke d3 g39, T6 -> T5 (= pre-Coin). NOT yet adopted: 118K of the 376K flat
plans have no prefix-walk plan with the same signature (`Sig`: land, sorted taps with faces, then each action's
kind/card/hand index/X/source/float/targets), so the flat walk offers plans the prefix walk does not. Whether those
are lines the fold would lose or duplicates under another encoding is the open check (dump: `MTG_ORCH_ENUM_DIAG_SHOW=1`).
Canonical check: every one of the unmatched plans in the two-game dump (`$S/unm`) is a two-Orchard plan whose faces are
swapped between the Orchards (11R,12W against the prefix walk's 11W,12R): the same board, which the prefix walk's state
fold keeps once. The signature has to canonicalise interchangeable Orchards before the fold can be called sound.

**Promotion.** b12's generalised promotion (any plan, kept only when executing both showed it dominating) measured Hinata
d0 +23 net games against b11's Soulfire-only form +19 (+21 with promotion off) and cost 45x the d0 CPU (smoke 140.9 s vs
3.2 s): it executes an ApplyPlan pair in nearly every greedy solve. b13 restores the Soulfire-only form.

**d0 smoke gi350 (the kill-turn shape), root-caused.** Pre-Coin and the new engine exile the SAME seven cards with
Soulfire Eruption when the new engine pre-taps the Orchard (pre-Coin had five free Spirits; the new board has four plus
the pre-tap's). b12 does not pre-tap (six targets: Crackle with Power stays in the library) and wins T6. b11 pre-taps for
{R} but then the payer strands the blue (`MTG_FLOAT_TRACE`): the bill reaches the payer as {R}{R}; it taps the Mountain
for {R} and feeds Cascade Bluffs from an Island for {R}{R}, three red for a two-red bill, leaving {R} floating and one
Island. Reality Spasm's {U}{U} is then unpayable, so neither Spasm nor the exiled Crackle is offered. Pre-Coin's payment
left both Islands. The legal line (pre-tap {R}; Mountain feeds Bluffs for {R}{R}; Spasm twice off the Islands; Crackle
from exile) reaches pre-Coin's T5, so this game is NOT a justified loss: it is a payer source-choice defect with a filter
land (mana-payment exemption site), to fix in the per-cast payer.

**b13 measurements (chain_h).** Hinata census (17 games): units 1.63M (b12 2.22M, pre-Coin 1.34M), searched subsets
1.40M (b12 2.67M, pre-Coin 0.54M), CPU 132 s (b12 182 s, pre-Coin 100 s); 15 of 17 games at the pre-Coin turn (left:
2HG s2002 g45 T6 and reg d5 s2002 g29 T7, both budget cases that recover at d8 b0). With the greedy-only lever off
(`hb13go0`) the numbers return to b11's (3.12M subsets, 180 s). The searched flat fold on top (`hb13sf`) gives 1.46M
subsets / 126 s: most of its earlier gain was the move-order effect. Stuffy census: greedy-only moved s3003 d5 g56
T4 -> T5 (59.6K units), so the lever is now HINATA ONLY (Stuffy's hold eval keeps ordering its search, as landed).
d0, b13 vs flags off (2000 games per deck): `MTG_GREEDY_ORCHARD_FLAT_FOLD` Hinata -5 net games, Creature Giving -23,
Coin Flip -14, Stuffy +1; `MTG_GREEDY_ORCHARD_PROMOTE` Hinata -3, others 0. vs pre-Coin GT: Hinata +19, Stuffy -6,
Creature Giving +69 (Coin Flip has no pre-Coin GT).

## Session 7 (Claude, 2026-12-13): g56, the filter-land payer, the Orchard folds

**The b13 tier was killed by its own RSS cap** (`MTG_RSS_CAP_GB=18`, rc 137 at 12:17 UTC) with six Hinata games in flight,
each 25-32 min old (hinata_smoke_d3_s1001 gi24, hinata_smoke_d5_s1001 gi24, hinata2hg_regression_d5_s2002 gi52 and gi23,
hinata_regression_d5_s3003 gi110 and gi63); the box was 18 GB into swap. 19 of 22 rows finished: Hinata d0 +19
(36/17), Hinata searched +5 (10/5), Stuffy d0 -6, Stuffy searched +2 (2/0) vs pre-Coin. The b15 tier reruns at cap 20.

**Stuffy s3003 d5 g56 (greedy-only T5, -1 order T4), root-caused.** The two games split at T1. With the search seeing
the Orchard tap at its default +2 (greedy-only on), the root plays Forbidden Orchard, taps it and casts Loran's Escape
as a scry (finds Stuffy Doll); the Escape the T4 kill needs is gone, and the kill comes T5. With the -1 order the root
plays Inspiring Vantage and holds; T4 casts Mind Stone, Guilty Conscience and Loran's Escape around Spiteful Sliver and
kills. Census: Stuffy units 346K (greedy-only) vs 297K (-1 order), g56 alone 59.6K vs 10.6K; every other Stuffy census
game is identical. So the move-order effect is deck-dependent, by mechanism: Hinata's strong lines CONTAIN Orchard
pre-taps (they feed Soulfire / Crackle), so -1 sorts them late (4x units on g70); Stuffy's Orchard taps compete with
main-2 sweeper mana and the Escape, so -1 sorts its strong holds first. Stuffy's hold eval was adopted on a searched
measurement (held-out 9,635 games; its 29 searched slower cases recovered at d8). The held-out pooled batch (chain_i)
carries an `ngo` arm on both decks and g56 at d8 b0 both ways; the lever's scope follows that measurement.

**Filter-land payer fix (`MTG_FILTER_EXACT_FEED`, DEFAULT ON, ManaPayment.cpp + SpellEffects.h).** gi350's payment: a
coloured pip whose payment owes 2+ of that colour, paid by a one-mana direct source of it, while a filter land that
makes the colour is untapped and the other direct sources of the colour cannot cover the remaining pips: the old payer
tapped the direct source, then fed the filter from ANOTHER source for the next pip (three permanents, one unit left
floating). It now feeds the filter from that direct source (two permanents, nothing floats). Unit test in
test_mana_payment.cpp. Held-out A/B per filter-land deck (Hinata, Coin Flip, Morph, Niv, Sea Creatures, Treasure
Hunt, Cyclone) in chain_i, arm `nx`.

**Orchard folds.** `MTG_ORCHARD_PREFIX_SYMMETRY_FOLD` (DEFAULT ON, sound): the collected-prefix walk offers each class
of interchangeable untapped Orchards (Permanent equal but for the id, no Aura / Equipment / pairing / Islandize link
naming either) once per (face, level). `MTG_SEARCH_ORCHARD_FLAT_FOLD`: the searched ordinary walk drops its flat
Orchard taps. **CORRECTION (session 8): it is NOT proven sound and is DEFAULT OFF.** b15 shipped it DEFAULT ON as
"sound" before its own VERIFY had run; the first VERIFY (two Hinata census games, `$S/san15/hv.err`) found
**310 of 1,493 flat Orchard plans with no canonical prefix twin**, so the soundness claim was unproven when it was
written. Every chain_i measurement already ran with it =0. Its misses are root-caused below (session 8).
`MTG_ORCH_FOLD_VERIFY=1` checks both at every searched EnumeratePlansCore call with a
CANONICAL signature (each Orchard id replaced by its class representative, taps sorted): flat plans without a prefix
twin, and unfolded-walk plans without a folded twin; both counts must be 0. The TEMP orchdiag counters and
`MTG_GREEDY_CAND_DUMP` are removed. All Orchard levers plus the new ones are heurarm slots, so arms pool in one batch.
The per-colour fold (one choice per Orchard instead of one per face) needs a deferred-colour float and is not built yet.

## Session 8 (Claude, 2026-12-13): the flat fold's VERIFY misses, the per-colour (wild) fold

**`MTG_SEARCH_ORCHARD_FLAT_FOLD` is DEFAULT OFF again** (7cc8eced6): b15 shipped it ON as sound before its own VERIFY
ran, and that VERIFY counted 310 of 1,493 flat plans without a prefix twin. Every chain_i run already pinned it =0.

**The 310 misses, by shape** (`$S/san15/hv.err`): 91 are two-Orchard plans whose faces are a transposition the prefix
walk's STATE fold keeps once (taps `11W,13U` and `13U,11W` -- and `11U,13W` -- float the same W+U and tap the same two
Orchards, so the boards are equal and the walk keeps its first DFS order; when Orchard 13 precedes 11 on the
battlefield, the kept order is `13W,11U`, and the id-canonical signature calls the flat `11W,13U` unmatched). Those are
an encoding artefact of the check, not a lost line (if every one of them has an equal-board twin: see below). The other 219 are single-Orchard plans (`13R` 179, `13U` 40)
ahead of Soulfire Eruption / Crackle / Reality Spasm; the state fold cannot explain them (one tap, one board). VERIFY
now matches a flat plan on the POST-TAP BOARD as well (its taps applied to the root, full GameState equality, same
land and same non-tap actions) and prints, per remaining miss, whether an equal board was reached at all and the
nearest tails the prefix walk offered there (`MTG_ORCH_FOLD_VERIFY_SHOW=1`). Result (b16): the board match removes the
transpositions, but genuine misses remain. On two Hinata games 199 of 273 signature misses reached an EQUAL board
where the prefix walk offered no tail with the same casts: the flat plan casts Soulfire Eruption with
`soulfire_own_targets=1` after one `13R` tap, and on that same board the prefix walk offered only `own_targets=0`
(K = own creature count is unchanged by the tap, so why the tail menu differs is not yet explained: an owed
completeness item of the prefix walk, not of the flat walk). Hinata census: 6,283 unmatched, 540 with no equal board
reached at all; Creature Giving + Coin Flip: 225,061 unmatched (69,546 no equal board); Stuffy 0. So the flat copy
is NOT a duplicate: **the searched flat fold is DELETED** (session 8, with its VERIFY check), the flat taps stay in
the ordinary walk. It did not cut searched subsets either (1.34M -> 1.42M with it on, b15 census).

**Per-colour Orchard fold (`MTG_ORCHARD_WILD_FOLD`, ruling 4b): built, VERIFY failed, DELETED.** The fold offered ONE
pre-cast tap per Orchard, face `*`, whose unit floated as `ManaPool::wild` instead of one tap per demanded face (the
same mechanism as Creature Giving's `OrchardTapFloatsAnyColour`, 57b81e3b0 on wip/cg-orchard-claude). The soundness
argument assumed the wild unit is spent where the face menu would have put it. It is not: the plain drain
(`SpendFloatingTowardCost`) hands a wild unit to the FIRST cost that has a pip no exact colour covers, in fixed W,U,B,
R,G order, so which spell the unit pays is the payer's sequential choice rather than the searched face. Measured on
b16 (`MTG_ORCH_FOLD_VERIFY` check 3, the walk re-run with faces): Hinata census **wild_lost = 248** (faced plans with
no wild twin, e.g. `|11,| Soulfire Eruption; Sol Ring` on T5, 1- to 3-tap prefixes, tails with Ponder, Ornithopter,
Sol Ring, Expressive Iteration) and **wild_extra = 7,643** (wild plans no face assignment produced). The unit suite
showed the same defect directly: "Orchard prefix admission: Escape can target the Spirit a real selected tap
creates" and "... a later Soulstoke put preserves the selected Orchard payment" (GenericProvider; Loran's Escape {W},
Might of Old Krosa {G}, a Soulstoke {1}{R} put) failed 4 assertions with the fold on, because an enumerated plan no
longer applied: the wild unit went to the wrong pip and Loran's Escape was never cast. Stuffy and Creature Giving +
Coin Flip read 0/0 on the same check. So for Hinata the fold is lossy (a searched choice handed to a greedy payer,
the NO-GREEDY shape), and for Stuffy it was clean but unmeasured for benefit. Deleted, not levered. Creature
Giving's own `OrchardTapFloatsAnyColour` is opt-in per provider (Hinata keeps faces there too); a provider should opt
in only with check 3 at 0/0 on its own games. The face menu stays; the prefix STATE fold already merges the face
transpositions (equal boards).

**Symmetry VERIFY (check 2) fixed.** b16 counted 833 symmetry misses on the Hinata census. They are the same
transposition artefact as above: with the symmetry fold off, the walk reaches a different face transposition first
(`10U,11W` vs `10W,11U`, equal boards) and the state fold keeps that one. Check 2 now also accepts a folded plan whose
prefix makes an EQUAL board with the same tail (`symmetry_sig_unmatched` counts the raw signature misses,
`symmetry_unmatched` the real ones). **b17, 17 Hinata census games: symmetry_sig_unmatched=0, symmetry_unmatched=0 of
145,210 unfolded plans** (with the face menu restored, the transposition misses are gone from the signature check too).

**b17 = 95fade4de + 181712228's src (wild fold and searched flat fold deleted, PROMOTE OFF, every other Orchard lever
at its default).** Hinata/Stuffy tier rows (`hs_tier.json`, 22 jobs, 5,245 games) on b17, one pooled batch, **32
threads, `MTG_RSS_CAP_GB=18`, `MTG_MEM_BUDGET_MB=8000`, 2,355 s, no rss-cap kill**. (A first launch at 26 threads and
an 8 GB cap, chosen to leave room for a lane rebuild, died at 83 s on the cap; a second at 14 threads / 9 GB was
stopped within a minute on the coordinator's ruling that the tier is the ONE big process and lane jobs wait for it --
earlier Hinata tiers died at 12 GB. The lane rebuild was stopped for it.) Against pre-Coin GT:

| deck | d0 slower / faster / net / turn sum | searched slower / faster / net / turn sum |
|---|---|---|
| Hinata (incl. 2HG) | 41 / 19 / +22 / +25 | 19 / 10 / +9 / +12 |
| Stuffy (incl. 2HG) | 2 / 8 / -6 / -11 | 2 / 0 / +2 / +2 |

Against b15 (`MTG_SEARCH_ORCHARD_FLAT_FOLD=0`, PROMOTE ON): Hinata d0 +22 vs +19, searched +9 vs +5. The difference
is PROMOTE: s2002 g13 is T5 on b15 and with `MTG_GREEDY_ORCHARD_PROMOTE=1` on b17 (367,020 units, the b15 count) and
T6 with it off (629,690 units). PROMOTE is a greedy-only lever, but the greedy is also the beyond-horizon playout, so
it moves searched games. Its held-out verdict stands (d0 31 slower / 18 faster with it on; searched +2, 2HG -1), so
it stays OFF under the parent's bar, and every searched game that turned slower with it off goes to d8 b0. Searched
Hinata slower on b17: 2HG reg d5 s2002 g45 g72; 2HG smoke d5 g10; reg d3 s2002 g13 g23 g72; reg d5 s2002 g13 g25 g29
g72 g113 (4 -> 8) g146 g149; reg d5 s3003 g58; smoke d3 g4 g19 g22; smoke d5 g4 g11 (8 -> no win). Faster: reg d3
g52 g66; reg d5 s2002 g3 g38 g66; reg d5 s3003 g13 g101 g105 g111 g120. Stuffy slower: reg d3 s2002 g23, reg d5 s3003
g56 (both T4 -> T5).

**b18 (= b17 play; HeuristicArm slot deleted, 181712228): unit suite 4,905 / 4,905 PASS** (`unit_par`, 8 cores). Stuffy
VERIFY symmetry 0/0 of 13,415. Census (1 thread; units / searched subsets / greedy subsets / CPU s):

| run | units | searched subsets | greedy subsets | CPU |
|---|---|---|---|---|
| Hinata pre-Coin (`hold`) | 1.34M | 0.54M | 1.20M | 100 |
| Hinata b15 | 1.62M | 1.34M | 3.20M | 137 |
| Hinata b18 | 2.07M | 1.06M | 3.17M | 203 |
| Stuffy pre-Coin | 215K | 95K | 117K | 7.4 |
| Stuffy b15 = b18 | 341K | 132K | 173K | 17.3 |

Hinata b18's extra units are two games: s2002 g13 (one more turn with PROMOTE off, 0.37M -> 0.63M at d5, 0.46M ->
0.58M at d3) and s2002 d5 g26 (63K -> 133K, same turn); the other 15 games are within 3%. Searched subsets fell 21%
from b15 (the deleted wild fold never shipped; the PROMOTE-off playout changes which boards the search reaches), but
they are still ~2x pre-Coin, and greedy subsets ~2.6x. **The USER's no-extra-branches target is NOT met**: the
remainder is the collected-prefix walk's genuine Orchard pre-tap options (face x Orchard x level, transpositions and
interchangeable Orchards already folded, both verified 0). Every fold tried beyond those was lossy by its own VERIFY.

**d8 b0 (b16 with `MTG_ORCHARD_WILD_FOLD=0` = b17 play; the 4 games new on b17 run on b17):** every slower searched
game reaches its pre-Coin turn or better at d8 b0 -- 2HG reg s2002 g45 5 (pre 5), g72 5 (5); 2HG smoke g10 7 (7); reg
d3/d5 s2002 g13 5 (5), g25 5 (5), g29 6 (6), g36 4 (5), g72 5 (5), g113 4 (4), g146 5 (5), g149 5 (5); reg d5 s3003
g58 5 (5); smoke g4 5 (5), g19 5 (5), g22 5 (5), smoke d5 g11 7 (8); Stuffy reg d3 g23 4 (4), d5 s3003 g56 4 (4);
Hinata2HG held-out s7007 gi0 5, gi14 6, gi42 4 (each the better arm's turn). Pending at the time of writing: reg d3
s2002 g23 (pre 5), smoke d5 g46 (pre 5; b17 tier is T5 there anyway).

**chain_i results (b15, `MTG_SEARCH_ORCHARD_FLAT_FOLD=0`; pooled batch, 145 jobs, 61,542 games, 12:45-14:25 UTC).**
Held-out A/B (`$S/ho/abcmp.py`; arm = the lever OFF against all levers on; net > 0 = the lever helps; games where the
arms differ in turn):

| lever | deck | d0 (2,000) | searched |
|---|---|---|---|
| GREEDY_ORCHARD_FLAT_FOLD | Coin Flip | +17 (27/10) | 0 (75), 2HG 0 (30) |
| | Creature Giving | +26 (26/0) | +1 (3/2 of 525) |
| | Hinata | +1 (2/1) | 0 (225), 2HG 0 (75) |
| | Stuffy | 0 | 0 (200), 2HG 0 (75) |
| GREEDY_ORCHARD_PROMOTE | Hinata | **-13 (18/31)** | +2 (225), 2HG **-1** (75) |
| | Coin Flip, Creature Giving, Stuffy | 0 | 0 |
| FILTER_EXACT_FEED | Hinata | +1 | 0, 2HG 0 |
| | Morph | +1 | 0, 2HG 0 |
| | Treasure Hunt | +1 | 0 (775) |
| | Coin Flip, Niv, Sea Creatures, Cyclone | 0 | 0 |
| ORCHARD_HOLD_EVAL_GREEDY_ONLY | Hinata | - | +3 (3/0 of 225), 2HG **-3** (0/3 of 75) |
| | Stuffy | - | 0 (200), 2HG 0 (75) |

So the greedy flat fold and the filter-feed fix are net <= 0 on every deck that moves (clean: kept ON). PROMOTE is not:
held-out Hinata d0 has 31 games slower with it on against 18 faster, so it is now DEFAULT OFF (27234afee); the
regression seeds' -3 did not hold out. Stuffy s3003 d5 g56 at d8 b0: **T4 both ways** (greedy-only on and off), and
the held-out `ngo` arm is 0/0 on 275 Stuffy searched games. So the greedy-only lever is NOT invalid for Stuffy's deck
structure: g56's T5 at d5 is a horizon miss of the move order (the default tap value sorts the T1 Orchard + Escape-scry
line first; the deeper search finds the T4 hold line either way). Greedy-only stays GENERAL (as in b15). Its three
Hinata2HG held-out losses go to d8 b0 with the other slower games.

b15 tier vs pre-Coin GT: Hinata d0 +19 (36 slower / 17 faster), Hinata searched +5 (16/11), Stuffy d0 -6 (2/8), Stuffy
searched +2 (2/0: reg d3 s2002 g23, reg d5 s3003 g56). Searched Hinata slower: 2HG reg d5 s2002 g45, 2HG smoke d5 g10,
reg d3 s2002 g72, reg d5 s2002 g25 g29 g36 g72 g113 (4 -> 8) g146 g149, reg d5 s3003 g58, smoke d3 g4 g19, smoke d5 g4
g11 (8 -> no win) g46.

Census (17 slow Hinata games, 1 thread each; units / searched subsets / greedy subsets / CPU s): pre-Coin 1.34M / 0.54M
/ 1.20M / 100; b13 1.63M / 1.40M / 3.49M / 132; b15 1.62M / 1.34M / 3.20M / 137; b15 symmetry fold off 1.62M / 1.40M /
3.49M / 137; b15 + search flat fold 1.58M / 1.42M / 3.28M / 117. Stuffy (13 games): pre-Coin 215K units / 95K / 117K /
7.4 s; b15 341K / 132K / 173K / 17.3 s (g56 alone 59.6K vs 10.6K). VERIFY on b15: Hinata census flat_unmatched 14,247
of 118,675, symmetry 0 of 243,131; Stuffy flat 439 of 14,414, symmetry 0 of 13,393.

**gi350 d0 on b15 re-traced: the premise was wrong.** b15 DOES pre-tap the Orchard on T5 (`ABILITY Forbidden Orchard`
before Soulfire, seven targets, the same seven exiles as pre-Coin), and the filter fix keeps both Islands (float trace:
the {R}{R} left after the Orchard's {R} is paid by the Mountain feeding Cascade Bluffs). T6 now comes later in the same
main phase: after Soulfire and the first Reality Spasm (untap), the d0 greedy casts Preordain and Ornithopter from exile
where pre-Coin cast the second Spasm and Crackle with Power for the kill; in main 2 it casts Spasm, the second Soulfire
and Remand, and Crackle never. None of eleven Orchard levers turned off one at a time changes the turn (all T6). The
pre-Coin line is legal on the b15 board, so gi350 is NOT a justified loss; it is a d0 greedy choice still to explain.


## Codex takeover 2026-12-14 01:50 UTC

Objective: finish Hinata/Stuffy recovery against pre-Coin, including the Soulfire
pre-tap defect, pending compiled unit, branch census, each slower game's d8/b0
recovery, and per-deck held-out net <=0. Owner: Codex `/root/orchard_hinata_stuffy`;
parent `/root` coordinates Triple and CG; do not edit their worktrees or PRIMARY.
Source begins clean at `e4c4eb534`; inherited binary b21 matches `f3fd0c213` source.
Read `logs/orchard-recover/handoff10-codex.md` for exact manifests and prior evidence.

Verified live inherited runs: PID **3909910** (`mtg-b21 --batch
/workspaces/MagicDeckTester/build/scratch/claude-orchard/d20/big.json --threads 32
--game-log-dir /workspaces/MagicDeckTester/build/scratch/claude-orchard/tier_b21/w`),
parent chain PID 3884304, holds shared big lock, 41/42 jobs complete; PID **3596487**
(`mtg-b17 --batch .../val/new_d8b0.json --threads 2`), lane recovery g23, still live.
Do not duplicate these jobs. Completion polling is attached to active-turn cell 6
(shell waiter sessions 12795 and 8348); recurring 30-minute and independent two-hour
notifications are active in cell 3. Standby `/root/continuity_backup` acknowledged
repository/tool access and coverage. The host lacks automation creation and cannot
guarantee continuation after the conversation closes; owner keeps its turn active.

Next: review the exact target declaration/payment path and prove any pre-tap fold;
compile pending Soulfire unit through the small lane; read chain21 DONE and run
`deckagg.py` / held-out `ho/abcmp.py`; prepare b21 d8 and census without duplicating
running inherited work. No ground truth accepted. Sound fixes remain ON; lossy
settings remain user-owned pending evidence/approval.


## Sessions 9–10: colour gate and Soulfire completeness (Claude; results read by Codex)

`da68c1225` rescued the necessary colour-presence gate for subsets containing an
`untap_x_mana_sources` cast: the old gate saw only the tapped board, while Reality
Spasm returns those colours before a later cast. `f3fd0c213` made the rescue exact:
a widened subset must also pass the sequential real payer. Both defaults are ON.
The `etb_untap_lands` twin (`387937e63`) uses the exact payer; EDF was byte-identical
with the rescue off/on on 2,175 held-out games (d0 2,000, searched 150, 2HG 25).

`387937e63` also fixes autonomous Soulfire plan dedup: every own-target count of
one subset formerly collapsed to its first-ranked count. The post-Orchard board
can make their costs tie, so count zero survived and count one disappeared. The
`#OT<k>` signature now preserves this searched decision, default ON under the
no-greedy rule. Fast/legacy signature lockstep: 511,901 checks, zero mismatches.
Held-out b21 off-vs-ON: Hinata d0 0/0 (2,000 games), searched 7 slower/5 faster
(225), 2HG 3 slower/0 faster (75). Exact rescue vs widen-only: searched 0 slower/
2 faster; d0 unchanged. The new unit was authored previously; final compilation
and execution remain owed. The b19b suite passed 4,905/4,905 (one duration line
interleaved with diagnostic stdout confused the shard count parser).

b21 chain21 is now **DONE**, rc=0, 42 jobs/14,194 games, completed 2026-12-14
01:56:07 UTC. Command and paths are recorded in the takeover above. All totals
below compare per-game outcomes to `a92f296d1~1` using `deckagg.py`; non-wins score 9.

| Deck / shape | games | slower | faster | net games | summed turn delta |
|---|---:|---:|---:|---:|---:|
| Hinata d0 | 2,000 | 39 | 25 | +14 | +17 |
| Hinata searched including 2HG | 634 | 17 | 28 | -11 | -8 |
| Stuffy d0 | 2,000 | 2 | 8 | -6 | -11 |
| Stuffy searched including 2HG | 610 | 2 | 0 | +2 | +2 |

Hinata all shapes remains +9 summed turns; Stuffy all shapes is -9. These tier
numbers do not substitute for the independent held-out per-deck bar. The final
searched recovery manifest is `build/scratch/claude-orchard/d8b21.json`: **19 jobs**,
17 Hinata + 2 Stuffy, depth8/budget0. It is prepared, not yet launched. The old b17
g23 recovery remains live, never duplicated or canceled. Previously completed b17
smoke d5 g46 reached T5, matching pre-Coin T5.

PROMOTE remains OFF pending the user-owned decision: b19b held-out d0 on-vs-off
31 slower/21 faster, searched 0/2, 2HG 1/0; b21 tier d0 on-vs-pre-Coin 34/24
(net+10), compared with 39/25 (net+14) with it off. This does not establish a sound
fold. The b21 trace investigation found about 30 of 39 slower d0 games exile 1–3
fewer Soulfire cards: an Orchard pays during casting, after target declaration.
Smoke s1001 gi516 reaches the same T4 board, but pre-Coin exiled seven cards and
won; b21 pre-taps one Orchard, pays from the second after declaration, exiles six,
and wins T5. `DeclareSoulfireTargets` currently selects every opposing creature;
pre-tapping the second Orchard therefore changes the target set and can shift
the positional damage onto own targets. Any blanket pre-tap rule requires greedy/
provider treatment or a stronger dominance proof; it must not be called an exact
state fold merely because its mana payment ends equal.

## Codex b21 census and current implementation checkpoint

Census completed through one lane slot (`--cap-gb 3`), same 17 Hinata and 13 Stuffy
single-game manifests as the prior census, with MTG_BF_CENSUS=1 and
MTG_ROLLOUT_STATS=1. Files: `build/scratch/claude-orchard/census/{hb21,sb21}/`.

| Deck | pre-Coin units | b18 units | b21 units | pre-Coin searched candidates | b21 searched candidates |
|---|---:|---:|---:|---:|---:|
| Hinata | 1,340,828 | 2,070,151 | 1,583,885 | 514,625 | 639,383 |
| Stuffy | 215,430 | 341,084 | 341,084 | 55,282 | 74,440 |

The no-extra-branches target is still unmet. Commit2b3537897 ports CG's
exact cross-route duplicate fold to H/S: normalized plan equality, identical hand
provenance, and **production applied-board equality** before dropping the collected
copy in favor of the ordinary copy. This deliberately does not resurrect the
previously unsound all-or-nothing flat fold. Added an on/off outcome-set unit;
compilation/VERIFY/census are next. The initial410-object unit rebuild was stopped
early as superseded so source changes could finish before rebuilding once; the
final frozen build is queued as recorded below. No inherited process touched.


### Codex source / queued verification checkpoint, 2026-12-14 02:10 UTC

Local coherent commits (verification pending, not yet pushed):
`2b3537897` exact cross-route identity fold + on/off outcome-set unit;
`6187b39b0` narrow greedy payer-prefix trial (OFF, user-owned pending data);
`1a1432475` excludes observer/reveal side effects from identity probes;
`28be069e6` ports CG's production exact-state tap/no-tap fold with observer and
hand-provenance guards, default ON. Shared cross-route code will be reconciled
with CG at parent integration; no edit in the sibling worktree.

The new greedy trial preserves the chosen cast list and existing partial prefix,
then probes the first Soulfire's real pure-R bill; only actually used plain
Orchards may join the prefix in the same literal R face. A collected-prefix twin
with the same chosen casts/sub-decisions must exist. It is explicitly greedy
(`GreedyPermit` scope), never a searched-execution payer choice, and has not been
called a sound dominance fold. New mechanics test checks partial-prefix completion
and executor/rollout target-count agreement.

Pre-Coin held-out reference is queued under the shared big lock:
`bash build/scratch/claude-orchard/codex22-old-ho.sh`, shell PID **3953692**,
active-turn session **68963**, completion waiter cell **53**. Exact manifest
`codex22-old-ho.json`: 10 jobs/4,575 games; seeds7007/9009 d0 and seed7007 searched,
Hinata+Stuffy+their 2HG rows. Runs `$S/mtg-old` from `orchard-old-claude` with
MTG_PGO=0 / MTG_RSS_CAP_GB=18 / nproc threads. Status marker:
`codex22-old-ho.status`; outputs `codex22-old-ho/{out,err}.txt`, wins `.../w/`.
The owner script closes lock FD9 in the engine child and can unlock its OWN held
FD if the batch heartbeat reports only1–2 active workers, retaining those games.

Candidate held-out manifest `codex22-ho.json`: 40 jobs/18,300 games, arms base
(both sound folds ON), pay (narrow greedy trial ON), nr (both sound folds OFF),
ns (tap/no-tap fold OFF; cross-route ON). It is prepared, not launched. This
measures each sound fold and the trial independently against identical seeds.
The final d8 set has 19 rows but **16 distinct literal games**:
`d8b21-unique.json` plus `d8b21-aliases.json` share exact duplicates across d3/d5
rows, preventing duplicate expensive recovery searches.

Parent assigned H/S the next available big slot after Triple cost/root diagnostic
build. Before compiling, consume CG's reviewed own-end-step sweep commit; CG is
hardening that helper to retain actual floated mana under Kruphix/Omnath. Then
build mtg and current mtg-test, run focused/new units, full suite, candidate held-out,
census/VERIFY and unique d8 recovery. Keep current source frozen during a build.
No GT accepted; inherited b17 g23 PID3596487 remains live and untouched.


### Frozen build queued, 2026-12-14 02:13 UTC

CG's reviewed end-step patch `63c3d239c` is included as **ef726cc59**. Cherry-pick
conflicts retained H/S's existing `OrchardPreTapForCreatureCost` and inserted the
new helper alongside it; the end-step unit uses an equivalent local fixture
rather than importing the sibling's unrelated CG test block. The shared helper
uses actual `ApplyKruphixBankTap`, choosing G when offered, so retained mana is
preserved; it snapshots source IDs across token-trigger battlefield growth. Both
worlds run it after end-step triggers and before cleanup; rollout keeps a late
lethal tap's current-turn credit. New test covers nonlethal2-Spirit timing,
no double creation, Reclamation late lethal and Kruphix retention.

Source is now frozen clean at ef726cc59 while build shell **3959681** waits for
the shared big lock. Exact launcher:
`bash /workspaces/MagicDeckTester/build/scratch/claude-orchard/codex22-build.sh`.
Session89382 and completion cell69 are verified live. Marker
`build/scratch/claude-orchard/codex22-build.status` records source tree, current
stage and memory-bounded compile worker count. The script builds Release and the
current mtg-test target, runs the four focused mechanisms and full unit suite,
then PGO+LTO trained on Hinata/Stuffy; any failure stops at its logs for owner
investigation. Full game batches, training and unit sharding use this host's
actual nproc32. Compile concurrency is bounded by currently available memory
(large engine frontend peak4GiB, test frontend1.4GiB, 2GiB reserve), because the
protected Coin run, inherited b17 game and sibling compile stay live. Every
future engine run remains capped at18GiB, <=20GiB limit.

### Codex context handoff11, 2026-12-14 02:24 UTC

Objective remains **unfinished**; the active goal is not marked complete. Full
continuation is tracked in `logs/orchard-recover/handoff11-codex.md`: frozen
source, exact queued commands/PIDs/waiters, unit/PGO/held-out/census/d8 stages,
soundness guards, prior complete evidence, shared owners and protected runs.
Parent will arrange a same-type replacement owner after this context handoff;
shared backup `/root/continuity_backup` remains acknowledged and monitoring.
No host facility guarantees a timer survives conversation closure; parent keeps
the orchestration turn active. Both own launchers still WAITING as of02:24UTC.
Current big-lock holder is Triple cost engine3962919; root diagnostic build is
next before these queued stages. No inherited process was cancelled or duplicated.

### Replacement Codex owner, 2026-12-14 02:32 UTC

Owner is now `/root/orchard_hinata_stuffy_2`, exclusively in this worktree on
`wip/orchard-recover-claude`; source remains frozen at ef726cc59. The concrete
Codex goal resumes the same unfinished recovery objective. Shared standby
`/root/continuity_backup` acknowledged access and 30-minute monitoring. Verified
active-turn timers: cell6 (30-minute ownership/progress), cell9 (separate two-hour
chain status); inherited b17 PID3596487 completion waiter cell10. These facilities
cannot guarantee continuation after conversation/host closure.

The handoff's queued shells3953692/3959681 and scanner3965478 no longer existed;
their sessions68963/89382/26757 were unknown and both launch markers contained
only WAITING. Process audit found no surviving codex22 engine/build child. Parent
confirmed that interrupting the previous owner to free its slot likely terminated
its tool-owned sessions. **An ownership transfer must preserve live simulations:**
the parent must adopt queued work or launch it independently with a live waiter
before interrupting an owner. Detached shells and idle standbys are not a
closed-host continuation guarantee.

Restored only lost queued work, unchanged scripts/manifests and no duplicate
simulation. Initial replacement attached shells3973863/3973864 were still only
WAITING and had only flock children; on parent's explicit instruction they were
replaced within two minutes by detached Python Popen(start_new_session=True),
stdin DEVNULL and file stdout/stderr: old held-out shell3974924 and frozen build
shell3974925. Their completion waiter is cell20; status and launcher output paths
are `$S/codex22-{old-ho,build}.{status,pid}` and
`$S/codex22-{old-ho,build}-launcher.out`. Parent is testing whether this pattern
survives agent interruption; no such survival guarantee is claimed yet.

Fresh all-worktree reference scan session87266 is monitored by cell15, output
`$S/codex22-global-reference-check-resumed.out`; safe wrapper-only removal of
obsolete orchard-verify waits on its successful result. Never remove orchard-old
(the reference batch uses it). Original b17 game and root/CG processes remain
untouched. Next actions are the unchanged five stages in handoff11: compiled
units/PGO, paired held-out, exact-fold census/VERIFY, every slower d8/b0 recovery,
and continued sound branch reduction. Parent owns Triple/landing; CG owns its
sibling; neither tree nor PRIMARY belongs to this owner. No GT accepted and no
user-owned heuristic default changed.

Read-only preparation verified that all40 held-out candidate jobs match the old
reference's literal deck/profile/settings/game identities (4,575games perarm).
`$S/compare_codex22.py` rejects partial/missing wins files, reports explicit
candidate-minus-reference signs, perdeck totals and every searched slower game;
`$S/codex22-census.json` pools the same30 census games over base/nr/ns (90jobs).
The route fold's actual soundness guard is its production apply-pair equality,
plus independent on/off applied-outcome-set units: its diagnostic `mismatched`
counter is not incremented, so zero there alone is not independent verification.

Parent's detached-session survival probe passed a real standby interruption:
disposable PID3975178 remained alive with PPID1 and self SID/PGID, then wrote
DONE after45seconds. Root also verified both H/S queue launchers independently
detached. This establishes agent-interruption survival for that launch pattern;
it does not establish wakeup after host/conversation closure. Standby's old
timer35 ended in the probe and its resumed timer is now41. The fresh global
reference scan failed rc2 on a transient `bad tree object HEAD` in unrelated
maze-batch2. A direct read-only recheck immediately succeeded (HEAD69af1be5f,
log/status references clean). Defer scanner retry and cleanup until the severe
shared memory/swap pressure clears; parent is monitoring it. No tree, reference
or inherited process was changed by this check.

### Final queued source freeze updated, 2026-12-14 02:45 UTC

Before the build acquired its lock, parent approved and H/S consumed required CG
follow-up381b350f981cb3dd0b360d573fc5c8cb44b9d5f9 as **438c8a8cf**. New frozen
`HEAD:src` is **4b9bc33bf019fc60ee084e1c514bc2e516c880ad**. Immediately after
the retained-mana bank fold and before EACH Wilderness Reclamation untap, the
shared helper now taps every remaining real Orchard and stops on lethal. The
existing final end-step sweep then uses the newly untapped source. Without a
retainer, the earlier final-only sweep missed a legal two-tap Priest kill. New
test covers one/two Reclamations, N+1Spirits, T4 kill in executor AND rollout,
and no extra token from the old backstop. It reuses the local equivalent end-step
fixture, not unrelated sibling tests. Diff check passed; compilation and all
runtime evidence are pending the already queued build. Its script records the
actual source tree when LOCKED, so no launcher restart was needed. Both detached
shells3974924/3974925 remain WAITING; previous measured binaries are immutable.

The queued build's memory bound had a startup bug: a computed safe worker count
of0 was forced to1. Corrected only its unread `compile_jobs` function in place:
wait/recheck MemAvailable until one frontend plus2GiB reserve fits, then use the
maximum safe workers up to nproc. Verified Bash3974925's fd255 stayed at byte308
(immediately after `flock 9`), kept that consumed prefix and inode unchanged,
and passed `bash -n`; no process/queue restart or engine-source change. This
prevents the current low-memory interval from forcing an unsafe compiler start.

### Proof hardening audit before queued build, 2026-12-14 03:09 UTC

The next source freeze is pending a required soundness repair. Current exact
Orchard folds compare final ApplyPlanDirect boards; that alone does not prove
that earlier breakpoint continuation menus were equal. Their speculative
applications also write caller-visible receipts beyond the older BpChannels
bundle. H/S independently audited the applier and shared headers and sent CG
and root the concrete omissions. No correctness claim is based on the route
fold's never-incremented mismatch counter.

CG is preparing the common repair; H/S will review/port it rather than make a
duplicate edit. Proposed conservative boundary: ordinary top-level enumeration
only, no nested APD/BP derivation/rollout, no armed requests or observers, static
and runtime no-breakpoint checks, and scoped output-receipt restoration while
retaining real work charges. Important omissions include the consumed PPS and
M2-tail inputs; pbfan/APD receipts; BP epoch/base-canon/lens/dlen/searchonly;
HandEntry sequence; Summit resolution and last-result receipts; put-back w/i;
and bounded dies-counter LKI. Header observers and pending trigger queues also
need guards. This audit is not a sufficiency claim; build/runtime verification
and an updated freeze are still required. Narrowing applicability invalidates
any projection of the previous arm's savings: remeasure held-out/census.

Both detached queue launchers3974924/3974925 still WAITING as of03:05UTC;
per-stage completion waiter cell32/session97198 is verified live. Inherited
b17 engine3596487 remains live and untouched. Standby reverified root/H/S/CG
access and active ownership at03:04UTC, current recurring timer cell70. Root's
cost batch continues under severe shared memory pressure; reference scan retry
and wrapper-only obsolete-tree cleanup remain deferred.

An explicit `$S/codex22-source.hold` now prevents this queued build from freezing
unrepaired folds. Inserted its wait loop immediately after flock into the same
unread script inode; verified shell3974925 fd255 still at byte308 and Bash-n.
Queue/PID unchanged. Release the hold only after the common proof repair is
reviewed/ported and the tracked source stamp updated. A waiting build may acquire
the lock, release it while reporting SOURCE_HOLD, then rejoin flock after the
hold is removed; other owners are not blocked by this proof work. That is
intentional, not completion.

### Narrow proof repair frozen for validation, 2026-12-14 04:50 UTC

The final common repair is committed as17190838e plus428a91ec7, reviewed by
root/CG/standby, and source-frozen at HEAD:src407fe5c34a3f380e7aff756bad08d78589b62728.
This review permits testing; it is not adoption or performance evidence.
Both identity folds now run on completed served lists AFTER all axes and AFTER
the positional memo bodies. Memos retain unfolded lists, so a fold from an
ordinary context cannot leak into a foreign context through a cache hit.
Active lazy layouts or any eager witness of the seven lazy families decline
the whole list. Ordinary hand casts only, static/runtime no-breakpoint checks,
receipt restoration per trial, and explicit installed-frame/observer/pointer
standdowns replace the old broad terminal-board proof. Actual work stays charged.
The required real Orchard sweep before every Reclamation is included.

Release built PASS27/27 and was saved immutably as
`build/scratch/claude-orchard/mtg-codex22-release` at04:29:06UTC. Detached one-slot
source/unit queue4009313 is now compiling75/410 unit actions; focused/full units
are pending. Root approved TEST-ONLY correction d1181f09a before the RFX unit
translation unit began: absent Ornithopter becomes implemented Soul Warden.
Exact audit, test hash and mixed-build timing are in handoff12; production407
and the saved Release binary are unchanged. PGO4010567 waits UNIT_PASS without
holding a lock, then joins BIG for full-affinity training. Existing old-heldout
queue3974924 remains WAITING BIG. No running simulation was restarted/canceled.

The fresh 62-job pool (40heldout arms plus22 unchanged regression rows), eight
separately attributed branch-census partitions, strict comparison scripts and
fresh d8 proof preparation/check are ready but NOT launched. Every slower
searched case from all three comparisons must recover at d8/b0 against every
reference alias; full result coverage is mandatory. No previous arm's savings
are carried forward. A short fresh Hinata g39 diagnostic finished T5/35,534units
but both identity folds compared0/dropped0, so it supplies no activation or
savings evidence. The current guards remain intact pending actual measurements.

Primary detached ownership timers4034568 (30minutes) and4034569 (separate2hours)
have verified five-second heartbeats; observer session89988 is active. Shared
Codex standby continues acknowledged coverage. Detached-session survival across
agent interruption was tested, but closed-host/conversation continuation is not
verified. Current exact processes/commands/waiters and superseding live state are
in `logs/orchard-recover/handoff12-codex.md`; inherited b17 engine3596487 remains
protected. Global reference scan PASS209 and safe-wrapper single-tree PASS
allowed removal only of obsolete orchard-verify; required orchard-old remains.

Root integration must add the Triple-only upkeep-response/native-priority
foreign-context guards and audit its additional physical cast-source fields.
Those symbols do not exist on this isolated source and were not added here.

At05:33:26 root approved a second narrow pre-read TEST-ONLY correction: the
three new proof fixtures explicitly set deck_has_dredge=false, accurately matching
their card pools. GameState defaults true and otherwise declines before those
assertions; global ArmedState and all assertions stay unchanged. Reverified no
RFX action/active compiler before writing; exact audit/test hash in handoff12.
Production407 and saved Release remain frozen. Unit build216/410, no verdict yet.


H/S checkpoint 2026-12-14 06:29 UTC: production407 Release27/27 and units410/410
built. Focused8cases/832assertions failed only OFF greedy payer-prefix partial
prefix test (orderedbanks1 vsold1; bothlibrary10), two assertions. Common proof,
receipt, frame, lazy, outcome and both memo-host tests passed. Full not started;
gated PGO exited without training. Failed binaries/logs preserved under codex22.
Root authorized demonstrated-cause narrow repair followed by focused/full; no
production change yet and no savings/adoption claim. Exact state in handoff12.

H/S06:38 fixture-only correction: real payer diagnostic proved spare Pools paid
RR after the first R Orchard bank; the second Orchard stayed untapped. The OFF
trial correctly declined. Original board retained as explicit decline subcase;
positive subcase leaves only two Orchards plus one Pool untapped, forcing the
second Orchard payment. Both preserve full cast/replay assertions. Source407
unchanged, failed/diagnostic artifacts retained. Focused/full verification next.

H/S06:45: corrected focused11/1043 PASS and FULL4913/3,861,832 PASS.
Production407 unchanged. Fresh PGO4092991 WAITING_BIG, waiter4093093/session38879;
new detached timer4093355/56 verified5sec06:44:24, schedule07:02:56/08:32:56.
Old timer pair retired after verification. All failed codex22 evidence preserved;
fresh immutable test binary codex23. Heldout/census/d8 runners prepared only, now
gated on fresh codex23 PGO. Objective unfinished; no measured recovery/adoption yet.


### Codex memory attribution checkpoint, 2026-12-14 12:27 UTC

Validation is incomplete and remains held. Four prior batches at 32, 24, 16 and
8 workers reached measured memory limits; audited coverage remains six whole
jobs (675 games) plus 297 additional checksummed records awaiting the engine's
resume identity/ceiling checks. Source407 and immutable PGO5d7b6af5 remain frozen.
The current ownership and exact artifacts are in
`logs/orchard-recover/handoff14-codex.md`.

A bounded two-worker diagnostic now provides live allocation evidence rather
than inferring a cache cause from RSS. Actual `/proc` maps verified jemalloc
preload on the immutable PGO engine. Sampled live heap reached 3,385,083,537 bytes;
process RSS+swap peaked at 3,585,628 KiB (swap zero). Most sampled live allocations
pass through breakpoint enumeration (`BpEnumEntryFor` / `BpDeriveContinuationList`),
including real Plan copies, collected Orchard prefixes and subdecision axes.
The existing enum-highwater diagnostic saw a single breakpoint result with
262,838 plans and an approximate 1,759,234 KiB footprint (turn8, battlefield26,
hand24). These are large live working sets, beyond the approximately1GiB shared
plan pool; a small cache-clear hypothesis does not explain them.

A separate build fact is verified: `readelf -d` shows libjemalloc in the old
reference and current Release engine, but absent from the current PGO engine,
despite its CMake cache/link command naming jemalloc. GCC's default `--as-needed`
and LTO are a suspected linkage cause; no build change is made under the freeze.
The diagnostic uses the same source/binary with an explicit physical allocator
preload. It does not alter portable cache budgets, search settings or pruning.

Three of four diagnostic jobs have normal receipts; Hinata smoke seed1025/gi24
is still running at approximately1GiB RSS. A detached exact-PID continuation
waits for normal completion before running the same four jobs with libc. Root
requires all four normal results and equal turn/digest/units before any quality
retry. Diagnostic sampling affects overhead and overlap: these runs are excluded
from the quality union, census and performance adoption evidence.

Root rejected eight workers for insufficient margin below the existing14GiB
RSS+swap guard. The next review draft uses four workers with the full32CPU
affinity and unchanged32CPU-derived cache budgets, guard/reserves and original
56remaining jobs/22,870games. `--resume` is mandatory from its first launch, with
three immutable partial files copied and hashed. It has NOT launched; root's
next BIG viewer smoke must also be coordinated. No cap increase, source change,
GT acceptance or quality/performance verdict follows from this checkpoint.

At 12:44:54 UTC the jemalloc probe completed all four physical games normally
(rc 0), preserving 561 sparse profiles. The gated matched libc probe started at
12:44:55 with actual maps verifying that jemalloc was absent. Its engine is
50197, owner 50192, lane launcher 50180; exact chain/waiter are 35996/35998.
The matched comparison is pending. H/S quality remains unqueued while root's
viewer landing/full smoke has priority. Current detailed receipts and continuation
instructions are in handoff14 and its next ownership checkpoint.

### Matched allocator diagnostic completed, 2026-12-14 13:20 UTC

Both four-game arms completed normally (DONE0), and the strict comparator
confirmed identical physical win rows, turns, play digests and search units for
all four literal games. The result and artifact hashes are preserved in
`logs/orchard-recover/codex24-memory-comparison.json`; current continuation is
`logs/orchard-recover/handoff16-codex.md`. Source407 and immutablePGO5d7b6af5
remain frozen. This diagnostic is excluded from the quality union and census.

The sampled process peaks were effectively equal: jemalloc3,585,628KiB versus
libc3,578,880KiB RSS+swap, with zero swap. Last samples were1,086,760KiB and
3,156,148KiB respectively, showing different physical retention shapes while
leaving the large live peak intact. Breakpoint enumeration and its Plan copies,
Orchard prefixes and subdecision axes dominate the sampled-live allocations;
the earlier3,385,083,537byte estimate and262,838plan/~1,759,234KiB single list
remain the concrete allocation findings. No CPU/wall adoption claim follows.

Root reviewed the next fourworker/full-affinity strategy, retaining the14GiB
RSS+swap guard/reserves and unchanged source/default cache budgets. The runner
requires the engine to acknowledge all297 saved records/3jobs, actual jemalloc
maps, and frozen-input verification after normal exit. The original56remaining
jobs/22,870games and all later strict quality, slower-game d8/b0 and fresh census
gates remain required. H/S is still UNQUEUED until root coordinates it after
the viewer landing/full smoke. No GT is accepted and no recovery is declared.
