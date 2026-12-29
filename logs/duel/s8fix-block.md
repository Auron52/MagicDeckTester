# s8fix-block: fixes for the set8 Merfolk vs Stompy review, block group (2026-12-29)

Input: `logs/duel/set8-review/Merfolk-Stompy.md`. Branch `wip/s8fix-block`, based on `origin/wip/ctl-int12` (f8d8f09d1,
the set8 binary). Data: `build/scratch/duel/set8/{batch.err,trace/}`.

**Done by inference only.** No build, no unit-test run, no engine run, no replay (the code and the logs settled every
mechanism, so none of the 4 allowed replays was needed). Each changed translation unit passed `g++ -fsyntax-only` with the
ctl-int11 build's include and flag set. The tests in `test/unit/test_s8fix_block.cpp` (registered in CMakeLists.txt)
have **not been compiled into a binary or run**. The combined build must run them and the repros below.

| item | kind | flag (default) |
|---|---|---|
| 1 block search cut (Merfolk__Stompy__01 seq 54) | completeness fix of a budget cut: an admission ORDER, inert at unlimited budget | `MTG_DUEL_BLOCK_STAGE` (ON; `=0` = the old cut, the A/B control arm) |
| 2 block-vs-no-block tie kept the Archdruid (Stompy__Merfolk__00 seq 31) | leaf valuation (a new key), USER-owned | `MTG_DUEL_LEAF_EXPOSURE` (OFF) |
| 3 Cosi's Trickster missed the opponent's own-turn shuffles (Merfolk__Stompy__01 seq 39) | rules bug | none |

## Item 1: the finite-budget block search could not find a block that needs the whole team

**Mechanism.** `duel::SearchBlocks` (src/duel/DuelChannel.cpp) enumerated `ctrlblock::EnumerateDeclarations` with
`cap = kEnumerateCap` (64) at a finite budget (`4 * 64`, then a resize to 64, with the block prune on) and scored those.
`EnumerateDeclarations` orders declarations by the number of blocking creatures, ascending, so the cut kept the 64
declarations with the fewest blockers. Seq 54: Merfolk at 8, Mistbinder 4/4 x3 (one fold class) and Cosi's Trickster
4/4, against Ghalta 12/12 trample, Craterhoof 5/5, Priest 2/2 and Llanowar 2/2 (21 damage). There are C(7,4) x 5 = 175
declarations: 1 + 8 + 26 + 60 = 95 use 3 blockers or fewer, and none of those survives (three blockers stop at most 13 of
the 21). Every surviving declaration uses all four (indices 95-174), so all 64 scored ones and the appended rule plan
were dead (tier 0) and the tie went to index 0, no block. **At an unlimited budget the cap was the count limit (1M),
so everything was found there: the defect was finite-budget only, a line made unfindable by the budget.**

**Fix (the design choice).** I picked a **survival stage over a larger pool**, not a reserved "all untapped blockers"
slot. A reserved slot holds ONE declaration, and the whole-team declarations here are 80 different assignments (which
attacker each blocker takes); the one slot would hold an arbitrary assignment, usually not a surviving one. The stage is
a budget-staged admission order instead:
- at a finite budget SearchBlocks enumerates up to `kEnumerateStagePool` = 4096 declarations (fewest blockers first, the
  same enumerator; it already counted every declaration up to the count limit, it only stopped materialising them at 64);
- `duel::StageBlockCandidates` then keeps 64: the first declaration (no block), then **every declaration the defender
  survives** by `ctrlblock::IncomingDamage` (< its life), then the rest in order; the rule's declaration rides on top as
  before. The kept ones stay in enumeration order, so SearchBlocks' tie rule ("the earlier declaration") is unchanged;
- `ctrlblock::IncomingDamage` (new, src/ai/Blocking.cpp) is SurviveReassign's existing `incoming` estimate (unblocked:
  UnblockedDamage; one blocker: OneOnOne's to_player; several: the trample excess, rampage counted), moved out of the
  lambda so both use one function. SurviveReassign is unchanged in behaviour. The estimate only ORDERS; every admitted
  declaration is still resolved by the real combat code and scored by DefenderLeaf (searched, no greedy pick).

What stays exactly as it was: an unlimited budget (no staging; every declaration enumerated and scored); any combat with
at most 64 declarations, at every budget; a combat where the defender survives every declaration or none (the stage
order is then the enumeration order). The block prune now also sees the rule's declaration when the pool did not reach
it, so "the rule is always included unless the prune removed it" is decided on the declaration, not on where the pool
ended (before, with the prune on and a removal elsewhere, a rule declaration past the cut was silently dropped).

**Kind.** A completeness fix of a budget cut (USER: "A budget may re-price work, it may not make a line unfindable"):
the price (64 scored declarations) is unchanged, the ORDER now reaches the survival-relevant declarations first. Play
changes only where a combat has more than 64 declarations and the defender survives some but not all of them. Default
ON. `MTG_DUEL_BLOCK_STAGE=0` restores the old cut byte for byte (A/B control arm only).

Not done (a follow-up, noted): the 64 is still a flat finite-budget price; scaling it with the defender's play budget
(so more budget admits more declarations proportionally) needs the budget passed into SearchBlocks.

**set8 spots it changes** (the only two `[duel-block]` lines with total > 64 in set8's batch.err):
- S8__Merfolk__Stompy__01 r4 seq 54 (gi 9741): Merfolk now blocks with all four (e.g. Mistbinder x3 on Ghalta, Trickster
  on Craterhoof: 4 through, Merfolk at 4 and Ghalta dead) instead of no block into 21. Merfolk very likely still loses
  next turn.
- S8__Stompy__Merfolk__02 r5 seq 64 (gi 9742): the rule plan at index 64 rescued this before; now the surviving
  declarations are all admitted, so the search may pick a different surviving block (tier 2 already). Check it is not worse.

**Unit tests** (test_s8fix_block.cpp): the seq-54 board: total 175, every survivor past index 95 (the defect),
StageBlockCandidates keeps 64 with no block first, all survivors, enumeration order, the rule on top, and a small pool
untouched; SearchBlocks at a FINITE budget returns a 4-blocker surviving declaration (tier != 0), and at unlimited too.

**Repro.** S8__Merfolk__Stompy__01 (gi 9741), round 4: `[duel-block] ... attacker=B round=4` must read `tier=1` (not 0)
with a four-blocker plan; with `MTG_DUEL_BLOCK_STAGE=0` it must read exactly as set8 (`chosen=0 rule=64 tier=0`).

## Item 2: Stompy kept the Archdruid over 3 life (S8__Stompy__Merfolk__00 seq 31)

**Mechanism (root cause).** There was **no vote here**: blocks are decided by `SearchBlocks` alone, each declaration
resolved and scored by the static `DefenderLeaf` (no forecast, no samples; `nck::Pick` is not involved). The
`[duel-block] job=S8__Stompy__Merfolk__00 attacker=B round=3 cands=3 chosen=0 rule=0 tier=1 clock=2` line is that leaf.
Stompy at 17, Merfolk attacking with Kumena's Speaker 4/3 and Master of the Pearl Trident 3/3 (Master #2 3/3 at home);
Stompy's Elvish Archdruid 2/2 untapped, Llanowar 2/2 tapped. Worked out in `ChumpAwareTurns`:
- no block: Stompy at 10 with two 2/2 chumps against 10 power per turn: 10 -> 4 -> dead, clock 2;
- Archdruid blocks Master (Archdruid dies): Stompy at 13 with one chump: 13 -> 7 -> dead, clock 2;
- Archdruid blocks Speaker (Archdruid dies, Speaker survives): 14 -> 8 -> dead, clock 2.
Stompy's own race is walled (every 2/2 meets a 3-toughness blocker), so clock2 ties too, and the next key, the board,
keeps the Archdruid. Life is last ("the clocks already price life"). The clocks price life only against an attack the
leaf can see blocked: Merfolk's next swing (4 + 3 + 3 = 10) is exactly lethal at 10 the moment the blockers do not
matter, and a kicked Tide Shaper turning a Forest into an Island did that (islandwalk from the two Masters). The leaf
cannot see that threat (its `unblk` test reads the lands as they are, and hidden cards are not modelled), nor Stompy's
own Craterhoof the next turn. The forecasts did not "miss" the islandwalk lethal: none were consulted.

**Fix (a lever).** `LeafScore::safe` and `MTG_DUEL_LEAF_EXPOSURE` (src/duel/DuelChannel.{h,cpp}): 1 when the defender's
life exceeds the other side's whole next-turn swing with NOTHING blocked (its creatures that race from turn 1), else 0;
ranked after the clocks and before the board. With the race tied, a line that survives an unblocked swing (a landwalk
granted later, a lord, a pump) beats one that keeps more material; it never overrides a faster or slower death. Set only
for the block and Wave searches (they pass the defender's provider, as R2-33's planeswalker term), so fetch timing,
pitch, gifts and the Devil choice keep their scores. With the lever off `safe` is always 0 and every comparison is the
old one (byte-identical).

**Kind.** A valuation (the order of the leaf's keys), so the USER's call, like `MTG_DUEL_LEAF_BURN`: **DEFAULT OFF**.
It needs an A/B (it touches every block and Wave search of every deck when on). My recommendation is ON if the A/B holds.
I considered a narrower alternative, modelling public latent landwalk (the attacker's open decklist holds an island-maker:
Tide Shaper, Spreading Seas), and rejected it as the first step: it assumes the card is in hand (pessimistic every turn,
it changes the clocks themselves, not just a tie), and it covers only landwalk, not lords or pumps.

**set8 spot it changes (lever on only):** S8__Stompy__Merfolk__00 r3 seq 31 (gi 9740): Stompy blocks Speaker with the
Archdruid (14 life, safe 1) instead of no block (10, safe 0); Merfolk's T4 alpha (10) then leaves Stompy at 4, and
Stompy's T4 Craterhoof (9 mana: 4 lands, 2 Llanowar, Archdruid #2 for 3) should win.

**Unit tests:** the comparator (safe beats board, never a slower death; both 0 = the old order); the seq-31 boards:
block and no block tie on tier, clock and clock2 and the board favours no block; with the lever on, safe 0 vs 1 decides
for the block; without the defender's provider the key stays 0.

**Repro.** S8__Stompy__Merfolk__00 (gi 9740) with `MTG_DUEL_LEAF_EXPOSURE=1` on Stompy (`duel.a_flags`/`b_flags` as
the seat requires): `[duel-block] ... attacker=B round=3` chooses a block (chosen != 0). Off: identical to set8.

## Item 3: Cosi's Trickster got no counter from Stompy's Natural Order (S8__Merfolk__Stompy__01 seq 39)

Card facts (frozen cards.json): Cosi's Trickster "Whenever an opponent shuffles their library, you may put a +1/+1
counter on this creature" (no parameters; the note says an opponent's search shuffle adds it). Natural Order "...search
your library for a green creature card, put it onto the battlefield, then shuffle" (`tutor_shuffle_after`). Worldly Tutor
"Search your library for a creature card, reveal it, then shuffle and put the card on top" (`tutor_to_top`). Ponder
"...You may shuffle" (its shuffle is ShuffleAfterSearch). Brainstorm does not shuffle.

**Mechanism.** Every in-game library shuffle already goes through ONE funnel: `ShuffleAfterSearch` (SpellEffects.h),
which calls `FireOpponentShuffleWatchers(state, shuffler)` first. I checked every shuffle primitive call
(`ShuffleByKey`, `ShuffleKnownIntoUnseen`, `Library::Shuffle`): the others are the opening shuffle, mulligans,
determinisation of hidden libraries, search sampling copies and BottomInRandomOrder (not a shuffle). Tutors
(PerformTutor / PerformTutorToBattlefield, incl. Natural Order and whiffs via WhiffShuffle), fetches and land searches
(LandSearch.h), Ponder (ReorderTopOrShuffle) and the duel wire's owner-side shuffle (ShuffleDraw) all use the funnel.
The defect was the watcher's name test: `p.card.m_name != "Cosi's Trickster"`. In the SHUFFLER's duel state the other
side's Trickster is a def-absent projection named **"Cosi's Trickster (opp)"** (`duel::Project`: a card that is not
cross-side gets the " (opp)" suffix), so the test never matched there. Stompy's own-turn Natural Order therefore put no
counter on the projection, Diff sent no COUNTERS message (the trace's seq 44 SYNC carries only `dmg9c -9`), and the real
Trickster stayed 3/3. Only the end-of-turn fetch crack worked, because `EndOfTurnFetchCracks` fires the watcher on the
owner's REAL state separately.

**Fix.** `IsCosisTricksterName` matches the printed name and the projection name; nothing else changes. The counter on
the projection crosses back as COUNTERS through the existing Diff path (Hamletback's WP6 route) and Apply adds it to the
real Trickster. The end-of-turn crack does not double count: the counter it now also puts on the projection in the
cracker's state is erased by the next `Project` (which removes every controller-1 permanent) before any Diff of that
state; the real Trickster still gets exactly one from the explicit fire. The shuffler's own searches also see the
bigger Trickster now (correct).

**Disclosed gap (not fixed, no card in the small set reaches it):** an owner-side shuffle inside `Apply` (the wire's
SearchBasic for White Orchid Phantom, ShuffleDraw) runs in the receiving state while the active side's Trickster is a
projection there; its counter is not replied back, so it is lost at the next Project. Fixing it needs a COUNTERS reply
from Apply that does not double count with a later Diff of the same state; Merfolk's opponents in the pool have no such
card.

**Kind.** Rules bug, play change. No flag.

**set8 spots it changes:** S8__Merfolk__Stompy__01 seq 39 (gi 9741): after Natural Order resolves, Trickster gets a
counter (4/4 then, 5/5 after Mistbinder #3 at seq 47). Every game where Merfolk's Trickster is on the battlefield while
its opponent searches or shuffles on its own turn (Worldly Tutor, Natural Order, an own-turn fetch, Ponder) changes the
same way.

**Unit test:** a real Trickster projected into the opponent's state is named "Cosi's Trickster (opp)" and def-absent;
its controller's shuffle adds nothing; the opponent's `ShuffleAfterSearch` adds 1 to the projection; Diff carries one
COUNTERS message (number 30, amount 1); Apply puts it on the real Trickster.

**Repro.** S8__Merfolk__Stompy__01 (gi 9741): at seq 39 or after, Merfolk's board shows Trickster with a counter
(pt 4/4 with two Mistbinders); the seq 44 SYNC carries a `counters` entry.
