# TurnSolver.cpp 124576-130837 (the stretches the first reviewer left, second half)

Lines are `src/ai/TurnSolver.cpp` in the review2 snapshot unless another file is named. Nothing was built or run.
READ = seen in the code. COUNTED = grep or script. INFERRED = my reasoning, not reproduced.
"Identical" = play should not change. "Moves play" = needs an A/B and accepted ground truth.

## Findings

### TurnSolver_cpp_9y-1. The land fold still treats different lands as one, in at least eight shipped decks (bug, high)
- **READ.** When several hand lands share a signature (`land_sig`, 129212-129385), only one is offered as the land drop: the first in hand order
  (129622), unless one carries a `land_bonus` (129408). The others cannot be played at any budget while it is in hand. This is the defect
  `docs/design/land-signature-completeness.md` fixed twice before. The signature is a hand-written list of parameters. It never reads
  card types or basic land subtypes, and parameters added since the September audit are missing.
- **COUNTED.** I compared all 217 lands in `cards.json` with the fields `land_sig` reads, then looked for decks that hold both cards of a pair:

| Deck | Folded pair (copies) | What the signature misses |
|---|---|---|
| Modern Auras | Forest (1), Dryad Arbor (1) | Arbor is a creature: summoning sick, so no mana the turn it is played, but it can carry Auras |
| Kitty Equipment | Plains (8), Ancient Den (4) | Den is an artifact and counts for Puresteel Paladin's metalcraft. Its own card note calls this "LOAD-BEARING" |
| CMC Burn | Krosan Verge (4), Myriad Landscape (2) | two different land searches |
| Galadriel | Zhalfirin Void (4), The Grey Havens (2) | Havens also makes colours from legends in the graveyard |
| Mill | Island (3), Oboro (1) | Oboro returns to hand for {1}, which gives another landfall |
| Treasure Hunt | Lonely Sandbar (4), Remote Isle (1) | cycling costs {U} against {2}; the signature stores only "has cycling" (129227) |
| Minotaur, Soldiers | Cavern of Souls, Unclaimed Territory, Secluded Courtyard | Cavern's colours need the chosen creature type (`colored_creature_chosen_type`) |

  Creature Giving (Forest, Tree of Tales) folds too, but its card note says the artifact type matters only to a tutor. Slivers has Cavern, Sliver Hive,
  Territory and Courtyard in one group. The Forest / Boseiju pairs (Bruna, Keep Mana, Walls) differ only in legendary and an unmodelled ability.
  Not in one deck today: Teetering Peaks with Dwarven Ruins, Forgotten Cave with Smoldering Crater, Maze's End with a tapped search land,
  and the utility lands Rogue's Passage, Kessig Wolf Run, Contested Cliffs, Westvale Abbey.
- **Worst case.** Modern Auras with Dryad Arbor ahead of Forest: the untapped {G} for a one-drop is not on the menu.
- **Change.** (a) Add the missing terms. Use `land_bonus` where the extra is strictly optional (Oboro, Grey Havens), so the list does not widen;
  use the signature where the lands really differ (artifact, creature, search parameters, cycling cost). (b) Stop the list from going stale: a unit test over
  every pair of lands in the database that fails when two definitions share a signature and bonus but differ in types, subtypes or any other parameter, with
  an allow-list that gives a reason. (c) Compute signature and bonus once per card definition. Today each enumeration rebuilds the string from
  about 60 tests for every hand land. Keep the Blood Sun projection as a second cached value.
- **Lines** about 30 plus the test. **Play** moves in the decks above. **Risk** low; one extra land branch where both lands are held. **Effort** S-M.
  **Verify** with a fixed hand per row, then `--depth 8 --budget-ms 0` on games where both lands are in hand. `MTG_LAND_SIG_COMPLETE` is not involved.

### TurnSolver_cpp_9y-2. The plan sort does card lookups by name, and builds name lists, inside its comparator (inefficiency, high)
- **READ.** 130724-130785 sorts every land-drop plan list. For two plans of equal value that both play a land, the comparator calls `land_good_early_tapped` twice
  (130770-130771). Each call does `CardDatabase::Lookup(std::string)` (130648) and may walk the colours. The next test compares land-name strings (130775-130776).
- While the combo is live (`hold_fuel`, 130748-130753) each comparison also builds two `std::vector<std::string>` with `PlanCastNames`, only to ask if they are empty.
- The answers depend only on the plan, and the first only on its land name. There are far fewer land names than comparisons.
- **Change.** Before the sort, fill one small key per plan: `spends_nothing`, `good_tapped` (memoised per land name), `greedy`. Sort the index on that.
  `StableSortPlans` (3796) already sorts an index; let it accept a key vector.
- **Lines** about 30. **Play** identical (same comparator result, stable sort). **Risk** low; `MTG_PLAN_SORT_BY_INDEX_VERIFY` checks the order.
  **Effort** S. The gain was not measured; the cost is paid by every deck at every main-phase list.

### TurnSolver_cpp_9y-3. The searched banked hold is refused by a list test that is stricter than its own plan test (bug, medium)
- **READ.** 125533-125586 sets `pump_live` from the battlefield and the hand only: it needs a team pump or a firebreathing card already in one of them. Only then
  does the fan run, where `plan_reaches` (125562-125585) decides per plan. `plan_reaches` accepts a plan that casts Dragonstorm or Apex of Power
  (`c_fetch`) as bringing both the attacker and the pump: "it can land Lathliss or a hasty Scourge" (125506).
- **So** with Dragonstorm or Apex in hand, no Dragon that pumps in hand or play, and a banked land out, the list test says no and the plan test is never asked.
  Pump creatures cast from exile are missed as well. `docs/design/no-greedy-in-search-window.md` row 37b says "a Dragonstorm / Apex cast counts".
  The other side of the hold is then unfindable at any budget. How often a banked land is still untapped in such a turn is not known (INFERRED: rare).
- **Change.** `MTG_FB_HOLD_PLAN_REACH` is default on, adopted as sound, and documented. Make it unconditional and delete the hand scan and the `pump_live`
  block (125524-125558). Merge the two remaining battlefield passes (125489, 125511) into one.
- **Lines** about -50 plus the flag. **Play** can move Dragonstorm. **Risk** low; the existing cases (`test_dragonstorm_followups.cpp:621-647`) read as still passing.
  Add one with Dragonstorm as the only relevant hand card. **Effort** S.

### TurnSolver_cpp_9y-4. "Which land options does this card give?" is written twice, and the copies disagree (refactor, high)
- **READ.** 130024-130128 does it for hand lands, 130155-130231 for a land on top of the library or in exile. Both handle: double-faced land, a fetch that resolves on
  play (human hold, ranked lines, narrowed list), crack-on-play beside a hold, as-enters choice, searched shock payment, plain land.
- **The second copy is narrower:**
  - The as-enters choice and the shock payment are searched only when `source.exile > 0` (130170, 130176). From the library top, the land takes the default answer.
  - `LandPlayOffered`, the provider's land restriction, is applied to hand lands only (129574, 129600).
  - The Three Tree City float (130120) exists only for the hand.
- **Reach (COUNTED).** Courser of Kruphix is in one deck, Landfall, which has no such land. So the first point is latent.
- **Change.** `EmitLandOptions(const CardDefinition&, LandSource{top, exile})`, called from both places. Fix the first two points in a second step.
  The three `MTG_FETCH_FAN_CAP` copies (already listed for deletion) go at the same time.
- Same function: the two Karoo clone loops (129800-129812 and 129924-129943) are the same 13 lines with the same human-menu probe. One helper.
- **Lines** about -80. **Play** identical in step one, given the same call order. **Risk** low. **Effort** S-M.

### TurnSolver_cpp_9y-5. "Crack the fetch, then play the checkland" exists only for three card names, and costs a second full enumeration (refactor / inefficiency, medium)
- **READ.** 130546-130620 handles exactly Drowned Catacomb with Polluted Delta or Scalding Tarn, and only for `MillProvider` (`DecisionProviders.h:600`). To get the plans of one land
  it calls the whole of `EnumeratePlansWithLandUncachedBody` on the cracked board (130597), including every other land, all axes, folds and the sort, then
  drops everything that does not play the Catacomb (130602).
- **A line other decks may lack.** Held fetches crack after the land drop elsewhere, so an untapped checkland is not expressible. COUNTED: six decks hold a
  checkland and a one-life fetch (Mill, Donate, Boars, Morph, Worldfire, Enchanted Evening). It matters only where the fetch is held;
  `DonateProvider::ConsiderFetchHold` (`DecisionProviders.cpp:90643`) can hold one. I did not find a game.
- **Other points.** The first fetch found in plan order and its front target are used (130563, 130591). The comment says Mill's provider owns that rule, so it should live there.
  The block also splits a comment from its code: 130540-130541 describe `have[]` at 130622.
- **Change.** Take the test from parameters: any hand land with `checkland_subtypes` that would enter tapped, plus any held fetch whose crack puts an untapped land
  (`CrackPutsUntappedLand` exists). Give the body an "only this land" argument for the second pass. Move the block into its own function.
- **Lines** about 75 moved, 20 changed. **Play** identical for Mill if its rule is copied; opening it to Donate moves play. **Risk** medium. **Effort** M.

### TurnSolver_cpp_9y-6. `EnumeratePlansWithLandUncachedBody` is 1,820 lines with natural seams (refactor, medium)
- **COUNTED.** 129131-130950, of which 1,178 are not whole-line comments. One local scope holds 15 lambdas and the shared vectors `all`, `karoo_pos`, `offered_lands`.
- **Suggested cuts, in order of the code:**

| Lines | New function | Shares |
|---|---|---|
| 129153-129208 | `EnumerateNoDrop` | nothing |
| 129212-129446 | `LandSignature(def)`, `LandBonus(def)` at file scope | nothing (item 1) |
| 129448-129635 | `LandRepresentatives(state, is_pre_combat)` returning names | condemnation test |
| 129717-130009 | `struct LandPlanBuilder` with `Add`, `AddRankedFetch`, `AddKarooUntap` | `all`, `karoo_pos`, `offered_lands`, `pay_store` |
| 130024-130231 | `EmitLandOptions` (item 4) | the builder |
| 130298-130488 | `AppendLandPositions` | `offered_lands`, the defer range |
| 130527-130785 | `SortLandPlans` (item 2) | the greedy pick |

- **Lines** moves about 1,500. **Play** identical. **Risk** mechanical; it conflicts with open branches in this area. **Effort** M, one cut per landing. Do items 1, 2 and 4 first.

### TurnSolver_cpp_9y-7. The land-search pin fan repeats board work for every plan (inefficiency, medium)
- **READ.** 124915-125199 runs for every base plan of any deck with a land search. Per plan it:
  - looks up "Karametra, God of Harvests" by name (124923) and scans the battlefield for her (124925-124930). COUNTED: only Gods plays the card. Both answers are the same for every plan;
  - calls `values_of`, which returns a `std::vector<int>` by value even on a cache hit (124678), for each search action, twice for an activation under the duplicate folds (125059-125060);
  - compares each cast name with "Replenish" (124993), and a loyalty effect string (124969) for Hideaway plays.
- **Dead values.** In the attack fan, `tw` (125218) stores widths, but only `tw.size()` is ever read; the values come from `values_of`. So the `width_of` call at 125231 is
  wasted. `tdef.size()` can replace `tw`.
- **Change.** Hoist the Karametra count above the loop; return `const std::vector<int>&` from `values_of` over a `std::deque` or stable storage, because `vals_cache` grows;
  drop `tw`. When splitting the axes function, this block (860 lines, 124583-125447) divides as its own comments number it: positions (0), in-plan pins (1), attack (2),
  crack (2b), combat landfall target (2c).
- **Leftover gate.** 124612-124628 scans suspended cards to open the block for "fan (3) below", the upkeep pin. That fan is gone: the pin is now set only at the
  turn boundary (144831, 148293, 158903), and fans (0)-(2c) all need `deck_has_land_search`. Delete `upkeep_tutor_due` and its comment, about 17 lines.
- **Lines** about 60. **Play** identical. **Risk** low, except the reference lifetime. **Effort** S.

### TurnSolver_cpp_9y-8. `PreferMillFetchHold` copies each plan and rebuilds a hand map for each key (inefficiency, medium)
- **READ.** `key_of` (127471-127498) copies the whole `Plan` (896 bytes plus actions), builds an `unordered_map<std::string, int>` of the hand, erases actions, then builds a
  signature. It runs for every plan (127509 or 127522). The hand does not change between calls.
- The rule is written with four card names (127470, 127479, 127534-127535) and "3 per Crab". `landfall_mill_opponent` and `landfall_mill_target_player` hold those facts in `cards.json`.
  This extends the Mill names in TurnSolver_cpp_9x-4.
- **Change.** Count the hand once, outside the lambda, and copy the small counter per key. Build the signature from a filtered action list without copying the other plan fields.
  Then move the function next to `MillProvider`, using the parameters.
- **Lines** about 30. **Play** identical. **Risk** low. **Effort** S. Mill only; not measured.

### TurnSolver_cpp_9y-9. New sites of three known patterns (list)
**Whole-plan or whole-enumeration work with no charge and no stop poll in the block** (known: TurnSolver_cpp_9-6):

| Lines | Work |
|---|---|
| 130424-130456 | land-position probe: one `ApplyPlanDirect` per position per plan |
| 127397-127453 | held-fetch crack-first: a state copy, a crack and a full `EnumeratePlans` per target, recursive over held fetches, and repeated for every land option (129905) |
| 129767-129814 | Karoo-first untap plans: an enumeration per land the Karoo can return |

**Fixed limits read at every budget** (known: TurnSolver_cpp_9-10 and 9x-5):

| Line | Limit | Hidden |
|---|---|---|
| 125431 | combat landfall target: 4 classes | fifth class. `LandfallProvider` skips the axis by default |
| 125319 | Khalni cracks in combat: 3 | fourth Khalni |
| 124836 | crack subsets: at most 6 activations | all subsets at 7 or more; the comment says so |

**Hand-written "base plan" filters** (known: TurnSolver_cpp_9-4): 124632-124648, 125594-125601, 125652-125674. The look-top one is the odd one out.
It omits `fb_hold_choice`, `combat_transform_choice`, `militia_pride_pay_choice`, `mihail_pay_choice`, `well_combat_pay` and `attack_put_choice`, which the land-search one lists or predates.
Each gap would be a silent cross product. I did not check whether any deck mixes a look-top card with one of those choices.

### TurnSolver_cpp_9y-10. The landfall target count is written twice (refactor, low)
- **READ.** 125368-125408 repeats 120846-120882: `targeted`, `filter_of`, the battlefield scan for filters, and the class count with its memo. The later copy also returns "has a class with two members".
- **Change.** One `LandfallTargetClasses` helper returning `{classes, multi}`; the main-phase axis ignores the second value.
- **Lines** about -35. **Play** identical. **Risk** very low. **Effort** S.

### TurnSolver_cpp_9y-11. Small bugs and comments (bug / docs, low)
1. **Miracle twins do not merge as the comment says.** 127285-127288 doubles every plan because "plans with no draw converge after apply". READ: the pin is cleared only when a miracle
   is offered (`GameEngine.cpp:1293`), and it is part of the post-apply key (140174). So two no-draw twins keep different keys (INFERRED: both are searched).
   It fires only before the turn's first draw (127283), so mainly turn 1 on the play in Extra Turns (INFERRED). Fix: skip the twin for a plan with no action and a land with no draw trigger, or clear an unspent
   pin where the turn's last draw is past. Correct the comment. Budgeted play of that deck may move. About 10 lines, S.
2. **Overflow falls into the slow path.** The two Prophets fans set `fan = 0` when the product passes the `int` limit (125915, 126005), and the lazy branch needs `fan > 1`. So the largest case
   goes to the eager loop, which would build more than two billion plans. Needs, for example, nine events with ten victims, so latent. Use a 64-bit count, or stop loudly.
3. **Blood Sun reads printed values in three places** although `land_sig` uses the effective ones: `land_bonus(def->params)` (129611), the Karoo skip in the position loop (130400) and `land_good_early_tapped`
   (130649-130650). Effects: an extra land branch, a missing position clone, a tie broken on a tapped entry that no longer happens. Use `EffectiveLandDef` as at 129395.
4. **Wrong switch name.** 129268 says `MTG_LEGACY_LAND_SIG=1` restores the old signature. No code reads that name; it is `MTG_LAND_SIG_COMPLETE=0` (115935).
5. **Comments above the wrong code:** 127264-127267 (the main-2 enumeration body, now above `LibraryContainsMiracle`); 128153-128162 (`PbAxesAndTwins`, now above `PbVerifyFieldDiff`);
   115937 ("reimplements" the greedy land passes; 129644 says they are now shared).
6. **String lookups with an interned name in hand:** 124801, 124944, 124966, 125314, 125427, 127184 call `Lookup(a.card_name.str())` where `LookupInterned(a.card_name)` is used elsewhere in the file.

### TurnSolver_cpp_9y-12. Settled default-on switches in these lines (dead-code, low)
COUNTED: no use in `test/`, `scripts/` or `tools/`. None is in the earlier reports. Keep today's side, drop the switch; play identical.

| Switch | Line | Note |
|---|---|---|
| `MTG_BP_AXIS_W0_CLEAR` | 126052 | off restores a bug its comment documents |
| `MTG_PB_LAZY_LOOKTOP` | 125690 | off stores every variant (9.8 GB in the recorded case). Keep the eager path: callers without a lazy list use it |
| `MTG_PB_LAZY_TUTOR_RUNS` | 128312 | off returns to eager runs |
| `MTG_SOULBOND_DECLINE_AXIS`, `_AUDIT` | 127126, 127110 | off removes a searched option; the audit also counts in `SpellEffects.h` |

- **Keep for now:** `MTG_CASTDOM_INDEX` and `MTG_CASTDOM_VERIFY`. The all-pairs body (128775-128816) is the reference for the indexed one. It is a good candidate later: about 45 lines.
- **Lines** about 40. **Risk** low. **Effort** S. Check the documents that name them first.

## Checked and healthy
- **Land-search duplicate folds and the lazy pin storage** (125082-125198): cautious where the order is unknown; block bookkeeping is consistent.
- **Cast-dominance fold:** the hash only proposes pairs and full comparison decides; the kept plan must be payable.
- **Tutor-run compaction** (128310-128388): bases are never compacted, and it throws if one were.
- **Soulbond twins:** lazy and eager paths use one predicate. **Idle pass:** goes through the normal fans, as the rule asks.
- **Land positions:** each dropped position has a written argument, and human play keeps all of them.
- I found no `Solve` call and, apart from item 5's Mill rule, no engine front pick here.

## Suggested order
1, 3, 2 (small and valuable), then 11, 12, 10, 7, 8, then 4, 5 and 6.

## Coverage
- **Stretches left by the first reviewer:** 116301-116340, 116931-117246, 120145-126073 (less his extracts), 127045-127557, 128085-128500, 128682-128947, 129200-130837: about 8,650 lines.
  The second half starts near 124570; the colleague's report ends at 124582.
- **Read in full, comments included:** 124576-126073, 127045-127550, 128085-128500, 128682-128947, 129200-130837 (4,324 lines). Also 129127-129200 and 130925-130950.
- **Looked up for checks only:** `LandPlay.cpp` entry code, `GameEngine.cpp` miracle code, the provider hooks named above, `StableSortPlans`, 120835-120930, 112470-112530.
- **Item 1's method:** a script compared JSON parameters, so parameters the loader derives are not seen. I checked by hand the types and parameters of ten of the cards. Decklists are not in the snapshot; I read them with `git show HEAD:`
  from the shrines-rb worktree. That script ran past two minutes and the tool moved it to the background; it finished by itself and changed nothing.
- **Not reached:** nothing in my half. No speed was measured and no bug was reproduced in a game.
