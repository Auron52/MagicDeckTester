# TurnSolver.cpp 116301-130837: the stretches the first reviewer did not read closely (first half)

Read-only review. Nothing was built or run. Lines are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named.
**READ** = seen in the code. **COUNTED** = grep or inline script. **INFERRED** = my reasoning, not reproduced.

**In short.** One real search bug: World War Hulk's free-creature choice never offers the first creature in hand (item 1).
One easy waste: the Land's Edge block does heavy per-plan work for every deck, and a flag that would stop it already exists (item 2).
The rest is Mill card lists inside the engine, more fixed limits, and near-duplicate blocks.

## Findings

### TurnSolver_cpp_9x-1. World War Hulk chapter I: the first candidate in hand can be unfindable (bug, high)
- **READ.** The axis at 121817-121883 emits ranks `k = 1 .. W-1` and a decline. Its comment (121866) says "k = 0 is the heuristic's
  own pick, which the base plan already carries". That is not what the consumer does:
  - `PerformSagaFreeCast` (`src/core/SpellEffects.h:64385-64407`) builds `cand_slots` in **hand order**.
  - With no pin it takes the slot with the best trial score (64422-64449), which can be any of them.
  - With a pin it takes `cand_slots[k]` (64463), an index into hand order.
- **Effect.** Two candidates, A first in hand and B second, and the score prefers B. The base plays B, rank 1 also plays B, and the third
  option declines. **A is never tried at any budget.** With more candidates the first one is missing whenever the score prefers another.
- **Second gap.** `W = min(3, names)` (121850): with four or more different creatures, the fourth and later are missing too, unless the score picks them.
- **Reach.** World War Hulk is the only card with the parameter. Stompy Surprise plays two, with about 14 different green creatures.
  I did not look for a game that lost a turn. No file under `test/` mentions `saga_ch1_choice` or its global.
- **Change.** Emit every rank `0 .. names-1` plus the decline, and drop the 3. One rank repeats the base; the post-apply dedup is the usual
  place for that (INFERRED that it covers this pin). Cheaper alternative: rotate `cand_slots` so the scored pick comes first.
  Correct the comments at 121810 and 121866. Add a unit test with three candidates where the best-scored one is not first.
- **Lines** about 5, plus a test. **Play** can move, Stompy Surprise only. **Risk** low. **Effort** S.

### TurnSolver_cpp_9x-2. The Land's Edge block runs its full per-plan test for every deck (inefficiency, high)
- **READ.** 121405-121481 has no deck gate, only a flag round its library walk (121443). For every deck, on every outer list, it scans the
  battlefield and hand. Then **for each base plan** it scans the actions and calls `PlanOpensBreakpoint(state, p)` (121465), before the
  test that rejects the plan (121466). The merged report (E3) already lists that call as expensive, but only as something to share.
- For every deck but one the answer is always "skip". Land's Edge is the only card with `discard_land_damage`, and only Treasure Hunt plays it.
- **Change.** Add `state.deck_has_discard_land_damage` to the outer `if`. The flag covers mainboard and sideboard
  (`GoldFishRunner.cpp:1842`), is widened for cards that can arrive from an opponent (:2854), and defaults to true in an unstamped state.
  Also move the `PlanOpensBreakpoint` call after the cheap tests: it is needed only when `le_reachable`, or when `L == 0`.
- **Lines** 1-4. **Play** identical. **Risk** very low. **Effort** S. **Gain** not measured; do it before the larger E3 work.

### TurnSolver_cpp_9x-3. Ten more axes scan the board or every plan for one deck's card (inefficiency, medium)
Known pattern (TurnSolver_cpp_9-12, merged E14); these are new sites. READ; none has a deck gate on its scan.

| Lines | Card | Paid by every deck |
|---|---|---|
| 121522-121613 | Goblin Lackey | battlefield twice, hand twice, pre-combat. `cands_now` (121524) is used only if a default-on switch is off |
| 121902-121943 | World War Hulk, Kiora | battlefield; then every action of every plan |
| 122124-122184 | Athreos | battlefield with a shroud test; every action of every plan, twice if a lazy tutor fan is live |
| 123062-123117 | Emperor Mihail II (timing) | every action of every plan |
| 123127-123147 | Emperor Mihail II (payment) | battlefield; a name compare on every action |
| 123191-123216 | Leaf-Crowned Visionary | battlefield; every cast of every plan. Runs in continuations too |
| 124034-124073 | Well of Lost Dreams | battlefield; every cast of every plan. Runs in continuations too |
| 124181-124222 | Militia's Pride | battlefield; variant filter plus every action of every base plan |
| 124256-124276 | Ilharg | battlefield, hand |
| 124396-124456 | Xenagos | same as Athreos |

- Each parameter belongs to one card, two for the Saga row. `a.card_name == "Replenish"` (4 sites) and `== "Emperor Mihail II"` (7 lines)
  are full string compares (`src/core/NameRegistry.h:71`).
- **Change.** One `uint64_t deck_axis_mask` on `GameState`, one bit per axis, set with the other deck flags. Test the bit first in each block.
  Fill it from a small table of (bit, predicate on `CardParams`), so a new axis adds one row. `deck_has_combat_put` already exists for Lackey.
- **Trap.** The bit must also cover sideboard and opponent cards, as the existing flags do, and must default to "on". Athreos and Xenagos can also arrive through Replenish.
- **Lines** about 40. **Play** identical. **Risk** low. **Effort** S-M. **Gain** not measured.

### TurnSolver_cpp_9x-4. Mill's whole card list is written into the engine three times (refactor, medium)
- **READ.** The Hedron Crab axis (120983-121137) decides which masks may be folded by comparing names: 10 names per permanent (120997-121001),
  19 per library card (121025-121033), then lands and casts (121049-121081). Only `MillProvider` turns these folds on (`DecisionProviders.h:601-604`).
- **Costs.** (a) Editing the Mill list silently switches the fold off: it fails safe, but nobody is told. (b) The board name test runs for every
  deck with a landfall card, before anything checks for a Crab. The `period <= 0` exit is inside the plan loop (121111), though it is constant.
- **Change.** Move `trigger_bound` behind a provider method, for example `HedronTriggerBound(state, plan)`, with -1 for "unknown".
  Replace names by parameters where one exists. Leave the block early when `period <= 0`, or when no Crab is on board and no plan casts one.
- **Lines** about 90 leave the engine. **Play** identical if the rules are copied. **Risk** low. **Effort** M; the early exit alone is S.

### TurnSolver_cpp_9x-5. More fixed limits that hide options at any budget (bug against a project rule, medium)
Known pattern (TurnSolver_cpp_9-10, the 27-variant products); new sites, all READ. "Hidden" means not offered even at `--budget-ms 0`.

| Line | Limit | Hidden |
|---|---|---|
| 120912 | landfall counter target: 4 | fifth and later target class (Phylath, Scythecat Cub) |
| 120963 | land's enter pump target: 4 | fifth and later creature class (Teetering Peaks) |
| 121614, 36072 | Lackey put: `MTG_LACKEY_WIDTH`, default 2 | the provider's third-ranked put. Measured the same at 3 and 4 (36068) |
| 121763 | land to sacrifice: 4 | fifth and later land name. Also changes one sacrifice at a time, never two together |
| 121850 | Hulk chapter I: 3 | see item 1 |
| 121958, 121963 | Hulk and Kiora later chapters: 4 | fifth and later target |
| 122905, 122937 | Karoo bounce: `kBounceSearchWidth` = 3 (`DecisionProvider.h:5145`) | fourth-ranked land |
| 124541 | Bloodline Keeper transform: 3 sources | fourth source |

- **Change.** These are ranked lists, so a provider prune or a budget-staged tail fits, as for the 27-variant caps. First count how often each limit
  binds. Start with 120912, 120963 and 121958: a wide board exceeds four creatures easily, unless the class fold merges them.
- The Lackey and Karoo widths rest on measurements or provider ranking; treat them as the USER's to change.
- **Play** can move. **Risk** larger lists. **Effort** S to count, M to stage.

### TurnSolver_cpp_9x-6. Three combat choices cannot be taken back once a pin is in the state (bug, latent, low)
- **Background.** A plan without a pin inherits the one the state holds. So a fan must also offer "none" when a pin is live;
  `StatePinVariantRanks` (116341) and `StatePinFrontIsVariant` (116359) exist for this.
- **READ.** Militia's Pride emits only `n = 1 .. bound` (124218, 124230). Well of Lost Dreams emits only `x = 1 .. cap` (124148).
  Neither reads the inherited value, so with a live pin "pay nothing" is missing and one variant repeats the base.
  Bloodline Keeper handles it for listed plans (124543) but not for its synthesised pass (124571-124577).
- **Reach (INFERRED).** Pride's pin is cleared when read (`SpellEffects.h:38091`), so this needs a second outer main-phase search in the same
  turn, before combat. Kithkin plays the Pride and Clerics the Well. No failing game is known.
- **Change.** Use `StatePinFrontIsVariant(inherited, 0)` in all three, and skip the value equal to the inherited one.
- **Lines** about 12. **Play** identical with no live pin. **Risk** low. **Effort** S.

### TurnSolver_cpp_9x-7. Athreos and Xenagos are the same 60 lines, and neither filters to base plans (refactor, medium)
- **READ.** 122124-122184 and 124396-124456 match line for line except for the parameter, the pin field and the inherited value:
  same body count, tutor barrier, Replenish graveyard walk and `min(127, bodies)`.
- Both skip only plans that already carry their own pin. Every variant from an earlier axis is fanned again, a product where nearly all
  neighbours are additive. No comment says this is intended. Hedron Crab (121099) does the same, with up to 256 masks.
- **Reach.** `GodsProvider` prunes both axes by default (`MTG_GODS_TARGET_RULE`), so the cost falls on another provider holding one of these cards.
- **Change.** One helper taking the source predicate, pin member and inherited rank. Decide on the base-only filter separately, since it can move play.
- **Lines** about -55. **Play** identical for the merge. **Risk** low. **Effort** S.

### TurnSolver_cpp_9x-8. Goblin Lackey still carries its pre-October axis (dead-code, medium)
- **READ.** 121529-121558 is commented "Exactly the pre-2026-10-29 shape (both levers =0)". It needs both `MTG_LACKEY_CAST_AXIS` and
  `MTG_LACKEY_ORDINALS` off; both default on. `if (lackey_cast)` / `if (!lackey_cast)` / `if (!lackey_ord)` appear seven more times below.
- **Change.** Retire both switches: delete the branch, the conditions, the `cands_now` call and probably `LackeyCandidateCountNow` (36136), whose only
  call I found is 121524. `MTG_LACKEY_DECLINE` is separate.
- **Before deleting.** `test/unit/test_lackey_axis.cpp` uses the switches (5 lines), and `SpellEffects.h` and `GameState.h` mention the ordinals one. Check the
  adoption notes in `analysis-goblins.md` and `analysis-Giants.md`; I did not read them.
- **Lines** about -60. **Play** identical at defaults. **Risk** low. **Effort** S-M.

### TurnSolver_cpp_9x-9. The extort axis: 480 lines, four jobs in one loop (refactor, medium)
- **READ.** 123527-124003 does affordability, the excess-only rule, the fan and spare fold, budgeted admission and emission. The excess-only branch
  (123732-123839) is about 105 lines nested in the plan loop, and shares only the trigger count with the rest.
- **Repeats.** The "reserve minus cast costs" sum is at 123735-123737 and 123952-123954. The "is this a tutor" test (`IsLibraryTutor || tutor_to_hand ||
  tutor_count_from_graveyard`) is at 123692, 123750 and 123779.
- **Change.** Split into `CountExtortTriggers`, `ApplyExtortExcessOnly`, `AdmitExtortRanks` and `EmitExtortSites`, passing the `ExtSite` list between
  them. Add `PlanManaReserve(plan)` and `FetchesCard(def)`.
- **Lines** about -20, moves 450. **Play** identical. **Risk** low. **Effort** M. The admission order is documented and sound; keep it.

### TurnSolver_cpp_9x-10. Four axes build their own "do nothing" plan (refactor, low)
- **READ.** Well (124162), Pride (124225), Ilharg (124378) and Bloodline (124567) each track `have_pass`, then build `Plan idle; idle.land_decided = true`
  to carry their pin. They differ in the scan and in how they treat an inherited pin, which is how item 6 arose. Each idle plan carries only its own pin.
- **Change.** One helper, `IdleBaseIfMissing(all, idle_pass)`, returning an optional plan. The pass itself must stay: it is a USER rule.
- **Lines** about -20. **Play** identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_9x-11. Small items (dead-code / style, low)
1. **`MTG_ETBC_TWIN_INPLACE`** (120750-120802): default on; the off side builds the same list in a side vector and uses more memory. Delete the off side, the
   override at 116984 and its setter. `test/unit/test_triad_permissions.cpp` uses the setter. About 15 lines. Identical play.
2. **`PonderOrderAxis()`** (35525) returns `true`, so the test at 120419 is only `ReorderKeepShuffleOnly`. Inline it.
3. **`MTG_PONDER_PARTIAL`** (35510, 120416): default off, no user in `test/`, `scripts/` or `tools/`; one document mentions it, which I did not read. Check that first.
4. **`mlz`** (120394) is just another name for `pon_lz`, and its comment describes a choice no longer made there. Two almost equal emit loops (120396-120407,
   120441-120452) can then share one `emit_order_fan(k_max)`.
5. **Wrong default in a comment:** 35421 says `MTG_TUTOR_AXIS_RESOLVE=1 (default off)`; it is on (`EngineFlags.h:2887`, per the first report).
6. **Outdated comment:** 121300 says "int16_t rank storage"; the field is `int32_t` (`TurnSolver.h:2151`). Decide whether the 32767 limit is still wanted.
7. **`int W = spec.headroom; // (trace only)`** (122454): use the field in the trace.

### TurnSolver_cpp_9x-12. Another plan-probe loop that neither charges nor polls (inefficiency, low)
- Known pattern (TurnSolver_cpp_9-6); new site. READ: the Well axis copies the state and calls `ApplyPlanDirect` for every plan with a Well in reach
  (124085-124103), with no charge and no stop test in the block. It runs in continuations too, so Clerics pays it often.
- **Change.** Include it when the shared helper is written. **Play:** charging moves budgeted Clerics. **Effort** S then.

## Checked and healthy
- **ETB-counter inertness test** (116951-117104): fails towards keeping the twin, and has a verify mode.
- **Land-search folds** (117106-117245): the crack-first comparison uses whole-plan equality, not a hand-written field list.
- **Put-back, look-take and cast-trigger fans:** lazy and eager paths build the same entries in the same order, as far as reading shows.
- **Demon and Emeria axes:** gated by deck flags, inherited pins handled. **Extort admission:** nothing is refused at an unlimited budget.
- I found no `Solve` call or engine front pick here beyond item 1 and the limits in item 5.

## Suggested order
2, 1, then 11, 8 and 7 (small), then 3, 6 and 10, then 5 (count first), 4, 9 and 12.

## Coverage
- **Stretches the first reviewer left** (about 9,560 lines): 116301-116340, 116931-117246, 120145-126073, 127045-127557, 127772-128632, 128682-128947,
  129200-130837. The first half ends near 124570.
- **Code read:** 116935-117246 and 120145-124582, plus the land-search entry gate to 124640. In 120145-124582 there are 4,438 lines, 926 of them whole-line comments.
- **Reduced view:** from 120955 on I read code with long comments cut to their first two to four lines. From 122180 on, base-plan filter lists and
  clone lines were also hidden. So item 7's claim about filters was read directly, but I did not re-compare the other axes' lists.
- **Not re-read:** 116301-116340 (only its tail seen); 123340-123526 (graveyard package and start of extort), which the first reviewer had extracted.
- **Not reached, for the colleague:** the land-search block from 124640 onward and all later stretches.
- No speed figure was measured, and no bug was reproduced in a game.
- One of my shell commands waited on input by mistake and was moved to the background; I stopped it by its task id. It changed nothing.
