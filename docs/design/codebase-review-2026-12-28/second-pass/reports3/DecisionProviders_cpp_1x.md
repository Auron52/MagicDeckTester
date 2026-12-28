# src/ai/DecisionProviders.cpp, 1-15258: first half of the stretches the first reviewer did not read closely

Read-only; nothing was built or run. READ = read in the code, COUNTED = counted, INFERRED = reasoning not checked by a run.
Lines are in the review2 snapshot. `DP` = this file, `SE.h` = `src/core/SpellEffects.h`.

**In short.** Two play bugs matter: the burn scry rule and one Keep Mana / one Stuffy Doll rule ask a card that has only a name
for its type or power. They are new sites of known pattern 1 in `merged-bugs.md`, missing from its table, and the unit tests hide
them. The rest of the stretch is in good order: I found no unreachable branch in it.

## Findings, most valuable first

### DecisionProviders_cpp_1x-1. The burn scry rule cannot see a land in hand or on top of the library (bug, high)
- **Evidence (READ).** `Card::IsLand()` is false for a hand or library card, because `DeckLoader::MakePlaceholder` (`src/deck/DeckLoader.cpp:160`)
  fills in only the name; the comment at `SE.h:57-64` says so. `ScryTopForPlayer` copies the looked cards straight from the library
  (`SE.h:62166`). `namespace burnscry` asks the bare card at six places: 3252, 3273, 3299, 3307, 3326 and 3331. The spell half of the
  same code reads the definition correctly (3277, 3308, 3332).
- **What happens with real cards:**

| Step | Meant | Actual |
|---|---|---|
| `Context`, 3273 | count lands and Mountains in hand | adds none; `lands` is the battlefield only |
| `KeepSet`, 3299-3301 | keep a land only while below the land goal | never runs for a land |
| `KeepSet`, 3307-3312 | skip lands in the spell pass | a land has cost 0, so `e <= 1` keeps it, always |
| `Order`, 3331 | land first when needed, last when not | a land is keyed as a 0-cost spell: after repeat-damage creatures, before burn |

- `MTG_BURN_SCRY_PICK` and `MTG_BURN_SCRY_ORDER` are both ON. The first sets the default pick, the beyond-horizon playout and the d0 runner.
  The second is a **prune**: `SE.h:61974` drops every other order of the kept set, so the wrong order hides the right one at every budget.
  Example: goal already met, look at Mountain + Lightning Bolt. The rule wants Bolt on top; the code offers only Mountain on top.
- This defeats the USER's rule of 2026-11-22 for Creature Burn and Midrange Burn, and the one thing the rule was written for (count the lands in hand).
- **Why the tests pass.** `test/unit/test_burn_scry.cpp:40-45` builds cards from the definition (`DefBs(name).card`), which carry a type.
- **Change.** Test the definition: `CleanupDiscardIsLand(c)` (`SE.h:666`) at 3273, 3299, 3307, 3326 and 3331, and `ZoneCard(c)` inside `IsMountain`.
  Make `CardBs` in the test build a placeholder for hand and looked cards.
- **Size** 6 lines, plus the test helper. **Play:** changes for the two decks. **Risk:** low. **Effort:** S plus an A/B.
- **Also:** the recorded gain (-11 and -5 turns, `creature-burn-codex-handoff.md:245`) and the rejection of `MTG_BURN_SCRY_FIRM` were measured with this
  fault. The land part of FIRM reads the same short count at 3362-3363. Measure FIRM once more after the fix, then keep or delete it.

### DecisionProviders_cpp_1x-2. Keep Mana: Exploration counts as useless even with a land in hand (bug, medium)
- **Evidence (READ).** `CastTriggerTargetFixedOrder` 6101-6103 uses `h.IsLand()` on hand cards, so `land_in_hand` is always false. Line 6117 then puts every
  permanent with `static_extra_land_drops` (Exploration) in tier 2, "useless, take first". The USER's ranking (`DecisionProvider.h:1491-1500`) says
  that only "while we hold no land".
- The hook decides Ulamog's forced own-side targets with no search behind it (`CastTriggerTargetFixedPick`), so Exploration goes before a land.
- `test_keep_mana_search_prunes.cpp:323-324` tests exactly this case, with a full Forest from the definition, so it passes.
- **Change.** Move `HandHasLand` (6855, correct) above 6082 and call it. Fix the test's hand cards. **Size** -3 lines.
- **Play:** changes only when the opponent has too few targets, we control Exploration and hold a land. Rare. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1x-3. Stuffy Doll: a reflector still in hand has power 0 in the Escape target prune (bug, medium)
- **Evidence (READ).** `IndestructibleGrantTargetCandidates` 4053-4060 copies the bare hand card into a probe permanent and takes `CombatPowerOf(probe)`.
  That starts from `EffectivePower()` (`SE.h:21430`), which has no printed power to read. The definition `d` is already in hand at 4051.
- So the hand creature wins only against power below 0 (4081): with any reflector on the battlefield, a stronger one in hand is never kept by rule 2(b).
  Among several in hand, the first in list order wins (4077) instead of the strongest. `CardHasSubtype(c, sub)` at 4058 is false for the same reason;
  the Sliver test inside `ReflectInstances(probe)` reads the same bare card (INFERRED).
- It is a prune: the dropped target cannot be found at any budget. The rule is the USER's (3995-3998, "over the battlefield AND the same-plan hand creatures").
- The tests at `test_rfx_pipeline.cpp:2329-2350` use full definition cards (`HandRfx`), so they pass.
- **Change.** `probe.card = d->card; probe.card.m_number = c.m_number;` and read the subtype from `d->card`. **Size** 3 lines.
- **Play:** may change for Stuffy Doll. **Risk:** low. **Effort:** S plus an A/B.

### DecisionProviders_cpp_1x-4. One check would stop findings 1 to 3 coming back (tests-tooling, high)
- **Evidence.** I scanned only my stretches: every member test on a hand, library or looked card that does not go through a definition. 8 suspect lines came out,
  all in findings 1 to 3 (COUNTED). At least three test files build hand cards from the definition, which hides the fault: `test_burn_scry.cpp`,
  `test_keep_mana_search_prunes.cpp`, `test_rfx_pipeline.cpp`.
- **Change.** (a) A shared test helper `ZoneTestCard(name, number)` that calls `MakePlaceholder`, used for hand, library and graveyard; start with those
  files. (b) The script check already advised in `merged-bugs.md`, extended to indexed reads (`looked[i].IsLand()`) and to `probe.card = c`; the
  earlier scan covered range-for loops only.
- **Size** ~60 lines. **Play:** none. **Risk:** (a) may turn other tests red, which is the point. **Effort:** M.

### DecisionProviders_cpp_1x-5. Landfall discard: some lands tie, so hand order decides (bug, low)
- **Evidence (READ).** `land_value`, 8843-8856. Early in the game (under 4 lands, no landfall source) Gruul Turf returns 2 and a colourless land also returns 2
  (8854, 8855). The policy text (8732) says basic, then Gruul Turf, then colourless. Forest ties with Mountain, and Radiant Fountain with Haunted Fengraf,
  in every branch; `stable_sort` at 8935 then keeps hand order.
- This breaks the documented order and the USER's rule of 2026-12-26 (every item its own rank).
- **Change.** Return 1 for colourless early, and put Wilds below it at 0; then break ties by an agreed order (proposal: Forest, Mountain; Radiant Fountain, Haunted Fengraf).
  The first part restores the written policy. The tie-breaks are the USER's to approve, since the policy is still marked provisional (8717).
- **Size** ~5 lines. **Play:** may change, rarely (about one discard in 44 games, 8719). **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1x-6. Split Landfall's 392-line discard function (refactor, medium)
- **Evidence (READ).** `LandfallProvider::CleanupDiscardCandidates`, 8776-9167. It has clean sections already, but 15 lambdas share one scope, and the final order is built
  twice: `keep` is filled land, ramp, threats, overflow, and then 9154-9161 moves the first two threats to the front.
- **Change.** A `LandfallHand` struct with the definitions resolved once per card (the function calls `def_of(ap.hand[i])` about 20 times), and four functions along the existing
  comments: census and roles (8790-8934), mana and Khalni (8935-9061), threat ranking (9063-9139), and final order (9140-9166).
- **Size** moves ~390 lines, saves ~30. **Play:** byte-identical; Landfall's discard tests cover it. **Risk:** low. **Effort:** M.

### DecisionProviders_cpp_1x-7. Repeated "rank the targets" code (refactor, low)
- The key "can swing now, then power" is written three times: 5219-5225, 6031-6036 and `SE.h:64254`. 6037-6047 was changed to compute each key once, after profiling;
  5225 still computes it inside the comparison.
- The frame "build a key per entry, stable sort, write the index back" is written five times: 6041-6047, 6063-6073, 6104-6157, 6165-6188, 6197-6212.
- **Change.** `SwingThenPowerKey(s, permanent, controller)` and a template `OrderByKey(class_reps, key)`; `DiesCountersTargetOrder` then calls `LandfallCounterTargetOrder`.
- "Is there a land in my hand" has its own function or loop in many places. In this file alone: 3501, 6101, 6855, 18307, 21213, 23855, 28268, 34209, 47204, 52876, 83931, 84761, 85291. Finding 2 is
  one of them, and 83931 is already a known bug. One `HandHasLand(player)` in `SE.h` removes the chance to write it wrongly.
- Smaller: the "is this a Stuffy Doll" lambda at 4699-4701 repeats `StuffyIsDoll` (3809). The library census at 7547-7554 repeats 7610-7619.
- **Size** about -70 lines. **Play:** byte-identical, except where a wrong copy is corrected. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1x-8. Second-legend check walks the library before looking at the board (inefficiency, low)
- **Evidence (READ).** `OfferDuplicateLegendCast` 4934-4941 first calls `DuplicateLegendCastDominated`, which reads every card in every zone (4900-4911), and only then checks whether we
  control a copy at all. It runs each time such a legend in hand is considered for a cast. Without a copy on the board the walk's result is unused.
- **Change.** Look for the copy first (a short battlefield loop), then call the proof. The same loop is needed again at 4948, so one `const Permanent* copy` serves both.
- **Size** -4 lines. **Play:** byte-identical. **Gain:** only decks with a `dup_legend_inert` card (Keep Mana); not measured. **Risk:** none. **Effort:** S.
- In the same function: `!HumanPlayActive()` at 4975 is always true (4920 has returned), and the comments at 4952-4956 and 4986-4997 say the same thing twice.

### DecisionProviders_cpp_1x-9. Comments that sit above the wrong function or state the wrong default (docs, medium)

| Lines | Problem | Move or fix |
|---|---|---|
| 2864-2872 | cleanup-discard rule sits above `HandShedIsPayoff` | above 5197 |
| 3048-3050 | duplicate-legend prune sits above `EtbDestroyK` | above 4915 |
| 4196-4211 | lethal projection and the older cast-order note sit above `MayDeclineAttack` | first part above 4685; drop the rest, 4637-4641 repeats it |
| 5203-5206 | put-back ranking sits above `DiesTuckDefault` | above 5255 |
| 5618-5623 | Armored Skyhunter's host rule sits above Sigarda's Aid | above 5670 |
| 8707-8713 | the USER's "two spots" rule sits above the discard policy | above 9377 |
| 4316, 4319 | `MTG_STUFFY_ESCAPE_SCRY_LAST` called "DEFAULT OFF"; `src/ai/data/heuristic_defaults.env:11` turns it on | say so |
| 6266 | the list is "arbitrary (USER: ... must be a deliberate ranking)" reads as current; the lever that fixes it is off | add the A/B result, below |

- **Size** ~45 lines moved, ~15 removed. **Play:** none. **Effort:** S.

### DecisionProviders_cpp_1x-10. Fetch ranking built, off, and waiting since November (refactor, medium)
- **Evidence (READ).** `MTG_FETCH_RANK_PIPS` (6262-6446, about 185 lines with a matching solver, plus memo-key code) is OFF. It is the USER's own rule: "getting a shock over a basic is usually what we want".
  `analysis-Boars.md:816-822` gives the result: Boars -18, Boars 2HG -6, Creature Giving +4, so it failed the every-deck bar, and "the two Creature Giving games ... still need root
  cause". I did not find it in the merged pages.
- **Not dead; do not delete.** Finish the two-game root cause. If it stays unresolved, put the choice to the USER; turning it on per provider for Boars (the hook is virtual) is an option.
- **If it is adopted,** two cheap fixes: `FetchLineRankKey` (6433) works out the hand's pips again for every fetch target of one state, and the matching uses `std::function`.
- **Size** 0 now. **Play:** changes when adopted. **Effort:** M.

### DecisionProviders_cpp_1x-11. Ardenn's Aura moves obey a targeting rule that does not apply (bug, low; may be unreachable)
- **Evidence (READ).** `BeginCombatAttach` 5791-5795 checks an Aura move with `LegalEnchantTargets`, which refuses a creature with shroud (`SE.h:8083-8085`). That is right for casting an Aura; an Aura
  attached by an ability does not target its host (CR 303.4). If one trigger moves Lightning Greaves first, every later Aura move to that host is refused.
- **Change.** Test the enchant restriction without the targeting test. `BrunaGatherCandidates`' caller needs the same distinction, so look there for a helper first.
- **Play:** only a deck with Ardenn, Greaves and Auras. I did not find such a list: the decklists are not in the snapshot. **Risk:** low. **Effort:** S.

## Default-off or settled-looking levers here: verdicts

| Lever | Verdict |
|---|---|
| `MTG_BURN_SCRY_FIRM` (3227) | off after two slower games; re-measure after finding 1, then decide |
| `MTG_FETCH_RANK_PIPS` (6294) | waiting, finding 10 |
| `MTG_BRUNA_GATHER_FULL` (5520) | the control arm of a proof (248 of 248 choices agreed). Already listed "keep or ask first" |
| `MTG_CHAMPION_DOOMED_PRUNE` (3589) | on; the USER asked for the prune; `MTG_UNPRUNE=champion` already switches it off, and no script or test names it. The switch alone can go (-2 lines) |
| `MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY` (4343), `MTG_STUFFY_ORCHARD_CHAIN_CREDIT` (4546) | on, measured, named by no test, script or tool (COUNTED). Candidates for batch 5 of the dead-code plan |

## Healthy
- Stuffy Doll's host, target and scry rules, Red Elementals, Defense of the Heart's put menu (27-29 entries in its deck, against a limit of 128) and the Kessig Wolf Run folds state their proof and check it on the board.
- `LandfallProvider::LandSearchPickOrderKey` (7057) covers every input I could trace in `LandfallTitanAllowed` and `ReadLandfallColours`.
- `BeginCombatAttach` is long (199 lines) but uses one scratch board and undoes each move; I would leave it.

## Coverage
- The unread stretches total about 10,400 lines. My half, read in full: 409-535, 870-1010, 2834-4366, 4532-5279, 5455-6448, 6547-7176, 7424-7765 and 8616-9402 (5,302 lines, 1,367 of them comments).
- **The colleague's half starts at 9404** (`DecisionProvider::BounceSearchCandidates`).
- **Not checked:** the size of the play change in findings 1 to 3 and 5; whether the `*Def` flags behind the legend fold are right for each card; run time of anything.
