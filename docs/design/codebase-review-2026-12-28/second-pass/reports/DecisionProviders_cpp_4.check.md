# Check of DecisionProviders_cpp_4.md

Read-only check against the review2 snapshot. Nothing was built or run. Line numbers are `src/ai/DecisionProviders.cpp` unless a file is named.
READ / COUNTED / INFERRED as in the report.

Overall: line references are accurate and no "dead" code turned out to be live at the defaults. The corrections that matter are 2 (one of the two
options removes a documented safety check), 3 (verdict sources, and two rows in the wrong table), 4 (which key gap is real) and the
"card names are rare" claim, which is wrong. One new defect was found while checking item 5.

| Id | Verdict | In one line |
|---|---|---|
| 1 | confirmed | ruling and base fall-backs as stated; also removes the searched Q60 slot |
| 2 | corrected | nine verify flags, eight printers; option 2 should be dropped; the unit test needs a different shape |
| 3 | corrected | all nine deletable, but two verdicts come from a later document; Ponder-first T2 belongs with the settled ones |
| 4 | corrected | gap is real and partly documented; `wild_c` is the field that matters, `entered_this_turn` is not read |
| 5 | confirmed | seven scans; extra care needed with the Myriad test (new defect below) |
| 6 | confirmed | the same frame occurs 20 times in the whole file |
| 7 | confirmed | sizes re-counted |
| 8 | corrected | there are three identical price scans, not two |
| 9 | confirmed | plus one more wrapper that goes with it |
| 10 | confirmed | |
| 11 | corrected | the Cyclone discard rule was relayed to the USER; two more stale comments |
| 12 | confirmed | no evidence of cost, as the report says |

## 1. Confirmed
- READ 51604-51770. With the lever off every override returns its base value. `DeckProvider` and `GenericProvider` (`DecisionProviders.h:358-600`) override
  only `CastOrderRank` among these hooks, so deleting the overrides is byte-identical.
- COUNTED: the slot names appear only in `HeuristicArm.h`, this file, its header, `test_cyclone_cast_order.cpp` and docs.
- Also delete the exported declaration `DecisionProviders.h:5638-5640`.
- Say in the commit that this removes `CastOrderingCandidates` (51702), the searched second position for Long-Term Plans / Ponder. The closing note
  (`cyclone-cast-order.md:79-82`) names that slot (Q60) as what a revisit would need.
- The commit that recorded the ruling (3c60e91b1) is titled "cast-order Q B closed", which is narrower than the text. The text itself does say "the drafted
  order is not adopted", so deletion is supported; one line telling the USER is enough.

## 2. Corrected
- COUNTED: ten switches is right. There are **nine** `_VERIFY` flags; `NARROW_UNDO` and `CAST_UNDO` share one of the eight printers (58355).
- **Do not take option 2 (delete the verify modes).** Two comments make them the maintenance procedure: 58162-58163 (a field added to `GameState` / `Player` / `Permanent` / `Card`
  must be added to `RouteSig`, "see MTG_EDF_ROUTE_PERIODIC_VERIFY below for how to check") and 60874-60876 (the pre-gate must be re-checked with `PREGATE_VERIFY` on a new list).
- That check is already needed: `SigPool` (58173-58177) omits `ManaPool::wild_conv` (`ManaPool.h:46`), a field that other pool comparisons and keys include
  (`SpellEffects.cpp:7730`, `TurnSolver.cpp:26315`). It is 0 without a fed any-colour filter, so inert for this deck today. Add it (one line).
- The whole-copy path in `TapUndo` stays whatever happens: it is the shipped fallback when `Eligible` fails (58374-58376), not only a `=0` or verify path.
  So deleting `=0` saves little there. I would expect well under the claimed 100 lines from the switches; most of the saving is the printers.
- A unit case cannot simply turn the modes on: each flag is a function-local `static const`, latched at first use in a shared test process, and
  counts are only printed at exit. Use a separate batch run with the variables set, or make the counters readable and the flags per-arm.

## 3. Corrected
All nine rows are safe to delete (READ each site; each is off by default, or for the kill switch, on only when set). Corrections:
- `WORLDFIRE_BAZAAR_T1` and `PREORDAIN_AGGR_DIG_BLUE`: the cited lines (391-392) are the small first block. On the held-out block of the same table dig-blue was
  one turn **better** (-12 vs -11, line 396). The deciding evidence is `docs/design/worldfire-followup.md:5-17`: 500 new paired games, dig-blue 0/0 and Bazaar 0/1,
  "The adopted defaults stay in place", following the USER's own rule ("If there is no difference I would keep the rule as designed",
  `worldfire-analysis-checkpoint.md`, rulings 1b). Cite that.
- `LFE_HARBINGER_CHAIN`: its slot comment (`HeuristicArm.h:686`) says "the USER's call". The narrower `CHAIN_EARLY` was adopted on 2026-10-23, so it is superseded;
  mention it when deleting.
- `NO_ELDRAZI_GOFF`: the other six reads are outside the range (73358, 73454, 73612, 73690, 73695, 73815). Deleting it turns `HasExtraLethalModel` into `return true`.
- `KE_GROUP_CAP`: also remove the declaration (`DecisionProviders.h:3157-3159`).

"Do not delete without asking" table:
- **`_PONDER_FIRST_T2` and `_T2_HAND` are settled, not open.** 51545-51549: the USER said "I'll want whichever gets the best results"; T1 + DEMOTE was adopted 2026-11-18 and "The T1-2 variants
  measured net +5 / +8 and stay OFF". They can move to the delete list (the T2 test arms in `test_cyclone_cast_order.cpp:616-621` go too).
- `_DISCARD_*` is too broad: `MTG_CYCLONE_DISCARD_ELDRAZI2_OVER_REMAND` is **on** (`HeuristicArm.h:808`). `cyclone-discard-buckets.md:406-412` records that DIG and E2S "never changed a game" and that KN (`BUCKET_KEEPNEED`)
  "failed d5", so the question to the USER can carry a recommendation to drop those three.
- Before anyone asks about `KEEP_MYRIAD`, read the new defect below: its measurements were confounded.

## 4. Corrected (gap real, medium is fair)
- READ `BoardKey` 60537-60606 and the hit path 61240-61267: the hash alone decides, as stated. The packing collision (31 white = 1 blue) is real.
- The deep-library gap is **already known and documented** in two places (60685-60692 and 60878-60881), which is why the memo is cleared per game. It is not new.
- **`wild_c` is the concrete case.** The route's own payer reads it: `PayFromFloatFlat` (58558-58561) pays {C} from `wild` only up to `wild_c`. Two boards with equal `wild` and different `wild_c`
  can therefore get different answers to "can I pay the Displacer's {C}", and the key cannot tell them apart.
- `entered_this_turn` is a weak example. In 57900-61240 it is only written (58872) or folded into signatures; no route decision reads it directly. The route taps lands, not creatures.
- Severity: a wrong "WIN" is caught at the apply, which re-runs the trial on its own state unless the exact signature matches (61362-61390). A wrong "no" is the one that silently hides a kill.
- `FluctKeepPayable`: as stated; `wild_c` and creature mana missing, no producer known. Low.

## 5. Confirmed
- COUNTED 27 lines; READ all seven scans. The two helpers do not skip `def_absent`, the five inline ones do. With `plan_mana = plan_blue = 0` the inline spare-{U} test equals `CycloneCuratorSpare`.
- The two copies of the need tiers are **not** equivalent (hand cards give the first copy the high need by counting; a new card is judged against counts), so share the constants, not the code. The report only says "written twice".

### New: "is this Myriad Landscape?" also matches Scalding Tarn (bug, medium-low)
- All four tests for Myriad (50916 and 50949, 51058, 51981, 52301) use `land_search_activation_sacrifice_self`. In `cards.json` that parameter is also true for Scalding Tarn, which this
  deck plays four of (and for every fetchland), with `land_search_count: 1`. So the extra `> 0` in `CycIsMyriad` does not help; "count >= 2" or "no `fetch_land_types`" would.
- Default play is almost unaffected, because the callers test for a fetch first (51982-51991, 52308, 52510). Exceptions: an uncracked Tarn on the battlefield sets `myriad_ready` (50916) and `myriad_bf` (52367, which demotes a hand Myriad).
- With `MTG_CYCLONE_KEEP_AMEND` + `_KEEP_MYRIAD` on, a held Tarn counts in `myriad_hand` (50949), can arm the ramp projection, and can be the card given the "early Myriad" need (51072). **Any A/B of that lever measured this mistake too.**
- Change: one `CycIsMyriad` that excludes fetchlands, defined at the top of the section and used by all. S, may move Cyclone play slightly.

## 6. Confirmed
- READ the builders at 46967, 48217, 48409, 53280, 53803, 53980, 54310 and 46470. They differ only in bounds checks. Kitty (56085-56099) has no `put` / `listed`: it pushes and removes duplicates at the end, so it needs a slightly different conversion.
  Fluctuator's `emit` does not skip staged cards and ends with `CleanupDiscardRankingCounted`; keep both differences.
- COUNTED over the whole file: 20 `auto put = [&](int i)` lambdas with 20 `listed` vectors, 4 `colour_bit`, 2 `popcount`. The helper pays off more than the item claims.

## 7. Confirmed
Sizes re-counted within 3 lines (I included signatures).

## 8. Corrected
- The third copy the report asks about does fit: 56671-56688 in `ScanHandSinks`' library route is the same scan with the same result. One helper replaces three blocks, about -25 lines.
- `GrovePrelockException` / `SecondOpalExtension` and `PutBackRanking` (52652 / 90878): READ, as stated.

## 9. Confirmed
COUNTED: the flag is in no other file. READ: the drift is as listed. `DeployPieces`' timing wrapper (59385-59392) and `exit_why` go too. Keep `MTG_EDF_ROUTE_STATS` (60791), a separate and still accurate counter.

## 10. Confirmed
All four readers equal `EnvInt` with the same clamp, including the empty-string case (`EnvFlags.h:53`).

## 11. Corrected
- `MTG_CYCLONE_BUCKET_DISCARD`: `cyclone-discard-buckets.md:412-413` says it was relayed to the USER "and adoption stands unless the USER objects". So it is awaiting an objection, not unasked. Under CLAUDE.md it is still USER-owned: confirm it.
- `MTG_BRUNA_BUCKET_DISCARD`: still open; `bruna-discard-policy-proposal.md` status "PENDING USER REVIEW" and I found no ruling.
- More stale comments: `DecisionProviders.h:5576` says `PONDER_FIRST_T1 / _T2` are "default OFF" (T1 is on); `cyclone-branches-and-next-steps.md:157` still lists Q63/Q64 as open.
- `MTG_KE_TUTOR_ALL` record: already in `kitty-tutor-and-discard-heuristics.md:101`, so the code comment can simply go.

## 12. Confirmed
READ each site. Hands hold at most a few cyclers, so expect no measurable gain.

## "Healthy areas": one claim is wrong
"Card names in logic are rare ... found one (52929)" and "Elsewhere the rules I read use card parameters". COUNTED with a grep for quoted names compared with or passed to a name test in the range: the Landfall Harbinger rule has about 15 lines
(52870-52934) and the **Kitty** tutor rank and discard about 25 more (55564-55567, 55728-55771, 55798-55828, 55989-56045: Puresteel Paladin, Sram, Kemba, Colossus Hammer, Bonesplitter and others).
They may be deliberate for USER-ordered lists, but an edited list silently loses its bucket. Worth noting when item 6 converts Kitty. The duplicate-block count (nine matches, longest 12) and the 4,084 comment lines re-count exactly.

## Not checked
Bodies of `WorldfireKeepRank::Of`, `BrunaWishCandidates` and `LoopBody`; the exact line totals in 2 and 9; every document that might hold a later ruling on the remaining Cyclone levers.
