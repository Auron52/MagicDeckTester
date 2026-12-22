# Aether Vial at instant speed in 1v1 duels (Merfolk; USER Q9, 2026-12-22)

Status: implemented on `wip/duel-vial` (branched from `wip/duel-int`). Build and validation are tracked in
`logs/duel/vial/vial-handoff.md`.

## The ruling (USER 2026-12-22, verbatim)

"Q9. Technically Aether Vial put might be the kind of thing you want to do at instant speed to minimize potential for
interaction. This would be either Vialing in the creature in combat if it is useful there, vialing it in and the end of
their turn if it isn't needed this turn or before other casts if other creatures are dependent. So for example, if you
are vialing in a lord and then playing Phantasmal Image you might need to vial the lord first or switch the two.
Similarily Vodalian Hexcatcher could be vialed in response to an opponent noncreature spell so you can catch them off
guard. Cards like Cosi's Trickster could be vialed in response to a library shuffle effect."

This replaces item 2 ("Aether Vial put") of the drafted Merfolk cast order in
`docs/design/duel-open-questions-2026-12-22.md` Q9. M1-M3 and the rest of that order are still open. Nothing here
settles them.

## Card facts (from `src/cards/data/cards.json`)

* **Aether Vial**: `{T}`: put a creature card from hand with mana value equal to its charge counters onto the
  battlefield. The ability uses the stack. The put is not a cast, so the creature is not countered and no cast
  trigger fires.
* **Vodalian Hexcatcher** {1}{U}, 1/1, Flash, other Merfolk +1/+1. "Sacrifice a Merfolk: Counter target noncreature
  spell unless its controller pays {1}." The goldfish omits the sacrifice ability (USER-approved partial). The duel
  menus recognise it by name, as `OpponentResponses.cpp` section 5 already does.
* **Cosi's Trickster** {U}, 1/1. "Whenever an opponent shuffles their library, you may put a +1/+1 counter on this
  creature." It was a USER-approved partial ("the passive opponent never shuffles"). That premise does not hold. The
  goldfish opponent's land model cracks fetches (`opponent_plays_lands`, SpellEffects.h `ShuffleAfterSearch(state, 1)`),
  and a duel opponent searches and shuffles all the time.
* **Phantasmal Image** {1}{U}: it may enter as a copy of any creature on the battlefield.

## 1. Windows that already existed

The responder (non-active side) windows come from `core/DuelResponseHooks.h` and `DuelRunner.cpp GenericWindow`. They
are BeginCombat, AfterAttackers, AfterBlockers, EndStep, AfterCast, DrawStep and EtbTrigger, all on the other side's
turn. In each one the driver searches {pass} plus the menu, and pass wins ties. `opresp::PutOptions` already offered
these Vial puts:

| window (opponent's turn) | what was offered |
|---|---|
| after attackers, when it attacked | any put creature (a flash blocker) |
| after blockers, when we blocked | a lord only (the put changes this combat) |
| end step | any put creature (it untaps with us): **window (b)** |
| after a cast | any put creature, only when the spell threatens the Vial (removes it) |

Excluded from every window (`PutUnsupported`) are puts whose enter trigger acts on the other side, and copies
(Phantasmal Image).

Hexcatcher's sacrifice counter was offered at the after-cast window: from the battlefield, or **flashed in with mana**
and then sacrificed. It was not offered through the Vial.

On our own turn the Vial put is a main-phase `Action::Kind::ActivateVial` in the TurnSolver plans, in both mains. It is
sequenced like a cast of its card (USER 2026-10-06). Merfolk's `CastOrderRank` puts Silvergill Adept first and
Phantasmal Image last (rank 1000). A put lord therefore resolves before an Image cast or put in the same plan. The
TurnSolver branches over the copy target (`MerfolkProvider::CopyCreatureCandidates` orders lords first and removes
nothing). So **window (c)** is already reachable: a lord Vialed in, then Image copying it, or the swap (a lord cast,
Image put). This change adds a unit test that pins it.

## 2. What this change adds

**(d) Vial -> Vodalian Hexcatcher, then "sacrifice a Merfolk: counter".** This is one composite option at the
opponent's after-cast window against a noncreature spell. It is the Vial twin of the existing flash route: no mana is
spent, so the option leaves our mana open where the flash route uses it. One option per sacrificed Merfolk, with the
same folds as the flash route (the new Hexcatcher itself, or one per distinct name of another Merfolk, a tapped one
first). The opponent's "pay {1}" answer stays its own searched answer in GenericWindow. The same composite is offered
when **we are the active side** answering the other side's spell (`opresp::Answers`, e.g. a Force of Vigor pitched on
our turn).

**(e) Cosi's Trickster and library shuffles.**
1. *The trigger itself* (engine, `SpellEffects.h FireOpponentShuffleWatchers`, called from `ShuffleAfterSearch`, the
   one funnel for every search shuffle). Each Cosi's Trickster controlled by a player other than the shuffler gets a
   +1/+1 counter. The "you may" is always taken: a +1/+1 counter on our own creature has no downside in this card
   pool, a sound dominance. This is a card-model completion, not a lever. In a duel the opponent shuffles in its own
   state, where our Trickster is a projection. The counter crosses back through the channel's existing COUNTERS
   message (`DuelChannel.cpp Diff`, WP6).
2. *After a cast of a spell that searches its controller's library* (Idyllic Tutor, Natural Order, Worldly Tutor: any
   `tutor_to_*`, fetch or land-search spell), a Vial put of a creature with that trigger is now offered (before, only
   when the spell threatened the Vial). The put resolves first, so the spell's shuffle triggers it.
3. *The opponent's end-of-turn fetch crack.* Under the duel's land-timing model, an unneeded fetch is held and cracked
   at the end of the other side's turn (`EndOfTurnFetchCracks`). That is OUR end step when Merfolk is the other side.
   * Before each crack, if we hold an untapped Vial whose charge equals a Trickster in hand, our response is searched
     with `SearchBoundary`. The candidates are {hold, Vial in the Trickster}, with hold first, so ties hold. The
     `between` playout is the opponent's coming turn as our lookahead plays it.
   * The crack's shuffle then puts a counter on each of our Tricksters. It is crossed into our own state directly,
     because that crack happens in the opponent's state before its turn's projection is rebuilt (`Project` erases the
     old projections, so it cannot double-count).

**(a) Our OWN combat: a lord put after blockers.** The opponent's-turn after-blockers window existed. Our own turn had
none.
* In `GenericWindow`, at the after-blockers site of **our** real turn, the active side now gets priority first (CR
  117.3b), before the responder's menu.
* Its options (`opresp::ActivePuts`) are each untapped Vial level times each distinct lord name in hand at that
  charge. This is the same lord-only restriction the responder's after-blockers window uses: a non-lord put after
  blocks cannot change this combat, and a main-2 put of it has strictly more information.
* They are searched with `SearchResponse` in its active-answer form, the one GenericWindow uses for the active side's
  answer (pass scored below every leaf, so the answer it returns is our choice). Pass is the answer at index 0 and wins
  ties.
* Each leaf applies the put to a copy of our state, resolves the declared combat (`ResolveDeclaredCombat`) and is
  scored by the window scorer (`FovForecast`) with the same K samples, the same `XBlindY` hidden-information rule and
  the same price as the active side's other answers.
* To get there, the driver ORs `opresp::ActiveWindows(X.st)` (the after-blockers bit while such a put exists) into the
  window mask. Not offered for a human active side or on the split route (`RespCtx::x_hand`). Both are stated gaps.

## 3. Cost

Every option is a searched candidate beside "do nothing", and each window opens only when its put exists. So the cost
is zero for every deck without an Aether Vial, and for a Vial deck except at those moments.
* (d) and (e2) each add a handful of leaves to an after-cast window that was already open (Merfolk's mask already holds
  after-cast for any matching Vial).
* (e3) adds one 2-candidate `SearchBoundary` (two one-turn playouts) per opponent end-of-turn crack while a Trickster
  is Vialable. That moment is rare: one Trickster in the list, Vial at 1.
* (a) adds 1 + (#lord names at the charge) leaves, times K, at our own after-blockers step, only when we attacked and
  hold such a put.

## 4. How each window is offered to the search

| window | where | candidates | scorer |
|---|---|---|---|
| (a) own after blockers | GenericWindow, active first | pass + lord puts | FovForecast via SearchResponse (active-answer form) |
| (b) opponent's end step | GenericWindow (existing) | pass + every put | FovForecast |
| (c) own main phase | TurnSolver plans (existing) | put/cast order by CastOrderRank, copy target branched | the turn search |
| (d) opponent's noncreature spell | GenericWindow after-cast | pass + Vial-Hexcatcher-sac per sacrifice | FovForecast, opponent answers pay {1} |
| (e2) opponent's search spell | GenericWindow after-cast | pass + Trickster put | FovForecast (the spell's shuffle fires the trigger in the probe) |
| (e3) opponent's end-of-turn crack | EndOfTurnFetchCracks | hold + Trickster put | SearchBoundary (opponent's turn, then ours) |

"Do nothing" is a candidate at every one, and is the tie winner everywhere except (c), where it is the ordinary
idle-pass plan.

## 5. The opponent's model and forecast

* **The opponent's real decisions in the windows.** In GenericWindow every Vial put we make is an option the active
  side sees before it answers. The Hexcatcher tax is answered by its searched "pay {1}". Under NC the responder builds
  its menu on its model of the active side, and the active side scores its answers with our hidden zones sampled
  (`XBlindY`). Neither side reads the other's real hand.
* **The opponent's own-turn search and its forecast of us** (`LookaheadOpponentCombat` / `duelhook::t_opp_combat` in
  the opponent's state, our development forecast) **do NOT model a Vial put at instant speed.** No other instant-speed
  response is modelled there either: not our flash blockers, not burn, not counters. So the opponent attacks and
  develops as if our Vial were a sorcery-speed source. The same holds in the other direction: our main-phase search
  does not see that holding a creature for the opponent's end step (window b) or for after blockers (window a) is
  available. It sees "the creature stays in hand", which undervalues holding. Main-phase puts therefore stay the
  search's usual choice. The instant-speed windows fire when the main-phase search left the Vial untapped (no match
  at main 1, a main-2 put not yet reached, or nothing worth putting), and when the opponent's own action opens one.
  This is the "3-turn opponent forecast is the gap" item (USER, 2026-12-22). Closing it needs the lookahead to play
  each side's instant-speed responses beyond the horizon (a horizon-playout policy, which the no-greedy rule
  permits). It is a separate change, and is FLAGGED rather than done here.
* **BlockPrune's trick model** (`TricksOf` / `TrickPossible`, the defender's default-OFF `block_prune` lever) reads
  instants and flash cards from the decklist and counts mana. It does not count an untapped Vial with a lord or flash
  blocker at its charge. While `block_prune` stays off this changes nothing. Before anyone turns it on against
  Merfolk, the Vial must count as a trick. FLAGGED.

## 6. Not offered (stated gaps)

* A Vial put in response to an opponent's fetch cracked DURING its own turn. That would need a window inside the
  ability's resolution. The trigger still fires on Tricksters already in play.
* Phantasmal Image at instant speed (still `PutUnsupported`: the copy choice would need its own searched axis in the
  menu).
* The active side's window (a) on the proc-split route and for a human active side.
* Puts in the opponent's after-blockers window when we did not block, beyond the existing lord rule.
