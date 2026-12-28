# TurnSolver.cpp lines 29076-43612: review report

Read-only review of the snapshot. Nothing was built or run. All line numbers are `src/ai/TurnSolver.cpp` unless another file is
named. READ = seen in the code. COUNTED = a grep or a small script over the snapshot. INFERRED = my reasoning, not run.

## What this region is

The region does not hold the turn search itself. It holds about 330 file-level definitions the search calls: subset filters, copy and
host folds, sub-decision axis gates, breakpoint site masks and levers, post-apply folds, and diagnostics. About a third is comment
(4,977 of 14,537 lines are whole-line comments, COUNTED). It mentions 247 distinct `MTG_*` names.

Largest pieces (COUNTED, start line and length): `CollectActivationKeys` 40120 (598), `PutBounceFold` 37495 (359), `PutBackFoldMemo` 38820
(350), `BuildSubsetFilterPre` 31264 (341), `BpCandFingerprint` 36610 (315), `ExactFalseActionDiff` 36929 (267), `BuildEquipHostFold`
30570 (264), `SubsetFilterPre` 30259 (190), `EtbcFold` 42471 (186), `SummitTwinFold` 42723 (185).

**No function here is without a caller.** A word count over comment-stripped `TurnSolver.cpp` found no static function named only once,
and every `TurnSolver::` method defined here has another mention in `src/`, `test/`, `tools/` or `scripts/`. The dead code is
levers whose losing side has been settled, not orphaned functions.

## Findings

### TurnSolver_cpp_3-1. A comparator labelled "diagnostic only" now decides live folds, and it misses 33 Action fields (bug risk)
- **Evidence (READ).** The header at 36926-36929 says `ExactFalseActionDiff` is "DIAGNOSTIC ONLY ... Not used by any live path".
  It has five callers. Two are live: `CollapseGreedyCreatureAuraHosts` (73584, drops all but the first option of a group) and
  `BuildAuraLateBind` (102820, folds a group to one representative). Both treat an empty result as "these casts are identical".
- **COUNTED.** I compared the fields of `struct Action` (TurnSolver.h:102-1102) with the names in the function body (36929-37196).
  Not compared: `cast_from_top cast_card_number free_mana_source_number exile_cast_source_number awaken madness_mv player_target
  attach_equip_hand attach_equip_hand_ord cont_pins seed_pay_split remand_by remand_slot remand_chain_by pitch_slot haste_rider_hand
  cond_artifact_haste_power adds_durable_artifact`, nine `ripple_*` fields, `def`, and five `rec_*` fields.
- **Effect.** Two casts that differ only in one of these read as the same and one is dropped. Both callers also require the same
  `hand_index`, an Aura and an inert host, so a present-day failure is unlikely. I found no concrete failing case. The danger is the
  next field: whoever adds it reads "diagnostic" and skips this function.
- **Change.** `Action` has a defaulted `operator==` (TurnSolver.h:1101), which covers every field by construction. Both callers already build a
  copy `bn` with `enchant_target` equalised, so replace `ExactFalseActionDiff(a0, bn).empty()` with `a0 == bn`. Keep the text version for
  the census only, and correct its header.
- **Size** 2 lines. **Play:** can move only if a hidden difference exists today; expected identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_3-2. Two filter flags are stuck ON because a positional list slipped (inefficiency, real defect)
- **Evidence (READ and COUNTED).** `BuildSubsetFilterPre` clears `SubsetFilterPre` with a positional list of 18 `false` values (31284-31285),
  then clears later flags by name (31286-31294). Every flag defaults to `true`. In declaration order the struct's flags are 1-15
  `lifegain_removal` to `trick_target`, 16 `fixed_burn_target`, 17 `anvil_imprint`, 18 `aura_target`, 19 `vial`, 20 `mint`, 21 `surge`. The list
  therefore ends at `aura_target`. `fixed_burn_target` and `anvil_imprint` are cleared twice, and **`vial` and `mint` are never cleared**: the
  only assignments to them in the file set them `true` (31305, 31380).
- **Effect.** The per-charge Vial check (`pre.vial`, 105482) and the mint-credit block (`pre.mint`, 75583 and 105669) run for every subset in
  every deck, although their comments say the flags skip them when no such candidate exists. The builder's comment (31281-31283) says a
  forgotten field "costs speed, never correctness", so play is not affected. The cost is unmeasured.
- **Likely cause (INFERRED).** Two flags were inserted mid-struct after the list was written.
- **Change.** Default all flags to `false`, and set them `true` in one `ArmAll()` used by the instrumented path (31267-31279). Minimal
  fix: add `p.vial = false; p.mint = false;`. **Size** 2 lines, or about 40 for the full form.
- **Play:** expected byte-identical, since both blocks do nothing without a candidate; check digests. **Risk** low. **Effort** S.

### TurnSolver_cpp_3-3. At least eight hand-written lists of Plan or Action fields, all different (safety, structure)
- **Evidence (COUNTED with the same script).** `struct Plan` has about 124 data fields and `struct Action` about 125. Fields absent from:

  | List | Lines | Plan fields absent | Action fields absent |
  |---|---|---|---|
  | `IsApplyEmptyPlan` | 37234 | 36 | n/a |
  | `PlanIsAxisVariantExceptOrder` | 37302 | 67 | n/a |
  | `BpCandFingerprint` | 36610 | 41 | 68 |
  | `ExactFalseActionDiff` | 36929 | n/a | 33 |
  | `vampaxis::PlanH` / `ActH` | 38353 / 38301 | 55 | 103 |
  | `PbVerifyFieldDiff` | 128164 | 23 | n/a |
  | `PbPlanMemberDiff` | 132317 | 3 | n/a |
  | `PlanDomCensus` | 127880 | 21 | n/a |

  Many absences are correct (labels, ordering metadata). Nothing in the code says which are deliberate.
- **History (READ).** The comments record repeated holes: `devour_count` was "the third hole found at this site" (36642);
  `dig_choice` "was missing" from `IsApplyEmptyPlan` (37274) and "missing from the 9d widening" (37358).
- **A wrong hash could matter.** `BpCandFingerprint` omits `kicked`, `kick_count`, `evoke`, `emerge`, `adventure`, `bestow`,
  `replicate_count`, `remand_by`, `pitch_name` and `player_target`. It keys `BpLenKey` (114823), the cross-node length memo behind
  `MTG_BP_NSKIP_GLOBAL`. That lever defaults to 0, so nothing is lost today. Turned on, a kicked and an unkicked cast could share a
  length and a real continuation could be skipped at any budget.
- **I checked one suspicious absence and it is safe:** `soulbond_decline` is not in `IsApplyEmptyPlan`, but twins are built only for
  plans that cast a creature (127203), so such a plan is never empty.
- **Change.** One X-macro or `ForEachField(visitor)` beside each struct, with a class per field (apply-read / label / ordering /
  diagnostic). Generate the empty test, the diffs and the fingerprint from it. Start with the two diffs and `ExactFalseActionDiff`.
  Equality itself is already safe: both structs use a defaulted `operator==` (TurnSolver.h:1101, 2568).
- This extends the first review's search item 2 (state keys) to the plan and action lists, which it did not cover.
- **Size** removes about 700 lines over time. **Play:** diffs byte-identical; the fingerprint feeds only the default-off memo and
  diagnostics. **Risk** low for diffs, medium for `IsApplyEmptyPlan`. **Effort** M.

### TurnSolver_cpp_3-4. Settled levers whose losing side can be deleted (dead code)
Each is read only here and set by no file under `decks/` (COUNTED: grep of `(MTG_)?NAME` over `src test scripts tools docs decks`).

| Lever | Where | Recorded verdict | Notes |
|---|---|---|---|
| `MTG_FREE_CAST_WATCHER_CARVE` | 33907-33923 | "kept only as the A/B control"; fails on cost (`kittyv2-win-turn-repair-2026-10-03.md`:194) | `HoldsEquipmentDrawWatcher` becomes always false; callers 34050, 77385, 104766 |
| `MTG_FREE_CAST_HOLD_LINE` | 33925-33943 | "DECLINED", digest unmoved (same doc:195); the code still says "measuring" | callers 77297, 78091, 104683, 108832 |
| `MTG_EQUIP_POWER_FIRST` | 33630-33650 | "DELIBERATELY NOT ADOPTED", lossy at every budget | one caller, 56620 |
| `MTG_EQUIP_DRAW_BP_DEFER` | 40957-40991 | "MEASURED AND REFUTED (2026-08-20)" | 35 lines, mostly comment |
| `MTG_M2_KEY_COARSE` | 36098-36119 | closed the same day: mode 1 refuted, mode 2 merges nothing (`kitty-interior-m2-tail.md`:4) | also `BuildM2CoarseKey`; callers 135902, 163789, 163830 |
| `MTG_BP_PARTITION_CANTRIP` | 36241-36285 | superseded by the node; "+15% work" (`bp-node-partition.md`:48) | callers 44198, 92182, 98442; two unit tests name it |
| `MTG_BP_NODE_D56`, `_KEEPWAVE`, `_KEEPWAVE3` | 36323-36409 | D56 "much WORSE ... not a remedy in this form"; the other two exist to explain D56 and the stand-down | site set becomes the constant bit 3; three scripts name D56 |
| `MTG_BP_NEST_FANOUT` | 41054-41088 | its own comment: "the extra variants are inert" | multi-deviation plans now exist (`Plan::bp_pre`), see finding 7; callers 114072, 114075 |
| `MTG_SAC_COLOR_CAP` | 43150-43162 | "temporary sizing instrument ... should be deleted" (`lump-mana-sources-as-payment-sources.md`:445); result recorded at :579 | it also reads the environment on every call (finding 8) |
| `MTG_PONDER_PARTIAL` | 35500-35514, 35527-35546 | no doc records an adoption; it would skip Ponder variants by a wants test, i.e. a narrowing | its only use is 120416; `PonderSetIsMixed` goes with it |
| `MTG_CANTRIP_FIRST` | 43484, 43486 | no doc names it | the `=0` partner `MTG_NO_CANTRIP_FIRST` can stay as the hatch |

- **Size** about 350-450 lines here plus the call sites and `HeuristicArm.h` slots (not counted exactly). **Play:** byte-identical at defaults.
  **Risk** low; delete one lever per commit and check digests. **Effort** M in total, S each.
- This gives specific lines for the first review's general advice to retire settled levers (providers 5).

### TurnSolver_cpp_3-5. Default-off levers that must NOT be deleted yet
Listed so a cleanup does not sweep them up.
- `MTG_METALCRAFT_EQUIP_HOIST` (33587), with `MTG_METALCRAFT_HOIST_EXACT` (33993), which only acts under it: `free-equip-dominance-collapse.md`
  calls it "A USER decision".
- `MTG_EQUIP_DS_SWING_FIRST` (32263): a proposed amendment to a USER rule (`kitty-one-host-rootcause.md` section 7).
- `MTG_ZERO_POWER_EQUIP_FREE_ONLY` (33605): implements a USER ruling of 2026-10-01 but measured refuted: one game a turn later, still so at
  16x budget (`free-equip-dominance-collapse.md` 7b). Tell the USER, then delete. Keep `PowerDeltaCanPriceEquip` (33732), which
  the adopted dominance fold shares.
- `MTG_BP_DERIVE_METER` (41146): "the USER's decision". `MTG_PB_STRAND_FOLD` (38751): not exact, listed for the USER as Cyclone Q54.
- `MTG_BP_DEV_SEQ_DROP` / `_DEFERRED` / `_ALL` (41318-41338): Blood Sun arms. The first two recover named lost lines.
- `MTG_BP_W0_FSW`, `MTG_BP_NOBP_SITE9`, `MTG_BP_W0_CHAIN_COLLAPSE` (41769-41855): still open in `per-decision-work-census.md`. The chain
  collapse is described there as sound and verified; under the USER's collapse rule it is a candidate to turn ON, not to delete.
- `MTG_SCRY_SEARCH_TRIGGERED` (35282): off because it bought nothing on Snow, but it gates a searched choice. Weigh it against the
  rule that a missing searched capability must not sit behind a default-off flag.

### TurnSolver_cpp_3-6. Comments state the wrong defaults for the breakpoint levers (docs)
READ, comment against code:

| Comment | Says | Code |
|---|---|---|
| 36175, 36191 | "default all but bit 3", "DEFAULT 0x37 = every class EXCEPT bit 3" | 39629 returns `0xF7`; 39648 then ORs in `0x08`, `0x100`, `0x200` |
| 36191-36213 | plain-cantrip continuations are "unreachable at any budget", an "ADMITTED QUALITY PRUNE" | the class is open: `MTG_BP_SITE3` and `MTG_BP_NODE` both default ON (36237, 36319) |
| 36221 | `MTG_BP_SITE3` "Default OFF" | default ON, 36237 |
| 36287 | `MTG_BP_NODE` "default OFF" | default ON, 36319 |
| 39646 | site 10 "Off by default" | default ON (`BpPutInHandEnabled`, EngineFlags.h:2698) |
| 33941 | hold line "measuring" | declined (finding 4) |
| 42943-42956 | names `MTG_NO_LOTUS_PREFIX` as a gate | no code reads that name (COUNTED); the flag is `MTG_LOTUS_PREFIX`, default OFF |

- `MTG_BP_NO_GREEDY_CONT` is cited three times in the region as a live lever, and no code reads it either (COUNTED).
- The long `BpSiteMask` comment (36175-36220) also sits 3,400 lines above the function it describes (39624).
- **Change.** Rewrite the block beside `BpSiteMask` as a ten-row table (site, card class, default, hatch) and delete the history.
- **Size** about 120 comment lines removed. **Play:** none. **Effort** S. Valuable because an agent reading this today would conclude that
  the engine cannot find lines it does find.

### TurnSolver_cpp_3-7. The "one deviation" note describes a limit that has since been lifted (docs)
- **Evidence (READ).** 41034-41077 says a turn needing the right call at several breakpoints cannot be expressed, and that a real fix
  needs a sequence of deviations in `Plan`. 41280-41297 describes that fix: `MTG_BP_DEV_SEQ`, default ON (41313), stored in `Plan::bp_pre`.
  Its default scope is limited (41299-41310), so the first note is partly right, but it does not mention the second.
- **Change.** Replace the first note with two lines pointing at `BpDevSeqOn` and its scope. Delete `MTG_BP_NEST_FANOUT` with it.
- **Size** about 45 lines. **Play:** none. **Effort** S.

### TurnSolver_cpp_3-8. Environment read on every call in `ChosenFloatColorCandidates` (inefficiency)
- **Evidence (READ).** 43161 is `const int cap = EnvInt("MTG_SAC_COLOR_CAP", 0);` without `static`. The neighbouring readers in the region use
  a static. Each call is a linear search of the environment.
- **Change.** Delete the lever (finding 4) or make it `static const`. **Size** 2 lines. **Play:** none. **Effort** S. The saving is unmeasured and
  probably small; it depends on how often a deck with chosen-colour sources enumerates.

### TurnSolver_cpp_3-9. One-off census code in the hot file (dead code)
- **Evidence (COUNTED).** Diagnostic namespaces, default off, printing at exit: `vampaxis` 38240-38586 (347 lines, `MTG_VAMP_AXIS_CENSUS`),
  `nodekind` 38046-38239 (194), `cantripattr` 37913-38045 (133), `sacpoolprobe` 43030-43078 (49), the condemn, sac-fan and prep-replay probes
  34937-35090 (about 154), `bpcands` 37205-37226 (22). The region has 70 `fprintf(stderr` calls.
- `vampaxis` answered one deck's cost question of 2026-10-21 and its result is in `vampires-decision-census.md`. Its two hash functions
  are also the least complete field lists in finding 3, so reusing it on another deck would mislead.
- `sacpoolprobe`'s question is written up in `sac-pool-colour-gate.md`.
- **Change.** Delete `vampaxis` (six call sites, 147335-160969) and `sacpoolprobe` (62395-62429). Move the general ones (`nodekind`, `cantripattr`) to
  their own header. **Size** about 400 lines deleted, 330 moved. **Play:** none. **Risk** low. **Effort** S for the deletions.

### TurnSolver_cpp_3-10. Four copies of one odometer scan (refactor)
- **Evidence (READ).** "Digits of a class must not increase" is written at 33444-33457, 33459-33475, 33486-33493 and 33567-33582. They differ
  only in skipping prefix classes and in returning the jump. `FungibleEquipCopyViolated` (33477) is `FungibleEquipCopyAdvance` (33550)
  without its outputs; the comment at 33547 says it is the "same scan and the same verdict".
- **Change.** One `ScanNonIncreasing(fc, choice, skip_prefix, int* digit, int* value)`; the `Violated` form calls `Advance` and ignores the jump.
  With `prefix_mask == 0` the skip test is always false, so one body serves both.
- **Size** removes about 50 lines. **Play:** byte-identical. **Risk** low, but it is an inner loop, so check instruction counts. **Effort** S.

### TurnSolver_cpp_3-11. Card names inside the engine: the Surgical land list, twice (style)
- **Evidence (READ).** `BuildSurgicalSourcePre` compares names at 30006-30009 and again at 30023-30026. The second list is the first without Tasha's
  Hideous Laughter. Both build a `std::string` copy first. Swapping one mana base land in the deck silently weakens the prune.
- The failure is safe: an unlisted card counts as a possible source, so only work is lost.
- **Change.** One helper over `CardDefinition`: a land with no mill, discard, sacrifice or landfall parameter cannot fill the opponent's
  graveyard. If that is hard to state from parameters, one shared list. **Size** about 15 lines. **Play:** identical for the current list if the
  helper agrees on those eight lands; it can prune more on others. **Risk** low-medium. **Effort** S.
- Similar: the companion test `m_number == 300000 && m_name == "Kaheera, the Orphanguard"` at 40763 and 40887 repeats `src/core/Companion.h`:28-40.
  Add one `IsCompanionCard(const Card&)` and a named constant there.

### TurnSolver_cpp_3-12. Every fold repeats the same scaffold (refactor)
- **Evidence (READ for the bounce, put-bounce and lever readers; names COUNTED for the rest).** `BounceFoldMemo` 37396, `PutBounceFold`
  37495, `PutBackFoldMemo` 38820, `DigFoldMemo` 39268, `NodePutBackFold` 39327, `LandTwinSet` 42301, `EtbcFold` 42471 and `SummitTwinFold`
  42723 each bring some of: an `On()` reader, a verify reader, atomic counters and an exit printer. There are 11 separate verify readers in the
  region (34276 to 42716), spelled `Verify()`, `VerifyOn()`, `XVerifyOn()` and `XVerify()`.
- **Change.** A small `FoldStats{name, folded, checked, mismatched}` that registers itself and prints once, plus one naming rule. Do not merge the
  fold logic: the proofs differ. **Size** perhaps 150 lines (INFERRED). **Play:** none. **Effort** M.

### TurnSolver_cpp_3-13. Axis pins missing from the "axis variant" test (inefficiency, needs a check first)
- **Evidence (COUNTED).** `PlanIsAxisVariantExceptOrder` (37302) is meant to name every pinned-choice variant so that an inert one is skipped after its
  apply. It does not mention `fling_victim_choice`, `tectonic_mode_choice`, `tectonic_keep_choice`, `echo_choice`, `doth_put_choice`,
  `vial_charge_choice`, `saga_target_choice`, `saga_ch1_choice`, `bruna_gather_choice`, `combat_aura_swap_choice`,
  `attack_attach_choice`, `fb_hold_choice`, `sac_pins`, `rad_mode`.
- **Effect (INFERRED).** An inert variant on one of these pays a rollout instead of one apply. The axis builders that skip variants through the same
  test (124216, 124375, 124512) also treat these plans as bases and fan them again.
- Some may be deliberate: 124634 and 125594 add `sac_pins` and `rad_mode` by hand, and combat pins may never share a post-apply state.
- **Change.** Classify each and write the reason beside it; add the ones that are plain omissions. **Size** under 20 lines. **Play:** may move under a
  budget; treat it as a play change. **Risk** medium, because the test also controls which plans later axes may extend. **Effort** M.

### TurnSolver_cpp_3-14. Splitting the long functions (refactor)
- `BpCandFingerprint` (36610-36924) goes away with finding 3, and so does `ExactFalseActionDiff`, about 90 near-identical `if` blocks.
- `BuildSubsetFilterPre` (31264-31604): the candidate loop (31297-31385), the reconfigure scan (31398-31413) and the pin and group set-up after
  31420 are separate jobs. The Vampires condition at 31352-31370 is one expression over 15 lines; name it `NeedsVampOutletCheck(a)`.
- `CollectActivationKeys` (40120-40717) is the longest. I read only its flag reads and callers, so I name no seams.
- **Play:** byte-identical. **Risk** low; `BuildSubsetFilterPre` runs once per enumeration, so check instruction counts. **Effort** S-M.

### TurnSolver_cpp_3-15. Small items
1. `NivHoistCtx::acts` (43522) is set at 43595 and never read (COUNTED). Delete the field and the assignment.
2. `PonderOrderAxis()` (35525) returns `true` always. Inline it at 120419 and 120422.
3. `MTG_SAC_COLOR_TRACE` is read into four separate statics (43308, 43410, 50150 and 34970's destructor). Use one reader.
4. `s_no_goff_shortcircuit`, `s_no_lethal_cut` and `s_lotus_prefix` (42936-42947) are namespace-scope statics, read before `main`, while
   nearly every other lever is a function-local static. Convert them for consistency.
5. `MTG_LOTUS_PREFIX` (42947) is held "pending a tractability-vs-GT decision". Its only script user is in `scripts/attic/`. Ask for the
   decision or delete it; it touches 74898-74902 and 104532-104534.
6. `getenv` + `atoi` integer readers are hand-written at 35226, 35473, 36076, 36167, 38599, 39628, 40939, 40954 and 41082. `EnvInt` exists. `atoi`
   reads `0x7F` as 0, a trap the comments warn about twice (36232, 39645). One hex-aware `EnvInt` would remove both the copies and the trap.
   Keep the empty-string and clamp behaviour of each.
- **Play:** none. **Effort** S each.

## Healthy areas
- No orphaned functions, no `TODO` or `FIXME` markers, and no provider-name tests.
- Lookups by card name are rare: 7 `Lookup(` calls, three of them in a diagnostic (COUNTED).
- Fold levers consistently use `EnvOn` plus a per-job slot, and most record a date and a measurement.
- `IdlePassMissing` (37289) restores "do nothing" at the search roots, as the project rule requires.

## Coverage
- **Read closely:** 30180-30258, 31264-31430, 33421-34055, 35222-35260, 35360-35530, 36000-36135, 36163-36520, 36585-36720, 36905-36990,
  37196-37500, 38079-38210, 39624-39660, 40930-41180, 41190-41345, 41722-41870, 42927-43000, 43300-43432, 43468-43612. Outside the region: the
  callers at 73545-73592 and 102785-102835, the flag uses at 75583 and 105482, and the length memo at 114780-114870.
- **Read without comments, or in part:** 29950-30060, 30259-30445, 30528-30600, 32236-32330 (start only).
- **Outline, flag reads and counts only:** 29076-29940, 30600-31260, 31430-33420, 34056-35220, 35530-36000, 36720-36905, 37500-38040, 38240-39620,
  39660-40930, 41345-41720, 41870-42925, 43000-43300. This includes the bodies of `CollectActivationKeys`, `PutBounceFold`,
  `PutBackFoldMemo`, `EtbcFold` and `SummitTwinFold`. No correctness review of the folds' proofs was attempted.
- History (`git log`) was not used (one search was started and stopped unfinished); verdicts come from comments and `docs/design`. The field counts come from a throwaway name-matching script, so they
  can be off by one or two and do not prove that an absence is a defect.
