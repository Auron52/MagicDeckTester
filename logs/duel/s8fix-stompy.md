# s8fix-stompy: fixes for the set8 Midrange Burn vs Stompy review (2026-12-29)

Input: `logs/duel/set8-review/MBurn-Stompy.md`. Branch `wip/s8fix-stompy`, based on `origin/wip/s8fix-block` (ae5ae1bba,
which is `wip/ctl-int12` f8d8f09d1 plus the block group's DefenderLeaf / SearchBlocks changes; record
`logs/duel/s8fix-block.md`). Data: `build/scratch/duel/set8/{batch.err,trace/}`.

**Inference only.** No build, no unit-test run. Each changed translation unit passed `g++ -fsyntax-only` with the
ctl-int11 build's include and flag set. The new tests (`test/unit/test_s8fix_stompy.cpp`, registered in CMakeLists.txt)
have **not been compiled into a binary or run**; the combined build must run them and the repros below.
One of the 3 allowed replays was used: S8__MBurn__Stompy__00 on the set8 binary, rounds 1-3
(`MTG_DUEL_STOP_AFTER_ROUND=3 MTG_FOV_DUMP=1 MTG_STOMPY_TUTOR_TRACE=1`, output
`build/scratch/s8fix-stompy/r1/`). It reproduced set8 exactly (`[duel-block] ... round=2 ... chosen=1 ... clock=17`,
`exchange: [Y: Elvish Archdruid] waves=3 leaves=88`) and its forecast dumps settled item 2.

| item | kind | flag (default) |
|---|---|---|
| 1 Fyndhorn chump-blocks a pumped Swiftspear at 16-17 life (G1 / G4 seq 22) | leaf valuation (a race-clock horizon), USER-owned | `MTG_DUEL_LEAF_CLOCK_HORIZON` = N (0 = off, DEFAULT) |
| 1b the same leaf refusing Merfolk's blocks vs Burn (MBurn-Merfolk finding 1) | one reviewer error, one far-clock case (the lever above), one burn-race case (the existing `MTG_DUEL_LEAF_BURN`) | none new |
| 2 Worldly Tutor put an uncastable Archdruid on top (G1 seq 24) | consistency bug: a resolution choice's index named different cards in different determinisations | none (play change) |

## Item 1: the elf chump-block (S8__MBurn__Stompy__00 and S8__Stompy__MBurn__00, seq 22)

**The reviewer's reading, checked.** Two of its three parts do not hold:
- *"the clock counts Burn's hand"*: it does not. The burn race (`MTG_DUEL_LEAF_BURN`, `LeafBurn` / `t_leaf_burn`) is
  DEFAULT OFF and the set8 manifest sets no flag. The logged clocks are the board race alone: `clock=17` (G1, Stompy at
  17) and `clock=16` (G4, at 16) are exactly the life totals against a 1-power attacker.
- *"the elf's mana is not valued"* is true, but it never mattered here: the board key is never reached. The board already
  favours keeping the elf (see below).

**Mechanism (DefenderLeaf / ChumpAwareTurns, src/duel/DuelChannel.cpp).** SearchBlocks scored two declarations with
`DefenderLeaf(probe, defender_provider)`. G4, in Burn's state after combat damage (G1 is the same with 17/15):
- block: Stompy at 16, no creature; Swiftspear 2/3 with 1 damage. The race reads Swiftspear at its end-of-turn power 1
  (the s7fix-v12 EOT base: the Bolt's prowess +1/+1 ends at cleanup), so `t_opp` = 16;
- no block: Stompy at 14 with Fyndhorn 1/1. `ChumpAwareTurns` spends the elf as a chump once (1 damage saved), so
  `t_opp` = 15;
- Stompy's own race: Fyndhorn (power 1) is walled by Swiftspear (toughness 2) forever, so `t_me` = kInf: tier 1 both ways.
The keys are tier, clock, clock2, (safe), board, life, so `clock` 16 > 15 picked the block. Board: no block = 2 - 5 = -3,
block = 0 - 4 = -4 (Swiftspear is 1 damage smaller), so the board would have kept the elf.

So the defect is the comparison "dead in 16 turns" vs "dead in 15" on a STATIC board: no draws, no development, no hidden
burn. Neither number can be realised (set8's games end in rounds 4-5); the one-turn gap is two points of life read through a
1-power attacker, and it outranked the deck's only mana creature on T2 (G4: no T2 Archdruid, no T3 Natural Order).

**Fix (a lever, USER-owned).** `MTG_DUEL_LEAF_CLOCK_HORIZON` = N (src/duel/DuelChannel.{h,cpp}, `LeafClockHorizon()`).
With N > 0, each side's race clock past N of the attacker's turns reads N + 1, in the tier test and both clock keys
(`cap = N + 1`; `win = t_me < cap && t_me <= t_opp`). Two races that neither side finishes within N then tie on tier and
both clocks, and the board (then life) decides. Races inside N are exactly as before. Applied only where the leaf gets the
defender's provider (block, Wave, Devil and defender-choice searches), like R2-33's planeswalker term and s8fix-block's
exposure key: fetch timing, pitch, gifts and the forecast leaf (`FovLeafScore`, `DefenderLeaf(v)`) keep their scores. With
N = 0 the cap is kInf and every comparison is the old one (byte-identical; `ChumpAwareTurns` never returns more than kInf).

**Why a lever and not a modelling fix.** The horizon decides which differences the leaf may trust, which is a valuation:
a 16-vs-15 race really is "2 more life", and against a burn deck life has value the static race does not see. The clean
modelling alternative is the burn race itself (`MTG_DUEL_LEAF_BURN`, USER-owned, off), which shortens both clocks; but
with it on, 2 life would weigh MORE, not less, so it is no fix for this block. A mana-producer term in the board (the
reviewer's suggestion) would also be a valuation, and is not needed: once the clocks tie, the existing board keeps the elf.
I considered tying the horizon to the duel's turn cap (max_turns 15: a death after the cap cannot change the outcome), and
rejected it: it is a simulator artefact, it would still compare 12-vs-11 clocks at T2, and DefenderLeaf has no access to
the cap.

**Recommendation:** an A/B at N = 6 (both sides, process-wide env), on the small set; in set8 every block where both
clocks exceed 6 changes only when the board disagrees with the clock. Interactions: with s8fix-block's
`MTG_DUEL_LEAF_EXPOSURE` (after the clocks, before the board) the exposure key decides first among horizon-tied clocks;
with `MTG_DUEL_LEAF_BURN` on, clocks are short and the horizon rarely applies.

**set8 spots it changes (lever on, N = 6):** S8__Stompy__MBurn__00 r2 seq 22 and S8__MBurn__Stompy__00 r2 seq 22
(gi 9760, the same deal): no block (Stompy at 14 / 15 with Fyndhorn alive). G4 then has Forest x2 + Fyndhorn for a T2
Archdruid. Every other `[duel-block]` line with `tier=1` and `clock > 6` may change where the board disagrees.

**Unit tests** (test_s8fix_stompy.cpp): the seq-22 board in Burn's state with the real cards (Monastery Swiftspear with a
+1/+1 until-EOT bonus, Fyndhorn Elves): off, block clock 16 / no block 15 and the block wins, while the board favours no
block; N = 6, both clocks 7 and no block wins; without the provider the horizon is never read; at 5 life (inside the
horizon) the block still wins (5 vs 4); a winning race past the horizon flattens to tier 1 at the capped clocks.

**Repro.** S8__Stompy__MBurn__00 (gi 9760) with `MTG_DUEL_LEAF_CLOCK_HORIZON=6`: `[duel-block] ... attacker=B round=2`
reads `chosen=0 ... clock=7 plan=-`; unset: exactly as set8 (`chosen=1 rule=0 tier=1 clock=16`). Same for
S8__MBurn__Stompy__00 `attacker=A round=2` (set8: `clock=17`).

## Item 1b: the opposite direction, Merfolk refusing blocks against Burn (MBurn-Merfolk.md finding 1)

The coordinator asked to check these with item 1 (the reviewer's hypothesis: a clock counting Burn's whole hidden hand
as burn). That hypothesis is false for all three: the burn race is off, and when on it counts hand size times the deck's
AVERAGE face burn per card (`BurnPerCard`), not the whole hand as burn. Per instance (boards from the set8 trace):

- **S8__MBurn__Merfolk__01 seq 40: a reviewer error, the leaf was right.** Kumena's Speaker had attacked on Merfolk's
  r2 turn and was still TAPPED on Burn's r3 (trace: `"Kumena's Speaker" ... "tapped": true`). The only possible blocker
  was Master of the Pearl Trident 2/2, which dies to the 2/3 Swiftspear without killing it: a chump of the lord for 2
  life at 14. No block (`cands=2 chosen=0`) is correct. No change.
- **S8__Merfolk__MBurn__02 seq 55 (Tide Shaper 1/1 for Grim Lavamancer 1/1): the far-clock artefact, fixed by item 1's
  lever.** In Burn's state after combat: block = Merfolk 9 with one (tapped) Shaper; no block = 8 with two Shapers;
  Burn keeps Incinerator 6/6 (+ Lavamancer without the block). Both die in 3 (the 6/6 eats a chump a turn): `clock` ties
  at 3. `clock2` = -(Merfolk's turns to kill): with two 1/1s one gets through once the Lavamancer has chumped, "Burn dead
  in 17 turns"; with one 1/1 never (kInf). -17 > -1000, so no block. With `MTG_DUEL_LEAF_CLOCK_HORIZON=6` both read -7,
  the board ties (a 1/1 for a 1/1) and life (9 vs 8) takes the trade.
- **S8__Merfolk__MBurn__00 seq 51-53 (the killing double block on Incinerator): the leaf's tier-2 race ignores Burn's
  hand; fixed by the EXISTING `MTG_DUEL_LEAF_BURN`, not by the horizon.** No block: Merfolk 8 with Silvergill 4/3 and two
  Hexcatchers 2/2, Burn 17 with Incinerator: Merfolk kills in 5 (the 6/6 walls Silvergill), Burn kills in 5 too (three
  chumps, then 6), and Merfolk attacks first, so tier 2 "winning", clock -5. Double block (Silvergill + Hexcatcher; all
  three die, 1 tramples): Merfolk 13 with a 1/1 against an empty board: tier 2, clock -17. The faster "win" is kept. The
  static race calls a dead-even race against a burn deck holding three cards a win. With the burn race on (any per-card
  rate; the test uses 1.5) the no-block 8 life last 3 turns (tier 1, clock 3) and the block's 13 last 6 (tier 1, clock 6):
  the block. The horizon alone does not flip it (the block's race is past it: tier 1 at 7, below the tier-2 no block),
  and it does not undo the burn race's flip either (6 is inside N = 6).

So the two levers are complementary: the horizon removes far-clock differences (item 1, seq 55), the burn race prices the
hidden hand in near races (seq 53). With BOTH on, the unit tests show all three set8 spots flip the right way (seq 22 keeps
the elf: under the burn race both lines die in 4 and the board keeps it). **Recommendation: A/B the pair
(`MTG_DUEL_LEAF_BURN=1 MTG_DUEL_LEAF_CLOCK_HORIZON=6`) against off, plus each alone.** Both are valuations, both stay OFF
until the USER rules.

Repros (lever on): S8__Merfolk__MBurn__02 (gi 9782) `[duel-block] attacker=B round=4` with the horizon: `chosen=1`
(Tide Shaper blocks Lavamancer). S8__Merfolk__MBurn__00 (gi 9780) `attacker=B round=5` with `MTG_DUEL_LEAF_BURN=1`: a
killing block (chosen != 0, tier 1).

## Item 2: Worldly Tutor's target (S8__MBurn__Stompy__00 seq 24-27)

**Searched, not a provider pick.** Stompy cast Worldly Tutor at Burn's end step (the window's root decision, cast vs pass)
and the target is a resolution choice (`duelresp::OwnerChoose` inside the tutor's `resolve_own`,
OpponentResponses.cpp `CastOwnInstant`), which the uncapped exchange makes a CHOICE NODE of Y (DuelExchange.cpp
`ProbeOwn` / `ApplyChoice`) and searches on the real path (`decide_uncapped`, DuelRunner.cpp): K = 8 samples, each
scoring one determinisation with the 2-turn forecast, combined by `exch::Combine` (per-key sums by candidate INDEX,
labels from sample 0). The five candidates (StompyProvider::TutorCandidates: three threats, then the scaled dorks) were
Craterhoof, Elderscale, Vaultborn, Priest of Titania, Elvish Archdruid; Priest was offered.

**Mechanism (the replay's forecast dumps).** Per sample, Priest vs Archdruid: Priest better in 6 of 8 (d1 10 vs 9,
d2 7 vs 5, d4 tier 2 vs 1 (T4 Natural Order -> Ghalta + Hornet Queen), d5, d7 (Archdruid's forecast DIES: outcome 0),
d8), Archdruid better in 2 (d3: a land on T4 casts Archdruid in the last ply where nothing can answer it; d6: Burn's
Searing Blaze kills the T3 Priest). Summed by candidate, Priest wins on the first key (outcome 8 vs 7). Yet "Archdruid"
won, because **the index did not name the same card in every sample**: FovForecast's Y copy runs `NcBlind` (Y's library
re-sampled per determinisation) BEFORE `ApplyResponses` applies the choice, and the tutor's names come from
`RankedTutorCandidates` on that copy. Stompy's list appends the scaled dorks in LIBRARY order (GenericProvider's order),
so index 3 was Archdruid in some samples and Priest in others. The dump order shows it (the two dorks swap places between
samples), and the logged root keys match the MIXED index exactly: `clock2` -3019 = d1 A -1000, d2 P -1000, d3 A +1000,
d4 P +1000, d5 P -1000, d6 A -1000, d7 P -19, d8 P -1000. The mixed index 3 (8/0/10/22...) beat the mixed index 4
(7/0/8/...), and its label came from sample 0, where index 3 was Archdruid; the real application then put Archdruid on
top. So the choice was made on half-Priest scores.

**Fix.** `opresp::OrderFreeTutorNames` (OpponentResponses.{h,cpp}): the provider's tutor list read on a copy of the state
whose library is sorted by name, so it depends on the library's contents only (what a search sees; the order of a hidden
library is not information the choice may use). Used by the end-step instant tutor's OwnerChoice (`CastOwnInstant`) and
the typecycling find (`EotTypecycleFinds`, OwnInstantWindow.inc, the same index pattern). The provider's ranking is kept;
only its library-order tie-breaks become canonical, so the probe, every determinisation and the real application agree on
what index k means.

**Kind.** A consistency bug in the searched choice, play change, no lever (it changes only which card an index names).
Window searches with an instant tutor (or a typecycler) whose provider list has library-order ties change. Any game where
Worldly Tutor resolved in a window may differ.

**Disclosed gap (not fixed).** The same index-across-samples identity is assumed for EVERY Own choice node, and some
cannot be made order-free: a choice made after draws from the re-sampled library (Brainstorm's put-back, a scry) has
different candidates per determinisation, and Combine still sums them by index. A real fix keys an Own choice by its
label (or applies it by identity) instead of by index; it needs a design decision on what "the same choice" means when
the candidate sets differ, so I left it.

**set8 spot it changes:** S8__MBurn__Stompy__00 r2 seq 24-27 (gi 9760): the summed scores favour Priest of Titania on the
first key (outcome 8 vs 7), so the exchange should put Priest on top (castable on T3 with 2 Forests).

**Unit test:** Stompy's provider with three Forests and a library holding Craterhoof, Archdruid, Priest: two library
orders give different `RankedTutorCandidates` lists (the defect) and the same `OrderFreeTutorNames` list, threat first,
both dorks present; the real library is untouched.

**Repro.** S8__MBurn__Stompy__00 (gi 9760): `[duel-resp] ... window end-step exchange: [Y: Priest of Titania]` (set8:
`[Y: Elvish Archdruid]`), and the REVEAL at seq 27 names Priest. With `MTG_FOV_DUMP=1` the Priest leaves of the
choice decision appear at one index in every sample.

## Kept out of scope (as briefed)

Natural Order target and the vote key (wip/s8fix-pin), Wave exile admission (wip/s8fix-wave), burn targeting
(wip/s8fix-burn). This branch touches `DefenderLeaf` (score_with's clock lines and one local) and two new functions in
DuelChannel.{h,cpp}; the s8fix-wave branch should not conflict unless it edits those lines.
