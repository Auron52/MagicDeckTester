# TurnSolver.cpp 58151-72687, second half of the stretches the first reviewer did not read

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Read and grep only: nothing was built or run.
READ = seen in the code. COUNTED = from a script or grep. INFERRED = my reasoning, not run.

The first reviewer left about 10,900 lines unread. The second half by line count starts at about 66056.

## Findings

### TurnSolver_cpp_5y-1. Groups dropped by the plan-space cap are never searched again, at any budget -- bug, high
- **The promise.** `CapGroupsBySituationalRank` drops low-ranked groups for two reasons: too many groups (the count cap, 12 by default),
  or too large a product (`MTG_PLAN_SPACE_CAP`, 262,144 positions, default on). The comments say both kinds come back in later "tranches":
  67148-67150, 67922-67924, and 68023 ("the plan-space cap's extra drops are tranche-recoverable identically").
- **The code (READ).** A drop is recorded only as a number: `max_dropped = groups.size() - keep_n` (68024).
  All three hosts then walk `R = cap_base .. cap_base + dropped - 1`, where `cap_base = EffectiveGroupCap(state)` is the COUNT cap
  (151979-151981, 162089-162090, 163347-163361). When the product cap bound, the first dropped rank is `keep_n`, which is below `cap_base`.
- **Two cases (INFERRED from that code).**
  - 10 groups, cap 12, product cap keeps 6. Dropped = 4, so R runs 12 to 15. Line 67935 returns at once for each, because there are not more than R groups.
    Nothing is emitted. Ranks 6 to 9 are lost.
  - 14 groups, cap 12, product cap keeps 6. Dropped = 8, so R runs 12 to 19. Only 12 and 13 exist.
    A plan whose highest-ranked group is 6 to 11 is never emitted.
- **Why it matters.** It breaks the "findable at large budget" rule on wide boards, and the comments say the opposite.
  The wide boards named in the comments (Melira, 745K to 3.08M positions) are over the cap.
- **Change.** Record the lowest `keep_n` and the highest group count seen, and let hosts walk R from the first to the second.
  The inner calls (one per land) can have different `keep_n`. So in tranche mode each call must work out its own wave-0 `keep_n`
  and emit nothing for R below it; otherwise plans are scored twice. The singles mode needs the same value: `base_n` at 67967 ignores the product cap,
  so its tranches can be larger than wave 0. The new fields must travel wherever `max_dropped` is saved, restored or memoised
  (COUNTED: 59 lines name it, among them 112115, 131355, 132637-133030, 147049, 163308 and 166172).
- **Size** about 60 lines. **Play** yes, on boards over the product cap. **Risk** medium: more work under a finite budget, although `bound_limit` already
  refuses tranches too large for what remains. **Effort** M, with an A/B on the decks that move.
- **Check first.** Run one Melira board at budget 0 with `MTG_GROUP_WAVE_PROBE=1`: tranches should be counted while `enumerated` stays 0.
  A unit test could compare the union of all waves with `MTG_PLAN_SPACE_CAP=0`.

### TurnSolver_cpp_5y-2. The plan-cache verifiers compare under a fifth of an action -- tests-tooling, high
- **Evidence (READ, COUNTED).** `solvememo::SamePlan` (72057-72162) is the comparison behind `MTG_SOLVE_MEMO_VERIFY`, the second-main memo and the
  enumeration memo (72794, 72831, 131436, 163871, 164087, 167485, 173696). A script matched it against the struct: it compares 23 of about
  125 `Action` fields. Among those it ignores: `ability_mode`, `sac_source_id`, `sac_victim_id`, `sac_count`, `chosen_float_color`,
  `enchant_target`, `player_target`, `alt_cost`, `kicked`, `evoke`, `bestow`, `remand_by`, `cont_pins` and `cost`.
- **Effect.** A cached plan that cracks a different land, floats a different colour or enchants a different creature is reported as a match,
  unless `value` also differs. "0 mismatches" therefore proves less than the comment at 72053 claims ("only recompute-and-compare can prove it does not").
- **Change.** `Action` and `Plan` both have a defaulted `operator==` (`TurnSolver.h:1101`, `:2568`). Use it, and clear the few fields that may
  legitimately differ (bookkeeping such as `move_tier`) on two copies first. A new field is then compared unless someone excludes it by name.
- **Size** removes about 100 lines. **Play** none; this is verify-only code. **Risk** the first verify run may report mismatches; each one is either a bookkeeping
  field to exclude or a real cache-key gap. **Effort** S, then triage.

### TurnSolver_cpp_5y-3. Which cards make the mana bound unsafe is decided in four hand-kept lists -- refactor and latent bug, medium
- **Evidence (READ).** "This card lowers a cost inside the turn, so do not trust the simple sum" is spelled out at:
  1. `ManaPruneBound` 68783-68825: six separate loops over the candidates plus one helper that loops again.
  2. `ManaGateWouldHelp`, up to 69006.
  3. `BuildManaGateIndex` 69072-69087, and again for the "soft" test at 69096-69098.
  4. `DropRitualGroupsIfNoPayoff` 71626-71627.
- **They have drifted.** The fourth says it mirrors `ManaPruneBound`, but bails only for affinity and colour reducers. It misses subtype reducers,
  creature-type choosers, Ragemonger-style pip reducers and cycling discounts. The missing subtype bail is the same defect fixed in
  `ManaPruneBound` on 2026-09-04 (68792-68797). It also omits untap-land, land-Aura and Treasure credit from `feasible_net`.
- **Reach today: none found.** Only the Dragonstorm provider enables this drop, and its list has no such reducer. A list change that adds Urza's Incubator or
  Dragonspeaker Shaman would make it delete payable ritual lines.
- **The gains are listed twice too:** 68830-68858 and 69049-69071 add the same nine terms. `WidenBoundGain` is only in the second.
- **Change.** One `SameTurnDiscountClass(action, lib_state)` returning none / soft / hard with the amount, and one `BoundGain(action, ctx)`. All four sites use them.
  `ManaPruneBound` becomes one pass. The two "MAINTENANCE BREADCRUMB" comments then have a single place to point to.
- **Size** removes about 80 lines. **Play** byte-identical if each site keeps today's set; adding the missing classes to the fourth is a separate, inert step.
  **Risk** low to medium. **Effort** M.

### TurnSolver_cpp_5y-4. Move the viewer's menu valve out of the search's group cap, and delete what it left behind -- refactor and dead-code, medium
- **Evidence (READ).** In `CapGroupsBySituationalRank` (67290-68040, 751 lines) the block `if (valve) { ... return; }` at 67316-67902 is 587 lines,
  222 of them comment lines (COUNTED). It always returns. So below 67902 `valve` is always false, and these are unreachable:
  - the `valve ?` arms at 67913 and 67914;
  - 67932-67933;
  - 67981-67993;
  - the comments at 67909-67912, which describe the valve as still running here.
- **Change.** `CapGroupsForViewer(...)` in its own file, holding 67178-67288 as well. The search's function drops to about 150 lines and loses the parameters
  `pool`, `price_cast_orders` and `viewer_singletons`. Inside the viewer function the natural pieces are: estimate, pool duplicates, seed passes,
  rank fill, narrow the repeated fetch source, report.
- **Size** deletes about 25 lines, moves about 700. **Play** byte-identical. **Risk** low. **Effort** S for the dead arms, M for the move.

### TurnSolver_cpp_5y-5. The valve's "final sweep" cannot add anything -- dead-code, low
- **Evidence (READ).** 67698-67710 retries every action class not yet offered, because "the budget was momentarily full" earlier.
  But `try_add` (67517) only ever adds groups, and the estimate (`EngineFlags.h:3690`) never falls when a group is added.
  Pass 1 of the loop at 67636-67654 has already tried every uncovered class. A group refused there is refused here.
- **Change.** Delete the loop and its comment, 13 lines. **Play** menu unchanged (INFERRED). **Risk** low. **Effort** S.
  `test/viewer_plan_space_check.py` exercises this menu.

### TurnSolver_cpp_5y-6. Four small helpers would replace about a dozen copies in the group cap -- refactor, low
| Repeated step | Sites |
|---|---|
| rank groups by best `SituationalCardRank`, then stable sort | 67468-67482, 67937-67953 (same code) |
| keep the marked groups and swap with `group_hand_index` | 67430-67441, 67889-67900, 68028-68039, 71638-71649 |
| product of `1 + group size`, times 2 to the independents | 67927-67929, 67972-67978, 67986-67988, 68003-68005, 68056-68057, `EngineFlags.h:3693-3695` |
| "a Remanded, counterable cast never resolves" | five post-passes in my range: 65998, 66123, 66180, 66289, 66357; more earlier in the file |
- 68056 is the only product without the `min(.., 60)` clamp. It is a diagnostic, and `ldexp` does not overflow at realistic counts.
- **Change.** `RankGroups`, `KeepGroups`, `PlanSpace`, `CastNeverResolves(action)`. **Size** removes about 60 lines. **Play** byte-identical.
  **Risk** low. **Effort** S. Do it with finding 4.

### TurnSolver_cpp_5y-7. New sites of known patterns -- style / refactor, low
- **Cost sums written out by field** (known: one `ScaledManaCost` / sum helper). New sites: 68430-68432, 68453-68455, 68505-68507, 71888-71890.
  The first three also drop hybrid pips, so a hybrid ritual or rock would be credited too easily. All three feed upper bounds, so nothing payable is lost.
- **"Decision space" formula.** In my range: 66114, 66166, 66280, 66333, 66350. Four of the five add "not human"; 66166 adds "or human".
- **Colour letter to pool slot.** 68308-68317 repeats `AddColorToPool` (`SpellEffects.h:54530`), which the same function already calls at 68301.
  Keep the "unknown letter returns false" result. 68293-68295 and 68344-68349 are two more maps of the same kind.
- **Float flag** (known, 21 sites): 67330 is confirmed.
- **Play** byte-identical. **Effort** S.

### TurnSolver_cpp_5y-8. Small text and tidiness items -- docs, low
- 68637-68646 describes the land-Aura credit but sits on top of `UntapLandActionBoundCredit` (68652). Its own function, `LandAuraBoundCredit`, is at 68690 with no comment.
- 71745 carries a stray `//   ... and it was ACTUALLY lethal  <-- a bug` copied from the line above, on a counter that means something else.
- 71592 and 71607 say the ritual drop mirrors `ManaPruneBound`. It no longer does (finding 3).
- 72168: the `[solve-memo]` line prints at every process exit, because the memo is on by default. Every other counter here waits for its own flag.
  COUNTED: no script, test or tool names that tag. Print it only under a stats flag.
- 66388-66413: the Combo Off menu filter is a 25-line chain of `keep =` tests. It would read better as `static bool UntapLoopMenuAction(const Action&)`,
  beside `UntapLoopKillAction`, which the block above it already uses.

## Healthy
- **Post-passes 66056-66479.** They follow one shape, copy before `push_back`, erase from the back, and gate on card parameters first.
- **Selection gate and its two walk cuts (69023-69302, 70711-70836).** The bounds read as sound: relief below a digit is a true upper bound, and a hard term stops the cut.
  `OdoFlatCutAuditForTest` compares the cut walk with a full walk.
- **Duplicate-activation fold (70599-70680).** It compares whole actions with `==` and has a brute-force check. Finding 2 should copy this style.
- **Ritual and rock credit (68387-68518).** Reuses thread-local storage and has a fast path for the common case.
- **Restrictor check (71837-71896).** Returns "allow" for every cost shape it cannot model.
- **Human land and swap helpers (72361-72687).** They copy the state freely, but `HumanLandManaMayBeUsed` runs only in human play.

## Coverage
- **My half, in file order:** 66056-66330, 66361-66480, 66832-68099, 68241-68939, 68991-70949, 71560-72687 (about 5,450 lines).
- **Read closely:** 66056-66480, 66855-68110, 68241-68940, 69011-69302, 70599-70914, 71561-71896, 71960-72687.
  From 68991 on I read code lines, and long comments only where a finding needed them.
- **Not read:** the diagnostics 69338-70422 (about 1,085 lines, which the first review proposes to move out whole), 70423-70598, 69124-69163, 69303-69337.
- **Followed outside the range:** the three group-wave hosts (from 151979, 162089 and 163308), the callers at 77270 and 104830, and `EngineFlags.h:3690`.
- **Not verified by running:** finding 1's lost ranks and finding 5's unchanged menu. Both follow from the code alone.
