# TurnSolver.cpp 29076-43612, first half of the unread stretches (29076-36000)

Read-only. Nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named.
READ = seen in the code. COUNTED = by a script. INFERRED = reasoning only. Deck facts were read from `decks/` in the `shrines-rb`
worktree (top-level lists only), because the snapshot has no decklists.

**Overall:** no live rules bug and no unreachable function found here. The folds are careful and mostly refuse when unsure. The main weakness
is that the same list ("what makes two things equal", "what touches the library", "who names this card") is written several times and the copies differ.

## Findings

### TurnSolver_cpp_3x-1. One board copy and one mana payment per subset, with no memo (inefficiency)
- **READ.** `SubsetSameTurnFaceUpHardPayable` (29208-29245) runs for every subset holding a face-down-and-up cast. It builds
  `AvailableManaPool` (29234), then copies the whole `GameState` (29241) and runs the real payer (29242). Callers: 75368 and 105443, the
  two subset walks. The board does not change during an enumeration, so the answer depends only on the combined cost.
- **Change.** Build the pool once per enumeration, and keep a small per-enumeration table "combined cost -> payable". Many subsets share a cost.
- **Size** about 20 lines. **Play:** identical. **Risk** low. **Effort** S. Affects only decks whose provider sets
  `SameTurnFaceUpPrefersHardCast` (Morph). The gain is unmeasured.
- **Check in the same edit:** the whole bill is paid with `for_creature=true` even when the subset also holds noncreature spells. With
  creature-only mana that would call an unpayable bill payable and drop the subset. Morph's current list has no such source, so this is latent.

### TurnSolver_cpp_3x-2. The Dig Through Time width calls itself exact with an incomplete test (latent hidden line)
- **READ.** `LookTakeAxisWidth` (35940-35963) uses the exact count of takes from the CURRENT top cards when no other action can change the
  library. If something does change it, the count can be too small and the missing takes are never offered, at any budget.
- Its test (35954-35956) does not mention `etb_dig_count`, `etb_reveal_count`, `etb_tutor_hand_count`, `etb_exile_until_nonland`,
  `land_search_on_resolve`, `cascade_max_mv`, `stages_cards`, `expressive_iteration`, `look_top_target_player_exile_reorder` or Remand. Its neighbour
  `PbCastLibraryBlind` (35804-35820) lists all of these. The land drop is tested only for a fetch target or top play (35946), not for
  `etb_scry` / `etb_surveil`, which `PbLandPlayInert` (35779) does test.
- **Today:** no loss found. The lists with a `dig_look` card are Donate and Cantrips, and neither holds a card with the main missing parameters.
- **Change.** One helper, `TouchesLibraryBeforeResolution(def)`, used by the five hand-written lists: 35557-35561, 35779-35782, 35795-35797,
  35810-35817, 35954-35956. Test the land with the same helper. When unsure, the function already has a safe upper bound.
- **Size** about 30 lines fewer. **Play:** identical for current decks; can only widen later. **Risk** low. **Effort** S-M.

### TurnSolver_cpp_3x-3. The land-host class key omits the chosen colour and other state (latent wrong fold)
- **READ.** `LandHostClassKey` (32785-32814) treats two lands as the same host from name, tapped, eleven hand-listed counters and attached land
  Auras. It feeds the candidate fold (46957, which drops hosts) and the odometer prefix (33172, which rejects positions).
- **Missing:** `chosen_color`, `chosen_subtype_id`, `is_animated` and the temporary effects. The key records the chosen colour of the AURA (32777) but not
  of the land. Two Thran Portals, or two gates such as Sea Gate, set to different colours would be folded as one host although an Aura on each gives
  different joint mana. The header (32727-32735) claims "interchangeable in every modelled respect".
- **Today:** no top-level list holds both a land Aura and a land with a chosen colour or type (COUNTED), so no current game is affected.
- **Change.** Add the land's own `chosen_color` and `chosen_subtype_id` to the key and refuse an animated land. **Size** 3 lines. **Play:** identical now.
  **Risk** low. **Effort** S. A unit test with two Portals of different colours would pin it.

### TurnSolver_cpp_3x-4. Four builders repeat the same class numbering, and their identity lists differ (refactor, safety)
- **READ.** Equipment (32484-32501), Aura (32682-32710), hand copies (32974-33004) and activations (33099-33121) each number classes from a
  signature array and then compact `members`. The hand-copy and activation versions also check group order; the first two do not.
- The "was this card in the main-1 hand" loop is written at 32663-32668 and again at 32944-32949.
- The fields that `ActionFoldSig` leaves out are added by hand three times, each time a different set: 32964-32970 (seven terms), 33094-33095 (two),
  33243-33245 (three). COUNTED: `ActionFoldSig` (26329-26510) also never mentions `cast_from_top`, `awaken`, `haste_rider_hand`,
  `ripple_chain_float` or `madness_mv`, and none of the three adds them. I found no failing case: identical copies normally produce these in the same order.
- **Change.** `NumberClasses(sig, groups, out, check_order)`, `MixM1Side(h, state, number)` and `ActionFoldSigFull(a)`. Decide each remaining field once, there.
- **Size** about 70 lines fewer. **Play:** the first two identical; the full signature can only split a class. **Risk** low. **Effort** M.

### TurnSolver_cpp_3x-5. "Which cards does another action name?" is written four ways (refactor, latent)
- **READ.**

  | Site | Used by | Reads beyond enchant target, sac source and sac victim |
  |---|---|---|
  | 32922-32930 | hand copies | `attach_equip_id`; `chosen_x` for soulbond |
  | 33072-33081 | activations | `attach_equip_id`; `chosen_x` for soulbond and blink |
  | 33175-33185 | land-host prefix | the same as activations |
  | 33367-33373 | creature-Aura hosts | **nothing** |

- The last one drops hosts from the menu (33399). A blink pin (Felidar Guardian) or a Magnetic Theft naming one of the "identical" creatures is not
  seen, so a combination could be dropped. No top-level list holds a creature Aura with either card (COUNTED), so this is latent.
- 33183-33184 can never add anything: the loop at 33179 has already added `enchant_target` for every such action.
- **Change.** One `CollectNamedNumbers(actions, skip_predicate, out)` with the fullest list. **Size** about 25 lines fewer. **Play:** identical for
  current decks. **Risk** low. **Effort** S.

### TurnSolver_cpp_3x-6. Definition lookup idiom repeated 281 times, in two forms (refactor)
- **COUNTED** over the file: `x.def ? x.def : CardDatabase::Instance().Lookup...(x.card_name)` appears 281 times, 27 of them in 29076-36000. 219 use
  `LookupInterned` and 61 use `Lookup` (for example 32606, against 31043 for the same job).
- Some filters instead skip an action whose `def` is null (29087-29088, 29110, 29277), so the file has no single rule for that case.
- **Change.** `inline const CardDefinition* DefOf(const Action&)` beside `Action`, applied by script. **Size** 281 lines touched, none removed.
  **Play:** identical. **Risk** low. **Effort** S. Do it when no other branch is open on this file.

### TurnSolver_cpp_3x-7. Two pairs of near-identical dependency checks, and a repeated scan (refactor, inefficiency)
- **READ.** `EquipPieceDepViolated` exists with a mask (34501-34517) and without (34519-34548); `EquipPieceDepAdvance` likewise (34626-34648, 34652-34684).
  `Violated` is the same verdict as `Advance` without the jump digit. Because `MTG_EQUIP_DEP_SKIP` is on by default (34586), `Violated` runs
  only with that switch off or in verify mode.
- **Change.** Keep the two `Advance` forms and make `Violated` call them. In verify mode this removes an independent check of the verdict, so
  leave one brute-force version if `dep_miss` is still wanted. **Size** about 30 lines fewer.
- `cast_groups_of` (34406-34423) scans every group and candidate, with a `TutoredUntapperHostId` call, once per missing piece of every Equip option.
  Many options name the same number. Keep a small number-to-mask table for the build. **Size** 6 lines.
- **Play:** identical. **Risk** low. **Effort** S. Gain unmeasured; the scan runs once per enumeration in equipment decks.

### TurnSolver_cpp_3x-8. `SubsetHasStrandedAttachSpell` holds one rule set twice (refactor)
- **READ.** 29609-29741, 133 lines under a 48-line header. The hand-piece loop (29669-29695) and the battlefield loop (29702-29733) test the same clauses
  (b), (c) and (d). The `c_attaches` expression is identical at 29686-29688 and 29713-29715. They differ in how a piece is identified, and
  in clause (f).
- **Change.** Move `c_attaches` into a helper first (no risk). Then split into `HandPieceRedundant` and `BoardPieceRedundant`, each returning the
  guard to use. **Size** about 15 lines fewer. **Play:** identical. **Risk** low. **Effort** S. `test_equip_host_fold.cpp` covers a neighbouring fold.

### TurnSolver_cpp_3x-9. A play preference sits in the engine (style, project rule)
- **READ.** `FillScaledXTrick` (31849-31875) never lets mana creatures pay for X. That is a judgement ("X never spends a dork"), and the provider already
  has its own, finer rule for the same card (`MirrorwingProvider::XCandidates`, DecisionProviders.cpp:43879-43932), which trades a dork's attack
  against the pump. The engine also counts one mana per creature whatever it makes (31864).
- The missing middle values of X are **not** a defect: the provider comment records the USER's approval.
- **Change.** Move the withheld amount behind a provider method. Only Luxurious Libation uses the function, and no top-level list holds it now.
- **Size** about 15 lines. **Play:** identical if moved unchanged. **Risk** low. **Effort** S. Low priority.

### TurnSolver_cpp_3x-10. Comments above the wrong function, or naming deleted ones (docs)
| Lines | Problem |
|---|---|
| 29331-29334 | Describes the fixed-burn filter (29370), but stands above the Anvil filter |
| 32181-32230 | Explains `BuildFungibleEquipClasses` (32395), but stands above the unsick-host lever (32236) |
| 33007-33018 | Explains `AppendLandAuraHostPrefix` (33125), but runs straight into the activation-class comment |
| 32342-32343 | Counter note splits the `FungibleEquipClasses` comment (32324-32341) from its struct (32349) |
| 31884, 32094, 32169 | Name `GroupChoiceOverSplices`, `SpliceCollapseViolated`, `GroupChoiceNonPrefixAccel`; none is a function now |
| 31483 | "NOT one of these seven": the code above sets eleven bits |
| 32423-32425 | "Keep it exhaustive": the list has no `lore_counters` or `ice_counters` (32420-32427) |

- **Play:** none. **Effort** S. Move the blocks when the file is next edited, because a comment-only change still makes others rebuild.

### TurnSolver_cpp_3x-11. Small items
1. `SubsetHasNonCanonicalEquipHost` (30840): `cands` is unused (30843); drop the parameter. At 30853 a 17th touched class is silently ignored, while the
   other two limits (30856, 30861) correctly stop folding. Return `false` there too.
2. `BuildAuraShroudSrc` (31024-31033) and `BuildSubsetFilterPre` (31508-31525) collect the same shroud sources one after the other. Collect once.
3. `BuildSurgicalSourcePre` runs twice per enumeration (30072, then 74682 or 104195). The second run is needed only if the first dropped a candidate.
4. `DupMBuild` (31180-31194) and the counting loop (31444-31463) write the same clause tests twice. One `DupClauseBitsOf(a)` serves both.
5. "Find my permanent by number" has a helper (29483), but COUNTED 47 loops of that shape remain in the file, including 32414, 33066 and 34395.
6. `SpellCastsOf` (31650) does not count `Action::library_casts` (Panglacial Wurm cast during a search). It matters only with a cast limit such as
   Irencrag Feat. INFERRED; I did not check how the apply counts it.
- **Play:** items 1-5 identical. **Effort** S each.

## Known patterns, new sites
- Repeated `static const bool env = EnvOn(...)` readers without a per-job slot: 32598 (`MTG_LAND_AURA_COPY_FOLD`), 34077, 34088, 34121, 35551.
- Exit printers of the same shape: `castcap` 31694, `aurafold` 32536, `handcopyfold` 32864, `twostagefold` 34268, `depskip` 34589, `pbexact` 35690.
- `LivePlaybackPlan` (34817-34822) copies every `ContPins` field by hand: another list to keep in step with the struct.

## Healthy areas
- The Surgical odometer cut (30119-30180), splice index (31893-32092), accelerant prefix, and cast-cap replay (31673-31746) read as correct.
- The pitch and hand-copy folds fit together: a pitch names the LAST copy (TurnSolver.h:961) and the fold keeps the FIRST.
- Flashback candidates carry no variants at emission (56171), so the prefix rule at 31106 does not hide a choice.
- `BuildEquipHostFold` is long (264 lines), but refuses every unknown action kind; I would not touch its logic.
- No lever in this stretch is newly deletable beyond those in TurnSolver_cpp_3-4.

## Coverage
The first reviewer left about 10,300 lines at outline level. In file order the first half ends near 36000.
- **Read in full, with comments:** 29030-30180, 30440-31263, 31430-33421.
- **Read as code, without comments:** 34056-34936, 35091-35221, 35530-36000. Outdated comments there were not looked for.
- **Skipped:** 34937-35090 (diagnostic probes, already in TurnSolver_cpp_3-9) and what the first reviewer read closely.
- **Outside the range:** call sites at 56140-56232 and 76165-76190, and one provider function.
- **Not reached:** 36720 onward (the colleague's half). The bodies of `ActionFoldSig`, `PermIsPlainForFold` and `LookTakeCandidateCount` were
  not read; `ActionFoldSig` was only scanned by script for field names.
- Findings 2, 3 and 5 are latent: I looked for a deck that triggers them and found none.
