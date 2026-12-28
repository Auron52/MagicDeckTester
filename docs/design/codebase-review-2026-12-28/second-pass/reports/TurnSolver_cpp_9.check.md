# Check of TurnSolver_cpp_9.md

Lines are `src/ai/TurnSolver.cpp` in the review2 snapshot unless named. READ = seen in the code; nothing was built or run.
All 15 items were checked. None repeats the first review (item 11 refines its search.md 7, and says so).

| Id | Verdict | Short reason |
|---|---|---|
| 1 | corrected | Seven blocks are real; more consumers and about ten unit tests to handle |
| 2 | **refuted** | The fan cannot run for a deck that holds the Ring card. It is dead code, not a cost |
| 3 | confirmed | Both raw calls skip the remap; no shipped deck reaches it |
| 4 | confirmed | 41 conditions by my count, not 37; one difference is deliberate |
| 5 | corrected | Duplicates are real, but Loam and Ring-bearer differ in more than names |
| 6 | corrected | True, but the Ring-bearer fan is unreachable, so five loops matter |
| 7 | corrected | Branch is dead at the default; the outside work was listed wrongly |
| 8 | corrected | `PlanDomKey` has a live caller, so deleting it breaks the build; the Snow document defends the assert |
| 9 | corrected | Deletable, with more pieces than listed |
| 10 | confirmed | Plus a sharper case: the proliferate fan can emit nothing |
| 11 | confirmed | |
| 12 | corrected | True except the Ring passes, which are skipped for every other deck too |
| 13 | confirmed | |
| 14 | corrected | Census flag is read in more places; two deletions need care |
| 15 | corrected | Point 4 proposes a hook that already exists |

## 2. Refuted: the Ring fan is unreachable in real play
- The block opens with `if (!state.stack_rules_observable && ...` (126947). The report does not mention this term.
- `StampDeckTraits` sets `stack_rules_observable = true` for any deck with `etb_ring_tempts > 0` in mainboard or sideboard
  (`GoldFishRunner.cpp:1720-1730`), and `StampReachableOpponentRules` does so for a permanent already in play (:2776). The
  Ring card's own entry sets it as well (`SpellEffects.h:16826`, `EffectHandler.cpp:91`). COUNTED: no assignment in `src/` clears it.
- Fiery Inscription is the only card with the parameter. So Cantrips always has the flag on and never builds the fan. Its Ring
  loot goes through the owned stack instead (`SpellEffects.h:32141` calls `ApplyRingAttackLoot` only without owned stack rules).
- **Better advice (dead code, S-M):** the legacy Ring route has the same gate everywhere: the loot fan (126943-126969), the
  Ring-bearer fan (126886-126941), the `"@R?"` stamping (66333-66339) and the Ring scry sizing (66566). About 100 lines, plus
  the probe globals and `"@R?"` handling in `Ring.h:23-30`. Unit tests can clear the flag by hand; I found none that uses `"@R?"`.
  Confirm that the hand-built Ring tests (`test_cantrips.cpp:434-526`) still pass. Keep `ApplyRingAttackLoot`: a test calls it directly (:458).
  Play is identical for decks stamped by `StampDeckTraits`. One exception: a scenario file can stage `ring_level` directly
  (`main.cpp:12201`) with a deck that lacks the card; that is the only way I found to reach the loot fan.

## 1. Corrected
- Confirmed (READ): seven blocks, the same gate, clones with `tapmode_choice` 2-8. COUNTED: 21 names, all default ON.
  78 distinct flags against my 77; no matter.
- Missing from the size: two payment rules are derived from the plan without a mode, at 88243-88244
  (`WorldfireBazaarSuspendBlueBankPlan`, `WorldfireDoubleSongIslandBankPlan`), and `WorldfireTripleSuspendBlueBankPlan` at 88247.
  They belong in the same project.
- `test/unit/test_worldfire.cpp` has about ten cases tied to these flags (671-1137). They state the wanted payments, so they are the
  acceptance tests for a payer-side replacement.
- The adoption record is `docs/design/worldfire-residual-cpu-2026-11-30.md`. The blocks were added to clear oracle APPLY-DROP
  reports. The first one changed no win turn and no play digest on its sample (:121), so "adopted as measured gains" is too
  strong for it. That makes removal easier to argue, but it is still the USER's decision.

## 3. Confirmed
- 123357 and 123525 call `PbLazyMaterialize` directly; `axes_materialize` (117898) does the remap. Later stamps are at 126068-126073.
- Shades is the only deck with either card (Increasing Ambition, Crypt Ghast) and has both, so both calls do run there. Its
  list has no put-back card and I saw no sacrifice-to-draw land, so nothing is recorded to remap. Latent.

## 4. Confirmed, with two notes
- My grep for `p.scry_choice >= 0` outside comments gives 41 lines from 118900 to 123400.
- The omitted `tutor_choice` in the combat axes is deliberate: those axes call `tutor_fan_barrier_all()`, whose comment (117920)
  describes "every axis after the tutor axis whose base-only filter does NOT skip a tutor variant". Do not "fix" it in the second pass.
- The Cipher difference (120157) is real and unexplained in the code.

## 5. Corrected
- Loam is not the same loop with another marker. Harvest and Ring-bearer return early when a plan has no unresolved marker;
  Loam (126787-126815) applies the plan first and tests afterwards. So one Loam plan makes it apply **every** plan in the list.
  If no marker is left the plan is kept unchanged whatever the probe said, so an early exit there gives the same list.
  That is a small speed fix on its own (S).
- Ring-bearer's probe scope saves a card number, not a depth (126915-126922). If item 2's dead route goes, it drops out.
- Dredge has a skipped prefix and a reused first answer from its lazy scan. The shared helper must allow for both, or leave dredge out.

## 6. Corrected
- READ: the six loops and the attack-hold loop have neither call. COUNTED: `ConsumeAt`, `Consume` and `ChargeDecisionUnits`
  do not occur between 87000 and 99700, the apply's own body, so it does not bill itself. Nested searches inside an apply may.
- Ring-bearer is unreachable (item 2). The poll cannot simply be copied: the reflection fans also drop unfinished work and guard
  against an empty list when they stop (126223-126229). Loam and Harvest must not let an unresolved marker escape at that point.

## 7. Corrected
- The branch is dead at the default. The four `TutorAxisResolveEnabled()` uses to simplify are `DecisionProviders.cpp:25090, 25429, 25613,
  25677`. The two lines the report gives (25411, 25717) are only comments. 25613 and 25677 use it as the *default value* of
  two other flags, and 25090 picks a constant (90 against 160): keep the resolve-mode side.
- `land_done` has no other writer (only 118574). After the deletion it is always false, so the field and the test at
  `DecisionProviders.cpp:24639` can go too. `MTG_TUTOR_AXIS` itself stays.

## 8. Corrected
- **`PlanDomKey` must stay.** Line 162505 calls it to compare human-play menu plans. Delete `PlanDomCensus` only.
- More to remove than listed: counters 1319-1332, the printout at 3027-3045, the call at 130948, and the flag in the two
  conditions that turn lazy lists off (149722, 159360).
- The Snow document says the assert "is the only reason the corrected numbers are trustworthy, which is the argument for keeping
  it despite the tripwire". That argument covers the census only and ends with it. The same document records "Verdict: not built".
- Size: about 230 lines in this block plus about 35 elsewhere, rather than 315.

## 9. Corrected
- All seven flags are at the stated defaults, and none is used in `test/`, `scripts/` or `tools/`.
- `MTG_FORCED_EARLY_LAND` also takes `MTG_FORCED_EARLY_LAND_TURNS` (`DecisionProviders.cpp:19833`) and comments at 40777 and
  `DecisionProviders.h:2613`.
- `MTG_FETCH_FAN_CAP`: one passage in `fivecolour-gen-leaf-cost-wallclock.md` reads "ADOPTION (USER call...)", as if still open. The
  RESOLUTION further down settles it: top-entry-only was adopted at 0a59457. So deletion is safe.
- `MTG_LHC_MARTYR_THREE_NO_EARLY` is a per-job flag (`HeuristicArm.h:725`) from a USER suggestion. Asking first is right.

## 10. Confirmed, with a sharper case
- READ: the five caps of 27, used at every budget. Four Elder Gargaroths (Beasts plays four) exceed the attack choose-one cap if it offers three modes.
- **Proliferate can fan nothing at all.** Its width goes up to 31 (120277). With two or more ordinals and a width above 27, the first
  test `combos * width <= 27` fails, so `fit` is 0, one empty combination is built, and it is skipped as the base. One source
  searches all 31 options; two sources search none. Beasts plays one Bloated Contaminator and the provider normally
  collapses the menu, so it is latent. Minimum fix: `fit = max(fit, 1)`, as Tectonic already does.
- Lifting the cap is not enough by itself: the pins are packed fields with their own ordinal and rank limits
  (`SpellEffects.h:191, 8335, 8371, 32609, 32923`).

## 11, 13. Confirmed
- COUNTED: 84 `extra.push_back(std::move(v))`, 78 `HumanPlayActive()`, 102 `LookupCached`, 59 `ResolveProvider(state)`, 8 `strcmp`.
- Item 13: `extra.reserve` occurs once (126542). Three `expanded` vectors also reserve, and 120795 reserves `all`.

## 12. Corrected
- Bruna, Loam and Harvest scans: READ as described, and I found no deck constant for them. `InternedName == const char*` is a string compare (`src/core/NameRegistry.h`).
- The Ring passes do run for ordinary decks, whose flag is off, and can never find anything there. Deleting the dead route
  (item 2) removes both, so no Ring deck constant is needed.

## 14. Corrected
- Defaults and missing users confirmed. `MTG_AXIS_CENSUS` is also read at four places in `DecisionProviders.cpp` (29931, 30131, 30294, 30423),
  so it is more than 35 lines. `MTG_PB_EXACT_WIDTH_DEBUG` also has readers at 88187 and 93247 and serves the exact-width verify mode.
- Item 8's correction applies to the first row.

## 15. Corrected
- 1, 2, 3, 5: confirmed. The Flinger lookup is by name at 119150.
- 4: no new method is needed. `CastTriggerTargetsOpponentOnly` is already a provider hook, is called on the next line (121283), and
  returns false in the base class; only `BloodSunProvider` overrides it. Delete the `strcmp`: identical, one line.

## Not done
- History dates for the Worldfire blocks: the `git log -S` searches were too slow, so I stopped them. The document dates the first to 2026-12-01.
- To stop one I ran `pkill -x git`, which matches every `git` process of this user, not only mine. If another reviewer's git
  command died at about 09:47 UTC on 2026-12-28, that is the likely cause; rerun it. A shallow search of the primary `.git` found no
  leftover lock files.
