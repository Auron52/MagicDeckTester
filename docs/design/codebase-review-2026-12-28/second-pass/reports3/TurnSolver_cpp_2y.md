# TurnSolver.cpp, second pass over the unread half: lines 23251-29075

Line numbers are the snapshot's `src/ai/TurnSolver.cpp` unless another file is named.
READ = seen in the code. INFERRED = reasoning, not run. Nothing was built or run, so no gain below is measured.

**Main message.** The code here is mostly sound. Its rules are guarded and most candidate loops are cheap.
The useful work is four small fixes, one more rule written twice, and several copied blocks.
I found no bug that I can show changing a game today.

---

## TurnSolver_cpp_2y-1. The fold confuses hand slot 5 with permanent number 5 (inefficiency, medium)
- **Evidence (READ).** `FinalizeFoldTags` decides whether a source offers more than one action. It uses one plain `int` for two number spaces.
  - Line 26645: `k = (a.hand_index >= 0) ? a.hand_index : a.sac_source_id`.
  - Line 26582: `source_key` returns `hand_index` for a hand cast, else `sac_source_id` (a card number).
- **Effect (INFERRED).** A cast from hand slot 5 and an activation of the permanent numbered 5 count as one source with two actions.
  Lines 26657-26660, and the second check at 26669-26705, then switch that fold class off. The fold is lost, not wrong: play stays legal,
  but the menu keeps duplicate branches. It depends on which card numbers were drawn, so two equal boards can have different menu sizes.
- **Change.** Give hand slots their own range, for example `-1 - hand_index`, in both places through one helper `FoldSourceKey(a)`.
  Keep the "source 0 is skipped" rule at 26644. Check actions that set both fields: today `source_key` and the count treat them differently on purpose (26664-26668).
- **First step.** Count how often a class is dropped only by a mixed pair (`g_fold_drop_src` already counts all source drops).
- **Size** ~8 lines. **May move budgeted play** (less waste, so more depth). It is a sound collapse, so the 2026-10-01 ruling applies. **Risk** low. **Effort** S.

## TurnSolver_cpp_2y-2. The duplicate-source rule is written twice (refactor, medium)
- **Evidence (READ).** `DupCompactReject` (27202-27260) and the loop in `SubsetHasDuplicateSacSource` (27342-27467) apply the same clauses in the same order.

| Clause | Compact | Slow |
|---|---|---|
| Sacrifice for mana | 27225 | 27344-27351 |
| Free-cast slot | 27227 | 27355-27362 |
| Paid and free of one card | 27229-27237 | 27368-27377 |
| Loyalty, Garth, Blink, permanent ability | 27239-27246 | 27380-27419 |
| Fold prefix, remand, pitch, Fireblast | 27247-27255 | 27429-27455 |
| Birthing Pod | 27256 | 27457-27464 |

- Six slow clauses are one block that differs only in the action kind.
- **Who still needs the slow copy:** calls with no summary (`dc == nullptr`). These are the fold verifier (27025), the call at 77997,
  and `MTG_DUP_SRC_SKIP=0`. Lines 75295 and 105363 are the main call sites.
- **Change.** Build a small `DupCompact` for the remaining callers, then delete the slow loop and `MTG_DUP_SRC_SKIP`. If that is awkward, the
  cheap version is one lambda `same_source_pair(kind)` for the six blocks.
- **Watch.** The Fireblast clause tests `FireblastCopyPinsOn()` only in the slow copy (27454). Confirm the summary builder applies it to the bit.
- **Also.** The check at 27292-27301 (two casts funded by one permanent) runs first on every subset, before the clause mask, and records no clause hit. Give it a mask bit like the others.
- **Size** ~100 lines removed. **Byte-identical** intended. **Risk** medium: a rejection rule. **Effort** M.

## TurnSolver_cpp_2y-3. The Aura host cache key leaves out fields its cached board depends on (bug, low)
- **Evidence (READ).** `AuraPlanBaseFingerprint` (24293-24304) says it holds "every action field the base reads". It holds kind, name, source, victim, hand index, X and
  non-Aura target. The board it caches (`AuraPlanHostBaseInto`, 23975) also reads `a.cost` (24031), `a.bestow` (24030, 24035), and `rock_mana`, `ritual_float`
  and `mint_gain` (24065). It also passes the whole action list to `BatchPrepayMainCasts` (24024).
- **Effect (INFERRED).** At 110575-110585, two plans that differ only in payment (alternative cost, kicker, life for a pip) share the first plan's board.
  The second plan is then ranked with the wrong creatures tapped, so the wrong Aura host may be kept. Not observed. It needs an Aura deck with a creature mana source and such a cost choice.
- **Change.** Copy the plan's actions, clear the target of each creature Aura, and hash with the existing `ActionFoldSig` (26329), which covers cost and mode fields.
  Two cautions: that signature omits `hand_index` and `mint_gain`, and it omits the source for non-casts, so mix those three in.
  This also replaces about seven string appends per action with a 64-bit hash. A hash match would then be trusted; compare on a hit if that is not wanted.
- **Size** ~12 lines. **May move play** in those cases only. **Effort** S.

## TurnSolver_cpp_2y-4. The trailing-payment repair gives up silently above 8 sources or 4 holds (bug, low)
- **Evidence (READ).** `TrailingStepOwedHold` (25397-25455) chooses which sources to hold back so a later planned activation can still be paid.
  - `kMaxCand = 8` (25428): if the first payment tapped more than 8 sources, it returns "no hold" at 25430.
  - `kMaxHold = 4` (25429): it never tries holding 5 or more.
- **Effect (INFERRED).** Its own comment (25383-25392) describes the failure without a hold: the activation is dropped and "the search had scored the line it could not execute".
  Above the limits that failure returns, at any budget. A cost of 9 or more, or a board of one-mana sources, is enough.
- **Why the limit exists.** Each trial copies the whole `GameState` and pays (25442): up to 162 trials for 8 choose 1 to 4.
- **Change.** First count exits at 25430 and full failures at 25454. If either is not zero, replace the search over combinations with one ordered pass: hold each used source in turn and keep the hold only if the step still pays.
  That is at most n trials with no size limit. Try the present search first, so lines it repairs today stay identical.
- **Boundary.** This is payment, not a search branch, so it fits the 2026-12-16 "no branching on mana" rule.
- **Size** ~25 lines. **May move play** only where the hold fails today. **Risk** low. **Effort** S to count, M to change.

## TurnSolver_cpp_2y-5. Four near-duplicate blocks that should be one helper each (refactor, medium)
1. **"This plan's creature Auras hit a shrouded host" is written twice.** `SubsetHasShroudBlockedAura` (23898-23927) and `ActsHaveShroudBlockedAura` (24311-24333), which calls itself a "lockstep twin".
   Give both a shared body that takes the shroud source per action. ~18 lines.
2. **`ApplyManaUnlockEquips` holds two copies of "pay for the Equip, drain the old host, attach, record"** (25082-25089 and 25127-25134).
   One `FirePlannedEquip(state, acts, a, fired_out)` replaces both. ~10 lines.
3. **`BuildBigOnlyCtx` / `BigOnlySubsetPayable` (24783-24830) and `BuildSubtypeOnlyCtx` / `SubtypeOnlySubsetPayable` (24853-24922)** are one idea:
   collect restricted supply, sum the costs it cannot pay, test the rest. One `RestrictedCtx` with an "eligible" test covers both, and a third restriction would need no third copy. ~50 lines.
   Keep one difference: the subtype form subtracts only the floating part from the noncreature pool (24915-24920), and the big-spell form subtracts all of it.
4. **"Find my permanent by card number"** is a hand-written battlefield loop at 23320, 23389, 23807, 24318, 25011, 25017, 25037, 25073, 25111, 25118, 25201, 25253, 25315, 25340, 25585.
   Use one `FindOwnPermanent(state, controller, number)`. ~40 lines. Some sites do not test the controller (24318, 25201); keep that per site.
- All **byte-identical** intended. **Risk** low. **Effort** S each, M for number 3.

## TurnSolver_cpp_2y-6. Three spellings of "add one mana cost to another" treat unusual pips differently (refactor, medium)
- **Evidence (READ).**
  - `AddCostCarryingHybrids` (24758-24765) keeps at most 6 hybrid pips and silently drops the flexibility of the rest. It also ignores snow, X, two-or-colour and phyrexian pips.
  - The `add` lambda in `TrailingOwedBill` (25292-25301) refuses the cost when it meets X, two-or-colour, phyrexian or a 7th hybrid pip, and it does add snow.
  - `AddManaCost` is used for the same purpose at 28681.
- **Effect (INFERRED).** A subset with more than 6 hybrid pips is judged with the extra pips fixed to their first colour, so a payable plan can be refused at any budget.
  No decklist file I scanned holds four or more different cards with two-colour hybrid costs, so this is latent.
- **Change.** One adder that returns whether the sum is exact. Callers choose what to do when it is not. Add `AddManaCostTimes` (first report, item 14) at the same time.
- Related: `ActivationEquivTag` (26753-26761) lists cost fields by hand and omits hybrid, phyrexian, snow and two-or-colour. This is harmless because `ActionFoldSig` re-checks the full cost (26600-26605). Call `FoldMixCost` instead: 9 lines become 1.
- **Size** ~25 lines. **Byte-identical** for today's lists, except that tag values change. **Effort** S.

## TurnSolver_cpp_2y-7. "Plain permanent" and "same action" depend on hand-kept field lists (tests-tooling, medium)
- **Evidence.** I compared the structs with the code by script, then read the results.
  - `PermIsPlainForFoldImpl` (25766-25884) never reads `skip_next_untap`, `temp_indestructible`, `paired_with`, `islandize_target`, `lore_counters`, `created_by_number`,
    `pay_sac_eaten`, `etb_tap_pending`, `gained_control_this_turn`, `cond_haste` (`src/core/Permanent.h` 640-993).
    `entered_this_turn` is also absent, but on purpose (comment at 25773).
  - `ActionFoldSig` (26329-26510) omits 24 of the `Action` fields. Examples: `awaken`, `cast_from_top`, `haste_rider_hand`, `mint_gain`, `mint_hand_magnet`, `needs_cast_mask`, `cont_pins`.
    `hand_index`, `equiv_tag` and `equiv_ord` are correctly left out. The function is also used outside this fold (32678, 32963, 33093, 33242, 65722, 65819), where an omitted field matters more.
- **Effect.** Two copies that differ only in an omitted field can be folded as equal, and one choice is lost. For example, one of two equal activation sources is paired by soulbond.
  I did not find a deck where this happens.
- **Change.** Do not add fields blindly. Add a unit test, or a `static_assert(sizeof(...))` beside each list, that fails when the struct grows, so each new field gets a decision: "compared" or "ignored because ...".
  Then decide the fields above one at a time, starting with `paired_with`, `skip_next_untap` and `temp_indestructible`.
- **Size** ~40 lines. **Byte-identical** for the guard. Adding a field may move play, always towards more options. **Effort** S for the guard, M for the review.

## TurnSolver_cpp_2y-8. Fold diagnostics that outgrew the fold (dead-code, medium)
- **Evidence (READ).** All default off:

| Switch | Lines | What it does |
|---|---|---|
| `MTG_FOLD_REFUSE_CENSUS` | 25707-25764, plus 18 `why = ...` lines in 25766-25883 | Counts why a permanent was not plain |
| `MTG_FOLD_TRACE` | 27104-27130 | Prints each prefix rejection |
| Census counters in `FinalizeFoldTags` | 26550-26555, 26603, 26610, 26658, 26676-26682, 26700-26704, 26713-26721 | Count fold outcomes |

- The second duplicate-source check has two routes (26669-26687 pairwise, 26688-26706 hash map). They differ only in speed, and the census makes each twice as long.
- **Change.** Delete the refusal census and the trace: about 85 lines and one static destructor. Without the counters, the two routes shrink to about 15 lines.
  Keep `MTG_FOLD_VERIFY` (26990-27078): it is the only check that a fold loses nothing.
- `VerifyFoldRecoverable` takes `a` and `tag` and discards them (26995). Drop both parameters.
- **Before deleting:** design documents mention fold switches (my search did not separate the four names). Read those mentions first, and rescue the numbers if they matter.
- `MTG_FOLD_LEGACY_SRC_COND` and `MTG_EDF_HAND_GOFF_DEBUG` (23714-23735 here) are already in the merged deletion list.
- **Size** ~100 lines. **Byte-identical.** **Effort** S.

## TurnSolver_cpp_2y-9. The life-for-mana rule trusts a pool that ignores spending restrictions (bug, low, latent)
- **Evidence (READ).** `SubsetPhyrexianDominated` (28632-28711) drops a plan that pays life when `AvailableManaPool(state).CanPay(combined)` says mana would do.
  Its comment (28625-28629) says it prunes only when the mana-paying twin is "unambiguously affordable".
- **The gap.** That pool also credits mana with spending limits. `BuildSubtypeOnlyCtx` and `BuildBigOnlyCtx` (24853, 24783) exist because "both flat pools credit it".
  With such a source, the mana-paying twin can be unpayable while the life-paying plan is dropped. That line would then be missing at any budget.
- **Today:** not reachable from the decklists I scanned. No list holds both a phyrexian card and a creature-only or subtype-only source (Ancient Ziggurat, Giada, Smokebraider, Somberwald Sage). I did not check big-spell-only sources separately.
- **Change.** Return false when either restricted context is live, or subtract the restricted supply first. **Size** 3-5 lines. **Byte-identical** for those lists. **Effort** S.

## TurnSolver_cpp_2y-10. Repeated copies and scans in the mana and host helpers (inefficiency, low)
None is measured. Fix them only when already editing the function.
1. `DrainOutgoingHasteHost` copies the whole `GameState` (25035) to ask whether one creature could still tap after the Equipment moves. A battlefield copy is enough if `ApplyEquip` can take one.
2. `RetargetSolveAuraHosts` allocates a vector 0..n-1 for every host combination (24404-24406). Build it once before the loop. Its `shroud_src` parameter is unused (24343): remove it.
3. `RetargetSolveAuraHosts` returns silently above 4,096 combinations (24387). This is depth-0 and leaf policy, so no searched line is hidden. A trace count would show whether it ever fires.
4. `SamePlanHasteSupply` (24669) loops over the selection up to twice per mana creature, and runs per subset when the bound is positive (106434). The board-haste answer for each candidate (24685) does not change within one enumeration; compute it once.
5. `HastedHandDorkXPotential` recomputes the best lord bonus for each scaled creature (24611-24617). The value does not depend on that creature, so move it out of the loop.
6. `SubsetHasIllegalSplice` builds `std::string` copies of card names (28772-28777). Use `InternedName`, as the copy table at 26973 does.
7. `SubtypeOnlyEligible` calls the plain `Lookup` (24887). Every neighbour uses `LookupInterned`.
- **Byte-identical.** **Effort** S each.

## TurnSolver_cpp_2y-11. New sites of known patterns (compact list)
- **`a.def ? a.def : LookupInterned(...)`** (first report, 14.1): 23771, 23851, 23952, 24019, 24029, 24036, 24186, 24282, 24354, 24379, 24819, 24971, 25030, 25070, 25097, 25577, 28929, 28959, 28990, 29009, 29056, 29071.
- **Settled default-on switches in the unread part, not in the first report's table:** `MTG_FOLD_ACT_SOURCES` (25935), `MTG_FOLD_HAND_CASTS` (26142), `MTG_POD_LOOP_FOLD` (25909), `MTG_SAME_PLAN_HASTE_SEQ` (24658),
  `MTG_HASTE_DORK_X_POTENTIAL` (24590), `MTG_HASTE_HOST_DRAIN` (25002), `MTG_SAC_DUP_WALK_FOLD` (26816), `MTG_DUP_ACTION_FOLD` (26857), `MTG_PHY_DOMPRUNE` (28636).
  I read the code comments only, not the history of each. Check history before removing any. `MTG_WINGS_HOST_ORDER` (24130) carries a USER order: keep the behaviour whatever happens to the switch.
- **Exit-time printers** (14.6): 25731, 26829, 26868.
- **Overlong comments:** 25773-25808 (36 lines above one condition).

---

## Suggested order
1. Item 1: count, then fix. It is the cheapest change that can remove search work.
2. Items 3 and 9, and the size guard in item 7: small and defensive.
3. Item 8, then item 2. The deletions make the fold code much easier to merge.
4. Item 4: count first.
5. Items 5, 6, 10 and 11 when nearby.

## Checked and healthy
- **Tag collisions cannot merge different actions:** every member's 64-bit signature is compared with the first member's, and a mismatch switches the class off (26600-26605).
- **Rule 6b/3 loops in the fast Vampires filter** use precomputed counts and small stack arrays. I found nothing to fix beyond the known duplicate.
- **Sacrificed hosts and shrouded Equip targets** (23780-23886): the frozen-board facts are computed once per enumeration.
- **`IndestructibleGrantTargetInert`** (28840-28876) lists every reason a target could still matter before calling it useless.
- **The persist-loop, lock-breaker and hand-target rules** (23752, 28951, 28966) exit early for decks that do not use them.

## Coverage
- **How I took my half.** From the first report's coverage section, the stretches it did not read total about 9,700 lines. The midpoint falls near 22,650, so I took 23251 to 29075 (about 4,900 lines).
- **Read in full, with comments:** 23251-23600, 23700-24434.
- **Read as code, with most comments shortened or skipped:** 24494-25500, 25563-25675, 25707-27520, 28632-29075.
- **Not reached:** 27761-28091 (the slow sacrifice-fodder function and its helpers) and 28351-28611 (the sacrifice-waste pair). The first report judged them as duplicates (its item 5), but nobody has read them line by line.
  Also only seen in part: 26042-26046, and the comment blocks inside 25707-29075.
- **Not checked:** whether the summary builder behind `DupCompact` gates every bit as the slow copy does, how often any path runs, and the history of the switches in item 11.
