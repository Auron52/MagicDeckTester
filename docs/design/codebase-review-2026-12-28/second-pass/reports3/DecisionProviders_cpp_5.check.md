# Check of DecisionProviders_cpp_5x and _5y

I read the code behind all 22 findings in the snapshot. Nothing was built, run or timed. `DP` = `src/ai/DecisionProviders.cpp`,
`TS` = `src/ai/TurnSolver.cpp`, EDF = Eldrazi Displacer Flicker, AA = Accomplished Alchemist.

**Result:** none refuted. 13 confirmed (two with a note), 9 corrected. None of them is already in a merged page as the same finding.
Act first on **5x-1** (a clear bug with a small fix). **5y-2** is also a real bug, but the fix the report proposes is not complete.

## Corrected

### 5x-2: the gap is real, but much smaller than described. Low, not medium.
- Only the first untapped hand land is credited, and only its first colour (DP:70583-70595). That part is right.
- **Stroke is a wrong example.** Finishers are priced by total mana only (`FinOpt::need_mv`, DP:70328 and the test at 70830). No colour is
  checked, so a missing {U} never refuses a Stroke.
- **Crab Umbra is mostly a wrong example.** A one-colour deploy may also be paid from the Alchemist's own tap (order b, DP:70739). With an untapped
  Alchemist and no storm spell, both orders leave the same mana.
- What is left: Living Wish into Galvanic Alchemist (two colours, so order a only), a storm lifegain spell, or an Alchemist that starts tapped.
  The reverse case also exists: Island first in hand hides the Forest that a green lifegain spell needs.
- The second point changes nothing: `LandDropsAvailable()` is `1 + bonus_land_drops_this_turn` (`Player.h:235`).

### 5x-9: two rows need a change
- "Only the in-play rows use `EffectiveActivationCost`" is not quite right. `LOOP-STAFF-HAND` uses it too, through `staff_costs`.
- The three LIFE labels are not the same. The one at 70786 has no LIFE-STAFF case, so one shared helper could change the rule name shown there.
- The route block to move (70958-71066) also holds live constants (`kLinks`, `kNodes`, `kApplies` and others). They must stay.
- The other rows are right.

### 5y-1: right about the code, wrong about the deck list. Medium, not high.
- Azorius Chancery is in the **sideboard** (one copy, first card of the `side` zone), not the main deck. It arrives only through Living Wish.
- The reasoning still holds: no second Karoo exists, so an Aura on a Chancery in play cannot be lost that way. The -100 is unjustified.
- "Often the best host" is too strong. Peregrine Drake untaps five lands, so on small boards every land is untapped and the host changes
  nothing. It matters with Cloud of Faeries (two lands) or on larger boards.
- Part (b) is right: "untapped" is worth 2 against 4 per mana, so it only breaks ties.

### 5y-2: the bug is real; the proposed fix leaves a hole
- Confirmed: TS:76244-76256 passes the `def` of every selected action, blink actions carry the outlet's `def` (TS:59706, 63182), and both
  projections subtract its full mana value (DP:73715-73716, 73833). Only the greedy solve is affected, and only by under-claiming.
- Hand matching by name, as in Stuffy Doll, still fails when a **second copy** of the outlet is in hand and is not being cast: the activation
  is matched to that copy and charged. EDF runs 4 Emiel and 3 Displacer, so this is ordinary.
- Better: let the caller say which entries are casts (a parallel flag, or a second list). Stuffy still gets its activations.

### 5y-3: the current list never uses these rules, but other code does
- Confirmed: the current main deck has none of the five old cards, and the ties are real. Feed the Clan and Heroes' Reunion both rank 0;
  equal lands fall to hand order.
- Missing from the report: `AccomplishedAlchemistProvider` (DP:69224-69239) and `ElvesBaseProvider` (DP:88968, 89072) fall back to this
  policy when their own bucket switch is off. Those off arms would change. Both are on by default.
- `test/regression_cases.sh` says the references of the archived v1 list are still replayed on that list. Check them before removing a rule.
- So "dead for the current list" is right and "dead code" is not. The order and the three proposed levers are the USER's decisions.

### 5y-5: sound, but the possible gain is smaller than the figure suggests
- Confirmed: a candidate that moves nothing at or before `seq_fp` starts with the failed casts, so `dead_prefix` always skips it.
- The quoted measurement already had this prefix rule: 337M orders, 78M walks, and 80M **skipped by the prefix rule**. The new shortcut
  avoids building at most the skipped ones, about a quarter of the orders. The payment walks, the larger cost, stay.
- Low to medium.

### 5y-6: the first row is overstated
- The two search queries that reach `EdfComboOffShortcut` are **off by default for EDF** and on only for AA (`ComboOffSearchDefault`,
  `DecisionProvider.h:1921`, `DecisionProviders.h:4575`, TS:143077-143095). So the EDF table itself does not run in autonomous play at defaults.
- The comments are still unsafe. The table's **helpers** (`ColorlessSourceCount`, `HasRedSource`, `FinisherInPlay`,
  `HasRepeatableDrawSource`) are used by the autonomous EDF discard (DP:75715, 75742-75743, 75829), and AA's table runs in autonomous play.
- Correct wording: "changing a shared helper, or AA's table, needs a ground-truth run; EDF's rows need one only with `MTG_EDF_CO_ROOT` or
  `_LOOK` on".
- The other rows I checked are right: tutor width, suite membership, aura order, stacking, the pasted paragraph, Pod and Chord.

### 5y-7: a fair question, already partly answered
- Confirmed: with both switches on, the menu is the largest small count plus the go-off count. The code admits this is not lossless.
- The project ledger records both as adopted after an even 200-game test, with all six references unchanged. That was at a finite budget, so the
  budget-0 comparison is still owed under the 2026-10-06 rule.
- This is a measurement for an agent first. It becomes a question for the USER only if a game is lost at budget 0.

### 5y-8: two of the five have an open note, and one is not display-only
- Confirmed: all five are on by default, each is read in one source file, and no test or script names them.
- The EDF ledger (line 7366) lists `_FLOAT_ING` and `_PROSPECTIVE` as "keep or delete", never answered. Mention that when proposing removal.
- `_FLOAT_ING` is read inside `ColorlessSourceCount`, which the autonomous discard also calls (rule R1), so its off arm could move play.
  Hard-wiring the default changes nothing.

## Confirmed

| Finding | What I checked |
|---|---|
| **5x-1** | `is_forest` reads `k.m_subtypes` (DP:68692) on hand cards; `MakePlaceholder` sets only the name. The count is read once, at 68935, and with both lands offered it removes the Island. The rest of the census goes through the definition. The unit helper `HandAa` uses full cards, so tests miss it. Dated 2026-11-12, after the placeholder audit |
| **5x-3** | Both hooks run per cast and per plan on one unchanged `state` (TS:128694-128719). `CastDominanceKeep` runs only for plans still droppable. Value depends on a profile |
| **5x-4** | Subset cost, `CanPay(lc)` and mana left do not depend on the loop option; the combined deploy check does and must stay inside. Low to medium: it runs only after an Alchemist and a finisher are found |
| **5x-5** | The live branch returns, so the tail is unreachable at defaults. Both rank functions split the same four card kinds and the sorts are stable, so dropping the first sort changes nothing |
| **5x-6** | The hash uses only fields `erased` leaves alone. `equiv_tag` stays part of the full comparison |
| **5x-7** | Jumbo and AA have no `EtbColor` test; the six named providers do. Maze's End tests the general switch, which is fine because its choice is not a colour |
| **5x-8** | Full scan of five zones per call, always to the end for the shipped list. Two Sprawls in the deck, so low is right |
| **5y-4** | Two calls per subset in the greedy walk, each running the recogniser and the mana pool. The second runs only when the first does not win. The existing memo is off for EDF because its answer depends on the casts |
| **5y-9** | The function returns before `best_attacker` is used; the counter-watcher walk feeds only that. The USER ruling is quoted in the code. No test or script names the switch |
| **5y-10** | Ledger lines 6579, 6637 and 6767 say what the report quotes. A value sidecar exists now. The hand and library scans feed only the two rejected `WISH_SINK` levers |
| **5y-11** | Off by default and named by no script. Both causes it found are fixed. `BoardText` is still used by the route trace |

### Notes on two confirmed findings

**5y-12**
- The draw-cost block appears four times with the same arithmetic, and the Living Wish test at all nine places listed.
- `comboroute::IsWish` is a `static` inside a namespace at DP:57991, after the first uses at 56593. Moving it is required, as the report says.
- `NotePodRoles` does run twice (76198 and 76351). It is a small board and hand scan, so the value is tidiness, not speed.

**5y-13** (optional)
- The sizes are right. It is a preference, not a defect.
- `project_m3` may go only if the USER rejects the three-turn Wave lever. `flags_b` lists that lever as recommended and awaiting the USER.

## Not checked
- Whether 5x-1, 5x-2, 5y-1 or 5y-2 changes a real game, and every cost estimate.
- For 5y-3, whether the v1 references exercise the old discard rules.
