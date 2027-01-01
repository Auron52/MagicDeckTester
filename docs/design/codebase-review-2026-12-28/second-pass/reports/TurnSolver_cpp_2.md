# TurnSolver.cpp, lines 14538-29075: payment walk, attack projection, subset rules, folds

All line numbers are in the snapshot's `src/ai/TurnSolver.cpp` unless another file is named.
READ = seen in the code. COUNTED = from a grep or script, described. INFERRED = reasoning, not run. Nothing was built or run.

**What the range holds.** 14,538 lines, 3,838 of them pure comment lines, about 440 top-level items. It is not the turn search
itself. It is what the search asks before it accepts a set of plays:

| Lines | Content |
|---|---|
| 14538-14712 | Trace text helpers |
| 14713-18080 | Sequential payment walk (`SeqWalkFixedOrderImpl`, 860 lines), its memos, the unlock-order tree |
| 18220-20690 | Attack-damage projection (`AttackTapLoss` and helpers) |
| 20691-21600 | `EvalCard` (492 lines) and its helpers |
| 21620-23700 | Subset rejection rules; the Vampires rules exist twice |
| 23700-24430 | Aura host ranking |
| 24435-25680 | Mana unlocks and reserves |
| 25690-27330 | Interchangeable-action folds |
| 27530-29075 | Sacrifice-fodder rules (also twice), trick-target rules |

**Main message.** Little here is uncalled. The size comes from optimisations that kept the code they replaced: 66 of the 99
`MTG_*` flags read here default ON, and at least 17 of those switch between two routes documented as giving the same answer.

**Name-string comparisons:** none to fix. A grep for `card_name == "..."` and `m_name == "..."` finds none in this range.

---

## TurnSolver_cpp_2-1. Lines of 8 or more casts are only tried in near-original orders, at any budget (bug, high)
- **Evidence (READ).** The unlock-order search tries every order up to 7 casts. Beyond that it tries only orders made by moving
  ONE cast: `UnlockOrderSearchByOrder` 17146-17168 and `UnlockOrderSearchTree` 17322-17343. Neither checks the budget.
  `docs/design/jumbo-apply-drop-order-2026-11-18.md:43` states it: "all permutations for n <= 7, single moves beyond".
- **Effect (INFERRED).** A line of 8+ casts that pays only after moving two casts is refused by
  `SubsetPayableSequentialTail` (17639), so no budget finds it. That conflicts with the 2026-10-06 ruling and with "no widths".
  How often it happens is unknown. Dragonstorm had 22,690 searches of 8-9 casts in one game (comment above 17269).
- **Why it is cheaper to fix now.** The limit dates from the order-by-order search. The tree shares prefixes and memoises failed nodes.
- **Change.** First count: for 8-10 casts, walk the full tree after the restricted one fails and report extra payable lines.
  If the count is not zero, walk the full tree there, with the single-move orders tried first.
- **Size** ~20 lines. **May move play** (only adds payable lines). **Risk** CPU on Dragonstorm. **Effort** S to count, M to adopt.

## TurnSolver_cpp_2-2. Retire the switches of settled exact optimisations, and the slow routes only they reach (dead-code, high)
- **Evidence.** Each flag below defaults ON, and its comment presents it as exact, or as the same answer reached faster. COUNTED by grepping
  each name across src, test, scripts, tools, docs and `.claude`: none is named under `scripts/`, `tools/` or `test/*.sh`.

| Flag | Read at | What goes with it |
|---|---|---|
| `MTG_UO_DFS`, `MTG_UO_DFS_REDUCER`, `MTG_UO_DFS_WIDE` | 17227, 17258, 17271 | See item 3 |
| `MTG_UO_DFS_MEMO`, `MTG_UO_DFS_MEMO_NEAREST` | 14992, 15023 | Memo-off branch |
| `MTG_LIB_SEAL` | 15008 | Condition at 15427 |
| `MTG_UO_FOLD` | 17415 | Unfolded branch, partly (the `else` at 17628 still serves non-domain lines) |
| `MTG_SPS_XMEMO`, `MTG_SPSX_GAME` | 16612, 16614 | Decision-scoped variant |
| `MTG_SPS_WALK_MEMO` | 17508 | Direct-walk choice |
| `MTG_WALK_PRETEST`, `MTG_RANGE_RESCUE_KINDGATE` | 16408, 16339 | Off branches |
| `MTG_VAMP_RULE_PRE`, `MTG_VAMP_PREFILTER`, `MTG_VAMP_RULE_PRE_LAZY` | 23094, 23115, 23120 | See item 4 |
| `MTG_SAC_FODDER_AGG`, `MTG_SAC_WASTE_AGG` | 28122, 28531 | See item 5 |

- **Change.** Remove in one landing per family. Keep the matching `_VERIFY` flag only where the second route stays (item 6).
  Update the unit tests that pin the memo levers (`MTG_UO_DFS_MEMO`, `_NEAREST`, `MTG_LIB_SEAL`, `_REDUCER`, `_WIDE`).
- **Size** ~100 lines for the switches alone. **Byte-identical** by the stated contracts. **Risk** low. **Effort** S-M.
- This is the concrete list for this region of the general advice in providers 5.

## TurnSolver_cpp_2-3. Delete the order-by-order unlock search (dead-code, high)
- **Evidence (READ).** `UnlockOrderSearchByOrder` (17125-17223, 99 lines) runs only when `MTG_UO_DFS=0`, when a line has more
  than `kMaxCasts` = 16 casts (17277), under `MTG_UO_DFS_VERIFY`, or from a test seam (17401).
- **Duplicate blocks.** The class table is written twice (17134-17144 = 17302-17312). The single-move list is written twice
  (17154-17167 = 17326-17340).
- **Change.** Raise `kMaxCasts` so no real line exceeds it (the placed mask is 64-bit; the four stack arrays at 15196 grow with it).
  Then delete the function, `UnlockOrderDfsEligible`'s reducer clauses (17278-17286), the verify branches (17369-17388,
  17605-17626), and the `by_order` arm of `UnlockOrderAnyTreeForTest`.
- **Keep first:** `test_dragonstorm_user_order.cpp` uses `by_order` as its oracle. Replace it with a small brute-force permutation helper in the test.
- **Size** ~190 lines removed. **Byte-identical** up to 16 casts; beyond that the tree documents the same candidate list and ranking.
  **Effort** M. Do it with item 1.

## TurnSolver_cpp_2-4. The Vampires subset rules are written out twice (refactor, high)
- **Evidence (READ).** `SubsetVampOutletInvalid` (22782-23000, 219 lines, plus helpers) and `SubsetVampOutletInvalidPre`
  (23425-23657, 233 lines) implement the same rules. The second reads facts built by `BuildVampRulePre` (23137, 232 lines) and
  `BuildVampRule4` (23372, 49 lines). Example pair: the landfall-pin rule at 22944-22998 and 23627-23655.
- **The slow copy is still live**, not just a check: the first 8 calls of each enumeration (23667), selections over 32 (23432), and
  boards with three or more Blood or steal subtypes (23154).
- **Cost.** Any rule change must be made in both. They agree only by hand; `MTG_VAMP_RULE_PRE_VERIFY` is run by no script.
- **Change.** Keep one body that takes a per-candidate facts accessor. For the first 8 calls compute facts on demand for the selected
  candidates and cache them; that also removes the lazy threshold. Fall back for size by using a growable buffer.
- **Size** ~220 lines removed. **Byte-identical** intended. **Risk** medium: the comment (from 23002) records this filter at 29% of a
  Vampires game before the cache, so measure instructions. **Effort** M-L.

## TurnSolver_cpp_2-5. The sacrifice-fodder and sacrifice-waste rules are also written twice (refactor, medium)
- **Evidence (READ).** `SubsetOversubscribesSacFodder` (27708, 312 lines) against `BuildFodderIndex` + `FodderAggRejects` +
  `...Fast` (28092-28318, ~225 lines). The comment at 28091 says "Mirrors ... branch for branch".
  Same shape: `SubsetWastesCreatureSacMana` (28404, 67 lines) against `WasteIndex` (28472-28620).
- **When the slow fodder copy runs:** `board_persist` true, flags off, or more than 3 distinct victim subtypes (28133, 28143).
- **Drift risk, one example.** Both cache a single `fade_anthem` toughness and ignore the subtype list passed in (28172-28179; used the
  same way at 27850). Correct today only because one card in `cards.json` has `fade_token_subtypes` (line 10431).
- **Change.** Raise `kFodSlots`, move the `board_persist` early exit to the caller, and delete the slow pair with their two flags.
  Check first that the slow function does nothing else under `board_persist`. Make that parameter one type: it is `int` at 27712
  and 28273 but `bool` at 28130.
- **Size** ~350-400 lines removed. **Byte-identical** intended. **Effort** M.

## TurnSolver_cpp_2-6. Ten self-check modes exist and no script runs them (tests-tooling, high)
- **Evidence (COUNTED).** `MTG_RANGE_RESCUE_KINDGATE_VERIFY`, `MTG_WALK_PRETEST_VERIFY`, `MTG_SPS_XMEMO_VERIFY`,
  `MTG_UO_DFS_VERIFY`, `MTG_VAMP_RULE_PRE_VERIFY`, `MTG_SAC_DUP_WALK_FOLD_VERIFY`, `MTG_DUP_ACTION_FOLD_VERIFY`,
  `MTG_FOLD_VERIFY`, `MTG_SAC_FODDER_AGG_VERIFY`, `MTG_SAC_WASTE_AGG_VERIFY`. None appears under `test/` or `scripts/`.
- **They also disagree on what a failure does (READ).** Vampires aborts (23682). Fodder prints and returns the slow answer (28314).
  The unlock-order check prints and returns the old answer (17387). The payment memo prints the first 10 (16810).
- **Change.** One shared helper, `ReportVerifyMismatch(name, ...)`, that counts, prints, and makes the process exit non-zero at the end.
  One script that plays a handful of games per affected deck with all of them on, run by the overnight tier.
- **Benefit.** Every exactness claim here depends on these checks; a new card can break one silently.
- **Size** ~60 lines. **Byte-identical** when off. **Effort** S-M.

## TurnSolver_cpp_2-7. The payment memo rebuilds the whole board key for every subset (inefficiency, high)
- **Evidence (READ).** `SpsCrossEnumMemo` (16716) computes, on every call: `BuildSimKey` (16747), `FsOrderSig` (16749), and
  `LibSig` over every card of both libraries (16762, 16617-16630). Only the selected actions (16760) differ between subsets of
  one enumeration. Callers loop over subsets of one board: 75868-75893, 106769, 106807, and the drop-one loop at 22144.
- **Change.** Let the enumeration compute the board half once and pass it in, as `BuildFodderIndex` already does for its facts. Keep
  the per-call parts: `g_line_unpaid_cost`, `UoTreeCtxSig`, the selection. Keep the mute and read-counter handling (16745-16764).
- **Second cost.** `WalkSame` (16688-16696) copies a whole `Action` (680 bytes, performance 8) whenever two actions are not equal, to
  overwrite 3-4 fields and compare again. Reuse one thread-local scratch, or compare with those fields excepted.
- **Size** ~40 lines. **Byte-identical.** **Risk** a caller that changes the board mid-loop; pass the key only from sites where
  `state` is const for the loop. **Gain** not measured: profile Dragonstorm or Jumbo first. **Effort** S-M.

## TurnSolver_cpp_2-8. Default-off levers with a recorded verdict against them (dead-code, medium)
Each was checked against its comment and `docs/design`.

| Lever | Read at | Recorded verdict | Delete |
|---|---|---|---|
| `MTG_PO_DAMAGE_ORDER` | 15362 | The mana-chain handoff doc, line 4958, lists "Delete MTG_PO_DAMAGE_ORDER" as owed | 15304-15317, 15360-15377, 15638-15640, 15856-15860, 18046-~18078, the calls at ManaPayment.cpp:8186-8191 and 73133, unit-test cases from line 709; ~150 lines |
| `MTG_ATK_FORFEIT_GATE` | 21686 | "REJECTED ... kept default-OFF as the rejection record" (antilife-main-phase-split.md, ~381-391) | 21671-21695, `Plan::atk_forfeit` and its ~12 uses (3858, 38440, 107407, 128175, 132332, 134738, 158484, DecisionProviders.cpp x4) |
| `MTG_COLOR_RESERVE` | 25506 | "third and fourth mechanism in this family to measure inert (after `MTG_COLOR_RESERVE`...)" (colour-blind-subset-affordability.md, ~437) | `ColorCriticalReserve` 25502-25561, loop at 25188, header text; ~70 lines |
| `MTG_EVAL_CAST_TOKENS` | 20843 | "BUILT, MEASURED, REFUTED 2026-10-16" (HeuristicArm.h:520) | 20841-20845, branch at 21353 |
| `MTG_FS_PRE_STATE_SKIP` | 20831 | "kept, default OFF, measured NEGATIVE" (snow-intractable-games.md, 6c) | 20829-20833, 151307 clause, counters at 1314 and 3014. It is an identity collapse, so read the USER's 2026-10-01 ruling first |
| `MTG_FOLD_COUNTER_SOURCES` | 25693 | Lossless but "nearly inert" (fungus-token-search-cost.md:479) | See below |

- **`MTG_FOLD_COUNTER_SOURCES` should probably go ON, not away.** It is recorded as lossless and it removes work, and the
  2026-10-01 ruling keeps sound collapses whatever they save. Re-verify, turn it on, then delete the switch.
- **Do NOT delete:** `MTG_ATTACK_LORD_CAST` (19215: "USER call", re-test pending in analysis-Elves.md); `MTG_AURA_HOST_BRANCH`
  (23942: control arm used by tests). `MTG_DIG_MANA_LAST` (20837) was asked for by the USER and "REFUTED as a default"
  (snow-breakpoint-degeneracy.md:602), so deleting it needs the USER's word.
- **No verdict found:** `MTG_SAC_DRAIN_LETHAL` (26021, 62680). Neither docs nor tests name it. Measure or ask.
- **Byte-identical** for the deletions (`atk_forfeit` is always false today). Removing it from the plan hash at 38440 changes hash
  values, not equality. **Effort** S each.

## TurnSolver_cpp_2-9. Split the 860-line payment walk (refactor, medium)
- **Evidence (READ).** `SeqWalkFixedOrderImpl` is 15395-16254. Its `step` lambda alone is 15542-16218, about 675 lines, with roughly 20
  early returns.
- **Natural pieces:** (a) source and permission checks, 15560-15640; (b) the cast's cost, 15647-15745; (c) tap-ahead, host hold and
  payment, 15748-15834; (d) what resolves, 15836-15971; (e) whether the permanent joins the board, 15978-16157; (f) unlock pieces, 16176-16216.
- **Change.** A `SeqWalk` struct holding the shared locals (`cp`, `unlock_acts`, `walk_pos`, scopes), with one method per piece. Start
  with (b): a `WalkCastCost(def, cp, action)` function is what the mana report's shared payment step needs.
- **Early returns are inconsistent.** Some set `*fail_at` (15634, 15640, 15830); others return without it (15587, 15608, 15612, 15644).
  The order-by-order search uses `fail_at` only to skip prefixes, so today it costs speed, not correctness. One `Fail()` helper fixes it.
- **Small cleanups there.** `plan_haste_source` is written and never read, silenced with `(void)` (15994, 16002, 16128).
  The permanent-building block is repeated for unlock pieces (16187-16194 and 16205-16212).
- **Size** moves ~700 lines. **Byte-identical.** **Risk** inlining on a hot path; compare instruction counts. **Effort** M.

## TurnSolver_cpp_2-10. "Which plays can the walk model" is listed in four places (refactor, medium)
- **Evidence (READ).** `SubsetHasUnmodelledSeqKind` 16325-16334; the order build in `SubsetPayableSequentialImpl` 16901-16918; and two
  "none of these kinds" tests that gate memos, 16950-16957 and 17509-17517. A fifth, partial list is in the walk pretest (16443-16451).
- **Cost.** A new modelled kind must be added to all of them. Missing it in a memo gate can return a verdict for a different
  subset; missing it in the first makes the rescue skip a payable line.
- **Change.** One `ClassifySeqAction(state, a)` returning an enum (cast, skipped, unlock equip, trailing equip, Orchard tap, Vial, unmodelled),
  computed once per selection. It also avoids repeated board scans: `SeqWalkUnlockEquip` and `SeqWalkTrailingEquip` each search the
  battlefield, and one subset calls them in up to four passes.
- **Size** ~60 lines. **Byte-identical.** **Effort** S-M.

## TurnSolver_cpp_2-11. The cast-order sort calls the provider inside its comparison (inefficiency, medium)
- **Evidence (READ).** 16933-16939: each comparison makes four virtual provider calls (`CastOrderRank` and `CastOrderActionRank` for both
  sides), for every subset. The project removed the same pattern from the Vampires rules (comment near 23010: "a virtual
  ActivationOrderRankFor per comparison").
- **Change.** Compute each selected cast's rank once into a small thread-local array, then sort on it. Better, once per candidate
  per enumeration, together with item 7's board half.
- **Size** ~10 lines. **Byte-identical** if the rank depends only on (state, action), which its signature implies. **Effort** S.

## TurnSolver_cpp_2-12. One check indexes the scratch hand with the original hand's position (bug, low)
- **Evidence (READ).** 15596-15602 reads `cp.players[...].hand[a.hand_index]`, but `hand_index` refers to `state`'s hand. A cast made
  under a free-cast permission leaves the scratch hand when its announcement commits (15846), so later positions shift.
  The code just above (15560-15571) handles exactly this by remembering the original card.
- **Effect (INFERRED).** The check asks "was this card already exiled as an imprint?". After a shift it can test the wrong card, or
  skip the check past the end. It needs a permission cast from hand and an imprint in one line, so it should be very rare.
- **Change.** Use `original_hand_source->m_number`. **Size** 4 lines. **May move play** in that case only. **Effort** S.

## TurnSolver_cpp_2-13. 66 copies of the same five-line flag reader (style, medium)
- **Evidence (COUNTED,** regex for a function that only reads one `EnvOn` into a static and returns it**).** 66 in this range, 37 of them
  through `heurarm::Flag`; 366 and 177 in the whole file.
- **Change.** Two macros, `MTG_FLAG(Name, "MTG_X", default)` and `MTG_ARM_FLAG(Name, SLOT, default)`, one line each. The arm form can take
  the environment name from the slot table, so the name is written once. Do it after item 2, so fewer need converting.
- **Naming in the same pass.** Three flags are inverted: `MTG_NO_ATK_TAP_DISCOUNT` (18310), `MTG_NO_STORM_HOLD` (21854),
  `MTG_NO_SAC_WASTE_PRUNE` (27551). The last two are also read at program start, unlike the rest.
- **Size** ~260 lines removed in this range. **Byte-identical.** **Effort** S-M.

## TurnSolver_cpp_2-14. Small duplicates worth folding when nearby (refactor, low)
1. **Definition lookup.** `a.def ? a.def : ...LookupInterned(a.card_name)` appears 47 times here and 266 in the file (COUNTED by regex). Add `DefOf(a)`.
2. **`NoteGraveyardDamageDrop` / `NoteGraveyardReturnDrop`** (15319-15344) differ in one guard and one argument. Share the source lookup.
3. **`hand_number` lambda** is written twice in the aura host code (23982-23993; 24171-24182). Make it one helper.
4. **Strive cost.** Six colour lines multiply a cost by a count at 15683-15689, near 54318 and near 90931. Add `AddManaCostTimes(dst, cost, n)`.
5. **`SPSX_FIELDS`** (16638) hand-lists over 100 `Action` fields on one line, only for the verify census (16661). Real equality is the defaulted
   operator (TurnSolver.h:1101). A new field is silently missing from the census. Delete the per-field census, or say so in a comment.
6. **Exit-time printers.** 7 structs in this range and 94 in the file have a destructor that only prints counters. One registration helper replaces them.
- **Byte-identical.** **Effort** S each.

## TurnSolver_cpp_2-15. Comments that mislead or have outgrown the code (docs, low)
- 14700-14712: the introduction to `MTG_EXEC_FEAS` payability sits above a forward declaration of `EffectiveCost`. It describes
  `SubsetPayableSequential`, 2,000 lines later. Move it.
- 14900-14905: the introduction to `SeqWalkFixedOrder` sits above `ApexVisibleLineManaOn`; the function starts at 15395.
- 14625: "Temporary diagnostic" on `NonconvWitness*`. Confirm whether it is still needed.
- 21671: `MTG_ATK_FORFEIT_GATE` says "pending measurement + user review"; it was measured and rejected (item 8).
- 26627: `MTG_FOLD_LEGACY_SRC_COND` restores a known bug to prove the verifier works. A unit test would do that without a play-path branch.
- Many comments hold one game's full history (seed, board, counts) above a 5-line function. Keep the rule and the reason in the
  code, and link the document for the history.
- **Byte-identical.** **Effort** S.

---

## Suggested order
1. Item 6 first: it is the safety net for the rest.
2. Items 8 and 2, small deletions.
3. Items 3 and 1 together.
4. Items 7, 10 and 11 together: all are "compute once per enumeration".
5. Items 4 and 5, then 9.

## Checked and healthy
- The unlock-order memo compares the full board on a hit, so a hash collision cannot give a wrong answer (15102-15103).
- The payment memo compares the selected actions but trusts a 128-bit key for the board. That matches the file's other memos.
- The walk pretest falls through to the real walk whenever a card has not been audited (16448, 16482).
- No function in the range is without a caller. Those with one reference in this file are used from other files or unit tests.

## Coverage
- **Outlined by script:** the whole range (439 items with size and whole-file reference count). Reference counts for items with one mention
  were checked across src, test, scripts, tools and docs. All 99 flags read in the range were counted across the tree.
- **Read closely (code; comments only where quoted):** 14538-15000, 15000-15345, 15378-17692, 22651-23250.
- **Read in part:** 18046-18080, 19198-19216, 19999-20070, 20822-20846, 21662-21708, 23421-23470, 23600-23700, 23988-24060,
  24162-24230, 24435-24492, 25184-25196, 25478-25512, 25676-25706, 26618-26640, 27551-27760, 28092-28350.
- **Not read beyond the outline:** most of the attack projection (18220-20690, including `PendingAttackDamageImpl`, `BuildAttackTapCtx` and
  `ProjectPlanWalk`), `EvalCard` (20904-21395), the fold signatures and verifiers (25766-27330), and the trick-target rules (28632-29075).
  These deserve a second pass: they hold 16 `MTG_ATTACK_*` levers, nearly all default ON, that item 2 does not judge.
- Line totals marked "~" are estimates from the ranges given.
