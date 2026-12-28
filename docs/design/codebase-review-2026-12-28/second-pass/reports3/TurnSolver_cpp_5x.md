# TurnSolver.cpp, first half of the stretches review 5 did not read

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Read and grep only; nothing was built or run.
READ = seen in the code. COUNTED = from a search, stated. INFERRED = my reasoning, not run.
All of this is inside `CollectActions` (50581-66643).

## Findings

### TurnSolver_cpp_5x-1. The loop-funded team pump offers nothing when the lethal count is above 8 -- bug, high
- **Evidence (READ).** 62024-62025: `k_from = HumanPlayActive() ? 1 : k_lethal; for (k = k_from; k <= k_lethal && k <= 8; ++k)`.
  The autonomous search starts at `k_lethal`. If that is 9 or more, the body never runs and no action is emitted.
  `TeamPumpLethalCount` (`SpellEffects.h:56931`) has no upper bound: it is the missing damage divided by power times matching attackers, rounded up.
- **When.** Accomplished Alchemist holds Ezuri (+3/+3). One Elf able to attack needs `(life - power) / 3` activations:
  at 2HG's 30 life that is 9 or 10. At 20 life it is at most 7, so the standard format is safe today. Any `+1/+0` pump under the same loop would hit it at 20 life.
- **Why it matters.** The comment above says the lethal count "dominates every other count", and the mana comes from a loop that can fund it. A proven kill is
  missing at every budget. A human loses the lethal option too: the menu stops at 8. The combo-route action (63238) may still find the kill by another path; I did not trace that.
- **Change.** Autonomous: emit exactly `k_lethal`, no cap. Human: offer 1..8 plus `k_lethal`.
- **Size** 2-3 lines. **Play** can change in 2HG, not in the 20-life tiers. **Risk** low: `FundTeamPumpByLoop` already takes any k. **Effort** S.
- **Verify** with one scenario: 30 life, Ezuri, one attacking Elf, a live untap loop.

### TurnSolver_cpp_5x-2. Every collection copies every `Action` to look for a noncreature convoke spell -- inefficiency, high
- **Evidence (READ).** 65591-65596: `const Action base = actions[i];` is the first statement of a loop over all actions. The test that rejects nearly all of them
  comes after it. There is no deck or hand guard. `Action` is 480 bytes and holds a `std::vector<Action>` and a `std::shared_ptr`
  (`TurnSolver.h:1050, 858`), so the copy is more than a block move.
- **Change.** `const Action& cand = actions[i]; if (...) continue; const Action base = cand;` -- the copy is needed only once a cast qualifies, because `push_back` reallocates.
  The library-search pass at 64925 has the same order but sits behind a deck flag; fix it in the same edit.
- **Size** 4 lines. **Play** byte-identical. **Risk** none. **Effort** S. The gain is not measured; it is paid on every collection of every deck.

### TurnSolver_cpp_5x-3. About fourteen cast-fan post-passes repeat one shape, and most scan with no guard -- refactor / inefficiency, high
- **Evidence (READ).** Each pass walks `actions`, tests "hand cast, has definition, has parameter P, pin still empty", then replaces or twins the action once per option:

| Pass | Lines | Shape |
|---|---|---|
| land-put credit | 65087-65107 | first replaces, rest append; deck flag |
| Timeless Witness | 65122-65143 | append one per name |
| White Orchid Phantom | 65161-65208 | append one per name |
| Forge Anew | 65220-65241 | append one per name |
| extra turns, lifegain, mill, look-top (4 loops) | 65253-65335 | append `player_target = 1` |
| Hymn / Thoughtseize | 65349-65403 | append, drop list |
| Consuming Vapors | 65412-65429 | first replaces, rest append |
| Donate | 65440-65500 | same, drop list; guarded by `has_donate_hand_cast` |
| Innocent Blood | 65511-65533 | same; guarded by `has_blood_hand_cast` |
| buyback, convoke | 65541-65623 | append, drop list |
| Archdruid's Charm | 65938-65957 | append |
| Oblivion Ring | 65987 on | append |

- Only three have a cheap guard. The others visit every action in every collection for cards most decks do not hold.
- Closest duplicates: **65122-65143 / 65220-65241** (identical but for the name source); **65281-65293 / 65321-65335**;
  **65420-65428 / 65526-65532 / 65481-65497** ("first replaces, rest append"); four copies of the reverse-order erase (65057, 65402, 65499, 65578, and a fifth at 65622).
- **Change.**
  1. One pre-scan after the definitions are resolved (63788) builds a bit mask of the parameters present. Each pass tests its bit.
     `has_donate_hand_cast` and `has_blood_hand_cast` are this idea already, and so is the `any_sac_any` scan at 64143-64150.
  2. `ReplaceWithVariants(actions, i, variants)` and `EraseIndices(actions, drop)` for the repeated tails.
- The mask must also see actions that a pass itself creates (buyback, then convoke): both read the parameters of the same definition, so the bit already covers them.
- **Size** removes about 120 lines, touches about 550. **Play** byte-identical if order is kept. **Risk** low. **Effort** M.

### TurnSolver_cpp_5x-4. Scavenging Ooze can exile only one copy of a card per plan -- bug (line not findable), medium
- **Evidence (READ).** The ability is repeatable and the comment at 63351 says "a plan may take several". 63367 folds the graveyard by NAME and emits one action per name,
  with no count. The action is one bit in the plan, and its signature (102492) is source plus name. `ApplyGraveyardExileGrow` (`SpellEffects.h:22138`) removes one copy.
  So with two copies of a mana dork in the graveyard and {G}{G}, "exile both, two counters" is not one plan.
- The fold is right about identity and wrong about number. Unearth (63650-63692) does it correctly: one action per copy, tied by `equiv_tag`, so the search picks k of n.
- `Eternalize` (63614-63634, signature `ETERNALIZE#name`) has the same shape. It cannot show today: Prevent Damage holds one Timeless Witness.
- **Reach.** Melira Pod holds one Ooze. I did not find a continuation that re-offers the ability in the same main; the second main can take one more.
- Also READ: only our own graveyard is scanned (63365), though the text says "a graveyard". The comment does not say why. State it if intended.
- **Change.** One action per copy with an `equiv_tag`, as in Unearth. The signature needs a count, or the dedup will fold the two-copy plan back.
- **Play** may change for Melira Pod. **Risk** low; menu grows only with duplicates. **Effort** S-M.

### TurnSolver_cpp_5x-5. Free-cast bank slots are enumerated as if they were different -- inefficiency, medium
- **Evidence (READ).** 63756-63774 gives every eligible cast one variant per slot, `sac_source_id = -1000 - slot`. Groups are per slot (66796) and the only rules are
  "no shared slot" and "not paid and free" (27355-27378). Nothing requires a canonical order.
- So {A in slot 0, B in slot 1} and {B in slot 0, A in slot 1} are both walked, as are {A in slot 0} and {A in slot 1}.
  k free casts over N slots cost N!/(N-k)! assignments for one line. Yusri sets N to the hand size (63704): with 5 castable cards and 5 slots, 1,546 assignments for 32 real sets.
- I searched for a slot-symmetry fold in this file and `EngineFlags.h` and found none. Later dedup may merge the plans, but the positions are still visited.
- **Change.** Reject a selection unless used slots are 0..k-1 and hand index rises with slot. The slots carry no other meaning, so this is an identity fold and should be on by default.
  Better still, a cut in the walk itself; the reject clause is the first step.
- **Size** about 10 lines beside 27355. **Play** the set of lines is unchanged; budgeted games may move because less is spent. **Risk** low. **Effort** S, plus a FiveColour and Coin Flip check.

### TurnSolver_cpp_5x-6. Oko's +1 has value gates in the engine -- bug (engine heuristic), medium
- **Evidence (READ).** 58471-58476 drops every target that has 3 or more power, or that cannot attack THIS turn (`CanAttackFull`). 58520 drops any with no gain.
  The comment at 58478-58486 itself calls these "a value/breadth policy, not the card's restriction", and lifts them for humans only.
- **What is hidden at every budget.** Turning a summoning-sick or tapped artifact or creature of ours into a 3/3 for next turn. For a Food Token this is allowed; for a dork cast this turn it is not.
- **Rule.** Heuristics may restrict options only in a `DecisionProvider`. This one sits in the engine.
- **Change.** Emit every own legal target; move the three filters to a hook such as `ElkTargetCandidates`, used by FiveColour, so its play stays the same until measured.
  Then measure lifting the "can attack now" filter.
- While there: 58472 finds Food by comparing the name string. 58509-58516 walks the battlefield again for each target to find the same permanent the first loop had.
- **Play** byte-identical for the move; may change when the filter is lifted. **Risk** low. **Effort** S, then an A/B.

### TurnSolver_cpp_5x-7. An environment read runs on every Fungus collection -- inefficiency, medium
- **Evidence.** 61217: `if (!counts.empty() && EnvOn("MTG_SPORE_K_DUMP"))`. The result is not cached. `EnvOn` (`EnvFlags.h:24`) calls `getenv` and builds a `std::string` when set.
  It runs once per emitting spore source per collection. COUNTED: one of two uncached non-comment `EnvOn` reads in `CollectActions`; the other is
  55264 (`MTG_EDF_ETB_CREDIT`), outside my stretch.
- **Change.** `static const bool`, as everywhere else. The 29-line histogram (61214-61245) can leave with the other diagnostics.
- **Size** 1 line. **Play** byte-identical. **Risk** none. **Effort** S.

### TurnSolver_cpp_5x-8. A whole game state is copied for each lord in hand to price one Saproling Burst count -- inefficiency, medium
- **Evidence (READ).** 61530-61545: for each lord card in hand, `GameState g = state;`, append one permanent, call `FreshTokenAnthemToughness`. This runs when a count would empty the Burst.
  Two of the three facts it is combined with at 61548 are already cheap: `fresh_t` and `fade_read().drain_per_death_opt`.
- **Change.** Test those two first and skip the hand scan when either already decides it. If it is still needed, copy the state once and swap the added permanent.
- **Size** about 8 lines. **Play** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_5x-9. The Remand rider clears 24 fields by hand -- refactor / bug guard, medium
- **Evidence (READ).** 65854-65884 resets each field of the target cast that "only its resolution reads". The list must grow with every new `Action` field.
  Some in-resolution pins used by earlier passes are not in it: `player_target`, `enchant_target`, `dies_tuck`, `legend_keep`.
  The fold key (65719-65737) is a second hand-written list of the opposite set.
- **Effect today (INFERRED).** Probably only redundant variants: a countered spell never reads those pins. I found no wrong play.
- **Change.** Put the resolution-only fields in one nested struct inside `Action`, so the reset is one assignment. If that is too wide a change now,
  move the reset into `Action::ClearResolutionFields()` beside the field declarations, with a comment that new fields must choose a side.
- **Play** byte-identical if the set is kept; adding the four pins may merge variants. **Risk** low. **Effort** S for the method, M for the struct.

### TurnSolver_cpp_5x-10. Pooled sacrifice outlets: the membership scan is written twice and the probe has done its job -- dead-code / refactor, medium
- **Evidence (READ).** 62403-62419 (probe) and 62441-62457 (real) are the same loop. The probe block is 62389-62431, 43 lines, behind `MTG_SAC_POOL_PROBE`.
  `docs/design/sac-pool-colour-gate.md` used it to size a colour fix, and that fix ships: `MTG_SAC_POOL_TURN_COLOR` is default ON.
- Neither copy passes `sac_outlet_self_only` to `CanonicalSacVictim`, while the caller does (62267-62271). For a self-only mana outlet the victims would disagree and pooling
  would simply not happen, so this is safe today, but only by accident.
- **Change.** Delete the probe and its namespace (43037 on; 10 mentions in the file), or at least share one `CollectPoolMembers` helper that takes the self-only flag.
- **Size** about 45 lines here plus the namespace. **Play** byte-identical. **Risk** none. **Effort** S.
- Second probe of the same age: `MTG_CONDEMN_M1_BP_PROBE` (63945-63965, 19 lines of counters named `g_m1bp_*` in the file). One doc cites it as a precedent for method, not as a tool in use.

### TurnSolver_cpp_5x-11. A sacrifice-fodder lever the USER asked for was measured neutral and left off -- decision, medium
- **Evidence.** `MTG_SAC_FODDER_VALUE_OUTLET` (`EngineFlags.h:1898`, used at 62285) is default OFF. The comment quotes the USER, 2026-09-24:
  "We should probably not restrict it at all." Commit `51a6d182b` records fungus 5.3920 -> 5.3935 on the first sample and then "VALUE_OUTLET IS PLAY-NEUTRAL" on 6,000 held-out games.
- With it off, "pop a Saproling, then sacrifice it to a value outlet" is not offered as one fused action. It is a completeness gap, so neutral quality at the shipped budget is not an argument against it.
  The trailing form at 62298 covers only mana-costed makers. I did not check whether two mains or a continuation reach the same line.
- **Change.** Tell the USER, recommend ON, then remove the flag. Do not delete the code as dead.
- **Play** may move for Fungus. **Effort** S.

### TurnSolver_cpp_5x-12. Pharika and Cemetery Reaper offer identical graveyard cards separately -- inefficiency, low
- **Evidence (READ).** 63328-63347 emits one action per physical creature card in either graveyard. Two copies of the same card in one graveyard give the same result, and
  the neighbouring Ooze, Witness and Eternalize passes all fold them. Zombies holds four Cemetery Reapers.
- **Change.** Fold by (graveyard, name). For the Reaper ({T}, one use) one representative is enough. Pharika is repeatable, so use `equiv_tag` per copy, not a plain name fold (see finding 4).
- **Size** about 6 lines. **Play** lines unchanged; budgeted games may move. **Risk** low. **Effort** S.
- The comment at 63315 names only Pharika; the block serves both cards.

### TurnSolver_cpp_5x-13. Two near-identical "copy only if something matched" passes -- refactor, low
- **Evidence (READ).** Dies-tuck 64421-64470 and legend-keep 64491-64531: same lazy `out` vector, same prefix copy at the first hit (64457-64461 / 64515-64519), same two twins, same swap.
- **Change.** `TwinActions(actions, classify, make_twins)`. The lazy form is also the right pattern for the unconditional rebuild already reported at 66491.
- **Size** removes about 35 lines. **Play** byte-identical. **Risk** none. **Effort** S.

### TurnSolver_cpp_5x-14. Comments that say the opposite of the code -- docs, low
| Line | Says | Code |
|---|---|---|
| 61575-61586 | animate and tap-for-token are "HUMAN PLAY ONLY ... the autonomous plan space is untouched" | autonomous too since 2026-09-30, as the note at 61587 says; the old 12 lines should go |
| 62273 | `MTG_SAC_FODDER_SAME_LINE`, "default OFF -> byte-identical" | `EnvOn(..., true)`: ON |
| 63967-63974 | a paragraph correcting an older header about its own default | state the rule once |
| 61437-61466 | "a 12 I shipped for about an hour" and the sweep that replaced it | history; one line and the doc link are enough |

- COUNTED: comment lines are 1,691 of the 5,481 lines in this stretch (31%). Much of it is dated history already held in `docs/design`.
- 65493 names a loop variable `n`, hiding the function's `n` (hand size). 63468 tests `((A || B) && !human) || human`, which is `A || B || human`.
- **Play** byte-identical. **Effort** S.

## New sites of known patterns
- **"Add the float unless the flag already did"** (review 5, finding 4): 64660 adds `state.floating_mana` to `turn_pool()` with no test, so the float is counted twice.
  Harmless, because only "which colours are present" is read. Fix it when the flag goes.
- **Decision-space formula under a local name:** 65089, 65122, 65161, 65220, 65675, 65987, besides those already listed.
- **Hand-written cost arithmetic by field:** 65561-65572 (buyback: seven differences, then seven comparisons; hybrid pips ignored).
- **State copy to test payability in human play:** 61862, 61954, 62119. Human only, so not a cost.
- **Linear "seen" lists over strings:** 18 `std::find` calls on `seen` or `names` lists in 58151-66086. `InternedName` is already used for some (58398, 66048); use it for all.

## Healthy
- The Voldaren Estate cost variants (60828-60900), the persist-loop bursts (62851-62998) and the Pit Fighter pooling (62094-62195) state their fold, why it is exact, and what rejects a wrong variant.
- The per-state memo of the drain question (62058-62065) and the interned pins (62149) are good models for the other passes.
- The emerge ranking (64223-64331) copies the state twice per victim, but its only user, `BoarsProvider`, enables it at depth 0 and in human play only. It is not a search cost.
- The free-cast prune (63708-63737) and the {2/B} one-colour fold (64636-64718) record their reasons. `precollect-def-dead-reads.md:157` already notes the prune counts variants, not cards.

## Coverage
- **Unread stretches I listed (file order):** 58151-58552, 59360-59498, 60346-61061, 61111-61439, 61467-61667, 61831-62671, 62851-63053, 63237-63994, 64051-64756, 64901-66329,
  66361-66480, 66590-66671, 66832-68099, 68241-68939, 68991-70949, 71560-72019, 72041-72687. About 10,960 lines; half is about 5,480.
- **Read (code; long comments by their first words or first lines only):** 58151-58552, 59360-59498, 60346-61061, 61111-61439, 61467-61667, 61831-62671, 62851-63053, 63237-63994, 64051-64756, 64901-66086.
  This is the whole of my half. In the long comment blocks I read the opening lines, so a stale sentence deeper in one may be missed.
- **Left for the colleague:** 66087 to the end.
- **Not traced:** apply functions, except the Ooze's; provider overrides, except the emerge rank; whether later dedup hides the cost in finding 5.
