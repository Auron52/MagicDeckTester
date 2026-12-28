# Check of TurnSolver_cpp_2.md

Checked by reading the snapshot and by grep; nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` unless a file is named.
No finding is refuted outright. Ten need a correction before anyone acts on them; the ones that change the work are 3, 5, 7, 8 and 9.

| Item | Verdict | In one line |
|---|---|---|
| 1 | confirmed | The 8+ cast limit is real, at both sites, at any budget |
| 2 | corrected | Safe, but `MTG_UO_FOLD`'s off branch is the main route, and 5 of the switches serve tests or an A/B hatch |
| 3 | corrected | The two searches are no longer equivalent: only the old one gets the line payer's repair |
| 4 | corrected | True duplicate, but a unit test does compare the two copies |
| 5 | corrected | `MTG_SAC_FODDER_RESERVE=0` also needs the slow function |
| 6 | corrected | No script runs them; two pairs are covered by unit tests |
| 7 | corrected | Real repeat work, but "high" is not supported |
| 8 | corrected | Two reasons are out of date; the deletions stand |
| 9 | corrected | `fail_at` has a second reader |
| 10 | confirmed | There is also a sixth copy |
| 11 | corrected | Runs on memo misses, not on every subset; the tie-break must be kept |
| 12 | confirmed | Low |
| 13 | corrected | Counts are low |
| 14 | confirmed | One more strive copy |
| 15 | confirmed | |

## Item 1: confirmed
- 17154-17168 and 17322-17343 build only single moves when `n > 7`, and neither reads a budget. No later step in `SubsetPayableSequentialTail` tries more orders in
  autonomous play, except the ETB/decider order and `WakeFirstOrder`.
- `UnlockPayableOrder` (17978, the apply site) calls the same search. Changing the shared tree changes both, which is required: widening only the menu
  would offer lines the apply drops.
- Cost needs care. The walks are unpriced by a USER ruling (2026-11-24, handoff-mana-chain line 5584), so a full tree at 8+ casts has no budget brake,
  and the tree memo holds only 2,048 entries (`kCap`). The proposed count-first step is right.

## Item 2: corrected
- Flags, defaults and the "not in scripts/tools/test/*.sh" claim check out. Removing the switches is byte-identical at defaults.
- **`MTG_UO_FOLD`:** the `else` at 17628 is not just for "non-domain lines". The fold also requires `!walk_via_ops` (17576), and `walk_via_ops` is true for every selection with
  no Vial put, reveal cost, Orchard tap, or unlock/trailing equip. So ordinary domain lines take the `else`. Keep that branch whole.
- **`jumbo-apply-drop-order-2026-11-18.md:468`** records a decision to keep `MTG_UO_DFS` and `MTG_UO_FOLD` as the legacy hatch. It is an agent's note, not a USER ruling, but mention it.
- `MTG_VAMP_RULE_PRE_LAZY` is an integer threshold, not an on/off switch. Its value (8) stays unless item 4 is done.

## Item 3: corrected
- Reachability and the duplicated blocks are as described.
- **The equivalence claim is out of date.** `SeqWalkFixedOrder` (15385-15394) sends a plain walk through `linepay::WalkLinePay`, which re-runs a failed payment with the line
  backtracker; `MTG_LINE_PAYER_WALKS` defaults to 2 = live (LinePayProbe.cpp:3109). With `dfs != nullptr` it does not. The order-by-order search calls it with no `dfs`, so it gets the repair and the tree does not.
- Consequences: (a) deletion is byte-identical only up to 16 casts, where the old search is already unreachable; (b) `MTG_UO_DFS_VERIFY` and the unit-test oracle can now report mismatches that are not
  tree bugs; (c) a brute-force test oracle must call the walk without the repair.
- **New, worth its own look (READ, frequency unknown):** the fold at 17576 walks the GIVEN order inside the tree, so a line with an equip or Orchard tap loses the repair there that `run_walk(order)`
  would give it. The apply site does get it (18019). Its "EXACT" comment (17567) predates this.

## Item 4: corrected
- Both bodies, the live slow routes (first 8 calls, over 32 selected, a third subtype) and the size are right.
- "They agree only by hand" is wrong: `VampRulePreAgreeForTest` (23688) compares them on random selections in `test_vampires_perf_p.cpp:101`. That test is not in smoke or regression.
- The prefilters at 77853 and 109260 call the fast copy directly, only when `pre.vamp.built`. A merged version must keep that condition or re-check it.

## Item 5: corrected
- Duplication confirmed. Under `board_persist` the slow fodder function can only return false (27778-27796), so moving that exit to the caller is safe.
- **Missing condition:** `BuildFodderIndex` also stands down when `SacFodderReserveEnabled()` is off (28132). That is a per-job lever, default ON (26105), and its off arm is the separate `plan_can_add` path. The slow
  function cannot go until that lever is retired too.
- It also stands down when `sac_src_def` is empty (28133), which happens when the pre-filter instruments are armed. The waste index has the same fallback.
- Only 3 distinct victim subtypes exist in `cards.json` (Goblin, Saproling, Vampire), plus outlets with none, so the slot limit is not reached in practice.

## Item 6: corrected
- All ten names confirmed; none appears in `test/*.sh`, `test/*.py`, `scripts/` or `tools/`.
- Add: the Vampires pair and the unlock-order tree do have unit tests against their slow twins. The other checks have none that I found.
- The overnight tier is budgeted and already long; keep the added games few. Fix the item 3 mismatch first, or the unlock-order check may fail for a known reason.

## Item 7: corrected (medium, not high)
- The key is rebuilt per call as described, and `state` is const across the cited loops.
- The first review measured `BuildSimKey` at about 3% of samples (performance.md:410) over all its callers. `LibSig` and `FsOrderSig` are extra and unmeasured. Profile before ranking this high.
- "For every subset" overstates it: the enumerators call the walk after cheaper gates, and `AuraLineRefused` runs before the key.
- The board half is not contiguous in the hash (`g_line_unpaid_cost` and the tree context are mixed before the actions, `LibSig` after). Reordering changes key values, not results.

## Item 8: corrected
- **Confirmed deletable:** `MTG_PO_DAMAGE_ORDER` (stronger evidence at handoff line 4827: "fails (Midrange d0 +8) -> stays OFF, delete later"; also delete its heuristic slot), `MTG_ATK_FORFEIT_GATE`,
  `MTG_COLOR_RESERVE`, `MTG_EVAL_CAST_TOKENS`.
- `MTG_EVAL_CAST_TOKENS`: its note says the verdict rests on one card and that the gap is real. Move that note to a design doc when deleting.
- **`MTG_ATTACK_LORD_CAST`: right to keep, wrong reason.** The re-test is done and the USER ruled on 2026-11-28 (analysis-Elves.md:843): "I'll leave it off for now ... theoretically we could turn that on in the future".
  The "USER call" comment at 19212 is stale.
- **`MTG_DIG_MANA_LAST`:** the doc also says "Keep the lever; it is the measured answer to a standing user request".
- **`MTG_FOLD_COUNTER_SOURCES` ON:** lossless in the record, but it moved units by -0.09% on Fungus with the search fold on, so it can move budgeted play. Treat it as a play change. The spore pool has since taken over its main case
  (EngineFlags.h:334).
- `MTG_SAC_DRAIN_LETHAL`: no verdict found, confirmed. It adds an action (a lethal burst), so it is a missing line rather than a prune. Measure it; do not delete it.

## Item 9: corrected
- Size, structure, the unused `plan_haste_source` and the repeated permanent block are confirmed.
- `fail_at` is not used only by the order-by-order search. `OrderPaysSequentiallyImpl` (17789) passes it on as `fail_pos` for the EDF prefix rule. So it must survive item 3, and a `Fail()` helper that reports more
  positions will let EDF skip more orders. The prefix argument at 17730 supports that, but check it on EDF.

## Item 10: confirmed
- Add `OrderPaysSequentiallyImpl` (17751): the comment at 16277 names it as the third site that must move in lockstep.
- The memo gates are deliberately stricter than the order build. Keep that difference when merging.

## Item 11: corrected (low)
- The sort is behind the cross-enumeration memo and the pretest, so it runs on misses only, and a one-cast order makes no comparison.
- Equal ranks go to `CastOrderNameTieLess`, a further provider call. The rank array must keep that tie-break.

## Item 12: confirmed (low)
- The walk removes a hand card only through a permission cast's commit; ordinary casts and imprints leave the scratch hand alone. `original_hand_source` can be null, so the fix needs a guard.

## Item 13: corrected
- My regex, which also accepts comments inside the body, finds 76 readers in the range (38 through `heurarm::Flag`) and 561 (227) in the file. The case for a macro is stronger than stated.
- Overlaps first-review providers 7 (one list for per-job levers). Do the arm form with that work.

## Item 14: confirmed
- `hand_number` is identical in both places. Strive has a fourth copy at `AIEngine.cpp:8258`; `AddManaCostTimes` should cover it.

## Item 15: confirmed
- The misplaced comments at 14700 and 14900 are as described. `NonconvWitness*` is still called at 138570 and 161668, so removing it means editing those sites too.

## Other corrections
- "Name-string comparisons: none" is wrong: `"Boros Charm"` is compared at 20652 and 20665. Line 20654 also tests the provider's name
  (`"ModernRwBurn"`), the pattern first-review providers 9 wants replaced by a provider hook.
- "No function is without a caller" and the flag count (99; 65 on my count default ON, against 66) were consistent with what I saw.

## Not checked
- The per-line size estimates, and whether each flag's off branch has other side effects.
- History for `MTG_SAC_DRAIN_LETHAL`: the search took too long and was stopped.
