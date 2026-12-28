# Check of style.md

Method: reran the main counts with an independent regex script over the snapshot and opened the cited lines. Nothing was built or run.
Result: 9 confirmed, 6 corrected, 0 refuted. The main corrections are to style-4 (three facts and one unsafe step), style-1 and style-7.

| Id | Verdict | Reason |
|---|---|---|
| style-1 | corrected | No warning options and the five uncalled functions are right; two of the five need more than a delete |
| style-2 | confirmed | All 25 `EnvOn(..., true)` reads and every cited comment opened |
| style-3 | confirmed | Largely repeats providers 7 |
| style-4 | corrected | Argument order claim is wrong; a plain enum breaks two `BoundaryFan` callers |
| style-5 | confirmed | Seven largest blocks re-measured; sizes exact |
| style-6 | corrected | Three of the ten dead links have no target; the most frequent dead flag name was missed |
| style-7 | corrected | The existing skill says the opposite of rule 11, so it must be edited, not only extended |
| style-8 | confirmed | Three practical conditions below |
| style-9 | confirmed | 5,660 / 647 / 202 / 67 reproduced; no `PlayerAt` exists |
| style-10 | corrected | 13 double names matched, not 14; they follow a written rule |
| style-11 | confirmed | With a limit on `PerGame<T>` |
| style-12 | confirmed | The ten cited lines are all printer objects; totals not re-derived |
| style-13 | confirmed | 75 fields, 50 `bool`; the `_pf` trap is real |
| style-14 | confirmed | 214 lines by my count, 215 in the report |
| style-15 | corrected | First bullet repeats viewer 12 of the first review |

## style-1
- `ExecFailedCastNoResolve` (`AIEngine.cpp:596`) is the only reader of `MTG_EXEC_FAILED_CAST_NO_RESOLVE`, so the flag and its slot do nothing.
  `test_dragonstorm_ritual_order.cpp:18, 98, 105` still sets the slot and says it pins that lever. Deleting the function means deleting the slot
  (`HeuristicArm.h:395, 1650`) and correcting that test and `docs/design/executor-ritual-payable-order.md`.
- `ExecBindContinuationLine` (:608) is described as the live executor twin at `TurnSolver.cpp:95456`, `EngineFlags.h:746` and `ManaPayment.h:1330, 1341, 1452`.
  It has no caller. Fix those comments in the same change. Whoever removes it should first confirm that the executor now reaches this through the
  shared apply; I did not trace that.
- Other reports already list all five (ai_rest, TurnSolver_cpp_7 and _9, unreferenced), so count the deletion once.

## style-2
- The code reads are ON and the comments say OFF in every row. In several rows the same block corrects itself further down
  (for example `MTG_BP_NODE`, `MTG_EQUIP_ROUTE`, `MTG_CONDEMN_M1_BP`, `MTG_CONDEMN_ENABLER_EXEMPT`, `MTG_CONDEMN_PASS_EXEMPT`, `MTG_BP_WAVE_NSKIP`).
  Those are stacked notes. `MTG_ENUM_MEMO` "do not adopt" and `MTG_EXEC_FEAS` are the harmful ones.
- When fixing `DecisionProviders.h:4605`, only `MTG_AA_CAST_ORDER_V2` is ON; `MTG_AA_GENERIC_WEATHER_FLEX` in the same sentence really is OFF
  (`DP:69664`). Likewise `MTG_CYCLONE_PONDER_FIRST_T2` at `DPH:5576` is OFF (`DP:51525`).

- One more `MTG_EXEC_FEAS` place: `TS:106404-106409` says "the general rescue is default OFF". The code there also now requires `any_hinata_credit`
  beside `ef_on` (:106439), so the text about which subsets reach the walk needs rewriting, not a one-word fix.

## style-3
- 3,888 columns at line 298 and 360 lines over 500 characters reproduced. The file is 572,847 characters, about 490,000 after `//`.
- providers 7 already proposes the X-macro and moving the descriptions out. New here: the one-line-per-slot format and the `docs/flags/` destination.

## style-4
- **"in different orders" is wrong.** `apply_one` (`TS:90375`) and `CastSpellFromHand` (`AIEngine.cpp:7608`) take their shared parameters in the same
  order, from `alt_lifegain` to `kicked`. They differ by parameters only one has: `is_sacrifice`, `from_graveyard`, `discard_lands`, `alt_cost`
  against `free_cast` and `riders`. The swap risk inside each list is real.
- `apply_one` has 7 `bool`s, not 6.
- `PlanSignatureFast`: of ten calls, four pass `(false, true, true, true)`, three pass all `false`, and three pass named variables.
- **`enum class FanScope` as written would not work.** `cl_only` and `shrine_only` may be set together: the constructor says so, and `TS:158990`
  passes `cl_only=true` with `shrines`. `TS:159101` passes `with_echo = !cl_only`. Use an options struct with named defaults, or a bit set.
- The `BoundaryFan` flags are already in TurnSolver_cpp_11 (its line 72), and TurnSolver_cpp_7 (its line 87) proposes passing `const Action&` to
  `apply_one`. exec_vs_rollout-6 wants the three `CastSpellFromHand` callers to build an `Action` too. Prefer that to a new `CastArgs`: with a
  third type between them there is one more field list to keep in step. Calls that build no `Action` today can fill a default one.

## style-6
- The `alt_cost` / `awaken` split and all ten dead paths are right. Seven only need the spaces or the capitals of the real file name.
  Three have no such file in the snapshot: `orchard-deck-slowdown-recovery.md`, `value-model-shrink.md`, `bruna-line-critical-levers.md`. Remove
  those links or find the successor document.
- Missed: `MTG_LINE_PAYER` is the most frequent dead name, 21 lines. Its switch was deleted on 2026-12-27 (`EngineFlags.h:1784`), yet
  `PlayReplyTape.h:12` and `LinePayProbe.cpp:92` still write as if it exists. The live names are `MTG_LINE_PAYER_ROLLOUT`, `_ACTS` and `_HASTE`.
- Some names without a string in `src/` are real: `MTG_PROFILE` is a build macro and `MTG_KEEP_R_FLOOR` is named in scripts and a skill.

## style-7
- The skill does more than say "match the surrounding file". The same bullet says the code explains why "at the site (measurement results, user
  decisions, lockstep warnings)". That endorses what proposed rule 11 forbids. Replace that bullet, or agents get two opposite instructions.
- Rule 12 is close to the skill's flag rule 5 ("Document the default at the read site"); merge them.

## style-8
- Rule 1 must judge each flag separately when a sentence names two (see style-2).
- Rule 2 must allow spaces in paths: comments correctly name files such as `docs/design/analysis-Sea Creatures.md`.
- Rule 3's allow-list needs build macros and names read only by scripts.

## style-10
- The pattern matches 13 double-name readers: 9 in `DP`, 2 in `ManaPayment.cpp`, 1 each in `TS` and `ManaOracle.cpp`. All but
  `MTG_UPKEEP_KAROO_EXACT` are Blood Sun.
- They are not an accident: flag rule 5 of the skill says an adopted change "keeps a `MTG_LEGACY_*` escape hatch". Change that sentence to
  "keep `=0`" first. flags_b-7 records that the USER chose to keep the existing legacy names, so asking first is right.
- The flag registry claim holds: it matches the quoted name, not `EnvOn`. The proposed style-8 rule 1 does look for `EnvOn`, so it must learn the macros.

## style-11
- `ClearPerGameCaches` also releases byte accounting (`plancache::Release`, `tier1::Set`) and bumps generation counters. `PerGame<T>` needs a clear
  hook for those; a plain container wrapper would leave the budgets wrong.

## style-13
- READ `TS:142383-142392, 142412-142416, 142450`: `num` calls `find` once and gives up if the next character is not a digit, `-` or `.`.
- The key is parsed by substring outside `Knobs()` too: `TS:138472, 148442, 153259, 153530, 154320, 154376, 154538, 155099`. A token parser must cover these.

## style-15
- The prompt helper is viewer 12 in the first review ("One helper for the positional choosers", with the `goto claude_retry_N` count). Only
  `kExitDecisionPending` is new. 46 `goto`s, 45 after `AwaitMoreChoices()`, and 53 `exit(70)` reproduced.
- The `site` digits do have a comment naming 2 and 4 (just above `SE:58540`); an enum is still better.

## Not checked
Function and parameter length totals, the 1,511 / 49 claim count, the 128 mixed blocks, the density counts in the first table, and the old-violation
counts in style-8.
