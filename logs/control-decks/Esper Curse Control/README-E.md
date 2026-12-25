# Esper Curse Control: stage-2 research, agent E

Cards: Supreme Verdict, Cruel Reality, Curse of Fool's Wisdom, Curse of Unbinding, Curse of Surveillance,
Curse of Thirst. All six drafts are in this folder. Glacial Fortress belongs to another agent. The deck's other
non-land cards are already implemented on `wip/ctl-premerge`: Curse of Misfortunes, Overwhelming Splendor,
Porphyry Nodes, Thoughtseize, Inquisition, Ponder, Brainstorm, Swords, Memory Lapse.

Oracle text was fetched from Scryfall this session for all six cards. Code was read on `wip/ctl-premerge` at
`e869c4072`.

## Tiers

| Card | Tier | What it needs |
|---|---|---|
| Supreme Verdict | 1 | `destroy_all_types [Creature]` (the Wrath resolver) + `cant_be_countered`. Both exist and are read by every duel counter menu. Not `destroy_all_cant_regenerate`. |
| Curse of Thirst | 3 (because of EPU) | EPU + `CursesAttachedTo` + noncombat damage from the Aura |
| Cruel Reality | 3 (because of EPU) | EPU + an edict over creatures and planeswalkers, chosen by the victim, else lose 5 life |
| Curse of Surveillance | 3 | EPU (resolved in the controller's process) + `CursesAttachedTo` + a NEW opponent-turn plan pin for our choice to draw or not |
| Curse of Fool's Wisdom | 2 | a draw-drain hook at the actual-draw chokepoints, keyed on the drawer + madness casting an enchant-player permanent (needs a player target) + the goldfish opponent must be dealt a library |
| Curse of Unbinding | 3 | EPU + reveal until a creature, which enters under OUR control while the opponent still owns it + a dealt library. **The duel half needs WP-C8** (cross-side control, not built yet) |

Nothing is Tier 4. Nothing is deferred.

## Shared cores

1. **Enchant-player Aura: P14, already on premerge.** `CardParams::enchant_player` (deliberately not `is_aura`).
   The enchanted player is stored in `Permanent::chosen_player`. The cast is one searched variant per player,
   ordered opponent first by `EnchantPlayerOpponentFirst`; the self target is NOT pruned. The Curse crosses to
   the other duel process with its definition (`CrossSideCard`, player index translated, `ArmCrossSide` stamps
   `deck_has_player_auras`). Human play uses the players-only `target` click. Everything gates on
   `GameState::deck_has_player_auras`. All six of my cards reuse this unchanged.
2. **EPU: "at the beginning of enchanted player's upkeep" trigger set. NEW, used by Thirst, Cruel Reality,
   Surveillance and Unbinding.** No such trigger exists yet. P14's Misfortunes and P17's set fire on YOUR upkeep;
   Mogis and Asylum Visitor fire on the opponent's upkeep but are not tied to a player Aura.
   * `PerformEnchantedPlayerUpkeepCurses(state, enchanted, scope)` walks `ForEachAuraOnPlayer(enchanted)` across
     ALL controllers and resolves each EPU param in a fixed canonical order (Aura timestamp).
   * Call sites, kept in lockstep across both worlds:
     * (a) the notional opponent upkeep: `GameEngine::RunTurnFrom`'s `opponent_turn`, after Mogis, Ephara and
       Visitor. Its twin is `TurnSolver::SimulateEndAndStartNextTurn` (~92960).
     * (b) the active player's own upkeep (`UpkeepTail` / `SimulateUpkeepAfterArrivals`). The NONACTIVE player's
       curses resolve first: under APNAP (CR 603.3b) they go on the stack last. The active player's own upkeep
       set follows.
     * (c) every Paradox Haze additional upkeep step (extend `PerformP17AdditionalUpkeepSteps`). This matters in a
       duel against Blue Lifegain.
   * **Duel scope.** On a side's REAL state, each EPU trigger resolves in exactly ONE process:
     * Curse of Surveillance resolves in its CONTROLLER's process, because the drawing library is there. In our
       real state it runs at the notional opponent upkeep, beside Mogis and before the WP9 deferral gate.
     * Thirst, Cruel Reality and Unbinding resolve in the ENCHANTED player's process, because their library,
       creatures and choices are there. Our real state's notional upkeep skips them.
     * Goldfish and every rollout or lookahead resolve all of them in the one state.
     * The test that separates real states from rollouts is the same one the end-step deferral uses:
       `m_duel_real_side && !InRolloutForCtrlInject()`.
   * **Canonical order is a sound identity fold.** Thirst's damage, Cruel Reality's edict or life loss,
     Surveillance's draw (drawn by us, so Fool's Wisdom on the opponent does not trigger) and Unbinding's steal
     (from the library, not their battlefield) do not change one another's results. The one disclosed edge case is
     a stolen creature's own ETB that reads life totals or curses. So the triggers need no searched order and no
     viewer prompt.
3. **`CursesAttachedTo(state, player)`.** Counts subtype Curse only (Paradox Haze is not a Curse), any
   controller. Used by Thirst and Surveillance.
4. **Draw-drain hook.** `cursedraw::OnActualDraw(state, drawer)` goes beside every `drawemblem::OnActualDraw` call
   (HandEntry.h:523, OpponentDeck.h:301 and :539). Those calls need a drawer argument added. Life gain goes through
   the recording helper so it crosses the duel channel as a `DuelLifeEv::Gain` Life message. It fires only where
   the draw is real.
5. **Goldfish opponent library.** `DeckTouchesOpponentZones` must return true for Fool's Wisdom's and Unbinding's
   params. Otherwise the passive opponent never draws and has no library to reveal. VERIFY whether this deck's
   Thoughtseize/Inquisition already cause the deal: `reveal_hand_choose_discard` shows up only in the free-turn
   lock gates (GoldFishRunner.cpp:765/793), not in `DeckTouchesOpponentZones`.
6. **Madness for an enchant-player permanent.** In `CastFromMadness`'s permanent branch, set `chosen_player` from
   P18's `MadnessPin.target`, with one variant per player. This extends the Fiery Temper draft (Madness deck).
7. **Opponent-turn plan pin** (`scripted_opp_upkeep_draw`). This is the morph `scripted_eot_face_up` pattern: a
   choice of OURS made at the opponent's notional upkeep. The own-upkeep Defense of the Heart axis
   (`scripted_doth_put`) cannot reach it.
8. **WP-C8: cross-side control message.** `MsgKind::ControlEnter` plus a message that returns the card to its
   owner when it leaves. Unbinding needs it, and so do the duel steals of Archmage's Charm, Kiora III and
   Captivating Vampire. DuelChannel.cpp:786 still logs "unsupported: control change".
9. **Owner routing for opponent-owned permanents we control.** `SacrificePermanentAt` already sends a card to its
   owner's graveyard. Destroy-all, SBA death, exile, bounce and tuck need verifying. So do the number-band
   classifiers (SpellEffects.h:7917, :51102), which must not read a stolen card in the opponent's number band
   (100000 and up) as the opponent's card or as a token.

## Engine-fix items for the integrator, in order

1. EPU core (2), with its three call sites and the duel scope gate. Unit tests check executor/rollout lockstep and
   that each trigger fires once per process in the duel.
2. `CursesAttachedTo` (3), then Thirst and Cruel Reality. Cruel Reality also needs the edict menu
   (`EdictVictimClasses`, searched on the enchanted player's upkeep axis when that player searches) and the
   opponent-model hook (`OpponentEdictVictimOrder`).
3. Draw-drain hook (4) + the library-deal gate (5). Then Fool's Wisdom.
4. Opponent-turn pin (7). Then Surveillance.
5. Madness player target (6). This depends on P18's `MadnessPin.target`. Also fix the
   `OffersDiscardSelfTarget` premise (USER Q2).
6. Unbinding in goldfish (owner routing 9). Its duel half comes with WP-C8 (8).
7. VERIFY items: Siren Stormtamer's duel menu should treat a player-targeting Aura spell as "targets you". The
   destroy-all path should route to the owner's graveyard. Check whether our real-side `opponent_turn` runs a
   projected `EndOfTurnDraw`; if it does, Fool's Wisdom must skip that draw or it double-counts.
8. Manifest and registry rows: `upkeep_others_draw_per_curse` -> `dig` (a "may" prompt);
   `upkeep_enchanted_player_edict_else_lose_life` -> `sacrifice`; the rest need no decision. Classifier rows:
   Cruel Reality counts as a recurring edict (removal, primary); the rest are clocks or card draw.

## USER questions (each with the default I took; nothing waits on them)

1. **Surveillance "decline" fold.** Drawing N is near-dominant but not provably so (a short library, or a
   draw-punisher on us). One candidate fold: offer "decline" only when the library holds at most N plus the
   remaining horizon, or when a draw-punisher is on us. It would remove lines, so it needs data and your
   agreement. **Default: search both options; the provider orders "draw" first; no fold.**
2. **Self-Thoughtseize to madness Curse of Fool's Wisdom.** Today `OffersDiscardSelfTarget` is false for every
   list, on the premise that no card profits from its own discard. That premise is false here: B for Thoughtseize
   plus 3B madness casts the 6-drop for 5 mana, at the cost of a card and 2 life. **Default: offer the self target
   only when Thoughtseize could take a card with a madness cost from our hand.** This adds lines and removes none.
   Inquisition cannot take Fool's Wisdom (MV 6 > 3), so its self target stays off.
3. **Curse of Misfortunes put order** (the provider's front beyond the horizon, and the human's suggested pick).
   The put itself is searched. **Default order, one card per position:** 1 Cruel Reality, 2 Curse of Thirst,
   3 Curse of Unbinding, 4 Curse of Fool's Wisdom, 5 Overwhelming Splendor, 6 Curse of Surveillance. My reasoning:
   the biggest clock first, and Thirst early because every later put raises its damage. Please review or reorder.
4. **Cursing ourselves.** P14 keeps the self target searched and ordered last. For all five of my curses, a self
   curse is never good in this list: Thirst and Cruel Reality cost us life, Surveillance gives the opponent cards,
   Fool's Wisdom drains us, and Unbinding mills our creatureless library (a loss). A provider prune would remove
   lines, so it needs your OK. **Default: no prune (keep P14 as built).**
5. **Unbinding's duel half before WP-C8 exists.** Either (a) build C8 as part of integrating this deck, or (b) ship
   the card with its duel steal marked PENDING in the bracket note. (b) is a partial implementation, so it is a
   known bug. **Default: (a).** It is one copy, but C8 is shared with three other duel steals.

## How the deck wins

**Goldfish.** The deck has no creatures of its own. The clock is the curses, mostly PUT for free by four Curse of
Misfortunes. Each of our upkeeps puts a Curse whose name is not yet attached to the opponent, and each of their
notional upkeeps then fires the whole set:
* Thirst deals N damage, N = Curses attached.
* Cruel Reality takes a spawn body, or 5 life once the board is empty. Verdict, Swords and Nodes clear the bodies.
* Fool's Wisdom drains 2 per opponent draw (one per turn, which needs the dealt library).
* Unbinding steals a creature each turn, and those creatures are our only attackers (nothing blocks). If their
  library runs out of creatures, it mills them out.
* Surveillance draws N.

Hard-casting is slow (5-7 mana). Typical shape: Misfortunes on turn 5, then a put on every upkeep after. Ponder
and Brainstorm dig for Misfortunes. Discard and counters are near-dead in goldfish (Memory Lapse is goldfish-inert).

**Duel.** Classic Esper control:
* Early game: Thoughtseize and Inquisition strip threats, Memory Lapse counters, Swords handles single creatures,
  Porphyry Nodes is a repeating small sweeper, and Supreme Verdict is an uncounterable reset.
* Inevitability: the curses. They reach the battlefield through counterable casts or uncounterable Misfortunes
  puts (a put is not a cast). Cruel Reality is a recurring edict. Thirst plus the count is a growing clock.
  Fool's Wisdom taxes cantrip decks. Unbinding converts their library into our army (needs C8). Surveillance
  refuels us. Overwhelming Splendor neuters their creatures.
* Weak points: counters against 5-7 mana curses, Siren Stormtamer (a curse spell targets the player), and
  enchantment removal.

## Not done

Nothing. All six assigned cards are drafted. Glacial Fortress was out of scope.
