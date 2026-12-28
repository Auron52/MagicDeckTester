# DecisionProviders.cpp, lines 72165-76294 (part 5, second half of what was not read closely)

Read-only. Nothing was built or run, so every play effect below is an expectation from the code. `DP` = `src/ai/DecisionProviders.cpp`,
`TS` = `src/ai/TurnSolver.cpp`, EDF = Eldrazi Displacer Flicker. Decklists come from the `shrines-rb` worktree, because the snapshot
has no `decks/`.

**Main message.** The code here is careful and mostly correct. Three things matter:
- EDF has two rule mistakes that can hide or misjudge a line (1, 2).
- The Selesnya discard policy still describes the list replaced on 2026-10-22 (3).
- Some EDF comments now say the opposite of what happens, which could lead someone to skip a ground-truth run (6).

## Findings

### DecisionProviders_cpp_5y-1. EDF never gets to put an Aura on Azorius Chancery, for a reason that is not true
- **Theme / value:** bug, high. Play can change.
- **Where:** `EldraziFlickerProvider::LandAuraHostCandidates`, DP 73649-73675. The `-100` is at 73666 and the cap of two hosts at 73673.
- **Read:** the comment (73642) says a Karoo "can be returned to hand by its own ETB, which would take the aura with it". The host list
  only holds lands already in play, whose enter trigger is over. Only another Karoo entering later could return it, and the list has one
  (main deck; none in the sideboard).
- **Effect:** Chancery makes two mana, so it is often the best host for the untap loop: with Overgrowth it gives four per untap. The
  penalty puts it last, and only two hosts are returned. It is offered only when fewer than two other unshrouded lands are in play.
  Autonomous play uses this list as the whole menu (TS 53427), at every budget. Human play is not narrowed.
- **Second problem, same function:** the comment promises that a host "UNTAPPED right now" is captured. The score is `yield * 4`, plus 2
  if untapped, so untapped only breaks ties. If the two best lands are tapped, no untapped host is offered, and an Aura that would pay
  for the next cast this turn cannot be found. The Jumbo Cactuar version (39537-39562) keeps the best land plus up to four untapped ones.
- **Change:** (a) delete the penalty; (b) return the best land plus the untapped ones, or fold identical lands and return every class.
  Do (a) alone first.
- **Size:** 1 line for (a), about 12 for (b). **Risk:** low for (a); (b) widens a menu this deck already finds expensive.
  **Effort:** S plus an A/B on EDF.
- **Check:** a scenario with Chancery and two other lands in play and Overgrowth in hand. `edf_shroud_blocks_second_aura` pins an attachment.

### DecisionProviders_cpp_5y-2. EDF's win projection charges an activation as if it were a cast
- **Theme / value:** bug, high. Affects the greedy solve: depth 0 and playouts beyond the horizon.
- **Where:** `ExtraLethalDamage` 73712-73722 and `ProjectsAlternateWin` 73826-73837; caller TS 76244-76256.
- **Read:** the caller pushes the `def` of every selected action. Both functions subtract the mana value of every non-null entry; the
  comment at 73716 assumes "nullptr: a non-cast pick". But blink actions carry the outlet's `def` (TS 59706 and 63182). The Stuffy Doll
  provider states the real contract: "`casting` lists the defs of every selected action, **including activations**" (4198), and it counts
  a cast only while a copy is in hand (4703-4716).
- **Effect:** the hand go-off plan "cast Drake, blink it with the Displacer in play" is charged 3 mana for the Displacer again; Emiel
  costs 4. With the outlet in hand too, it is charged twice. A real kill can then look unpayable and lose its "wins this turn" mark.
  The viewer's caller filters to real casts (TS 163025-163027), so the two callers disagree.
- **Limit:** only a loop assembled by the plan is affected (`loop.prospective`). The mistake only under-claims. I did not find a game it costs.
- **Change:** pull Stuffy's hand matching into a shared `CastsFromHand(s, casting)` and use it in both functions. Do not filter in the
  caller: Stuffy needs the activations.
- **Size:** about 20 lines. **Risk:** low. **Effort:** S plus an A/B at d0 and the play depth.
- **Check:** a unit test calling the projection with `{Drake}` and with `{Drake, Displacer}`, Displacer in play. The answers should match.

### DecisionProviders_cpp_5y-3. The Selesnya discard policy still describes the old list
- **Theme / value:** dead code and a policy question, high.
- **Evidence:** the buckets were settled on 2026-10-09 and 10-10. The current list was adopted on 2026-10-22
  (`v1-vs-current-selesnyalifegain.md`), and its analysis records "Discard analysis: status quo". It has no Accomplished Alchemist,
  Wellwisher, Selesnya Sanctuary, Blossoming Sands or Verdant Sun's Avatar. It added Heroes' Reunion, Fyndhorn Elves, Horizon Canopy and
  Razorverge Thicket.
- **Never fires for the current list**

| Rule | Where |
|---|---|
| Alchemist package, lever `MTG_SELESNYA_ALCHEMIST_BURST` | 72569-72580, 72715-72728, and `alch_pkg` at 73065 |
| Alchemist yield and rank | 72582, 72663 |
| Dead Sanctuary, Karoo ordering and mana | 72677, 72703-72704, 72729-72733, 72742-72743, 72897 |
| Avatar payoff kind | 72604 |

- **New ties, against your 2026-12-26 rule (every order full, no ties):**
  - Feed the Clan and Heroes' Reunion both rank 0 (73058-73063), so hand order picks which is kept. They differ: {1}{G} for 5 or 10 life,
    {G}{W} for 7.
  - Llanowar, Mystic and Fyndhorn share rank 2. They are interchangeable, but the rule still asks for a fixed order.
  - Brushland, Horizon Canopy, Razorverge Thicket and Branchloft Pathway tie on every land test (72738-72749), though Canopy and
    Brushland can cost life and Thicket can enter tapped.
- **The three proposed levers need a fresh look.** `WAVE_THREE_TURNS`, `WAVE_HARD_SLOT` and `PAYOFF_DISTINCT` were motivated by one hand
  holding a Wellwisher with a Sanctuary in play (72818-72821), and measured on 2026-10-20, before the new list. Re-measure on the
  current list before putting them to the USER; the recorded table no longer answers the question.
- **Change:** draft a short order for the current list for the USER. Then remove the rules above, or keep them for the archived v1 list,
  which still ships a full apparatus.
- **Size:** about 60 lines. **Play:** removing them is byte-identical for the current list; breaking the ties can move play.
  **Risk:** low. **Effort:** M. Tests S1, S8, S14 and S15 in `test_selesnyalifegain_discard.cpp` use the old cards.

### DecisionProviders_cpp_5y-4. EDF works out the same loop twice for every subset the greedy solve looks at
- **Theme / value:** inefficiency, medium to high. Cost not measured.
- **Evidence:** TS 76256 calls `ExtraLethalDamage` per subset. If that does not win, TS 76283 calls `ProjectsAlternateWin`. Each runs
  `RecogniseFlickerLoopProspective` (up to two battlefield walks and two heap vectors before any pair is priced) and `AvailableManaPool`.
  The comment at TS 75117 records the same shape in Maze's End: asking a board question per subset was about 23% of one game's time.
- **Change**
  1. One private `ProjectedLoop(s, casting)` returning the loop and the mana left. It replaces two copies of the same 15 lines, which
     must agree ("the two must agree", 73823), and is the place to fix 5y-2.
  2. Keep the board half (loop on board, available pool, outlets and untappers in play) for the length of the walk. Return at once when
     board plus casts lack an outlet or an untapper.
- **Watch:** the caller may pass a board with Orchard taps already applied, so key on that board, not on the walk alone.
- **Play:** byte-identical. **Size:** about 50 lines. **Risk:** low to medium. **Effort:** S for 1, M for 2.
- **Verify:** EDF digests, and a profile of a d0 game first.

### DecisionProviders_cpp_5y-5. The EDF Aura-range search builds candidates it already knows will fail
- **Theme / value:** inefficiency, medium.
- **Where:** `EdfRangeAurasBehindUntappers`, DP 75081-75133.
- **Evidence:** up to 63 orders are built (three vectors and a pairwise inversion count each), sorted, and only then tested against the
  known failing prefixes. `edf-slow-rollout-tail-2026-10-17.md` measured 337 million candidate orders for 78 million walks in one slow
  rollout. Memos landed since, so today's share is unknown.
- **Change:** the first walk already reports the failing position `seq_fp`. A candidate that moves nothing at or before that position
  starts with the same failing casts, so do not build it. If `seq_fp` is before `movable[0]`, return at once.
- **Condition:** keep today's path when `stack` is on and a shroud Aura sits at or before `seq_fp`, because the restacking could move it.
  Keep it too when `seq_fp` is -1.
- **Play:** byte-identical, since these candidates are skipped today by `dead_prefix`. **Size:** about 8 lines. **Risk:** low.
  **Effort:** S.
- **Verify:** `MTG_EDF_RANGE_STATS=1`: `cand_orders` should fall and `cand_walks` stay the same.

### DecisionProviders_cpp_5y-6. EDF comments that contradict the code
- **Theme / value:** docs, medium. The first row is the dangerous one.

| Where | Says | Actual |
|---|---|---|
| 73872-73873, 74010-74011; also `DecisionProvider.h` ~1833 and ~1846 | The Combo Off table decides only whether the button is shown; autonomous play is "byte-identical by construction"; the button is "EDF-only" | `TurnSolver::EdfComboOffShortcut` calls it **only** in autonomous play (TS 143172, 143206), and the autonomous discard uses its helpers (75715, 75742, 75829). Changing it needs a ground-truth run. The Alchemist has a table too |
| 75284-75300, 75315-75317, 75346-75351 | The wish ranking matters because of a tutor width: "width-8 that ships today" | The width was deleted on 2026-11-22 (`DecisionProvider.h:4139`). The ranking now only orders the list |
| 75303-75304, 75462-75463 | EDF is "not in the regression suite", so the off switch is "the only measurement route" | In the suite since 2026-10-17 (`regression_cases.sh:874`) |
| 74751-74757, 74768-74770 | The shroud Aura is cast last; ranks 1 to 3 | It is ordered by cost, `score - 1000` (74776-74812) |
| 74791-74794 | Stacking both Auras on one land "is no longer expressible" | `EdfStackShroudLast` (74923) does exactly that |
| 73294-73296, 73582-73584 | The menu holds the "generic small counts" | It holds only the largest one (see 5y-7) |
| 74420-74427 | | The same four-line paragraph is pasted twice |
| 76134 | Pod and Chord searches are "full" | They use a whitelist (76341-76390) |

- **Change:** rewrite or delete, about 80 lines. The first row is a new site of an error already listed for `SpellEffects.h` in
  `merged-style.md`. **Play:** none. **Effort:** S.

### DecisionProviders_cpp_5y-7. EDF offers "activate three times" but never "once" or "twice"
- **Theme / value:** possible completeness gap, medium. A decision for the USER.
- **Where:** `BlinkActivationCounts` 73344-73357 and `ManaSinkActivationCounts` 73594-73611 (`MTG_EDF_BLINK_KMAX`, `MTG_EDF_SINK_KMAX`,
  both on).
- **Read:** the menu is the single count `min(3, affordable)`, plus the go-off count. The code calls this "a measured provider narrowing
  and not a lossless prune": stopping early to leave mana for a later ability cannot be expressed. It also notes that for a blink the
  apply loop does not cover the "shouldn't continue" case. No budget brings the smaller counts back.
- **Evidence for keeping it:** 200 games per comparison, equal averages, 28% and 34% less time (2026-09-08). That predates your
  2026-10-06 rule that a large budget must be able to find every line.
- **Change:** compare on and off on EDF at `--depth 8 --budget-ms 0`. If nothing moves, record it and delete both switches. If something
  does, offer counts 1 and 2 in a later wave. **Risk:** cost; this fan was a known problem. **Effort:** S to measure, M to stage.

### DecisionProviders_cpp_5y-8. Off switches in the Combo Off table that nothing uses
- **Theme / value:** dead code, medium.
- **Evidence:** `MTG_COMBO_OFF_PROSPECTIVE`, `_BANKABLE`, `_EXACT`, `_FLOAT_ING` and `_UB_AURA` are default on. Each appears in one source
  file and in one or two design documents, and in no test, script or tool. All are environment-only, so a batch cannot compare them.
- **Change:** hard-wire them. Then `BankableMana` (74245-74249), `bank` (74692-74693) and the old Gorge arithmetic (74733-74736) go too,
  and `affords` becomes a call to `Fundable`. Move the seed-9 explanation to the design document.
- **Keep:** `MTG_COMBO_OFF_RULES` (used by `test/combo_off_replay_hunt.py:1409`) and `MTG_EDF_CO_WHY` (a script uses it).
- **Size:** about 45 code lines and 60 of comments. **Play:** none at defaults. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5y-9. `BlinkTargetCandidates` does work whose result is always thrown away
- **Theme / value:** dead code, medium.
- **Where:** 73207-73277. By default the function returns at 73273, before the attacker choice is read.
- **Evidence:** the "counter watcher" walk (73217-73223) and the attacker comparison (73232-73236) feed only the
  `MTG_EDF_BLINK_UNTAPPER_ONLY=0` arm. The USER settled it on 2026-10-21: "flickers should only target untappers". No test or script
  names the switch.
- **Change:** delete the switch, the first walk and the attacker branch, and shorten the comments (73195-73206, 73240-73268), which
  describe three successive rules. **Size:** about 55 lines. **Play:** none at defaults. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5y-10. `MTG_EDF_WISH_CAST_GATE` has a verdict: it can go
- **Theme / value:** dead code, low to medium. `merged-dead-code.md` lists it as "no verdict found, or a re-measure is owed".
- **Evidence:** the EDF ledger, line 6579: "the built gate is not the fix". Line 6637: worse together with `TUTOR_NARROW` (5.929 against
  5.714). Lines 6765-6769: "the wrong remedy as written", because it also strikes the outlet and untapper tiers. The code comment asks
  for a re-measure once the deck has a value leaf; it has one now, but the ledger wants a different rule, not this one.
- **Change:** delete the lever (75336-75355, 75360-75361). Keep the ledger's idea ("castable within a turn or two") as deferred work.
- **Bonus:** with the two rejected `WISH_SINK` levers (already listed), the hand and library scans at 75392-75411 go as well. They run on
  every call today and nothing reads them at defaults. Mode 1 of `MTG_EDF_TUTOR_RANK` is also unused.
- **Size:** about 75 lines. **Play:** none at defaults. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5y-11. The Alchemist route's origin diagnostic has answered its question
- **Theme / value:** dead code, low. Raise it with the already listed `APPLY_CLEARBP`.
- **Where:** `MTG_AA_ROUTE_ORIGIN`: 71239-71252, 72250, 72260-72275, 72391-72445; TS 4596-4597, 63253, 96704.
- **Evidence:** the ledger records two causes found with it, both fixed and on by default (`ROUTE_TAPE`, line 2704; `KEY_GY_NAMES`,
  line 3430). It stamps the action, so "play may move" when it is on (72391).
- **Change:** delete about 85 lines. Keep `BoardText`; the route trace uses it. **Play:** none at defaults.
  **Effort:** S.

### DecisionProviders_cpp_5y-12. Repeated blocks
- **Theme / value:** refactor, low to medium. All byte-identical, effort S each.

| Block | Sites | Change |
|---|---|---|
| "Cheapest repeatable draw on our board" (about 14 lines) | 56500-56524, 56670-56686, 74128-74142, about 57380-57394 | One `CheapestRepeatableDrawMv(s, c)` |
| Living Wish test written out | 56593, 56737, 56892, 72094, 74197, 74533, 74543, 75396, 75401 | `comboroute::IsWish` (57991) already exists; move it above the first use |
| Tutor ranking record and comparator | 75413 with 75444-75450; 76214 with 76227-76233 | One `RankTutorNames(all, score_fn)` |
| "Strict coloured pips" of a cost | 74802-74805, 74873-74875 | One helper |
| `NotePodRoles` run twice in one call | 76198, and again inside `PutTargetPolicy` (76248) | Build the policy from the roles already computed |

### DecisionProviders_cpp_5y-13. Splitting the two long discard functions
- **Theme / value:** refactor, low. The 647-line Selesnya and 545-line EDF functions are already numbered in sections, so they can be
  followed. The obstacle is about 25 lambdas in each that capture everything.
- **Change**
  - Selesnya: move `project_m2` and `project_m3` (72784-72869) into a small `ElfProjection` struct. They enumerate the same deployment,
    and it is the only part that is hard to test alone. If the proposed levers are dropped, `project_m3` (about 60 lines with comments) goes.
  - EDF: move the land split (72 lines, 75768-75826) and the tutor reach test (75875-75917) into free functions.
  - Do this after 5y-3, which removes part of the first one.
- **Play:** byte-identical. **Risk:** low. **Effort:** M.

## Healthy, no action
- **EDF discard logic** (75554-76098): I traced every card class to a shed tier and found none missing. The board, slot and tutor rules match
  the header, including the only-win-con rule (R8).
- **Combo Off arithmetic** (`SupplyFor`, `Fundable`, `GorgeFundable`): the mixed-schedule bound is derived correctly.
- **Alchemist route apply** (72251-72387): replays on a copy first and falls back to the proven board. The checks are in the right order.
- **EDF cast order** (74849-74879): a full order, with the name as last tie-break.
- **Melira Pod tutor rules** (76102-76284): read from parameters, whitelist attributed to the USER. Ranger of Eos's pair is a fixed provider
  pick by the USER's rule; the second card (a dork) is only "could be" in that rule.

## Coverage
- **How I split it:** the first report's unread stretches total about 8,260 lines: 61036-61235, 64072-64160, 66831-66909, 66966-67299,
  67440-68793, 69236-69544, 70075-71488 and 71814-76294. The second half starts at about 72165.
- **Read in full:** 72165-76294, comments included. The first report had covered only its endings, flags and selected sites.
- **Read outside it, for context:** DP 56560-57200 (loop recogniser, mostly without comments), 39537-39562, 4194-4222, 4700-4716,
  76294-76420; the callers in TS near 53427, 59560-59712, 59960-60060, 63150-63262, 75060-75160, 76215-76330, 143085-143250 and
  162975-163040.
- **Not checked:** any timing; whether 5y-1 or 5y-2 changes a real game; the generic parent functions these policies fall back to.
