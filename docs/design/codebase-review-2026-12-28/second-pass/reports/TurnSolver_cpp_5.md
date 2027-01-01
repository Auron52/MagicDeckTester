# TurnSolver.cpp lines 58151-72687: review

All line numbers are `src/ai/TurnSolver.cpp` in the review snapshot unless another file is named. Read only: nothing was built or run.
READ = seen in the code. COUNTED = from a grep, stated. RECORDED = a result already in the repo's comments or docs. INFERRED = my reasoning, not run.

## Outline of the region

| Lines | What | Note |
|---|---|---|
| 58151-66643 | second half of `CollectActions` (whole function: 50581-66643, 16,063 lines) | no helper boundary at column 0 anywhere in these 8,493 lines |
| 58151-59385 | loyalty tail, then 9 separate battlefield passes, one ability family each | |
| 59386-62057 | one `for (src : battlefield)` body, 2,672 lines, about 30 ability families | |
| 62058-63700 | sacrifice outlets, bursts, Pod, combo routes, graveyard casts | |
| 63786-66642 | about 25 post-passes that erase from or append to `actions` | |
| 66656-67190 | activation families, group keys, group waves, space caps, timing | |
| 67190-68045 | viewer estimate and `CapGroupsBySituationalRank` (756 lines) | outlined only |
| 68110-69337 | mana bounds, ritual/rock credit, the selection-exact gate and its cuts | |
| 69338-70422 | diagnostics (`shapestats`, `enumstats`, `gefcensus`, collapse census) | see finding 9 |
| 70423-70949 | duplicate-sacrifice, duplicate-activation and flat-gate folds, one test seam | |
| 70951-71560 | `EnumeratePlanPositions` (610 lines, 504 of code); called at 74322, 78073, 109535 | |
| 71595-72687 | ritual drop, restrictor checks, solve memo, `GreedyPermit`, aura-swap pins | mostly skimmed |

**No function here is without a caller.** COUNTED: for each file-scope function from 66643 on, a whole-word search of `src`, `test/unit` and `tools`;
the minimum was 2 (definition plus one use).

## Findings

### TurnSolver_cpp_5-1. Every collection rebuilds the whole action list for a burn pass that most decks never use -- inefficiency, high
- **Evidence (READ).** 66491-66504: `std::vector<Action> burn_targets;` then every action is moved into it and the vectors are swapped.
  There is no guard and no `reserve`. `Action` is 480 bytes (`TurnSolver.h:506`), so each call allocates, and reallocates as it grows.
- Its sibling directly below (66509-66531, X burn) does it properly: an `any_of` guard and a `reserve`.
- The scry pass (66547-66589) reserves but has no candidate guard. `MTG_CAST_SCRY_SEARCH` is default ON (35305), so every searched
  collection with a library rebuilds the list. Only four cards have `cast_scry` (Preordain, Magma Jet, Loran's Escape, Opt) and one has
  `ring_tempt_other_bearer_scry` (Galadriel) (COUNTED in `cards.json`).
- **Change.** Give both passes the X-burn shape. Test for a qualifying cast first; rebuild only then; reserve.
  The scry test must keep the ring-tempt route (66566-66574), not only `cast_scry`.
- **Size** about 10 lines. **Play** byte-identical: order is unchanged when nothing qualifies. **Risk** low. **Effort** S.
- **Verify.** Smoke digests equal; instruction count on one non-burn deck. The gain is not measured.

### TurnSolver_cpp_5-2. Two fixed widths hide lines at any budget -- bug (findable at large budget), high
- **(a) Reveal-top.** 59404-59405 caps Call of the Wild at 3 activations a turn (`MTG_REVEALTOP_KMAX`, default 3), whatever the budget.
  RECORDED (`search-recoverability-audit.md`, "HATCHES BUILT + PROBED"): 1,000 games uncapped against capped were byte-identical, so it was "closed".
  That was at the shipped budget. The rule tests the top of the range, and the pool already bounds K.
  **Change:** remove the cap and the flag (about 7 lines).
- **(b) Pumps.** 61680 `if (kmax > 3 && !team_pump_mainphase) { kmax = 3; }` has no flag and no reason given. It applies to human play too.
  By `cards.json` it reaches Burning-Fist Minotaur ({1}{R}), Resplendent Angel ({3}{W}{W}{W}), Migloz ({2} plus oil) and Sethron ({2}{B/R}).
  Valiant Knight and Vito are already held to 1 at 61687. Purphoros is exempt.
  **Change:** drop it; mana, hand size and oil counters already bound K. The hybrid clamp at 61692 must stay.
- Two more of the same shape: the Jitte pump at 59209 and the swap chain at 59099, each `min(.., 3)`. Check them in the same change.
- **Play** (a) probably identical at shipped budgets; (b) may move play. **Risk** wider menus on big-mana boards; if cost shows, order through
  the provider rather than cap. **Effort** S code, M with the A/B. I did not trace whether another path (combat pumps) already reaches K > 3.

### TurnSolver_cpp_5-3. Settled levers whose losing side can go -- dead-code, high
Each verdict below is written in the repo. "Whole tree" = grep of `src test scripts tools`.

| Lever | Where | Verdict on record | Delete |
|---|---|---|---|
| `MTG_SPORE_HOLD_WIDE`, `_NONE`, `_SECOND` | 61085-61104; `HeuristicArm.h:249-251, 1509-1511` | byte-identical to the default on 7/7 seeds at both depths (`fade-k-axis-landmarks.md`); the USER's question about a second Season is answered as expected | 3 flags, 3 arm slots, ~20 lines. **Keep** the searched branch: the USER asked for it |
| `MTG_EDF_BLINK_CREDIT` | 59715-59747 | "MEASURED AND NOT ADOPTED", 7.225 against 7.205 | ~32 lines with comment; fix the mention at 68629 |
| `MTG_POD_VICTIM_TOP` | 63058-63067 and its test below | top1 worse (2 better / 6 worse), top2 barely faster (`analysis-Melira Pod.md:1809-1814`) | ~15 lines. The doc calls it "still the user-reserved provider heuristic", so tell the USER first |
| `MTG_LEGACY_MANA_BOUND` | 68110, 68864-68865; comments 77491, 108176 | "restores the old unsound bound" (`plan-odometer-factorization.md:133`) | ~4 lines |
| `MTG_FADE_K_FLOOR` | 61462-61464 | swept 12/6/2; 2 is faster and better. No other mention in the tree | make it a constant |
| `MTG_XWASTE_EARLY` and `_VERIFY` | 70081-70097; 105513, 107249, 108167 | 10,000 held-out games identical, 0 violations (`analysis-hydras.md:1622`) | flag, verify counters, ~25 lines |

- **Play** byte-identical at defaults. **Risk** low; when removing arm slots, delete the enum entry and the name entry together. **Effort** S-M.
- **Second batch, not verified far enough to call dead:** `MTG_NO_ACTIVATION_FAMILY_GROUPS` (66677 and 66787), `MTG_NO_RITUAL_EARLY_DROP` (71595),
  `MTG_SUBRED_BAIL`, `MTG_GATE_SUBRED`, `MTG_AURA_SWAP_CHAIN`, `MTG_SAC_OUTLET_POOL_GROUP`. Their OFF sides look like old behaviour.
- **Not deletable.** `MTG_RITUAL_SEQ_CREDIT`: mode 2 for Hinata only is recorded as a USER call (comment above 68210).

### TurnSolver_cpp_5-4. "Add the floating mana unless the flag already did" is written 20 times for a flag nobody turns off -- refactor, high
- **Evidence.** COUNTED: `if (!FloatLeftoverManaEnabled()) { X.AddPool(state.floating_mana); }` at 20 lines between 59325 and 64735
  (59325, 59936, 59952, 59987, 60008, 60279, 60397, 60462, 60528, 60583, 60627, 60686, 60789, 61125, 61355, 61804, 62018, 63148, 64605, 64735),
  plus a ternary at 59566. `FloatLeftoverManaEnabled` appears 132 times in `src` and `test/unit`.
  Its only switch, `MTG_NO_FLOAT_LEFTOVER`, is default off and is set by no test, script or tool (grep).
- Four sites never add the float when the flag is set: 59399 (reveal-top), 61675 (pump), 62481 and 62698 (sacrifice bursts).
  So the OFF arm is already inconsistent.
- **Change.** Retire the flag: `turn_pool()` always holds the float. Each site shrinks to a plain copy, or to no copy where only `Total()` is read.
- One caution: `docs/design/shrines/firstmain.md:109` relies on the flag's behaviour in its combat-boundary description. Read it first.
- **Size** about 21 lines here, about 130 references overall. **Play** byte-identical at the default. **Risk** low. **Effort** M (many files).

### TurnSolver_cpp_5-5. Split `CollectActions` by its own natural blocks -- refactor, high
The first review names the function's size and proposes moving it to its own file. This adds the inner cuts.
- **The blocks are independent.** From 58553 to 59261 each is a self-contained `{ for (p : battlefield) ... }` using only `state`, `ap`, `actions`,
  `haste()`, `turn_pool()` and `is_pre_combat`. Four families are already extracted and show the target shape:
  `EmitStealVariants`, `EmitTransformAction`, `EmitFaceUpActions`, `EmitSacNamedVariants`.
- **Proposed.** A small `CollectCtx` with those members, then:
  1. `EmitGraveyardAbilities` 58553-58794
  2. `EmitAttachAndPut` 58796-59011
  3. `EmitAuraSwap` 59013-59113
  4. `EmitJitteModes` 59116-59226
  5. `EmitUntappers` 59262-59385
  6. `EmitBlink` 59547-59752
  7. `EmitModeAbilities` 59754-60226
  8. `EmitSpore` 60961-61277
  9. `EmitFade` 61427-61667
  10. `EmitPumps` 61668-61896
  11. `EmitSacOutlets` 62058-63021
  12. `EmitPod` 63022-63155
  13. a `PostPasses` list for 63786-66642
- **Keep the call order exactly**: action order is a tie-break. Move text only, one block per commit.
- **It also removes a trap.** Inside the per-permanent loop, `if (src.tapped) { continue; }` (59430) leaves the whole permanent, not just the Lodge block,
  so every later ability of that card is skipped. Today only Wirewood Lodge has `untap_creature_cost` and it has no other ability
  (COUNTED), so nothing is lost. In a function it would be a harmless `return`.
- **Size** moves about 5,000 lines. **Play** byte-identical. **Risk** low per step; merge conflicts are the real cost. **Effort** L, in S steps.

### TurnSolver_cpp_5-6. The lethal sacrifice burst's drain sizing is OFF with no recorded verdict -- bug / decision, medium
- **Evidence.** `MTG_SAC_DRAIN_LETHAL` is read default-off at 26021, 62680 (used at 62759 and 62808). The comment above 62757 quotes the USER (2026-09-25)
  asking for exactly this line: sacrifice all Saprolings with Slimefoot out, in the first main.
  `HeuristicArm.h:245` says only "Adds an action, so it moves GT (default OFF)". COUNTED: no mention in `docs`, `test`, `scripts` or `.claude`.
- The comment says the burst is emitted only when it wins. That is a sound addition, not a narrowing, and moving ground truth is not a reason to hold it.
- **Change.** Measure it on Fungus and Goblins (Pashalik Mons), then adopt and delete the flag, or tell the USER why not. Do not delete it as dead.
- **Play** may move. **Effort** S code, M with the A/B.

### TurnSolver_cpp_5-7. `EnumeratePlanPositions` is two algorithms in one body -- refactor, medium
- **Evidence (READ).** 71127-71287 is a complete flat walk that returns; 71290-71560 is the split walk. Repeated inside:
  - the carry step at 71167-71174, 71270-71277, 71406-71411 and 71482-71487 (the first two are identical apart from the start digit);
  - the build of `sel` at 71226-71230 and 71536-71540;
  - the rejection test at 71196-71200 and 71348-71353.
- **Change.** `WalkFlat` and `WalkSplit` over one context struct (the function takes 19 parameters), with `AdvanceDigits(choice, sizes, from, mask*)`
  and `BuildSelection`. The verify branches (gate cut, dependency skip, fold) then sit in one place each.
- **Size** touches about 600 lines, removes about 60. **Play** byte-identical. **Risk** hot path: keep it templated and compare instruction counts.
  **Effort** M. `OdoFlatCutAuditForTest` (70844) has its own copy of the walk; point it at `AdvanceDigits` too.

### TurnSolver_cpp_5-8. The payoff stage keeps the digits of lines it drops -- inefficiency, medium
- **Evidence (READ).** In stage B each line appends its digits to `pdig` (71443). The fold skip undoes that (71459, `pdig.resize`).
  The two "no mana line can fund this" skips at 71468 and 71476 `continue` without it. Their digits stay until the call ends.
- **Effect (INFERRED).** Output is right, because lines store their own offset. The vector grows by one int per payoff group per skipped line,
  up to 1,000,000 lines (the 71112 bound), and that skip exists because such lines are common.
- **Change.** Test the cost before pushing digits, or resize on both skips. While there, reuse storage: the split path constructs over a dozen vectors
  per call (`mg pg mi pi stride mlines plines mdig pdig pairs sel choice full`). Check first whether `emit` can re-enter before making any `thread_local`.
- **Size** 2 lines for the fix. **Play** byte-identical. **Risk** none for the fix. **Effort** S.

### TurnSolver_cpp_5-9. About 1,000 lines of diagnostics sit between the hot functions -- refactor, medium
- **Evidence (COUNTED, non-blank non-comment lines).** `shapestats` 69338-69949: 503. Collapse census 70216-70422: 155. `gefcensus` 70098-70215: 109.
  `enumstats` 69952-70080: 87. `considerstats` 67031-67131: 86. Duplicate-sacrifice verifier 70523-70598: 40. `ProbeSeqReject` 68539-68599: 31.
- They are used: `MTG_BRANCH_SHAPE` is named in 16 docs and `MTG_ENUM_STATS` in 19. So move them, do not delete them.
- **Change.** `src/ai/SearchDiagnostics.{h,cpp}`: keep inline only the `Enabled()` tests and counters. `MeasureManaSideCollapse` (called at 77544 and 108857)
  takes a `std::function` and can leave whole.
- One candidate for deletion: `MTG_GEF_WALKLOG` (70148-70169, call at 106818). `analysis-hydras.md:1648` records its question as "measured, NOT built".
- **Play** byte-identical. **Risk** low. **Effort** M. This is a colder first cut of the file than any engine seam.

### TurnSolver_cpp_5-10. Cost scaling is hand-written five times, two ways -- refactor / bug guard, medium
- **Evidence (COUNTED).** `c.generic *= k; c.white *= k; ...` at 59416, 61741, 61764, 61820 and 62842. Only 61741 and 61764 also copy the hybrid pips
  (61743-61748 and 61769-61774, the same six lines). The sum of two costs is spelled out by field at 59537-59539, although `AddManaCost` exists
  and is used at 59105.
- A helper already exists for flat pips only: `ScaleFlatManaCost` (`SpellEffects.h:56918`). `SumManaCostInto` (51128) and `AddManaCost` are the same
  seven-field sum under two names.
- **Today** no card is wrong: no `sac_creature_cost` is hybrid, and 61820 is guarded by `hybrid_count == 0`. 59416 and 62842 have no guard,
  so a hybrid reveal-top or sacrifice cost would be under-charged.
- **Change.** One `ScaledManaCost(cost, k)` that handles hybrid pips, used at all five; `AddManaCost` at 59537. The comment at 61688 says a cost holds
  "at most 4" hybrid pips while the code beside it uses 6: fix it.
- **Size** removes about 30 lines. **Play** byte-identical. **Risk** low. Note that `AddManaCost` (`ManaPayment.cpp:10169`) sums only the seven plain fields and drops hybrid pips,
  so it is not a base for the scaling helper; the swap chain at 59105-59106 and the rest of its callers share that gap. **Effort** S.

### TurnSolver_cpp_5-11. Nine battlefield passes look up every permanent to find abilities the deck may not have -- inefficiency, medium
- **Evidence (READ).** Separate loops at 58557, 58674, 58756, 58803, 58832, 58988, 59022, 59134 and 59279 each walk the battlefield, look up the
  definition and test one or two parameters, before the main loop at 59386 does it again. COUNTED in the region: 89 loops over permanents and
  99 `LookupCached` calls. `LookupCached` is described in `CardDatabase.h:6745` as the hottest call in the search.
- Neighbouring blocks show the remedy: `deck_has_tap_steal`, `deck_has_transform`, `deck_has_morph`, `deck_has_tap_ping`.
- **Change.** One `deck_has_board_ability` mask with a bit per block, tested before each loop. Do not merge the loops: that would reorder actions.
- **Play** byte-identical if the bits cover every way a card can arrive (tokens, copies, wishes, Garth). That coverage is the **risk**.
  **Effort** M. Measure one deck first; the saving is not known.

### TurnSolver_cpp_5-12. "Decision space" is a formula repeated 35 times -- style, medium
- **Evidence (COUNTED).** `g_search_candidate_enum || g_condemn_root_turn < 0` appears on 35 lines of the file, 23 in this region. Two sites give it a local name
  (63999 `decision_space`, 66350 `hv_decision_space`, which also adds "not human"). No shared helper exists (grep for `DecisionSpace` in `src`).
- **Why it matters.** Whether a variant is offered to the greedy walk, the search and the executor alike is the lockstep rule. A site that drops half
  the test is hard to spot.
- **Change.** `static inline bool InDecisionSpace()` and, where meant, `InAutonomousDecisionSpace()`. Mechanical.
- **Play** byte-identical. **Effort** S.

### TurnSolver_cpp_5-13. A shared grouping function tests a deck and cards by name -- style, medium
- **Evidence (READ).** `PlanGroupKey` at 66817-66831 asks whether the provider's name equals "JumboCactuar", then compares card names with "Lightning Greaves",
  "Arbor Elf" and "Voyaging Satyr", and builds a `std::string` to do so. It is the only name comparison of this kind in the region (COUNTED).
- **Change.** A provider hook, `EquipHostFamily(state, action)`, returning 0 by default; the three names move into Jumbo Cactuar's provider.
- Also here: family keys are bare numbers (-5000000, -6000000 used for both cycle seeds and Cemetery Reaper, -7000001, -8000000, -9000000, -10000000).
  Name the ranges in one enum so the next one cannot overlap.
- **Play** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_5-14. Repeated emission boilerplate -- refactor, low
- **Evidence (COUNTED, comments excluded).** `Action a;` 72 times, `a.hand_index = -1` 70, `a.is_noncreature = true` 69, `actions.push_back` 128.
- **Change.** `MakeAbility(kind, source, cost, eval)` returning an `Action` with those fields set. A forgotten `hand_index = -1` then stops being possible.
  Best done inside finding 5, block by block. **Size** removes about 300 lines. **Play** byte-identical. **Effort** M.

### TurnSolver_cpp_5-15. Outdated or inconsistent text and flag reads -- docs, low
- 68942-68955 opens with the "default-OFF era" of `MTG_SEL_MANA_GATE` and then says it is ON. Two docs still say "default off"
  (`scaling-source-widening.md:270`, `color-aware-subset-mana-gate.md:14`). Cut the history; correct the docs.
- 68966-68971 reads `MTG_SEL_MANA_GATE` and `MTG_MANA_PRUNE` with `getenv` and a string compare; 68779 reads the second through `EnvOn`.
  The coding rule is `EnvOn` everywhere.
- `MTG_PLAY_FINISH_PLAN` is read into two separate statics (59690, 63170), `MTG_AURA_SWAP_BRANCH` into two (59021, 119510),
  `MTG_ROLLOUT_AURA_SWAP` into two (72256, 72283, where `MaybePinRolloutAuraSwap` could call `RolloutAuraSwapOn`).
- 64860 reads `MTG_UNPRUNED` directly where the neighbours call `DecisionUnpruned()`.
- **Play** byte-identical. **Effort** S.

### TurnSolver_cpp_5-16. Two silent limits worth an assertion -- bug (latent), low
- 71214 loops `imask < (1u << num_ind)`, and 71368 / 71437 use `1 << ni`. With 32 or more independent actions the shift is undefined and lines would be lost.
  The sibling fold refuses above 31 (70441). I found no such guard in this function and did not trace the callers.
- 66578 caps scry variants at 126 because the pin is an `int8`. The count is 16 for scry 3 and 65 for scry 4, but 326 for scry 5, so a scry-5 card would silently
  lose options. The highest today is 3.
- **Change.** Abort or report when either is exceeded. **Play** byte-identical. **Effort** S.

## Healthy
- The selection gate and flat-walk cut carry their own verifiers and a unit test (`test_odo_flat_gate_cut.cpp`).
- `GreedyPermit` (72200-72246) is in place in this region. The solve memo records why its cap is what it is.
- Lever comments usually carry seeds, sizes and verdicts, which is what made finding 3 checkable.

## Coverage
- **Read closely (code; long comments only by first line):** 58553-59359, 59499-60345, 61668-61830, 63995-64050, 64757-64900, 66330-66360, 66481-66642, 70950-71559.
- **Read in part, around flags and repeated patterns:** 61062-61110, 61440-61466, 62672-62850, 63054-63236, 66672-66831, 68100-68240, 68940-68990, 72020-72040.
- **Outlined or grepped only:** 58151-58540, 59360-59498, 60345-61060, 61110-61440, 61467-61667, 61831-62671, 62851-63053, 63237-63785, 63817-63994,
  64051-64756, 64904-66330, 66832-68099 (including `CapGroupsBySituationalRank`), 68241-68939, 68991-70949, 71560-72687 except the lines cited above.
- The largest unread piece is the post-pass run 64904-66330: about 1,400 lines, 35 string-building lines by grep. Read it next.
