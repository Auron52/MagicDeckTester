# Review: src/core/SpellEffects.h, lines 44308-59076

Read-only review of the snapshot. Nothing was compiled or run. "Read" means I read the code; "counted" names the search.
Line numbers are `src/core/SpellEffects.h` unless another file is given. Several findings below are recommendations to
delete switches: each says what the comment or design document records about them.

## What the range contains

14,769 lines, 898 KB: about 9,700 lines of code and 4,700 comment-only lines (counted with `grep -cE '^\s*//'`). My
outline script found 472 top-level items. Largest functions:

| Function | Line | Lines | Purpose |
|---|---|---|---|
| `ApplyPermAbility` | 49363 | 1,431 | one `switch` with a case for every activated-ability mode |
| `ApplyBlinkLoop` | 51754 | 704 | Eldrazi Displacer "combo off" loop |
| `EtbUntapTapAheadIntoFloat` | 53925 | 540 | taps lands before an untapping creature is cast |
| `PermAbilitySourceLive` | 48518 | 338 | may this activation still be made |
| `ComboFinishFromHand` | 44851 | 283 | casts or wishes for a finisher during the loop |
| `EotPutOptions` | 57986 | 252 | menu for end-step "put a card from hand" |
| `ApplyUntapLoop` | 57566 | 215 | untap-creature mana loop |
| `ComputeUntapLoopNeed` | 57051 | 204 | what that loop must pay for |
| `SpendSurplusOnDrawSinks` | 44340 | 200 | spends spare loop mana on draw lands |
| `EtbUntapLands` | 52511 | 199 | which lands an ETB untap picks |

Healthy parts, no change advised: the pay-sac helpers (55311-55741) are short and gated by deck flags before any scan;
the untap-loop code (56519-57890) is well decomposed; the activation pins are consistently saved and restored.

## Findings

### SpellEffects_h_4-1. Delete three helpers that nothing calls, and one empty hook
- **Theme:** dead code. **Value:** high (certain, no risk).
- **Evidence:** counted by whole-word search over `src test scripts tools docs`, then read.
  - `BigFloatUsableNow` 58593-58598 and `BigFloatMayBeUsable` 58601-58606: only the definitions, two comments (58652-58653,
    `GameState.h:1091`) and one line in `analysis-Bruna.md`. `RestrictedFloatUsableNow` / `RestrictedFloatMayBeUsable`
    (58657, 58665) replaced them.
  - `ResolveSacNamedSourceId` 48313-48324: no caller. The comment at 48214-48216 says the apply uses it. The apply really
    uses `ResolveHandSourceActivation` (`TurnSolver.h:1168`), which repeats the same rule inline.
  - `StealSourceTapCount` 45859: no caller.
  - `AddKnownTopDemand` 53508-53526: body is empty; one caller, 53541. Its own comment calls it a no-op.
- **Change:** delete all five; point the comments at the live functions. For `AddKnownTopDemand`, move the "what tracking is
  needed first" note to `docs/design/` (the project rule for deferred work).
- **Size:** about 60 lines. **Play:** byte-identical. **Risk:** none beyond a compile. **Effort:** S.

### SpellEffects_h_4-2. Comments that state the opposite of the default
- **Theme:** docs. **Value:** high: a reader or agent would act on them.
- **Evidence (read):**
  - 55152-55302, 150 lines headed "STATUS 2026-10-30 -- READ THIS FIRST ... Default still OFF". The code at 55305-55306 is
    `EnvOn("MTG_SAC_OUTLET_PAY", true)`, with "DEFAULT ON 2026-10-31 (USER ...)". It also contains "MTG_SAC_OUTLET_PAY ...
    DEFAULT OFF: MEASURED 2026-10-01 and REGRESSING".
  - 59032-59051 opens "Mana-source RESERVATION (default ON; MTG_NO_RESERVE reverts ...)" and ends "Default OFF". No code reads
    `MTG_NO_RESERVE`; the name survives only here, at `ManaPayment.h:675` and in the pruning backlog.
  - 52792-52802 says `MTG_REFLOAT_NEED` is "Default OFF pending measurement". It was measured and rejected
    (`analysis-Eldrazi Displacer Flicker.md:2568`).
- **Change:** keep the current rule in five to ten lines at each function; move the history to the design document already
  named in each comment. **Size:** about 170 comment lines. **Play:** byte-identical. **Risk:** none. **Effort:** S.

### SpellEffects_h_4-3. Remove the rejected colour-demand model (`MTG_REFLOAT_NEED`)
- **Theme:** dead code. **Value:** medium.
- **Evidence:** `RefloatNeedOn` 52805 is off by default and has one reader, 53963. The design document records a repeatable
  loss: worse on 8 of 8 seeds (+0.0238), then on 5 of 5 seeds that moved, headed "REJECTED, stays default OFF" (line 2568).
  No open user decision is recorded there.
- **Change:** delete 52780-52809 and, in `EtbUntapTapAheadIntoFloat`, `need_model`, `need[]` and their uses (53950-53971,
  54323, 54417, 54449-54450); drop the `REFLOAT_NEED` slot from `HeuristicArm.h` and its arm in `test/edf_refloat_ab.sh`.
  **Keep** `ComputeRefloatDemand` and `AddCostToRefloatDemand`: `ComputeHumanPlayDemand` (53538) uses them.
- **Size:** about 60 lines. **Play:** byte-identical at defaults. **Risk:** low. **Effort:** S.

### SpellEffects_h_4-4. Other off-by-default switches in the range, sorted by whether they can go
- **Theme:** dead code. **Value:** medium.
- **Evidence:** listed every `EnvOn("MTG_...")` in the range and read the comment or document for each one that is off.

| Switch | Line | Recorded status | Advice |
|---|---|---|---|
| `MTG_TAPAHEAD_CYCLE_SET` | 54016 | "MEASURED AND NOT ADOPTED" (+0.03 turns, 3 chunks worse, wall +10%), but it helped some mid-loop hand-offs | delete 53981-54043 and 54096 (about 65 lines) after telling the user |
| `MTG_HUMAN_CONCRETE_TAPAHEAD` | 53807 | "measured-losing half"; breaks two user references | delete it, `ConcreteSite::TapAhead`, and the call at 54463 |
| `MTG_LEGACY_RITUAL_WILD` | 54596 | attribution only; "re-enables an illegal payment" | delete, once `test/prepay_recheck.py` and `test/gt_line_playable.py` stop naming it |
| `MTG_HUMAN_AUTOCASH` | 51951 | isolation switch for one saved reference; the behaviour was removed at the user's report | delete |
| `MTG_CONCRETE_DBG` | 53909 | debug print | delete |
| `MTG_ETB_TAP_YIELD` | 52774 | "inconclusive, not falsified", kept for a re-measure | **keep** until re-measured or the user drops it |
| `MTG_FETCH_HINT_TAPPED` | 56261 | report-only arm; the user was "less certain about triomes" | **user's call** |
| `MTG_PAYSAC_VERIFY`, `MTG_*_AUDIT`, `MTG_BIGFLOAT_STATS`, traces | various | instruments | keep |

- **Play:** byte-identical at defaults. `MTG_RESERVE` (59054) is already in the first review (providers). **Risk:** low.
  **Effort:** S each.

### SpellEffects_h_4-5. Settled default-on switches read only in this file
- **Theme:** dead code. **Value:** medium. Adds a concrete list to the first review's general item (providers 5).
- **Evidence:** in `src/`, each name below is read by `EnvOn` only in `SpellEffects.h`. I found no test, script or tool that
  sets them. Comments and documents describe the off side as the earlier defect or a comparison hatch. I sampled those entries;
  I did not read every one in full.
  - Displacer loop: `MTG_CLUE_FUSE` (44333 and 49439), `MTG_COMBO_OFF_CRACK_FIRST` 44397, `MTG_DRAW_GUARD_SELFTAP` 44490,
    `MTG_COMBO_OFF_EARLY_DEPLOY` (44963 and 52400), `MTG_COMBO_OFF_SWITCH_TRIAL` 51612, `MTG_COMBO_OFF_SWITCH_ONBOARD`
    51616, `MTG_COMBO_OFF_DRAW_PROMOTE` 51822, `MTG_HOLD_C_FOR_DEPLOY` 51869, `MTG_COMBO_OFF_HOLD_CAST_COLOR` (52118 and
    52424), `MTG_COMBO_OFF_DRAW_UNPROMOTE` 52185.
  - Mana banked before an untap: `MTG_UNTAP_C_FIRST` 52550, `MTG_HAND_C_SINK` 53360, `MTG_WISH_C_SINK` 53425,
    `MTG_REFLOAT_HAND_COST` 53459, `MTG_HUMAN_DEMAND` 53531, `MTG_TAPAHEAD_COLOR_COVER` 53663, `MTG_HUMAN_CONCRETE_POOL`
    53782, `MTG_TAPAHEAD_HUMAN_ORDER` 54057, `MTG_PAINLAND_TAPAHEAD` / `_CAST` / `MTG_PAINLAND_CAST_RESERVE` 54162-54164,
    `MTG_TAPAHEAD_PENDING_PIP` 54342.
- **Not in the list:** switches also held in `HeuristicArm.h`, and `MTG_PAYSAC_FRESH_HOLD` 55868, which the documents call a
  user doctrine: the behaviour stays, and only the off switch would be a candidate.
- **Change:** remove in one batch per group, keeping the on side. Four names are read more than once under different local
  names (`s_early_deploy`, `s_early_deploy2`), so removal also ends that duplication.
- **Size:** 22 switches, roughly 100-150 code lines plus comments. **Play:** byte-identical at defaults. **Risk:** low; one
  more check for a user decision per name before deleting. **Effort:** M.

### SpellEffects_h_4-6. Split `ApplyPermAbility` into one function per mode
- **Theme:** refactor. **Value:** high for anyone adding a card.
- **Evidence:** 1,431 lines, 49363-50793. Many modes are already one call (`ResolveCounterPing`, `ResolveTeamBasePT`,
  `ResolveTapPing`); about 25 hold their body inline. Longest inline bodies: `TapTargetPump` 50577-50678, `TapSacTransform`
  50341-50439, `SacNamedTutorPut` 50440-50527, `FadeSaproling` 49916-49996, `IceCounter` 49566-49633.
- **Repeated inside it:**
  - *Sacrifice the source* is written five times: `SacDraw` 49829, `ThresholdLoot` 49848, `SacLifePerCreature` 50121,
    `BloodDraw` 50213, `TapLifegain` 50743. They differ in detaching equipment, graveyard and watchers (finding 9).
    `SacrificeSourceAsCost` (49270-49287) already does every duty (detach, token test, graveyard, watchers,
    leaves triggers), but these cases do not use it. They also handle unearth, which it does not for noncreatures.
  - *Ask the human for N bodies to sacrifice*: 50369-50400 and 50457-50490 are the same 30 lines except for the legality test.
  - *Find the default's position in a legal list, then ask*: 49699-49707, 49754-49763, 50278-50287.
- **Change:** move each body to `Resolve<Mode>(state, controller, idx, def, name)`; extract the three helpers above.
- **Size:** moves about 1,100 lines, removes about 100. **Play:** byte-identical if bodies move unchanged. **Risk:** low;
  `idx` goes stale after a battlefield erase, so each helper should re-find the source. **Effort:** M.

### SpellEffects_h_4-7. One table for "the cost of this ability mode", and one lookup in `PermAbilitySourceLive`
- **Theme:** refactor. **Value:** medium.
- **Evidence:** `SpendRepeatActivations` 50978-51011 picks the cost with a 12-level nested `?:` whose fallback is
  `exile_opponent_top_cost`, so a mode someone forgets to add is charged another ability's cost with no error.
  `SpendSelfUntapRepeats` 51147-51152 has a second, separate mapping. `PermAbilitySourceLive` 48518-48855 is a chain of
  independent `if (mode == ...)` tests, most of which repeat the same `LookupCached(p.card)` and null check.
- **Change:** `const std::optional<ManaCost>* PermAbilityCost(const CardParams&, PermAbilityMode)` as a `switch` with no
  default, returning null for modes without a cost; use it in both spenders. In `PermAbilitySourceLive`, look the definition
  up once and turn the chain into a `switch`.
- **Size:** about 40 lines removed, 340 reshaped. **Play:** byte-identical for modes used today. **Risk:** low; check that
  only `ExileTop` relies on the fallback. **Effort:** S for the table, M for the switch.

### SpellEffects_h_4-8. Move the two combo executors out of this header
- **Theme:** refactor. **Value:** medium.
- **Evidence:** the Displacer loop (44308-45133 and about 51268-52460) and the untap-creature loop (56519-57890) are roughly
  3,400 lines of `inline` code. I saw them called from `TurnSolver.cpp` and `DecisionProviders.cpp`. They are executors, not
  tiny hot helpers, and `src/core/SpellEffects.cpp` already exists for out-of-line bodies.
- **Change:** declarations in `core/BlinkLoop.h` and `core/UntapLoop.h`, bodies in matching `.cpp` files. Leave small
  predicates inline. Do it after findings 3-5 so less code moves.
- **Size:** about 3,400 lines moved. **Play:** byte-identical. **Risk:** low to medium: the thread-local pins must stay
  single definitions, and lost inlining needs one timing check. I did not measure the compile-time gain. **Effort:** M.

### SpellEffects_h_4-9. Death and sacrifice sites that skip duties (extends rules.md items 1 and 2)
- **Theme:** bug, latent. **Value:** medium. These sites are not in the first review's list.
- **Evidence (read):**
  - Food (`TapLifegain`, 50759-50770) erases the sacrificed source without `FireSacrificeWatchers`. The Clue, Blood and
    Threshold cases beside it do call it. That function (18722) also sets the revolt flag and pumps Priest of Gix.
  - `CrackleHitExtraTargets` 54916-54928 and `CrackleApplyTargets` 54977-54989 push the dead creature to the graveyard
    with no token test, no `OnCreatureDies`, and no equipment or Aura detach.
  - `SacDraw` 49829-49839 and `BloodDraw` 50232-50242 do not detach attachments; `SacLifePerCreature` does.
  - `SacNamedTutorPut` 50504-50512 sacrifices six creatures one after another with `SacrificePermanentAt`, while
    `TapSacTransform` 50417 uses `SacrificeTogether` for the same kind of cost.
- **Reach:** the snapshot has no `decks/` folder, so I could not check which decks combine these cards. I know of no game
  that is wrong today.
- **Change:** route all of them through the single "leaves for the graveyard" helper proposed in rules.md item 2.
- **Size:** about 60 lines. **Play:** may move play where a watcher or token is present. **Risk:** medium. **Effort:** S here,
  as part of that project.

### SpellEffects_h_4-10. `CrackleHitExtraTargets` repeats `CrackleApplyTargets`
- **Theme:** refactor. **Value:** medium: 30 lines of damage and death code to keep in step.
- **Evidence:** 54898-54928 against 54957-54989: same damage step, same lethal test, same death sweep. The only sentinels in
  the first (`CRACKLE_OPP_FACE2` and -1) are handled the same way by the second (`TARGET_SELF_FACE` is -1, line 42441).
- **Change:** keep the guard and the order lookup, truncate to `count`, then `(void)CrackleApplyTargets(...)`.
- **Size:** removes about 30 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S. Do it before finding 9.

### SpellEffects_h_4-11. Avoidable work inside the untap loop
- **Theme:** inefficiency. **Value:** medium for Accomplished Alchemist, none elsewhere. Not profiled.
- **Evidence (read):**
  - `UntapLoopBootOp` 57319-57369 allocates two vectors and runs a breadth-first search on every call. `ApplyUntapLoop` calls
    it once per step, up to 256 steps (57619, 57677), and the provider calls it directly (`DecisionProviders.cpp:70774`).
    The result depends only on nine small integers.
  - `TeamPumpLethalCount` 56939 and `UntapLoopPumpIterations` 57279 copy a whole `Permanent` for every creature, only to
    clear `tapped` on one or a few of them.
  - `UntapLoopWorthOffering` calls `UntapLoopPumpIterations` twice with the same arguments (57518, 57541).
- **Change:** reuse `thread_local` buffers in `UntapLoopBootOp` (a small memo is optional); copy the permanent only when its
  tapped flag must change; keep the first pump count in a local.
- **Size:** about 20 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_4-12. Use the existing find-by-number helpers
- **Theme:** refactor. **Value:** medium.
- **Evidence:** a script matching "loop over the battlefield, compare `m_number`, then break or return" found 118 such loops in
  this header, 23 of them in the range, and 74 in `TurnSolver.cpp`. It is a heuristic match, so treat the numbers as
  approximate. At least three helpers exist: `RefindPermanentByNumber` 220, `UntapLoopFindNum` 57426 and
  `BattlefieldIndexOfNumber` 64619. The `find_num` lambda at 56729-56738 copies `UntapLoopFindNum` exactly.
  Examples: 44417, 49367, 50422, 51159, 51587, 51628, 51658, 51723.
- **Change:** one pair near the top of the header, `IndexOfNumber(state, number)` and `IndexOfOwnNumber(state, controller,
  number)`; convert the range first. Preserve whether each site checks the controller, since they differ on purpose.
- **Size:** about 80 lines here. **Play:** byte-identical. **Risk:** low. **Effort:** S here, M for the whole file.

### SpellEffects_h_4-13. Small repeated blocks worth one helper each
- **Theme:** refactor. **Value:** medium together.

| Block | Where | Helper |
|---|---|---|
| `if (!FloatLeftoverManaEnabled()) { have.AddPool(state.floating_mana); }` after building the available pool | 66 places in `src` (41 `TurnSolver.cpp`, 13 `DecisionProviders.cpp`, 12 here) | `AvailableManaWithFloat(state)` |
| Colour to pip count of a cost, written as a `switch` | 54373-54381, 54401-54409, 54426-54434 | `PipsOf(cost, colour)`; a private `CostPip` exists at `KeepModel.cpp:15` |
| Outlet with no {C} in its blink cost | 51276-51285, 51541-51545, 51730-51735 | `IsPipFreeOutlet(...)`; keep the hand sites' castability test separate |
| Colour letter to a static colour list | 55429-55450 and 56353-56372 | one `StaticColourList(letter)` |
| `bool[6]` to an ordered colour list | 55030-55034, 55076-55080, 55111-55115 | `FillColours(buf, seen)` |
| Multiply a cost by k | 51100-51102 by hand; `ScaleFlatManaCost` 56918 | use the function (the site already forces k = 1 for hybrid costs) |
| "Fresh Treasure may be spent" | 56119-56124 and 56242-56244 | the first calls `FreshMintSpendableNow` after its own two tests |

- **Size:** removes about 120 lines here. **Play:** byte-identical. **Risk:** low. **Effort:** S each.

### SpellEffects_h_4-14. Break up `EtbUntapTapAheadIntoFloat` and `ApplyBlinkLoop`
- **Theme:** refactor. **Value:** medium. Do findings 3-5 first; they remove many of the branches.
- **Evidence:** the first (53925-54464) chooses an order, filters lands, and commits a colour in four separate branches
  (energy 54235, painland 54277, combo 54308, demand 54322), each repeating the statistics and land-Aura lines. The second
  (51754-52457) reads eleven switches and builds the draw-priority list inline (52185-52263).
- **Change:** first function: `TapAheadOrder`, `TapAheadEligible`, `ChooseTapAheadColour`, and one `CommitTapAhead(colour)`
  for the repeated lines. Second: extract `DigPriorityList` and the after-loop spend (52419-52455).
- **Size:** about 900 lines reshaped. **Play:** intended byte-identical. **Risk:** medium: statement order matters here, and
  user references pin it. **Effort:** M.

### SpellEffects_h_4-15. The three graveyard-return triggers share one skeleton
- **Theme:** refactor. **Value:** low to medium.
- **Evidence:** `PerformEndStepAbidingGrace` 47243-47266 and `PerformUpkeepGyReanimate` 47395-47418 hold nearly the same
  human prompt (gather copies, find the default, ask, validate). `FireAttackReanimate` 47083-47110 is a third variant. Each
  also decodes its packed pin by hand (47078, 47237, 47389).
- **Change:** `AskGraveyardReturn(...)` and `UnpackPin(pin, ordinal, bits, max)`.
- **Size:** removes about 40 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### SpellEffects_h_4-16. Two "must read 0" counters that nobody reads
- **Theme:** tests-tooling. **Value:** low to medium.
- **Evidence:** `g_tap_target_pump_unpinned` (46017, raised at 50602) and `g_sac_named_unpinned` (48343, raised at 50492) are
  never read in `src` or `test`. They are meant to show that the search never falls back to a greedy pick. The matching
  counters for steal, tap-sacrifice and fight are asserted in unit tests (for example `test_westvale_abbey.cpp:453`).
- **Change:** add the same before-and-after check to those two cards' tests. Prefer this to deleting them, because they guard
  the no-greedy rule.
- **Size:** about 10 test lines. **Play:** none. **Risk:** none. **Effort:** S.

### SpellEffects_h_4-17. A card name decides behaviour in the upkeep draw
- **Theme:** style. **Value:** low.
- **Evidence:** `PerformProviderUpkeepTapDraw` tests `p.card.m_name == "Magus of the Bazaar"` (50813) and hard-codes the name
  in the prompt (50825). Similar: `CardHasSubtype(own.card, "Faerie")` at 50647 sits beside a parameter that already names
  the subtype, and the "Merfolk" test appears at both 50616 and 50675.
- **Change:** a card parameter for the human prompt; use the card's own name in the text; name the Faerie clause in a
  parameter or explain it in a comment.
- **Size:** about 10 lines. **Play:** byte-identical if the parameters are set on the same cards. **Risk:** low. **Effort:** S.

### SpellEffects_h_4-18. Move long history comments to the design documents
- **Theme:** docs. **Value:** low.
- **Evidence:** seven comment blocks of 40 lines or more total 509 lines: 55141 (162), 52268 (88), 51884 (67), 54100 (62),
  44441 (49), 53563 (41), 52823 (40). The ones I read mix the current rule with superseded attempts and dates.
- **Change:** keep the rule, the reason and one document link. Preserve the user quotes in the document.
- **Size:** about 400 comment lines. **Play:** none. **Risk:** losing a rationale; check the document holds it. **Effort:** S.

## Suggested order

1. Findings 1, 2, 10 and 16: small and certain.
2. Findings 3 and 4, then 5 in two batches.
3. Findings 7, 11, 12 and 13.
4. Findings 6, 8 and 14, once other work on this header has landed.
5. Finding 9 together with rules.md items 1 and 2.

## Coverage

- **Whole range:** outline by script (name, size, reference count in `src`, `test`, `scripts`, `tools` and `cards.json`), and
  every environment switch. The caller counts are by name, so overloads and same-named locals are merged.
- **Read closely (code; comments only where a finding depends on them):** 44340-44546, 44851-45133, 47038-47281,
  47360-47436, 49363-50830, 50968-51179, 51268-52457, 52511-52734, 53443-53561, 53691-53743, 53844-54464, 54468-55116,
  55303-55741, 55778-56422, 56434-57912, 57986-58120.
- **Skimmed:** 48518-48855 (most mode blocks), 52813-52995, 58560-58660, 59000-59076.
- **Not read beyond outline and switch list:** 44552-44850 (Tooth and Nail, Finale), 45140-47037 (tokens, Champion, steal,
  tap-sacrifice, tap-target pump, Toxic Deluge, fight), 47440-48500 (counter-ping family, sac-named, defender grant),
  48863-49362 (labels, tap-subtype payment), 50833-50967 (fade and spore spenders), 53000-53440 (mana grants),
  58120-58440 (rest of the end-step menu, combat transforms), 58440-58560 and 58670-58995 (subtype and chosen-type mana).
- **Not checked:** which decks reach the gaps in finding 9 (no `decks/` in the snapshot), and any timing.
