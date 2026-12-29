# s8fix-leaf: set8 review fixes, group `leaf` (EE-Merfolk findings 1 and 2)

Branch `wip/s8fix-leaf`, off `origin/wip/ctl-int12` f8d8f09d1. Inference only: nothing here was built or
unit-run. Every changed TU passes `g++ -fsyntax-only` (Blocking.cpp, DuelChannel.cpp, TurnSolver.cpp,
test_s8fix_leaf.cpp, test_duel.cpp). One replay was run, of S8__Merfolk__EE__02 on the set8 binary
`mtg.kab` (pre-fix) with `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=7 MTG_DUEL_LA_TRACE_CAND="Enchanted Evening"`.
Its digest is `abd624dca7419425`, identical to set8, so the replay is faithful. Output is in
`build/scratch/s8fix-leaf/r1/`.

New unit tests are in `test/unit/test_s8fix_leaf.cpp` (registered in CMakeLists.txt after test_s7fix_v12.cpp).

---

## Item 1: S8__Merfolk__EE__02 seq 38 (game 6; game 3's plan is the same). EE's "symmetric Armageddon" scored a win that cannot happen

### Mechanism

- **The searched line.** EE (Opalescence out, no Wave, no Calming Verse) casts Enchanted Evening on T4. Every land
  dies, leaving EE's 5/5 Opalescence against Merfolk Mistbinder 3/3 and Lord of Atlantis 3/3 (the lords pump each
  other). EE's search scored this "win T8-T10" in all 8 worlds, and later "win T9" from T5 on.
- **Where the other side's notional turn comes from.** Inside our search it comes from the development forecast
  through `LookaheadOpponentCombat` (`src/duel/DuelChannel.cpp`, `LookaheadOpponentCombatImpl`, `one_turn`).
- **The defect: its attack ignored our blockers.** The forecast side attacked with EVERY untapped creature,
  whatever our blockers were. The forecast's own declaration (`tf->attackers`) was used only to add hasty
  attackers.
- **What the replay shows.** The r1 trace (world k=7, EE candidate, T4) reads:
  `combat atk=2 ... us=14`. Both 3/3s swing into the untapped 5/5, and the 5/5 blocks and kills Lord of Atlantis.
  The same suicide attack repeats every turn. Each lord trade lets the 5/5 attack unblocked afterwards, and that
  is the 20/5 = 4-swing clock the search turned into "win T8+".
- **Why the real game was drawn instead.** Neither side's REAL attack step ever attacked. Merfolk's 3/3s die to
  the 5/5. The 5/5 dies to the double block (two 3/3s deal 6). The game was a draw at the round-15 cap.

**Was the real attack step right?** Yes, on both sides.

- **EE.** `DecisionProvider::AttackWith` → `ctrlblock::HoldBackAttacker` → `TeamHeld` (`src/ai/Blocking.cpp`)
  sees Merfolk's gang block (RulePlan step 2b: 3+3 >= 5 toughness kills the 5/5 for one 3/3). It also sees that
  the clock projection (`ProjectFrom`, MTG_CTRL_CLOCK_SWINGS=3) has no kill inside 3 swings. Holding is correct.
- **Merfolk.** The same function: a 3/3 into an untapped 5/5 dies for nothing. Holding is correct.

So the defect was only the lookahead's model of the OTHER side's attack, which was more reckless than the real
attack step of either deck.

### Fix (play change: a model fix, default ON)

- **The opponent's notional attack now uses the real declaration's team hold-back.**
  - `Blocking.cpp`: TeamHeld's decision body moved, unchanged, into `TeamHeldCore`, and TeamHeld calls it. Goldfish
    and the real attack step should be byte-identical.
  - A new `ctrlblock::TeamHeldAmong(s, me, cand_idx, forced)` (Blocking.h/.cpp:2513) runs that same decision on an
    explicit candidate list. It returns {} when blocking is off or the defender policy is None.
- **DuelChannel.cpp, `one_turn`.**
  - The mirror construction is extracted, unchanged, into `LaCombatMirror`. The attacker list is now
    `LaMirrorAttackers`: untapped player-0 creatures with power > 0 and no Defender.
  - Before the after-attackers reactions, when `cfg.blocks != None` and the lever is on, the forecast side's
    attackers are filtered through `TeamHeldAmong(t0, 0, cand, {})` on the mirrored state, so the opponent is player
    0 and decides as itself.
  - Held attackers are removed. If all are held, the combat is skipped exactly as if nobody could attack.
  - Under `MTG_DUEL_LA_TRACE` it prints `[la-trace]   opp holds N of M: <names>`.
- **Lever:** `MTG_DUEL_LA_OPP_HOLDBACK` (heurarm slot `DUEL_LA_OPP_HOLDBACK`). Default ON; `=0` restores the old
  attack-with-everything behaviour as the A/B control.
- **Why ON:** this is a correctness fix of a model. The real attack step and the model now use one function, and
  no line becomes unfindable. Our own side's search is unchanged.
- **Unchanged behaviour:**
  - A hasty forecast attacker is still added.
  - `Blocks::None` (no block model) still attacks with everything.
  - An attacker whose attack is free (no blocker can kill it) or whose clock pays still attacks.
- **Test adjusted:** `test_duel.cpp`, "Duel race lookahead: the projected opponent attacks, we block with the
  searched declaration". It pins the lever to 0. Its 4/4 wall would now (correctly) hold both attackers, and the
  test is about the searched block declaration, not the attack decision.

### Which set8 seqs it should change

- **The false wins disappear.** Every EE search from S8__Merfolk__EE__02 seq 38 on (T4 Enchanted Evening,
  then the T5+ "win T9" searches) should drop the "win T8-T10" readings: in all 8 worlds the lords stay home and the
  5/5 is never unblocked. The same applies to game 3's identical T4 plan.
- **The T4 decision itself may NOT flip.** Without the false win, every T4 candidate is no-win, and the order
  falls to `nck::Pick` key 3a, the DR survival turn.
  - The Enchanted Evening line becomes a board where nobody can ever attack, so EE never dies: survival is maximal.
  - The land-keeping lines face Merfolk's growing lord board and die around T7.
  - So the survival key can still prefer casting Enchanted Evening, now for the honest reason: a certain draw
    instead of a likely loss.
  - Whether a certain draw beats a likely loss is a valuation question under the win% objective (both are
    0 wins). See USER question 2.

### Repro the build must confirm

S8__Merfolk__EE__02 (gi 9712, seeds 10310013/10300013): replay it with `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=7
MTG_DUEL_LA_TRACE_CAND="Enchanted Evening"`. In the T4 world-7 EE-candidate lines, expect
`[la-trace]   opp holds 2 of 2: Merfolk Mistbinder (opp) Lord of Atlantis (opp)` and no `combat atk=2` line.
The pre-fix trace is in `build/scratch/s8fix-leaf/r1/err.txt`, for comparison. Also check seq 38's printed
score: it should no longer be "win T8"-"T10".

Unit tests (test_s8fix_leaf.cpp, item 1):

- A 5/5 against 3/3+3/3 holds (life 17, nothing tapped, `calls == 0`); with the lever OFF it gives life 14 and
  leaves the opponent one creature.
- A 4/4+1/1 against 3/3+2/2 holds.
- A 1/1 against a 3/3 still attacks.
- Three 3/3s against a 5/5 at 6 life is lethal, so they attack.
- With no blockers it gives 15; with `Blocks::None`, 11.
- TeamHeldAmong equals TeamHeld's decision on the same candidates.

**Cost:** one RulePlan plus a clock projection per notional opponent turn with attackers, per world. It has not
been measured; the build's smoke/regression wall shows it. Goldfish never reaches this code.

---

## Item 2: S8__Merfolk__EE__00 seq 51-52 (game 4). Merfolk held Lord of Atlantis because every line tied at "win T5"

### Mechanism

- **The K-sample pick never ran.** All 8 worlds proposed the same plan, so `nck::Pick` (src/duel/NcK.h:
  samples won > summed win turn > 3a DR survival > 3b land key > 3c cost key) never ran. A Pick key cannot reach
  this seq.
- **In each world:** iterative deepening's pass 1 (d1) found no win (opponent 11 < 12 damage). Pass 2 (d2)
  returned at the FIRST verified in-horizon win: `FSLineWinBody` in src/ai/TurnSolver.cpp, the "FIRST one found is
  optimal" early exit.
- **"Optimal" only up to ties.** That is true of the win turn, but every T5 win ties, so the move order picked:
  Cosi's Trickster + Tide Shaper (two summoning-sick 1-drops) came first, and Lord of Atlantis was never scored.
- **Nothing in the order measures progress.** Existing tie machinery: `MTG_ID_HINT_STATIC_TIE` (static index, off)
  and `MTG_FS_DROPPED_LOSES_TIE` (default ON, a different axis).
- **No world modelled the Wave.** EE's T5 Parallax Wave stops the attack in the real game. About 2 of 8 sampled
  hands should hold a Wave, but EE's forecast plays against the pre-line board and need not cast it. That is the
  known forecast-independence limitation; this fix does not change it, and no trace confirms it.

### Fix (exact-tie order, default ON)

`MTG_DUEL_PROGRESS_TIE` (heurarm slot `DUEL_PROGRESS_TIE`, reader `FsProgressTieOn`, TurnSolver.cpp:1694):

- **Where it applies:** at a duel side's pass root (`bp_root && g_rollout_nest == 0 && state.duel_hex_search`),
  and only on the first in-horizon win that is not a this-turn kill.
- **What it does:** that first win no longer ends the node at once. It is held, and the opponent's life after that
  plan's own main 1 AND its combat is recorded.
  - This is read right after `SimulateCombat(s)`, so an attack the plan enables counts. Lord pumps both lords'
    swing.
- **Which later plans are searched:** later root plans whose own combat leaves the opponent STRICTLY lower are
  searched with an inclusive cut. Others are skipped: they could only tie, and an equal tie keeps the earlier plan.
- **How the incumbent changes:** a plan that wins on the SAME turn takes the incumbent, and the hold continues.
  When the loop ends, the held incumbent is stored and returned exactly as the first win would have been, including
  the COMPLETE-NODES break variant.

Why it qualifies as default ON under the brief's criterion:

- It is a pure tie-break among candidates EXACTLY tied on the search's objective (same verified win turn, all wins,
  so win% is equal).
- Nothing is removed and no win turn changes: every plan it skips could only tie and lose the tie anyway.
- It is consistent with "optimise win probability": lower opponent life at the same win turn is the more robust
  win against what the model does not see (here, EE's Wave or a blocker). This is the same shape as
  `MTG_FS_DROPPED_LOSES_TIE`, which is default ON.

Caveats:

- **Opponent-life tie-breaks have been left to the USER before** (`MTG_DUEL_LIFE_TIE`, `DUEL_LIFE_LEAF`). See
  USER question 1.
- **Natural combat only.** A contested dork's RELEASE variant is scored, but the tie reads the natural combat's
  life.
- **Forecast games pay it too.** It also runs in a forecast game's own duel-side searches, at some CPU cost: the
  tied root plans that leave the opponent lower are now searched instead of cut.
- **Goldfish is untouched** (`duel_hex_search` is false there).

### Which set8 seqs it should change

S8__Merfolk__EE__00 seq 51 (T4): it should cast Lord of Atlantis, the opponent-lowest plan among the T5 wins,
instead of Cosi's Trickster + Tide Shaper. Any duel-side root that has several plans tied on an in-horizon win
moves too, so set8 digests will move broadly. Every such move is a tie-break on equal win turns.

### Repro the build must confirm

- **Game repro.** S8__Merfolk__EE__00 (gi 9710): seq 51 should commit Lord of Atlantis. Pre-fix digest
  `c6d50a3e6319e52d`.
- **Unit test (test_s8fix_leaf.cpp, item 2).** The board: Merfolk provider, T4, opponent at 10, Islands x2, Master
  of the Pearl Trident and Merfolk Mistbinder on board, hand Lord / Trickster / Tide Shaper. `FullSearchLine(s, 2,
  8, false)`:
  - ON gives win T5 and casts Lord.
  - OFF gives the same win turn.
  - Goldfish (`duel_hex_search = false`) is invariant.

---

## Open for the USER (defaults taken, nothing blocked)

1. **`MTG_DUEL_PROGRESS_TIE` default ON.** It is an exact-tie order: among plans with the same verified win turn,
   the one whose own combat leaves the opponent lowest wins. I set it ON because it removes nothing and changes no
   win turn. Opponent-life tie-breaks (`MTG_DUEL_LIFE_TIE`, `DUEL_LIFE_LEAF`) were previously left to you, though,
   so please confirm ON or say OFF.
2. **Seq 38 after item 1: a certain draw vs a likely loss.** With the false win gone, EE's T4 Enchanted Evening may
   still be chosen, because the DR survival key prefers "never dies" (a locked board, a drawn game) over keeping
   lands and losing around T7. Under the win% objective both are 0 wins. Should a sure draw rank above a probable
   loss, as it does now, or should the no-win order prefer the line that keeps more wins reachable? Default kept:
   the current DR key.
