# Check of SpellEffects_h_4.md

Read-only check against the snapshot; nothing compiled or run. Line numbers are `src/core/SpellEffects.h` unless named.
"Confirmed" means I re-read the cited code or repeated the search. 9 confirmed, 9 corrected, 0 refuted outright.

| Id | Verdict | Short reason |
|---|---|---|
| 1 | confirmed | whole-tree word search finds no caller; one more comment to fix |
| 2 | confirmed | all three comment/default contradictions are there |
| 3 | corrected | the design document explicitly says to keep the slot |
| 4 | corrected | `MTG_HUMAN_AUTOCASH` is not free to delete |
| 5 | confirmed | 22 of 22 names; three, not four, are read twice |
| 6 | corrected | the suggested sacrifice helper misses one duty |
| 7 | corrected | a missing mode fires zero times; three cost tables already exist |
| 8 | confirmed | ranges and callers match |
| 9 | corrected | gaps are real; wrong card name; no current deck reaches the watcher ones |
| 10 | confirmed | equivalent, checked sentinel by sentinel |
| 11 | corrected | cost overstated: the search ends after a node or two in steady state |
| 12 | corrected | the helpers treat number 0 differently from the inline loops |
| 13 | corrected | two of the seven rows are not equivalent |
| 14 | confirmed | structure as described |
| 15 | confirmed | two near-copies and one variant |
| 16 | confirmed | neither counter is ever read |
| 17 | confirmed | lines as cited |
| 18 | confirmed | recount gives the same seven blocks, 509 lines |

## Corrections

### 3. `MTG_REFLOAT_NEED`
The rejection is recorded, but the same section ends: "The `heurarm` slot stays. The model is correct and cheap to re-measure
if the value leaf or a later mana change alters what optionality is worth" (`analysis-Eldrazi Displacer Flicker.md`, end of the
`MTG_REFLOAT_NEED` paragraph after line 2568). The report quotes the rejection and omits this. It is an agent's note, not a user
decision, so deletion is still reasonable, but it overturns a recorded choice and should be presented that way. Update that
document and `tools/play/DECISIONS.md:1066` in the same change. The code edits listed are otherwise right.

### 4. The off-by-default table
- `MTG_HUMAN_AUTOCASH`: `tools/play/DECISIONS.md` (about 1157-1164) says the cost of the behaviour change "is the user's call":
  the user's reference `claude_s1_gi0` no longer reproduces its turn-3 win, and the text tells the user to re-save it "or set
  `MTG_HUMAN_AUTOCASH=1`". Move this row to **user's call**, or first check that the reference replays without the switch.
- `MTG_TAPAHEAD_CYCLE_SET`: also remove the `EDF_CYCLE_SET` slot (`HeuristicArm.h:190` and `:1454`). The record is as stated
  (+0.03, 0 better / 3 worse, wall +10%, but some mid-loop frames search in about 30 s instead of minutes).
- `MTG_ETB_TAP_YIELD`: keep is right, but its document heading reads "Tried and REJECTED" while the text says "inconclusive".
  Fix the heading.
- The other rows match the code. `MTG_LEGACY_RITUAL_WILD` is set by both named test scripts, as the report says.

### 5. Settled default-on switches
Each name has `EnvOn` reads only in this header, and none appears in `test/`, `scripts/`, `tools/` or `src/ai/data/`.
Three names are read twice (`MTG_CLUE_FUSE`, `MTG_COMBO_OFF_EARLY_DEPLOY`, `MTG_COMBO_OFF_HOLD_CAST_COLOR`), not four.

### 6. `ApplyPermAbility`
The size and the duplicated 30-line prompt are right. But `SacrificeSourceAsCost` (49270-49287) does not do "every duty": besides
unearth, its noncreature branch never collects or resolves `PendingDeathDamage`, which `SacDraw`, `ThresholdLoot`,
`SacLifePerCreature`, `BloodDraw` and `TapLifegain` all do. Extend the helper with both before routing those cases to it.
Routing them also adds `FireLeavesBattlefieldTriggers` where a case lacks it, so that part is not automatically byte-identical.
Only the plain move of bodies is.

### 7. Mode-to-cost table
- "Charged another ability's cost with no error" is wrong for real cards. The comment at 50984-50988 gives the actual failure: the
  fallback reads a cost the card does not have, finds no value, and the repeats fire **zero** times. A wrong charge needs a
  card that also has `exile_opponent_top_cost`.
- Missed, and it strengthens the item: `TurnSolver.cpp` already holds three mode-to-cost tables (about 7980-8012, 40258-40285,
  59785-59830) that comments require to be appended in the same order, because slots are table indexes. One shared
  `PermAbilityCost` should feed those too, keeping their order. That raises the value and makes the effort M.
- `PermAbilitySourceLive`: 27 `if (mode ==` tests and 19 `LookupCached(p.card)` calls in the function, consistent with the report.

### 9. Death and sacrifice sites
- The four code observations are right. The Crackle gap is already recorded in `docs/design/damage-reflection-pipeline.md:104`
  ("no `OnCreatureDies`").
- `FireSacrificeWatchers` pumps **Slaughter-Priest of Mogis**, not "Priest of Gix".
- Reach, checked in the shrines-rb worktree's `decks/`: Slaughter-Priest is only in Minotaur, and Fatal Push (the revolt
  reader the code names) only in Mill. Neither list has a Food maker or Crackle with Power. So the missing Food watcher is
  latent. Crackle is in Galadriel, Hinata and Storage Lands; I did not check those lists for dies-watchers or tokens.
- `SacNamedTutorPut` one at a time differs only if a watcher is itself among the six, or a watcher counts the board between
  deaths. The six are all Shadowborn Apostles, so the first case cannot happen.

### 11. Untap loop
- The allocations are real. The "breadth-first search on every call" is not the usual cost: `UntapLoopBootOp` returns 0 before
  allocating when the target is untapped and at the goal (57324), and when it is tapped at the goal yield with mana to pay, the
  first untap reaches the goal at once (57363). The full search runs only while bootstrapping or when the goal is unreachable.
  What remains per call is one zeroed buffer of 256 x (goal+1) bytes and one 256-node reserve.
- `UntapLoopNextOp` around it does two or more `EffectiveActivationCost` calls and an `AvailableManaPool`, probably the larger
  cost (inferred, not measured). Rate this low until profiled.
- The repeated `UntapLoopPumpIterations` call is real (57518, 57541). The second is skipped under `g_untap_loop_no_pump`, so
  keep that guard when reusing the first result.

### 12. Find-by-number helpers
`UntapLoopFindNum` and `BattlefieldIndexOfNumber` return -1 for number 0, and `RefindPermanentByNumber` returns its hint. The
inline loops (for example 49367, 44417) match an unnumbered permanent if asked for 0. The comment at 217-219 says hand-built
test boards contain such permanents. So a mechanical conversion is byte-identical in games but can break unit tests; give the
new helper plain matching, or check callers. My own looser script counted 42 loops in the range and 202 in the header (the
report: 23 and 118), so the total is only an order of magnitude.

### 13. Repeated blocks
- **`PipsOf` at 54426-54434 would move play.** That switch has no Colourless case (`default: break`), so {C} scores 0. The other
  two sites do count {C}. The note at 52785-52787 names this blindness, and counting {C} is part of the rejected
  `MTG_REFLOAT_NEED` model. Use the helper at 54373 and 54401 only, or skip Colourless explicitly at the third.
  `KeepModel.cpp`'s `CostPip` returns green for any other index, so it is not a base for a {C}-aware helper.
- **`ScaleFlatManaCost` at 51100 is not a drop-in.** It copies flat pips only (`SumManaCostInto`, 51128-51134). With k forced to
  1 for a hybrid cost, the present code keeps the hybrid pips and the helper would drop them, so the activation would be
  under-priced. No repeated mode has a hybrid cost today (Figure of Destiny's are excluded at `TurnSolver.cpp:59976-59978`), so
  this is a trap rather than a live change. Call it only when k > 1.
- The other five rows are sound. The float block count is exact: 66 (41 / 13 / 12).

## Added detail on confirmed items
- **1:** also fix the comment at `TurnSolver.h:1171`, which cites `ResolveSacNamedSourceId`, and
  `analysis-Eldrazi Displacer Flicker.md:4280`, which cites `AddKnownTopDemand`.
- **10:** `CrackleExtraTargetOrder` (54852-54879) emits only -3, -1 and battlefield indexes, never -2, so the two bodies agree on
  every value it can produce. Keep the early return and the truncation to `count`.
- **14:** I did not recount the "eleven switches".
- **16:** the pattern to copy is `test_westvale_abbey.cpp:453-466`.
