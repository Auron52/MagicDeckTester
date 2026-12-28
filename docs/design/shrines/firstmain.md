# Shrines, area B: first-main cards (design for the integrator)

Cards: Sanctum of Fruitful Harvest (H), Calm Waters (C), Stone Fangs (F). Sanctum of All = A. X = Shrines we control.
Paths: SE = src/core/SpellEffects.h, GE = src/core/GameEngine.cpp, TS = src/ai/TurnSolver.cpp, MP = src/ai/ManaPayment.cpp,
DP = src/ai/DecisionProviders.cpp. Everything here is from reading the code; nothing was built or run.
Items marked CHECK are inferences the integrator must confirm.

## 0. Design in one page

One shared function, `PerformFirstMainShrines(GameState&)` in SE, next to `PerformKlothysFirstMain` (SE:35794). Both worlds call it:

```
if (!state.deck_has_first_main_shrines) return;
if (state.m1start_hand_turn == state.TurnSeq()) return;        // main 1 already began this turn (section 1)
nF, nC, nH = ShrineTriggerCopies(...) for each of F, C, H on the battlefield NOW (0 if absent)   # trigger time
repeat nF:  opponent loses ShrineCount * OpponentHeads(); we gain ShrineCount;  if OpponentHasLost: return
repeat nC:  searched: decline, or draw ShrineCount and discard one card; if player_lost_on_draw: return
repeat nH:  put one "Shrine Mana (ShrineCount)" source on the battlefield                        # section 2
```

- Order F, C, H is fixed and sound (section 4).
- H's colour is **never** a search branch: the mana is a one-shot payment source and the existing payer picks the colour.
- C's answer is searched on the turn-crossing fan (`BoundaryFan`), where Klothys, Herald's Horn and Manabond already are.
- Shared helpers from `upkeep.md` section 6: `ShrineCount(state, controller)` (live) and
  `ShrineTriggerCopies(state, controller, source_number)`. I need nothing else from the doubling side. Call the second one
  once, as main 1 begins, for all three sources before any of them resolves.

## 1. The trigger point exists in both worlds

| World | Site | Today |
|---|---|---|
| Executor | `GameEngine::BeginMainPhase` GE:1602, triggers at GE:1618-1619 | `ApplyRadMill`, then `PerformKlothysFirstMain` |
| Rollout / search | `SimulateAfterUpkeepPriority`, TS:99475-99476 | the same two calls, after the draw and the Saga step |

The search root is the main phase, so the trigger has already resolved at the root. Inside the search it resolves in the
crossing from the previous turn. Add the call directly after `PerformKlothysFirstMain` at both sites.

**Three edits around those calls:**
1. **Stamp order (would desync).** The executor calls `StampMain1Hand` at GE:1613, BEFORE the triggers. The rollout calls
   it at TS:99478, AFTER them. No current trigger changes the hand, but C does: its drawn lands would count as "newly
   arrived" for the main-2 land drop in the executor only. Move GE:1613 below the triggers.
   It can only move a deck where the rad mill changes a playable top card, and there it fixes the same mismatch.
2. **Loss and win checks.** In the rollout, after the call: `if (state.player_lost_on_draw) { return false; }`, before
   `MergeStagedToHandEnd`. In `GameEngine::MainPhase`, after `BeginMainPhase` and the logger's `StartPhase`: return if
   `state.player_lost_on_draw` or `OpponentHasLost(state)`, so the AI does not take a main phase in a finished game.
   `RunTurnFrom` already checks for the win after main 1. The rollout's loop head handles a dead opponent
   (comment above TS:99330). CHECK that the direct crossing callers (TS:137000, 144659, 145774, 145916, 153181, 155879,
   156101, 159058, 159390, 159485, 159762) all reach such a check: Honden of Infinite Rage needs the same.
3. **Pins.** Clear this area's pin at the end of the function in both worlds, as `scripted_boundary_klothys` is at SE:35874.

**Mid-turn roots: no double fire.**

| Root | Path | Result |
|---|---|---|
| Search from the current main, breakpoint re-solves, viewer search-from-here | works on the state after `BeginMainPhase` | cannot refire |
| `ValueHumanResolutionSample` (AIEngine.cpp:2605) | `ResumeAt::Main1` -> `MainPhase` -> `BeginMainPhase` on a state already in main 1 | **would refire**; it refires Klothys and the rad mill today |
| Scenario `"resume_at": "main1"` (main.cpp:12208, 13095) | same path, `m1start_hand_turn` is still -1 | fires once, as main 1 begins: wanted |
| `"resume_at": "main2"` | `is_pre_combat` false | does not fire |

The guard is the existing stamp: `m1start_hand_turn == TurnSeq()` (GameState.h:1632, 2583) means main 1 has begun this
turn. It needs edit 1 (stamp after the triggers) and no new state. Moving Klothys and the rad mill behind the same guard is a
separate fix that changes only viewer samples. Report it, do not bundle it.

A fixture that wants a frame in the middle of main 1 after the triggers needs an opt-out. Add an optional scenario key
`"first_main_done": true` that stamps the state.

**Deck stamp**: `deck_has_first_main_shrines` in `GoldFishRunner::StampDeckTraits` (beside GoldFishRunner.cpp:2143, main and
sideboard). Scenarios and the viewer already call it (main.cpp:12117, 13479).

## 2. Fruitful Harvest: X mana of one colour

### What the engine does today

| Shape | How the colour is chosen | Fit |
|---|---|---|
| Lotus Bloom, Apex of Power | one plan per colour (`ChosenFloatColorCandidates` TS:42584), or the demand fold `SacFloatColorFor` TS:42840 | branches on mana, or picks greedily |
| Klothys' {R}/{G} | a rank on the crossing fan | branches on mana: do not copy for X mana |
| `ManaPool::wild` | each unit pays any colour | **unsound**: X wild pays {W}{U}{B} |
| Treasure | a payment source (`MTG_TREASURE_PAY_SOURCE`) | right idea, one unit only |
| **Lotus Vale, Lotus Field, Somberwald Sage** | `produces_one_color` + `produces_amount`: a payment source of N units sharing one colour | **exactly this shape** |

So the same-colour constraint is already in the solver. `IsSingleColorBurstSource` SE:40838. `ColorFeasibility` keeps
such sources as groups (`burst_mask`, `burst_amt`, ManaPayment.h:770-779) and tries every colour per group (MP:9847-9868), exactly.
The greedy payer and the backtracker both skip the one-of-each bundle rule for them (MP:861, SpellEffects.cpp:4334, 6396).
`kMaxBurst` is 6 groups; past that the credit is permissive. We make at most two.

### Recommended: a one-shot source object per trigger

Each resolved trigger pushes one typeless permanent, "Shrine Mana (N)", N = X at resolution. Its definition is that of a rock:

```
types [], template custom, params { mana_rock: true, produces: [W,U,B,R,G], produces_amount: N,
                                    produces_one_color: true, phase_mana_source: true }
```

- **No payer edits are expected.** The yield is a fixed number per definition, so every site reads it like Lotus Vale on a rock.
  Non-land rocks with N > 1 exist (Sol Ring), and so do one-colour groups with N > 1 (Lotus Vale). The combination of the two is new: CHECK with the unit tests.
- **Sound.** The rules choose the colour on resolution; we choose it at the first tap. The search is clairvoyant, so a
  colour fixed at resolution with the same knowledge reaches the same plans, and one tap commits all N units to one colour.
- **Doubling**: two triggers make two objects, two independent colours. Correct without extra code.
- **Surplus**: the tap floats all N units in the chosen colour. They stay in `floating_mana` until the phase ends.
- **Definitions**: synthesise N = 1..24 in the loader, beside "Opponent Placeholder Spell" (CardDatabase.cpp:1225-1247),
  before `RebuildInternedIndex`. X cannot pass 10 with this list (ten different legendary Shrines). If X has no definition, abort. Never clamp.
  Keep them out of `AllNames`-based deck and coverage listings.
- **Creation**: copy `CreateTreasureTokens` (SE:39445): `next_token_number++`, `is_token = true`, direct `push_back`. No type,
  so the enchantment, land, creature, artifact and Shrine counts do not see it (Serra's Sanctum, Sphere of Safety). Fire no enter watchers.
- **Expiry**: erase every `phase_mana_source` permanent, tapped or not, in `CrossManaBoundary` (SE:37188), **before** the
  retention early return, gated on the deck stamp. Every phase exit reaches it: combat (GE:1764, TS:98265), main 2 (GE:1604).
  Those two combat calls sit behind `FloatLeftoverManaEnabled()`. With `MTG_NO_FLOAT_LEFTOVER` set, call the eraser anyway.
  Nothing may hold a battlefield index across the boundary. CHECK the callers inside the upkeep loops; none has a live object then.
- **Tap order**: the definition falls in the ladder's rainbow rung, like Lotus Vale. In this deck it should pay before Vivid Creek and
  Vivid Meadow spend a charge counter. Do that in the Shrines provider's `ManaSourceRank`. It is an order, never a refusal.
- **State keys**: the object is an ordinary permanent, so the sim, breakpoint and dominance keys already contain it.
- **Hand-side hazards: none.** It is never in a hand or library, so keep models, rock-ramp enumeration and land counts of cards do not see it.

### Rejected
- `mana_rock` on the Sanctum itself: every hand-side reader of `mana_rock` (KeepModel.cpp:206 and 465, DP:10963, MP:11568 ...) would treat a
  three-mana enchantment as a rock, and one permanent cannot hold two colour groups.
- `storage_land` with counters: the yield would fit, but about 40 sites give it the opposite policy (hold it, tap it last, charge
  it at end of turn: MP:14732, TS:81150, GE:2397, DP:11630).
- A new group field in `ManaPool`: correct, but every payer, the backtracker, the mana oracle and all keys would need it.

### Risk to watch
Completeness now rests on the payer. When a cheap spell is paid first, the group's colour is locked by that payment, and a
later cast in the same plan may miss its colour. The whole-turn prepay solves the main casts together, and Lotus Vale
relies on the same code. But this deck will meet it far more often and with larger N. Run `MTG_MANA_ORACLE` on this deck
early. A miss is a payer defect to fix there, never a reason to add colour branches.

## 3. Calm Waters: may draw X, then discard

### Mechanism
Use the crossing-land shape (Maze's End I3): an odometer of ordinals in event order, with widths learned during each crossing.
Template: `TakeCrossingLandRank` SE:65438, the `cl_` digit in `BoundaryFan` (TS:142199 on), `ChooseRealCrossingLands` TS:143455.
Breakpoints do not fit, because no plan is open. A main-phase plan axis does not fit, because the plan search must start after the discard.

Each copy of the trigger is one ordinal:

```
menu = { discard each DISTINCT card name in the hand after the draw } + { decline }
```

The draw happens before the menu is built, so the menu contains the new cards. Decline must leave the library untouched: compute
the menu from the hand plus the top X library cards, take the rank, then either do nothing or draw and discard.
The normal plan search of the new main runs afterwards on the resulting hand, with its idle pass unchanged.

- Draw through `AttemptDrawIntoHand` with the bookkeeping of `UpkeepDrawLoseLifeResolve` (SE:35626). Split its draw loop out
  and share it. An empty library sets `player_lost_on_draw`.
- Discard through `DiscardCardFromHand` (SE:908), cause = the card name. Skip staged cards.
- X >= 1 whenever C is on the battlefield. If C has left before resolution, X is still the current count.

### Do NOT put this on the Horn digit
`upkeep.md` puts A's put on `scripted_upkeep_horn`, one flat mixed-radix number whose width is the LARGEST product seen
(TS:143046). C on that digit would be wasteful: say A can take ten things and only the pick "Calm Waters" opens a ten-way
discard. The true tree has 9 + 10 = 19 leaves; the flat digit walks 10 x 10 = 100 crossings, 81 of them repeats. Also, the
Horn pin expires at the end of the upkeep.

**Recommendation: one shared `shrine_` odometer digit for both areas.**
- Ordinals in event order: per upkeep step, the Infinite Rage targets, then A's put; then C's copies at the first main.
- Pin: `scripted_shrine_crossing`, int64, 6 bits per ordinal, 10 ordinals. The menu is at most 33 names plus decline, so 6 bits are enough.
- A width-1 ordinal consumes nothing. More than 63 options or an 11th ordinal: abort in tests, count it in the census, never clamp silently.

### When the digit is live
`ShrineCrossingUncoveredPending(state)`: same scope tests as `CrossingLandUncoveredPending` (TS:141851-141854), and we control C, **or A**. A can
put C onto the battlefield in the upkeep of the same crossing, so testing only for C would leave that discard unpinned inside the window.

### Sites to wire (copy each `crossing_land` twin)

| What | Where |
|---|---|
| Plan field | TurnSolver.h:2019 |
| Line-tail field | TurnSolver.h:5204, TS:145965 |
| Executor node declaration | TurnSolver.h:3641 |
| Plan hashes, equality, diff, text | TS:1821, 36280, 36774, 36861, 37932, 71495, 126351, 126594, 126900, 130576, 132868, 156040 |
| `Plan` size pin | TS:126249 |
| Fan: constructor, `Copies`, `NextImpl`, `Stamp`, pin, `Record`, `RecordOnState`, `Cross`, `CanFoldUpkeepOffer` list | TS:142199-143060 |
| Rollout host | TS:156428-156511 (`BoundaryChoice`, `RecordBoundaryChoice`, `BoundaryChooseByRollout`) |
| Group-wave host (fans only crossing lands today) | TS:156530-156546: open it for this digit too |
| Pin onto state | TS:170716 |
| State keys | Dominance.h:1308, TS:130021, 138069, DP:58225 |
| `GameState` size pin (2016) | Dominance.h:769 |
| Expiry | GE:452 and TS:99193 for the previous pin; the end of our function for this one |
| Executor consistency checks | AIEngine.cpp:832, 907 |
| Executor node call | `DecideCrossingFetch`, AIEngine.cpp:3970: add `ChooseRealCrossingShrines` before the lands node, which must stay last |
| Second-main skips | `SecondMainUnproductive` TS:8550 and TS:144630-144634 (found by the upkeep research): add our predicate |

Copy the census of TS:142030 as well: unpinned decisions in a searched frame must read 0.

### Default beyond the horizon (rank 0)
Draw, and discard the first card of the provider's `CleanupDiscardShedOrder` (DecisionProvider.h:1004). Decline is rank 0 only when the
library holds no more than X cards. `CleanupDiscardCandidates` alone is not enough for the menu: some providers return one card. Append every other distinct name.

### Is decline needed?
Yes. Drawing from an empty library loses the game, and at X = 1 the trigger is a plain loot, which can cost a card we wanted.
For larger X it is almost never right, but I found no proof that drawing dominates. Keep it as the last rank. A provider may
drop it when X >= 2 and the library is well stocked: a tested heuristic, default off until measured.

## 4. Order of the triggers: F, then C, then H, fixed

All are ours and trigger together, so we choose the order (CR 603.3b). X is the same for all: none of them adds or removes a Shrine.
1. **F first.** It reads and writes only life totals. If it kills, the game ends before C can deck us. In any other case its place has no effect.
2. **C before H.** With the colour deferred to payment the two orders are equal; C first also matches the rules without that deferral.
3. **All copies of F, then all copies of C.** The copies are separate triggers: the second C draws after the first discard.
   Both copies' choices are searched as two ordinals.

No search of the order, and no order prompt. This holds for this list. It would not hold beside Klothys, which exiles a
graveyard card that C might just have discarded. No deck has both; state it in the comment.

A Shrine that enters during the main phase does not trigger this turn, because the function runs only as the main begins. One that A
puts onto the battlefield in the upkeep does trigger. It counts toward X at once, and toward "six or more" if it is there as main 1 begins.

## 5. Second main

Nothing here needs one. H's mana ends with main 1, F and C act before any plan, and no Shrine makes a resource in combat. The cards add no
entry to `GoldFishRunner::DeckUsesSecondMain` (GoldFishRunner.cpp:59). Expect it to return false for the deck; confirm once area C's cards exist.
"First main phase" also means that main 2 never triggers them.

## 6. Two-Headed Giant

F: each opposing head loses X from the shared team total, so the team loses 2X, and **we gain X, not 2X**. Do not call `DrainEachOpponent` (SE:9045): it
gains the total lost, which is the wording of Exsanguinate and extort. Write the loss as `X * gamesetup::OpponentHeads()`,
one `FireOppLifeLossWatchers` per head, set `opponent_lost_life_this_turn`, then `GainLife(state, me, X)`. It is life loss, not
damage: no damage events. C and H are unchanged.

## 7. Search cost and sound folds

Without C or A in play the digit is off, and H and F add no branch at all. With C, each crossing fans over about the number of
distinct names in hand plus one: roughly 6 to 12, and it multiplies with A's put when both are out.

**Sound folds, default on:**
1. Discards by card name: identical cards are one option.
2. Doubled C, two discards that were both available at the first discard: keep one order. The draws are the same.
3. Doubled C, decline then accept equals accept then decline (same draw, same discard): after a first decline, only decline is offered.
4. Identical states after the crossing are already caught by the transposition and end-of-turn keys.

**Provider prunes (heuristic: the USER approves the buckets).** Proposed shed order:
a second copy of a Shrine we already control (kept while Shattered Heights is out: it can pay that cost), then a land once the
hand and board cover all five colours and enough mana, then extra Auras for lands, then the rest by cost. Until approved, use the order only and search every name.

No width cap. If a budget binds, charge crossings in budget units (inert at budget 0). Never skip an option.

## 8. cards.json and CardParams

| Field (CardDatabase.h beside `klothys_first_main` :6189, parsed at CardDatabase.cpp:3587) | Type | Card |
|---|---|---|
| `first_main_shrine_mana` | bool | H |
| `first_main_shrine_loot` | bool | C |
| `first_main_shrine_drain` | bool | F |
| `phase_mana_source` | bool | the synthetic "Shrine Mana (N)" only |

```json
{"name":"Sanctum of Fruitful Harvest","mana_cost":"{2}{G}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your first main phase, add X mana of any one color, where X is the number of Shrines you control.","parameters":{"first_main_shrine_mana":true}}
{"name":"Sanctum of Calm Waters","mana_cost":"{3}{U}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your first main phase, you may draw X cards, where X is the number of Shrines you control. If you do, discard a card.","parameters":{"first_main_shrine_loot":true}}
{"name":"Sanctum of Stone Fangs","mana_cost":"{1}{B}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your first main phase, each opponent loses X life and you gain X life, where X is the number of Shrines you control.","parameters":{"first_main_shrine_drain":true}}
```

**PROVISIONAL (the user signs off):**

| Clause | Treatment | Reason |
|---|---|---|
| H: colour chosen on resolution | chosen when the mana is first spent | same reachable plans for a clairvoyant search. A human who draws mid-main before spending gets information the rules would not give |
| Order of the first-main triggers | fixed, no prompt | section 4 |
| F: "you gain X life" | modelled in full | almost inert: the opponent does not attack; it only offsets our own life payments |

Nothing on these three cards is left out.

## 9. Viewer decisions

| Decision | Surface | Notes |
|---|---|---|
| C: draw or not | `g_play_dig_chooser` yes/no, source "Sanctum of Calm Waters (draw X cards?)" | asked for each copy, X in the text; no new cards shown before the answer. Prompt wording: `digPrompt` in tools/play/linebuild.js |
| C: which card to discard | `g_play_discard_chooser` with `NonCleanupDiscardContext` = card name and `NonCleanupDiscardIsEffect` = true (pattern SE:28350) | full hand after the draw |
| H: colour | the mana object is a tappable source with five faces (`ManaTapOfferFor`, MP:19695 on) | no prompt. CHECK that the page shows a typeless permanent; label it "N mana of one colour, until end of main phase" |
| F | event only | no choice |

Log all of them, and "triggers an additional time", with `EmitPlayEvent`. In `scripts/audit_viewer_decisions.py` (table at :125, extra rule at :2905)
map `first_main_shrine_loot` to the dig and discard types, and classify the other new fields as having no prompt.
The choosers are null in every search scope, so automatic play is unaffected.

## 10. Tests

New file `test/unit/test_shrines_firstmain.cpp`, in the style of test_gods_timing.cpp. "Filler" = other Shrines with no first-main trigger.

| # | Board | Expected |
|---|---|---|
| 1 | F + 2 filler, opponent 20, we 20 | 17 / 23 |
| 2 | F alone | 19 / 21 |
| 3 | F + 5 filler including A (six Shrines) | two triggers of 6: 8 / 32 |
| 4 | F + 4 filler including A (five Shrines) | one trigger of 5: 15 / 25 |
| 5 | test 1 with two opposing heads, team at 30 | 24, we gain 3, not 6 |
| 6 | F + C, opponent at 2, library empty | the opponent has lost; no draw is attempted |
| 7 | C + 2 filler, 2 cards in hand, pin = discard a named card | 3 drawn, 4 in hand, that card in the graveyard, `cards_drawn_this_turn` +3 |
| 8 | test 7, pin = decline | hand, library and graveyard unchanged |
| 9 | C alone, library empty, unpinned | declines; the game is not lost |
| 10 | C + 2 filler, library of 2, pin = draw | `player_lost_on_draw` |
| 11 | C doubled (six Shrines) | 6 drawn, 1 discarded, 6 drawn, 1 discarded |
| 12 | H + 2 filler | one source of 3; pays {W}{W}{W} and {2}{G}; does **not** pay {W}{U} or {W}{U}{B} |
| 13 | H doubled (six Shrines) | two sources of 6; pays {5}{W} + {5}{U}; does not pay {W}{U}{B} from them alone |
| 14 | H, spend 1 of 3 | 2 units of the same colour are floating |
| 15 | H, then combat begins | object and float are gone, spent or not |
| 16 | H out, count enchantments, lands and Shrines | the object adds nothing to any count |
| 17 | call the function twice in one turn | the second call does nothing |
| 18 | executor `AdvanceToFirstMainForTest` against `SimulateEndAndStartNextTurnForTest`, same board with F, C, H, same pin | same life, hand order, library, sources, main-1 hand stamp |
| 19 | A out, C in the library, C not on the battlefield | the crossing digit is live, and C's ordinal is reached after A takes C |
| 20 | fan over C with hand {Forest, Forest, Island} and X = 1 drawing Swamp | four ranks: Forest, Island, Swamp, decline |

Scenarios (`test/scenarios/`, no budget, depth 3 unless stated):

| Name | Set-up | Expected |
|---|---|---|
| shrines_harvest_one_colour | `resume_at` main1; H + 1 filler, no lands, hand: Stone Fangs {1}{B} | cast this turn off {B}{B} |
| shrines_harvest_not_rainbow | same with 2 filler; hand: a {W}{U} card | not cast |
| shrines_fangs_lethal | F + 2 filler, opponent at 3 | wins next turn as main 1 begins, with no cast |
| shrines_calm_keep_the_payoff | C + 1 filler; the draw brings a lethal enabler that the default shed order would discard | the search keeps it; win turn one earlier than with the default |
| shrines_idle_pass | H + 1 filler, castable card in hand that must be held | the pass is offered and the mana expires |

Also run on the deck: `MTG_MANA_ORACLE`, the crossing census (searched-frame 0, overflow 0), and the fd-diverge and nonconv harnesses.

## 11. For the USER
1. Calm Waters' discard order (section 7): is the proposed order right, and may it later become a prune? Default: order only, every name searched.
2. The viewer lets a person pick Fruitful Harvest's colour when the mana is first spent, not when the trigger resolves. Default: yes.

## 12. For the integrator, about the sibling designs
- Agree on ONE crossing digit for A's put, Infinite Rage's targets and C's choice (section 3). This changes `upkeep.md` sections 0, 4 and 7, which use the Horn digit.
- `ShrineCount` must read the permanent's own card subtypes. The mana object has none, so it is never counted.
- The six-Shrine test for first-main triggers happens as main 1 begins, after every upkeep put.
