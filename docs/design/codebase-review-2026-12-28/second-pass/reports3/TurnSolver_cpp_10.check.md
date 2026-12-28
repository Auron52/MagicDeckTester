# Check of TurnSolver_cpp_10x and TurnSolver_cpp_10y

Lines are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Every finding was read against the code; nothing was compiled or run.
Decklists were read from `shrines-rb` HEAD (read only), because the snapshot has none.

**Result.** Every finding has a real basis. The main corrections:
- **10x-1:** the headline is wrong. The search hosts put "do nothing" back.
- **10y-1:** the crash is real, but its trigger is narrower than reported, and it needs a prune turned off.
- **10y-14:** the seed also runs in unlimited-budget play, so "no play change in games" is wrong.
- **10x-8:** the two helpers are not equivalent.
- **10y-7:** the obvious "is the budget unlimited" test is unsafe.

## 10x

### 10x-1 corrected (high -> medium): the pass is not lost
- The filter (130907-130917) does delete the pass from the enumerated list. But both hosts then test `IdlePassMissing` (37289) and add the pass with its axes, unconditionally:
  `FSLineWin` at 149843-149852 and `SolveWithLookahead` at 159453-159478. The label and reshuffle hosts do the same (157936, 158411). The exception is an owned priority window, which has no bare pass by design.
  The rule "do nothing is always an option" is therefore met.
- **What is really lost, at every budget:** a plan that casts something and makes no land drop, whenever some plan has a drop and fewer than 7 mana is available. A cast placed before the drop inside one plan is still offered (`Plan::land_slot`),
  so the loss is "cast, and hold the land" and "cast, see cards, then choose the land". That still conflicts with "findable at a large budget" and with heuristics living in providers.
- "No recorded approval in docs" needs care: `docs/design/analysis-Extra Turns.md:2312-2316` records the rule and why it was made. It does not record a user approval.
- "Smallest fix: always keep the empty plan" would change nothing useful. The real change is to order land plans first in the provider, or refuse the others only while a finite budget binds. Test at `--depth 8 --budget-ms 0`.

### 10x-2 confirmed, with reach added (medium)
- All three fields are absent from `BuildSimKeyBase` (135916-136980). `FoldCardOrigin` (`CardOrigins.h:30-36`) does not carry the impulse flag. `BuildBreakpointKey` starts from the same key (163507).
- **Garth is the row to act on.** Five Colour ships one Garth One-Eye. Two lines that used up different names can leave the same board.
- **No-land flag:** Dragonstorm ships four Apex of Power, and neither Light Up the Stage nor Expressive Iteration. I found no shipped deck with both kinds; I searched only for those two names.
- **Stolen creature:** needs the key to be built between the theft and the attack. Possible, not shown.
- A fold gated on a non-zero value is the established pattern in this function.

### 10x-3 confirmed (medium)
- `shuffle_keys` is `SearchShuffleEnabled()` (136150), default ON. Both loops fold the same names in the same order.
- "For both players" overstates the cost: the opponent's library is only filled when it is dealt (`GameState::opponent_library_dealt`).
- Keep the two-accumulator form: the second loop is what gives 128-bit strength today. No timing exists.

### 10x-4 confirmed (medium)
- I recounted 79 of 85 code lines, in order. The first function's extra refusals are `g_cantrip_order_site`, `CurrentPlanTraits`, `g_line_seq`, `g_line_hold_has_acts`, `g_line_opens_unseen`, `g_line_unpaid_cost`, `g_bp_hand_before` and `g_apd_depth`.
  The report's list omits `g_line_opens_unseen`; carry it over.

### 10x-5 corrected (medium)
- **Step (a) holds.** The old prices run only on the `=0` branches (132823, 133023, 167109) and in tests. The switch was already listed in `out/TurnSolver_cpp_10.md` item 15.
- **Step (b) is described too simply:**
  - `InternLast` (132447-132453) also protects the SHIPPED price. `PbLazyStoredBytes` charges `ApproxPlansBytes(lz.protos)`, so sharing two prototypes with different capacities would change it.
  - `copy_price_exact` (133621-133646) is not only a price test. It also refuses put-back groups, apply-empty plans, combat-choice plans and Summit twins, which other code finds in the real vector. Those refusals must stay.
- Only the test at 133830 is purely about the old price. Dropping it can still change the stored price, and so which lists fit in the pool.

### 10x-6 confirmed (low)
- The new deck flags must default to "yes" for a state that was never stamped (viewer, scenarios), as `deck_gy_readers` does. Otherwise a fold is lost there.

### 10x-7 corrected (low)
- The counts hold: 66 `deck_` lines, 160 comparisons.
- Row 7 of `merged-refactor` is a table for `Plan` and `Action`. This function compares `GameState`, so it cannot share that table. The local macro is the right advice.
- `PbPlanMemberDiff` (132317) is already listed in that row 7, so it is not a new site.

### 10x-8 corrected (low)
- The helpers differ in one more way. The land-search version fills its index from the existing pool (133774-133775); the prepared version starts with an empty index over a pool it may inherit (133675-133677).
  `PbLazyCompactPreparedActions` can run twice on one list (128409, then 134370).
- One shared type that always fills the index would remove duplicates that are kept today. That changes the stored price. Make the filling an explicit constructor choice for a byte-identical change.

### 10x-9 confirmed (low)
- Both uncached reads are real, and at 130930 the read comes before the size test. The card-name sites are as stated and are not in the merged pages.

### 10x-10 confirmed (low)
- The comment at 135788-135798 contradicts the library digest (136417) and the graveyard folds. The stack's size is folded at 136050.

## 10y

### 10y-1 corrected (high -> low; still fix it, one line)
- The constructor never calls `ResetShrine`, the sizes start at 0, and `PackShrinePin` divides by them in its wide form.
- **The trigger is narrower than reported.** `NextImpl` sets every size after the advancing choice to 1 (144630), so all crossings after the first are safe, and so is `Stamp` on the first (all sizes 0 means the narrow form).
  The crash needs `ShrinePin()` (144822), called from `Record`, after the FIRST crossing and before the next `Next()`.
- **Reach.** It also needs 11 real choices or a menu above 64. The code comment ties that to two Paradox Hazes and six Shrines with `MTG_SHRINES_TRIGGER_PRUNE` off; that prune is default ON (`HeuristicArm.h:1283`).
  The Shrines deck does ship two Paradox Hazes, so an A/B with the prune off is the likely way to meet it.
- `= {}` can also be replaced by filling the array with 1. The proposed test must record after the first crossing.

### 10y-2 confirmed as a latent gap (high -> medium)
- Each listed size is overwritten by every crossing (145282-145365), and an outer choice reads the last value. The two existing fixes (tutor with Shrine, Horn) show the class is real.
- No deck is shown to lose a line, so the debug counter is the right first step.
- **Two limits on the fix.** Reset the kept size of every inner choice when an outer one advances. Keep the legend-keep menu's own rule: it is learned only at rank 0, because later ranks cannot see the provider's pick.

### 10y-3 confirmed (high -> medium)
- The repeated counters, the lists and the single caller of `RecordOnState` are as stated.
- The odometers are not all the same shape. Shrine and crossing lands reset later sizes to 1 on advance; the others reset only the ranks. Emeria adds a decline option to its width. Tutor cover and Defense cover start above 0. The type needs those as parameters.
- `Learn` with "largest size kept" contradicts "keep today's rule first". Start with the last-size rule. The line saving is an estimate.

### 10y-4 corrected (high -> medium): mostly known
- `merged-style.md` already lists this block (row "TS:142336-142617", style-13), including the substring problem and other places that parse the key.
- **New and correct:** `_pcr` sets two unrelated switches (142397 and 142482, read at 154495 and 154868), and `_pzrt` and the `_pll*` tags set their shorter prefix as well.
- Sampled gate 3 ships on Boars, Morph and Spirits (`ladder-window-edge-followups.md:23`), so the parsed defaults for that mode must stay. The preset assertion covers this.
- Which arms are closed is the owner's call, as the report says.

### 10y-5 confirmed (medium)
- `miracle_` has no scope test and no learned width, so its second rank always runs. Only Extra Turns ships Temporal Mastery.
- The cost is less than two full searches: leaf caches absorb equal results, and the dead-fan fold can stop a fan whose first crossing is dead (147708, 147830).
- The pin is cleared only when a pending card exists (`GameEngine.cpp:1289-1293`). With no offer, the two crossings end with different pins (0 and 1), and `BuildBreakpointKey` folds that pin (163716). So they may not merge by themselves. Clear the pin as part of the change.

### 10y-6 confirmed (medium)
- The four limits and the "takes its front" comments are there. The probe counters stop at the limit or are cut to it in `Cross`, and nothing is always reported.
- Widening Grace or Emeria needs a wider pin: both are 3 x 4 bits in an int16.

### 10y-7 corrected (medium -> low)
- The reader's gate cannot open at an unlimited budget (149250), so the entries are unused there.
- **`Unlimited()` is not a safe test alone.** The comment at 141089-141095 warns that it is also true for default-built sub-budgets inside a BUDGETED search. If such a node fills a cache that a budgeted node reads later, skipping the store changes play.
  Gate on the decision-level flag, or show that no cache is shared that way.
- `FSLineStoreWin` does not receive the budget, so the 12 calls that pass a canonical key (counted, 151182-152569) change too. The report's 5 lines becomes about 15.

### 10y-8 confirmed (medium -> low)
- The four maps are not charged. They fill only in the first pass of the two-pass search (`dvs_mode == 1`).
- Charging them can change which entries the pool accepts when it is nearly full. Growth is unmeasured, so measure first.

### 10y-9 corrected (medium -> low)
- `IdHintFind` (142880-142892) is a real per-lookup write with statistics off, and the exit line prints without a flag. No script or test reads `[id-hint-game]`.
- The others are weaker. 140398 runs only where the land-order fold is live (Maze's End). `deadfanfold::g_folds` counts folds, not calls. The group-wave counters (143396) count only when that wave is armed.
- Add the one real site to E9 in `merged-inefficiency.md`.

### 10y-10 confirmed (medium -> low)
- The 13 hash expressions are as counted.
- The scope tests do differ: 143878 has no `EchoEdgeFoldHere` test, and 144479 also requires `!upkeep_`. Do not fold those two blindly.
- The guard template extends an existing item (`merged-style`, SpellEffects_h_1-18). 142791 saves a pointer, not a bool.

### 10y-11 confirmed (low)
- The loop breaks after one trial (143250), and the unverified path returns the first candidate, so one pass is enough. Keep the tie order: fewest extra actions, then larger count, then lower index.
- The audit flag also changes the last return (143254), so remove both uses together.

### 10y-12 corrected (low)
- No test or script names these switches; that is right. But "delete the other branch" is not equally safe for all:
  - `MTG_FSL_OF_WAVE=0` is the exact control for a deliberate estimate, and has a per-job arm (`t_arm.of_wave`). Keep it.
  - `MTG_HEAVY_FAN_GATE` and `MTG_PROVISIONAL_NOWIN` are controls for memory and budget behaviour, not folds. Ask first.
  - `MTG_WINLESS_CERT` is the control for a proof that has its own audit mode. Keep it while the audit exists.
  - `MTG_M2_EMPTY_FAST` is already in `merged-dead-code` (5e).
- `MTG_UPKEEP_OFFER_STATS` was added on 2026-12-26 for the Cantrips cost work. It is current, not finished.
- `MTG_TT_PROBE` has been reused more than once (see 10x). Ask before deleting.
- `MTG_P17_LEAFLESS_NOHINT`: no document, test or script, as stated.

### 10y-13 confirmed (low)
- I checked 141676, 141059, 141474, 140319, 140960, 142786, 143428, 143612, 143803 and 145070. 142714 is an orphan comment.
- The `charged_kb` field already says "BYTES ... (name kept)". The `kb` parameters do not.
- The two scripts that still set `MTG_ESC_BEAM` are both in `scripts/attic/`.

### 10y-14 corrected (low)
- The definition's `m_number` is never assigned in `src/cards`, so both comparisons do nothing. True.
- **"Label search only; play none in games" is wrong.** `seed_scope` (149448) is label search OR an unlimited budget, so budget-0 games and the unbudgeted backstop rows run the seed.
  Reordering candidates can change which winning plan is committed there. Deleting the dead sort is byte-identical; sorting by a new key is not guaranteed to be.
- `LandDropsAvailable()` is exactly `1 + bonus_land_drops_this_turn` (`Player.h:235`), so that part is tidying only.

### 10y-15 confirmed (low)
- The nested `Next()` calls do count one crossing twice, only with rollout statistics on.
- The `EnvOn` and "Snow-Covered Island" points repeat 10x-9.

## Overlap between the two reports
- 10x-9 and 10y-15: the uncached chain-statistics read and the Island name.
- 10x "new sites" and 10y-12: `ttprobe`.

## Not checked
- The body of `FSLineStoreNoWin` and whether any cache is really shared between unlimited and finite budgets (10y-7).
- Whether a nested boundary fan occurs in play (10y-3).
- The verdict documents for each P18 arm (10y-4).
