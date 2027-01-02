# Duel stage 1 -> 2: Mill (2027-01-02)

Stage-2 agent for **Mill** (brief `logs/duel/ideas/STAGE2-BRIEF.md`, `IDEAS-BRIEF.md`; proposal
`docs/design/duel-next-set-proposal.md` on `wip/idea-nextset`, section 6 "Mill" M1-M3). Branch `wip/idea-s2-mill`,
base `wip/ctl-int13ke` (9e201dfc89). **Inference only:** nothing was built and no game was played. The code was checked
only with `g++ -fsyntax-only` through the small-job lane (section 5 gives the result). The parent integrates and builds.

"The set" is the combined 10: EE, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn (MBurn), Delver
Counterspell, 8 Rack, Dragonstorm, Mill, White Knights. Every card fact below was read from `src/cards/data/cards.json`.

## 0. Summary

- **Mill's list** (`decks/Mill/Mill.cod`, 60): 4 Hedron Crab, 4 Ruin Crab, 2 Glimpse the Unthinkable, 4 Archive Trap,
  4 Fractured Sanity, 4 Tasha's Hideous Laughter, 4 Visions of Beyond, 3 Surgical Extraction, 4 Counterspell, 4 Drown
  in the Loch, 2 Fatal Push; 21 lands (4 Watery Grave, 4 Darkslick Shores, 2 Drowned Catacomb, 4 Polluted Delta,
  2 Scalding Tarn, 1 Oboro, 3 Island, 1 Swamp).
- **Decking as a win works end to end in the real game** (section 1.3): the projected library has the public card
  count, Mill's search sees the deck-out, and the owner's real library emptying ends the game.
- **The opponent's side barely sees the mill clock.** Its lookahead gets only a "the forecast decked you" flag
  (`ForecastTurn::opp_alt_loss`). A partial mill (Glimpse for 10 of 30) never reaches its rollouts, nothing mills past
  the 3-turn development forecast, and the leaf has no library term. That is cross-deck work (X-M3).
- **Found and fixed here (code, section 4):**
  - M-C1: a milled **Emrakul / Ulamog, the Infinite Gyre never shuffled the graveyard back, and a milled Worldspine
    Wurm never went back into the library**. So Mill could deck Cyclone through its Eldrazi. Now fixed on every real
    library.
  - M-C2: **Archive Trap was free one turn late and never castable on the opponent's turn.** The WP8 fold made it free
    on Mill's NEXT turn after the opponent searched, which breaks the rules and favours Mill. Now Trap is cast at the
    opponent's end step: free if that side searched this turn, otherwise at the printed cost. The fold is retired.
  - M-C3: **Fractured Sanity cycled at the opponent's end step drew, but its "each opponent mills four" trigger never
    reached the opponent.** Now fixed.
  - M-C4: **Fatal Push and Drown in the Loch's destroy mode were never offered on the opponent's turn** (not at
    attackers, not at the end step). Now offered.
  - M-C5 / M-P1 / M-P2: the early-land punisher answer for Archive Trap (the USER's "are we fetching"); the duel fetch
    list widened (the goldfish's one-name Watery Grave pick ignored life and Price of Progress); Mill's land
    thresholds.
- **Still open, in order (section 6):** the opponent's graveyard is never in Mill's state, which breaks Drown's
  destroy cap on Mill's own turn, Visions' count and Surgical's targets (X-M1, R2-24). Drown's counter count is stale
  when Mill answers a response on its own turn (X-M6). The forecast's mill count (X-M3). Surgical in response to a
  trigger (X-M4). Off-turn crab landfall from a fetch crack (X-M5).

## 1. Per card: what the duel adds, and the engine's state

Status: **M** modelled, **P** partial, **X** missing, **W** wrong. "Now" = after this branch's code.

| Card | What goldfish never exercised | Before | Now | Code |
|---|---|---|---|---|
| **Hedron Crab** (landfall: target player mills 3) | the target player (self vs opponent) against a real library; a 0/2 blocker; a removal target | M: target SEARCHED (16 periodic self/opp policies, `TurnSolver.cpp:115138-115260`, `HedronMillTargetPolicyPeriod` 4); crosses as Mill | M | self-target is not dominated in a duel (vs Emrakul risk, vs Lavamancer / Gearhulk fuel): stays searched |
| **Ruin Crab** (landfall: each opponent mills 3) | as above | M (fixed target, crosses via Diff) | M | |
| **Glimpse the Unthinkable** (target player mills 10) | | M (self and opp cast variants, `TurnSolver.cpp:64885`) | M | |
| **Archive Trap** (free if an opponent searched this turn; target opponent mills 13) | the free cost off the OPPONENT's searches, and instant speed on its turn | **W**: free on Mill's next turn (WP8 fold, `DuelRunner.cpp:8291` -> `GameEngine.cpp:699`); **X**: no off-turn cast (`EotKindOf` excludes it) | **M**: end-step option, free when `MenuCtx::active_searched`, fold retired (M-C2). Residual P: a search the opponent makes during MILL's turn (a fetch cracked in response) is never credited (X-M8); `search_count` over-counts non-search shuffles (X-M2) | `OpponentResponses.cpp` OwnActionOptions (b2) |
| **Fractured Sanity** (mill 14; cycling {1}{U}, cycle trigger mills 4) | end-step cycling on the opponent's turn | **W**: end-step cycle offered, but the mill ran only on Mill's stale copy (`OpponentResponses.cpp:3392`) | **M** (M-C3) | cycle option `resolve` |
| **Tasha's Hideous Laughter** (exile until MV 20) | the walk over a real library | P: the search walks the determinised library, the owner repeats the walk on its real top (`DuelChannel.cpp:2102-2116`); order inside a turn is lost (all Mill, then ExileTop, then the walks) | P (X-M11) | exile: no Emrakul trigger (correct, it is the anti-Eldrazi tool) |
| **Visions of Beyond** (draw 1, or 3 if ANY graveyard has 20+) | the opponent's graveyard counts | **W**: end-step cast offered, but the count reads Mill's own state, which holds only this turn's fictional mills of the opponent (`SpellEffects.h:705-720`) | W (X-M1) | |
| **Surgical Extraction** ({B/P}; exile all copies of a graveyard card's name) | real opponent graveyard targets; in response to a graveyard trigger; both payments | P: ranking reads the real decklist (R2-52), both payments searched (R2-53); **W**: targets are only this turn's fictional milled cards; the owner's exile-name handler searches library and hand, not the graveyard, and never shuffles (`DuelChannel.cpp:2118-2133`); **X**: no instant-speed use (trigger windows are off for every deck) | unchanged (X-M1, X-M4) | goldfish one-option ranking, `DecisionProviders.cpp:1695` |
| **Counterspell** | hard counter on the opponent's turn and in counter wars | M: after-cast window for every spell, any type; deeper exchanges (`OpponentResponses.cpp:1740, 2046-2070, 5443-5484`) | M | |
| **Drown in the Loch** (counter or destroy, MV <= target controller's graveyard) | both modes at instant speed; the graveyard grows from Mill's own mills | counter mode on the opponent's turn M (reads the caster's real graveyard); on Mill's own turn answering a response **W** (stale count: this turn's mills not in the responder's paid state, `AnswerOptions :2517`, `ExchangeMenu :5473`); destroy mode **X** off-turn and **W** cap on Mill's turn (fictional graveyard) | destroy off-turn **M** (M-C4; the cap reads X's real graveyard); Mill's-turn counts still W (X-M1, X-M6) | `OffTurnResponses.inc` SpellOptions |
| **Fatal Push** (MV <= 2; revolt MV <= 4) | off-turn kills (attackers, end step), revolt from a fetch crack | P: own main phase only | **M** off-turn at base cap (M-C4; revolt not credited off-turn, stated) | `OffTurnRemovalLegal` |
| **Polluted Delta / Scalding Tarn** (held on the battlefield) | crack at the opponent's end step for landfall mills / revolt; WHICH target vs Price of Progress | P: the end-of-turn rule holds a fetch while a crab is out (`DuelProviders.cpp:804-819`); a crack in Mill's state before its Project loses any crab mill (`DuelRunner.cpp:8334` vs `:8425`); the target list was the goldfish's one name (Watery Grave) | target list widened in a duel (M-P1); landfall-on-crack still P (X-M5) | `MillDuel::FetchCandidates` |
| **Watery Grave / Darkslick Shores / Drowned Catacomb** | pay 2 life vs a burn deck; Price of Progress; Spreading Seas | M (shock choice searched; PoP counts nonbasics; Seas WP8) | M | |
| **Oboro, Palace in the Clouds** ({1}: return to hand) | end-step bounce for a second landfall | P: own turn only (no duel menu reads `self_bounce_cost`) | P (X-M10) | |

### 1.1 What the OPPONENT must model about Mill

| Item | Engine state |
|---|---|
| Mill's held counters (Counterspell UU, Drown UB) in its own search ("will this be countered?") | **P**: the real windows are generic and read card params, so Mill's counters answer in the real game. But the active side's own-turn search is response-blind (G9): nothing in `DuelHooks.h` counters its spells inside its search. Stompy's `TutorKillContested` reads `OpponentProfile::has_interaction` (Counterspell, Drown and Push all count) and only reorders tutor targets. This is the same cross-deck gap as for Delver; the owner is the hold-vs-deploy work (`duel-hold-vs-deploy.md`). |
| The mill clock: its library shrinking on Mill's turns | **P**: only `opp_alt_loss` (the forecast decked it) crosses into its lookahead (`DuelChannel.cpp:5736-5745`). Partial mills are invisible, nothing mills after the 3 forecast turns, and `leafeval::Quantity` has no library term (X-M3). |
| Its own over-draws (Brainstorm, Ponder, Street Wraith and cycling; Dakmor Salvage dredge) under a short library | M: `DECKED_IS_DEATH` (DEFAULT ON) ranks a self-decking line as a death. It fires only on the library the state really has, which is correct after Mill's real mills, since the projection is exact. |
| Archive Trap's free cost when it searches (fetches, tutors) | **P**: the early-land prune (DEFAULT OFF) lists Archive Trap as an Unknown punisher. M-C5 gives it the USER's rule ("are we fetching"). No deck weighs "crack the fetch now or hold it" against a Trap. That choice is already searched, and the real end-step window is what it answers now. |
| Removing a crab | **W** (value): crabs have 0 power and the forecast shows no burn, so no removal counterfactual is built for them (`ForecastAltSkipsAsCreature`, `DuelRunner.cpp:5419-5425`), and their partial mills are invisible (X-M3). Opponents will rarely spend removal on a crab, even when a crab on a fetch turn mills 6. |
| Cross-side triggers of milled cards | Emrakul / Gyre / Worldspine: **fixed (M-C1)**. Cosi's Trickster (Mill's fetch shuffles): M. Dakmor Salvage dredge, Lavamancer fuel, Gearhulk flashback, Mystic Sanctuary, Delver's top card, Call of the Wild: M (they read the owner's real zones, which the mill changes). Leyline of the Void and Darkblast are 8 Rack SIDEBOARD, not in play. |

### 1.2 Hidden information

- Mill's hand is hidden. The hidden-hand route (H1-H6, DEFAULT ON) samples it for the opponent, so a sampled
  Counterspell is what makes the opponent's forecast hold.
- The opponent's library order is hidden from Mill. Mill's search mills a determinised copy (`HiddenLibrary`) whose
  COUNT is exact, so every fixed-count mill and its deck-out are exact. Tasha and Surgical see fictional names
  (section 1 table).
- Milled cards are public. Mill's state never holds the opponent's real graveyard (X-M1), so Mill's graveyard reads
  use fiction.

### 1.3 Decking: how the win is scored

- **Mill's search.** It mills the projection. `opponentdeck::EndOfTurnDraw` (the opponent's notional draw, fired
  before the turn counter moves) sets `opponent_decked`, so the win is credited to Mill's turn (the USER's
  2026-09-02 rule). The projected library is exactly the public count (`DuelChannel.cpp:503-520`, E8).
- **Optimising win %.** A Mill line that decks the opponent within the rollout horizon (round 15) counts as a win in
  its K-sample vote. A no-win leaf (`Quantity`) has no library term, so partial mills earn value only through
  rollouts that finish the deck-out by round 15. The horizon is absolute, so at T12 a Glimpse that decks on T16 is
  worth nothing. That is the same horizon question as `logs/duel/dr-horizon.md` (fix shape A, USER-owned).
- **The real game.** A Mill / ExileTop / ExileUntilMv / ExileName message that leaves the owner's REAL library empty
  sets `y_lost` at once (`DuelRunner.cpp:8793-8799`; split `DuelSplit.inc:1723`).
  - By the rules, the owner loses only at its next draw, so any instant it casts in Mill's end step is lost. The case
    that matters: MBurn holding lethal burn (Fireblast) at Mill's end step (X-M7).
  - After M-C1 the check runs after the reshuffle, so a milled Emrakul refills the library first.
- **Archive Trap at the end step (M-C2)** empties the active side's library in ITS turn. It loses at its next draw
  (its own real draw step, `player_lost_on_draw`), which is the correct timing.

## 2. Per opponent: the interactions that matter

"Handled" is the engine's status after this branch. It cites the card item or the open item that covers each
interaction.

| Opponent | Interactions | Handled |
|---|---|---|
| **Enchanted Evening** | EE searches nearly every turn (Windswept Heath, Wooded Foothills, Idyllic Tutor, Sterling Grove), so Trap is free at its end step (**M-C2**). Counterspell / Drown vs Enchanted Evening, Opalescence and Parallax Wave. Glimpse first, so Drown's EE-graveyard count gets real. EE + Opalescence turns Mill's lands into 0/0 enchantment creatures, and Calming Verse destroys Mill's "enchantments" (lands), so Mill must counter Enchanted Evening. Parallax Wave exiles a crab. Force of Vigor has targets only once EE is down (animated lands). | EE-side lock mechanics M (the current-set machinery). Trap M. Drown destroy off-turn vs an Opalescence creature M (M-C4). The EE hand eval vs Mill's counters: P (response-blind, G9). |
| **Stompy Surprise** | Worldly Tutor puts a creature on top, then the end-step Trap is free and mills the tutored card (**M-C2**). Natural Order searches, so Trap is free after the hit. Elves are Push / Drown targets off-turn (**M-C4**). Counterspell Natural Order / Craterhoof. A milled Worldspine Wurm goes back to the library (**M-C1**). Terastodon on Mill's lands (3/3 Elephants for Mill). Call of the Wild reveals the (milled) top. | M except the forecast mill (X-M3): Stompy does not race the clock. |
| **Merfolk** | Lord of Atlantis / Master of the Pearl Trident give islandwalk, and Mill has Islands (Watery Grave is an Island too), so crabs cannot block. Vodalian Hexcatcher taxes Mill's spells (WP10d). Sink into Stupor bounces a crab or a spell. Spreading Seas on Watery Grave cuts Mill's black (Push, Drown, Glimpse). Aether Vial puts cannot be countered. Cosi's Trickster grows on Mill's fetch shuffles. Phantasmal Image (Push / Drown target, MV 2). No searches, so Trap is always hard cast. | M. Push / Drown at attackers M (M-C4). |
| **Unpredictable Cyclone** | 4 Emrakul + Ulamog, the Infinite Gyre: milling one reshuffles the whole graveyard (**M-C1**). Tasha's (exile) is the clean answer; Surgical in response to the trigger exiles the other Eldrazi (X-M4). Scalding Tarn, Myriad Landscape and Long-Term Plans search, so Trap is free; LTP also plants a card the end-step Trap mills. Ponder's "may shuffle" ALSO reads as a search (X-M2, in Mill's favour). Remand vs Glimpse / Trap / Fractured Sanity. Toxic Deluge kills crabs. Brainstorm / Street Wraith / cycling over-draw a short library (DECKED_IS_DEATH). Ulamog, the Ceaseless Hunger's attack exiles 20 of MILL's library (`LookaheadAttackMill` M). | M-C1 real side M. Mill's SEARCH does not foresee the reshuffle (its projection uses the raw move; stated gap in `DuelMill.h`), so it over-values milling Cyclone until the next Project. |
| **Midrange Burn** | Burn at Mill's face: Watery Grave shocks, fetch life and Surgical's 2 life now cost real life (R2-53, M-P1: basics first vs MBurn). Price of Progress vs Mill's nonbasics. **Grim Lavamancer feeds on the cards Mill mills** (a Glimpse is 5 shots). Searing Blaze on crabs. Counterspell vs Fireblast / Chandra. Drown's counter cap grows with MBurn's graveyard. Rift Bolt off suspend is a cast (after-cast window). The decking-timing deviation (X-M7) matters here most. | M except X-M7. The fetch target order vs MBurn is M after M-P1 (before: Watery Grave only). |
| **Delver Counterspell** | Counter wars (Counterspell / Memory Lapse / Dismiss / Cryptic / Spell Pierce vs Mill's Counterspell / Drown). **Torrential Gearhulk flashes back milled instants; Mystic Sanctuary puts a milled instant on top.** Delver's flip reads a top that Mill changes. Sublime Epiphany can counter a crab's landfall TRIGGER. Memory Lapse puts Mill's spell on top of Mill's library. Fact or Fiction: Mill splits the piles. 20 Islands, no searches, so Trap is hard cast. | Counter wars M (W3 exchange R4 / R5). Sublime vs a triggered ability: P (X-11, the Delver ledger). Gearhulk / Sanctuary read real graveyards: M. |
| **8 Rack** | Discard into Mill's hand (Thoughtseize, Inquisition, Duress, Raven's Crime, Wrench Mind; hidden hand H1-H6). The Rack / Shrieking Affliction punish Mill's emptying hand, so holding counters is also life. Liliana's edict and Dismember on crabs. Pack Rat and an animated Mutavault are Push / Drown targets off-turn (**M-C4**). 8 Rack's own Surgical vs Mill's cards. Dakmor Salvage's dredge replaces a draw with "mill 2" and accelerates its own deck-out: a dredge the engine must NOT take when it decks. Ensnaring Bridge is irrelevant (crabs have 0 power). No searches, so Trap is hard cast. | M except 8 Rack's dredge choice under a short library (reviewer check). |
| **Dragonstorm** | Storm copies are not countered by countering the original, so Counterspell must hit a ritual, Lotus Bloom's cast (at the upkeep the last counter comes off) or Dragonstorm before storm. Dragonstorm's copies search, so the end-step Trap is free if Mill is alive (**M-C2**). Rituals fill the graveyard for Drown's counter cap. Scourge of Valkas' ETB kills crabs or hits face. Utvara Hellkite / Kolaghan haste. | Counters vs rituals M. Lotus Bloom's suspend cast window: reviewer check (is it an after-cast window on the upkeep?). |
| **White Knights** | Knight Exemplar makes Knights indestructible, so Push / Drown do nothing (`ResolveCreatureRemovalAt` honours it). Dauntless Bodyguard sacrifices to protect in response (a White Knights W1 responder item). Swords to Plowshares / Unexpectedly Absent on crabs (UA X=0 puts the card on top of the library, where Mill then mills it). Aether Vial puts are uncounterable. Adeline / Hero tokens. Basri. No searches, so Trap is hard cast. | M; Bodyguard is White Knights' W1. |

## 3. The duel provider (`MillDuel`)

Rules: heuristics live only in a provider and may only RESTRICT or ORDER. A lossy prune is DEFAULT OFF behind a flag
until there is data and the USER's OK. "Do nothing more" is never pruned. No greedy pick in the search window.

Already there (EE gauntlet, WP18b `af33350bc`):
- `NeverCast` -> nothing. The duel searches Counterspell / Drown / Push.
- `LifeOnlyPhyrexianCast` -> false. Surgical's {B/P} is searched both ways.
- `SurgicalPrintedCount` reads the REAL opponent list (R2-52).

Added here (code, section 4):
- **M-P1 `FetchCandidates`: the generic list in a duel** (`MTG_DUEL_MILL_FETCH_WIDE`, DEFAULT ON, widen-only, same
  class as R2-53).
  - The goldfish pick returns one name (Watery Grave, else Island / Swamp), premised on "life is bookkeeping".
  - Against MBurn that pays 2 life, adds a Price of Progress target, and overrides the USER's basics rule (an ORDER
    the ruled prune applies to the generic list; it cannot apply to a one-name list).
  - The mulligan rollouts against the goldfish pool keep the goldfish pick (`OpponentIsDuelSide`).
- **M-P2 `EarlyLandThresholds` {always 2, ideal 4}** (`MTG_DUEL_MILL_LAND_THRESHOLDS`). Read only inside the
  DEFAULT-OFF early-land prune.
  - Mill runs 21 lands, needs UU + UB up on the opponent's turn, and wants 5 for a hard Trap.
  - USER question Q1 (section 8).

Proposed, not coded (each says why not):
- **M-P3 Surgical's duel tier (ORDER within the shipped one-option narrowing; lossy class, so DEFAULT OFF, with an
  A/B).**
  - The goldfish key (an exposed 4-of, then mana value) already picks Emrakul (MV 15) against Cyclone when it is
    legal. But a milled Emrakul reshuffles before Surgical can target it, unless there is a trigger window (X-M4).
  - Against Dragonstorm, add Dragonstorm and the Bloom / ritual core; against Stompy, Natural Order and Craterhoof.
    Those are the combo-kill names.
  - The narrowing to ONE target stays as shipped (a tested one-option provider prune). Only the ranking changes, and
    it waits on X-M1 (real graveyard targets). Before that the targets are fiction, so a better ranking buys
    nothing.
- **M-P4 Hedron Crab: no self-target prune.** Self-mill is NOT dominated in a duel:
  - against Cyclone (avoid an Emrakul reshuffle);
  - against MBurn (starve Lavamancer);
  - against Delver (starve Gearhulk / Sanctuary).
  Leave the 16 searched policies as they are.
- **M-P5 Hold-up ORDER at the end of Mill's main phase** (cast Glimpse vs hold UU for Counterspell). This is the
  hold-vs-deploy machinery's job (W3-HOLD, `duel-hold-vs-deploy.md`), not a provider rule. The search already sees
  both lines. Reviewer check R-3 below.
- **M-P6 Archive Trap's free variant ORDER first.** Not needed: the free cast is a separate action (`archive_trap_zero`
  pin), and the end-step menu offers only the free one when it exists (a sound dominance, coded in M-C2).

## 4. What is coded (branch `wip/idea-s2-mill`)

Every behaviour has an `EnvOn` flag and unit tests in `test/unit/test_duel_stage2_mill.cpp` (`-tc='S2-MILL*'`, 7
cases; added to `CMakeLists.txt`).

| Item | Flag (default) | Class | Files / functions |
|---|---|---|---|
| **M-C1** a mill of a REAL library fires the milled cards' graveyard triggers: Emrakul / Gyre shuffle the graveyard in, and Worldspine Wurm (Progenitus, Purity, Nexus) goes into the library. One mill is one event, so the cards move together and then the triggers resolve. The trigger order is a sound identity fold (every order ends with the same library). | `MTG_DUEL_MILL_GY_TRIGGERS` (ON) | rules fix | new `src/duel/DuelMill.h` (`duel::MillRealLibrary`); `DuelChannel.cpp` Apply `MsgKind::Mill` |
| **M-C2** Archive Trap at the active side's END STEP: free when that side searched this turn, otherwise the printed cost (the paid option is dropped when free: a sound dominance). It mills X's REAL library (with M-C1), and X's counters may answer it. The window rule follows the W3-X draw / mill precedent: a non-lethal mill waits for the end step, and a human gets every window. The WP8 next-turn fold is retired under the same flag. Plumbing: `MenuCtx::active_searched`, `RespCtx::x_search_base` (X's `search_count` at the pre-turn read), set in both routes (in-process `Y.resp.Reset()`; split `XInfo::search_count`, carried on the `view` request as `x_search`). | `MTG_DUEL_EOT_ARCHIVE_TRAP` (ON) | missing legal line + rules fix | `DuelResponse.h`; `DuelRunner.cpp` RespCtx, BuildWindowMenu, the pre-turn read, `pv.searched`; `DuelSplit.inc` XInfo / InfoOf / Brief / ServeYOp; `OpponentResponses.cpp` OwnActionOptions (b2), OwnActionWindows |
| **M-C3** a cycle trigger that mills the other side (Fractured Sanity) mills X's REAL library when cycled on X's turn. | `MTG_DUEL_CYCLE_MILL_CROSS` (ON) | rules fix | `OpponentResponses.cpp` OwnActionOptions (a) |
| **M-C4** Fatal Push and Drown's destroy mode in the off-turn removal windows (the W1-3 family; `MillRemovalTargetLegal` / `ResolveCreatureRemovalAt` already carry both). Drown's cap reads X's real graveyard. An off-turn Push is held to its base cap (`OffTurnRemovalLegal`: the state's revolt flag is X's, not the caster's). | `MTG_DUEL_OFFTURN_PUSH_DROWN` (ON) | missing legal line | `OffTurnResponses.inc` SpellOptions, OffTurnWindows |
| **M-C5** `LandDropPunisher("Archive Trap")`: Unknown only while a fetch (a land that searches) is in hand, None otherwise (the USER's "are we fetching"). Read only under the DEFAULT-OFF early-land prune. | `MTG_DUEL_TRAP_PUNISH_FETCH` (ON) | refines a default-off prune | `DuelBase.h` `duelland::ArchiveTrapPunish` |
| **M-P1** MillDuel fetch list = generic in a duel | `MTG_DUEL_MILL_FETCH_WIDE` (ON) | widen-only | `MillDuel.{h,cpp}` |
| **M-P2** Mill's early-land thresholds {2, 4} | `MTG_DUEL_MILL_LAND_THRESHOLDS` (ON; inert while `MTG_DUEL_EARLY_LAND` is off) | USER-owned values, Q1 | `MillDuel.{h,cpp}` |

**Who moves (for the parent's identity checks):**
- Goldfish / control: none of these paths run. `MillRealLibrary` is called only from duel code. The early-land hook
  is duel-only, and `OpponentIsDuelSide` gates M-P1.
- Duels of the current 5: byte-identical except where a card in the two lists reaches a changed path:
  - M-C1 fires only when a MILL message crosses (no current-5 deck mills the other side);
  - M-C2 / M-C3 / M-C4 need Archive Trap, a cycle-mill card, Fatal Push or Drown in the responder's hand;
  - the `pv.searched` retirement sets a bit that only Archive Trap reads.
  So the 10 current pairings should be byte-identical. That is the identity check to run.
- Mill's EE-gauntlet duels move (all five items). Any control deck holding Fatal Push or Drown moves too; none does
  (`grep destroy_target_creature_max_mv` finds Fatal Push only).

**Stated deviations left in the code:**
1. `search_count` counts reshuffles that are not searches: Ponder's "may shuffle", Emrakul's / Wurm's reshuffle (M-C1
   adds these), Green Sun's Zenith's self-shuffle. So a second Archive Trap after one milled an Emrakul reads as free
   (X-M2).
2. The pre-turn read comes before the active side's end-of-turn fetch cracks, so a fetch cracked at the end of MILL's
   turn is credited to the opponent's coming turn: Trap is free at its end step instead of Mill's. That is one step
   late, in the direction of the old fold. Both routes agree.
3. A hold forecast's menu (`DuelHold.cpp`) does not know the search state: full cost only.
4. Mill's own state keeps the raw mill of the projection (no trigger), so Mill's search does not foresee an Eldrazi
   reshuffle.

## 5. Syntax check

`g++ -fsyntax-only` through `scripts/box_lane.sh --slots 1 --cap-gb 4`, with the ctl-int13k Release
compile_commands, over: `test/unit/test_duel_stage2_mill.cpp`, `src/ai/duel/MillDuel.cpp`, `src/duel/DuelChannel.cpp`,
`src/ai/duel/OpponentResponses.cpp` (which includes OffTurnResponses.inc / OwnInstantWindow.inc), and
`src/duel/DuelRunner.cpp` (which includes DuelSplit.inc). Script: `build/scratch/idea-s2-mill/syntax.py`.
- Run 1 (`build/scratch/idea-s2-mill/syntax1.out`): MillDuel.cpp, DuelChannel.cpp, OpponentResponses.cpp (with its .inc
  files) **clean**. Two errors, fixed in `cbdabb767f`: the test helper `Library(...)` clashed with the `Library` class
  (renamed `FillLibrary`), and `DuelSplit.inc` LocalPeer::Brief names its XInfo parameter `X` (it was written `x`).
- Run 2 (`build/scratch/idea-s2-mill/syntax2.out`): the test file and DuelRunner.cpp re-checked after the fix. It was
  still queued in the lane when this doc was last committed. Read the file's `EXIT` line before integrating.

Anonymous-namespace scan (by hand):
- `OpponentIsDuelSide` (MillDuel.cpp) is used only in that TU.
- `OffTurnRemovalLegal` lives in `namespace offturn` inside the .inc, which only OpponentResponses.cpp includes.
- The three flag readers are declared in `OpponentResponses.h` (namespace opresp) and defined outside the anonymous
  namespace.
- `duel::MillRealLibrary` and `duelland::ArchiveTrapPunish` are header-inline.

## 6. What remains, in order

1. **X-M1 the opponent's graveyard in Mill's state (cross-deck: the W3-ZN zone wire owner).** Add
   `surgical_extraction`, `modal_counter_or_destroy_by_controller_graveyard` and `draw_if_any_graveyard_at_least` to
   `ZoneReadsOf` (`DuelZoneWire.cpp:89`).
   - Then `Project` / `FillZoneView` carry the real graveyard into Mill's state.
   - `Diff` / `DiffZones` must cross a Surgical exile of a real graveyard card.
   - The owner's exile-name handler (`DuelChannel.cpp:2118`) must search the graveyard too and shuffle.
   - `Diff`'s milled-then-exiled count (`:1498-1513`) needs fixing.
   - Fixes Drown's destroy cap on Mill's turn, Visions' count and Surgical's targets. Closes R2-24.
   - The file's own comment says adding readers moves existing duels. Here only Mill's duels move.
2. **X-M6 Drown's counter count on Mill's own turn.** When Mill answers a response, `AnswerOptions`
   (`OpponentResponses.cpp:2517`) and `ExchangeMenu` (`:5473`) read the responder's paid state, which lacks this turn's
   mills. Add the count of X's `players[1].graveyard` cards milled this turn (or read X's view once X-M1 lands).
3. **X-M3 the forecast's mill count (cross-deck: the forecast owner).**
   - Add `ForecastTurn::opp_mill` (cards the forecast's engine milled from our library that turn). Apply it in
     `LookaheadOpponentCombatImpl` as a mill of our rollout library, so the opponent's rollouts see the clock and
     `DECKED_IS_DEATH` / the death-turn key engage.
   - Beyond the forecast horizon, the dr-horizon fix shape A projection would need a mills-per-turn term.
   - A leaf library term is a valuation, so it is USER-owned. Not proposed until the forecast count lands and its
     games are reviewed.
4. **X-M4 Surgical in response to a graveyard trigger** (`TriggerResponses.inc`: `TriggerWindowKinds` returns 0 for
   every deck today). The important case is the Emrakul / Gyre reshuffle trigger (exile the other Eldrazi). It needs
   M-C1's trigger to be a stack object in the window, which today it is not (it resolves inside Apply).
5. **X-M5 off-turn crab landfall.** A fetch Mill cracks on the opponent's turn (`EndOfTurnFetchCracks` runs in Mill's
   state before Mill's Project, `DuelRunner.cpp:8334` vs `:8425`; `FetchResponseMenu` / `FetchPayMenu` crack in Mill's
   own state) mills only Mill's stale copy. Give those cracks a `resolve` that mills X's real library (the M-C3 shape)
   when a crab is out, or diff Mill's state after its off-turn actions.
6. **X-M2 a true "searched" counter.** A per-player count of real library searches (the search paths only, not the
   reshuffles), read by M-C2 instead of `search_count`. It needs a GameState byte (sizeof static_assert,
   `Dominance.h:853`) or a Player field. This is for the owner of the GameState layout.
7. **X-M7 decking timing.** Lose at the next draw instead of at once (`DuelRunner.cpp:8793`), so the decked side keeps
   its instant-speed outs in Mill's end step. Low value except MBurn's Fireblast.
8. **X-M8** credit a search made during MILL's own turn (a fetch cracked in response) to that turn's Trap.
9. **X-M10** Oboro end-step bounce (own-state only, trivial). **X-M11** Tasha's order within a turn (Diff in
   resolution order).

**Cross-deck owners:**
- X-M1: the W3-ZN zone wire.
- X-M2: the GameState layout.
- X-M3: the duel forecast (the same route as the hold-vs-deploy / opponent-counter modelling, G9).
- X-M4: the trigger windows (shared with Sublime Epiphany, Delver X-11).
- X-M7: the duel driver.

This branch coded M-C1..M-C5, M-P1 and M-P2 only.

## 7. Review prep: per pairing, what to check in the first games

Generic for every Mill game:
- No `unsupported:` line and no abort.
- `[duel-resp]` shows `Archive Trap ... -> mill 13` only at end steps.
- `... (free: they searched)` only after a real search that turn.
- The opponent's library count in Mill's view matches its real count at each of Mill's turn starts.
- A deck-out ends the game at the right side's loss.

| Pairing | Reviewer checklist (first games) | Fixture scenarios for unit tests |
|---|---|---|
| **EE** | (1) Trap free at EE's end step after a fetch / Idyllic / Grove, and never on Mill's next turn. (2) Mill counters Enchanted Evening / Opalescence rather than tapping out for a crab. (3) With EE + Opalescence down, Mill's lands die (0/0) and the game state stays sane. (4) Drown kills an Opalescence creature at EE's attack. | (a) EE cracks Windswept Heath in its main phase; Mill holds Trap and 0 lands, and the end-step menu offers the free Trap. (b) Opalescence + an animated 2-drop attacks; Mill has Drown, EE's graveyard holds 2, and the after-attackers menu lists Drown on it. |
| **Stompy** | (1) After Worldly Tutor, the end-step free Trap mills the tutored top card. (2) Push on Llanowar / Fyndhorn at Stompy's end step or combat. (3) Counterspell on Natural Order. (4) A milled Worldspine Wurm goes back into the library (the library count rises by one). | (a) Worldly Tutor resolves with Craterhoof on top, then the Trap's resolve mills it. (b) A Glimpse crossing mills a Worldspine Wurm: the owner's graveyard lacks it and the library holds it (M-C1, done as a MillRealLibrary test). |
| **Merfolk** | (1) Crabs never block an islandwalker. (2) Hexcatcher's tax on Mill's spells is paid or countered correctly. (3) Seas on Watery Grave: Mill stops offering Push / Drown without black. (4) Drown / Push on Image or Mistbinder at attackers. | (a) Seas on Mill's only black source, with Push in hand: no Push option. (b) Lord of Atlantis attacks; Mill has Islands and crabs: the crabs are not legal blockers. |
| **Cyclone** | (1) A milled Emrakul reshuffles the graveyard in the real game; Mill's next turn sees the bigger library. (2) Mill prefers Tasha's to a mill spell while Emrakuls remain (judgement, not a rule). (3) Trap free after a Tarn / Landscape / LTP, and NOTE when it is free only from a Ponder shuffle (X-M2). (4) Remand vs Trap returns Trap to hand (Counter::Hand). (5) Cyclone does not over-draw itself out. (6) Ulamog's attack exiles 20 of Mill's library. | (a) MillRealLibrary with Emrakul 2nd from top and 5 graveyard cards: graveyard empty, library full (done). (b) Cyclone's library at 3 with Brainstorm in hand: its search ranks a Brainstorm that decks it as a death. |
| **MBurn** | (1) Fetches take the basic first (M-P1 plus the basics rule). (2) Mill pays Surgical with B when life is low. (3) Lavamancer's shots after a Glimpse: Mill's play should account for them (judgement). (4) Counterspell on Fireblast / Chandra. (5) A game Mill wins by decking while MBurn held lethal burn is X-M7. | (a) Mill cracks Polluted Delta vs MBurn with Island and Watery Grave in library: the candidate list holds Island and orders it first. (b) Drown's counter cap vs Lightning Bolt with MBurn's graveyard at 0 (illegal) and at 1 (legal). |
| **Delver** | (1) Counter wars resolve at the right depth (Counterspell vs Counterspell vs Dismiss). (2) Gearhulk flashes back a milled Counterspell. (3) Sublime Epiphany vs a crab trigger (P, X-11). (4) Trap always hard cast (no searches): if one reads free, that is a bug. | (a) Mill casts Glimpse; Delver answers with Counterspell; Mill's Drown counter-answer reads Delver's graveyard count including this turn's mills (X-M6 once fixed). (b) A Gearhulk ETB with Counterspell in Delver's graveyard after a Mill mill: the flashback is offered. |
| **8 Rack** | (1) Discard picks against Mill's hand (hidden hand, H5). (2) Rack / Affliction damage: Mill keeps 2+ cards when it can. (3) Push / Drown on Pack Rat or an animated Mutavault at instant speed. (4) 8 Rack's dredge choice with a short library (it must not dredge itself out). (5) Trap hard cast only. | (a) Mutavault animated and attacking; Mill has Push: the option is listed (MV 0). (b) 8 Rack at 2 cards in library with Dakmor Salvage in its graveyard: the draw replacement is declined. |
| **Dragonstorm** | (1) Mill counters a ritual or Lotus Bloom's cast, not the Dragonstorm (copies). (2) After Dragonstorm resolves, if Mill survives, the free Trap is offered at the end step. (3) Drown's counter cap counts the rituals in the graveyard. (4) Scourge's ETB damage on crabs. | (a) Dragonstorm's storm copies resolve a search: the end-step menu has the free Trap. (b) Drown vs Seething Song with 4 rituals in the graveyard: legal. |
| **White Knights** | (1) Push / Drown on a Knight under Knight Exemplar does nothing, and the search should not waste it. (2) Bodyguard's sacrifice in response (White Knights W1). (3) Swords / UA on crabs. (4) Trap hard cast only. | (a) Knight Exemplar plus Worthy Knight; Mill's Drown destroy resolves and the Knight stays. (b) UA (X=0) on a crab puts it on top, and the next Trap mills it. |

## 8. Questions for the USER

Each question has the default I took.

- **Q1 (USER-owned values, data not needed to ask): Mill's early-land thresholds under the early-land prune.**
  - I set **{always 2, ideal 4}**: make the drop below 2 lands; below 4, make it unless a land-drop punisher is live;
    hold freely at 4+.
  - Why: 21 lands, a 1-3 curve, UU + UB wanted up on the opponent's turn, and 5 for a hard Archive Trap.
  - Inert while `MTG_DUEL_EARLY_LAND` is off (its default).
  - Default taken: {2, 4}. `MTG_DUEL_MILL_LAND_THRESHOLDS=0` gives the generic {2, 3}.
- **Q2 (your intent): Archive Trap's punisher logic.** Your note reads *"Archive Trap: are we fetching, have we
  fetched before"*.
  - I encoded "are we fetching": the verdict is Unknown (search) only while a land that searches is in hand, and
    None (the drop is forced as against any other deck) otherwise.
  - "Have we fetched before" could mean (a) earlier this turn: the Trap is already free, so this drop adds nothing;
    or (b) earlier in the game: the opponent knows we run fetches.
  - Our own searches this turn are not tracked on our state, so (a) is not encoded.
  - Default taken: "are we fetching" only.
  - Strictly, a land drop never triggers the Trap (only the CRACK does, and the crack stays searched). So a plain
    None for Archive Trap is also defensible. Tell me if you prefer that.
