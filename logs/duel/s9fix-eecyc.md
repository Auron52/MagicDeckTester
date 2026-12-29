# s9fix-eecyc: Cyclone vs EE set9 fixes (Ulamog's mill, the returned O-Ring's ETB)

Branch `wip/s9fix-eecyc`, based on `origin/wip/ctl-int13` at bcd172d3d0. Review: `logs/duel/set9-review/Cyclone-EE.md`.
All verdicts come from reading code and logs. No replays were run: the box was at load ~41 on 24 cores, and the brief
allows none unless a verdict needs one. Both changed .cpp files and the new test pass `g++ -fsyntax-only`. Per the
brief, nothing was built and no unit tests were run; the combined build has to run them and the repros below.

Unit tests: `test/unit/test_s9fix_eecyc.cpp`, added to CMakeLists.txt after `test_s9fix_gatetest.cpp`.

## Item 1: EE lets Ulamog, the Ceaseless Hunger's attack trigger resolve and is decked (decided both Cyclone wins)

### Mechanism
EE's main phase (S9__EE__Cyclone__02 r5 seq 87) offered the Wave on Ulamog. "(no cast)" in the `[search]` line is an
activation-only plan: `PlanDesc` (TurnSolver.cpp ~3776) prints only vial, spell, retrace and le steps. With Opalescence
already exiled and the Unpredictable Cyclone not a creature, Ulamog was the Wave's only target. The option scored "win
T7 v=0", tied with `<pass>`, and the tie went to the pass. There were two gaps.

1. **The lookahead never milled our library.** The own-turn search plays the opponent's notional turn through
   `LookaheadOpponentCombat` (DuelChannel.cpp, `LookaheadOpponentCombatImpl`). That combat (`LaCombatMirror`, the
   Wave response, `ResolveCombatDamage`) maps back life, poison, tapped and deaths only. `ForecastTurn` has no library
   field. So Ulamog's "whenever it attacks, defending player exiles the top twenty cards of their library"
   (`attack_exile_defender_top = 20` in cards.json; the real trigger is SpellEffects.h ~37722-37800) never touched the
   searcher's library. Combat damage is prevented either way once the Wave exiles Ulamog, so "exile now" and "let it
   attack" read the same. The pass line also kept the Opalescence that Sterling Grove had just put on top (seq 86),
   so decking was invisible until it happened in the real game.
2. **No real-game window before the trigger.** On the opponent's turn the defender's Wave runs from the
   declare-attackers BlockHook (DuelRunner.cpp ~1860-1970), which is after the attack trigger. EE's BeginCombat
   window opens whenever a Wave has counters (`DuelResponseWindows`). But its "M1" menu (EnchantedEveningDuel.cpp
   `DuelResponseMenu`, ~1161) offered a pre-attack exile only to `"Emrakul, the Aeons Torn"` and `"Kalonian Hydra"` by
   name, so Ulamog got nothing there. This is why the review saw "no begin-combat window without Opalescence": the
   window opened with only the pass on it.

### Fix
- **A. Lookahead attack mill** (`MTG_DUEL_LA_ATTACK_MILL`, default ON).
  - New `duel::LookaheadAttackMill(GameState&, const std::vector<Card>&)` (DuelChannel.h ~1515, DuelChannel.cpp ~4360).
    For each declared notional attacker whose printed card has `attack_exile_defender_top > 0`, it exiles that many
    cards from the top of OUR library (`DrawTop` into `s.exile`), stopping at an empty library.
  - Card lookup: a projection's "<name> (opp)" has no definition of its own, so the printed card is found by its
    stripped name. A per-thread memo keyed by name hash keeps that off the hot path.
  - Hooked in `LookaheadOpponentCombatImpl` (~4729), right after the attackers are chosen and before the Wave
    response, matching the real ordering: the trigger is on the stack before the declare-attackers window.
  - Approximation: an attacker that `walk.AfterAttackers` later removes still triggers. That is correct, because the
    trigger is already on the stack by then.
- **B. Begin-combat menu reads params** (EnchantedEveningDuel.cpp ~1161).
  - M1 now offers "Parallax Wave #N exiles X before attackers" for any attacking-side creature whose definition has
    `annihilator > 0`, `attack_double_team_counters`, or `attack_exile_defender_top > 0`. The two original names are
    kept as a fallback.
  - This is a menu addition, so pass stays and nothing is pruned. There is no flag: a missing option is a
    completeness defect.

**Kind:** play change. Both A and B are model/completeness fixes. A is default ON with `=0` to disable; B has no flag.

### Effects beyond the cited seqs
- A changes every duel own-turn search that faces an opposing creature with `attack_exile_defender_top`. Today only
  Ulamog, the Ceaseless Hunger has it, so in practice that means Cyclone's opponents (EE, Stompy, Merfolk, Midrange
  Burn), plus Blood Sun / Extra Turns if they are ever dueled. The milled cards are gone from the lookahead's draws,
  and deck-out inside the horizon becomes visible. Expect EE, and any deck with removal, to spend it on Ulamog sooner.
- B changes only EE: its Wave can now exile Ulamog (or any annihilator / Hydra-type attacker) at the other side's
  begin combat.

### Set9 seqs it should change
- S9__EE__Cyclone__02 r5 seq 84-92: the Wave → Ulamog activation in EE's main should now beat the pass. Failing
  that, the r6 begin-combat window offers the exile before the trigger.
- S9__Cyclone__EE__02 r7 seq 108-109: with the mill priced, Wave-on-Ulamog should beat Calming Verse. r8 seq 125-131:
  the main-1 Wave or the begin-combat Wave exiles Ulamog before its second 20-card mill.
- Both games were Cyclone wins by decking; both outcomes may flip.

### Repro for the build
- `--seed 10400023 --game-index 9822 --games 1` (S9__EE__Cyclone__02) with `MTG_DUEL_STOP_AFTER_ROUND=6` and
  `MTG_FS_ROOT_DUMP=6`. Expected: at r5 A (seq ~87) the Wave → Ulamog plan scores above `<pass>` and is played. If
  the search still passes, B's r6 BeginCombat menu must list "exiles Ulamog, the Ceaseless Hunger before attackers".
- `--seed 10410023 --game-index 9822 --games 1` (S9__Cyclone__EE__02): EE is not decked. Neither r7 nor r8 shows
  "exile-top 20" resolving against EE.

## Item 2: an Oblivion Ring returned by Parallax Wave never fires its enters trigger (rules bug)

### Mechanism
The ETB did fire, but only in EE's own state, and its effect was then thrown away.

1. At the end of B's (Cyclone's) r10 turn, `ApplyResponses` replays EE's after-cast Wave response in EE's real
   state. The Wave exiles Presence and the O-Ring, and the O-Ring's leave returns the Cyclone projection.
2. The "dies #33" (Wave) message is then applied in EE's state (`duel::Apply`). `ReturnExiledUntilLeaves`
   (SpellEffects.h ~31598) puts EE's own O-Ring back through `PutCardOntoBattlefield`, which runs the full enter
   cascade, so the O-Ring's mandatory "exile another target nonland permanent" DOES exile the Unpredictable Cyclone
   projection. The target is the provider's `EtbExileNonlandTargetPick`.
3. Apply's reply carried only life changes and stolen-permanent leaves (`StolenLeaveMsg`), so nothing crossed to
   Cyclone's state.
4. At EE's next `Project`, a linked exile of a projection that the sender's view still shows is dropped as a fizzle
   (the "Gorgons fizzle" cleanup). The Cyclone came back in EE's state too, and the O-Ring's trigger had effectively
   never happened.

### Fix
- `MTG_DUEL_REPLY_LEAVES`, default ON, in DuelChannel.cpp: `ReplyLeavesOn` ~1581, base ~1616, emit ~2003.
- When a reply is wanted, Apply snapshots the sender's projected permanents first (`ForecastBaseOf`). After the
  replay it appends every `ForecastHitsSince` hit to the reply: the leave kinds the real Diff uses (Destroy, Exile
  with its link, Bounce, ...) plus Return.
- The sender applies those to its real permanents through the normal channel (`ApplyOwnerLeave`). The Cyclone is
  then exiled in Cyclone's state, linked to the O-Ring's projection (kProjBase+40), so it comes back when the O-Ring
  leaves.
- The Apply doc comment in DuelChannel.h describes this.

**Kind:** rules fix (a play change), default ON with `=0` to disable.

### Remaining gaps (not fixed, architectural)
- **Timing (R2-12, LOW):** the owner's triggers still resolve at the END of the active side's turn, not when the
  Deluge resolved. So the Cyclone is now exiled at B's r10 end step, but it is still on the battlefield for the rest
  of B's r10. The seq 172 walk (the Wraith cycled into the Cyclone) happens in the same turn and is therefore
  unchanged.
- The O-Ring's target is the put-path's provider pick (opponent first), not a searched choice. This approximation
  predates this fix.
- **Possible log noise:** a "reply ... return ... (no effect)" line when the sender has already returned the card.

### Effects beyond the cited seqs
General: every duel sync where the owner's replayed triggers (ETB, dies, LTB) remove or exile the sender's permanents
now reaches the sender. Before, any such effect was silently dropped at the next Project. Likely sites: O-Ring and
other "exile until leaves" ETBs returned by a Wave or flicker on the other side's turn, and dies-triggers that destroy.

### Set9 seqs it should change
S9__EE__Cyclone__01 r10 seq 165-183: after B's r10 sync, the Unpredictable Cyclone is exiled in Cyclone's state, linked
to EE's O-Ring. r11 then needs no Calming Verse pitch-FoV (seq ~176 onward), and the hard-cast FoV on r11 is freed.
Seq 172 itself (the walk in B's r10) does not change because of the timing gap.

### Repro for the build
`--seed 10400022 --game-index 9821 --games 1` (S9__EE__Cyclone__01) with `MTG_DUEL_STOP_AFTER_ROUND=10`. Expected: in the
r10 sync, a line "reply to B: exile #56 Unpredictable Cyclone (until #40 leaves)" or similar, with the Cyclone gone from B's
battlefield in the r11 board.

## Item 3: Seething Song tapped one land too many (S9__EE__Cyclone__00 seq 71): SKIPPED

The log shows only the four tapped lands (Island, Myriad Landscape, Island, Cascade Bluffs) and no payment detail. Two
readings fit:
- the payer left the filter land's second R unused; or
- the payer used a land for the Cyclone while floating R was left over.

Telling them apart needs either the payer's plan trace on a replay (r5 B, about 2.5 h of CPU for this game to reach
seq 71) or a read of the 16.8K-line payer. Both are beyond the brief's "only if cheap", so this item is not fixed.

**Needed:** a replay of `--seed 10400021 --game-index 9820` (S9__EE__Cyclone__00, from the set9 manifest) to r5 B with the mana-payment trace, then a check of the Seething Song payment
plan.

## Flags
| flag | default | kind |
|---|---|---|
| `MTG_DUEL_LA_ATTACK_MILL` | ON | model fix (lookahead) |
| `MTG_DUEL_REPLY_LEAVES` | ON | rules fix (sync) |
| EE begin-combat M1 by params | always | completeness (menu option) |
