# Suspected bugs, merged and ranked

Read-only review of the snapshot in `build/scratch/review2/tree`. Nothing was compiled, run or changed. This page joins 88 bug findings from
36 area reports with 172 from a third pass, which read the code the second pass had skipped: 260 findings in all. The checkers' corrections are applied, and refuted claims are left out.

**How to read it**
- **Files:** TS = `src/ai/TurnSolver.cpp`, DP = `src/ai/DecisionProviders.cpp`, AI = `src/ai/AIEngine.cpp`, MP = `src/ai/ManaPayment.cpp`,
  SE = `src/core/SpellEffects.cpp`, SE.h = `src/core/SpellEffects.h`, GR = `src/runner/GoldFishRunner.cpp`,
  EK = `src/analyzer/ExhaustiveKeep.cpp`. Other paths are written out.
- **Source:** the report and item number, for example `safety-1` is item 1 of `out/safety.md`; the checker's note is in `out/safety.check.md`.
- **(3rd pass)** marks what is new. Those reports are in `out3/`: `TurnSolver_cpp_9y-1` is item 1 of `out3/TurnSolver_cpp_9y.md`, checked in `out3/TurnSolver_cpp_9.check.md`.
- **Play:** *yes* = fixing it can move games of current decks. *rare* = only in an unusual board or deck. *no* = byte-identical for valid input.
- **Size:** lines touched, estimated. **Effort:** S = one small edit, M = several sites or an A/B, L = a project.
- **Latent** = the code is wrong, but nobody found a current deck or game it hurts.
- **Ranks:** items 11 to 14 were 7 to 10 on the last page. In section 3, "was" gives the old rank.

## 1. Summary

1. **Eleven decks' rules (twelve with Shrines) ask a card in hand or library for its type, and the answer is always "none".** Such cards are built from a name only.
   Rules you approved are therefore not in force: part of the Coin Flip discard order, the burn scry rule, "Island after two Forests" for Living Wish.
   Some legal lines are never offered. This is still the best fix on the page, and the third pass added eleven code sites.
2. **Four new bugs hide normal lines at every budget** (3rd pass):
   - different lands are treated as one in eight decks, so one of the two cannot be played;
   - Kithkin cannot cast Figure of Destiny and upgrade it in the same main phase;
   - on very wide boards, card groups dropped for size are never searched again;
   - Mirrorwing refuses sensible Gold Rush casts.
3. **Burn's depth-0 play got slower and the slower games are in ground truth.** The one-applier change dropped a land-timing rule:
   26 of 2,000 games slower, none faster. The cause is likely, not proven.
4. **Several tools can lose data or settings without an error.** The final keep-table write truncates its only copy. A plain re-analysis
   overwrites the deck profile. `--log-dir` can empty a directory. `regression.sh --accept` can accept an aborted run.
5. **Some measurements can be wrong without a warning.** A misspelled manifest key is ignored, and so are some removed flags.
6. **Fixed limits hide lines at every budget,** against the 2026-10-06 rule. Section 3.3 lists the new ones. Most rarely bind. Count first, then fix.
7. **Several discard and order rules do not do what you approved,** or end in ties (3rd pass): Dragons, Pirates, Snow, Stompy, Walls, Mirrorwing. See sections 3.2 and 8.
8. **Rules bugs cluster in one place:** copied "this permanent leaves the battlefield" code. One helper fixes most of them.
   It is already item 2 of the first review's `rules.md`; this page now adds about 35 sites.

Most other engine items are latent. **No item here comes with a replayed failing game.** The Burn numbers come from comparing committed
ground truth. Everything else is from reading the code, so reproduce before you fix.

## 2. The top items (each re-checked in the code, for this page or the last one)

| # | Bug | Where | Play | Size | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| 1 | Type and cost read from a hand or library card that has only a name | DP 35787, 36183, 36318, 34378 and many more | yes | ~60 | low | S per deck + A/B | DecisionProviders_cpp_3-1; **(3rd pass)** DecisionProviders_cpp_1x-1, DecisionProviders_cpp_1x-2, DecisionProviders_cpp_1x-3, DecisionProviders_cpp_3x-1, DecisionProviders_cpp_5x-1 |
| 2 | Burn lost its held-land rule at depth 0 | `src/ai/DecisionProvider.h:2928`, DP 19392, AI 5712 | yes (d0) | ~10 | low | S to test | ai_rest-1 |
| 3 | The last step of a generation truncates the only raw table | EK 6888-6912, 7036, 1523 | no | -60 | low | S | analyzer-1 |
| 4 | **(3rd pass)** Different lands share one signature, so only the first in hand can be played | TS 129212-129446, 129592-129634 | yes | ~30 + test | low | S-M + A/B | TurnSolver_cpp_9y-1 |
| 5 | Re-analysing a deck overwrites its profile | `src/analyzer/main.cpp:1011-1039, 1076-1091`; `scripts/analyze_deck.py:486-500` | no* | ~50 | low | S-M | analyzer-3, scripts_a-2 |
| 6 | **(3rd pass)** Figure of Destiny cannot be cast and upgraded in one main phase | TS 112586-112673; table 40244-40287 | yes | 2, then -40 | low | S + A/B | TurnSolver_cpp_8y-1 |
| 7 | **(3rd pass)** Groups dropped by the plan-space cap are never searched | TS 67935, 68024; hosts 151979, 162089, 163347 | yes | ~60 | medium | M-L | TurnSolver_cpp_5y-1 |
| 8 | **(3rd pass)** Mirrorwing's gate refuses sensible Gold Rush casts | DP 41560-41688; TS 51294 | yes | ~15 | medium | S + A/B | DecisionProviders_cpp_3y-1 |
| 9 | Donate cannot play a nonfetch land while Brainstorm is castable | DP 90085-90103 | yes | ~20 | medium | M | DecisionProviders_cpp_6-2 |
| 10 | Unknown manifest keys and batch arguments are ignored | `src/runner/BatchRunner.cpp:827-1135`; `src/main.cpp:13801-13811` | no | ~40 | low | S | runner_main-3 |
| 11 | "Reserved source" bits wrap on boards over 64 permanents | SE.h 70890; SE 4863 and seven more; TS 85880 | rare | ~12 | low | S | safety-1 |
| 12 | `--accept` can promote an aborted run | `test/regression.sh:177, 286-290, 439-466` | no | ~20 | low | S | scripts_b-9 |
| 13 | Echo can be charged on the turn the creature is cast | AI 4811, 2231; `src/core/GameEngine.cpp:1701` | rare | ~5 | low | S | exec_vs_rollout-1 |
| 14 | `--log-dir` can delete every file in its directory | GR 1157-1194, 1423-1427 | no | -45 | low | S | runner_main-1 |

\* It changes the profile a later run reads, which can change play or generation settings.

### 1. Hand cards are asked for a type they do not have
- **Read:** `DeckLoader::MakePlaceholder` (`src/deck/DeckLoader.cpp:160`) fills in only the name, and GR 2969 copies those cards into the library.
  So `c.IsLand()` on such a card is false. The comment at SE.h 57-72 says exactly this and gives the correct accessor, `ZoneCard(c)`.
- **What goes wrong:**

| Site | Effect |
|---|---|
| DP 35787, Coin Flip discard | No land gets its rank (860 / 830 / 600 / 100). Every land falls to the default, 300. A needed land is discarded before Krark (400), and a surplus land is kept over a dead Chance Encounter (60 or 250) |
| DP 36183, Coin Flip route | The land drop is never counted, so a go-off that needs it is refused |
| DP 36318, Coin Flip route | The route never tries playing a land first |
| DP 34378, Buyback | Utopia Sprawl is refused with Birds in hand, even when this turn's land would host it |
| DP 80770, Midrange Burn | A paid Fireblast that needs this turn's land is pruned |
| DP 86209, Blood Sun discard | The three-land floor never applies |
| DP 10077, 10172, Extra Turns discard | The land rules never apply |
| DP 83257, 83932, Maze's End | The rule sees no land in hand |
| TS 55686, "each player sacrifices a creature" (Fleshbag Marauder) | A creature still in hand is never offered as the victim, though the comment says it is |
| SE 4627, MP 13313, colour order | The tie-break on the colours in hand is always zero |
| DP 67267, Shrines | Safe side only: a weaker proof, not a wrong one |
| DP 3252-3331, burn scry, six sites **(3rd pass)** | Creature Burn and Midrange Burn. Lands in hand are never counted, a looked-at land is always kept, and lands are ordered as free spells. The order is a prune: with the land goal met, "Bolt, then Mountain" is never offered |
| DP 68692-68695, Living Wish, Accomplished Alchemist **(3rd pass)** | Forests in hand count 0, so your "Island after two Forests" rule fires late |
| DP 34846, Buyback discard and put-back **(3rd pass)** | A Forest in hand is not seen as a coming host, so Utopia Sprawl loses its early accelerator place |
| DP 32671-32672, Spirits **(3rd pass)** | Flooded Strand never counts as black access for Lingering Souls. The loop can only answer "no" |
| DP 6101-6103, Keep Mana **(3rd pass)** | Exploration ranks as useless for Ulamog's forced targets, even with a land in hand |
| DP 4053-4060, Stuffy Doll **(3rd pass)** | Spiteful Sliver in hand (four copies) is never seen as a reflector; the other reflectors in hand count with 0 power. This is a prune |

- **Fix:** `CleanupDiscardIsLand(c)` (SE.h 666) or `ZoneCard(c)` at each site. Subtype tests need the definition card too (DP 34378, 34846, 32671, 68692), because
  `CardHasSubtype(Card)` has no fallback. For Keep Mana, `HandHasLand` (DP 6855) is already correct. For Stuffy Doll, set `probe.card = d->card` and keep the number.
- **Reproduce:** a unit test whose hand holds name-only cards. `test_coin_route.cpp:52` uses full definition cards, which hides the bug; so do the tests for burn scry,
  Keep Mana, Stuffy Doll and Accomplished Alchemist. `DeckLoader::MakePlaceholder` is private: make it public for tests.
- **Prevent:** run the scan described in `docs/design/placeholder-card-reads.md` as a script check. The 2026-10-29 audit was one-off, and at
  least the Coin Flip route site was added after it. The review's scan covered range-for loops only, so expect a few more indexed reads.
- **Do each deck as its own play change.** The three-land floor and the discard ranks are your rules, so the fix puts them into force.
- **Burn scry only:** the fix also makes the land half of `MTG_BURN_SCRY_FIRM` (off) fire more often. That lever lost seeds 251 and 436 at depth 8 with no budget. Replay those two; if they still lose, delete it.

### 2. Burn at depth 0
- **Read:** four provider hooks have no caller left: `HeldDropOpensDrawContinuation`, `PostDrawKeepLandName`, `HoldDeferredDropForLethal`,
  `HoldDeferredDropForFurtherDig`. AI 5712-5713 says the Burn one was "not ported ... (Solve plays its own drop)". AI 6641 and the comment
  above DP 19392 say the depth-0 solve plays no land. Both cannot be right.
- **Checker's count from ground truth around commit `f5d834e63`:** Burn smoke d0 17 of 1,000 slower, regression d0 9 of 1,000 slower, 0 faster in
  either. Treasure Hunt: 3 slower and 11 faster over the same two cells. The two Burn d5 cells checked did not move.
- **Reproduce:** Burn smoke d0, seed 1001, games 52, 62, 112, 135, 137, 168. Replay with the held land played before Light Up the Stage's continuation.
- **Fix:** if they recover, restore that hook. The two Treasure Hunt holds look covered (`test/unit/test_th_held_drop.cpp` pins the lethal one),
  so those hooks may then be deleted. This is part of your Burn order work; the choice is yours.

### 3. The final keep-table write
- **Read:** EK 6888 writes the raw table safely (temp file, rename, retries). EK 6912 then deletes the journal. EK 7036 calls `WriteRawSidecar`,
  which opens the **same path** with a truncating `ofstream` (1523) before it builds the text, and never checks the write.
- **Effect:** a full disk, a lost mount or a kill in that window leaves neither a raw table nor a journal. Days of compute are at stake.
- **Fix:** build the complete version once and write it with the safe writer, before the journal is removed. The merge output (EK 8161) needs the same.
  The first safe copy lacks `play_digest`, so keeping only that one is not enough.
- **Reproduce:** on a tiny generation, make the second write fail (read-only file or full test volume) and look at what is left.

### 4. Different lands treated as one (3rd pass)
- **Read:** hand lands with the same `land_sig` form one group, and only the group's first card in hand order becomes a land drop, unless a card has a `land_bonus`. The signature is a hand-kept list. It never reads
  card types, basic land types, the cost of cycling (only "has cycling"), or the land-search fields. The same defect was fixed twice before (`docs/design/land-signature-completeness.md`).

| Deck | Lands treated as one | The difference |
|---|---|---|
| Modern Auras | Forest, Dryad Arbor | Arbor is a creature and makes no mana the turn it is played |
| Kitty Equipment | Plains, Ancient Den | Den is an artifact and counts for metalcraft |
| CMC Burn | Krosan Verge, Myriad Landscape | two different searches |
| Galadriel | Zhalfirin Void, The Grey Havens | Havens also makes colours, and is legendary |
| Mill | Island, Oboro | Oboro can return to hand for another landfall |
| Treasure Hunt | Lonely Sandbar, Remote Isle | cycling costs {U} against {2} |
| Minotaur, Soldiers | Cavern of Souls, Unclaimed Territory, Secluded Courtyard | Cavern's colours need the chosen type |

- **Effect:** while the other land is held, the second cannot be played at any budget. Worst case: Dryad Arbor hides the Forest that would pay for a one-drop.
- **Fix:** add the missing terms to the signature. **Do not use `land_bonus` for Oboro or The Grey Havens:** it replaces the plain land. That would hide the Island that Drowned Catacomb needs, or
  the Void beside a second legendary Havens. `land_condemned` (129532) gets the same signature, so test it too.
- **Prevent:** a test over every pair of lands that fails when two differ but share a signature. `test_bloodsun_suppression.cpp` is a ready base.
- **Reproduce:** one fixed hand per row; the second land must appear as a land drop.

### 5. Re-analysis overwrites the deck profile
- **Read:** with no mode given, `mtg-analyze` writes `<deck>.profile.json` from an empty profile. `analyze_deck.py` runs it that way (step 6) and
  only then "merges" scores into the file that was just replaced. The C++ writer never writes `value_play`.
- **Effect:** the documented command drops hand-set mulligan rules and the generation settings. The checker counted 48 committed profiles with a
  `value_play` block. A mistyped option, such as `--gen-mulligan=fast`, falls into the same mode with no message.
- **Fix:** merge at the JSON level: read the old file, replace only the computed keys, write a temp file, rename. Reject unknown options and missing
  values. Repairing only the Python `except: pass` leaves the loss in place, and so does "load, change, save" in C++.
- **Reproduce:** copy a deck folder to scratch, run the analysis, compare the profile before and after.

### 6. Cast Figure of Destiny, then upgrade it (3rd pass)
- **Read:** two lists must agree. `CollectActivationKeys` (the table at TS 40244) knows Figure's three upgrade costs. `CardHasPostEntryActivation` (TS 112586), which decides which plans get a searched
  continuation, does not, although its comment says it must be the superset. The base plan never applies this continuation by itself.
- **Effect:** "cast Figure, pay {R/W}, it is a 2/2 for good" is a normal turn-2 play, and it is not offered in the same main phase. **Kithkin** loses it. Creature Burn has a second main phase and can upgrade there.
  `target_pump_cost` (Nylea, in Gods and Jumbo Cactuar) is missing too.
- **Fix:** add `figure_two_cost` and `target_pump_cost` (2 lines). Then share one table: Pyrohemia, Slimefoot, Khalni, Flinthoof and Stromkirk Condemned were each added by hand after the same miss.
- **Reproduce:** turn 2, two lands, Figure in hand, `--depth 8 --budget-ms 0`; look for a 2/2. How much it changes results is not known.

### 7. Groups dropped by the plan-space cap (3rd pass)
- **Read:** low-ranked card groups are dropped for two reasons: more than 12 groups, or more than 262,144 combinations. The drop is stored as a count (TS 68024). All three hosts then start their later
  waves at the 12-group cap, not at the first dropped rank.
- **Effect:** with 10 groups cut to 6, the waves ask for ranks 12 to 15, which do not exist (67935 returns), so ranks 6 to 9 are lost. With 14 cut to 6, plans that need a rank from 6 to 11 are lost. The comments promise the opposite.
  Melira Pod boards are over the cap.
- **Fix:** store the first dropped rank and start there. Each inner call can have its own value. `base_n` (67967) needs it too.
- **Risk:** at unlimited budget a later wave has no size limit. Starting it earlier brings back the multi-gigabyte lists the cap was added to stop. Walk the waves in bounded pieces, and measure memory first.
- **Reproduce:** one Melira board at budget 0 with `MTG_GROUP_WAVE_PROBE=1`: waves are counted while `enumerated` stays 0.

### 8. Mirrorwing's Gold Rush gate (3rd pass)
- **Read:** `TrickCastSensible` decides whether Gold Rush is offered at all, in search, playouts and depth 0. It dates from the first list and misses four things in today's:
  - token attackers count 0 power, because tokens have no card definition (`if (d && ...)`, DP 41577);
  - Frontline Heroism is not treated as a copier (41571);
  - Zada or Heroism cast in the same plan is not considered;
  - the damage ceiling ignores Fortifying Draught, Ancestral Anger and Oracle's Restoration.
- **Lost line (worked by hand, not replayed):** 7 mana, no attacker, hand of Zada, Heroism and Gold Rush. "Heroism, Gold Rush on her Soldier, then Zada with two lands and two Treasures" casts all three. The gate refuses it.
- **Fix:** drop the `d &&`; allow the cast when Heroism is live, or when a held magnet or Heroism is payable with it; count the three pumps. The gate already opens under `MTG_UNPRUNE=treasuretrickcast`, which gives an easy comparison.
- **Same fault:** `XCandidates` (DP 43900) skips token attackers; only the archived v2 list has that card.
- **Test:** the board above, and Heroism with two untapped Soldiers and 3 lands, hand of Gold Rush and Elvish Mystic. Do it in the same A/B as the cast-order question in section 8.

### 9. Donate's land refusal
- **Read:** `LandPlayOffered` returns false for every nonfetch land while an unstaged Brainstorm is in hand and an untapped permanent makes blue. There is no budget
  test. The lever is default ON.
- **Effect:** with three lands and Brainstorm, "land, then a four-drop" (Illusions of Grandeur, Abyssal Persecutor) cannot be found at any budget. It also
  conflicts with `docs/design/donate-cast-ability-order-2026-12-10.md:60`. The greedy playout ignores the refusal, so search and playout differ.
- **Fix:** make "Brainstorm first" an order rather than a refusal, or refuse only when the extra land makes no other spell castable.
- **Reproduce:** a scenario with that hand at `--depth 8 --budget-ms 0`.

### 10. Silent manifest typos
- **Read:** an unknown name inside `"flags"` throws. An unknown top-level key (`"detph"`, `"budget-ms"`) is never looked at, so the job plays at the
  default and reports a normal result. The `--batch` command line drops unknown arguments too, or takes one as the manifest path.
- **Fix:** one table of accepted keys, an error for the rest, and a `_` prefix for driver notes. Two test scripts still write the old
  `lookahead_bottoming` key; clean them up or allow it. **Reproduce:** a one-game job with `"detph": 1`.

### 11. Reservation bits past slot 63
- **Read:** the mask has one bit per battlefield slot. Nine readers use `1ull << i` or `i & 63` without a guard, so a hold on slot 6 also holds slot 70.
- **Worst case:** TS 85880-85889 builds a mask and says a slot past 63 "stays in the bound". The reader at SE.h 70890 removes it instead. The bound
  can then be too low, and a payable line is refused as unpayable.
- **Fix:** one helper, `i < 64 && ((mask >> i) & 1)`. Start with SE.h 70890. **Reproduce:** a unit test with 71 permanents and a hold on slot 6.
  Fungus boards have reached 364 permanents.

### 12. Accepting an aborted run
- **Read:** the results file is emptied at the start of a run, and accept checks only that it exists. Accept then also installs that run's binary as the
  baseline. An old `.diff` is copied along and never removed. There is no lock, so two runs of a tier in one checkout share files.
- **Fix:** refuse an empty results file; take a lock; write the header from `mtg.run.meta`; delete the stale `.diff` both in the log
  directory and in `logs/snapshots/`. With `--both --accept` the parent must not hold the lock.
- **Reproduce:** in a scratch checkout, abort a tier, then run `--accept`. It should refuse.

### 13. Echo on the wrong turn
- **Read:** `TakeTurn` resolves echo at the head of every first-main pass and skips only permanents already marked resolved. A second pass exists. A creature cast
  in the first pass is not marked, so the second pass charges it at once. It is due at your next upkeep. The rollout does this correctly.
- **Side effects:** it also empties the mana pool and clears the choice stored for the next upkeep.
- **Decks:** Goblins, Creature Burn, CMC Burn, Donate; mostly their depth-0 rows. Not shown to happen in a suite game.
- **Fix:** skip permanents that entered this turn, in this backstop call only.
- **Reproduce:** cast Mogg War Marshal, force a second first-main pass, and expect it to be still there with no mana spent. Or count echo payments on `entered_this_turn` permanents.

### 14. `--log-dir` clean-up
- **Read:** the clean-up groups files by a `run_` prefix. The logs are named `<date>_<time>_<seed>_game_N.json`, so every regular file falls into
  one group. Above 500 MB the whole group is deleted, including the logs just written. Subdirectories are safe.
- **Reach:** the play-server and reference paths never call it, so your references are not exposed.
- **Fix:** delete the clean-up. **Reproduce:** in a scratch directory, lower the cap and add an unrelated file.

## 3. Next: engine bugs that can change play or hide a line

### 3.1 Ranked

| Rank | Bug | Where | State | Fix and how to check | Play | Size / effort | Source |
|---|---|---|---|---|---|---|---|
| 15 | **(3rd pass)** World War Hulk. Chapter I never offers the first creature in hand when a later one scores better, and stops at three names. Chapter III doubles power without the lord bonus | TS 121850, 121867; SE.h 64422-64463; SE.h 64987 | Real, re-read in the code. Stompy Surprise only: 2 Hulk, 4 Elvish Archdruid. An Elf with two Archdruids goes from 3 to 4 power instead of 6 | Emit every rank plus the decline, no limit of 3. Double `CombatPowerOf`; for toughness add lord, Aura and Equipment bonuses, reading both values before writing. Test with three candidates, the best not first. Replay the saved references | yes | ~10 / S + A/B | TurnSolver_cpp_9x-1, SpellEffects_h_5x-1 |
| 16 (was 11) | Opponent creatures killed by the team debuff, the ping on entering, the mana-value damage spell and Garth's Terror do not "die": no death event, attachments not cleared. Terror also skips the "opponent's creature died" watchers | SE.h 17714-17728, 17872-17889, 16450-16488, 20120-20144 | Real; cards are in Creature Giving, Black Drain, Goblins, Five Colour | Use the shared destroy pair. Test: kill a spawn with each, then check `creature_died_this_turn` | yes | S once the helper exists | SpellEffects_h_2-2; more sites **(3rd pass)**: Ravenous Chupacabra SE.h 37428 (SpellEffects_h_3x-8), counter pings and fights 47643, 46237 (SpellEffects_h_4x-6, latent) |
| 17 | **(3rd pass)** With a Treasure out and no untapped depletion land, the payer never keeps only some of the mana creatures: it goes from "keep all" to "keep the Treasure, all may be tapped" | TS 81834, 81846, 81863-81876 | Real. The same fault was fixed for depletion lands (`MTG_HOLD_PARTIAL_DEPL`). Mirrorwing only; `SpendOneShotsFreely` already clears the hold on live copy turns | Run the block at 81834 for one-shot sources too, and skip the later loop then. Test: Treasure, two mana creatures, a bill that needs exactly one | yes | ~10 / S + A/B | TurnSolver_cpp_6x-1 |
| 18 | **(3rd pass)** Aether Vial puts Phantasmal Image in and copies the provider's first choice, with no search. A cast Image is searched | TS 89047, 56106; compare 53974-54005; SE.h 16538-16556 | Real engine-side pick, recorded in `analysis-Merfolk.md:90`. Merfolk | Carry the copy target on the Vial action, through the four callers of `apply_vial` and the replay record at 89113. One Vial variant per candidate | yes | ~30 / M | SpellEffects_h_2x-1 |
| 19 | **(3rd pass)** A second attacking Surtland Flinger always sacrifices the top-ranked creature, even for no gain, and cannot decline | SE.h 27405-27431; TS 119112-119220 | Real, and disclosed in a comment. Giants holds two. How often both attack was not counted | Make the pin a list, one entry per Flinger, like `scripted_prophets_sac`. Skip an entry whose source has gone | yes | ~40 / M | SpellEffects_h_2y-1 |
| 20 | **(3rd pass)** Extra Turns: the first plan that uses Myriad Landscape is returned unscored, before the check for a win this turn | TS 159379-159395; hook DP 9806-9822 | Real greedy pick with search depth left, re-read. On by default. The comment claims a trial that does not exist. The main search still sees every line; this acts in the fallback root and nested playouts | Keep all Myriad plans and the idle pass and score them. At the least, move the block below the win check | yes | ~15 / S + A/B | TurnSolver_cpp_11y-1 |
| 21 | **(3rd pass)** Extra Turns: below seven mana, main 1 drops every plan that casts something and plays no land, if any plan plays one | TS 130901-130917 (`MTG_ET_FORCE_EARLY_LAND`) | Real at every budget. The idle pass is **not** lost: the hosts add it back. The rule is in the deck document, without a recorded approval from you | Move it to the provider as an order. Compare on and off at `--depth 8 --budget-ms 0` | yes | ~15 / S + A/B | TurnSolver_cpp_10x-1 |
| 22 (was 12) | Destroyed noncreature permanents skip leave triggers, graveyard triggers and board refreshes, on seven paths | SE.h 24929, 26186, 26990, 21022; also 15970, 17530-17576 (Terastodon), 18271 (Extraplanar Lens) | Real; no changed game shown. The Oblivion Ring example is latent | Shared pair at 25383 / 25419; model at 25793 | rare | -100 / M | SpellEffects_h_2-1; more sites **(3rd pass)**: SE.h 7148 (SpellEffects_h_1x-9), 47539-47569 (SpellEffects_h_4x-5), 35107, 36100, 36923, 37888 (SpellEffects_h_3x-8). `SacrificePermanentAt` is wrong for noncreatures: it fires creature-died watchers. Extend `SacrificeSourceAsCost` (49268) |
| 23 (was 13) | The main-2 plan memo stores plans chosen under a budget cut. Main 1 and the greedy memo refuse to, the latter after a real failure | TS 163818-163937; compare 164118, 72858 | Suspected; harm not shown | First compare against a fresh unlimited solve, split by truncated entries. Then use main 1's store rule and record budget binds | yes | 40 / M | TurnSolver_cpp_12-1 |
| 24 | **(3rd pass)** Five sparse-ladder decks can take the first pass's bound from another game on the same worker, matched on the seed only | TS 155308-155326 | Real; the comments record a Beasts case. Beasts, Maze's End, Merfolk Turns, Treefolk, Walls. No win is lost, but cost and later passes can depend on scheduling. Repeats item 1 of the first review's `search.md` | Require the game generation **and** the turn, as the other decks do. First check: d3 and d5 jobs of one seed set, at one thread and at many | yes | -10 / S + A/B | TurnSolver_cpp_11y-2 |
| 25 (was 14) | A haste Equipment is offered only the top 1 host (2 for the Equipment deck) at any budget | TS 57193, 57289 | Real. The rider cap of 3 rarely binds | Offer the rest in a later wave. Keep your one-host and consolidation rules. Mainly Five Colour | yes | 20 / M | TurnSolver_cpp_4-2 |
| 26 | **(3rd pass)** The attack projection cache ignores a life-gain sacrifice, so one subset can get another's answer | TS 19968-19990, 20162-20167 | Real. Martyr Lifegain, Lifegain Heliod, Accomplished Alchemist. Decides play only at depth 0 and in playouts | Flag a self-sacrificing life outlet at 19984. Test both subsets in both orders through one context | yes | ~6 / S | TurnSolver_cpp_2x-1 |
| 27 | **(3rd pass)** The largest payable X is worked out in twelve different ways, and several ignore mana made in the same plan | TS 51522-54197 (twelve branches) | The differences are real; no lost game shown. Best live case: Green Sun's Zenith in Jumbo Cactuar ignores land Auras cast first; next, Zenith in Walls. Jumbo's `PutTargetPolicy` reads mana before the Aura too | One `XBudget` helper that over-counts and lets the payment check reject. Start with Zenith. The same helper replaces Twinflame's ceiling (latent, TurnSolver_cpp_4y-6, TS 54509) | yes | -100 / M | TurnSolver_cpp_4y-1 |
| 28 (was 15) | Nicol Bolas -2 offers only the highest-power creature, though the comment says it is searched | TS 57919-57956 | Real engine-side pick | One action per distinct creature; also remove the second value gate (`ev <= 0`). Keep the viewer's single action | rare | 25 / S | TurnSolver_cpp_4-3 |
| 29 | **(3rd pass)** Activations of a permanent cast this turn open only at the first breakpoint of a plan | TS 98225-98266, 98571 | Real. The reason given is an executor that no longer exists | Use `bp_seen == 0`, or `bp_all`, or `BpChoiceAt >= 0`. Leave the shadow counter, and record `g_bp_seen_latent`. **Replacing the test outright, as first proposed, is unsafe.** Rerun Dragonstorm gi117 at budget 0 | yes | ~10 / M | TurnSolver_cpp_7y-1 |
| 30 (was 16) | A bounce land put in by Crop Rotation does not bounce a land | SE.h 65527, 69665 | Real, already recorded. Creature Giving only | Pass `true` at this call and drop the Lotus Field patch. Do not change the default | yes | -10 / S-M | SpellEffects_h_5-1 |
| 31 | **(3rd pass)** "Should this mana creature attack?" is searched only in the main loop. Four later loops (breakpoint, group and Revelation waves) never try holding it back | TS 151338-151552; missing at 151054, 151862, 152044, 152154 | Real; frequency unknown | Count contested states in those loops, then share one "score combat, both ways" function | yes | M | TurnSolver_cpp_11x-1 |
| 32 (was 17) | Lines of 8 or more casts are tried only with one cast moved, at any budget | TS 17146, 17322 | Real; frequency unknown | Count extra payable lines from the full tree on 8-10 casts (Dragonstorm). These walks are unpriced by your ruling | yes | 20 / S to count | TurnSolver_cpp_2-1 |
| 33 | **(3rd pass)** "Your spells cost less" is also applied to abilities, and counted again for abilities of reducers already in play. The affinity count has the same fault | TS 10642-10810, 10953; 10442-10505 | Real. Wasted offers, not illegal play. Goblins and Dragons hold the cards | One `EntersBattlefield` / `IsCast` test in both helpers. `PutFromHandAbility` carries the put card and does enter. Keep the caller's filter at 81045, or Bronze puts slip in | yes | ~20 / S | TurnSolver_cpp_1y-1, TurnSolver_cpp_1y-2 |
| 34 | **(3rd pass)** The banked mana hold is refused by a list test that is stricter than its own plan test, so a Dragonstorm or Apex cast never gets the option | TS 125466-125620 | Real; rare | Drop the list test, but keep the battlefield facts that `plan_reaches` reads | yes | -50 / S | TurnSolver_cpp_9y-3 |
| 35 | **(3rd pass)** Recorded plan values are stored in walk order but read by list position | TS 149927-149934, 150371, 150577 | Real and live: the order hint rotates the list on Anti-Lifegain and Keep Mana. Worse ordering only | Write by index, not `push_back` | yes | ~15 / S + A/B | TurnSolver_cpp_11x-5 |
| 36 | **(3rd pass)** Fiery Justice counts 10 damage instead of 0 when the lifegain enabler is held but not cast | TS 20890, 54796, 75444, 105552 | Real. Anti-Lifegain with Aria of Flame out | Subtract the gift in the two summing sites when no enabler is live or selected | yes | ~10 / S | TurnSolver_cpp_2x-3 |
| 37 | **(3rd pass)** A creature sacrificed to a token, draw or pump outlet still attacks in the projection | TS 19907-19920, 20045-20080 | Real gap. The Siege-Gang example is wrong: Goblins defers it | Count first. The fix must also handle bursts and same-line victims | rare | ~15 / S-M | TurnSolver_cpp_2x-2 |
| 38 | **(3rd pass)** A continuation's "more Revelation packages" flag can leak to its host | TS 166848-166879, 167460-167476 | Not latent: Blood Sun plays the cards. Likely effect is extra charged waves | One derivation helper for both entry points | yes | -30 / S-M | TurnSolver_cpp_12x-2 |
| 39 (was 18) | Blood Sun narrows menus by the decision's root, but the plan-cache key does not include it | DP 85597, 85906, 86115, 87252, 87287; key at TS 163523 | Latent; no wrong game seen | Override `EnumerationContextKey`. Check with `MTG_BP_ENUM_VERIFY` | rare | 15 / S | DecisionProviders_cpp_6-1 |
| 40 (was 19) | Blood Sun: skipped Revelation X values come back only at unlimited budget. Two Ulamog and target prunes say they are "not a proof" and apply always | DP 86097-86145, 87236-87294 | Real | Put the X values in the existing waves. The other two are your decision (section 8) | yes | M | DecisionProviders_cpp_6-4 |
| 41 | **(3rd pass)** At a turn boundary, a choice's menu size comes from the last inner branch, so later options can be skipped at any budget. Separately, Shrine sizes start at 0 and can divide by zero | TS 145282-145365; TS 145039, SE.h 65783 | Both gaps are real; no deck is shown to lose a line. The crash needs `MTG_SHRINES_TRIGGER_PRUNE` off | Call `ResetShrine()` in the constructor now (one line). For the sizes, start with a debug counter | rare | 1 / S; 30 / M | TurnSolver_cpp_10y-2, TurnSolver_cpp_10y-1 |
| 42 | **(3rd pass)** Seven activations pay mana (Birthing Pod also life) before checking that the source or target is still there | TS 96506, 96535, 96549, 96609, 96629, 97364, 97465 | Real | Check source presence first. Do not use `SacOutletLive` for ordinary outlets: it is a discard-cost test | rare | ~25 / S-M | TurnSolver_cpp_7y-4 |
| 43 | **(3rd pass)** A battlefield position is kept across a payment that can remove a permanent, so the wrong land is animated or an echo is skipped | TS 97424-97436, 100707-100731; AI 2217 | Real; needs a Treasure or eaten creature earlier on the board. The real game retries echo at main 1 | Remember the card number, pay, find it again | rare | ~12 / S | TurnSolver_cpp_7y-3 |
| 44 (was 20) | Recorded casts inside a continuation lose "awaken" and "redirect" when the line is played back | TS 91761-91927, 34805 | Latent. Extra Turns and Morph hold the cards | Two assignments, then one shared stamp function with a test | rare | 2 / S | TurnSolver_cpp_7-1 |
| 45 (was 21) | The Coin Flip route memo is never cleared between games, ignores job flags, and keeps answers from abandoned games | DP 36394-36429; clear list TS 135712 | Real; matters near the work ceiling. Matters more once item 1 is fixed | Clear per game, stash with the other memos, do not store when abandoned. Test: same seed twice on one worker | rare | 8 / S | safety-2 |
| 46 (was 22) | The Elves trial memo has the same fault | DP 88527, 88577 | Real; Wellwisher Elves only by default | Clear it in `ClearPerGameCaches` | rare | 4 / S | DecisionProviders_cpp_6-7 |
| 47 (was 23) | Two win results are stored under a key that is never read for wins, so the work is repeated and the slot is blocked | TS 149643, 149902 | Real; work only | Pass `key_win`, as the other 12 sites do. `g_fs_memo_win_hits` should rise | rare (units) | 2 / S | TurnSolver_cpp_11-5 |
| 48 | **(3rd pass)** The search key omits "stolen this turn", Garth's used names and "this exiled land may not be played" | TS 135916-136980 (136761) | Real omissions; no wrong game shown. Five Colour ships Garth | Fold each only when non-zero. Test: flip each field and expect another key | rare | ~4 / S | TurnSolver_cpp_10x-2 |
| 49 | **(3rd pass)** Fifteen places test `life <= 0` instead of `SelfHasLost` | TS 146982, 147271, 147622, 147733, 147910, 148087, 151168, 151326, 151861, 152043, 152153; 158042, 158235, 158311, 158517 | Real for one case: you gave away Abyssal Persecutor (Donate) and cannot lose. The empty-library case was refuted | `SelfHasLost(s)` at all fifteen | rare | 15 / S | TurnSolver_cpp_11x-2, TurnSolver_cpp_11y-8 |
| 50 (was 24) | Five product caps of 27 variants, a cap of four held creatures and an echo cap apply at any budget. The proliferate one can emit nothing | TS 119370, 119907, 120083, 120289, 121707, 126338, 116561 | Real; comments say current lists do not reach some | Count how often a cap binds; then one helper with a budget-staged tail. Packed pins limit how far | rare | -60 / M | TurnSolver_cpp_9-10 |
| 51 (was 25) | One plan can hold at most 6 pump or reveal-top activations from one source. The same total is also built in several ways | TS 59404, 61680 | Real; needs 14 or more mana | Give each source one family key **first**, then lift the cap. Lifting the cap alone would explode the search. Leave the Jitte cap | rare | M | TurnSolver_cpp_5-2 |
| 52 | **(3rd pass)** A loop-funded team pump offers nothing when the lethal count is above 8 | TS 62024-62025 | Real cap. Accomplished Alchemist in 2HG (30 life, one attacker). The ordinary pump block can probably still reach the kill | Search: emit exactly the lethal count. Human: 1 to 8 plus the lethal count. 2HG ground truth may move | 2HG | 3 / S | TurnSolver_cpp_5x-1 |
| 53 | **(3rd pass)** A list cut down to proven kills still passes the "new cards only" filter and can become empty | TS 165267-165285, 165446 | The path exists (98551 to 98760); no lost game shown. Accomplished Alchemist | Trace with `MTG_BP_NEW_ONLY_TRACE`, then skip the filter for that list | rare | 3 / S | TurnSolver_cpp_12x-3 |
| 54 | **(3rd pass)** Oko's +1 has value filters in the engine: targets with 3 or more power, or unable to attack now, are never offered | TS 58469-58476, 58520 | Real; the comment calls it a policy. Five Colour | Move the filters to a provider hook unchanged. Then measure lifting "can attack now" | no, then yes | S + A/B | TurnSolver_cpp_5x-6 |
| 55 | **(3rd pass)** The list of costs that makes an untap refund worth a re-plan misses team pumps and many others | TS 40088-40115, 40806 | Gap is real. Only Accomplished Alchemist needs it, and its known Ezuri kills are already funded | Run the scenario first (Ezuri, two pumps kill, no Staff). Then share the ability cost table | rare | S-M | TurnSolver_cpp_3y-4 |
| 56 (was 26) | The Alchemist combo route has fixed widths and node caps, also at unlimited budget | DP 71009-71014, 71489-71812 | Two lost lines are in the deck's own ledger | Add width counters; the current stats count only two of the caps | rare | M | DecisionProviders_cpp_5-6 |
| 57 | **(3rd pass)** Copies made by replicate are not tokens, share number 0 and fire no enter triggers | TS 93050-93060 | Real, no known effect today. Slivers | Set `is_token` and a fresh token number, then fire both enter calls. **Do not use `CreateTokenCopyOfCard`:** it doubles, and these copies are not "created" | rare | ~8 / S | TurnSolver_cpp_7x-1 |
| 58 (was 27) | The payment caches leave the searched payment mode and four Worldfire flags out of their keys. A probe can use up two one-shot flags | SE 5035, 6949-7520; MP 19077, 14093, 14140; `src/ai/LinePayProbe.cpp:2144` | One half needs an audit gate that is off; the other is a possible Worldfire effect | Fold them in only when set. Check with `MTG_LINE_PAYER_MEMO_VERIFY=1` on Worldfire | rare | 10 / S | mana-1 |
| 59 (was 28) | The mana pool pays generic costs with any-colour mana before single colours | SE.h 33610-33645; users MP 6214, 6536, 7688, DP 42836 | Real; the MP users are feasibility walks, not the payer that taps lands | Decide with the payment work | yes | S + A/B | SpellEffects_h_3-15 |
| 60 (was 29) | Restricted-Aura candidates are built without their card definition; the twin function records that this misled readers | TS 101562-101582; compare 101710 | Real; effect not traced | Set `a.def`; test Aura decks | rare | 1 / S | TurnSolver_cpp_7-7 |
| 61 (was 30) | Above 64 mana sources the payment search rebuilds lists its caller is using | SE 4768, 4912, 5172-5253, 5664 | Real, already recorded in `analysis-Coin Flip.md:403` | Measure: the obvious fix drops the pruning that keeps those boards tractable | rare | 15 / M | safety-7 |
| 62 | **(3rd pass)** A hand-written rescue for filter lands knows only two pairs of cards | TS 106840-106862 | Not a proven bug: a per-cast payer already covers other shapes, and the rescue may be obsolete | Count how often it fires. If never, delete it | rare | -25 / S | TurnSolver_cpp_8x-4 |
| 63 | **(3rd pass)** Upkeep choices are not searched in the reshuffle search and in `score_gw` | TS 158554, 158975-158981 | Real gap. The two labeller sites (158242, 158331) are playout policy and allowed. The code comment calls it "the USER's call"; no document asks you | Use the shared crossing helper. See section 8 | yes | M | TurnSolver_cpp_11y-12 |

### 3.2 Deck rules that do not do what they say (all 3rd pass)

Best first. Each needs an A/B on its own deck. Orders that need your word are in section 8.

| Bug | Where | Effect or state | Fix and how to check | Play | Effort | Source |
|---|---|---|---|---|---|---|
| **Pirates** discards its most valuable uncastable threat first | DP 46977 | One loop runs forwards over a best-first list. Corsair Captain goes and Kitesail Larcenist stays | Walk it backwards. You gave no order among uncastable cards, so confirm it. The present test still passes; add one | yes | S | DecisionProviders_cpp_4x-2 |
| **Dragons** discard differs from the approved design in four places | DP 48273-48439 | The reducer discount cancels out. Sol Ring is the first surplus rock shed. Lightning Bolt takes Dragon Tempest's slot. The documented Dragon order is missing | Follow `dragons-discard-policy-proposal.md`. It also ranks Mind Stone for the enabler slot, which the code never allows | yes | S-M | DecisionProviders_cpp_4x-1 |
| **Snow** gives draw cards no slot when any other bucket is short | DP 53970-53977 | Against your rule that draw fills whatever remains | Drop the `if` at 53974. Measure held-out: the deck has a keep table | yes | S | DecisionProviders_cpp_4x-3 |
| **Walls** does not count Flooded Strand as a land drop or a colour | DP 31954, 32091, 32280-32316, 32440 | Its `produces` is empty. Contradicts the written policy. The tutor rule also ignores floating mana | One helper: a fetchland is one source with the colours it can still find. Do not change `cards.json` | yes | S | DecisionProviders_cpp_3x-3 |
| **Eldrazi** win projection charges an activation as if the outlet were cast again | DP 73712-73722, 73826-73837; TS 76244-76256 | A real kill can lose its win mark at depth 0 and in playouts. Under-claims only | Let the caller mark which entries are casts. Matching names in hand still errs with a second copy in hand | yes | S | DecisionProviders_cpp_5y-2 |
| **Eldrazi** land-Aura hosts: Azorius Chancery is put last for a reason that is not true, and only two hosts are offered | DP 73649-73675 | Chancery is a sideboard card (Living Wish), so rare. An untapped host can be missing | Delete the penalty first. Then offer the best land plus the untapped ones | yes | S | DecisionProviders_cpp_5y-1 |
| **Melira Pod**: Reveillark never returns two copies of one card | DP 76456 | Two Murderous Redcaps in the graveyard: only one comes back. One Reveillark in the list | List copies, but give the "missing piece" bonus to the first copy only. `LtbEvokeEval` (TS 21458) reads the same list | yes | S | DecisionProviders_cpp_6x-1 |
| **Stompy** extra damage uses the old pump formula | DP 54749-54757; right version 54483 | Misses some kills and credits creatures that cannot attack. Call of the Wild is priced at 3, not 4 (54166) | One helper for both; leave out creatures tapped to pay | yes | S | DecisionProviders_cpp_4y-4 |
| **1 Drop Burn**: the approved Vexing Devil order switches off when Needle Drop is in the plan | DP 81098-81126 | Needle Drop counts as "other damage", though it can never be the first | Exclude cards that need damage first. Using the rule without Skewer is a new rule: ask | yes | S | DecisionProviders_cpp_6x-2 |
| **Treasure Hunt** scry calls 10 lands in hand lethal, whatever the opponent's life | DP 16188 | Wrong at 30 life (2HG is a suite row) and after earlier damage | Compare lands times damage with their life. Guard a missing definition at 16209, 16227 | yes | S | DecisionProviders_cpp_2x-1 |
| **Eldrazi** route: the develop step waits for the dearest creature without checking its colours | DP 59623-59658 | It gives up, though a cheaper creature was castable | Take the dearest creature whose colours can be made; on a stall try the next | yes | S | DecisionProviders_cpp_4y-2 |
| **Eldrazi** route: a failed creature cast leaves its lands tapped | DP 58825-58836 | Against the file's own rollback rule | Take the undo before tapping, as Blink does (58786) | yes | S | DecisionProviders_cpp_4y-3 |
| **Eldrazi** route, six smaller errors | DP 56570, 56582, 57744, 58541, 58555, 58729, 59151, 59185, 59202, 60100-60112 | Training Grounds ignored for finishers in hand; Gorge pings ignore 2HG; 5 of 23 Aura orders tried; undo misses the Orchard Spirit (latent); `wild_c` not clamped; first draw land used, not the cheapest | Small separate fixes. All Aura orders raises attempts from 14 to at most 50, so measure that one alone | yes | S each | DecisionProviders_cpp_4y-7 |
| **Eldrazi** route: a finisher in hand is chosen without a colour check | DP 59161-59172, 60865 | Blocks the Gorge, Wish and dig routes. Rare | Only a drainer on the battlefield, or one the board can already colour, may set `drainer_held`. The pre-gate must change with it | rare | S | DecisionProviders_cpp_4y-6 |
| **Accomplished Alchemist** combo rule credits only the first land in hand and its first colour | DP 70579-70595 | Low: Stroke is never refused and Crab Umbra can be paid by the Alchemist | Try each distinct land. Count refusals with `MTG_AA_CO_WHY=1` first | rare | S | DecisionProviders_cpp_5x-2 |
| **Bruna, Stompy, Pirates**: rankings are declared stable but change after a shed | DecisionProviders.h 1339, 3266, 7266; SE.h 1013; AI 9047 | The real cleanup and the rollout can discard different second cards. Only with two or more discards | Override `CleanupDiscardShedStable` in the three. 17 more providers need a look | rare | S | DecisionProviders_cpp_4x-4 |
| **Maze's End**: the "keep this plan" mana bound is too low with several Amulets or a Baldur's Gate | DP 85085-85160 | A valid plan can be folded away at any budget. No game shown | Count Amulets on the board and in the plan. Add Baldur's Gate output | rare | S | DecisionProviders_cpp_6y-2 |
| **Walls**: a second Arcades is valued like the first | DP 31709-31774 | The legend rule kills it. Costs playouts and depth 0 | Return 0, as Assault Formation already does | yes | S | DecisionProviders_cpp_3x-6 |
| **Shadowborn** counts tapped Lakes and staged cards as mana | DP 82286-82352, 82664 | Affects a tutor order only | Add the untapped and staged tests of the newer counter | slight | S | DecisionProviders_cpp_6y-6 |
| **Niv-Mizzet**: every looked-at land counts as usable this turn | DP 79054-79077 | Only one can be dropped | Pass the running land count | yes | S | DecisionProviders_cpp_6x-7 |
| **Suspend timing**: Storage Lands ignores extra turns; Dragonstorm counts a declined Lotus Bloom | DP 23487, 22633-22639 | Very rare | Use `TurnSeq()`; skip `arrive_turn < 0` | rare | S | DecisionProviders_cpp_2y-9 |
| **Worldfire** put-back calls its own discard buckets instead of the generic order | DP 49980-49997 | Only with the Brainstorm rule off. The "discard alone" arm in `analysis-Worldfire.md:342` measured a mixture | Call `DeckProvider::CleanupDiscardCandidates` | no | S | DecisionProviders_cpp_4x-5 |
| Vigilance is tested in several ways and misses Auras and Equipment | DP 10282, 10520, 10539, 10570, 10722, 26900, 29445, 29467 | No failing deck known | `CreatureHasVigilance`; at 10282 put it after the cheap tests | rare | S | DecisionProviders_cpp_1y-12 |
| Consistency only: **Dragons** fallback cast ranks, **Ardenn** Aura moves, **Primalcrux** pump | DP 45031-45064 (also 4647, 20335); DP 5791; TS 20293 | Nothing in a shipped list reaches them. The Dragons tie-break uses a compiler-dependent hash | Start unlisted cards above slot 15; drop the shroud test for attaching; add the attack test | none today | S | DecisionProviders_cpp_3y-7, DecisionProviders_cpp_1x-11, TurnSolver_cpp_2x-4 |

### 3.3 Fixed limits and missing options (all 3rd pass)

These add to ranks 32, 50, 51 and 56. Count how often each binds first. Then use a provider rule or a later budget wave, not a bigger number.

| Bug | Where | Effect or state | Fix and how to check | Play | Effort | Source |
|---|---|---|---|---|---|---|
| Karoo bounce offers three lands | DP 9507-9531; `DecisionProvider.h:5145`; TS 115977, 122905 | A fourth distinct land is never offered. Also, the tapped-land fold ignores a land drop still open this turn | `MTG_BOUNCE_STATS` counts after the cut, so add a counter before 9531. The constant is also a stride in `LandSearch.h:637` and sizes two arrays | yes | S to count, M | DecisionProviders_cpp_1y-1, TurnSolver_cpp_8y-9 |
| Fiery Gambit cannot stop at 5, 7, 9 or 11-15 wins, nor at most larger counts | DP 35297-35315; TS 55104 | Coin Flip loses Treasures, or a fifth luck counter for Chance Encounter. The viewer has only the Treasure gap | Add the last winning count: 3 lines, one more option | yes | S | DecisionProviders_cpp_3x-2 |
| The default X rule offers only the largest X | DP 11044-11108 | Nothing lowers X later, so "smaller X plus a second spell" is not found. Comet Storm, Fall of the Titans, Icy Blast, Distorting Wake, Genesis Wave | Offer values that leave room for each other castable card | yes | M | DecisionProviders_cpp_1y-9 |
| Cast orders stop at six casts | TS 111773-111780 | Stuffy Doll with Guilty Conscience and a sweeper; Gods with Life from the Loam. The limit counts k! rather than distinct orders | Count distinct orders. Above the limit, move only the setup card around each sweeper | rare | S-M | TurnSolver_cpp_8y-2 |
| Other widths: landfall target 4, pump target 4, Lackey 2, land sacrifice 4, saga targets 4, Bloodline Keeper 3 | TS 120912, 120963, 121614, 121763, 121958, 121963, 124541 | Lackey measured the same at 3 and 4. The landfall one is off in Landfall by your 2026-10-20 ruling | Start with 120963 and 121958 | rare | S to count | TurnSolver_cpp_9x-5 |
| Dig and proliferate: 3 triggers, 15 ranks or 31 entries, 27 combinations | SE.h 8335, 8371; TS 119956, 120206 | Beasts only; low value | Counter | rare | S | SpellEffects_h_1y-5 |
| Four limits take the provider's first choice silently: grace 3, reanimate 3, land search 5, suspended tutor 2 | SE.h 47159, 47311; TS 144666, 144681 | Shrines aborts in the same case | Report each overflow. A wider grace pin needs more than 16 bits | none | S | TurnSolver_cpp_10y-6 |
| Scavenging Ooze can exile only one copy of a name per plan | TS 63358-63381, 102492 | Melira Pod. Eternalize has the same shape (latent) | One action per copy with an `equiv_tag`, as Unearth does; the signature needs a count | yes | S-M | TurnSolver_cpp_5x-4 |
| Saproling Burst's kill projection | TS 46511-46534, 46746 | It omits The Mycotyrant's growth (in no deck), and never tests counts between its landmarks (can move Fungus) | Unit test for the first; A/B for the second, since you ruled on this menu | rare | S | TurnSolver_cpp_4x-3 |
| The trailing-payment repair gives up above 8 sources or 4 holds | TS 25428-25430 | A planned activation is dropped | Count, then add a one-pass fallback after the present search | rare | S-M | TurnSolver_cpp_2y-4 |
| The end-step put menu can lose "put nothing" | SE.h 58196, 58234; 37640 | Breaks a hard rule, but no current list reaches 32,767 options | Always leave room for the decline, in both caps | none today | S | SpellEffects_h_4y-3 |
| Silent cuts with no current victim: Thunderkin Awakener 16; 4 subtypes per mana grant; 8 Paradise Mantle hosts; 7 transform sources | SE.h 46954; 53028, 53164; 53010; 58398 | Latent | State the limits, or fail at load | none | S | SpellEffects_h_4x-10, SpellEffects_h_4y-11 |

## 4. Folds and keys that forget fields

These share one cause: a hand-written field list. The same cure works for most: compare or copy the whole object, then blank what is deliberately ignored.
None has a known failing game.

| Item | Where | What is missing | Fix | Play | Effort | Source |
|---|---|---|---|---|---|---|
| Aura folds use a comparator marked "diagnostic only" | TS 36926-37196; live at 73584, 102820 | 33 of the action's fields, and four mana-pool members | Use `Action::operator==` (`TurnSolver.h:1101`); 2 lines. **Do this first** | expected none | S | TurnSolver_cpp_3-1 |
| Target fold treats two permanents as the same | SE.h 14112-14190; also `StealAttackBodyKey` 45772 | Ring fields, `islandize_target`, `temp_indestructible` | Refuse the first two. **Mix the last into the key**; refusing it would undo a sound fold | rare | S | SpellEffects_h_1-2 |
| Shades plan folds | DP 29846, 30015, 30188, 30330 | Real gap is `loyalty_ability`, and only when Liliana finds no Swamp. The `discard_name` claim was wrong | One shared helper, -100 lines | rare | S-M | DecisionProviders_cpp_2-3 |
| Eldrazi route memo key | DP 60537-60606; compare 58192 | `wild_c` is the real case; pools, counters, library below the top 8. A wrong "win" is caught when applied | Count key clashes with `RouteSig`, then add fields | rare | S | DecisionProviders_cpp_4-4 |
| Sacrifice-victim key | SE.h 68300-68319 | Which Auras are attached; it counts them only | Add name, kind and controller | rare | S | SpellEffects_h_5-3 |
| Stack-entry hash | `src/core/CardOrigins.h:40-93` | `soulfire_targets` | Fold it; use a structured binding so that a new field fails to compile | rare | S | core_rest-3 |
| Goblin Lackey dominance prune | DP 5415-5453 | Other abilities. Only Chieftain over King is pruned today, correctly | Compare everything else too | none today | S | DecisionProviders_cpp_1-10 |
| Double-faced card backs | `src/cards/CardDatabase.cpp` ~940-985 | The back keeps the front's identity | Reset it to 0 | none expected | S | cards-4 |
| Mana removed by a self-tapping ability | TS 4185-4218 | `snow_units`. The Astrolabe "payable plan refused" claim was wrong | One debit helper in `ManaPool`. Affects Scrying Sheets: a wasted offer | Snow, slight | S | TurnSolver_cpp_1-1 |
| Hand-written cost sums | TS 75526, 75595, 75623, 76381, 105632 | Hybrid symbols. A Manamorphose can look wrongly surplus | Use the existing helpers | rare | S | TurnSolver_cpp_6-10 |
| **(3rd pass)** Legend copies "interchangeable" | SE.h 12303-12352; `src/core/UpkeepPriority.h:221` | Over 20 state fields. Also folds Ring-bearer choices | Share one comparison with `HumanTwinPermanents` (section 6), after adding that one's six missing fields | none today | S | SpellEffects_h_1y-1 |
| **(3rd pass)** Target fold keys for tricks, Felidar Guardian, Kitesail Larcenist | TS 54665, 55612, 55656 | Attached Auras and Equipment; Guardian also token status | Use `RemovalSelfTargetFoldKey` plus controller. Only Stuffy Doll has both pieces | rare | S | TurnSolver_cpp_4y-2 |
| **(3rd pass)** `RemovalSelfTargetFoldKey` itself | SE.h 72548-72619 | `temp_indestructible`, `islandize_target`, the Ring fields. 12 call sites | Add them only when set. Do this before others rely on it | none today | S | SpellEffects_h_5y-3 |
| **(3rd pass)** Raubahn's attach key | SE.h 21923-21942; SE 2361 | Damage, token, animated and more | Append the removal key. The pin is a rank, so Colossus Hammer may move | rare | S | SpellEffects_h_2x-6 |
| **(3rd pass)** Aura host cache | TS 24293-24304, 110575 | Cost, kicker, bestow, mana gained | Hash with `ActionFoldSig`, plus hand index, mint gain and source | rare | S | TurnSolver_cpp_2y-3 |
| **(3rd pass)** Land-Aura host class | TS 32785-32814 | The land's chosen colour or type; animated | Add both; refuse animated. Beasts has Cavern and land Auras, but both Caverns get the same type | none today | S | TurnSolver_cpp_3x-3 |
| **(3rd pass)** Aura host value | SE.h 72955-72963 | Power without the memo, damage with it | `CombatDamageOf` on 72959 | none today | S | SpellEffects_h_5y-1 |
| **(3rd pass)** Post-combat tail key | TS 45170-45256 | Tutor target and other pins. Hidden by a Keep Mana provider rule | Hash the fields that select a variant | none today | S | TurnSolver_cpp_4x-2 |
| **(3rd pass)** Chandra's nested cast | TS 49671-49767 | Hybrid and snow data. Midrange Burn holds no affected card | Write the missing fields | none today | S | TurnSolver_cpp_4x-1 |
| **(3rd pass)** Cost sums drop hybrid symbols: a sixth copy with 46 calls | SE.h 43567; MP 5060, 10169; TS 24756; DP 34219, 63147 | Hybrid makes a cost look harder; snow makes it look easier | One `ManaCost::Add`. `CertAddCost` is flat on purpose | rare | M | SpellEffects_h_3y-4 |
| **(3rd pass)** Hand-written pool sums | TS 82182-82186, 82328-82332 | Restricted any-colour counts of the second stage | `ManaPool::AddPool`. Subtractions at 83117 and 80712 have the same fault | none today | S | TurnSolver_cpp_6x-3 |
| **(3rd pass)** Joint bill | TS 81096-81098 | Snow symbols. Only Astrolabe, in an all-snow deck | Decline on a mixed board | none today | S | TurnSolver_cpp_6x-4 |

**Lists that claim to be complete and are not (all 3rd pass).** Best cure: a test over `cards.json` that fails on an unknown field.

| List | Where | What is missing | Fix | Play | Effort | Source |
|---|---|---|---|---|---|---|
| "Provably unpayable" plan prune | TS 86099-86211; DP 85171-85215 | Second colour of hybrids, creature-only mana, three cost reducers | Only Maze's End uses it and has none of these cards. Fix early, because the code claims a proof | none today | S | TurnSolver_cpp_6y-1 |
| Dig Through Time width | TS 35940-35963; four sibling lists 35557-35820 | Many library effects its neighbour lists | One `TouchesLibraryBeforeResolution` for all five | none today | S-M | TurnSolver_cpp_3x-2 |
| "This plan may gain life" | TS 112680-112714 | Swords on an own creature; a token entering beside Soul Warden | Add both | rare | S | TurnSolver_cpp_8y-7 |
| Goblins sacrifice value | SE.h 29427-29550 | Eight death and leave effects | One `DeathPaysItself`, used three times | none today | S | SpellEffects_h_2y-12 |
| Evoke fold | TS 49616-49624 | Recasting from the graveyard, reanimation | Share the predicate with SE.h 19177 | none today | S | TurnSolver_cpp_4x-6 |
| Phyrexian life prune | TS 28632-28711 | Mana with spending limits | Return false when such mana is live | none today | S | TurnSolver_cpp_2y-9 |
| Shroud in landfall targeting | SE.h 14235-14254 | Printed shroud and Sterling Grove | Use `CreatureHasShroud`. The two TS walks are correct | none today | S | SpellEffects_h_1y-3 |
| Combat choices with a pin already set | TS 124148, 124218, 124571 | "Pay nothing" for Militia's Pride, Well of Lost Dreams, Bloodline Keeper | `StatePinFrontIsVariant` in all three | rare | S | TurnSolver_cpp_9x-6 |
| Dragonstorm cast orders | TS 101272, 101323 | A cast without a definition disappears from every order | Test the medallion index instead | none today | S | TurnSolver_cpp_7y-10 |

## 5. Tools, runner and generation

| Bug | Where | Effect | Fix and how to check | Effort | Source |
|---|---|---|---|---|---|
| `vol_stage.py` has another machine's checkout path | `scripts/vol_stage.py:34, 106` | Here, "protected" runs go to the container's throwaway disk. The guard accepts it | Derive the path; refuse `overlay` and `tmpfs`. Check: stage without `--launch` | S | scripts_b-1 |
| The confound gate script breaks on its own default deck and uses the rejected mode 1 | `test/confound_gate_check.sh:33-52` | Reports "raise GAMES" instead of an error; reuses stale output | Argument array, mode 3, check the exit code. The skill's example and `keepmodel_exhaustive_ab.sh:10` also say mode 1 | S | scripts_b-2 |
| Aborted generations and failed writes exit 0 | `src/analyzer/main.cpp:430, 906`; EK 2073, 2087, 4372, 6956, 7396, 7606 | `mullgen.sh` may validate an old table. By default only a mixed journal or a failed write gets there | Return a status. Deliberate low-R refusals stay 0 | S | analyzer-2 |
| `--log-dir` and `--force-mulligan` replace a supplied card numbering | GR 1293 | Logged games can differ from the screened ones. The one known user excludes mismatches | Drop the second numbering | S | runner_main-2 |
| One exception kills the whole batch without naming the job | `src/runner/BatchRunner.cpp:2452-3140`; GR 2405, 2437, 2993 | Lost results | Run the deck guards at parse time. A catch also needs a stop flag and `notify_all`, or the pool hangs | S-M | runner_main-4 |
| A damaged profile or sidecar plays at other settings | `src/ai/MulliganProfileIO.h:343, 795, 1446, 256, 663` | One stderr line, exit 0 | Make it fatal in batch runs. The eval sidecar (1279) is inert by default, and line 938 does print a fallback | S | safety-4 |
| Text decks: the card on an `SB: 3 Card` line is lost, and later main-deck lines go to the sideboard | `src/deck/DeckLoader.cpp:63`; `scripts/analyze_deck.py:163` | Wrong imported deck. No committed list is affected | Same rules on both sides, one shared sample test | S | core_rest-1 |
| The no-greedy counter prints fixed zeros | AI 794-958 | The "must read zero" check in the design doc passes without testing anything | Delete it or re-attach it; mark the later readings void | S-M | unreferenced-2 |
| Flags that do nothing | `src/ai/EngineFlags.h:1958-2005`; TS 9493 | `MTG_M2_FIXPOINT_CAP` has no effect; `MTG_M2_CAP1` works only per job. No warning for these | Delete the three dead functions; read or reject the names | S | flags_b-5 |
| Scripts that set removed flags | `test/probe_replicate_ab.py`, `test/discard_pick_bound.sh`, `scripts/paysac_rank_sweep.sh`, `.claude/skills/analyze-deck.md:656` | These A/Bs compare a build with itself; the engine's stderr warning goes unread. `ab_overnight.sh` and `fd_*_ab.sh` still differ through a live flag, and six manifest writers fail loudly | Delete the dead ones. Make drivers stop on the flag warning, with an allow-list | S | scripts_b-4, flags_b-5 |
| `mullgen_progress.py` shows "100% final" when it finds no log | `scripts/mullgen_progress.py:81-124` | Overstates progress for any deck folder with a space | Share the folder rule; print "unknown" | S | scripts_a-1 |
| `audit_overnight.sh` compares a win turn with a game number | `test/audit_overnight.sh:13` | A meaningless "accept-safe" verdict | Delete it | S | scripts_b-7 |
| `classify_turn_later.sh` may use a different binary from the run's | `test/classify_turn_later.sh` | Wrong classification | Use the run's `mtg.run`, unless `MTG_BIN` is given | S | scripts_b-15 |
| A resumed value leaf can report "play unchanged" from an old Release binary | `scripts/valueleaf.sh:821-901`; `test/lib/harness.sh:104` | Old chunks kept as current. Needs `MTG_PGO=0`, a failed PGO build or uncommitted source | Rebuild Release before the fingerprint. Also: a third lock name in the comments of `box_lane.sh` | S | scripts_b-18 |
| Scripts `cd` to fixed checkouts and carry on if that fails | `scripts/canon_audit.sh:26`, `hand_entry_census.sh:21`, others | Work in the wrong tree | `cd "$(dirname "$0")/.." \|\| exit 1` | S | scripts_a-15 |
| `analyze_deck.py` builds with raw `cmake` | `scripts/analyze_deck.py:800-812` | Also builds `mtg-test` and ignores the job cap. CLAUDE.md accepts this route as optimised, so low priority | Call `build.sh`; fix five printed hints | S | scripts_a-4 |
| **(3rd pass)** `MTG_PLAN_DUMP` prints wrong names | TS 172948-172983, 173053, 173178 | Every action kind after `TapForTokens` is off by four (Equip prints `AttachAllEquipment`). Only the first game per worker is dumped. 21 of 46 pins shown | Build the name table from the enum; key the "seen" pair on the game | S | TurnSolver_cpp_12y-4 |
| **(3rd pass)** `MTG_FETCHKEY` names the wrong deciding rule | DP 28184-28191 against 28152 | It tests "untapped" sixth; the ranking uses it second. Header comments are stale | Derive the name from `rank_of` | S | DecisionProviders_cpp_2y-7 |
| **(3rd pass)** The "units spent after the budget" figure misses bulk charges | TS 2286-2300, 2405-2421 | Reads too low on decks with large plan lists | `ConsumeAt` calls `ConsumeAtN(…, 1)`. Hot path: check the cost | S | TurnSolver_cpp_1x-6 |
| **(3rd pass)** Hybrid statistics record the wrong depth for fit decks | TS 156896-156905 | Old conclusions from that histogram are doubtful | Record `fit_pass_depth`, or `committed` when it is 0 | S | TurnSolver_cpp_11y-11 |

None of these changes play for valid input.

## 6. Play viewer

| Bug | Where | Effect | Fix and how to check | Effort | Source |
|---|---|---|---|---|---|
| A hint's 4-second timer hides the message that replaced it | `tools/play/index.html:8221-8224, 8305, 4851, 4676` | "Line rejected" and its buttons vanish. Fast clicking is not needed: the hint at 4946 followed by a commit is enough | One `showVerdict` that cancels the timer. Re-checked in the code | S | viewer-1 |
| Offers and part-made picks are cached by decision number | `index.html:1293-1475, 1552-1676, 6203-7454, 8341` | After undo, badges and click targets can come from the earlier branch | Key the cache by the decision object. Test: undo a tutor, take another card, compare | S | viewer-2 |
| Surveil results never reach the viewer | SE.h 64184, 42695; SE 3496 | Missing history lines | Use `RevealVisible()` at three sites | S | SpellEffects_h_5-4 |
| The target menu is empty at 31 or 32 targets, for spells with three or more targets | `src/main.cpp:4830` | The player loses the choice; no crash | List by set size, but keep today's order where the menu is complete, for reference replay | S | safety-8 |
| The rejection file's command omits `--full-enum`; a second rejection overwrites the first | `tools/play/server.js:926-937` | Rejections cannot be reproduced | Print the full argument list; add a counter. Keep existing file names | S | viewer-5 |
| Some prompts show a fixed default, or none | `index.html:5507-5879` | Wrong label for combat transform when a pin sets the default; none for attack pay and dies-to-library | Read the frame's default | S | viewer-13 |
| **(3rd pass)** The line checker calls legal lines illegal | TS 167816-168299, 168650 | It forgets a land played after the casts, a second Eldrazi Displacer, Pod, Ooze or Kaldring cast this turn, and permanents put in by Vial or Stoneforge. `sacnamed=` and `gyreturn=` too. The false "illegal" also cancels the land-first retry. **The most useful new viewer fix** | One "will exist in some order" test for every verb | M | TurnSolver_cpp_12x-1 |
| **(3rd pass)** Paid abilities missing from the checker's price table count as free | TS 170976-171028 against 59772 | 20 modes absent. Pyrohemia, Walking Ballista, Heliod and others read "legal, never enumerated" | Add the rows; then share one table | S, then M | TurnSolver_cpp_12y-2 |
| **(3rd pass)** "Can this plan pay?" always says no with `act=`, `casttop=`, `castexile=` or buyback | TS 170621-170673 | A plan that cannot pay may be chosen first | Compare hand casts only. Keep it an order, never a gate | S | TurnSolver_cpp_12y-1 |
| **(3rd pass)** "Are these two permanents the same?" misses six fields | TS 85050-85148 | A click can run on the wrong copy, for example one that is sacrificed at end of turn | Add them, and pin the struct size beside the function | S | TurnSolver_cpp_6y-3 |
| **(3rd pass)** With a stated rest, later casts are priced at base cost | TS 84246-84271 | Ignores kicker, X, buyback, free and alternative costs | Use `a.cost`; an empty bill for free casts. One test per case | S | TurnSolver_cpp_6y-2 |
| **(3rd pass)** Refused casts get no "would drop" label | TS 91153, 91169, 91186, 90772; nothing at all at 90768, 90783 | Phyrexian life, Toxic Deluge life, no victim, Needle Drop | One `refuse_cast`. Check the slot probe's readers first | S | TurnSolver_cpp_7x-2 |
| **(3rd pass)** Swords to Plowshares gives life by printed power | SE.h 72714 | Wrong for your own creature with a lord, Aura or Equipment (Angels, White Knights) | `CombatPowerOf`, read before the erase. Replay those decks' references | S | SpellEffects_h_5y-2 |
| **(3rd pass)** A blinked token comes back as a real card | SE.h 43495-43554 | Felidar Guardian in Melira Pod, by hand. Displacer not traced | Return without the push | S | SpellEffects_h_3y-7 |
| **(3rd pass)** Aura host search stops at 512 combinations and says "illegal" | TS 171899-171920 | Three Auras with nine lands. With 13 lands even one Aura misses the last | Answer "unsupported"; group equal lands | S | TurnSolver_cpp_12y-5 |
| **(3rd pass)** One of four menu probes lets the engine play a land | TS 111489 | Magnetic Theft lines only | One `NoLandProbe` helper | S | TurnSolver_cpp_8y-8 |
| **(3rd pass)** Garbled arrows in history text | TS 167716; SE.h 27877-27878 | Doubly encoded bytes: six pump cards and Turntimber Symbiosis | Fix three strings; reject the byte pair in a check. See that no reference stores the text | S | TurnSolver_cpp_12x-11, SpellEffects_h_2y-3 |
| **(3rd pass)** Deathrite Shaman exiles the first match without asking | SE.h 22941-22965 | Matters for what Jared can return later | Use the graveyard chooser; default to today's pick | S-M | SpellEffects_h_2x-9 |
| **(3rd pass)** Tidy-up only: Grim Lavamancer's target test; Vexing Devil's message; three target picks used without a bounds check | SE.h 22858, 22894, TS 58571; SE.h 18550; TS 92678, 93661, 94076 | The viewer already filters or validates these. The feared out-of-range write was refuted. Lavamancer's prompt ignores the planned target | Use the shared predicates | S | SpellEffects_h_2x-5, SpellEffects_h_2y-11, SpellEffects_h_2x-12, TurnSolver_cpp_7x-8 |

## 7. Tests that do not test

- **At least 23 tests pass without running their checks** (unit_tests-1, S). Three Worldfire tests read a default-on flag as off
  (`test/unit/test_worldfire.cpp:671, 701, 731`; the first is re-checked). Eighteen need `MTG_HUMAN_PLAY=1`, which nothing automatic sets. One belongs to an unadopted Gods
  diagnostic, and `test_cantrips.cpp:1790` needs one exact discard list. Remove the three exits, run the eighteen in a second pass, and print a
  message when a test is skipped. Expect some to fail at first. About 30 viewer-only branches in other tests would still not run.
- **State leaks from test to test** (unit_tests-4, S-M). `AIEngine`'s constructor sets a per-thread flag that nothing resets (AI 1434), and 151 cases restore levers by hand. The split
  into shards depends on the core count, so results can depend on the machine. Add a doctest listener that resets in `test_case_start` **and** `test_case_reenter` (for subcases).

## 8. Your decisions

**Ready for your answer:**
- **Mirrorwing's cast order has three ties (3rd pass).** Zada with Mirrorwing Dragon; Elvish Mystic with Ignoble Hierarch; Ancestral Anger with Oracle's Restoration (DP 43719-43781, DecisionProviders_cpp_3y-2). The last one costs damage: 88 with
  Anger first against 82, and the better line is not found at any budget. This is Q112, asked in October; no answer was found. Proposal, one per line:
  1. land
  2. Zada
  3. Mirrorwing Dragon
  4. Frontline Heroism
  5. Ignoble Hierarch
  6. Elvish Mystic
  7. Ancestral Anger
  8. Oracle's Restoration

  This covers only the tied cards and their neighbours. The full list, with the other tricks and Q113 (Gold Rush after Fists), must be drafted before it is adopted. The funding ladder at 43825 moves with it.
- **Where does World War Hulk go in Stompy's discard order? (3rd pass)** It has no bucket, so both copies are kept above mana, enablers and threats (DP 54114-54128, 54376, DecisionProviders_cpp_4y-1).
  Proposal: the enabler bucket, high with Craterhoof or Ghalta in hand, otherwise below Natural Order.
- **Orders with ties.** Wellwisher Elves: three mana Elves share rank 20; Taunting Elf, Joraga Warcaller and Allosaurus Shepherd share 40
  (DP 88626-88660, DecisionProviders_cpp_6-11). Proposal: keep them in the order listed there, each with its own rank.
- **Discard orders that end on hand order.** Coin Flip (DP 35809: Muddle and Recruiter both 450), Walls (32043), Prevent Damage (38719, sideboard bodies only), Mirrorwing (44192, 44230)
  (DecisionProviders_cpp_3-12). Fix top item 1 first; it removes some Coin Flip ties. Then each deck needs a full list from you.
  - **More decks (3rd pass):** Gods (all 22 Gods, all lands, the draw spells) and Spirits lands, most often Unclaimed Territory with Secluded Courtyard (DecisionProviders_cpp_3x-10); Cantrips (Opt with Sleight of Hand, Steam Vents with Sulfur Falls)
    and the Elves discard, where the mana Elves tie (DecisionProviders_cpp_6y-8); Landfall lands (Gruul Turf with colourless lands, Evolving Wilds with Terramorphic Expanse, and others, DecisionProviders_cpp_1x-5); Ranger of Eos in Martyr Lifegain fills its last slot in library order (DecisionProviders_cpp_6x-8).
- **Soulfire Eruption at 9 life or less (3rd pass).** The engine never lets you target yourself, in search or by hand (SE.h 42460, 42529, SpellEffects_h_3y-1). The hand-play limit is simply wrong. Should the search get the option too? Proposal: yes, last and not preselected.
- **`MTG_SAC_FODDER_VALUE_OUTLET` (3rd pass).** You asked for it in September ("we should probably not restrict it at all"). It is still off (TS 62285, TurnSolver_cpp_5x-11). Play-neutral over 6,000 held-out games, at **+7.8% wall time**. It fills a gap in what can be found, so the proposal is ON.
- **Five Colour's free-cast limit (3rd pass).** Only the top "charges + 2" candidates are offered, at any budget, and it counts variants, not cards (TS 63719-63743 and its copy at 20567, TurnSolver_cpp_2x-8). It was kept before your 2026-10-06 rule.
  Proposal: count cards now, at both sites; offer the rest in a later wave with the next free-cast work.
- **Garth and Unite: opponent draw (3rd pass).** Only the lethal count is offered, so the two-turn deck-out is hidden (DP 11218, DecisionProviders_cpp_1y-8). The {X} draw rule got the extra option later. Should this follow? Proposal: yes, one line.
- **Blood Sun's two heuristic prunes** (rank 40): Ulamog is not offered above 20 life, and cast triggers target only the opponent. None of the flag names appears in the docs or scripts, so you may
  not have seen them.

**Not ready: an agent must measure first.** These become questions when the numbers are in.
- **The lethal sacrifice burst you asked for on 2026-09-25** (`MTG_SAC_DRAIN_LETHAL`, TS 26021, 62680; TurnSolver_cpp_5-6) is still OFF. The first version was slow. The cause was fixed the same
  day, and the larger sample it called for was never recorded. It needs a measurement on Fungus and Goblins before you decide. Do not delete it as dead code.
- **Burn's held land and the Treasure Hunt holds** (top item 2), once the replay is done.
- **Snow's second look in a turn (3rd pass)** cannot use the card it finds, when it is made inside the first look's continuation (TS 96978-97019, TurnSolver_cpp_7y-2). The limit was meant for playouts and now binds the real game too. It is documented as a trade, so measure lifting it outside playouts.
- **Deathrite Shaman (3rd pass)** stays home for a life gain the search no longer offers (DP 26894, 26942, DecisionProviders_cpp_2y-5). The hold came from your own report of 2026-08-09, so it needs an A/B **and** your yes.
- **Eldrazi "activate three times" (3rd pass)** hides "once" and "twice" (DP 73344, 73594, DecisionProviders_cpp_5y-7). Compare at `--depth 8 --budget-ms 0`; ask only if a game is lost.
- **Five Colour's "ideal slot, else in front" rule (3rd pass)** is written but never runs (DP 27411, gate MP 8572, DecisionProviders_cpp_2y-1; your open Q99). `MTG_PO_UNLOCK_ORDER`, added in November, probably covers it. Re-run the October probe, then delete the rule or wire it in.
- **Upkeep choices in `score_gw` (3rd pass)** (rank 63): the cost of searching them has not been measured.

**Settled, no action:** Phenax's "mill only when it beats combat" is your recorded policy (`analysis-gods.md`). Only its place is wrong: it sits in the engine (TS 56293-56358, TurnSolver_cpp_4y-7). Move it to the Gods provider with play unchanged (3rd pass).

## 9. Smaller items

| Item | Where | Note | Play | Source |
|---|---|---|---|---|
| Subset mask shifts past 32 bits (undefined behaviour) | TS 75394, 76483, 73437 | Always call the existing comparator; ~10 lines | no | TurnSolver_cpp_6-6 |
| Imprint check uses the wrong hand position after a permission cast | TS 15596-15602 | Use the remembered card, with a null guard | rare | TurnSolver_cpp_2-12 |
| Silent limits: 32 or more independent actions; scry 5 or more | TS 71214, 66578 | Abort or report. Only 71214 is exposed by default | no | TurnSolver_cpp_5-16 |
| Two plan-list expansions skip the index remap | TS 123357, 123525 | Latent: call `axes_materialize`. Shades is the only user and has no such card | none today | TurnSolver_cpp_9-3 |
| Older attack-land scorer ignores our own death | TS 146601-146660 | Only a same-turn win scored after our death is possible. Start with a unit test | rare | TurnSolver_cpp_11-11 |
| Land-choice pin cuts menus at 32 without notice | SE.h 65741-65759; similar at 4838, 63540, 68602 | Make the cut loud first. `src/core/LandSearch.h:1553` is the likeliest overflow | none unless cut | SpellEffects_h_5-2 |
| Two cast-trigger draws are not logged | SE.h 9557, 9674; also 3470 | Use `TrickDraw`. Digests change once | log only | SpellEffects_h_1-4 |
| Counter doublers ignored at some +1/+1 sites | SE.h 11737, 11802, 11952, 12829-12962 | Latent. Four callers already double by hand and must not double twice; six raw `counters.Add` sites were missed | none today | SpellEffects_h_1-13 |
| A viewer sacrifice outlet offers no enchantments | SE.h 29008, 29744 | Latent: one card, and its deck has no enchantments | none today | SpellEffects_h_2-5 |
| Two exile markers share a number range | SE.h 18960, 26207 | Harmless today; one table with a `static_assert` | no | SpellEffects_h_2-6 |
| "Is it a token?" is answered four ways | SE.h 25307, 25405, 26494, 26659, 26174, 26978, 27124; also 7223, 38817, TS 12138, DP 967 | Do it with the first review's token item | rare | SpellEffects_h_2-14 |
| Attack-made tokens: only the last is tapped under a doubler | SE.h 38361-38380 | No current deck | none today | SpellEffects_h_3-13 |
| Food, Crackle, Clue, Blood and Apostle skip leave duties | SE.h 50759, 54916, 54977, 49829, 50232, 50504 | Same helper as ranks 16 and 22 | rare | SpellEffects_h_4-9 |
| Copied destroy blocks disagree on tokens | SE.h 69232, 69504, 68565 | Fold into the first review's rules items 1 and 2 | rare | SpellEffects_h_5-5 |
| A copied "exile, may play" spell hides its cards from the search | `src/core/EffectHandler.cpp:878, 1547` | No deck pairs the cards | none today | exec_vs_rollout-3 |
| Mulligan labels start with warm caches | AI 2773-2787 | Only two old probes are affected; the main generator is not | no | perf_algo-6 |
| `units_per_rollout` is halved when one side is scored | `src/analyzer/main.cpp:693` | Print only | no | analyzer-17 |
| Start-up flags ignore `heuristic_defaults.env` | `src/main.cpp:13757`; 54-59 flags | None of the three names in the file is affected. Reject such names | no | safety-5 |
| Unknown mana symbols cost nothing | `src/cards/CardDatabase.cpp:1719` | No current card. Surplus hybrid pips lose only the alternative payment. Fail on load | no | safety-6 |
| Broad catches hide engine errors | `src/main.cpp:7505-7647, 8952, 11676`; AI 5861; `src/ai/LinePayProbe.cpp`; TS 84464 | Log the first one per process. 8952 feeds the viewer's recommendation, not training data | no | safety-9 |
| **(3rd pass)** Fourteen more draws are not logged; Guild Summit past the library does not lose the game | SE.h 12745, 17114, 18124, 20096, 20959, 16688, 16728, 26067, 32185, 32206, 32235, 33016; `EffectHandler.cpp:944`; TS 93714 | `TrickDraw` should return the number drawn. TS 93714 uses the apply logger. Yusri's loop must keep flipping after a failed draw | log only | SpellEffects_h_1y-4, SpellEffects_h_3y-10 |
| **(3rd pass)** Bounced, exiled or tucked permanents leave their Auras behind until combat | SE.h 72726, 71601; `EffectHandler.cpp:1421, 1447`; TS 93473 | The delay is deliberate, against index crashes. Sweep in `LegendRuleSbaCheckpoint` (SE.h 38908), where no index is held | rare; A/B | SpellEffects_h_5y-6 |
| **(3rd pass)** Hand-written sacrifices and kills skip watchers or attachments | SE.h 23162-23178 (Haven), 27614-27660 (Devour), 42749-42761 (Soulfire), 22262-22273 (planeswalker damage) | Same helper as ranks 16 and 22 | none today | SpellEffects_h_2y-4, SpellEffects_h_2y-10, SpellEffects_h_3y-9, SpellEffects_h_2x-11 |
| **(3rd pass)** Keranos' damage branch skips three duties | SE.h 39545-39585 | No damage mark on the player, no death check, planeswalkers marked. Use `DealPermanentAbilityDamage` | rare | SpellEffects_h_3y-8 |
| **(3rd pass)** Four places read the printed card, not the face being cast | TS 80806, 81255, 83058, 83183 | `PrepayCastFace(a)`. No deck reaches them | none today | TurnSolver_cpp_6x-5 |
| **(3rd pass)** A flashback or suspended cast is counted twice in the payment hold | TS 84632-84664 | Orders payments only. Count by name and zone | rare | TurnSolver_cpp_6y-4 |
| **(3rd pass)** Aether Vial's put skips the end-of-entry steps of a cast; the enter-dig trusts "last permanent" | TS 89013-89120; 92944-92948 | One `FinishEntry` and one `DigForEntrant`. Keep the order of steps | none today | TurnSolver_cpp_7x-4, TurnSolver_cpp_7x-3 |
| **(3rd pass)** Payment walks add creatures without summoning sickness, and can add one twice | TS 13912-13921, 16085-16128, 13697 | Use `is_rock && !is_etb_treasure && !is_land_put`; plain `!is_rock` would drop Corsair Captain | none today | TurnSolver_cpp_1y-3 |
| **(3rd pass)** Casts from the library top or exile read `hand[-1]`; a free Exsanguinate keeps a large X | TS 51968, 52003, 55580 | Use `source_card`; force X to 0 when free | none today | TurnSolver_cpp_4y-5 |
| **(3rd pass)** Five small items: miracle twins that never merge, an overflow into the eager loop, printed values under Blood Sun, a wrong switch name, misplaced comments | TS 127278, 125915, 126005, 129611, 130400, 130649, 129268 | The switch is `MTG_LAND_SIG_COMPLETE=0`; the design document is wrong too | Extra Turns, slight | TurnSolver_cpp_9y-11 |
| **(3rd pass)** Counter doublers on cards entering together | SE.h 5730-5759, 17292, 36664; SE 1145, 1394 | Always call `DoublerShift`. Fading, oil and -1/-1 counters have a related gap | none today | SpellEffects_h_1x-2 |
| **(3rd pass)** The second opponent's graveyard is skipped | SE.h 7215-7270 (Worldfire), 38825 (exile all) | Also keep the owner of exiled cards. Panglacial Ramp has the second | rare | SpellEffects_h_1x-7, SpellEffects_h_3y-9 |
| **(3rd pass)** "Modified" ignores Equipment | SE.h 7363-7371 | Count any counter, and Equipment from any controller | none today | SpellEffects_h_1x-8 |
| **(3rd pass)** A self-aimed burn spell takes the engine's pick | SE.h 7095 | Move to a provider; not traced further | not traced | SpellEffects_h_1x-9 |
| **(3rd pass)** Chandra's Incinerator's death loop can read past the board | SE.h 8680-8686 | A bounds check. `SbaKillDeadCreatures` skips animated cards, so it is no drop-in | none today | SpellEffects_h_1y-7 |
| **(3rd pass)** The value of The Mycotyrant in hand is 0/0 | SE.h 37021-37113 | One count function for four copies | none today | SpellEffects_h_3x-6 |
| **(3rd pass)** Three Tree City cannot count an animated Mutavault | SE.h 42276, 41095 | `IsCreature() \|\| is_animated` | none today | SpellEffects_h_3y-6 |
| **(3rd pass)** The Heliod loop test ignores colour | SE.h 47790, 47860 | Exact today: all lands are white. State it or check colour | none today | SpellEffects_h_4y-12 |
| **(3rd pass)** Pump-then-Swords is not counted as a cast | SE.h 71131-71177 | Call `NoteSpellCast` (already in `merged-refactor.md`) | none today | SpellEffects_h_5x-4 |
| **(3rd pass)** Two entry steps use the active player, not the land's controller | SE.h 67289, 65682, 65567 | Pass the controller; `SurveilTop` needs one | none today | SpellEffects_h_5x-6 |
| **(3rd pass)** Reveal lands and dig sources accept exiled cards as hand cards | SE.h 60522, 61133, 61164 | Skip `m_is_staged` | none today | SpellEffects_h_5x-7 |
| **(3rd pass)** Remand on a free cast needs two casts left, not one | SE.h 72321 | Same test as the chain at 72341 | none today | SpellEffects_h_5y-4 |
| **(3rd pass)** Free-cast legality ignores the destroy spells' own target rule | SE.h 71831-71890 | Ask `MillRemovalTargetIndex`. Black Drain and Mill hold the cards | none today | SpellEffects_h_5y-5 |
| **(3rd pass)** Upkeep Call of the Wild refuses before asking the provider | SE.h 27788-27795; `DecisionProvider.h:3571` | It ignores the extra card drawn. Fix before adopting `MTG_UPKEEP_CALL` | off | SpellEffects_h_2y-13 |

## 10. Suggested order

1. **Before the next generation, tier or screen** (no play change): top items 3, 5, 10, 12, 14; then `vol_stage.py`, exit codes and the confound gate.
2. **Tests that check nothing** (section 7), so later fixes are covered.
3. **Hand-card reads** (top 1), one deck at a time, together with the scan that stops new ones. Coin Flip, burn scry and Living Wish first.
4. **Small engine fixes, each with a unit test:** top 6 (Figure), 11 and 13, the Aura comparator, `ResetShrine()` (rank 41), ranks 45, 46, 47, 60.
5. **The land signature** (top 4), with its test over all land pairs.
6. **One A/B per deck, with that deck's fixes together:**
   - Mirrorwing: top 8 and rank 17, plus your cast order.
   - Stompy Surprise: rank 15, the pump formula, and Hulk's discard place.
   - Extra Turns: ranks 20, 21. Walls: its rows in 3.2. Eldrazi: its rows in 3.2, except the Aura orders.
   - Pirates, Dragons and Snow: their discard rows in 3.2.
7. **Replay or count before changing:** top 2 (Burn), ranks 23, 32, 50, 56, 19, 31, and all of section 3.3.
8. **One "leaves the battlefield" helper,** covering ranks 16, 22 and the related small items. Do it as a pure extraction first, then the corrections.
9. **Width and wave changes with their A/B:** top 7 (memory first) and 9, ranks 25, 40, 51.
10. **Viewer:** the line checker's false "illegal" and its price table, then the rest of section 6.

## 11. Limits of this page

- Re-read in the code for the last page: old top items 1 to 10, viewer-1, ranks 23, 25, 28, 30, 44, 47, and parts of 16, 22, 39, 51.
- Re-read for this page: the new sites of item 1, items 4, 6, 7 and 8, and ranks 15, 20. The deck lists were searched for Figure of Destiny and four of the land pairs' cards.
- The rest relies on the reports and their checkers. No bug finding reached this page unchecked, but no new item was run, and none has a replayed game.
- The snapshot has no `decks/` folder. Statements about which decks hold a card come from the reports, some of which looked in the primary checkout.
- "Latent", "rare" and "none today" mean nobody found a case by reading. They do not prove there is none.
