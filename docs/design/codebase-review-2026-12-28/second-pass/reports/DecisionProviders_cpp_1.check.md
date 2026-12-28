# Check of DecisionProviders_cpp_1.md

Read-only check against the review2 snapshot. Nothing was built or run. READ / COUNTED / INFERRED as in the report.
Overall: the line references are accurate and no "dead" code turned out to be reachable at the defaults. The corrections that
matter are 2 (one row is an open USER question), 5 (a second tool uses the old mode), 7 (half the saving does not exist),
8 (a difference between the copies is missed) and 12 (more test work).

| Id | Verdict | In one line |
|---|---|---|
| 1 | confirmed | double ranking, no memo, whole-struct build all as stated; cost unmeasured, so treat as medium |
| 2 | corrected | nine rows are sound; the Snow draw-early row is a USER question and must stay until answered |
| 3 | confirmed | second block is unreachable at default |
| 4 | confirmed | exactly seven uncached `EnvOn` reads |
| 5 | corrected | also used by `test/gt_line_playable.py`; the mode list also contains 0 |
| 6 | confirmed | unit test arms and the ablate lever go with it |
| 7 | corrected | "copy only when non-empty" saves almost nothing; the per-menu memo is the gain |
| 8 | corrected | base also skips creature-only colours; the Aura difference is not a real one |
| 9 | corrected | the Triple name helper covers three of the five sites, not four |
| 10 | corrected | no pair in `cards.json` triggers it: latent and byte-identical today |
| 11 | confirmed | each condition checked |
| 12 | corrected | five test cases use the arm; two of them test engine mechanics worth keeping |
| 13 | confirmed | seven OFF arms and the three open questions are as stated |
| 14 | corrected | `MTG_TUTOR_RANKED_DEFAULT` has a second live reader |
| 15 | confirmed | |
| 16 | corrected | six levers, not four; one is a per-job slot with a unit test |

## 1. Confirmed
- READ 2573-2608, `LandSearch.h:292-307, 467-474`. Both hooks call `prov.FetchCandidates` with a freshly built `CardParams`; the
  macro at 2609 returns false for the key, so the memo is bypassed. COUNTED 299 vector/string/optional-Mana lines in the struct.
- `ModernRwBurnProvider` derives from `AntiLifegainProvider` (`DecisionProviders.h:2089`), so it gains too; add it to the verify list.
- The width call only runs when `LandSearchPickPruned()`. No profile supports "high"; the first review's `performance.md` names no fetch
  hot spot. Rate it medium until timed.

## 2. Corrected: nine rows stand, one does not
- **Remove the `MTG_SNOW_ORDER_DRAW_EARLY` / `..._TAPDRAW_EARLY` row.** The USER asked for this trial. `cast-order-drafts-2026-10-14/Snow.md:11`
  says the result "was never put to you (Q2)", section 5 item 2 asks "Coatl: keep draw-last, or switch to draw-early?", and
  `cast-order-review-2026-10-14.md:451, 499` lists it as unreported. I found no recorded answer. The later measurement was slightly
  *better* (-0.0020 d0, -0.0066 d3, 0 d5). The quoted "IT IS A WASH" is about breakpoint condemnation work on a 10-game cell, and that same
  section calls it "a play-quality lever". The same document revises even that at 2693-2698, after put-in-hand opened genuine cast sites. This belongs in the "not dead" table. TAPDRAW measured byte-identical to
  DRAW_EARLY, so it can be dropped with the answer.
- `MTG_AL_PHASE_ROOT`: rejection is real, but `antilife-main-phase-split.md:94` lists "delete ... or keep as instruments" as an open USER
  decision. Deletion is still the right advice; mention it to the USER.
- The other rows check out: base hooks `PhaseFilterRootTurnOnly` and `CondemnsConsideredAtBreakpoint` both return false
  (`DecisionProvider.h:2331, 2357`), so removing the overrides is byte-identical. `SeaKrakenAttackerReady` has only the one caller.
  `test_sea_main_phase.cpp` has one case for the attacker arm to delete and two setters to edit.
- Extra cleanup for `MTG_NO_EXALTED_ATTACK`: comment at `DecisionProviders.h:2871` and `mana-source-reservation.md:72`.
- After removing `STUFFY_LETHAL_PULL_LEGACY`, `credit_pulls` must stay: per `analysis-Stuffy Doll.md:91` `ExtraLethalDamage` still
  calls the projection with (true, false). The row's "and the pull credit in `StuffyLethalProjection`" is therefore wrong; only the
  flag and its use in the gate go.

## 3. Confirmed
- READ 1636-1665. With the first flag ON, `greaves_board` returns before the second block. With it OFF the second block still acts, so after
  deletion `MTG_BOARS_GREAVES_HAND_DORK_RANK=0` restores plain mana-value order, not the "prior" rank. Update the comment on
  1643 and `boars-haste-dork-order-2026-11-16.md`, or delete both switches together.

## 4. Confirmed
- COUNTED: non-static `EnvOn` calls in 1-15258 are 791, 807, 818, 827, 828, 9808, 13838. Keep key bits 20/21: once the flags are per-job
  slots, two arms can share a thread's memo.

## 5. Corrected
- Missed user: `test/gt_line_playable.py:130, 355` sets `MTG_AURA_RANK_MODE=1`, as does `test/prepay_recheck.py:71, 76`. In both it is part of a
  set of switches that rebuilds the engine of 2026-08-25 to attribute old games. Dropping mode 1 ends that use, so retire or edit both.
- Mode 0 (legacy) exists too. The comment "Mode 1 is the default" (7218) is stale beside the real default of 4.
- The open Q20 arms are correctly protected.

## 6. Confirmed
- `snow-scry.md` says "BUCKET / OUTLOOK remain as measurement levers"; BUCKET was dropped after training and USER was adopted.
- Add `test/unit/test_snow_scry.cpp` (its `Arm` sets both slots) to the change. `DecisionProviders.h:3724` needs a new comment. The ablate
  bits exist to reproduce OUTLOOK, so remove finding 2's ablate row in the same commit.

## 7. Corrected
- READ 4453-4530. `StuffyOrchardTapHasReader` is called only for an action that already is an Orchard pre-cast tap, so its tap list is
  in practice never empty and the copy is always needed. The sweeper path already returns on an empty list *before* it copies
  (4527-4528). So "copy only when it is not empty" removes no real work.
- What is real: the verdict is recomputed for every offered Orchard and colour in one menu, and the list builder is duplicated. Do the
  helper for tidiness, and the per-menu memo for speed. Reached in main 1 only with a sweeper in hand and no Escape in hand.

## 8. Corrected
- Hinata's mask ignoring land Auras is **not** a behavioural difference: it is applied only to candidates, and enchanted lands are skipped
  first (8480-8483). No `include_auras` argument is needed.
- The real difference is in the base version: under `BounceRuleAmendOn()` a `colored_creature_only` land contributes no colours
  (8325, 8332). Hinata and Landfall have no such test. A shared mask needs that as its option.
- The base candidate loop has other gates (must be tapped, no floated-mana case, kept-colour coverage), so the shared loop serves Hinata
  and Landfall only. About -90 lines is optimistic; I expect about -50 (INFERRED).

## 9. Corrected
- The three `...SingleLandPicks` functions are identical; the exalted bodies are identical; the Equipment and Lens pairs match.
- `IsTripleThreat` (Emrakul, Kozilek, Ulamog, Terastodon) fits 125, 289 and 295. Line 262 is an *ordered pick list* without Emrakul, and 183 is
  Eldrazi only. Using the helper at 262 would add Emrakul as a tutor target and move play.

## 10. Corrected
- I applied the lambda's test to every creature pair in `cards.json` (1,122 cards). Only Goblin Lackey has `combat_damage_puts_subtype_from_hand`,
  with subtype Goblin, and the only Goblin pair pruned is Chieftain over King, which is correct. Fixing it is byte-identical today.
- The risk is real for a future card: with no subtype limit the same test would drop Worthy Knight, Sram, Light-Paws and Cloud of Faeries
  in favour of plainer cards. Severity low-medium: a guard, not a bug in play.

## 11. Confirmed
- All five dead conditions and the `maze_present` parameter (callers 1354, 1367, 1383) hold.
- Related stale comment not in the report: 13030 calls the generic order "THE SHIPPED ORDER ... measured worse, 2026-09-25", but
  `MTG_SNOW_CAST_ORDER` is ON (12942). `Snow.md` section 1 warned about this text, which could mislead someone into reverting the USER's order.

## 12. Corrected
- Default OFF, and `coin-final-default-adoption.md` says "JOINT stays off"; the later Soulfire preparation is on in code and in
  `heuristic_defaults.env`. Deletion is reasonable, but nobody has recorded that Soulfire preparation recovers the joint arm's
  witnesses (Hinata2HG gi45, solo seed 2028). Check those two first.
- `test_rfx_pipeline.cpp` uses the arm in five cases (3855, 3882, 3893, 3906, 3941). The last two test prefix affordability and the plan
  dedup, which are engine behaviour: move them to another arm, do not delete them.
- The condition at 8236 and the block at 8282 stay for `PAYOFF_ORCHARD_PREP`; only the joint half of each test goes.

## 13. Confirmed
- COUNTED seven `EnvOn(..., false)` arms between 12332 and 12702; `analysis-Galadriel.md:377-384` matches the quotes.

## 14. Corrected
- The misplaced comments are as described.
- `MTG_TUTOR_RANKED_DEFAULT` is also read as code at 37945 (`PreventDamageProvider::TutorCandidates`), with a fallback branch that exists only for
  it. Deleting the flag removes that branch too; an A/B must cover Prevent Damage.

## 15. Confirmed
- READ 2639-2658. It has seven call sites (2553, 13249, 14553, 27885, 32932, 32985, 50582; 13249 is unpruned play only), so the change helps
  several decks. Nothing shows it is hot; low is right.

## 16. Corrected
- Six levers in all, not four. `MTG_AA_DISCARD_FAN` is a per-job slot (`HeuristicArm.h:626, 1870`) and is set by
  `test_accomplished_alchemist.cpp:2959-2962`, so the shared flag must be a slot and that test must change. The docs name the
  per-deck flags in five analysis files.
- All six are named as evidence tools for the discard-analysis phase, so keep the capability.

## Not checked
Run time of any item; the "outline only" parts of the range; the clone and function-caller counts in the outline.
