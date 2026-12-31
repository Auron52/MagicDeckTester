# Check of viewer.md

I read the snapshot. Tests, `decks/` and `verify_deck.py` were read in the `shrines-rb` worktree (`4d2dc292d`), whose `index.html`,
`server.js`, `linebuild.js` and `decks.js` I confirmed byte-identical. I ran three small Node one-liners (list parsing, JSON parse
time, deck-list render, output to the terminal). No engine, test or viewer was run. Nothing here repeats a first-review item.

**Result: 9 confirmed, 9 corrected, 0 refuted outright.** One sub-claim is refuted (the API equality assertion in viewer-18).

## Changes that matter most
1. **viewer-15 is a live bug, not low-value tidying.** `deckListOf` returns zero cards for 3 committed lists.
2. **viewer-11 is much bigger than stated.** One parse of `mana_clean.json` took about 45 ms here, so a page load blocks for seconds.
3. **viewer-4, 7 and 9 miss a dependency.** A `verify_deck.py` gate searches `index.html` for function names.
4. **viewer-3 is overstated.** The engine already reserves menu slots for most gestures. Kicker, adventure and face-down are the ones left.

## Per finding

### viewer-1: confirmed
`_ht` appears only at index.html:8224. `handleVerdict` (4851), `showSearchNote` (4676) and `notifyDropped` (8305) write the same box
without clearing it. `hideVerdict` (8221) and `newGame` (8327) do not clear it either.

Extra path: the "Re-enumerating this frame" hint (4946) is followed at once by `commitLine()`, so any verdict that arrives within 4 s
is hidden. This needs no fast clicking.

### viewer-2: corrected (right, but the list is incomplete)
The key and the missing resets are as described. The stale case needs no main phase between the undo target and the repeated number,
because an intervening main-phase frame refreshes the caches. The tutor example satisfies that.
- **Missed, and the widest-reaching:** `activatableSources()` (1552-1676) uses the same key (`_actSrcFor`) and also fills `S._actOpts` and
  `S._sacOutSrc`. It decides which permanents can be clicked and how often (used at 1145, 1686, 1857, 1948, 2478, 2604).
- **Also missed:** `_fcFor` (2878, 5085) and `_upkeepFor` (5103). `rollbackStep` clears neither.
- Undoing a multi-select that was already committed is safe: each commit function clears its own key. The bug needs an undo from a panel
  that is still open.

### viewer-3: corrected (scope and value: medium, not high)
The page does scan the capped list, but the cap does not simply cut it. When truncating, main.cpp (from about 2843) reserves slots first:
the combo-off plan, each manual ping, one plan per land and face and per (action kind, card, ability mode)
(`MTG_PLAY_CAP_BASIC_COVER`, on), then one per payload including target and count (`MTG_PLAY_CAP_PAYLOAD_COVER`, on).
- Channel, suspend and cycle/dig have their own `Action::Kind`, and land names have their own key. They are covered up to the 200 slots.
- **Still exposed:** `adventure`, `kicked`, `face_down` and `evoke` are flags on `CastFromHand`. Neither key contains them, so a plain
  cast can take the slot. Multikicker is already published separately; single kicker is not.
- Cheaper first step: add those four fields to both keys. This touches a few lines and changes only which plans are displayed.
  The `offers` block is still the better end state.
- The scan list also omits index.html:1926, 2197 and 4457.

### viewer-4: corrected (a gate was missed)
The parallel lists are real. But `scripts/verify_deck.py:327` (`viewer_wiring`) takes the GUI symbol for each decision type from
`DECISIONS.md` and requires that text in `tools/play/index.html`. 34 `...PanelHtml` names are registered there. Removing or renaming one
fails the gate for every deck that uses the type. Update the registry in the same commit, as well as `viewer_decision_types_check.js`.

### viewer-5: confirmed
`SIDE_CHANNEL_FLAGS` (server.js:926) has no `--full-enum`, while the comment beside `fullEnum` says the verdict is unreachable without it.
The file name at 1760 has no counter. Changing the name is safe for `test/combo_off_frames.py`, which reads `*.json`.
`test/play_cap_coverage_check.py:39` opens one existing file by its old name, so do not rename old files.

### viewer-6: corrected (the finding holds; two details do not)
I rendered the list: exactly the 15 named decks are missing and nothing is extra (87 against 72).
- A third detector exists: `test/deck_modes_test.py:134` runs `--check`. No script calls that test either, so "nothing runs it" stands.
- "Add `--check` to CI" would not catch this case. The path filter in `build.yml` has no `decks/**` or `tools/mulligan/**`, so adopting a
  table does not start CI. Use the `mullgen.sh` step, or extend the filter.

### viewer-7: corrected (same gate as viewer-4)
Counts reproduced: 41 tiles, 39 identical image strings. The five panels differ only as described, plus dragon's special cases
(exile lands, proliferate, "cards to HAND" with its in-place refresh). The 700-900 line saving is an estimate I could not verify.
The panel function names are registered in `DECISIONS.md` (see viewer-4).

### viewer-8: confirmed
The three places exist (`digPanelHtml`, main.cpp from 5345, `LineBuild.digPrompt`), as do the literal card titles. `role` is already sent
and read. `digPrompt` also accepts `role`, so the move can start there.

### viewer-9: corrected (dependency missed)
Line, style, script, function and comment counts reproduce. The six checks that replace the `<script>` tag are right.
Also needed: `verify_deck.py:66` reads only `index.html`. After the split, every registered panel name would be reported missing and the
`viewer_wiring` gate would fail for most decks. Make it read all the page's files in the same commit.

### viewer-10: confirmed
The two `S` literals differ as described (`rest` and `restKey` only in the first; `steps` and `checkpoints` only in the second).
I count 96 distinct `S.` names by a simple search, in line with "about 90".

### viewer-11: corrected (understated; raise to high)
`manaState` runs for every list (server.js:1287) with no cache. Measured: **about 45 ms per read and parse** of `mana_clean.json`
(20 repeats, on a busy machine). For about 100 lists that is roughly 4.5 s with the server blocked, on every page load. A quiet machine
will be faster. `benchState` is skipped for lists whose references belong to an archived list, and its file is small, so it hardly matters.
The fix is unchanged and small.

### viewer-12: confirmed (one nuance)
The repeated parsing and the always-false argument are as described.
- `awaitIsession` and `awaitIvalidation` differ in more than the marker: when the child has exited, the first also looks for a result block.
  A shared version needs that option.
- `runSearchDefault` keeps the child handle so it can be cancelled. `spawnAsyncCollect` must expose the child before it can replace it.

### viewer-13: confirmed, with the open question answered
- Galadriel: the engine always passes 0 (reveal) (SpellEffects.h:67392), so the fixed label is correct today.
- Combat crack: always -1, correct today.
- Combat transform: -1 only when nothing is pinned. With a pin, `dflt` is the pinned Keeper (SpellEffects.h:58417-58430) and the label
  "Keep it (the AI's default)" is wrong.
- Attack pay and dies-to-library: the engine sends a real default (SpellEffects.h:38127, 19504) that the page never shows.

### viewer-14: confirmed, with one addition
**`viewer_modal_escape_check.js` and `viewer_upkeep_priority_check.js` are run by nothing.** `viewer_checks.sh` does not mention them,
nor do `regression.sh`, `scripts/*.py`, `scripts/*.sh` or CI. Add them to `viewer_checks.sh` first, then to CI.
`viewer_deck_beta_check.js` also skips its page half silently when jsdom is missing.

### viewer-15: corrected (raise from low to high; it is a bug)
There are two JavaScript readers, not three; the third is the C++ loader. I ran both over the 100 committed lists. They agree on 97.
For these three `deckListOf` returns **0 cards**, where `parseDecklist` finds the full list:

| List | `deckListOf` | `parseDecklist` |
|---|---|---|
| Buyback | 0 | 16 names |
| Donate | 0 | 22 names |
| Modern Auras | 0 | 21 names |

Cause: these files write `<card number="4" price="0" name="...">`, and the expression at server.js:95 needs `name` right after `number`.
Effect (from the code, not reproduced in a browser): `libraryContents()` (index.html:2278) is empty, so "Plan ahead" offers no library
card for these decks. The client check tests the picker on Goblins only. Using the shared parser fixes it; add one of these decks to the check.

### viewer-16: confirmed
`restCostInfo` (4452) matches by mana cost as described, and `oracleAbilities` reads costs out of oracle text. Low priority is right.

### viewer-17: confirmed, one more item
Every row checked in the snapshot and in the worktree's `test`, `scripts` and `tools/replay`: no users. The CSS names occur only in the
style block. `choiceOf` is mentioned in three index.html comments and in `DECISIONS.md:527`; update those.
**Add `LineBuild.subOf`** (linebuild.js:1297): its only caller is `choiceOf`, so delete both rather than keeping `subOf` unexported.

### viewer-18: corrected (last bullet refuted)
The comment counts reproduce (2,270 and 775). But the `CLIENT_API` / `SERVER_API` equality assertion **already exists**:
`test/viewer_client_check.js:1579`, "bump both together". Drop that bullet.

## Revised order
1. viewer-15 and viewer-11 (small, live effect), with viewer-1, 2 (including `activatableSources`), 5, 6 and 17.
2. Add the two orphan checks to `viewer_checks.sh` (viewer-14), and make `verify_deck.py` read all the page's files.
3. Then the split and the tables (viewer-9, 4, 7, 10). For viewer-3, start with the four missing key fields.

## Not checked
The size estimates in viewer-4, 7, 12 and 14; the "about 15" repeated blocks in `viewer_checks.sh`; the `tools/mulligan` "healthy" claims.
