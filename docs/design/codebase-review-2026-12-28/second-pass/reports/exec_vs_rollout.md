# Logic written twice: real game against search and rollout

Read-only review of the snapshot. READ = seen in the code. COUNTED = a grep or script over the snapshot. INFERRED = reasoned, not run.
Nothing was built or run, and no finding here has been reproduced in a game. Paths: `GE` = `src/core/GameEngine.cpp`,
`EH` = `src/core/EffectHandler.cpp`, `AI` = `src/ai/AIEngine.cpp`, `TS` = `src/ai/TurnSolver.cpp`, `SE` = `src/core/SpellEffects.h`.

## Where the two copies stand

The old picture (the real game in one set of files, the search in another) is out of date. Both worlds now play a main phase through
one applier: `AIEngine::TakeTurn` ends in `TurnSolver::ApplyPlanLive` (AI:5921). What is still written twice:

| Rule | Real game | Search | Code lines | State |
|---|---|---|---|---|
| Resolve a spell | EH:336-1672 | `apply_one`, TS:92333-94700 | about 900 / 1,500 | separate text, small drifts (2, 3, 4) |
| Cast a spell (costs, triggers) | `CastSpellFromHand` AI:7607-8948 | `apply_one` TS:90340-91995 | 916 / 1,066 | separate text (6) |
| Upkeep and draw | GE:674-746, 1325-1614 | TS:100509-100812 | about 190 | same helpers; two drifts (1, 7) |
| Combat | GE:1789-2214 | TS:99326-99768 | 237 / 280 | same helpers; three drifts (5) |
| End step, cleanup, opponent's turn | GE:378-444, 2216-2438 | TS:99944-100287 | about 190 / 220 | same helpers (8) |
| Untap | GE:478-672 | TS:100312-100501 | 148 / 144 | 127 lines identical (8) |
| State-based deaths | GE:2527-2622 | SE:46268 | about 70 / 45 | same rule, twice (9) |

(Line counts exclude comments.) `EffectHandler` still runs in three places: for spells and triggers on the real stack (upkeep, miracle, priority
and free casts); inside the search for **copies** of a spell (TS:92114, 92157); and for native-stack casts (TS:95224). So a drift
between the two resolvers is not only "real against search": inside one search line, a spell and its own copy take different code.

## Findings

### exec_vs_rollout-1. The echo backstop can charge echo on the turn the creature is cast (bug, high)
- **READ.** `TakeTurn` calls `ResolveEchoUpkeep` at the head of every main-1 pass (AI:4811, gated only on `is_pre_combat_main`).
  That function takes every permanent we control with `echo_resolved == false` (AI:2231) and has no "entered this turn" test.
  `echo_resolved` starts false (`Permanent.h:693`) and is set only by the two echo loops (AI:2235, TS:100714; COUNTED).
- **Path.** A second main-1 pass exists: GE:1701 calls `TakeTurn` again when the first returned true, which the depth-0 runner does
  after a dig, an inline continuation, a new land or a newly opened land drop (AI:6668-6675). If the first pass cast an echo
  creature, the second pass finds its echo unresolved and pays or sacrifices it at once. CR 702.30a makes it due at the next upkeep.
  The four `return TakeTurn(...)` restarts (AI:6706, 6723, 6733, 6768) reach the same line at any depth.
- **Difference.** The rollout resolves echo only at the upkeep (TS:100707), so it never does this.
- **Decks.** Goblins and Creature Burn (Mogg War Marshal, Stingscourger, Keldon Champion), CMC Burn (Draco), Donate (Illusions of
  Grandeur would also gain an age counter early). COUNTED from the deck files in the primary checkout.
- **Why it is there.** The comment (AI:4799-4808) keeps the call for resume paths that skip the upkeep, and calls it a no-op
  otherwise. It is a no-op only for permanents that were already there at upkeep.
- **Change.** Give the backstop a parameter that skips `entered_this_turn` permanents, or call it only when resuming at main 1. Add a unit
  test: cast Mogg War Marshal, run a second main-1 pass, expect it still on the battlefield with no mana spent.
- **Play:** may move those decks, mainly their depth-0 rows. **Risk** low. **Size** about 5 lines. **Effort** S.
- **Not verified:** that a suite game reaches it. Check first with a counter on echo resolved for an `entered_this_turn` permanent.

### exec_vs_rollout-2. Spell resolution is written twice; merge it effect by effect (refactor, high)
- **COUNTED.** The direct-damage bodies (EH:1091-1378, TS:92333-92771) are 223 and 334 code lines and share only 31 identical ones, so
  text comparison cannot guard them. The same holds for draw spells (87 / 158, 11 shared) and the remaining chain (430 / 820, 42 shared).
- **Differences READ, none reached by a card today unless stated:**

| Effect | EffectHandler | apply_one | Reached? |
|---|---|---|---|
| Burn with scry and draw | draw (1350), then scry (1369) | scry (92739), then draw (92748) | no card has both (COUNTED, `cards.json`) |
| Price of Progress damage | before the main damage (1213) | after it and after life gain (92736) | the card's own damage is 0, so no effect |
| Damage to a planeswalker | removes loyalty (1282) | marks damage as on a creature (92576) | human target choice only; not traced |
| Wheel draw count | counted before the discard (1480) | after it (93158) | no: only Visions of Beyond counts graveyards |
| Non-permanent effects | independent `if`s (615-1060): several can fire | one `else if` chain (93080-94085): the first match wins | needs a check per card |
| Enter-trigger dig | only for the vanilla-creature template (1078) | any creature (92944) | every such card has that template |
| Replicate | tokens made by the cast (AI:8871) | tokens made at resolution (93011) | Slivers; not compared further |
| Drawn-card list for the viewer | game log only | log and viewer | upkeep and free casts in the viewer |

- **The `else if` row is the real hazard.** A new card with two effects works in one world and silently loses one in the other.
- **Change, one landing each, byte-identical where the table shows no reached difference:**
  1. The parity test (finding 10), so each step has a check.
  2. `EnterCreatureFromSpell` for EH:86-280 and TS:92772-93010 (finding 4).
  3. `ResolveBurn(state, SpellResolution&)` for direct damage. The struct holds what both sides already have: controller, X, pins, targets, scry pin.
  4. `ResolveDrawSpellBody`, returning what was drawn; `apply_one` keeps its breakpoint arming after the call.
  5. The one-call branches. COUNTED about 25 of them already call the same helper from both sides (`PerformTutor`,
     `ResolveToothAndNail`, `PerformGenesisWave`, ...). Move the dispatch into `ResolveNonPermanentEffects`.
- Keep breakpoint, recording and logging code in `apply_one`; it is what makes that side longer.
- **Play:** as above. **Risk** medium: hot code, so use templates or plain structs, not `std::function`. **Size** about 700 lines removed.
  **Effort** L in total, each step S-M. This complements TurnSolver_cpp_7-4, which splits `apply_one` but keeps two resolvers.

### exec_vs_rollout-3. A copied "exile and may play" spell puts its cards where the search cannot see them (bug, latent, medium)
- **READ.** Light Up the Stage and Apex of Power exile cards you may play. `apply_one` puts them in hand, flagged staged (TS:93178-93187,
  93899-93907). `EffectHandler` puts them in `Player::staged_cards` (EH:1547, 878). That was right for the old executor.
- Krark and Pyromancer Ascension copies resolve through `EffectHandler` **inside** the applier (TS:92114, 92157). In a search line those cards go
  to `staged_cards`, which only the real `TakeTurn` merges into hand (`MergeStagedIntoHand`, AI:3775). The search never offers them.
- **Reach.** COUNTED: no deck file holds both a copier (Coin Flip, Creatureless Burn) and a stager (Burn, Midrange Burn, Dragonstorm).
- **Change.** One `StageForLaterPlay(state, controller, cards, expiry)` that writes the hand form, used at all four sites. Check the real
  upkeep and priority casts first: they run between passes, where `staged_cards` is the right home, so the helper needs that one case.
- **Play:** none today. **Risk** low. **Size** about 30 lines. **Effort** S.

### exec_vs_rollout-4. Entering the battlefield from a spell: two bodies, two orders (refactor, medium)
- **READ.** EH:86-280 and TS:92772-93010 do the same steps with the same helpers, but the order after entry differs:
  - `EffectHandler`: turn face up, evoke sacrifice, dig, legend rule, self-bounce, enter bounce, zero toughness, look-top, sagas.
  - `apply_one`: self-bounce, zero toughness, look-top, sagas, dig, legend rule, enter bounce, evoke sacrifice, turn face up.
  - Pending free casts: placed on the stack, so after all of these, in `EffectHandler` (EH:428-441); resolved first in `apply_one` (TS:92928).
- For a copy creature, `EffectHandler` reads devour, X counters, loyalty and fading from the **copied** card (`edef`, EH:110-190);
  `apply_one` reads them from the copy spell (`def`, TS:92832-92847) and never sets loyalty or fading counters for a creature.
- **Reach.** COUNTED: two copy creatures exist (Phantasmal Image, Sakashima's Protege), and no creature has fading. INFERRED latent.
- **Change.** One `EnterCreatureFromSpell(state, spell facts, pins)`. Take `apply_one`'s order, since that is the one real games play, and
  `EffectHandler`'s `edef` reading, which is the correct copy rule.
- **Play:** byte-identical for main-phase casts; may move creatures cast from the stack. **Size** about 110 lines removed. **Effort** M.

### exec_vs_rollout-5. Combat: three remaining differences, then one shared function (refactor, high)
- **New evidence on the first review's rules item 3**, which says a mechanical comparison shows the sequences "now match". They do not quite:
  1. **Exalted and firebreathing are swapped.** Real game: firebreathe (GE:2074), then exalted (GE:2078). Search: exalted (TS:99669), then
     firebreathe (TS:99687). When undeclared attackers join, `ExaltedBonusForCombat` writes the bonus onto the creature (SE:6732), so the
     firebreathing decision sees different power. COUNTED: no deck file has both an exalted card and a `firebreathing_cost` card.
  2. **Creature deaths after damage.** The real game runs the full death check (GE:2196). The search only sacrifices empty depletion
     lands (TS:99767). A creature of ours with lethal damage after combat would die in one world only. I did not find a deck that
     reaches it; damage reflection (`DamageReflection.h:518`) is the first place to look.
  3. **Order at the end of combat.** Real: deaths, Ring sacrifices, token exile. Search: Ring sacrifices, token exile, depletion lands.
- **Change.** Move GE:1938-2205 and TS:99554-99768 into `template <class Hooks> void RunCombatAfterDeclaration(...)` in `Combat.cpp`.
  Hooks: attack-land decision, firebreathing payment, log and viewer events, end-of-combat death check. Land the reorder in (1) first, alone.
- **Play:** (1) and (3) byte-identical on today's decks (INFERRED); (2) is a play change: measure it separately. **Size** about 200 lines
  removed. **Risk** medium. **Effort** M.

### exec_vs_rollout-6. Casting a spell: `CastSpellFromHand` against the first half of `apply_one` (refactor, medium)
- **COUNTED.** 916 and 1,066 code lines, 88 identical. The only production callers of `CastSpellFromHand` are the upkeep tutor (AI:7459), the
  owned-stack cast (AI:7535) and miracle (AI:7555). A fourth (AI:7034) is inside `UseSurplusLandAbilities`, which TurnSolver_cpp_7-2 shows is dead.
- **Differences READ.**
  - Mana value: AI:8814 adds the card's own cost to `mv_cast_this_turn`; the search and six other sites use `PrintedSpellManaValue`, which ignores
    kicker (CR 202.3). Read only by Call Forth the Tempest (Breaching Dragonstorm), so latent.
  - Cast triggers go on the stack last-in first-out (EH:1675-1818), but run top to bottom in the search (TS:91996-92159). Destroy and exile
    targets, draw, team pump and extra turn therefore resolve in opposite orders. This matters only for a card or board with two of them; both orders are
    legal, but the worlds should agree.
- **Change.** Do not merge these now. Fix the mana value (1 line). Then, once finding 2 is done, make the three callers build an `Action` and use the
  applier, which would delete about 1,300 lines with comments. The native stack is the obstacle: `apply_one` itself calls
  `CastMainSpell` (TS:95224) when a response window must open.
- **Play:** the one-line fix is byte-identical on today's decks (INFERRED). **Risk** high for the full step. **Effort** S, then L.

### exec_vs_rollout-7. Upkeep: two small differences and about 140 duplicated lines (refactor, high)
- **READ.** GE:1348-1447 and TS:100587-100783 call the same helpers in the same order. Written out twice: Vial counters, token makers
  (GE:1357-1383, TS:100620-100653), the echo loop (AI:2217-2295, TS:100700-100750) and Call of the Wild (AI:2312-2333, TS:100763-100780).
- **Difference A, echo payment.** The real game first requires `AvailableManaPool(state).CanPay(cost)` (AI:2247); the search lets the payer decide
  (TS:100728). If the pool estimate is ever stricter than the payer, the real game sacrifices a creature the search kept. The comment says the pre-check exists so that a
  human is offered only a real choice, so it should apply only when `m_external_echo_chooser` is set.
- **Difference B, dying to our own Honden.** The real upkeep stops when `PerformUpkeepShrines` kills us (GE:1389). The search has no such test
  (TS:100655) and carries on through the upkeep and draw; it notices later (TS:138693). Shrines only. A later trigger could gain life or win in between.
- **Change.** `RunUpkeepTriggers(state, hooks)` in core, with hooks for the Vial, echo and Call of the Wild decisions. Both worlds return early on
  own death. Do B after the Shrines branch lands.
- **Play:** the move is byte-identical; A may move echo decks, B may move Shrines. **Size** about 120 lines removed. **Risk** low. **Effort** M.

### exec_vs_rollout-8. End step, opponent's turn, cleanup, untap and draw are the same list twice (refactor, high)
- **COUNTED** (comments stripped, whitespace folded, `diff`):
  - End step GE:2221-2305 against TS:99953-100022: four differing places. The search adds `NormalizeFaceDownZoneCards`, a tail reset and an early exit
    after a winning ping; phase stamps differ.
  - Untap: 127 of 148 lines identical. The rest is a counter, the phase stamps and `MTG_LEGACY_SEARCH`. TurnSolver_cpp_7-9 has exact ranges.
  - Opponent's turn: the lambdas at GE:378 and TS:100209 make the same 20 helper calls in the same order and differ only in how they stop.
- **Difference READ.** When a draw in the opponent's upkeep empties our library, the search stops (TS:100238) while the real game plays out the rest of that
  turn (GE:412). Both score it as a loss, because `PlayOutFrom` tests the lost flag first (GE:226).
- **Change.** Four plain functions, in this order: `ResetTurnScopedState`, `RunEndStepTriggers`, `RunOpponentTurn` (returns Continue or GameOver) and
  `FinishCleanup` (damage and until-end-of-turn resets, storage counters). The response windows inside the opponent's turn need one callable.
- **Play:** byte-identical. **Size** about 260 lines removed. **Risk** low. **Effort** S for the first two, M for the rest.
- **Conflict:** the Shrines branch edits both copies of the upkeep and first-main code; land after it.

### exec_vs_rollout-9. One state-based death routine, and a field nothing ever sets (dead code, medium)
- **COUNTED.** `Permanent::marked_for_destruction` is never assigned: a grep for the name over `src`, `test` and `tools` finds its declaration
  (`Permanent.h:577`, false) and about 15 reads in comparisons, hashes and prunes, including GE:2549. Delete the field and the reads.
- With it gone, GE:2541-2621 does what `SbaKillDeadCreatures` (SE:46268) does. That comment already says it copies "exactly what that pass kills".
  Two differences: the real one sends no viewer "dies" event, and files the card by `owner_index` (GE:2599) where the shared one uses `CardOwnersGraveyard`,
  which also knows the second opponent's graveyard (`CardOrigins.h:11`).
- **Change.** `CheckStateBasedActions` becomes three calls: depletion lands, face-down cleanup, `SbaKillDeadCreatures`.
- **Play:** byte-identical for our own creatures; Two-Headed Giant may file an opponent's card correctly. Viewer gains death lines.
  **Check:** the field sits in hashes and a `Dominance.h` size tripwire, so class-hash bits move; keep the bit positions. **Size** about 90 lines
  removed. **Risk** low. **Effort** S.

### exec_vs_rollout-10. No test plays each card through both resolvers (tests-tooling, high)
- **READ.** The two bodies are kept equal by comments. COUNTED: `lockstep` or "mirrors the executor" style comments appear 634 times in TS, 189 in SE, 152 in GE, 96 in AI
  and 87 in EH. `docs/design/rollout-executor-lockstep.md` numbers 16 such bugs. Existing tests compare single cards by hand (for example `test_echo_axis.cpp:163`).
- **Change.** One table-driven unit test: for each nonland card in `cards.json` (1,122 cards in all), build a fixed board, resolve the spell once with
  `apply_one` and once through the stack, and compare with `boardid::BoardsEqual`. Print the first differing field. Known differences go in a short
  allow-list with a reason. The pieces exist: `MtgTestSeam` casts from hand, `ApplyPlanInSearchForTest` applies a plan.
- A second test does the same for a whole turn boundary: `AdvanceToFirstMainForTest` (GE:1616) against `SimulateEndAndStartNextTurnForTest` (TS:100814).
- **Value.** It turns findings 2, 4, 5, 7 and 8 from careful reading into checked steps, and catches the next drift.
- **Play:** none. **Size** about 250 lines added. **Risk** low; expect a first run with many small differences to sort. **Effort** M.

### exec_vs_rollout-11. "Count this cast" is written eight times (refactor, medium)
- **COUNTED.** `++state.spells_cast_this_turn` appears at 10 sites. Seven of them also carry the same block for storm count, mana value and the "one more spell"
  limit: AI:8813, EH:1879, SE:31011, SE:34490, SE:34538, TS:91481, TS:94711. The eighth, Garth (SE:20053), counts the cast but skips
  the limit and prowess. The two in `ManaPayment.cpp` (10335, 10406) are Remand casts; I did not compare them.
- **Change.** `NoteSpellCast(state, def, bool installs_limit)` beside `PrintedSpellManaValue`, used by all eight. Garth should call it too (Five Colour holds no
  limiting card, so no play change; COUNTED from the deck files). SpellEffects_h_3-17 notes the repeat inside one function; this is the whole set.
- **Play:** byte-identical. **Size** about 60 lines removed. **Risk** low. **Effort** S.

### exec_vs_rollout-12. Firebreathing: one decision, two bodies (refactor, low)
- **READ.** `AIEngine::Firebreathe` (AI:7372-7425) and TS:99682-99709 share pin handling, tapping attackers, provider count, payer and hold scope. They differ
  only in the human chooser and a trace counter. The two payers differ in the `honor_legacy_cco` argument that mana-3 proposes to delete.
- **Change.** After mana-3, one `RunFirebreathing(state, atk_idx, chooser)` in `Combat.cpp`. Fold into finding 5 if that is done first.
- The comment above `Firebreathe` still says "The pool is only READ (real sources are not tapped)". The payer below it taps real sources by default.
- **Play:** byte-identical. **Size** about 35 lines removed. **Risk** low. **Effort** S.

## Suggested order

1. Finding 1 (count first, then fix), and the one-line fix in 6.
2. Finding 10, the parity tests. Everything after this leans on them.
3. Byte-identical moves: 9, 11, then 8.
4. After the Shrines branch lands: 7, then 5 with 12.
5. 4 and 3, then the steps of 2.
6. Reconsider the full step of 6 only when 2 is complete.

## Healthy

- The main phase has one applier; the older pair (`TakeTurn` replay against `ApplyPlanDirect`) is gone.
- Payment, land play, attacker choice and combat damage are already shared, and nearly every triggered ability is one helper called from both sides.
- The Vial, echo and firebreathing pins are read by the same rule in both worlds, in the same ordinal order.
- Cleanup discards differ in form (one at a time in the real game, one batch in the search). Both rank through the provider, and `MTG_DISCARD_SHED_VERIFY`
  checks the batch against the loop.

## Coverage

- **Read closely** (comments stripped, comments opened where a difference appeared): GE:122-740 and 1325-2627; TS:99326-100935; TS:91928-92850;
  EH:86-1672; the echo, reveal, firebreathing and discard functions in AI.
- **Skimmed:** TS:92850-93300 and 93685-93950; the branch heads of TS:93300-94760; EH:1675-1935 and 2229-2253; the end of `TakeTurn`.
- **Compared by script only** (parameter names, function names, identical lines): `CastSpellFromHand` against `apply_one`. No line-by-line reading, so more
  differences than the two listed are likely.
- **Not reached:** the bodies of the removal, tutor, aura and equipment branches (TS:93421-94330) against EH:1390-1464; ripple, cascade and demonstrate
  (EH:2255-2628) against the lambdas in `apply_one`; land drops (`TryPlayLand` against the rollout's ranker, already discussed in
  `rollout-executor-lockstep.md`); trailing activations.
- `decks/` is not in the snapshot. Deck names come from a text search of deck files in the primary checkout, main deck and sideboard together.
