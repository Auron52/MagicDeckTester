# s10fix-rules: set10 review fixes, `rules` group

Branch `wip/s10fix-rules`, based on `origin/wip/ctl-int13i` (240fc0995b). The brief is
`logs/duel/set10-review/FIX-BRIEF.md`. The work was inference-first: no builds and no unit-test runs. Every touched TU and
test file passed `g++ -fsyntax-only` with the int13i-heldup flags (`logs/duel/s10fix-rules-syntax.sh`). No replay was
used (0 of 3).

| # | Item | Commit | Kind | Flag |
|---|------|--------|------|------|
| 1 | Duel channel: removals and life events cross in their real order | 2b265999ce | rules fix (play change) | none |
| 2 | A projection that returns from exile comes back at printed P/T | 989a88d225 | rules fix (play change: EE's mirror) | none |
| 3 | An Image's becomes-the-target trigger waits on the stack; the Hexcatcher sac fold keys copies and targets | 2ce615965a | rules fix + unsound-fold fix (play change) | none |
| 4 | An expired Light Up the Stage card stays in exile, expiring at its last turn's cleanup | 7213b987ba | rules fix (play change: zones) | none |
| 5 | Hexcatcher flash: offered and modelled; no offer fix | - | finding (decision quality, OPEN elsewhere) | - |
| 6 | A Brainstorm's DRAW lines in draw order | f270a57911 | log-only fix (digest byte-identical) | none |

---

## 1. Duel channel event order (Merfolk-Stompy, S10__Merfolk__Stompy__01 seq 61-66)

**Mechanism.** `duel::Diff` (src/duel/DuelChannel.cpp) built the other side's message as ALL life events first
(`PushLife`), then the permanent removals (the perms loop's `where(num)`). `duel::Apply` replays the messages in that order
in the owner's state. In the game, Stompy's Apex Altisaur fight made Merfolk's Image-Elderscale sacrifice itself in main 1,
before the 57 combat damage. Merfolk's real state applied the damage first, while the Elderscale copy was still there, so
the floor held Merfolk at 7 (`SYNC life events: dmg12c->0 ... -57; sacrifice #34 Elderscale Wurm`). It should have died.

**Fix.** The life record now carries order markers. `GameState::NoteDuelLife` (src/core/GameState.h) calls the new
`NoteDuelLifeOrder()` first. That records the projections of the other side on our battlefield (a `BfSnap` group, new
`DuelLifeEv::Kind` values 4/5) whenever the set changed since the last snapshot. In `Diff`, each removal span is located
by `LifeEventsBeforeLeave` (the first real event whose snapshot no longer holds the removed number), and
`OrderLeavesBeforeLife` moves it ahead of that event. It splits the Life message when the removal fell between two
events: the first fragment keeps `src_life`, later fragments get `kNoSenderLife`. `Apply` syncs the sender's life once,
from the first Life message. `RealLifeEvents` strips the markers for every reader that counts events (the wire and the
state patch carry them unchanged and generically).

**Tests** (test/unit/test_duel_wp7.cpp, "S10FIX-RULES 1: ..."): a sacrifice before damage means no floor (life 18 - 57);
damage then sacrifice keeps the floor at 7; a sacrifice between two 4-damage hits gives `Life -4 (src_life 15)`, then
`Sacrifice`, then `Life -4 (kNoSenderLife)`, with sender life 15. The existing tests that count `duel_life` entries now
count `RealLifeEvents(...)` (test_ctl_p26.cpp, test_duel_replaylog.cpp, test_duel_wp7.cpp).

**Expected set10 change.** S10__Merfolk__Stompy__01 (A Merfolk seed 10510042 gi 9941, B Stompy seed 10500042), round 5:
Merfolk's SYNC applies `sacrifice #34` before the damage events, and Merfolk dies at r5 (life <= 0) instead of sitting at
7. Repro: that job, stop after round 5, check A's life after the seq-66 SYNC.

## 2. Trickster's counters survive exile in EE's mirror (EE-Merfolk, S10__EE__Merfolk__00 seq 90-91)

**Mechanism.** A projection (`kDuelProjectionBase`+, "Name (opp)") has its counters baked into `m_power`/`m_toughness`
(SnapshotPerm). `ReturnExiledUntilLeaves` (src/core/SpellEffects.h) put the exiled card back as it was, so EE's mirror had
Merfolk's Cosi's Trickster return from Parallax Wave as a 4/4 (two counters kept). Merfolk's own world correctly had a new
2/2. CR 400.7: a card that changes zones is a new object.

**Fix.** The new `ResetProjectionToPrinted(Card&)` (SpellEffects.h, gated on the projection number range) strips " (opp)",
looks the card up, restores its type statics and sets the printed P/T. `ReturnExiledUntilLeaves` calls it on the
non-active-owner branch. Own cards are untouched (their counters already live off the card).

**Test** (test_duel_wp7.cpp, "S10FIX-RULES 2: ..."): a 3/3 Trickster projection with two counters baked in, exiled by
the Wave and returned, is a 1/1 with no counters, controller 1. An own card is unchanged.

**Expected set10 change.** S10__EE__Merfolk__00 (A EE seed 10500011 gi 9910, B Merfolk seed 10510011), round 6: A's view
shows the returned Trickster at 1/1 base (2/2 with Master), matching B's world. Repro: that job, stop after round 6, read A's
board at seq 91.

## 3. Hexcatcher answer vs Searing Blaze on an Image (MBurn-Merfolk, S10__Merfolk__MBurn__00 seq 52-54)

**Which was it: wrong sacrifice or mis-timed Image sacrifice?** Both, in sequence. The Image was sacrificed too early,
and that made the wrong sacrifice the only one left.
1. `exch::Exchange::Act` (src/duel/DuelExchange.cpp) ran `PermanentBecomesTarget` for the cast option's
   `target_numbers` at the moment Burn's Blaze was PUSHED, before Merfolk had priority. So Image-Hexcatcher #33 had
   already been sacrificed when Merfolk answered. The trigger uses the stack (CR 603.3), and Merfolk should be able to
   respond to it.
2. `AnswerOptions` (src/ai/duel/OpponentResponses.cpp) folds sacrifice candidates by NAME. With #33 gone, the only
   "Vodalian Hexcatcher" left to offer was the real #54 (tapped first). The answer took it, so Merfolk lost both. The
   trace shows #33 and #54 in the graveyard and Image-Hexcatcher #32 still on the battlefield.

**Fix.**
* `ExObj` (src/ai/duel/DuelResponse.h) gains `trig`: the targets whose becomes-the-target trigger is pending
  (`TargetTriggerPending`, SpellEffects.h: an Image copy whose copied def enters as a copy of a creature). `Act` records
  them instead of running them. `Exchange::ResolveTop` runs them FIRST, as their own resolution (`Exchange::ResolveTargetTriggers`:
  `PermanentBecomesTarget`, remap, SBA, AfterResolution). It does not count as a resolved spell. The other side therefore
  has priority while the trigger waits, and can sacrifice the doomed Image for value.
* The new `SacFoldKey(p, targeted)` folds by name plus `copy_printed_name` plus "targeted by the spell being answered".
  It is used in `AnswerOptions` (battlefield and Vial routes, with the answered spell's `target_numbers`) and in
  `SacCandidates` (no target info there). A real Hexcatcher and an Image-Hexcatcher are no longer one option, and neither
  are a targeted and an untargeted copy. The old fold by name was unsound: those choices lead to different states.

**Tests** (test/unit/test_duel_wp10d.cpp, "S10FIX-RULES 3: ..."): the answer menu offers 3 sacrifice options (real #54,
targeted Image #33, other Image #32), and one pays #33 while keeping #54 and #32. In the uncapped exchange, #33 is still
present after Burn's cast. Branch "answer, sacrificing #33": #54 survives and the Blaze is countered. Branch "pass":
the trigger resolves first (#33 gone, objects 2, remap set).

**Expected set10 change.** S10__Merfolk__MBurn__00 (A Merfolk seed 10500081 gi 9980, B Burn seed 10510081), round 4,
seq 53-54: Merfolk counters the Blaze by sacrificing Image #33 itself and keeps the real Hexcatcher #54. Repro: that job,
stop after round 4. Expected exchange line: `[X: Vodalian Hexcatcher (sacrificing Phantasmal Image ...) -> Searing Blaze]`,
#54 still on the battlefield.

**Residuals (not fixed).** `SacCandidates`, the responder side's own fold, has no "targeted" information, so it folds
copies by copy name only. The human PriorityAsk does not display the pending trigger as a stack object (the engine side
is correct).

## 4. Light Up the Stage card vanishes; expiry at the next draw (MBurn-Stompy)

**Mechanism.** The executor keeps an unplayed staged card (CR 406 "you may play it until the end of your next turn") in
`Player::staged_cards`, out of hand between passes. `MergeStagedIntoHand` (src/ai/AIEngine.cpp) brings unexpired cards
back at each pass head and DROPPED expired ones (`continue`), so the card left every zone. The drop happened at the first
pass head after the last playable turn, i.e. the owner's next draw. Nothing ran at the end of the last playable turn.

**Fix.** The new `ExileExpiredStagedCards(state, last_turn)` (SpellEffects.h) moves every staged card whose last playable
turn is `<= last_turn` (in `staged_cards`, or flagged in hand) into `state.exile` with its staged flags cleared.
`GameEngine::CleanupStep` calls it for the turn that is ending (`TurnSeq()`), and `MergeStagedIntoHand` calls it for
`TurnSeq() - 1` as a backstop. Nothing is dropped any more.

**Tests** (test/unit/test_staged_lockstep.cpp, "S10FIX-RULES 4: ..."): at cleanup of turn 5, a card with expiry 5 (in
`staged_cards`) and a merged hand card with expiry 5 go to exile with the flags cleared. A card with expiry 6 stays, and
a second call exiles nothing. At turn 6, the merge exiles the expiry-5 card and merges the expiry-6 card.

**Expected set10 change.** S10__MBurn__Stompy__00 (A Burn seed 10510061 gi 9960): the LUtS Mountain (card 37) goes to
Burn's exile at Burn's r4 cleanup, and is no longer shown in hand through Stompy's r5 (seq 61-74). Likewise
S10__Stompy__MBurn__00, card 36, seq 54-62. Repro: that job, stop after round 5, check B's exile for the card.

**Residuals (not fixed).**
* The rollout still ERASES an expired staged card instead of exiling it (TurnSolver.cpp, the rollout's expiry erase at
  `LayStagedCardsLast` / `ExpireStagedCards`). Search outcomes match, except for an effect that counts exile, and no
  deck in the set reads one. The rollout twin `SimulateEndAndStartNextTurn` has no lockstep call.
* A staged INSTANT is not castable in the opponent's turn between the cast and the expiry: staged cards are out of hand
  between passes, so the off-turn windows never see them. This is a completeness gap, not a rules violation in the
  played games. It needs the duel's off-turn menu to read `staged_cards`.

## 5. Vodalian Hexcatcher cast at sorcery speed (MBurn-Merfolk game 3 seq 42, game 4 seq 20; Cyclone-Merfolk seq 36-38)

**Finding: flash IS offered and modelled. No offer fix is warranted.**
* Real windows: section 6b of src/ai/duel/OpponentResponses.cpp (~line 3479) offers "<creature> (flash)" for every
  `EotFlashCastable` creature (printed Flash or Teferi's grant) at the opponent's END STEP, and AFTER ATTACKERS when the
  opponent attacked (`EotWindows`, part of the provider's window mask). The counter use (flash in, then sacrifice) is
  offered separately in section 5 (`Vodalian Hexcatcher (flash; sacrificing ...)`). Set10 shows that one used: S10__MBurn__Merfolk__01
  seq 59.
* Own-turn lookahead: W3-HOLD (src/duel/DuelHold.h) crosses each notional opponent turn with searched reaction digits.
  At its end step these include the same menu's flash creature, so a "hold Hexcatcher" line is scored with the end-step
  flash available (rank 0 = pass keeps "do nothing" first).
* None of the cited cases was a missing window. In S10__Merfolk__MBurn__00, Merfolk was tapped out through Burn's r3
  (it spent its r2 mana on Mistbinder + Trickster), and in game 4 it had one land at Burn's r1 end step. So no end-step
  flash was possible before the main-1 casts. The main-1 cast itself is the own-turn search's choice: at r3 every world
  read `win T6` for casting Hexcatcher with the Vialed Image. The hold lines were "no better" (seq 42 `why`).
* That is decision quality, already tracked: duel-hold-vs-deploy.md WP-C6 (the review's Cyclone-Merfolk seq 36-38
  row) and s8fix-cyc "Hexcatcher as a plain lord in forecasts". Forcing an end-step cast would be the greedy pick the
  rules forbid.
* No replay was used: one was queued, but the box lane was full of other sessions' jobs, so I cancelled it. The finding rests on the code and the set10 trace above.

## 6. Brainstorm's draws logged out of order (Cyclone-EE, R14__EE__Cyclone__02 seq 30-32)

**Verdict: log only.** Ponder (seq 17) kept, top first, Tarn, Brainstorm, Remand. Tarn and Brainstorm were drawn
(seq 18, 27), so Remand was on top when Brainstorm resolved. The draws were Remand, Ponder, Brainstorm, and Remand plus
Cyclone went back. The library is right: the next Ponder sees Remand, Cyclone, Deluge. The LOG listed Ponder, Brainstorm,
Remand.

**Mechanism.** `GameEngine::ResolveStack` logs a draw spell's draws by HAND DIFF (cards in hand now that were not before,
in hand order), then `GameLogger::FlushPutBack` adds DRAW lines for the cards drawn and put straight back. A card drawn
FIRST and put back was therefore always logged LAST.

**Fix.** `ResolveStack` also snapshots the drawing player's library (top first) before the resolution, and hands
everything to the new `GameLogger::LogResolutionDraws` (src/core/GameLogger.cpp). That does the digest fold and the
seen-card summary exactly as the per-card `LogDrawUnlessLogged` calls did (hand order, so every fingerprint and GT digest
stays byte-identical). It then records the hand-diff cards and the put-back draws in pre-resolution library order (only
when every card has a position, else the old order), and then the put-back REVEAL. The observer (the duel replay stream)
sees the records in draw order. A side effect fixes one more case: the old flush skipped the put-back DRAW lines when the
hand was empty before the resolution.

**Tests** (test/unit/test_duel_replaylog.cpp, "S10FIX-RULES 6: ..."): the seq 30-32 shape logs `DRAW Remand, DRAW Ponder,
DRAW Brainstorm, REVEAL Brainstorm (put back): Remand, Unpredictable Cyclone`, with a digest equal to the old path's (the
old path's records are pinned as Ponder ... Remand). A card from outside the pre-resolution library keeps the old order.

**Expected set10 change.** R14__EE__Cyclone__02 (A EE seed 10400023 gi 9822, B Cyclone seed 10410023), seq 30-32 read
Remand, Ponder, Brainstorm. Play and digests are unchanged.

**Residual.** Draws logged by other paths (the duel responder's own-state resolution of an instant Brainstorm, the
reveal-logger draws in SpellEffects) were not touched. Those call `LogDraw` per card as each draw happens, so their order should already be right. Not checked against a game.

## Notes for integration

* No flags were added. Every change is a rules or log fix and is on by construction.
* Items 1-4 change play in the duel, so the duel GT and set digests move where they apply. Item 4 also runs in goldfish
  (`GameEngine::CleanupStep`): an expired staged card now lands in exile instead of vanishing. Goldfish play changes only
  where something reads exile. Item 6 is log only, and every play digest is byte-identical.
* Unit tests were not run (inference-first brief). Run the S10FIX-RULES test cases, plus test_staged_lockstep,
  test_duel_replaylog, test_duel_wp7, test_duel_wp10d and test_ctl_p26 whole, since existing cases there were edited.
