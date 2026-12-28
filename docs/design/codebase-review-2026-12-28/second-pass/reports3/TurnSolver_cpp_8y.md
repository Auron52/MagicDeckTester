# TurnSolver.cpp, second half of the unread stretches in 101763-116300

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Nothing was built or run. No line below was replayed as a game.
Deck contents come from a name match of `decks/` in the shrines-rb worktree against `cards.json`.

**What I read.** The earlier reviewer left about 9,600 lines unread. The second half starts at about 107,430. That is the tail of the plan enumerator (walk, spectacle
plans, provider prunes, diagnostics, cast-order expansion), the crack-first roots, the human-menu helpers, most of `PlanOpensBreakpoint`, and
the dig, bounce and reanimation axis helpers.

**Verdict.** The code is mostly sound and careful. The most useful result is one missing entry in a hand-kept list, which hides a line in Kithkin.

## Findings

### TurnSolver_cpp_8y-1. "Cast Figure of Destiny, then upgrade it" is never offered in the same main phase
**Theme** bug. **Value** high. **Where** 112586-112673, 113295; table 40244-40287.

- **How it works.** A permanent cast in this main can use its ability only through breakpoint site 9. Two lists must agree:
  - `CollectActivationKeys` (40120) decides at apply time whether something new became possible.
  - `CardHasPostEntryActivation` (112586) decides which plans get searched continuations. Its comment says it must be a **superset** of the first (112565-112568).
- **It is not a superset.** I compared the fields each one reads and kept abilities without {T} (list in `src/core/Permanent.h:495-514`), since a new creature is
  summoning sick:

| Field in the key table, absent from the predicate | Card | Decks |
|---|---|---|
| `figure_two_cost`, `_four_`, `_eight_` (40273-40275) | Figure of Destiny | Kithkin, Creature Burn |
| `target_pump_cost` (40276) | Nylea, God of the Hunt | Gods, Jumbo Cactuar |
| `remove_counter_destroy_art_ench_cost` (40278) | Wickerbough Elder, Steelbane Hydra | Treefolk, Hydras (needs a target; likely never matters) |

- **Effect.** On turn 2, "cast Figure, pay {R/W}, it is a 2/2" is a normal play, and the change is permanent, so it saves a mana later. The apply sees the new key,
  but site 9 is searched-only (112574), so the base plan does nothing with it and no variant exists. More budget does not help. A second main would rescue it, but
  I found no clause of `DeckUsesSecondMain` (`src/runner/GoldFishRunner.cpp:60-535`) that opens one for Kithkin. Creature Burn does play one (Browbeat, 106-109), and the new Figure cannot attack
  that turn anyway, so it can upgrade there. **Kithkin is the deck that loses the line.**
- **What I checked.** No clause in 112805-113932 names these fields. The same-plan "hand source" route (`needs_cast_mask`) covers Shadowborn Apostle and Bloodline Keeper but not Figure.
- **Same defect, already fixed one card at a time:** Pyrohemia (112570), Slimefoot (112616), Khalni (112629), Flinthoof (112657), Stromkirk Condemned (112668).
- **Change, step 1.** Add `figure_two_cost` and `target_pump_cost`. Adding the third is harmless.
- **Change, step 2.** Stop keeping two lists. Share one `ModeCost` table and answer "true" for every mode in it that a new permanent can use. Keep the
  hand-written part only for keys outside the table (loyalty, counters, untappers). Compute it once per card at load, as `bpput_land_reader` is.
- **Test.** For every castable card in `cards.json`: put a fresh copy on a rich board; if `CollectActivationKeys` returns a mana-priced key, the predicate must be true.
- **Reproduce** (not done). Two lands, Figure in hand, turn 2, `--depth 8 --budget-ms 0`. Look for a plan that ends with a 2/2.
- **Lines** 2 for step 1, about -40 for step 2. **Play** changes in Kithkin, and possibly in Creature Burn, Gods and Jumbo Cactuar. **Risk** low: extra plans only.
  **Effort** S, then M.

### TurnSolver_cpp_8y-2. The cast-order expansion gives up at six casts, for plans where order decides the outcome
**Theme** bug. **Value** medium. **Where** 111773-111780, 111660.

- **Read.** With six or more hand casts the plan keeps only its canonical order. There is no budget test, so the other orders cannot be found at any budget.
- **Whom it hits in autonomous play.** Two groups open this expansion because the canonical order is known to be wrong for them:
  - Stuffy Doll: Guilty Conscience before Blasphemous Act or Chain Reaction (111599-111631). Blasphemous Act gets cheap on a wide board, so long turns are possible.
  - Gods: Life from the Loam (111591).
- **The cap also overcounts.** It uses k! for k casts (111778), but `next_permutation` over names yields each distinct order once. Six casts with three equal
  names have 120 orders and are refused. `fan_of` (111655-111670) already has the right count, though it also stops at five.
- **Change.** (a) Count distinct orders, using one helper for both places. (b) Above the cap, do not fall back to one order. For a sweeper plan, try
  the canonical order plus the orders that move each setup card just before or after each sweeper. For Loam, try each position of Loam. That is a handful of applies.
- **Lines** about 40. **Play** can change in those two decks and in the human menu. **Risk** low. **Effort** S-M. Count how often `too_many` fires first.

### TurnSolver_cpp_8y-3. Diagnostics left from finished investigations
**Theme** dead-code. **Value** medium. **Where** 111172-111260, 111349-111385, 101420.

- **`MTG_BRANCH_STATS` tag block, 111172-111260 (89 lines).** It counts Morph questions: "copy-twin mixed variants", "two flips same face", "hand-trail with casts",
  "M2 plan turning up / hard-casting an end-step-sac creature". No script, test or tool sets the flag. Keep the driver table above it (111131-111171);
  delete the tags and `RecordTags` (101420).
- **`sodo_fold`, 111349-111385 (37 lines).** The comment at 111271-111275 says it sizes the land-Aura host fold "before any fold is built". That fold exists now
  (`MTG_LAND_AURA_PREFOLD`, 108914). Delete it with `odo_fold` and its companions (69353, 69424-69434, 69840), and adjust the report line.
- **Smaller:** `MTG_ORCHARD_PREFIX_CENSUS` (112131, 112139-112148) and `MTG_MC_WALK_DIAG` (109239-109241, 109338-109344, 109513-109531). Neither is mentioned in
  `test`, `scripts` or `tools`. The second also puts two tests in the walk loop. Ask their author, then delete.
- **Lines** about -160 to -200. **Play** none. **Risk** none. **Effort** S.

### TurnSolver_cpp_8y-4. Seven switches whose off side only restores a known hole
**Theme** dead-code. **Value** medium. All are default ON. No test, script or tool sets any of them (names searched in both spellings).

| Flag | Read at | What =0 does |
|---|---|---|
| `MTG_HELD_FETCH_CRACK_FIRST` | 111997 | "restores the old hole" |
| `MTG_POST_ENTRY_PING_ALL` (+ `heurarm`) | 112583, 112628 | Pyrohemia cannot ping the turn it is cast |
| `MTG_BP_FADE_POST_ENTRY` (+ `heurarm`) | 112654 | fade activation unfindable |
| `MTG_BP_DIG_AXIS_FANOUT` (+ `heurarm`) | 113991 | dig continuation is a forced pick |
| `MTG_BP_DIG_SELF_SOURCE` | 114045 | same, for a land played this turn |
| `MTG_BP_CASCADE_CLAUSE` | 113266 | same, for cascade |
| `MTG_LAND_SIG_COMPLETE` | 115935, 129257, 129564 | two different lands count as one |

- These are completeness fixes, and CLAUDE.md says those take no flag. Before removal, grep for the `heurarm` slots in saved manifests.
- **Not in the list:** `MTG_BP_DIG_HEUR_GATE` (114021), a cost choice you allowed on 2026-09-29, and `MTG_FOLD_SEARCH_ODO`, marked as a reserved decision (109204).
- **Lines** about -40, plus the measurement history in their comments. **Play** byte-identical. **Risk** none. **Effort** S.

### TurnSolver_cpp_8y-5. Two provider prunes and one fold are the same algorithm written out
**Theme** refactor. **Value** medium. **Where** 110849-110921 (quake X), 111061-111127 (Pyrohemia count), 110934-111049 (replicate count).

- **Same steps in the first two:** scan for the card, compute the board's survival ceiling (110881-110887 and 111082-111087 are the same loop), copy the plan, blank the
  number, build its signature, keep the largest, compact. The third repeats the copy, blank and compact steps. The compaction loop appears three times (110916, 111044, 111121).
- **Cost.** Each candidate plan is deep-copied only to blank one integer. Changing the number in place and restoring it gives the same key.
- **Change.** `BoardSurvivalCeiling(state)`, `SignatureWithout(plan, blank)` and `CompactPlans(v, drop)`; then one `KeepLargestCount` for the first two.
  Both keep their flags: they are marked provisional and tied to your rulings.
- **Lines** about -60. **Play** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_8y-6. State questions asked again for every plan
**Theme** inefficiency. **Value** medium. New sites for merged item E3; do them in the same change.

- **`BpDigFanoutForPlan` (113981-114055)** runs per plan from 114096 and 114980. `CyclesAreSearched`, `HasAnyDigSource` and `ShouldConsiderDig` (113990, 114019, 114022)
  depend only on the state, which does not change in those loops. Compute them once; only the seed and own-land tests are per plan.
- **`HasTopSpellCastPermission` (113588)** scans the battlefield for every plan of every deck, then looks up each cast (113589-113595). The neighbouring land clause is
  guarded by `deck_has_top_land_play` (113565). Add the matching deck constant.
- **Three more site-9 board scans have no deck guard:** life-gain sources (113729), Westvale Abbey (113813), Pharika (113923). They run for every plan
  that has not already set bit 9. Each concerns one or two cards, so a deck constant fits.
- **`cand_mv` is bypassed at 109409.** The comment at 109215-109222 says the per-position mana values were hoisted, but the inner loop still calls
  `cands[...].cost.ManaValue()`. The shared walker uses the table (11671). Use `cand_mv[independent[b]]`: one line, and this is the `!gate_on` branch, where the table exists.
- **Play** byte-identical. **Risk** low; deck constants must default to true, as the existing ones do. **Benefit** not measured. **Effort** S.

### TurnSolver_cpp_8y-7. `PlanActionMayGainLife` says it is a superset, and is not
**Theme** bug. **Value** low. **Where** 112680-112714, used at 113778.

- **The contract** (112680-112684): a miss makes the line unreachable, an extra costs one duplicate.
- **Missed gains:**
  - Swords to Plowshares on your own creature (`controller_lifegain_equals_power`, with `allow_self_target`). Martyr Lifegain has it with Speaker of the Heavens.
  - A creature token entering beside Soul Warden. `TapForTokenPay` falls to `default: return false`. Clerics has the Wardens, Westvale Abbey and Speaker.
- **Latent.** Speaker's gate is 27 life, so the gain must cross exactly that line. I found no game.
- **Change.** Add both. **Lines** about 5. **Play** rare. **Risk** none. **Effort** S.

### TurnSolver_cpp_8y-8. One of four human-menu probes lets the engine play a land first
**Theme** bug. **Value** low. **Where** 111489-111492 against 111539-111541, 111747-111748 and 111876-111878.

- **Read.** Three probes mark the copy "land decided, none", because an undecided plan makes `ApplyPlanDirect` play a land of its own choice (explained at 111535-111538,
  111741-111746 and 111870-111875). `attach_order_illegal` passes the plan unmarked, so its Magnetic Theft test can run on a board the player will not have.
- **Change.** One helper, `NoLandProbe(plan)`, used by all four. **Lines** about -5. **Play** human menu only, Theft plans only. **Risk** low. **Effort** S.

### TurnSolver_cpp_8y-9. The bounce choice is cut to three, at every budget
**Theme** bug. **Value** low. **Where** `src/ai/DecisionProviders.cpp:9531`, `src/ai/DecisionProvider.h:5145`; used here at 115977 and 116015.

- **Read.** When a bounce land enters, the provider removes dominated lands and then calls `resize(3)`. The other rules give a reason; this one is only a width. Your rule is that a
  searched choice gets no width cap.
- **Known design, unknown cost.** `docs/design/karoo-tap-in-response.md:265` lists the limit as a step, without a reason. Its census (492) reports the width after the cut, so it does
  not say how often a fourth candidate was dropped.
- **Complication.** The pin layout uses the same constant (`src/core/LandSearch.h:637`), so raising it changes the encoding and must be done in both worlds together.
- **Change.** Count first. If it binds, widen the pin and drop the cut. **Play** can change. **Effort** S to count, M to fix.
- **Same kind, rarer:** `CrackFirstCompose` refuses a plan with more than six land-search activations (112052).

### TurnSolver_cpp_8y-10. Three function headers sit above the wrong function
**Theme** docs. **Value** low.

| Comment | Describes | Is above |
|---|---|---|
| 112216-112226 | `EnumeratePlansWithLand` | `AppendHumanPlayLandsEdgePlans` (112236) |
| 112420-112432 | `PutBodyGainsCards` (112545) | the look-top helpers (112433) |
| 112555-112564 | `PlanOpensBreakpoint` (112805) | the site-9 predicate notes and `PostEntryPingAllClauseOn` |

- 111970 and 111997 give the default of the fetch hold twice, once as history. Keep the current one.
- **Change.** Move the comments. **Lines** about 35 moved. **Play** none. **Effort** S.

### TurnSolver_cpp_8y-11. "The definition of this action" is written out 242 times
**Theme** refactor. **Value** low.

- **Counted.** `a.def ? a.def : CardDatabase::Instance().Lookup...(a.card_name)` occurs on 242 lines of this file, 32 of them in 109030-116300. Two providers have private
  copies of a helper (`src/ai/DecisionProviders.cpp:41852` and `:54925`).
- **Change.** One `inline const CardDefinition* ActionDef(const Action&)` beside `Action`, replaced by script. Leave `OrderDefOf`
  (`src/ai/ManaPayment.cpp:5278`), which has a Garth case.
- One name comparison to turn into a parameter on the way: `a.card_name == "Replenish"` (112742); the card already has `replenish_enchantments`.
- **Play** byte-identical. **Risk** low. **Effort** S.

## Healthy

- The three jumps in the main walk (109468-109511) compose correctly: each zeroes the digits below and carries from the largest cut.
- `ds_compact` (109080-109110) handles hash collisions safely: it keeps both plans.
- `CrackFirstSources` and `EnumeratePlansCrackFirst` have a clear order and no width, apart from the six-activation limit.
- The look-top helpers, `ActionReadsLibraryTop`, `PlanLandPutFoldsInert`, the dig siblings, the wave-walker test seams and `EnumerateReanimateCodes`.

## Coverage

- **Read in full:** 109030-109763, 109851-110160, 110761-112804, 113101-113239, 113301-113362, 113491-113932, 113970-114199, 115691-116300.
- **Not read:** 110161-110402, the rest of the legacy plan signature. Merged dead-code item 3 already deletes it, and its checker compared it token by token. Also 113933-113942, seen only in part.
- **Looked up only:** `CollectActivationKeys` (40120-40752) by field name, not line by line; `BpAvailablePermAbilityModes`; `DeckUsesSecondMain`.
- **Left to the colleague:** 102657-107430.
- **Method limit for finding 1:** the comparison is of field names, plus a search for other clauses that name them. It proves the list is incomplete. It does not
  prove how often a game would use the line.
