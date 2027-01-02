# Duel idea: cross-deck rules and engine gaps from the next-set audits (xdeck)

Branch `wip/idea-xdeck`, based on `wip/ctl-int13ke` (9e201dfc89). Sources: the Mill audit
(`docs/design/duel-stage2-mill.md` on `wip/idea-s2-mill` b8adcd5314: X-M2, X-M3, X-M7) and the Dragonstorm audit
(`docs/design/duel-stage2-dragonstorm.md` on `wip/idea-s2-dragonstorm` df78a23051: X-DS1, X-DS2). Written
inference-only: no build and no games. The code is `g++ -fsyntax-only` clean through the lane (section 7). Unit tests
are in `test/unit/test_duel_xdeck_rules.cpp` (filter `-tc='XDECK*'`). They are compiled and run by the parent's
integration build.

## 0. Summary and ranking for the CURRENT 5 decks

| # | Item | Status | Flag (default) | Soundness class | Can the current 5 move? |
|---|---|---|---|---|---|
| 1 | Decking loses at the next draw, not when the library empties (CR 704.5b) | CODED | `MTG_DUEL_DECK_AT_DRAW` (ON) | rules fix | Rarely. Only Cyclone's Ulamog, the Ceaseless Hunger attack (exile 20) can empty a library. None seen in set 11. |
| 3 | Mana ability in response to its own destruction | CODED (the sound-dominance part) + DESIGN (the menu) | `MTG_RESPONSE_MANA_FOLD` (ON) | sound dominance fold (completeness) | Yes, in one case: EE's Force of Vigor on Stompy's untapped Sol Ring in Stompy's main phase. None seen in set 11. |
| 2 | Archive Trap's "searched their library": real searches only | CODED | `MTG_DUEL_TRUE_SEARCH` (ON) | rules fix | Decisions no: none of the 5 holds Archive Trap. The per-turn bit is folded into TT keys (value-gated), so a digest could move through TT placement only. |
| 4 | Scourge of Valkas ping: searched target, damage not life loss | CODED | `MTG_DUEL_DRAGON_PING_TARGET` (ON) | rules fix + searched completeness | No (no dragon ping in the 5 lists; every new path is gated on `deck_has_dragon_ping`). |
| 5 | Forecast / horizon library-size term | DESIGN | none | valuation: USER-owned for the leaf part | No deck in the 5 mills the opponent except Ulamog's attack. |

Value for the current 5, highest first: **3, then 1, then 2** (2 and 4 matter once Mill / Dragonstorm join). All four
coded items are rules or completeness fixes, so they default ON. That follows the USER's rulings: "goldfish correctness
fixes apply everywhere", and a missing legal line is a completeness defect, not a lever. Each keeps an `=0` hatch.

## 1. XDECK-1 Decking at the draw (X-M7)

**Rule.** CR 704.5b: a player who tried to draw from an empty library since the last SBA check loses. CR 121.4: drawing
from an empty library does not lose by itself, but it marks the loss for the next SBA check. So a player whose library
is milled to 0 on the opponent's turn loses only when it is next asked to draw, normally its own draw step. Until then
it keeps priority: an instant in the opponent's end step, or an upkeep action.

**What the engine did.** `DuelRunner.cpp` (after X's turn, Y's `Apply` of X's messages) set `y_lost` as soon as a
`Mill` / `ExileTop` / `ExileUntilMv` / `ExileName` message left Y's REAL library empty (E8). The split driver did the
same (`DuelSplit.inc`, `AfterTurn`). Y's end-step responses in X's turn had already run, so a lethal Fireblast at X's
end step gave `x_lost && y_lost`, a DRAW. By the rules Y wins it.

**Fix.** `src/duel/DuelXdeckRules.h` `duel::DeckOutLosesNow` returns false under the flag, and both drivers call it.
Nothing else is needed. The owner's next real engine turn draws from the empty library: `GameEngine::DrawStep`
calls `MarkLostOnDraw`, every draw site does, and the turn returns at once (`if (state.player_lost_on_draw) return;`
throughout `GameEngine.cpp`). The driver then reads `SideLost` / `Lost` as for any other loss. The other side's
projection flag `opponent_decked` is already ignored for `x_won` (E8) and reset at each `Project`.

**Stated deviations left.** (a) A response made IN X's turn that draws (Brainstorm, cycling) is applied in Y's state
before X's mill batch (`ApplyResponses` runs before `Apply`), so it draws cards the mill should have taken. This is
pre-existing and unchanged. (b) The lookahead's "the forecast decked us" (`DuelChannel.cpp:5736-5745`) still marks our
rollout's loss at the forecast turn instead of at our next draw. The lookahead models no instant-speed play of ours in
that gap, so the two readings agree.

**Current 5.** Only Cyclone's Ulamog, the Ceaseless Hunger attack (exile the top 20 of the defender's library) can empty
a library, and it needs a library of 20 or fewer. I found no decking end in the set-11 traces. Repro to check once one
appears: a game where Cyclone's Ulamog attack leaves the defender at 0 cards. The defender must get its upkeep and lose
at its draw, with the result unchanged unless it kills Cyclone first. Mill (next set): the MBurn-holds-lethal case
(mill doc row MBurn (5)).

**Validation.** Unit: `XDECK-1` cases (the helper under both flag values; `MarkLostOnDraw`). Identity: the current
pairings stay byte-identical (no deck-out in them). A Mill-vs-MBurn fixture once Mill is integrated. **Risk:**
the reported win ROUND of a deck-out moves half a round later (Y's turn instead of X's). The duel objective is win %,
so this is reporting only, but any tool that keys on the round of a deck-out win will shift.

## 2. XDECK-2 "An opponent searched their library this turn" (X-M2)

**Rule.** Archive Trap reads a SEARCH (CR 701.19). A shuffle without a search does not count: Ponder, an Eldrazi's
graveyard reshuffle, Worldspine Wurm, Green Sun's Zenith shuffling itself in, the owner's shuffle after another player
searched its library. A search that finds nothing still counts (CR 701.19b).

**What the engine did.** The duel's bit (`pv.searched`, then `GameState::duel_opp_searched`, then at untap
`opponent_searched_library_this_turn`) compared `GameState::search_count`, which is the shuffle ORDINAL. It moves on every
`ShuffleAfterSearch` call, including the non-search shuffles, and on `BottomInRandomOrder` (Unpredictable Cyclone's
random-order bottom).

**Fix.**
- `GameState::lib_searches` (`std::array<std::uint8_t,2>`) is a cumulative per-player count of real searches. It sits in
  the padding after `duel_fc_src`, so `sizeof(GameState)` stays 2264. The Dragonstorm branch's `duel_exch_casts_this_turn`
  (int16) also fits in the remaining 4 bytes. It is listed in `FcDiagMembers.inc`, so the window-split state patch
  carries it. It is NOT folded (history only the driver reads, between turns).
- `SpellEffects.h`: `ShuffleAfterSearch` is now `ShuffleLibraryImpl(.., searched=true)` plus `NoteLibrarySearch`. The new
  `ShuffleNotSearch` makes the identical shuffle, advances the same ordinal and fires the same Cosi's Trickster watchers,
  but records no search. Sites switched to `ShuffleNotSearch`:
  - Ponder's shuffle (`ApplyTopDisposition`);
  - the graveyard reshuffles (Emrakul / Gyre, both loops);
  - `MaybeReplaceGraveyardWithLibraryShuffle`, `ShuffleSelfIntoLibrary`, and both Worldspine Wurm-style graveyard
    pull-backs;
  - Creative Technique's shuffle-reveal (executor `EffectHandler::ResolveShuffleRevealFreecast` and both rollout twins);
  - the owner's shuffle after ANOTHER player's search: Lost Legacy-style (`SpellEffects.h` kind 6), the duel wire's
    `ShuffleDraw`, and Surgical's library exile when owner != controller.
  Every other call site is a real search and keeps `ShuffleAfterSearch`: fetches, tutors, `LandSearch.h`, Natural
  Order, Dragonstorm's search, the fail-to-find `WhiffShuffle`, `OpponentChoice.h`, Nissa.
- `DuelXdeckRules.h` `duel::LibrarySearchMark` is read at the pre-turn read in both drivers (`DuelRunner.cpp` and
  `DuelSplit.inc` `Brief`).

**Integration note (Mill branch).** M-C2 on `wip/idea-s2-mill` retires the next-turn fold and reads `search_count`
through `RespCtx::x_search_base` / `XInfo::search_count`. When both land, those two reads must use
`duel::LibrarySearchMark(X.st)` too (three lines).

**Current 5.** Nobody holds Archive Trap, and `opponent_searched_library_this_turn` has no other reader (I grepped it:
Archive Trap only). Decision identity is expected. The bit is folded value-gated (`Dominance.h:1145`,
`TurnSolver.cpp:127168`), so on a turn where Cyclone only Pondered or cycloned, the opponent's search keys lose one
constant XOR. That can change TT slot placement and so, in principle, a digest. Validate with the identity batch on
the Cyclone pairings.

**Validation.** Unit: `XDECK-2` cases. Identity batch over the 10 current pairings (decisions identical; record any
digest move and trace it to the fold bit). Next set: Mill vs Cyclone, where a Ponder-only turn must show Trap at full
cost.

## 3. XDECK-3 Mana abilities and instant rituals in response (X-DS2)

### 3a. Coded: the sound-dominance part (a mana ability in response to its own destruction)

**Rule.** A mana ability can be activated whenever its controller has priority (CR 605.3a). So the active player
taps or sacrifices a mana permanent that an opposing spell is destroying, in response, and keeps the mana for the rest
of the step or phase.

**Why this part is a fold, not a menu.** When the permanent WILL be destroyed (no indestructible, no regeneration
shield), and its output is FIXED (a single-output rock such as Sol Ring `{C}{C}`, or a tap-sacrifice source whose
colour is fixed by its param or by a one-colour spell list), activating it first keeps everything "let it die"
keeps, plus the mana. There is no mana burn, and the permanent is gone either way. That is a sound dominance, so the
engine takes it at the one place the destroy resolves: `ResolveDestroyUpToArtEnch`, called by both worlds, every FoV
route, and the duel's real state alike.

**Where.** `SpellEffects.h`: `ResponseManaFoldOn`, `ResponseManaFoldOutput`, `ApplyResponseManaFold`, called in
`ResolveDestroyUpToArtEnch` after the legality / Image / ward checks and before `DestroyRemoveTogether`. A sacrificed
source leaves `live`.

**Gates.** The destroy's caster is not the active player (our own FoV: we chose it). The phase is the active player's
main phase: the engine's floating pool is turn-scoped ("turn-scoped reserve"), so mana floated in combat or an end
step would outlive its step. Untapped, not a creature (no summoning-sickness question).

**Current 5.** EE's Force of Vigor on Stompy Surprise's untapped Sol Ring while Stompy is in its main phase (FoV is
pitched in response to a Stompy spell). Stompy gets `{C}{C}` floating for the rest of the turn. I found no FoV-on-Sol-Ring
destroy in set 11 (the seven Sol Ring lines are Hexcatcher taxes on its cast), so there is no repro to replay. The unit
fixture covers it. No other current-deck target qualifies: Merfolk's Aether Vial is not a mana source, and EE's own
Utopia Sprawl / Wild Growth make mana through the land, not the aura. Next set: Dragonstorm's Lotus Bloom (mono-red
spells: the colour is forced) vs EE's FoV. Repro: DS checklist item 3 ("Force of Vigor on Lotus Bloom mid-combo").

### 3b. Design: the menu for the choices (not coded)

What is not a dominance needs a searched answer option. There are three shapes, all in the ACTIVE side's answer menu
(`OpponentResponses.cpp` `AnswerOptions`, line ~2510, reached through `CounterResponses` / `ExchangeMenu`):

1. **A mana source with a colour choice whose destruction is pending** (Lotus Bloom under a multi-colour list, a Signet,
   a Treasure in a two-colour deck). Offer one option per colour the list can spend (`deck_spell_pip_colors`), ordered
   by the provider (`duelprov` hook `ResponseManaColorOrder`; default = `deck_spell_major_color` first). Shape:
   `Obj::Special`, `answerable = false` (no new exchange level: CR 605.3a), `resolve` = `ApplySacForMana(act, 0, num,
   colour, amount, 0)`. Offered only when the responder's option lists the permanent in `target_numbers` and the window
   is in the active player's main phase. The FoV path today runs through the dedicated FoV windows (`RespCtx::fov`,
   `EnchantedEveningDuel.cpp:916`). There the same option belongs in the FoV scorer's answer step. `XSpellWindow.inc:446`
   already fills `target_numbers` for the generic route.
2. **An instant ritual to pay a tax** (Vodalian Hexcatcher / Spell Pierce / Daze-style "unless its controller pays {N}").
   The driver offers "pay {N}" when `payer_can_pay(N)` (`Option::tax`, WP10d). Add a composite answer "cast <ritual>,
   then pay {N}" when the untapped sources cannot pay N but can pay the ritual's cost, and its net float covers N. The
   ritual is a SPELL (it can itself be countered), so it is `answerable = true` and costs one exchange level. Current 5:
   Cyclone's Seething Song vs Merfolk's Hexcatcher tax (Cyclone needs `{2}{R}` to net `+2`). This is marginal: with
   three untapped mana it can pay `{1}` directly.
3. **An instant ritual in response to a counter on a ritual** (keep the storm chain alive). This belongs to the
   Dragonstorm / counter-war owner (W3 exchange R4 / R5). Listed so it is not lost.

Soundness: every option is an ADDED legal line (completeness) and "pass" stays. The default is ON once built, with
identity on the current pairings except the Cyclone-Merfolk tax case. Cost: at most `colours` extra leaves per
qualifying window.

**Risk (3a).** If a future deck holds a mana permanent whose loss by SACRIFICE differs from loss by DESTROY (a "dies"
or "is destroyed" watcher, an Unearth), the fold would change that. `ResponseManaFoldOutput` admits only non-creature
rocks and Lotus-style sources, and none of the current sources carries such a watcher. Re-check if one is added.

## 4. XDECK-4 Scourge of Valkas's "any target" (X-DS1)

**Rule.** "Whenever this creature or another Dragon you control enters, it deals X damage to any target, where X is the
number of Dragons you control." The ping is DAMAGE, so Elderscale Wurm's floor, prevention and the noncombat record
apply. The target is any creature, player or planeswalker.

**What the engine did.** `FireEtbWatchers` step 2 did `LoseLife(opp, X)` at the face, always. The real duel state
floored it anyway (`MarkPlayerDealtDamage` records a Damage event that the owner replays through its floor). Every
PROJECTION (the search, forecasts, the other side's model) skipped the floor, and a creature target was never offered.

**Fix.**
- Each Scourge's ping goes through `DealPermanentAbilityDamage`, the shared any-target primitive. Its face branch calls
  `LoseLifeToDamage` (the floor), the damage-event model when armed, and `RecordNoncombatDamageAlreadyMarked`.
- The HARD-CAST Scourge's own ping may take an opposing creature or planeswalker. `TurnSolver.cpp` has a post-pass
  beside R2-49, with the same gate (`SearchesOpposingEtbTargets`, a duel provider only, decision space only, never
  human play). It emits one cast variant per opposing legal target (not `OpposingUntargetable`), in the provider's
  `OpponentTargetOrder`, pinned `"DP<n>"`, with identical copies folded.
- Sound dominance fold: no variant when the face ping is already lethal after the floor (`lifefloor::LifeAfterDamage`).
- `#DP` is added to both plan signatures.
- The pin reaches the ping through `DragonPingPinScope`, installed around `FireEtbWatchers` at the two creature-cast
  enter sites (`EffectHandler::EnterBattlefield`, TurnSolver `apply_one`), in lockstep. It applies only to the ping of
  the Scourge whose number the scope names, when that Scourge is the entrant. Every other ping stays at the face:
  another Scourge's, a Dragonstorm put, a Lathliss token's re-ping. A pinned target that is gone or illegal makes that
  ping do nothing (CR 608.2b).

**Slot safety.** A ping can now erase an opposing creature during the enter cascade. The pin is installed only at the
two hard-cast sites, whose follow-up `FireOwnEtbTriggers` re-reads the entrant as `battlefield.size() - 1`. An erase
below the entrant leaves that index pointing at the same element. Unpinned paths (Vial puts, Dragonstorm puts, which
hold saved slot indices) never erase, because they ping the face.

**Current 5.** No card with `dragon_ping_on_enter` is in the 5 lists, and every new path is behind
`deck_has_dragon_ping`. Goldfish: Dragonstorm / Dragons decks now deal the ping as damage. Against the passive opponent
the life result is identical unless the deck arms the damage-event model or tracks noncombat damage. Check their
smoke / regression GT (a play change if it moves).

**Remaining (X-DS1 remainder).** Pings from a Dragonstorm put and from additional Scourges are still face-only. The
Dragonstorm doc's "a wave whose pings cannot reach lethal" case needs a per-ping pin vector on the Dragonstorm cast.
Human play still pings the face: the viewer does not ask; add it to `g_play_target_chooser` like the tap ping.

**Validation.** Unit: `XDECK-4` cases (pin round-trip, face vs pinned creature kill, Elderscale floor with two
Scourges). Next set: Dragonstorm vs Merfolk hard-cast-Scourge lines (DS doc: 6 of 39 references). Expect `[duel]`
plans with `#DP` variants, and a lord killed when the face is not lethal.

## 5. XDECK-5 (design only) A library-size term for the opponent's forecast and horizon (X-M3)

**Problem.** The other side's lookahead learns about Mill's clock only through `ForecastTurn::opp_alt_loss` ("the
forecast decked you", `DuelRunner.cpp:4918`, consumed at `DuelChannel.cpp:5736`). A partial mill (13 cards of 30) is
invisible to it. Nothing is milled past the 3 forecast turns, and `leafeval::Quantity` has no library term. So the
milled side never races the clock and never holds back its own draw-more cards.

**Proposal, in two parts.**
1. **Forecast count (lossless modelling, default ON once built).** Add `ForecastTurn::opp_mill`: the cards the
   forecast's engine removed from OUR library that turn (library size before minus after, minus the forecast's own
   draws of our cards, which are zero today). `PlayForecast` (`DuelRunner.cpp` ~4917) sets it from the forecasting
   state's `players[1].library` size. That count is exact because the forecaster holds a `HiddenLibrary` of exact size
   whenever `reads_lib`. `LookaheadOpponentCombatImpl` (`DuelChannel.cpp` near 5736) then mills our rollout library
   top-first by `opp_mill` on each notional opponent turn. `DECKED_IS_DEATH` (`NcK.h:769`) and the death-turn key fire
   by themselves when our next rollout draw finds it empty. The forecast memo key must include it: `DuelLandForecast.cpp:421`
   mixes every `ForecastTurn` field.
2. **Beyond the forecast horizon (a VALUATION, USER-owned, default OFF).** A mills-per-turn rate `m` = the mean
   `opp_mill` over the forecast turns. At a no-win leaf, turns-to-deck `T = floor(library / (1 + m))` (1 = our own
   draw). When `T` is inside the rollout horizon, add it to the death-turn key as a death at round `now + T`. That is
   the dr-horizon "fix shape A" projection with a mill term. It plugs into the same place the horizon death estimate is
   formed. It is a leaf valuation, so it needs the USER's OK and an A/B on the Mill pairings.

Expected effect: none on the current 5, whose only mill is Ulamog's attack. On Mill's pairings the opponent starts
valuing the race, which the mill doc flags as Mill's largest unmodelled interaction.

## 6. Files changed

| File | What |
|---|---|
| `src/duel/DuelXdeckRules.h` (new) | `DeckAtDrawOn`, `DeckOutLosesNow`, `TrueSearchOn`, `LibrarySearchMark` |
| `src/duel/DuelRunner.cpp`, `src/duel/DuelSplit.inc` | XDECK-1 deck-out, XDECK-2 pre-turn read |
| `src/core/GameState.h`, `src/duel/FcDiagMembers.inc` | `lib_searches` (padding; carried by the window-split patch) |
| `src/core/SpellEffects.h` | `NoteLibrarySearch`, `ShuffleNotSearch` + call sites; XDECK-3 fold; XDECK-4 pin, scope, ping as damage |
| `src/core/EffectHandler.cpp`, `src/ai/TurnSolver.cpp`, `src/duel/DuelZoneWire.cpp` | non-search shuffles; `DragonPingPinScope`; DP post-pass; `#DP` signatures |
| `test/unit/test_duel_xdeck_rules.cpp`, `CMakeLists.txt` | unit tests |

Integration conflicts to expect: `GameState.h` beside `duel_fc_src` (the Dragonstorm branch adds
`duel_exch_casts_this_turn` there; both fit in the padding). The Mill branch's M-C2 `search_count` reads (section 2).

## 7. Syntax check

`build/scratch/idea-xdeck/run_syntax.sh` runs two lane jobs (1 slot; cap 4 GB, then 8 GB for TurnSolver.cpp) over
`layout_probe.cpp` (includes `ai/Dominance.h`: `sizeof(GameState) == 2264`, `sizeof(Player) == 256`), the unit test,
`EffectHandler.cpp`, `DuelZoneWire.cpp`, `SpellEffects.cpp`, `DuelRunner.cpp` (with `DuelSplit.inc`) and
`TurnSolver.cpp`. Results: `build/scratch/idea-xdeck/syntax1.out`, `syntax2.out` (marker `syntax.DONE`). The outcome
is recorded in section 7b below.

Anonymous-namespace scan (by hand): every new function is `inline` in a header (`DuelXdeckRules.h`, `SpellEffects.h`)
or a local block. Nothing new is defined in an anonymous namespace that another TU declares.

## 8. Questions for the USER

None. Every coded item is a rules or completeness fix (default ON with an `=0` hatch). The one valuation (item 5,
part 2) is a proposal only, and it needs data from part 1 before it can be asked with numbers.
