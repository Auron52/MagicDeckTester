# Suspected bugs, merged and ranked

Read-only review of the snapshot in `build/scratch/review2/tree`. Nothing was compiled, run or changed. This page joins the bug
findings of 36 area reports (88 findings) and applies the corrections of the checkers. Refuted claims are already left out or corrected.

**How to read it**
- **Files:** TS = `src/ai/TurnSolver.cpp`, DP = `src/ai/DecisionProviders.cpp`, AI = `src/ai/AIEngine.cpp`, MP = `src/ai/ManaPayment.cpp`,
  SE = `src/core/SpellEffects.cpp`, SE.h = `src/core/SpellEffects.h`, GR = `src/runner/GoldFishRunner.cpp`,
  EK = `src/analyzer/ExhaustiveKeep.cpp`. Other paths are written out.
- **Source:** the report and item number, for example `safety-1` is item 1 of `out/safety.md`; the checker's note is in `out/safety.check.md`.
- **Play:** *yes* = fixing it can move games of current decks. *rare* = only in an unusual board or deck. *no* = byte-identical for valid input.
- **Size:** lines touched, estimated. **Effort:** S = one small edit, M = several sites or an A/B, L = a project.
- **Latent** = the code is wrong, but nobody found a current deck or game it hurts.

## 1. Summary

1. **Six decks' rules (seven with Shrines) ask a card in hand for its type, and the answer is always "none".** Cards in hand are built from a name only.
   As a result, part of your Coin Flip discard order is not in force, and some legal lines are never offered. This is the best fix on the page.
2. **Burn's depth-0 play got slower and the slower games are in ground truth.** The one-applier change dropped a land-timing rule:
   26 of 2,000 games slower, none faster. The cause is likely, not proven.
3. **Several tools can lose data or settings without an error.** The final keep-table write truncates its only copy. A plain re-analysis
   overwrites the deck profile. `--log-dir` can empty a directory. `regression.sh --accept` can accept an aborted run.
4. **Some measurements can be wrong without a warning.** A misspelled manifest key is ignored, and so are some removed flags.
5. **About ten fixed limits hide lines at every budget,** against the 2026-10-06 rule. Most rarely bind. Count first, then fix.
6. **Rules bugs cluster in one place:** copied "this permanent leaves the battlefield" code. One helper fixes most of them.
   It is already item 2 of the first review's `rules.md`; this page adds about 20 new sites.

Most other engine items are latent. **No item here comes with a replayed failing game.** The Burn numbers come from comparing committed
ground truth. Everything else is from reading the code, so reproduce before you fix.

## 2. The top ten (each re-checked in the code for this page)

| # | Bug | Where | Play | Size | Risk | Effort | Source |
|---|---|---|---|---|---|---|---|
| 1 | Type and cost read from a hand card that has only a name | DP 35787, 36183, 36318, 34378 and ten more | yes | ~25 | low | S + A/B | DecisionProviders_cpp_3-1 |
| 2 | Burn lost its held-land rule at depth 0 | `src/ai/DecisionProvider.h:2928`, DP 19392, AI 5712 | yes (d0) | ~10 | low | S to test | ai_rest-1 |
| 3 | The last step of a generation truncates the only raw table | EK 6888-6912, 7036, 1523 | no | -60 | low | S | analyzer-1 |
| 4 | Re-analysing a deck overwrites its profile | `src/analyzer/main.cpp:1011-1039, 1076-1091`; `scripts/analyze_deck.py:486-500` | no* | ~50 | low | S-M | analyzer-3, scripts_a-2 |
| 5 | Donate cannot play a nonfetch land while Brainstorm is castable | DP 90085-90103 | yes | ~20 | medium | M | DecisionProviders_cpp_6-2 |
| 6 | Unknown manifest keys and batch arguments are ignored | `src/runner/BatchRunner.cpp:827-1135`; `src/main.cpp:13801-13811` | no | ~40 | low | S | runner_main-3 |
| 7 | "Reserved source" bits wrap on boards over 64 permanents | SE.h 70890; SE 4863 and seven more; TS 85880 | rare | ~12 | low | S | safety-1 |
| 8 | `--accept` can promote an aborted run | `test/regression.sh:177, 286-290, 439-466` | no | ~20 | low | S | scripts_b-9 |
| 9 | Echo can be charged on the turn the creature is cast | AI 4811, 2231; `src/core/GameEngine.cpp:1701` | rare | ~5 | low | S | exec_vs_rollout-1 |
| 10 | `--log-dir` can delete every file in its directory | GR 1157-1194, 1423-1427 | no | -45 | low | S | runner_main-1 |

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

- **Fix:** `CleanupDiscardIsLand(c)` (SE.h 666) or `ZoneCard(c)` at each site. At DP 34378 the subtype test needs the definition card too.
- **Reproduce:** a unit test that builds the hand with `MakePlaceholder`. `test_coin_route.cpp:52` uses full definition cards, which hides the bug.
- **Prevent:** run the scan described in `docs/design/placeholder-card-reads.md` as a script check. The 2026-10-29 audit was one-off, and at
  least the Coin Flip route site was added after it. The review's scan covered range-for loops only, so expect a few more indexed reads.
- **Do each deck as its own play change.** The three-land floor and the discard ranks are your rules, so the fix puts them into force.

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

### 4. Re-analysis overwrites the deck profile
- **Read:** with no mode given, `mtg-analyze` writes `<deck>.profile.json` from an empty profile. `analyze_deck.py` runs it that way (step 6) and
  only then "merges" scores into the file that was just replaced. The C++ writer never writes `value_play`.
- **Effect:** the documented command drops hand-set mulligan rules and the generation settings. The checker counted 48 committed profiles with a
  `value_play` block. A mistyped option, such as `--gen-mulligan=fast`, falls into the same mode with no message.
- **Fix:** merge at the JSON level: read the old file, replace only the computed keys, write a temp file, rename. Reject unknown options and missing
  values. Repairing only the Python `except: pass` leaves the loss in place, and so does "load, change, save" in C++.
- **Reproduce:** copy a deck folder to scratch, run the analysis, compare the profile before and after.

### 5. Donate's land refusal
- **Read:** `LandPlayOffered` returns false for every nonfetch land while an unstaged Brainstorm is in hand and an untapped permanent makes blue. There is no budget
  test. The lever is default ON.
- **Effect:** with three lands and Brainstorm, "land, then a four-drop" (Illusions of Grandeur, Abyssal Persecutor) cannot be found at any budget. It also
  conflicts with `docs/design/donate-cast-ability-order-2026-12-10.md:60`. The greedy playout ignores the refusal, so search and playout differ.
- **Fix:** make "Brainstorm first" an order rather than a refusal, or refuse only when the extra land makes no other spell castable.
- **Reproduce:** a scenario with that hand at `--depth 8 --budget-ms 0`.

### 6. Silent manifest typos
- **Read:** an unknown name inside `"flags"` throws. An unknown top-level key (`"detph"`, `"budget-ms"`) is never looked at, so the job plays at the
  default and reports a normal result. The `--batch` command line drops unknown arguments too, or takes one as the manifest path.
- **Fix:** one table of accepted keys, an error for the rest, and a `_` prefix for driver notes. Two test scripts still write the old
  `lookahead_bottoming` key; clean them up or allow it. **Reproduce:** a one-game job with `"detph": 1`.

### 7. Reservation bits past slot 63
- **Read:** the mask has one bit per battlefield slot. Nine readers use `1ull << i` or `i & 63` without a guard, so a hold on slot 6 also holds slot 70.
- **Worst case:** TS 85880-85889 builds a mask and says a slot past 63 "stays in the bound". The reader at SE.h 70890 removes it instead. The bound
  can then be too low, and a payable line is refused as unpayable.
- **Fix:** one helper, `i < 64 && ((mask >> i) & 1)`. Start with SE.h 70890. **Reproduce:** a unit test with 71 permanents and a hold on slot 6.
  Fungus boards have reached 364 permanents.

### 8. Accepting an aborted run
- **Read:** the results file is emptied at the start of a run, and accept checks only that it exists. Accept then also installs that run's binary as the
  baseline. An old `.diff` is copied along and never removed. There is no lock, so two runs of a tier in one checkout share files.
- **Fix:** refuse an empty results file; take a lock; write the header from `mtg.run.meta`; delete the stale `.diff` both in the log
  directory and in `logs/snapshots/`. With `--both --accept` the parent must not hold the lock.
- **Reproduce:** in a scratch checkout, abort a tier, then run `--accept`. It should refuse.

### 9. Echo on the wrong turn
- **Read:** `TakeTurn` resolves echo at the head of every first-main pass and skips only permanents already marked resolved. A second pass exists. A creature cast
  in the first pass is not marked, so the second pass charges it at once. It is due at your next upkeep. The rollout does this correctly.
- **Side effects:** it also empties the mana pool and clears the choice stored for the next upkeep.
- **Decks:** Goblins, Creature Burn, CMC Burn, Donate; mostly their depth-0 rows. Not shown to happen in a suite game.
- **Fix:** skip permanents that entered this turn, in this backstop call only.
- **Reproduce:** cast Mogg War Marshal, force a second first-main pass, and expect it to be still there with no mana spent. Or count echo payments on `entered_this_turn` permanents.

### 10. `--log-dir` clean-up
- **Read:** the clean-up groups files by a `run_` prefix. The logs are named `<date>_<time>_<seed>_game_N.json`, so every regular file falls into
  one group. Above 500 MB the whole group is deleted, including the logs just written. Subdirectories are safe.
- **Reach:** the play-server and reference paths never call it, so your references are not exposed.
- **Fix:** delete the clean-up. **Reproduce:** in a scratch directory, lower the cap and add an unrelated file.

## 3. Next: engine bugs that can change play or hide a line

| Rank | Bug | Where | State | Fix and how to check | Play | Size / effort | Source |
|---|---|---|---|---|---|---|---|
| 11 | Opponent creatures killed by the team debuff, the ping on entering, the mana-value damage spell and Garth's Terror do not "die": no death event, attachments not cleared. Terror also skips the "opponent's creature died" watchers | SE.h 17714-17728, 17872-17889, 16450-16488, 20120-20144 | Real; cards are in Creature Giving, Black Drain, Goblins, Five Colour | Use the shared destroy pair. Test: kill a spawn with each, then check `creature_died_this_turn` | yes | S once the helper exists | SpellEffects_h_2-2 |
| 12 | Destroyed noncreature permanents skip leave triggers, graveyard triggers and board refreshes, on seven paths | SE.h 24929, 26186, 26990, 21022; also 15970, 17530-17576 (Terastodon), 18271 (Extraplanar Lens) | Real; no changed game shown. The Oblivion Ring example is latent | Shared pair at 25383 / 25419; model at 25793 | rare | -100 / M | SpellEffects_h_2-1 |
| 13 | The main-2 plan memo stores plans chosen under a budget cut. Main 1 and the greedy memo refuse to, the latter after a real failure | TS 163818-163937; compare 164118, 72858 | Suspected; harm not shown | First compare against a fresh unlimited solve, split by truncated entries. Then use main 1's store rule and record budget binds | yes | 40 / M | TurnSolver_cpp_12-1 |
| 14 | A haste Equipment is offered only the top 1 host (2 for the Equipment deck) at any budget | TS 57193, 57289 | Real. The rider cap of 3 rarely binds | Offer the rest in a later wave. Keep your one-host and consolidation rules. Mainly Five Colour | yes | 20 / M | TurnSolver_cpp_4-2 |
| 15 | Nicol Bolas -2 offers only the highest-power creature, though the comment says it is searched | TS 57919-57956 | Real engine-side pick | One action per distinct creature; also remove the second value gate (`ev <= 0`). Keep the viewer's single action | rare | 25 / S | TurnSolver_cpp_4-3 |
| 16 | A bounce land put in by Crop Rotation does not bounce a land | SE.h 65527, 69665 | Real, already recorded. Creature Giving only | Pass `true` at this call and drop the Lotus Field patch. Do not change the default | yes | -10 / S-M | SpellEffects_h_5-1 |
| 17 | Lines of 8 or more casts are tried only with one cast moved, at any budget | TS 17146, 17322 | Real; frequency unknown | Count extra payable lines from the full tree on 8-10 casts (Dragonstorm). These walks are unpriced by your ruling | yes | 20 / S to count | TurnSolver_cpp_2-1 |
| 18 | Blood Sun narrows menus by the decision's root, but the plan-cache key does not include it | DP 85597, 85906, 86115, 87252, 87287; key at TS 163523 | Latent; no wrong game seen | Override `EnumerationContextKey`. Check with `MTG_BP_ENUM_VERIFY` | rare | 15 / S | DecisionProviders_cpp_6-1 |
| 19 | Blood Sun: skipped Revelation X values come back only at unlimited budget. Two Ulamog and target prunes say they are "not a proof" and apply always | DP 86097-86145, 87236-87294 | Real | Put the X values in the existing waves. The other two are your decision (section 8) | yes | M | DecisionProviders_cpp_6-4 |
| 20 | Recorded casts inside a continuation lose "awaken" and "redirect" when the line is played back | TS 91761-91927, 34805 | Latent. Extra Turns and Morph hold the cards | Two assignments, then one shared stamp function with a test | rare | 2 / S | TurnSolver_cpp_7-1 |
| 21 | The Coin Flip route memo is never cleared between games, ignores job flags, and keeps answers from abandoned games | DP 36394-36429; clear list TS 135712 | Real; matters near the work ceiling. Matters more once item 1 is fixed | Clear per game, stash with the other memos, do not store when abandoned. Test: same seed twice on one worker | rare | 8 / S | safety-2 |
| 22 | The Elves trial memo has the same fault | DP 88527, 88577 | Real; Wellwisher Elves only by default | Clear it in `ClearPerGameCaches` | rare | 4 / S | DecisionProviders_cpp_6-7 |
| 23 | Two win results are stored under a key that is never read for wins, so the work is repeated and the slot is blocked | TS 149643, 149902 | Real; work only | Pass `key_win`, as the other 12 sites do. `g_fs_memo_win_hits` should rise | rare (units) | 2 / S | TurnSolver_cpp_11-5 |
| 24 | Five product caps of 27 variants, a cap of four held creatures and an echo cap apply at any budget. The proliferate one can emit nothing | TS 119370, 119907, 120083, 120289, 121707, 126338, 116561 | Real; comments say current lists do not reach some | Count how often a cap binds; then one helper with a budget-staged tail. Packed pins limit how far | rare | -60 / M | TurnSolver_cpp_9-10 |
| 25 | One plan can hold at most 6 pump or reveal-top activations from one source. The same total is also built in several ways | TS 59404, 61680 | Real; needs 14 or more mana | Give each source one family key **first**, then lift the cap. Lifting the cap alone would explode the search. Leave the Jitte cap | rare | M | TurnSolver_cpp_5-2 |
| 26 | The Alchemist combo route has fixed widths and node caps, also at unlimited budget | DP 71009-71014, 71489-71812 | Two lost lines are in the deck's own ledger | Add width counters; the current stats count only two of the caps | rare | M | DecisionProviders_cpp_5-6 |
| 27 | The payment caches leave the searched payment mode and four Worldfire flags out of their keys. A probe can use up two one-shot flags | SE 5035, 6949-7520; MP 19077, 14093, 14140; `src/ai/LinePayProbe.cpp:2144` | One half needs an audit gate that is off; the other is a possible Worldfire effect | Fold them in only when set. Check with `MTG_LINE_PAYER_MEMO_VERIFY=1` on Worldfire | rare | 10 / S | mana-1 |
| 28 | The mana pool pays generic costs with any-colour mana before single colours | SE.h 33610-33645; users MP 6214, 6536, 7688, DP 42836 | Real; the MP users are feasibility walks, not the payer that taps lands | Decide with the payment work | yes | S + A/B | SpellEffects_h_3-15 |
| 29 | Restricted-Aura candidates are built without their card definition; the twin function records that this misled readers | TS 101562-101582; compare 101710 | Real; effect not traced | Set `a.def`; test Aura decks | rare | 1 / S | TurnSolver_cpp_7-7 |
| 30 | Above 64 mana sources the payment search rebuilds lists its caller is using | SE 4768, 4912, 5172-5253, 5664 | Real, already recorded in `analysis-Coin Flip.md:403` | Measure: the obvious fix drops the pruning that keeps those boards tractable | rare | 15 / M | safety-7 |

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

## 7. Tests that do not test

- **At least 23 tests pass without running their checks** (unit_tests-1, S). Three Worldfire tests read a default-on flag as off
  (`test/unit/test_worldfire.cpp:671, 701, 731`; the first is re-checked). Eighteen need `MTG_HUMAN_PLAY=1`, which nothing automatic sets. One belongs to an unadopted Gods
  diagnostic, and `test_cantrips.cpp:1790` needs one exact discard list. Remove the three exits, run the eighteen in a second pass, and print a
  message when a test is skipped. Expect some to fail at first. About 30 viewer-only branches in other tests would still not run.
- **State leaks from test to test** (unit_tests-4, S-M). `AIEngine`'s constructor sets a per-thread flag that nothing resets (AI 1434), and 151 cases restore levers by hand. The split
  into shards depends on the core count, so results can depend on the machine. Add a doctest listener that resets in `test_case_start` **and** `test_case_reenter` (for subcases).

## 8. Your decisions

These need your input before anyone acts:
- **Orders with ties.** Wellwisher Elves: three mana Elves share rank 20; Taunting Elf, Joraga Warcaller and Allosaurus Shepherd share 40
  (DP 88626-88660, DecisionProviders_cpp_6-11). Proposal: keep them in the order listed there, each with its own rank.
- **Discard orders that end on hand order.** Coin Flip (DP 35809: Muddle and Recruiter both 450), Walls (32043), Prevent Damage (38719, sideboard bodies only), Mirrorwing (44192, 44230)
  (DecisionProviders_cpp_3-12). Fix top item 1 first; it removes some Coin Flip ties. Then each deck needs a full list from you.
- **Blood Sun's two heuristic prunes** (rank 19): Ulamog is not offered above 20 life, and cast triggers target only the opponent. None of the flag names appears in the docs or scripts, so you may
  not have seen them.
- **The lethal sacrifice burst you asked for on 2026-09-25** (`MTG_SAC_DRAIN_LETHAL`, TS 26021, 62680; TurnSolver_cpp_5-6) is still OFF. The first version was slow. The cause was fixed the same
  day, and the larger sample it called for was never recorded. It needs a measurement on Fungus and Goblins before you decide. Do not delete it as dead code.
- **Burn's held land and the Treasure Hunt holds** (top item 2), once the replay is done.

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
| Food, Crackle, Clue, Blood and Apostle skip leave duties | SE.h 50759, 54916, 54977, 49829, 50232, 50504 | Same helper as ranks 11-12 | rare | SpellEffects_h_4-9 |
| Copied destroy blocks disagree on tokens | SE.h 69232, 69504, 68565 | Fold into the first review's rules items 1 and 2 | rare | SpellEffects_h_5-5 |
| A copied "exile, may play" spell hides its cards from the search | `src/core/EffectHandler.cpp:878, 1547` | No deck pairs the cards | none today | exec_vs_rollout-3 |
| Mulligan labels start with warm caches | AI 2773-2787 | Only two old probes are affected; the main generator is not | no | perf_algo-6 |
| `units_per_rollout` is halved when one side is scored | `src/analyzer/main.cpp:693` | Print only | no | analyzer-17 |
| Start-up flags ignore `heuristic_defaults.env` | `src/main.cpp:13757`; 54-59 flags | None of the three names in the file is affected. Reject such names | no | safety-5 |
| Unknown mana symbols cost nothing | `src/cards/CardDatabase.cpp:1719` | No current card. Surplus hybrid pips lose only the alternative payment. Fail on load | no | safety-6 |
| Broad catches hide engine errors | `src/main.cpp:7505-7647, 8952, 11676`; AI 5861; `src/ai/LinePayProbe.cpp`; TS 84464 | Log the first one per process. 8952 feeds the viewer's recommendation, not training data | no | safety-9 |

## 10. Suggested order

1. **Before the next generation, tier or screen** (no play change): top items 3, 4, 6, 8, 10; then `vol_stage.py`, exit codes and the confound gate.
2. **Tests that check nothing** (section 7), so later fixes are covered.
3. **Hand-card reads** (top 1), one deck at a time, together with the scan that stops new ones.
4. **Small engine fixes, each with a unit test:** top 7 and 9, the Aura comparator, ranks 21-23 and 29.
5. **Replay or count before changing:** top 2 (Burn), ranks 13, 17, 24 and 26.
6. **One "leaves the battlefield" helper,** covering ranks 11, 12 and the related small items. Do it as a pure extraction first, then the corrections.
7. **Width changes with their A/B:** top 5, ranks 14, 19 and 25.

## 11. Limits of this page

- The ten top items, viewer-1, ranks 13, 14, 15, 16, 20 and 23, and parts of 11, 12, 18 and 25 were re-read in the code for this page. The rest relies on the reports and their checkers.
  No bug finding reached this page unchecked.
- The snapshot has no `decks/` folder. Statements about which decks hold a card come from the reports, some of which looked in the primary checkout.
- "Latent" and "rare" mean nobody found a case by reading. They do not prove there is none.
