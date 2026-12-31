# Check of unreferenced.md

**Method.** Every name in the report was searched as a whole word in the snapshot's `src`, `test`, `tools`, `scripts`, `cmake`, `.claude`
and the deck profiles, with C++/JS comments removed and strings kept, so flags looked up by name would show. The code around the high
and medium items was then read. Nothing was compiled. Paths are relative to `src/` unless they start with `test/`, `docs/` or `scripts/`.

**Result.** The dead-code claims hold almost everywhere: no name reported as unreferenced turned out to have a caller in play. What
needs correcting is mostly the cost of removal, four table rows, and three includes. Two findings (1 and 15) would cause trouble if
followed as written.

| Id | Verdict | In short |
|---|---|---|
| 1 | corrected | the fields are read, by the defaulted `Action::operator==`; tests read one; one write was missed |
| 2 | confirmed | |
| 3 | corrected | true for all eight; at least two more flags belong in the list |
| 4 | corrected | the "not ported" note exists and gives a reason |
| 5 | confirmed | |
| 6 | confirmed | duplicate of TurnSolver_cpp_7-2 |
| 7 | confirmed | a design document gives a further reason to delete |
| 8 | corrected | `HumanStepVerbFor` must stay; the Merfolk note is wrong |
| 9 | confirmed | two more dead functions in the same group |
| 10 | confirmed | |
| 11 | confirmed | |
| 12 | confirmed | |
| 13 | confirmed | |
| 14 | confirmed | |
| 15 | corrected | three of the `<ctime>` includes are used |

## Corrections

### 1. The `rec_*` fields: no code reads them by name, but equality does
- `Action::operator==` is defaulted (`ai/TurnSolver.h:1101`) and `Plan::operator==` is too (`:2568`). All five fields take part.
  The three pointer fields compare by address, so two records with equal content but separate snapshots compare unequal.
- `Plan ==` decides real folds, not only diagnostics: the apply memo (`ai/TurnSolver.cpp:87588`), cast dominance (`:128745`) and the
  combat-pin share described at `:159576`. `Action ==` decides the payability memo's match (`WalkSame`, `:16690`).
- Deleting the fields can therefore only make more plans equal. That matters only where the compared plans carry breakpoint records.
  Most candidates being compared are fresh enumerations without records, so a neutral result is likely, but I did not prove it.
  **Before deleting, check that no `==` site compares a plan with filled `breakpoint_actions`.** This is a second thing to verify
  beside the `LineSeqSharedActs()` rebinding, which the report does name.
- **Missed write:** `ai/TurnSolver.cpp:94970-94972` (the cycle record) sets `rec_payment_traits` and `rec_pump_target`.
- **Missed test readers:** `test/unit/test_cyclone_remand_chain.cpp:728-730`, `:823-830`, `:879`, `:884` read the field, and `:917-947`
  tests `CapturePlanTraitsForRecord`. `test/unit/test_worldfire_cont_line.cpp:179` calls `LineSeqSharedActs`. Those cases go too, so
  "~80 lines" covers `src` only.
- **`rec_pump_target` has a second reader:** the `[bp-derive-hist]` diagnostic at `ai/TurnSolver.cpp:166962`.
- The whole-list copy in the non-passive path happens once per bound sequence (`q->shared` is kept, `ai/ManaPayment.cpp:9744`), as
  the report says. How often this runs was not measured, so the saving is unknown.

### 3. More switches of the same kind
All eight readers have no caller. `MTG_NO_LE_HOLD_LETHAL` (`ai/DecisionProviders.cpp:17152`) and `MTG_NO_TH_HOLD_FOR_DIG` (`:17190`)
are also dead, because they are read only inside two of the hooks in item 4. With `MTG_LINE_SEQ_LAND_AURA` and
`MTG_DIG_DRAWN_LAND_D0`, which the report lists as related, and `MTG_M2_FIXPOINT_CAP` (item 11), that makes 13.
The comment on `MTG_EXEC_PUT_DEFERRED` says "pending the USER". The code it switched is gone, so there is nothing left to decide,
but mention it when the flag is removed.

### 4. The hooks are dead, and the missing replay was a recorded choice
- None of the four has a call site: only the declarations and overrides exist.
- The report found no "not ported" note for the Treasure Hunt rules. There is one for the step that called them:
  `ai/AIEngine.cpp:5731-5734`, "NOT PORTED (report 6): the executor's end-of-main held-drop replay before this re-solve". It says
  playing the held land there fixed one Maze's End game but left new payment faults in others, so the drop was left to the second
  pass. It does not discuss the three Treasure Hunt choices themselves (keep Reliquary Tower, hold for lethal, hold for another dig).
- `docs/design/treasure-hunt-land-rule-provider.md` item 4 lists the lethal hold as an agent's addition, defaulted on and reported to
  the USER. The question for the USER therefore covers Treasure Hunt as well as Burn.
- The proposed depth-0 comparison is still the right first step.

### 8. Two rows are wrong
- **`HumanStepVerbFor` (56 lines): keep.** It is a completeness guard. The test at `test/unit/test_human_sequence_pin.cpp:511-520` runs
  every action kind through it to prove that the viewer's word for that kind can be claimed. Deleting it removes the check that a
  new action kind is playable by hand. This is the same reason the report keeps `Certificate()`.
- **Merfolk:** `cast_merfolk_from_library_top` is not read "only by the look permission". `HasTopSpellCastPermission`
  (`core/SpellEffects.h:3074`), `TopSpellPermissionAllows` (`:3093`) and the breakpoint mask (`ai/TurnSolver.cpp:113594`) read it.
  Those are the live cast permission, so the two old helpers are superseded and can go with their test lines.
- The other rows are test-only as stated. Both unused headers arrived in one squash, `711237fcd` (2026-12-19, Triple Triad / Coin Flip /
  Orchard). They are recent, so ask whether that work still plans to use them before deleting.
- Without `HumanStepVerbFor` and the Ring functions the group is about 300 lines, not 370.

### 15. Three includes are needed
`<ctime>` supplies `timespec` and `clock_gettime`, which are used in `ai/ManaOracle.cpp:344`, `ai/TurnSolver.cpp:142655` and `:165205`,
and `runner/BatchRunner.cpp:801`. Keep all three. `analyzer/main.cpp:1095` catches `std::exception`, so replace `<stdexcept>` with
`<exception>` rather than dropping it. A search for the names each header provides found no use for the other 24, and the three
double includes are real. As the report says, there is no speed gain, so this is optional.

## Confirmed, with additions

- **2.** `Record` at `ai/AIEngine.cpp:6619` is the only outside use, and it runs only on the depth-0 branch. `scripts/stage1_census.sh:55`
  still sets `MTG_M2_YIELD_STATS`, so check what it parses. `ai_rest.md` describes the same block.
- **5.** My counts match, except that one of the `put_in_hand_armed` lines is a note in `cards/data/cards.json`, not C++.
- **6.** Callers are the test seam only. `TurnSolver_cpp_7.md` item 2 reports the same code, so count it once. `DropOpenLandEnablesCast`
  must stay: `ai/TurnSolver.cpp:99076` and `:99087` use it.
- **7.** Only the test calls it. `docs/design/unified-mana-payment-solver.md:128` and `:163` record that this bound **refused payable lines**.
  That is a stronger reason to delete it than being unused, and largely answers the report's worry about reuse.
- **9.** None of the four has a caller. `ResetDroppedCastNumbers` and `WasCastDroppedThisPlan` (`core/GameLogger.cpp:338`, `:345`) are
  uncalled too, which is why the list is never cleared. `MTG_USER_ORDER_TRACE` appears in several cast-order documents as the way to
  check an order, so re-attaching it is the right call.
- **10.** Each counter has only its declaration and its increments. `drops_unrec` is the reverse, as stated.
- **11.** No name in the table has a caller in `src`, `test`, `tools` or `scripts`; `M2FixpointEnabled` is called only by the equally dead
  `M2FixpointMode`.
- **12.** All writes, no reads. `walk_k`, `enkor`, `puller`, `arm_mask` and `chosen_type` are struct members, and I also searched for
  access through `.` and `->`. On the three the report left open: in the blocks I read, `need_land` (`ai/DecisionProviders.cpp:21225`)
  and `th_in_hand` (`:16080`) are computed and then the rule uses other variables; `any_full` is never set at all.
- **13.** The seven audit entries exist. `destroy_target_creature` has none, and only the parent `aura_color_bonuses` is listed for
  `unblockable`, which arguably covers it. None of these names repeats rules 8 of the first review.
- **14.** Each hook has one definition and no override. `SkipsUnproductiveSecondMain` is as described at `ai/TurnSolver.cpp:8776`.

## Not checked
Line counts were re-measured only for items 2, 6 and 7. The claim about `origin/feature/control-mode` was sampled with five names in
`AIEngine.cpp`: all five are still used there, so the advice to delete after that branch rebases stands. I did not read every function
body in items 8 and 11.
