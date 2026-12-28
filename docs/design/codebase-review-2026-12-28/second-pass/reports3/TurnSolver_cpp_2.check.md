# Check of TurnSolver_cpp_2x.md and TurnSolver_cpp_2y.md

Checked by reading the snapshot, by grep, and by scanning `cards.json` against the `.cod` lists in the `shrines-rb` worktree. Nothing was built or run.
Line numbers are `src/ai/TurnSolver.cpp` unless a file is named. "Merged" means `out/merged-*.md`.

No finding is refuted outright. These corrections change the work:
- **2y-2:** the "slow copy" runs in every normal game, so it is not a leftover to delete.
- **2y-7:** the proposed `sizeof` guard already exists for `Permanent`, and it misses fields placed in padding.
- **2y-1:** the repo already holds the count the report asks for, on Snow, and it is small.
- **2x-2:** its example (2 damage plus the attack) cannot happen in autonomous play.
- **2x-4:** nothing can trigger it in today's only deck.

| Item | Verdict | In one line |
|---|---|---|
| 2x-1 | confirmed | Real cache-key bug. Rank it medium: three decks, depth 0 and playouts |
| 2x-2 | corrected | Gap is real, example is wrong; token, draw and pump outlets are the live cases |
| 2x-3 | confirmed | Real; Anti-Lifegain only |
| 2x-4 | corrected | No play effect today; the one-line fix is byte-identical |
| 2x-5 | corrected | Right list; one switch works the other way round, and four of the 17 rows need extra care |
| 2x-6 | corrected | Duplicates are real; two differences must survive a merge |
| 2x-7 | confirmed | All eight copies and the unguarded loop are there |
| 2x-8 | confirmed | Rightly a USER decision |
| 2x-9 | confirmed | `lord_tb` is unused; one of the pieces is already on the deletion list |
| 2x-10 | confirmed | |
| 2x-11 | confirmed | Low |
| 2x-12 | confirmed | |
| 2x-13 | corrected | The Charm scan is pre-combat only; the convoke clamp is right |
| 2x-14 | confirmed | |
| 2y-1 | corrected | The collision is real, but source drops were 0.29% of tagged actions on Snow: low |
| 2y-2 | corrected | The slow loop serves the first 8 calls of every enumeration |
| 2y-3 | confirmed | Low; needs an unusual plan pair |
| 2y-4 | confirmed | The limits are deliberate and documented; count first |
| 2y-5 | confirmed | |
| 2y-6 | corrected | The hybrid limit is documented, not silent; two decks can exceed six pips by copies |
| 2y-7 | corrected | See above |
| 2y-8 | corrected | Deletable, but save one result and note which printers go too |
| 2y-9 | confirmed | Latent; big-spell sources checked too |
| 2y-10 | confirmed | |
| 2y-11 | corrected | The 22 lines are right; several switches are per-job levers, not plain ones |

None of the 25 is already in the merged reports as such. Related merged items: `ATTACK_LORD_CAST` (kept there as well), `EVAL_CAST_TOKENS`, `PO_DAMAGE_ORDER`,
`FOLD_LEGACY_SRC_COND`, the scratch-board pool, and `DefOf`.

---

# First report (2x)

## 2x-1: confirmed, medium rather than high
- The key (20157-20168) takes a non-cast member only when `cand_walk != 0`. The flag loop (19964-19991) never sets that for `SacCreatureOutlet`, yet `ProjectPlanWalk` (19620-19652) prices it.
  So {lifegain cast} and {lifegain cast, sacrifice} share one `memo2` entry, and the first one scored decides both.
- **It is reachable.** Autonomous play offers a self-only outlet only when something reads the gain or the death (62355, `SelfSacOutletUseful`, `SpellEffects.h:19317`).
  So the outlet is on the menu exactly when a watcher can be present.
- **The error goes both ways:** the attack of {cast} can be too high or too low.
- **Why medium:** three decks (Martyr Lifegain, Lifegain Heliod Combo, Accomplished Alchemist by wish). In the search a rollout replays the plan. Only depth 0 and playouts act on the number.
- The proposed fix covers both effects. The second effect also leaves the sacrificed body in the attack, and the same flag fixes that.

## 2x-2: corrected (medium stands, the example does not)
- **Confirmed:** `cand_sac` is set only for `SacForMana` (19910), and no `cand_bit` is set for a `SacCreatureOutlet`.
- **Wrong example.** The only card with `sac_outlet_damage` is Siege-Gang Commander, held only by Goblins. `GoblinsProvider::DeferSacOutletPreCombat` (DecisionProviders.cpp:23714) defers every outlet that
  makes no tokens, before the haste test. So "2 damage plus the attack" appears only in human play or with the lever changed.
- **Live cases:** Pashalik Mons with a haste lord (tokens), Falkenrath Pit Fighter (Vampires), Slaughter-Priest (Minotaur, never deferred), Dina and the Melira Pod outlets, and Fungus outlets its provider does not defer.
- **For the fix:** a victim can be `kSameLineSacVictim` (made later in the plan), and a burst has several victims. A single fixed bit covers only the plain case. Leave the others uncorrected and say so in the comment.
- Counting first is right.

## 2x-3: confirmed
- 20890-20896 folds in the gift when an enabler is only in hand. 54796 stores it. 75444 and 105552 sum it without looking at the subset.
- The gate at 21550 keeps {Fiery Justice} when an Aria ping makes the net positive.
- The size of the correction (`2 * gift`) is right: +gift becomes -gift.
- `subset_lethal_damage` (21787) runs only with an enabler in the subset, so it must keep the folded value. Put the correction in the two summing sites, not in the emitter.

## 2x-4: corrected (no effect today)
- The missing test is real (20293-20309). But Primalcrux is only in Green Stompy, and `GreenStompyProvider` has no `ShouldAttackWith` override: the providers that do are
  AntiLifegain, Mirrorwing, Boars, Morph, Hinata, FiveColour, Walls and CoinFlip.
- The general holds in `DecisionProvider::AttackWith` (10549-10586) cover ping creatures, mana sources and searched holds. None applies to Primalcrux.
- So the change is byte-identical today. File it as consistency, not a bug.

## 2x-5: corrected
- **Checked:** all 17 are on by default. None is named in a script, tool, JSON or JS file. Tests and design documents name some of them. `ATTACK_LORD_CAST` must stay.
- **Correct the wording:** `MTG_NO_ATK_TAP_DISCOUNT` is a negative switch (18310). It is off by default, and `=1` restores the old projection, not `=0`.
- **`EXALTED_DS_PROJECTION`** is read through `ExaltedDsProjectionOn()` in `EngineFlags.h:260`. Delete the reader there too. Its only callers are the three at 18979-18988.
- **`lost_base`:** confirmed. `AttackTapDiscountSplit` returns a non-zero loss with an empty mask only past 64 sources.
- **`ATTACK_TAP_REPROJECT` and `ATTACK_PLAN_LIFEGAIN`:** remove them after item 1 is settled, as the report says.
- `docs/design/final-ab-2026-10-13.md` (lines 101-120) uses `ATTACK_DOMAIN_DORK_YIELD`, `ATTACK_TAP_NEED_EXACT` and `ATTACK_FREECAST_DAMAGE` to explain FiveColour game 1106. It is finished work, so it does not block deletion.
- **Tests:** 15 cases in `test_attack_projection.cpp` pin an off arm, as stated.
- The four plain switches are confirmed as default on. `MTG_FREECAST_X_ZERO` is a per-job lever with a slot in `HeuristicArm.h`, not a plain switch; remove the slot and the pins in `test_freecast_x_zero.cpp`.

## 2x-6: corrected
- The five functions and their shared shape are as described.
- **Two differences to keep:**
  1. The Awakener twin measures the attackers after the trigger, including the returned bodies (18708-18733). The other four measure the original set. One shared "measure" step must read the list the triggers left behind.
  2. Raubahn's and Awakener's triggers are called with `live=false`, which already means no chooser and no log. The unguarded ones are Bruna's gather with the Aura swap, and Primeval Titan's search.
- **Bruna in human play:** `RevealLogPause` does clear the `DragonChooser`, and `CountAttackGatherPump` does not open it. The multi-pick is at `SpellEffects.cpp:2609`.
  I did not establish whether a viewer path calls `PendingAttackDamage` with that chooser installed. Adding the pause is cheap and safe either way.
- Do the pause first. The merge is only worth it for the line count.

## 2x-7: confirmed
- The loop at 19907 has no `pending_atk > 0` test, while the earlier ones do. With no attack and no walk the result is always 0.
- The saving applies only when a sacrifice-for-mana action is on offer pre-combat. Goblins defers those too unless a haste lord is in play or in hand. The gain is unmeasured, as the report says.

## 2x-8: confirmed
- 63719-63743 and 20567-20579 use the same floor and neither reads a budget. Both count action variants. `precollect-def-dead-reads.md` records the variant counting, and `search-recoverability-audit.md` records the remaining hole.
- The audit predates the 2026-10-06 rule and the user's "no widths" preference, so asking is right.
- Option (b) must change both places together, or the projection credits a cast the main phase does not offer.

## 2x-9: confirmed
- `ExpectedAttacks` returns at least 1 (20855), so both guards are redundant. `lord_tb` is unused.
- The Vial copy lacks the self-grant test. Maelstrom Wanderer is the only card I looked for, and no list holds it with an Aether Vial.
- The token piece (21333-21366) belongs to `MTG_EVAL_CAST_TOKENS`, already on the merged deletion list. Delete it before splitting. Then "power x attacks" exists twice, not three times.

## 2x-10: confirmed
- Each pass also opens its own scopes (library casts, face-up pin, named-sacrifice pin). The tutor pass opens its scope before the live check. The shared helper should take a callback for the apply step.

## 2x-11: confirmed, low
- 18041 and 18022 ask the same question. `UnlockPayableOrder` has other callers, so the "already asked" argument needs a default.

## 2x-12: confirmed
- (1) The two functions are the same, and the comment at 21477 states the opposite.
- (5) `STRANDED_STATS` has no other reader. The condition is at 31268 and the comment at 29921. That comment says "three" instruments, and four are tested.
- (2) and (3) are as described. (4): several of the loops do more than find, so check each.

## 2x-13: corrected
- `BorosMode3ExtraStrike` returns at once after combat (20646), so it is every selected action of every PRE-COMBAT subset. The provider-name test comes only after a Charm is found.
- The convoke clamp is right. Chord of Calling, the one non-creature convoke card without a token, never reaches this rule: `ConvokeTapsAtCast` (`SpellEffects.h:30497`) excludes it. So there is no bug today.

## 2x-14: confirmed
- Spot-checked the comments at 18095, 18773, 21586, 21985, 22377 and 22390. Each describes a later function.

---

# Second report (2y)

## 2y-1: corrected (real, but low)
- **Confirmed.** 26645 and 26582 put hand slots and card numbers in one `int`. A cast from slot 5 and an activation of permanent 5 count as two actions of one source, and the class is switched off.
- **The size is partly known.** `docs/design/snow-intractable-games.md:287` records a census: of 395,485,050 tagged actions, `drop_src` was 1,157,008 (0.29%). That is all source drops, true collisions included,
  so false ones are fewer. Other decks may differ.
- **The fix is right but not one helper as written.** The two sites disagree on purpose for an action with a hand slot that is not a hand cast (an Aether Vial put): 26645 uses the slot, `source_key` uses the source.
  Encode the hand range in both places and leave each site's choice alone.
- It is a sound fold being lost, so the 2026-10-01 ruling supports fixing it whatever the gain. `MTG_FOLD_VERIFY` can check it.

## 2y-2: corrected (important)
- **The slow loop is a live path.** `DupMBuild` (31171-31173) returns null for the first `MTG_VAMP_RULE_PRE_LAZY` calls (default 8) of each enumeration. Those calls take the slow loop in every game.
  The comment at 30390 gives the reason: most enumerations make only a handful of calls, and building the summary would cost more.
- The path with instruments armed also has no summary. The report lists only the verifier, 77997 and the switch.
- So "build a summary for the remaining callers, then delete the slow loop" adds a pass over every candidate to small enumerations. Measure that first.
- **Fireblast question answered.** The per-candidate bit (31192) is not gated, but the clause bit is (31425, 31481). A caller that passes `kDupAll` (27025, 77997) would lose the
  `FireblastCopyPinsOn()` test on the compact route, so add it there.
- **Recommended:** the cheap version, one `same_source_pair(kind)` lambda for the six blocks. It is byte-identical and carries none of this risk. Effort S.

## 2y-3: confirmed, low
- The fingerprint (24293-24304) has no cost, alternative cost, kicker, bestow, rock mana, ritual float or mint gain. `AuraPlanHostBaseInto` reads those (24024, 24030-24035, 24065).
- The `bases` map (110575) is shared by all signature classes of one enumeration. So a plan can be ranked on another class's payment.
- It matters only when `any_dork` is true. Otherwise the prepay is skipped and the cost is not read.
- `ActionFoldSig` also mixes `eval`, `direct_damage` and the definition pointer. That only builds more bases. The extra fields the report says to add are right.

## 2y-4: confirmed (count first)
- The limits and the 162 trials are right. The function comment states the bound openly ("at most kMaxCand candidate sources"), so it is a known limit, not an oversight.
- The comment also claims the function is the same at every budget. That is true, and it means the loss is permanent at any budget.
- The one-pass replacement can still miss a hold the present search would find, so running the present search first is necessary, not optional.

## 2y-5: confirmed
- (1) The Acts form is the conservative one: it has no `dest_aura_ordered` exit. Keep that as a parameter.
- (2) The blocks at 25082 and 25127 match except for the counter (`fired` against `unlocked`). `unlocked` decides whether the reserve is released, so the counter must stay outside the helper.
- (3) The two differences are the noncreature subtraction, which the report names, and that the subtype form skips zero-cost actions. The second has no effect on the result.

## 2y-6: corrected
- "Silently drops" is unfair: the comment at 24755-24757 says the extra pip stays fixed to its first colour and calls it conservative. It is still a refusal at any budget.
- **The deck claim misses copies.** Counting copies, Green Stompy holds 8 two-colour pips (four Kitchen Finks), Melira Pod 12 (Finks and Murderous Redcap) and Enchanted Evening 8.
  Going past six needs four such spells in one subset, about 12 mana or more. So it stays latent, but for that reason, not for lack of cards.
- One adder that reports "not exact" is a good change.

## 2y-7: corrected
- **The size guard exists for `Permanent`.** `src/ai/Dominance.h:250` asserts `sizeof(Permanent) == 368` and tells the author to update the dominance key. `TurnSolver::Plan` has one too (127876). `Action` has none.
- **It would not have caught these fields.** New fields are placed in padding on purpose so the size does not grow (`Permanent.h:895`, and "sizeof(Action) unchanged" at `TurnSolver.h:528, 556, 997`).
- **Better guard:** one field list per struct that the fold, the dominance key and the simulation key all use, or a unit test that sets each field in turn and checks the fold reacts or the field is on an "ignored" list.
  At minimum, add the fold to the message at `Dominance.h:250`.
- **Field check:** I re-ran it with comments stripped. The ten listed fields and `entered_this_turn` are not read by the code. `gained_control_this_turn` is discussed in a comment there, as part of the summoning-sickness argument, so it is a deliberate omission like `entered_this_turn`.
- `created_by_number` belongs to tokens, which the function already refuses. `cast_from_top` is partly covered, because `cast_card_number` is in the signature.
- `paired_with`, `skip_next_untap` and `temp_indestructible` remain the right three to start with.

## 2y-8: corrected
- The switches are off by default and only this file reads them. `MTG_FOLD_TRACE` is in no design document.
- `MTG_FOLD_REFUSE_CENSUS` is cited once, in `snow-intractable-games.md:280` (99.6 million calls, 100% plain). The result is already written down, so nothing is lost by deleting it.
- There are 20 `why = ...` lines, not 18.
- The census counters in `FinalizeFoldTags` belong to `MTG_BF_CENSUS`, a wider tool with printers elsewhere, and the same document used them. Treat them as a separate decision. The census and the trace can go now.

## 2y-9: confirmed, latent
- I scanned the lists for the sources the report left open. No list with a phyrexian-cost card (Cantrips, Donate, Firebreathing, Melira Pod, Mill, NivMizzetCombo) holds a creature-only, subtype-only or big-spell-only source.
- Spellskite's redirect also pays a phyrexian pip (28690). It is in Morph and Modern Auras, and neither holds a restricted source.
- Returning false when a restricted context is live is the safe direction: it only keeps more lines.

## 2y-10: confirmed
- Read items 1, 2, 3, 5, 6 and 7 in the code; all are as described. In item 5 the lord loop does not use the outer index at all.
- Item 4: the loop shape and the call at 106434 are as described.

## 2y-11: corrected
- **Definition idiom:** all 22 sites hold it (23771 and 29071 split it over two lines).
- **Not plain switches:** `HASTE_DORK_X_POTENTIAL`, `HASTE_HOST_DRAIN` and `WINGS_HOST_ORDER` have slots in `HeuristicArm.h`, and `test_elves.cpp:1709` pins the first.
  `SAC_DUP_WALK_FOLD` and `DUP_ACTION_FOLD` are per-job fields in `ValueArm.h:161-162`.
- **`MTG_SAME_PLAN_HASTE_SEQ` has three readers** (15993, 16999, 24658). Remove all or none.
- The advice to check history before removing any of them stands.

---

## Suggested order for both reports
1. 2x-1 and 2x-3, each with a unit test, as one play change.
2. 2x-6's pause and 2x-4's one-liner: small and defensive.
3. 2y-1 (sound fold) and 2y-3.
4. 2x-5 and the two diagnostics of 2y-8.
5. 2y-2 as the lambda only.
6. Put 2x-8 to the USER. Count before touching 2x-2 and 2y-4.

## Not checked
- Line-saving estimates, and every speed claim.
- Whether a viewer path reaches Bruna's projection with a chooser installed.
- The history of the switches in 2y-11, and the individual fields among the 24 in 2y-7 beyond the seven the report names.
- Each site in the "find my permanent" lists.
