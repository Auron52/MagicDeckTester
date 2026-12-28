# TurnSolver.cpp 43613-58150: the stretches the first reviewer did not read closely (first half)

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named (SE.h = `src/core/SpellEffects.h`).
Everything was read, not run. "Latent" means the code is wrong but I found no current deck or default setting that shows it.

**Overall:** this stretch is in better condition than its length suggests. I found no large dead block and no greedy pick in the search
window. The gains are four hand-kept lists that have drifted from what they copy (findings 1, 2, 3, 6), two helpers that could be shared,
and one 231-line filter that is mostly tracing.

## Findings

### TurnSolver_cpp_4x-1. Chandra's nested cast loses hybrid pips and alternative-cost fields when it is encoded
**Theme** bug. **Value** medium. **Where** 49671-49712 (write), 49713-49767 (read); used at 58195, 97712, 173731, 173760 and `main.cpp:1121`.

- **Read.** The option is an `Action` written field by field into a string, then rebuilt. The cost is written as generic, five colours,
  colourless and `has_x` only. `ManaCost` (`src/core/Card.h:245-300`) also has `x_pips`, `hybrid_count/pair`,
  `phyrexian_count/color` and `twobrid_count/color`.
- **Effect 1.** A hybrid pip is stored flat as its first colour plus that metadata. After the round trip only the first colour can pay.
  `ChandraPaidCastOptionPayable` checks the rebuilt action, so a {B/G} card that only green can pay is not offered at any budget.
- **Effect 2.** Neither emitter's filter (58190-58194, 173754-173755) rejects `emerge`, `pitch_name`, `awaken`, `remand_by`
  or `trick_hand_target`, and none of these is encoded. An emerge variant would come back with its reduced cost and no sign that a
  creature must be sacrificed.
- **Change.** Smallest: write the missing `ManaCost` fields, and reject variants whose riders are not encoded. Better: store the `Action` itself
  behind a shared pointer or an interned id (as `stealspec::Intern` does for tap sets) and keep the string only for the viewer. A third
  option is to generate both halves from one field list, as `SPSX_FIELDS` (16638) already does for another key.
- **Lines** ~10 for the small fix; about -80 for the full one. **Play** can move a deck that holds this Chandra and a hybrid, Phyrexian or
  two-brid card. I did not check the decklists (they are not in the snapshot). **Risk** low. **Effort** S, or M for the full version.
- **Test.** Encode and decode one action per cost type and compare with `Action::operator==`.

### TurnSolver_cpp_4x-2. The post-combat tail's key ignores the tutor target and every other pin
**Theme** bug (latent). **Value** medium. **Where** 45170-45176, used by 45223-45256; folded into the sim key at `Dominance.h:1334`.

- **Read.** `M2TailActionKey` hashes the action kind, the card name and `sac_source_id`. It omits `tutor_target`, `chosen_x`,
  `enchant_target`, `ability_mode`, `cost`, `kicked` and all others.
- **Why it matters.** Eye of Ugin's activation is a deferred action, and it is emitted once per library target (60503-60513) with the target in
  `tutor_target`. Two plans "Eye for Emrakul" and "Eye for Kozilek" have the same head, so the pending tail is their only difference,
  and the key says they are equal. The comment at 45220-45222 records exactly this failure for breakpoint pins.
- **Why it does not show today.** `KeepManaProvider::TapTutorPutCandidates` (`DecisionProviders.cpp:89467`) narrows the Eye to one target,
  and Ulamog's targets are fixed. It shows when either narrowing is off, for example under `MTG_UNPRUNED`, so an audit run would
  report that the wider menu buys nothing.
- **Change.** Hash the fields that select a variant, or reuse the plan signature writer. **Lines** ~10. **Play** none at defaults: the
  key changes value but separates the same tails. **Risk** low. **Effort** S.

### TurnSolver_cpp_4x-3. The Saproling Burst kill projection leaves out the Mycotyrant's growth
**Theme** bug. **Value** medium. **Where** 46511-46534 (`dmg_now`, `dmg_next`); the missing term is `cda_gain`, 46461.

- **Read.** `MTG_FADE_K_CDA_SCALING` (default on) adds one power per new Saproling for each creature whose size counts Saprolings. The three
  peak calculations use it (46464-46487). The four damage projections do not.
- **Effect.** `dmg_now` and `dmg_next` are described as the optimistic reading that admits the big landmarks (46746-46754). With a Mycotyrant
  attacking they are too low by `cda * k * n`, so `k_presence`, `k_fodder` or `k_all` can be refused although it kills. The menu is the only
  source of counts, so that line is then missing at every budget.
- The two conservative twins (`_lo`) are safe without the term. They only miss a chance to narrow.
- **Second gap, same block.** Only three landmarks are tested against the optimistic projection. A count between them that kills is never
  added. The two loops at 46720-46723 already scan every `k` for the conservative reading; a third scan with the optimistic one
  could add the smallest `k` that wins.
- `docs/design/fade-k-menu-ignores-cda-power.md:198` proposed the term for `k_lifetime` **and** `dmg_now`; only the peaks received it.
- **Change.** Add `cda_gain(k)` to both optimistic functions, but not when the new tokens die at once (`C - k*c + A_t <= 0`). Treat the extra scan as a separate step.
- **Lines** ~4, then ~6. **Play** can move Fungus. The menu itself is a USER policy (2026-09-26); this corrects its arithmetic and does not
  change the rule, but report the A/B. **Risk** low. **Effort** S plus an A/B.

### TurnSolver_cpp_4x-4. The breakpoint condemnation filter is 231 lines, mostly tracing
**Theme** refactor. **Value** medium. **Where** 50987-51217, inside the hand loop of `CollectActions`.

- **Counted.** 88 of the 231 lines are comments. About 145 lines (comments included) belong to instruments: the path-dependence probe
  50991-51018, the why-not histogram 51019-51036, `trace_spared` 51058-51094, and the `MTG_CONDEMN_WHO` block 51116-51155, which its own comment calls
  "TEMPORARY DIAGNOSTIC". The rule itself is about 40 lines.
- `MTG_CONDEMN_WHO` is read twice in two ways: `EnvInt` at 51079 and `EnvOn` at 51120.
- The gate is written out three times: in the probe (partly, 51009-51012), in the histogram (51027-51035) and in the real test (51037-51044). They agree
  today. A new condition has to be added to each by hand, or the histogram names the wrong reason.
- **Change.** One function `BpCondemnVerdict(...)` that returns a reason enum. The filter acts on it, and the histogram and trace print it. Then the
  trace cannot drift from the rule. Move the printing beside the other `g_wn_*` code.
- **Lines** about -60, and ~170 leave `CollectActions`. **Play** byte-identical. **Risk** low; it is a hot path, so keep the early exits in
  the same order and compare instruction counts. **Effort** M. Whether `MTG_BP_CLASSIFY` stays is a separate open question in the merged list.

### TurnSolver_cpp_4x-5. Per-source cost stamping runs in a destructor that can throw
**Theme** refactor. **Value** medium. **Where** 50796-50853 (`StampSource`), at the top of the 5,280-line hand loop.

- **Read.** Each loop pass creates an object whose `noexcept(false)` destructor erases illegal variants, stamps source fields and reprices
  every action the pass added. It throws `logic_error` twice. If anything in the body throws first, the second exception ends the process.
- It exists because the body leaves through dozens of `continue` statements. This is also the first obstacle to splitting the loop.
- **Change.** Move the body to `EmitHandCasts(ctx, source)`, where each `continue` becomes `return`, and do the stamping as ordinary code after the call.
  This is the natural first step of the split proposed in TurnSolver_cpp_4-8, and it needs that report's `CollectContext`.
- **Also.** `selected.entwine = action.chosen_x == 2` (50840) reads "X is 2" as "entwined" for every card. It is harmless only because the payer also checks
  `tooth_and_nail` (`ManaPayment.cpp:5105`). Put that test here too.
- **Lines** ~60 changed. **Play** byte-identical. **Risk** low to medium (code motion in a hot loop). **Effort** M.

### TurnSolver_cpp_4x-6. The evoke fold's death-payoff list has fallen behind the function it copies
**Theme** bug (latent). **Value** low. **Where** 49616-49624 (`DefPaysOffDeath`) against SE.h 19177 (`SelfSacHasDeathPayoff`).

- **Read.** The comment says it uses "SelfSacHasDeathPayoff's terms, plus the sacrifice pump". That function now also counts a Lurrus-type
  permission to recast the card from the graveyard, and, by its own comment, reanimators. `DefPaysOffDeath` has neither.
- **Effect.** `PlanHasDeadOptionalEvoke` calls an evoked Foundation Breaker pointless and drops the plan, even if something could bring the
  body back. Only the optional-destroy evoke creature is affected, and I know of no current deck that pairs it with such a card.
- **Change.** Share one predicate over (watcher definition, dying definition) and call it from both. **Lines** ~10. **Play** none
  expected today. **Risk** low; a wider list only keeps more plans. **Effort** S.

### TurnSolver_cpp_4x-7. The madness convoke check rebuilds the board's part for every subset
**Theme** inefficiency. **Value** medium for Vampires, none elsewhere. **Where** 49298-49453; the same pattern in the Orchard code below.

- **Read.** `MadnessCoverInvalidAt` runs per selected subset, at each marked position. Each call builds a cost vector (`MadnessFanCosts`, with a hand walk
  per granter), finds the discard by string, then `MadnessTriggerBooks` walks the hand for haste and the whole battlefield through
  `MadnessBooksBoard`, and calls `MadnessConvokeContention`. None of that depends on the subset. Only the loop at 49359-49419 does.
- **Change.** Compute the costs and the starting books once per distinct (discard name, outlet) when the list's filter data is built (the `VampRulePre` step
  named at 49428), then copy the small struct per subset.
- **Two sites of the same kind:** `CollectedOrchardTailSelectionAllowed` (50256-50264) and `OrchardSelectionUsesPreparation` (50334-50353) copy
  every selected `Action`, a very large struct, for each subset. The second also computes a full cast order each time. Pass
  indices, or test for an unseen-card opener before copying.
- **Lines** ~40. **Play** byte-identical. **Risk** low. **Effort** M. **Unmeasured:** profile a Vampires board with Markov Baron first.

### TurnSolver_cpp_4x-8. Two copies of the "choose N bodies from classes" walk
**Theme** refactor. **Value** medium. **Where** 47877-47913 (Captivating Vampire, Ancestor's Prophet) and 48023-48069 (Westvale Abbey).

- **Read.** Same suffix-capacity array, recursion, slot filling, sort and rollout-leaf exit. They differ in the leaf test (`dominated()`) and in the
  value summed. The class search around them (47842-47861, 47998-48018) also has the same shape.
- `MTG_STEAL_REC_PRUNE` (47885) is a settled switch. The skipped branches all fail `left == 0`, as its comment proves, and the second
  copy has no switch. The only mention outside the code is one design document. Delete it.
- **Change.** `template <class Leaf> void ForEachCountVector(const std::vector<int>& cap, int n, Leaf&&)`, called by both.
- **Lines** about -35. **Play** byte-identical; keep the high-to-low order. **Risk** low. **Effort** S.

### TurnSolver_cpp_4x-9. Shadowborn's full ripple menus are reachable only with the deck's fixed answers turned off
**Theme** dead-code. **Value** medium. **Where** 48236-48239, 48337-48345, 48370, 48460-48479, 48484-48534.

- **Read.** `ShadowbornProvider::RippleFixed` returns `ShadowbornPrunesOn()` (`DecisionProviders.cpp:81914`), and no other provider overrides it. With fixed
  answers, `late` is false, `mt`, `pin_ords`, `wt` and `wv` collapse, and each cast gets one variant. The comment at 48232-48235 says the same.
- **Certain part, delete now:** `caps` (48352) is a constant list holding only -1, so both `for (int cap : caps)` loops and both
  `cap != -1` tests do nothing. The enumerator never emits another value. Keep the `ripple_take_cap` field while tests build it by hand.
- **Second part, ask first:** the wide menus serve only the audit arm (`MTG_UNPRUNED`) and about five test files whose provider returns
  `RippleFixed == false`. The document records 5,488 variants for one cast and calls it unplayable. If that arm is no longer used, about 70 lines go.
- **Also:** the "count copies of this name in the library" loop is written three times (48340, 48462, 48470).
- **Lines** -8 now, about -70 later. **Play** byte-identical at defaults. **Risk** low. **Effort** S.

### TurnSolver_cpp_4x-10. The land-Aura fold does not do what its comment and document say
**Theme** docs. **Value** medium. **Where** comment 46894-46907; code 46935-46961; `docs/design/land-aura-host-decision.md:98-104`.

- **Read.** Both texts say one representative is kept per class, and that keeping `min(class_size, land Auras in hand)` was "a first cut" that was replaced. The code
  keeps up to `keep` members, where `keep` is the number of land Auras in hand. That is the first cut. `alchemist-untap-loop.md:139` describes the code correctly.
- The quoted USER rule (2026-10-01, "usually we have 1 choice") matches the texts, not the code. With two Wild Growths in hand the menu is
  twice as wide as documented.
- **Change.** Decide which is right. The texts argue that spreading is never better than stacking. If that holds, set `keep = 1` and drop the
  hand walk. If not, correct both texts. The comment at 111277-111279 argues for the current code, so the disagreement is real.
- **Lines** ~10. **Play** the text fix is inert; `keep = 1` can move Fungus and Eldrazi Displacer Flicker. **Risk** low. **Effort** S plus an A/B.

### TurnSolver_cpp_4x-11. `OptimisticTurnMana`: a contradictory comment, one uncovered case, three walks
**Theme** docs. **Value** low. **Where** 45757-45944.

- 45881-45894 says banked free casts are credited with "the N LARGEST hand mana values". The next lines (45895-45900) say they are deliberately not credited,
  and the code agrees with the second. Delete the first block. "See FreeCastChargeAvailable below" should be `FreeCastChargeLive`, which is above.
- 45879 credits one land drop. With two drops available (`Player::LandDropsAvailable`, used at 47700) the ceiling is too low, which is the
  direction this function must avoid. Its live reader is the madness gate (49105); the emission prune is off by default. Multiply by the drops left.
- It walks the battlefield three times (45808, 45910, 45928) after `AvailableManaPool` has done so once. The last two merge easily.
- **Lines** about -25. **Play** none expected; Vampires is the only live reader. **Risk** low. **Effort** S.

### TurnSolver_cpp_4x-12. Misplaced and outdated comments, and small repeats
**Theme** style. **Value** low. All byte-identical, **Effort** S each.

| Where | What |
|---|---|
| 45133-45161 | The order-condemnation comment (29 lines) belongs to `StampM1Hand` at 45292. The post-combat tail code was later inserted between them |
| 48332-48336, 48448-48456 | Describe a budget-staged "late wave" and "deep wave" that "stay until it lands". 48227-48235 says both were deleted |
| 46116, 46553 | A lost line break has joined a separator line and the first comment line |
| 46336, 51437 | Fixed line numbers from an older file (":8216/:8361", "TurnSolver.cpp ~14205"). Name the function instead |
| 49969-49973 and 49988-49992 | The same eleven-parameter "marks an entering creature" test, on two `CardParams`. One helper keeps the fold's proof in one place |
| 46274-46282, 46374-46375 | "Can sacrifice a Saproling" is written three times in `ReadFadeBoard` |
| 48800-48802 and 48806-48808 | The same graveyard search, twice in one loop |
| 47717-47725 | Parses WUBRG letters by hand; `TokenColourIs` (48970) is the inverse of the same map |
| 47131, 47922, 48072, 48655, 48756, 49224, 49456, 50990 | `g_search_candidate_enum || g_condemn_root_turn < 0`. Give it a name, `InDecisionSpace()`: a reader must know both globals to see that it means "not a rollout leaf" |

## Known patterns, new sites only
- **Hand-built activation actions** (TurnSolver_cpp_4-9): 47807, 47977, 48658, 48721, 48847, 48877, 50544, 51500.
- **Settled fold switches with no open question that I saw:** `MTG_STEAL_REC_PRUNE` (finding 8). `MTG_ORCHARD_COLOR_FOLD` (50525) and `MTG_LEGEND_KEEP_OLD_FOLD`
  (49941) are sound folds that are on; their off side is a plain A/B hatch. `MTG_COLLECT_MEMO` has a verify mode: keep that, not the off side.
- **String sets rebuilt per call:** `BuildAttachSpellPairs` (47379, 47414-47415).

## Healthy, no action
- `LegendKeepOldDominates` proves its case and refuses anything it does not know. `EmitTapSacTransformVariants`' readiness fold is argued per case.
- `EmitStealVariants`, `EmitSacNamedVariants`, `EmitTargetedDestroyVariants` and `BuildAttachSpellPairs` offer every distinct option. Their only
  front pick is the rollout-leaf one, which the rules allow. The equip fold's narrow target test (47224) is safe because only Bruna opts in.
- `XPotentialFromSamePlanProducers` errs in the generous direction in every term, as it says.
- `ReadFadeBoard` is lazy and built once per call, and the pool audit costs one flag test when off.

## Coverage
- **Stretches the first reviewer did not read closely, in file order:** 45108-45291 (184 lines), 45740-46931 (1,192), 47080-47561 (482), 47656-50019 (2,364),
  50179-50580 (402), 50783-56379 (5,597, the hand loop), 57733-57868 (136). Total 10,357; half is 5,179, which ends near line 51,337.
- **Read in full by me:** the first five stretches and 50783-51513, that is up to the start of the generic {X} block. The colleague's half starts at 51514.
- **Read only where a finding needed it:** 46945-47004, 58165-58200, 60455-60512, 61440-61484, 99770-99815, 173735-173768, and parts of SE.h,
  `DecisionProviders.cpp`, `AIEngine.cpp`, `Card.h` and two design documents.
- **Not done:** nothing was run. I did not check which decks hold each card, since `decks/` is not in the snapshot. I did not trace the callers of the Orchard
  subset walk (50355-50435) far enough to judge its correctness, only its cost.
