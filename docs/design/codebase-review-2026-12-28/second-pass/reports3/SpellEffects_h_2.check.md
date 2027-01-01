# Check of SpellEffects_h_2x.md and SpellEffects_h_2y.md

Read-only check against the snapshot; nothing built or run. Lines are `src/core/SpellEffects.h` unless named (TS = `src/ai/TurnSolver.cpp`). Decklists come from `shrines-rb/decks`, because the snapshot has no `decks/` folder.

**Result.** No finding is refuted. Twelve need a correction before anyone acts on them. None of the findings is already in `out/merged-*.md` as its own item; the known patterns are cited as such.
The most useful corrections:
- **x-5 / y-11 (same finding, count once).** A person cannot reach it either. The viewer's prompt already filters shroud and hexproof.
- **x-2 and x-3.** A new deck flag must also be added to the opponent-rules merge in `GoldFishRunner.cpp` (about 2855-2875).
- **x-12.** No shipped list can show the wrong message.
- **y-6.** The shared key folds less than the present code. This is a trade, not a cleanup.

## 2x

| Id | Verdict | Evidence and correction |
|---|---|---|
| 1 | corrected | Real. The Vial emitter (TS 56104-56122) makes one action with no copy target, and TS 89047 passes 0. The cast emits every candidate plus a decline (53974-54005). **There is no separate executor site:** `deploy_via_vial` survives only in comments, and `apply_vial` serves both worlds. Also needed: its four callers (TS 95706, 95849, 96112, 96178), which pass only `tutor_target`, and the replay record at TS 89113, which would otherwise lose the pin. |
| 2 | corrected | Both exits call it; the graveyard search and board walk have no gate. Two decks have an Athreos (Gods, Accomplished Alchemist). **The flag also needs a line in the rules merge** (`GoldFishRunner.cpp` ~2866-2873), not only the stamp. The coin-mark erase must stay first, as the report says. E10 in merged-inefficiency covers another part of the same death path. |
| 3 | corrected | Ungated walk confirmed; Puresteel is the only card with the parameter; ten current decks run Greaves. Nine TS sites counted. Same merge line needed as in 2. "Greaves alone" holds for eight: Boars also has Loxodon Warhammer and Jumbo Cactuar has Chariot of Victory. In the pairwise loop only 57009 is in the inner loop; 57000 runs once per host and equipment. |
| 4 | confirmed | 71553-71601 does everything listed, including `copy_printed_name`. The shared helper fires leave triggers inside the loop; the drain re-finds each card by number, so that is safe. |
| 5 | corrected | The engine tests are loose as described. **But the viewer cannot reach it:** Lavamancer's prompt falls to `CollectDamageTargets` (`main.cpp` 9720 onward), which calls `BurnPermanentTargetLegal` (4653), and its answer replaces the plan's target (22856-22865). Only the unpruned audit can apply an illegal target. In human play the menu merely lists rows that are then re-asked. Lower it to a consistency fix. The preselection remark is right. |
| 6 | corrected | The missing fields are real. Corrections: `RemovalSelfTargetFoldKey` already includes `damage` but not `ring_bearer`; it adds the card number when `declared_attack_member` is set (72553), which would end this fold if the stack-rules mode is ever on for this deck (off today). The Raubahn pin is a RANK (`attack_attach_choice`), so a split class shifts ranks: play may move in Colossus Hammer. |
| 7 | corrected | Compared all seven rows. Rows 1 and 4 are exact. Row 6 saves less than 15 lines: `CanAttachEquip` returns only a bool, so `ApplyEquip` must still find the Equipment, and calling the predicate first adds a second board walk per attach. Return the pointers from one helper instead. Row 3 also differs in the controller test. Row 5: the Dragonstorm walk exiles lands as it goes, with the same end order. |
| 8 | confirmed | All nine blocks read; each sits above the wrong function. The duplicate declaration (18521, 21468) is real. |
| 9 | confirmed | Unite the Coalition is the only instant or sorcery in Five Colour. The life mode is dropped from the search by `MTG_SKIP_INERT_LIFEGAIN` (TS 58646), default on. |
| 10 | confirmed | `kFirstOppSpawnNumber = 500000` (`GameState.h` 548). |
| 11 | confirmed | 22267-22271 against 21163-21177. The damage path also leaves attachments and skips the devotion refresh. |
| 12 | corrected | The two tests differ, **but it does not show today.** During a main the executor merges staged cards into the hand (`AIEngine.cpp` 4796), and neither Devil deck (1 Drop Burn, Modern RW Burn) has a card that stages. Tidy-up only. |
| 13 | corrected | Real. Three callers are missing from its list: `main.cpp` 307 and 1411, and 68779. All bind to `std::optional<Card>` and need the new type. 72121 must keep a copy (exile changes afterwards), and so should 49383, which passes the card into a cast. 72045 only reads and does not need one. |
| 14 | confirmed | Sampled 16421, 16480, 22147, 22947 and 16586-16610. The colour counter is documented as a proof that the feature runs, so removing it is a choice, not dead code. The first review already lists it. |

## 2y

| Id | Verdict | Evidence and correction |
|---|---|---|
| 1 | confirmed | 27406 clears the pin, 27430 takes the front, and candidates with net 0 stay in the list. TS 119112 discloses it. Giants holds two. A second pin should be fanned only where two Flingers can attack, or plan counts multiply. |
| 2 | confirmed | Ranks, tie, and the unlisted Seahunter (4 copies) all read. The switch is default ON (`EngineFlags.h` 122) and TS 125943 then skips the fan. Two more rules sit in the same core code: a lone Prophets always declines (24369-24373), and with other Merfolk it never declines. Show the USER those with the order. The commit has no body and I found no design document that states the order. |
| 3 | confirmed | Byte scan of `src`, `tools`, `scripts` and `test`: only 27877, 27878 and TS 167716. |
| 4 | confirmed | The named branch (23162-23178) calls neither `FireSacrificeWatchers` nor the detach. `SacrificePermanentAt` handles Unearth, watchers and detach. |
| 5 | confirmed | Both full forms and all five short forms read. 45330 uses `mix_doom`; 26604 and 71701 use the cast-trigger key. The saving of 70 lines is on the high side. |
| 6 | corrected | Facts right (one-sided pairing is possible; the dominance comment is too strong; the liveness test builds a list). **The proposed key is not equivalent:** `LandfallTargetFoldKey` refuses to fold any damaged, pumped or animated body, while the present code compares whole objects with the defaulted `operator==` (`Permanent.h` 1111), which picks up new fields by itself. Keep the comparison and add the pairing test. The early-exit liveness test is worth doing. |
| 7 | confirmed | The four parsers are identical apart from the prefix. |
| 8 | confirmed | Table checked at all five sites. The ring gap is harmless while control stays changed: `IsRingBearer` compares the stored controller (`Permanent.h` 1138). |
| 9 | corrected | The missing legend rule and toughness sweep are real, and Ghalta is the only legendary creature in Stompy Surprise. The cited later check is at the beginning of combat, before attackers, not end of turn (`GameEngine.cpp` 1813, TS 99345). |
| 10 | confirmed | One call at 27658 for any count; the erase loop does not detach. The shared destroy code loops. |
| 11 | corrected | Same finding as x-5. "Only a person can meet this" is wrong: the prompt filters such targets. |
| 12 | confirmed | None of the eight parameters is read by the function. Their only cards are in Stompy Surprise, Martyr Lifegain, Sea Creatures, Boars, Creature Burn, Donate, Spirits, Five Colour, Prevent Damage and Extra Turns; no Goblins or Fungus card. |
| 13 | confirmed | The core test runs before `ActivateRevealTopAtUpkeep` in the executor (`AIEngine.cpp` 2315-2321). The same claim is repeated in `DecisionProvider.h` 3571-3573; fix both texts. |
| 14 | confirmed | Sampled six sites. Correction to one: 27397 also feeds the human prompt, so build it for the chooser too. |
| 15 | confirmed | All four blocks and the (d) text read. `TurnSeq()` is what 27770 compares. |
| 16 | corrected | Land drops: a **tenth** site, TS 173193 (a debug dump). The two hash finishers match. Lodge: part of the target question was done on 2026-12-06 (`lodge-untap-target-choice.md`, "Perfect retoken"), so read that document first. Loops sampled, not all 17 timed or compared. |

## Not checked
No timing claim could be tested. Line savings are the reporters' estimates unless corrected above. For y-1, I did not measure how often two Flingers attack together.
