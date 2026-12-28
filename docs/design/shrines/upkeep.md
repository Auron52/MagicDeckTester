# Shrines, area A: upkeep cards (design for the integrator)

Honden of Infinite Rage (R), Night's Reach (N), Life's Web (W), Cleansing Fire (C), Paradox Haze, Sanctum of All (A).
Oracle text: `scryfall.json` here. Everything below is from READING the code at 231a54ffc; nothing was built or run.
Line numbers are that commit's. SE = `src/core/SpellEffects.h`, TS = `src/ai/TurnSolver.cpp`, GE = `src/core/GameEngine.cpp`.

## 0. Design in one page

One shared function `PerformUpkeepShrines(GameState&)` in SE, called at the same point in both worlds. It runs the
first upkeep and then every Paradox Haze upkeep:

```
n_steps = 1 + (Hazes we control when the first upkeep begins)
for step in 0..n_steps-1:
    trig = snapshot of Shrine upkeep triggers on the battlefield NOW, in battlefield order:
           {kind, source number, copies = ShrineTriggerCopies(state, me, source)}     # CR 603.2/603.3
    pin the ping targets of each R copy (one decision per copy, legal set = board NOW)
    resolve A's put (searched, section 4)            # A FIRST: section 5
    resolve R, N, W, C; each reads ShrineCount LIVE at resolution, once per copy
    if OpponentHasLost / we lost: return
```

- The A choice and the R targets ride the existing **Herald's Horn BoundaryFan digit** (`scripted_upkeep_horn`, int64,
  mixed radix), exactly as Forgotten Ancient's upkeep move already does. No new GameState / Plan field is needed.
- Beyond the horizon and at d0 the provider's front is used (the permitted playout policy).

## 1. Upkeep sites and the lockstep convention

| World | Site |
|---|---|
| Executor | `GameEngine::UpkeepStep` GE:656, then `UpkeepTail` GE:1301 (also entered by `ResumeAt::UpkeepTail`, GE:299) |
| Rollout / lookahead | `SimulateEndAndStartNextTurn` TS:98865 (upkeep head TS:99416-99432), `SimulateUpkeepAfterArrivals` TS:99482, then the draw in `SimulateAfterUpkeepPriority` |

Convention: the logic is ONE inline `PerformUpkeep*` in SE, called from both sites in the same order, each call commented
as the other's twin. **Add the new call immediately before `PerformUpkeepSporeCounters`: GE:1363 and TS:99556.**
That is before `PerformUpkeepMoveSelfCounters` (GE:1366 / TS:99557) and before `PerformUpkeepHornReveal` (GE:1397 /
TS:99581), which sets `scripted_upkeep_horn = -1` whatever it finds, so our decode must come first.

An upkeep kill needs nothing extra: GE:303 checks the win after the upkeep, and
`test/scenarios/cb_keldon_marauders_vanishing_upkeep_kill.json` covers a win in the upkeep.

Existing searched upkeep choices:

| Choice | Mechanism |
|---|---|
| Aether Vial charge | pinned by the previous turn's plan (`scripted_vial_charge`), consumed TS:99482ff; executor `DecideVialCharge` |
| `upkeep_triad_exile_free_play` | `QueueTriadUpkeepTriggers` + the upkeep priority scripts (`UpkeepPriority.h`, `RunUpkeepResponses`) |
| Defense of the Heart put | rank per trigger into a provider menu, BoundaryFan odometer (`scripted_doth_put`, TS:141700ff) |
| Upkeep tutor (instants, **Sterling Grove**) | `GameEngine::UpkeepTutorOptions` GE:729, after all upkeep triggers, before the draw |
| Herald's Horn / kinship / Forgotten Ancient | `scripted_upkeep_horn`, BoundaryFan `horn_` digit; FA uses the mixed-radix part (SE:67951, `t_upkeep_fa_radix_probe` SE:63249) |
| Puca's Mischief | `ConsumeUpkeepLandPin`: **do NOT copy this route, see section 8** |

The BoundaryFan (TS:142214) crosses the turn boundary once per answer, provider's front first, and records the winner
on the plan that crossed; the executor writes it at that plan's apply (TS:170704). An uncovered decision in the real
game is searched at the crossing node (`AIEngine::DecideCrossingFetch`, `ChooseRealCrossingHorn` AIEngine.cpp:3943, TS:143565).

## 2. The four Hondens

- **Count**: shared helper (section 6), read live at each resolution.
- **R, any target.** Precedent: Keranos, `FlushKeranosTriggers` SE:39300. Legal list in this order: opponent face,
  opponent creatures, our creatures, our face, filtered by `BurnPermanentTargetLegal` SE:22233. Deal through
  `DealPermanentAbilityDamage(s, me, def, X, target, false)` (used by `ResolveFixedBurnPin`, SE:22595; 0 = opponent,
  `kAbilitySelfTarget` = us, any other id = a permanent's number; defined SE:22140). Do NOT copy Keranos' `dmgev::DealDamageEvent` call: it returns 0 when
  `dmg_events_armed` is false (DamageEvents.h:332), which it will be here. X is read at resolution. A creature target
  is stored by card number and rechecked for legality at resolution.
  - 2HG: the team has one life total, so the face is ONE target and is NOT multiplied by `OpponentHeads()` ("any
    target" is not "each opponent").
  - Provider prune: `KeranosDamageFaceOnly` (DecisionProvider.h:1135) is the precedent for a one-option prune. Add
    `ShrineDamageFaceOnly` returning true in the Shrines provider. Argument: opposing creatures neither block nor are
    read by any card in this list, and life is the only win route. It is a heuristic prune, so test it: the full target
    menu must not beat it at d8 b0. Under `MTG_UNPRUNED` and in human play the full list is offered.
  - Two copies (doubled): menu for copy k+1 = ranks >= copy k's rank. Exact symmetry fold: nothing changes the count
    between them, so (a,b) = (b,a).
- **N, discard.** `OpponentDiscards(state, head, n, mode, src)` SE:28244. The opponent chooses, so add
  `ForcedDiscardMode::OpponentChooses` -> `opponentdeck::CleanupShedIndex(state, hand, head, by_kind)`
  (OpponentDeck.h:418) with the same `by_kind` as `EndOfTurnCleanup`. n is capped by the hand.
  **This is not inert**: see free turns, section 7.
  - 2HG "target opponent" is one head: head 1 or head 2. Inert unless free turns are live. Then it is one more radix-2
    decision; fold it when a head's hand is empty.
- **W, tokens.** `CreateTokens(state, me, X, 1, 1, {"Spirit"}, colorless)`, X at resolution. Tokens carry
  `entered_this_turn`, so they are summoning sick and **do not attack the turn they are made** (CR 302.6; the
  Thrumming Hivepool behaviour). Do NOT set `upkeep_creates_tokens`: the existing loops (GE:1333, TS:99516) would fire too.
- **C.** `GainLife(state, me, 2 * X)`, once per copy.

## 3. Paradox Haze

Each Haze triggers at the FIRST upkeep only and adds one upkeep after it. Two Hazes = three upkeeps in total. A Haze
cannot enter during an upkeep in this list, so the count at the first upkeep is final. A Haze is not a Shrine and is not doubled.

**Player Aura.** The engine has no "enchant player". Do NOT set `is_aura`: `SweepOrphanedAuras` (SE:38311) would bury
it because `aura_attached_to == 0`, and the aura-host enumerators would look for a creature. Keep subtype `Aura`.
Enchanting the opponent is legal but gives us nothing: every upkeep trigger in the list says "your upkeep". Always
enchanting ourselves is a sound fold (PROVISIONAL, section 9).

**Where the loop belongs.** Inside `PerformUpkeepShrines`, not around `UpkeepStep`:
- A second pass of the whole step would re-run effects whose searched pin the first pass already consumed (Vial, Horn,
  FA, Defense, Emeria, echo). The second answer would be the unpinned front: a greedy pick inside the search window.
- `ResumeAt::UpkeepTail` re-enters in the middle of the step.

The brief asks for every card's upkeep trigger to fire in each upkeep. In Shrines no other card has one, so the loop is
complete for this deck. For any other deck, fail loudly: when the deck is stamped (beside GoldFishRunner.cpp:1753), a
deck with `extra_upkeep_after_first` AND any other upkeep param is refused with the card named, and coverage reports a gap.

What a second upkeep would have to repeat if such a deck arrives:

| Runs again | Must not reset or repeat |
|---|---|
| Vial charge, fixed/Kemba/Mycoloth tokens, spores, FA move, Hydra doubling, fading, vanishing, cumulative upkeep, sacrifice-a-creature, Drop of Honey, Emeria, Slumber, Guile, Horn, Arena / Visitor draws, Puca, Braid of Fire, suspend (one more time counter; modelled by `arrive_turn`, so it needs a shift) | untap step, `entered_this_turn`, land drops, `cards_drawn_this_turn`, `life_gained_this_turn`, `spells_cast_this_turn`, `search_count`, echo (`echo_resolved`), the legend-keep window (open for the whole upkeep) |

Our per-turn state needs no change: nothing in `PerformUpkeepShrines` resets a counter. No mana crosses between our
upkeeps because nothing in the list floats any there.

**Sterling Grove's window** stays once, after the LAST upkeep. Sound: earlier activation loses an enchantment sooner,
and A's library search in a later upkeep would shuffle the stacked card away.

## 4. Sanctum of All: the put

**Mechanism**: a mixed-radix entry on the Horn digit, consumed in `PerformUpkeepShrines`:

```
menu = ShrineTutorMenu(state, me)           # entry 0 = the provider's front
w = menu.size()
if w > 1: probe *= w;  if pin >= 0: rank = pin % w; pin /= w
```
The probe / pin are `t_upkeep_fa_radix_probe` and `state.scripted_upkeep_horn`. R's targets use the same calls,
in trigger order: per upkeep step, R's copies first (targets are chosen on the stack), then A.

Later widths depend on earlier picks. Coverage is still complete: the fan keeps `horn_width_` = the maximum product
seen (TS:143046), and the lowest digit reaches every first pick, each of which then reports its own product. A path
whose product is below the maximum repeats some ranks: duplicate crossings, wasted but never wrong, and the end-of-turn
dedup catches their children. If the census shows this matters, replace it by an odometer (the `cl_` digit's shape).
int64 is ample (three upkeeps of 22 x 30^2 is about 8e12); throw if the product would pass 2^62, never clamp.

**Menu (engine, unpruned)**: decline; each distinct Shrine name in the graveyard (no shuffle); each distinct Shrine name in the
library (then `ShuffleAfterSearch`, SE:3364). Match by definition subtype: library and graveyard cards are placeholders.
The library copy taken is the first by library order (identical cards).

Why decline and zone matter: a library search shuffles. If a Sterling Grove put a card on top last turn, taking from the
library loses that draw, and decline or a graveyard pick keeps it.

**Put**: erase from the zone, push a Permanent (the pass-1 shape of `ResolveSelectedUpkeepSacTutor`, SE:36470ff,
`entered_this_turn = true`), `FireEtbWatchers`, `FireOwnEtbTriggers`, then `EnforceLegendRule(state, me)` (SE:38415),
then the shuffle if the library was searched.

**An entering Shrine misses this upkeep** (it was not on the battlefield when the step began). It does trigger in the
next Haze upkeep, because the snapshot is taken per step, and a first-main Sanctum triggers this same turn.

**Legend rule**: a duplicate name leaves one copy, the other goes to the graveyard, count +0. Both copies are untapped
enchantments with no tap ability, so the kept copy cannot matter. `LegendCopiesInterchangeable` (SE:12250ff) compares
`entered_this_turn` and would report a real choice, prompting the human and opening the LK3 fan digit. Add a fold there:
for a non-creature, non-animated, non-land permanent with no {T} ability, ignore `entered_this_turn`. Area C needs the
same fold for hand-cast duplicates; do it once. Without it, `UpkeepLegendUncoveredPending` (TS:141934) must also list A as a route.

**Provider prune (Shrines provider, `ShrineTutorOrder`; heuristic, each needs its test):**
1. Name in both zones: graveyard only.
2. A new name exists: drop names already on our battlefield. If only duplicates remain, keep them and decline.
3. "Graveyard pick, but also search and shuffle" and "search, find nothing, shuffle" are legal but not enumerated.
   They only re-roll an unknown library. PROVISIONAL.

Decline stays in the menu always, except when the graveyard holds a new name: a graveyard put has no cost and no Shrine
effect hurts us, so it weakly dominates decline. Sound.

**Doubling.** `copies = 1 + (number of our permanents with shrine_trigger_doubler_min > 0, other than the source, whose
threshold is met)`, evaluated when the ability TRIGGERS:
- Five Shrines plus A's put = six: this upkeep's triggers are not doubled; the next Haze upkeep's are.
- Dropping below six before resolution does not remove the extra trigger.
- A's own put is not doubled ("another Shrine").
- Two A cannot coexist: a second one entering dies to the legend rule as a state-based action, before any trigger can
  see both. Nothing in this list changes that (no copy effect, no legend-rule exemption). The formula handles it anyway.

## 5. Trigger order

The player orders the simultaneous triggers. **Fixed order: A first, then R, N, W, C. Sound, no search needed.**

1. *A's put before everything.* Whether an ability triggered, and how often, was fixed at trigger time, so the order only
   changes the count X read at resolution. The put changes the count by +1 or 0, never down: the legend rule removes only
   the duplicate. A larger X is never worse in this list: more damage to the chosen target, more opposing discards, more
   1/1s, more life. No card punishes any of these.
2. *Is a larger X ever worse?* Only if R targets us or our creature. The same target set is available either way and
   those targets are never better than the face for this deck. If a future deck wants one of our creatures damaged but
   alive, this step fails: state it in the code comment.
3. *Information.* A's choice sees nothing that R, N, W or C could reveal; the search is clairvoyant and all of it is
   one crossing. No Shrine draws in the upkeep.
4. *Targets* are chosen when triggers go on the stack, so W's new Spirits are not legal targets for the same step's R
   in ANY order. Hence the snapshot of R's targets before A resolves.
5. *R, N, W, C commute*: they touch opponent life (or one creature), opponent hand, our board, our life. None reads what another writes.
   A lethal R ends the game in the same step whichever position it has.
6. *Haze's trigger* adds a step after this one, whenever it resolves.

Human play: with A present, the order is dominated in the same way, so no order prompt (`INERT`, PROVISIONAL).

## 6. Shared pieces (first-main and rest areas need these)

```cpp
inline int ShrineCount(const GameState&, int controller);      // battlefield, CardHasSubtype(p.card, "Shrine"); live
inline int ShrineTriggerCopies(const GameState&, int controller, int source_number);   // section 4; call at TRIGGER time
```
`CreatureSubtypeCount` (SE:35147) counts creatures only: do not use it. The first-main Sanctums must take
`ShrineTriggerCopies` once when main 1 begins, and read `ShrineCount` at each copy's resolution. A put by A in the
upkeep therefore counts for both.

Deck stamps (GoldFishRunner.cpp beside :1753; deck constants, never folded): `deck_has_upkeep_shrines`,
`deck_has_extra_upkeep`. `sizeof(GameState)` is pinned at 2016 (Dominance.h:769): use padding, or update the pin deliberately.

## 7. Search cost, wiring, free turns

**Fan width per boundary** (A on the battlefield, all 9 other names in the library, no Haze): 10 crossings. The fan
opens at each plan that crosses the boundary, so this multiplies the last plan level of every turn A is out.
With one Haze the raw tree is 91 pairs (9 takes x 9 second answers, plus 10 after a decline). **Exact folds** bring it to 52:

| Fold (second pick against the first, both available in the same zones) | Pairs left |
|---|---|
| Two picks with no upkeep trigger: order is irrelevant, keep one | 10 of 20 |
| Honden and non-Honden: Honden first (same final board, plus one more Honden trigger) | 20 of 40 |
| Two Hondens: order matters, keep both | 12 |
| Take then decline / decline then take: take first (same single shuffle, one more step of count) | 9 of 18 |
| Decline twice | 1 |

All swaps make the same number of library searches, so the shuffle ordinal and the library content match and the draws are identical.
The folds do not apply to duplicate names. Implement them in the menu builder for step 2 and later, from the picks already
made this upkeep (a local list in `PerformUpkeepShrines`).

No width cap anywhere. Further narrowing goes in the provider's `ShrineTutorOrder`, measured. If budgets bind, price
crossings in budget units (inert at budget 0); never refuse them.

**Wiring:**
1. `HornUncoveredPending` TS:141909: true when we control an `upkeep_shrine_tutor` permanent, or a R whose target is not
   face-only. Width 1 records nothing.
2. **`SecondMainUnproductive` (TS:8550) and the empty second-main path (TS:144630-144634) do not test
   `HornUncoveredPending`.** On that path the turn is crossed with no fan, so A would take the front inside the window.
   Add the test at both. It can also move Horn / kinship / Forgotten Ancient decks that defer casts to main 2, so check
   their ground truth, or add a Shrines-only predicate first and report the Horn gap separately.
3. Nothing else: Stamp, Record, RecordOnState, plan folds, state keys and the executor's crossing node already carry the Horn pin.
4. A census like `g_horn_unpinned`: unpinned picks in a searched frame must read 0.
5. Any prune that bounds next-turn damage must count upkeep damage. I found no such whitelist to edit, but I did not
   audit every certificate (`WinlessCertificateActive`, `DeadTailFanSkip`). The integrator should run their audit modes on this deck.

**Free turns (`MTG_FREE_TURNS`, default ON).** `HeadLocked` (FreeTurns.h:103) is true for an opponent with no nonland
card in hand, and N can strip a hand every turn. The written criterion for `GoldFishRunner::DeckMayLockOpponent` (:774)
is "a card that can strip ALL of its nonland hand cards", so N qualifies, as Sire of Insanity does. Hymn to Tourach and
Thoughtseize are not on that list. Two edits follow:
- `DeckMayLockOpponent`: add `upkeep_shrine_discard` (USER question, section 10). It turns off the turn-edge prunes for this deck, which costs time.
- The reachable-lock certificate's precondition (the comment block after it) and `DeckTouchesOpponentZones` (:714):
  add the param whatever the answer. N reaches the opponent's hand, and the CardDatabase.h:5605 note requires it.

## 8. Defects seen in existing code (not ours to fix here; report them)

- **Puca's Mischief's searched exchange looks dead in real play.** `PerformUpkeepExchange` reads
  `scripted_upkeep_land_search` at GE:1406 / TS:99597, but `ProcessSuspendArrivals` runs earlier in both worlds and its
  `UpkeepPinExpiry` destructor (SE:34966) sets that pin to -1 unconditionally, even with nothing suspended. So every
  crossing takes rank 0. The unit test sets the pin and calls the function directly, so it cannot see this. By reading only.
- The missing Horn test on the empty second-main path (section 7, wiring 2).

## 9. cards.json entries and CardParams

New fields (CardDatabase.h beside `upkeep_draw`, parsed at CardDatabase.cpp:3579):

| Field | Type, default | Meaning |
|---|---|---|
| `upkeep_shrine_damage` | int 0 | N damage per Shrine to any target |
| `upkeep_shrine_discard` | int 0 | target opponent discards N per Shrine |
| `upkeep_shrine_tokens` | int 0 | N 1/1 tokens per Shrine (uses `upkeep_token_power/toughness/subtypes/color`) |
| `upkeep_shrine_life` | int 0 | gain N life per Shrine |
| `upkeep_shrine_tutor` | bool false | A's put |
| `shrine_trigger_doubler_min` | int 0 | 6 on A |
| `extra_upkeep_after_first` | bool false | Paradox Haze |

```json
{"name":"Honden of Infinite Rage","mana_cost":"{2}{R}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your upkeep, Honden of Infinite Rage deals damage to any target equal to the number of Shrines you control.","parameters":{"upkeep_shrine_damage":1}}
{"name":"Honden of Night's Reach","mana_cost":"{3}{B}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your upkeep, target opponent discards a card for each Shrine you control.","parameters":{"upkeep_shrine_discard":1}}
{"name":"Honden of Life's Web","mana_cost":"{4}{G}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your upkeep, create a 1/1 colorless Spirit creature token for each Shrine you control.","parameters":{"upkeep_shrine_tokens":1,"upkeep_token_power":1,"upkeep_token_toughness":1,"upkeep_token_subtypes":["Spirit"]}}
{"name":"Honden of Cleansing Fire","mana_cost":"{3}{W}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your upkeep, you gain 2 life for each Shrine you control.","parameters":{"upkeep_shrine_life":2}}
{"name":"Paradox Haze","mana_cost":"{2}{U}","types":["Enchantment"],"subtypes":["Aura"],"keywords":[],"template":"custom","oracle_text":"Enchant player\nAt the beginning of enchanted player's first upkeep each turn, that player gets an additional upkeep step after this step.","parameters":{"extra_upkeep_after_first":true}}
{"name":"Sanctum of All","mana_cost":"{W}{U}{B}{R}{G}","types":["Enchantment"],"supertypes":["Legendary"],"subtypes":["Shrine"],"keywords":[],"template":"custom","oracle_text":"At the beginning of your upkeep, you may search your library and/or graveyard for a Shrine card and put it onto the battlefield. If you search your library this way, shuffle.\nIf a triggered ability of another Shrine you control triggers while you control six or more Shrines, that ability triggers an additional time.","parameters":{"upkeep_shrine_tutor":true,"shrine_trigger_doubler_min":6}}
```
Add the bracket notes for the PROVISIONAL items below. New params also need classifying in
`scripts/audit_viewer_decisions.py` (the table near :1459).

**PROVISIONAL (the user signs off):**

| Clause | Treatment | Reason |
|---|---|---|
| Paradox Haze "enchant player" | always ourselves; not surfaced | an opponent's extra upkeep triggers nothing in the list |
| Order of our upkeep triggers | fixed, A first; not surfaced | section 5 |
| A: shuffle with a graveyard pick, or search and find nothing | not enumerated | only re-rolls an unknown library |
| Legend-rule copy to keep | folded | the copies are interchangeable |
| N: which cards are discarded | the opponent's shed rule | the opponent chooses; it never casts |
| C: life gain | modelled in full | almost inert: the opponent does not attack; it only offsets our own life payments |

## 10. Viewer decisions

| Decision | Prompt | Notes |
|---|---|---|
| A: which Shrine, zone, or decline | `g_play_tutor_chooser`, source `Sanctum of All (upkeep)`, -1 = decline | full menu, labels "Library: X" / "Graveyard: X"; asked in EVERY upkeep step. Label the step ("upkeep 2 of 2") |
| R: target | `g_play_target_chooser` (Keranos pattern) | one prompt per copy; full legal set; default opponent face |
| N in 2HG: which opponent | same chooser | only with two heads |

Events through `EmitPlayEvent`: each Honden's X and result, "triggers an additional time", "additional upkeep (Paradox Haze)", A's put and shuffle.

**For the USER:**
1. Does Honden of Night's Reach count as a card that can lock the opponent (free turns), like Sire of Insanity? Default
   taken: yes, by the written criterion.
2. The order in which A prefers Shrines beyond the search horizon. Default proposed: Infinite Rage, Life's Web, Stone
   Fangs, Calm Waters, Fruitful Harvest, Night's Reach, Cleansing Fire, Tranquil Light, Shattered Heights. It never limits the search; it only sets the playout and ties.

## 11. Tests

Unit (`test/unit/test_shrines_upkeep.cpp`). Run each board through BOTH worlds and compare the resulting states: `AdvanceToFirstMainForTest`
(GE:1587) and `TurnSolver::SimulateEndAndStartNextTurnForTest` (TS:99712). Opponent at 20, face targets, unless stated.

| # | Board | Expected |
|---|---|---|
| 1 | R, C, Stone Fangs | upkeep: opponent 17, we gain 6 |
| 2 | A, R, C; Tranquil Light in library; take it | count 4 at resolution: R 4, gain 8 (not 3 and 6) |
| 3 | as 2, decline | R 3, gain 6; library order and `search_count` unchanged |
| 4 | A, R, W, C, Fruitful, Tranquil (six); decline | R twice for 6 = 12; 12 Spirits; gain 24 |
| 5 | A, R and three others (five); put a sixth | R once for 6 |
| 6 | as 5, one Haze; put in upkeep 1, decline in upkeep 2 | 6 + (2 x 6) = 18 |
| 7 | R, W, no A, two Hazes | three upkeeps: R 6 in total, 6 Spirits |
| 8 | A, one Haze, R in library; take R, then decline | upkeep 1: 0 damage; upkeep 2: 2 damage |
| 9 | as 8 without Haze | 0 damage from R this turn |
| 10 | A, R; only a second R in library; take it | one R stays, one in the graveyard, count 2, R deals 2; no legend prompt |
| 11 | A; Stone Fangs in the graveyard; take it | it enters; no shuffle, `search_count` unchanged |
| 12 | W, main 1 after the upkeep | its Spirits cannot attack this turn, and can next turn |
| 13 | N with X = 3, opponent hand 2 | hand 0, no error; 2HG: only the chosen head discards |
| 14 | R, two copies, full target menu of t entries | t(t+1)/2 answers |
| 15 | A, one Haze, all 9 names in library | 52 distinct answers; every raw pair equals or is dominated by a kept one |
| 16 | Haze in a deck with Aether Vial | the deck is refused, naming the card |
| 17 | Haze alone, state-based checks run | Haze stays on the battlefield |
| 18 | a pin of rank k on a menu | the k-th entry is taken; the pin is -1 after the upkeep |

Scenarios (`test/scenarios/`, `resume_at` main2 or main1 of turn N):
- `shrines_all_put_order_haze_kill`: A, Fruitful Harvest, Haze; library: Cleansing Fire, Infinite Rage, basics; opponent at 4.
  Only taking R first and Cleansing Fire second deals 4 in upkeep 2. Expect a win on turn N+1 with the opponent at 0.
  Run it at `budget_ms` 0 and at the play budget, with a provider order that puts Cleansing Fire first, so a greedy pick fails.
- `shrines_all_decline_keeps_grove_top`: A out, and a winning enchantment stacked on top by Sterling Grove last turn. Winning needs that draw,
  so the search must decline (or take from the graveyard).
- `shrines_all_empty_second_main`: as the first, from a second main with nothing to cast. Guards wiring 2.
- `shrines_infinite_rage_upkeep_kill`: R and two Shrines, opponent at 3. Win in the upkeep of N+1.
- `shrines_doubled_first_main`: with area B, six Shrines including A and Stone Fangs; the drain happens twice.
