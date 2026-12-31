# DecisionProviders.cpp 76295-91553, second look, second half (from line 82250)

Read-only. Nothing was built or run, so no finding is reproduced by a game.
READ = read in the code or docs. COUNTED = grep over the snapshot. INFERRED = my reasoning, not tested.
Line numbers are in `src/ai/DecisionProviders.cpp` unless a file is named.

My half starts at Shadowborn's reachable-mana code (:82250). It covers the code the first reviewer skimmed or only outlined: the rest of Shadowborn,
Maze's End, parts of the Elves, Keep Mana's prunes and Cantrips. The end of the page lists what I read and what I did not reach.

| # | Finding | Kind | Changes play? | Effort |
|---|---|---|---|---|
| 1 | Heap Gate: a second copy of the "strict" rule can never run, and the whole older rule runs only when a switch is turned off | dead code | no | S |
| 2 | Maze's End: the mana bound that protects plans from a fold is not an upper bound with two Amulets or a Baldur's Gate | bug, latent | rarely | S + A/B |
| 3 | Cantrips: 75 lines, a board copy and a hard-coded land list to score one card | refactor | small | M |
| 4 | Maze's End: action keys built as strings, written twice, for every plan | inefficiency | no | S |
| 5 | Maze's End tutor menu: a costly sort, then a second pass over the same facts | inefficiency | no | S |
| 6 | Shadowborn's two mana counters disagree on tapped and staged cards | bug, small | rarely | S |
| 7 | `ShadowbornProvider::TutorCandidates`: four scans that should be one, and how to split it | refactor | no | S |
| 8 | Discard and put-back rankings that still fall back to hand order | rule question | yes | S + A/B |
| 9 | Comments above the wrong function, or out of date | docs | no | S |
| 10 | `Retain` (325 lines): where to split it | refactor | no | M |
| 11 | New sites of known patterns | mixed | no | S |

---

## DecisionProviders_cpp_6y-1. Heap Gate: one unreachable block, and an old rule kept behind a settled switch

- **Unreachable (READ).** `MazeHeapTreasureAdmit` (:85327) returns at :85350-85357 when `MazeHeapStrictOn()` is true. The same test at :85385-85389 can never be true.
  Its ten-line comment (:85377-85384), which quotes the USER, therefore describes code that never runs.
- **Reached only with the switch off (READ).** `MTG_MAZE_HEAP_STRICT` is ON by default (`src/core/SpellEffects.h:67050`, "-5 turns / 550, cheaper"). `docs/design/analysis-Maze's End.md:4145` calls it the
  "USER's rule". With it on, these never run: `MazeTreasureBinds` (:85272-85316), `spends`, `akey`, `pkey` (:85332-85349), and :85358-85403.
- **Change, step 1:** delete :85385-85389 and move the USER quote up to :85350. About 5 lines, byte-identical.
- **Change, step 2:** delete the switch and the older "leftover or binds" rule. `MazeHeapTreasureAdmit` becomes one short loop. About 125 lines including comments.
  - Also remove the two entries in `src/ai/HeuristicArm.h` (:985, :2223) and the switch test in `PerformLastChanceTreasure` (`SpellEffects.h:67055`). Keep the human-play and unpruned tests there.
  - Tests that turn the switch off: `test_mazes_end_p5.cpp:228, 344, 476, 496` and `test_mazes_end_i4.cpp:133`.
  - Check the comment and logic at `AIEngine.cpp:6464`, which refers to the switch.
- **Risk:** low. **Effort:** S. Step 1 can go in at any time. The rule itself is the USER's, so only its rejected predecessor goes.

## DecisionProviders_cpp_6y-2. The Maze's End "keep" bound is not an upper bound

- **What it does (READ).** `CastDominanceKeep` (:85085) decides when a plan must survive the "same plan plus a free cast" fold, because its unspent mana could still pay an activation outside the main phase.
  It estimates that mana as `u0 = untapped sources + floating mana + lands that may still enter - mana spent` (:85143). The comment at :85078 states: "Every bound only over-counts ... so the error is toward keeping."
- **Where it under-counts.** Each land that can still enter adds exactly 1 (:85142-85144).
  - **Two or more Amulets of Vigor.** Each tapped entry then also floats mana, as this file says at :83672 and the design document at :511. A land is worth 2 or more. That extra mana can pay for the plan's own casts, which leaves other sources untapped.
  - **Baldur's Gate in hand.** It taps for {2} and makes one mana per other Gate (`cards.json`: `mana_per_creature_feeder_generic` 2, `mana_per_other_controlled_subtype` "Gate"), so its net gain grows with the Gate count.
  - **Baldur's Gate already in play.** Each Gate that enters raises its output by one, on top of the entering land's own mana.
- **Effect (INFERRED).** `u0` can fall below the real figure. The function then returns 0 and the plan is folded into one that spent the mana on a cast. The lost plan is the one that could still have activated Maze's End ({3}) in a
  Manabond or Burgeoning window. This holds at every budget, so it touches the "a line must be findable at large budget" rule. I have no game that shows it. The deck's second Amulet makes it uncommon.
- **Change.** Multiply `enter` by `max(1, EnteringTappedUntapperCount(s, me))`. When a scaled mana land is in play or in hand, add its possible growth, or simply treat the bound as met. Add two unit cases beside the P7c tests: two Amulets, and a Baldur's Gate in hand.
- **Size** about 8 lines. **Play:** a few more plans kept in Maze's End. **Risk:** low; it can only keep more. **Effort:** S plus an A/B.

## DecisionProviders_cpp_6y-3. Cantrips: a very large test for the value of one Manamorphose

- **Evidence (READ).** `future_mm_payable` (:91199-91278) asks: "will the lands we already have pay for Manamorphose next turn?" The answer only chooses between scores 105 and 30 at :91294. To get it, the code:
  - rebuilds the opponent's scheduled creature from the spawn table and compares every field of the card and the permanent (`passive_spawn`, :91213-91242);
  - accepts only six named lands (:91260-91261) and five named basics on the other side (:91256);
  - copies the whole `GameState`, untaps it by hand (:91264-91274), and runs the payment solver on it.
- **Problems.**
  - The hand-written untap repeats five or more permanent flags. A flag added later to the real untap step will be missed here.
  - The land names are a hidden contract with the decklist. All five land types in today's list plus Mountain are covered (checked against `decks/Cantrips`). Swap one land in a screen and the test silently answers "no", so the two arms rank Manamorphose differently.
  - The strictness guards against states a goldfish game does not produce. `test_cantrips.cpp:3449-3486` exists mainly to test that guard: it alters the spawned body in at least 15 ways.
- **Change.** Replace the names with parameters: any land of ours that makes mana and has no "does not untap" flag. On the other side, skip any body whose definition lookup is empty. If a shared "untap our permanents on a copy" helper exists, use it; otherwise write one beside the real untap step.
  A simpler option to test in the same A/B: score by "we have at least two lands, one of them red or green capable", with no board copy.
- **Size** about 75 lines to 20, plus the mutation test. **Play:** the first form should be identical on the shipped list; the simple form needs an A/B. **Risk:** low to medium. **Effort:** M.

## DecisionProviders_cpp_6y-4. Maze's End builds string keys for every plan, with the builder written twice

- **Evidence (READ).** `akey` and `pkey` in `MazeHeapTreasureAdmit` (:85337-85349) and in `MazeIdleFetchAdmit` (:85441-85453) are the same code. Each key makes four `to_string` calls and a chain of joins per action, then a sort and a join per plan.
- **Which copy matters.** With the default switches only the second runs. It runs whenever an untapped Maze's End is in play (:85248), over the whole plan list, twice: once for plans with a fetch and once for plans without.
- **Same pattern as** the known `ElvesScalingAdmit` item (DecisionProviders_cpp_6-6), so one helper can serve both.
- **Change.** Hash the same seven fields into 64 bits per action using the interned name ids. Combine the action hashes in a way that ignores order, and keep `hash -> plan index` with an exact compare on a hit. A false match here would delete a plan, so do not drop the compare.
- **A cheaper first step:** return before building any key when no admitted plan has a Maze's End fetch.
- **Also in this function:** `MazePlazaPayable` (:83208) copies the whole `GameState` for a payment probe. The hand loop at :85428 calls it once per Gateway Plaza held, each with the same question. Ask once.
- **Size** about 40 lines fewer once item 1 is done. **Play:** byte-identical. **Risk:** low with the exact compare. **Effort:** S. No profile, so the gain is unmeasured.

## DecisionProviders_cpp_6y-5. Maze's End tutor menu: work that is repeated or thrown away

All READ, all byte-identical to fix.

- **The costly sort.** `TutorCandidates` sorts every library name with `tier` inside the comparator (:83458). Each comparison runs up to two database lookups by string and two battlefield scans with string copies. The comment at :83743 records the same mistake in the Gate tap order as "~47% of a Maze's End 2HG crossing", fixed there by computing each key once.
  Use the same fix here. The smaller sort at :83510 has the same shape.
- **Facts gathered twice.** The function finds "do we hold a Maze's End" by hand (:83440-83449) with its own copy of `MazeIsMazeDef`. `MazeRestrictLandTargets` then calls `MazeHoldingsOf`, which reads hand, battlefield and library again.
- **Talon Gates searched twice.** :83371-83382 and :83412-83425 run the same loop with the same tests. The first result, `talon`, is exactly what the second adds unless the list already has it. The second block becomes `if (!talon.empty() && not in out) out.push_back(talon);`. This removes about 13 lines and one place for the two to drift apart.
- **Library counts per name.** `MazePickNewNameGate` (:83328-83336) walks hand and library once for each candidate name, comparing `m_name.str()`. One pass that counts by interned name is enough. `MazeControlsGateNamed` (:83144) also compares strings and is called from at least eight places in this range.
- **One idiom, three spellings.** `MazeAutonomous()` exists, yet :83466, :83591 and :83680 write out the same test.
- **Size** about 45 lines touched, 30 fewer. **Effort:** S.

## DecisionProviders_cpp_6y-6. Shadowborn has two mana counters that disagree

- **Evidence (READ).** `ShadowbornReachableMana` (:82286) is the older counter. `ShadowbornEarliestTurnToBar` (:82363) replaced it for most uses. Only two calls outside tests remain: "mana this turn" (:82664) and "board only" (:83054).
- **Differences in "this turn" mode:**
  - A tapped Lake of the Dead still adds its +3 (:82305, :82315). The newer code counts untapped Lakes only (`Ku`, :82395).
  - A tapped mana artifact still counts in full (:82308). The newer code keeps a separate untapped total (`perm_u`, :82398).
  - Staged cards in hand are counted (:82320-82337). The newer code skips them (:82442).
- **Effect (INFERRED).** `now` can be 3 or more too high after a Lake was tapped. The tutor then believes an Apostle in hand is castable, treats it as fodder for Culling the Weak (:82679-82687), and may rank Culling above Dark Ritual. It changes the order and never removes a name.
- **Unused mode.** No caller outside tests uses "two turns, with hand". Twelve or so checks in `test_shadowborn_int4.cpp` and `int5.cpp` do, so they protect a mode that play no longer reads.
- **Change.** Give the older function the untapped and staged tests. Then, when convenient, take both remaining answers from the newer function's board section and move the tests over.
- **Size** 4 lines for the fix, about 60 fewer if merged. **Play:** may move Shadowborn slightly. **Risk:** low. **Effort:** S.
- **Small note.** In the newer function the amount stored for a Lake card (:82423) is never read. The code uses a default of 3 (:82382), which is right only because Lake of the Dead makes 4.

## DecisionProviders_cpp_6y-7. Shadowborn's tutor function: merge the scans, then split it

- **Evidence (READ).** `TutorCandidates` (:82542-82766, 225 lines) scans battlefield and hand at :82572-82588 and again at :82593-82603, to set two flags the first pair already visits. A third pair follows for fodder (:82666-82681) and a fourth for the engine creature (:82741-82744).
  The discard function has its own version of the engine search (:82820, :82847-82854). The two search zones in a different order, which does no harm because the deck has one such creature.
- **Change.** One `SbBoardFacts` built once: stone in play, stone held, Apostles in play and in hand, fodder, tutors that sacrifice, engine definition. Then four helpers that match the existing comments: classify names, Culling's target test, rank the mana tier, fallback pick.
- **Keep the USER quotes** with the helper they govern. They are clear and correct as written.
- **Size** about 40 lines fewer. **Play:** byte-identical. **Risk:** low. **Effort:** S. Do it after item 6.

## DecisionProviders_cpp_6y-8. Rankings that still fall back to hand order

The USER's rule of 2026-12-26 is that a drafted order has no ties. These lists are live by default:

- **Cantrips chain cards (:91298-91299).** Opt and Sleight of Hand both reach the default 60 with no entry of their own. A `stable_sort` (:91308) then keeps hand order, so discards and Brainstorm put-backs depend on draw order.
- **Cantrips lands (`land_score`, :91146-91159).** Steam Vents and Sulfur Falls get the same score whenever both enter untapped.
- **Elves discard (:89146, :89151).** Llanowar Elves, Elvish Mystic and Fyndhorn Elves all rank 3; equal lands and equal threats fall to `a > b`, the hand position.

**Change.** Add an explicit last key per card. My proposal for the first is Opt 61, Sleight of Hand 60, since Opt is an instant. Ask the USER to confirm, and add a unit test that no two different cards of the list compare equal.
The known Elves cast-order item (DecisionProviders_cpp_6-11) is a different list; ask both questions together. **Play:** moves these decks a little. **Effort:** S plus an A/B.

## DecisionProviders_cpp_6y-9. Comments to move or correct

- :83659-83663 explains The Black Gate and the Amulet, but sits above `LandEntryOrderClass`. It belongs to `LandEntersUntapped` (:83701). Another function's comment was inserted between them.
- :91006, :91011 say "PRIVATE prototype". Cantrips' bucket bottoming, built on this ranking, is marked "SHIPPED" with a USER date at :91412.
- :85078 "Every bound only over-counts": not true, see item 2.
- :85377-85384 describes unreachable code, see item 1.
- :91507-91520: with both switches at their defaults the function always returns false, because the second switch is tested first. The older switch, `MTG_CANTRIPS_RESPONSE_PRUNE`, now has no effect unless `MTG_CANTRIPS_PREP_CAST_PRUNE` is off.
  Both are USER-approved (2026-12-24), so say this in the comment. Later, the older switch can go: about 5 lines and one slot.

## DecisionProviders_cpp_6y-10. `cantripsbuckets::Retain`: seams

325 lines (:91053-91377), with nine lambdas that share about fifteen local variables. The logic is sound where I checked it; the trouble is following it. Natural pieces, in order:

1. **Supply census** (:91058-91110): battlefield and fixed cards into one struct. Colours are read twice because a filter land needs a feeder first; a "two passes" helper says that plainly.
2. **Threat pick, then land loop** (:91138-91184).
3. **Payment questions** (:91187-91278): affordable now, affordable next turn. See item 3.
4. **Chain scoring and the Bolt pair rule** (:91279-91346).
5. **Fill and overflow** (:91347-91375).

**Name the numbers.** The scores 200, 110, 105, 90, 85, 80, 65, 60, 50, 45, 30 and 25 decide what is kept. One table with a line per card would make the order reviewable, and would settle the tie in item 8. **Play:** byte-identical. **Effort:** M.

## DecisionProviders_cpp_6y-11. New sites of known patterns

- **Same environment name read in more than one place:** `MTG_MAZE_RANK_SPENDABLE` (:83394, :84410) and `MTG_RANK_OBJECT_COLORS` (:11763, :83395, :84411). One reader each.
- **Card names decide behaviour:** Cantrips (:91019-91021, :91030, :91189, :91256, :91260, :91289-91298) and Keep Mana (:89401-89403, :89473-89475). Keep Mana's names are the USER's stated picks, so leave the choice and only store interned names.
- **String copies in a comparator:** `keepmanaprune::OrderPicks` (:89392) builds strings "Breeding Pool" and "Forest" on each comparison.
- **Linear search by card number:** `StorageLandsProvider::PruneXBurnTargetSets` (:89348) scans the battlefield once per target set. The sets are short, so this is low priority.
- **`static_cast<std::size_t>` noise:** the Shadowborn discard function is the worst case I read. Elves' `at()` lambda (:89083) is the local remedy already in the file.

---

## Checked and healthy

- Shadowborn's discard order and its route search follow their long comments step by step. The horizon limit falls back to a full rule set rather than hiding cards.
- Maze's End: the winning-fetch fold (:83484), the one-colour rule, the never-used colour restriction, and the Gate tap order. Each states its premise and leaves human play alone.
- `MazeIdleFetchAdmit` removes only plans for which a larger plan is on the list, and the reveal guard is argued from a named game.
- Genesis Wave's X cap (:88178) is a fair dominance argument, and the code matches it.
- Keep Mana's search prunes and main-2 deferral are short, clear, and carry their rulings.

## Coverage

- **Read closely:** :82250-83139 (Shadowborn mana, tutor, discard); :83140-83760 (Maze menus, land entry, tap order); :85002-85160 and :85216-85560 (cast dominance and plan filters); :89064-89206 (Elves discard); :91000-91553 (Cantrips, all).
- **Read with comments shortened to one line:** :88150-88222 (Elves X choice); :89344-89536 and :89806-89884 (Storage Lands burn sets, Keep Mana prunes and deferral). I did not check every comment there against the code.
- **Not reached:** Maze :83761-85001, which holds the winless certificate, the mana ranking, the fetch evaluation and the crossing dump; :85171-85215; the Elves hand walk `ElvesOrderPays` (:88328-88514), the chosen-plan census (:88055-88149) and the plan filter at :88882-88958; Keep Mana's bucket code (:89538-89805), which the first reviewer read.
  The certificate (:84068-84376) is the part most worth a further look, because an error there removes a winning line without a trace.
- **Left to my colleague:** everything before :82250.
- **History:** no `git log` was used. Switch status comes from comments, tests and `docs/design`.
