# Second review: play viewer and mulligan checker (`tools/play`, `tools/mulligan`)

Read-only. Paths are relative to the snapshot; `index.html`, `linebuild.js` and `server.js` mean the files in `tools/play/`.
READ = seen in code. COUNTED = the search used is given. INFERRED = follows from the code, not reproduced. Nothing was run.
The snapshot has no `test/*.js` and no `decks/`, so those were read or listed from the `shrines-rb` worktree (`4d2dc292d`), whose
`index.html`, `server.js` and `tools/mulligan/decks.js` are byte-identical to the snapshot's.
None of the items changes autonomous play or ground truth. Items 1, 2, 5, 6 and 13 fix wrong behaviour; the rest are structure,
deletion and speed. The twelve items of the first review are not repeated.

## Findings

### viewer-1. A hint's 4-second timer hides whatever message replaced it, including "line rejected"
- Theme: bug. Value: high. Effort S (about 5 lines). Risk: very low.
- READ: `flashHint()` (index.html:8223-8224) writes to `#verdict` and sets `S._ht = setTimeout(hideVerdict, 4000)`. The only
  `clearTimeout(S._ht)` is inside `flashHint` itself (COUNTED: `grep "_ht\b"` finds only line 8224). Three other functions show a
  message in the same box and do not cancel the timer: `notifyDropped` (8305), `handleVerdict` (4851), `showSearchNote` (4676).
  `hideVerdict()` (8221) does not cancel it either, and `newGame()` replaces `S`, so the old timer can no longer be cancelled.
- Path: queue a cycle or a kick (both call `flashHint`), then commit within 4 seconds. If the line is rejected, the explanation and its
  buttons disappear when the old timer fires. A comment in `step()` quotes the USER reporting "the auto reverts with no explanation or
  error" (2026-10-08). That had another cause, now fixed, but this gives the same symptom. INFERRED, not reproduced.
- Change: hold the timer in a module variable; add `showVerdict(cls, html)` that cancels it and use it in all four places; cancel it in
  `hideVerdict()`.
- Test: in `viewer_client_check.js`, call `flashHint`, then show a rejection, wait past 4 s, and assert it is still visible.
  `flashHint` and `_ht` do not appear in that file today.

### viewer-2. Offer lists are cached by decision number, so undo can show the previous branch's offers
- Theme: bug. Value: high. Effort S (removes about 25 lines). Risk: low.
- READ: `landPlayableNames` (1293), `channelSources` (1313), `suspendSources` (1328), `adventureSources` (1345), `kickerSources`
  (1372) and `faceDownSources` (1475) each return their cached value when `S._xxFor === d.decision_index`. All six return early on a
  frame that is not a main phase, so such a frame does not refresh the cache. `rollbackStep()` (8341) clears none of them.
- Path: decision 6 is a tutor pick, decision 7 a main phase. Undo to 6, fetch a different card, and reach 7 again with a different
  hand. The number matches, so the badges for land face, channel, suspend, adventure, kicker and face-down come from the first branch: a
  missing badge for the new card, or one for a card no longer there. INFERRED.
- The same key guards the multi-select choices: `_discardFor` (6203), `_dragonFor` (6233), `_bottomFor` (6431), `_gyExFor` (7210),
  `_sacTutorFor` (7372), `_reviveFor` (7419), `_rummageFor` (7454). `rollbackStep()` clears `_gyExFor`, `_selFor` and `_divFor` but not
  the other six. A half-made selection survives an undo and is applied to the new list by index.
- `digSources` (1499) already uses the frame object as its key, and `freeEquipScan` stores its result on the frame. Both are safe.
- Change: one helper, `perFrame(name, compute)`, backed by a `WeakMap` keyed by the decision object. Use it for all of the above.
- Test: reach the same decision number twice with different hands through undo; compare the badges with a fresh session's.

### viewer-3. The page works out what you may do from a plan list cut to 200 entries
- Theme: refactor (missing options). Value: high. Effort M, in the page and `src/main.cpp`. Risk: low, additive fields.
- READ: the engine sends at most `MTG_PLAY_PLANS_CAP` (200) plans. The page scans that list to decide which gestures exist. COUNTED
  (`grep "\.plans"`): scans at index.html:859, 892, 909, 924 (Aura and Equipment hosts), 1295 (land names), 1316 (channel), 1330
  (suspend), 1347 (adventure), 1477 (face-down), 1501 and 1518 (cycling, digs), 1557 (activated abilities), 2720 (combo), 3488, and
  linebuild.js:266, 298, 766, 785.
- It has failed three times by the code's own comments: free equips ("a T4 frame with 14 loose pieces had ZERO of them represented",
  freeEquipScan), multikicker ("listed Warcaller-alone only at K=1 and K=5", above kickerMaxK), and blink targets
  (`test/play_cap_coverage_check.py` header). Each fix added one field read off the full list: `free_equips`, `multikick_max` with
  `multikick_cost_mv`, `buyback_cost_mv`. The other gestures still depend on the cut list.
- Change: one `offers` block in the main-phase frame, built from the full list: land names, and per card the hosts, routes
  (channel, suspend, adventure, face-down, cycle) and activation counts. The page reads it and keeps the scans only for older frames.
  Then retire the three one-off fields.
- Test: extend `play_cap_coverage_check.py` to assert that `offers` is identical at cap 200 and uncapped.

### viewer-4. One table for decision types, instead of five parallel lists
- Theme: refactor. Value: high. Effort M. Risk: medium-low; cover with the existing client check.
- READ: each type is listed separately in `SUBDECISIONS` (2707), the `isModal` chain (5270 on), the panel chain (5296 on),
  `wireDecisionPanel` (6822-6997, 176 lines) and a `commitXxx` function; some also in `AUTO_RESOLVABLE` (7957) and the label chain in
  `autoResolveDecision` (8041). The header of `viewer_checks.sh` records three types that shipped unanswerable because one list was missed
  (`lackey_put`, `echo`, `land_entry`).
- Change: `const DECISIONS = { discard: { modal: true, html, wire, auto }, ... }`. `SUBDECISIONS`, `isModal` and both chains become
  lookups. Most wiring is "click `[data-x]` commits its number", so a default `wire` covers it.
- `viewer_decision_types_check.js` finds `const SUBDECISIONS = [...]` by regular expression, so change it in the same commit.
- Removes about 150 lines. Do it before viewer-5 and viewer-7.

### viewer-5. The rejection file's "Reproduce" command leaves out `--full-enum`, and a second rejection overwrites the first
- Theme: bug. Value: medium. Effort S. Risk: none to play.
- READ: `SIDE_CHANNEL_FLAGS` (server.js:926) lists `--cast-order`, `--firebreathe`, `--jitte`, `--storage-hold`. `buildArgs` also
  adds `--full-enum`. The artifact stores `fullEnum`, with a comment saying that without it "the recorded verdict is not reachable",
  but the printed command does not contain it. It also omits the deck, profile, `--max-turns`, `--depth` and `--magus-upkeep-prompt`.
- READ: the file name is `<deck>_s<seed>_gi<gi>_t<turn>.json`, written with `writeFileSync`. Two stored rejections in one turn, or in
  two sittings of the same game, keep only the last.
- Change: print the whole `buildArgs(p, null, p.line)` result, shell-quoted, and delete `SIDE_CHANNEL_FLAGS` and `sideChannelArgs`
  (about 12 lines). Add the decision number and a counter to the name.
- Test: parse the printed command and compare it with `buildArgs`.

### viewer-6. The mulligan checker's deck list is missing 15 decks, and no script runs the check that would say so
- Theme: tests-tooling. Value: medium. Effort S. Risk: none.
- COUNTED: 87 committed `*.keepmodel.exhaustive.raw.json.gz` tables against 72 entries in `tools/mulligan/decks.js`. Missing: Beasts,
  Black Drain, CMC Burn, Clerics, Creatureless Burn, Elves, Keep Mana, Maze's End, Shades, Storage Lands, Stuffy Doll, Treefolk, Walls,
  Wellwisher Elves, Zombies. The list was last changed on 2026-11-26; the Elves table arrived on 11-27.
- Effect: these decks are absent from the dropdown until the user grants folder access.
- `build_deck_list.js --check` and `test/mulligan_app_check.js` both detect this. I found no caller of the latter in `test/*.sh`,
  `scripts/*.sh`, `scripts/*.py`, `.github` or the skills, and `mullgen.sh` does not mention the builder.
- Change: run `node tools/mulligan/build_deck_list.js` now; have `mullgen.sh` run it when a table is adopted; add `--check` to CI.

### viewer-7. The card grid is written out about 40 times; five multi-select panels are one panel
- Theme: refactor. Value: high for size. Effort M. Risk: low if the HTML is kept identical.
- COUNTED in index.html: 41 copies of `class="cardmini tdig`, 39 of the same `<img loading="lazy" src="${scryImg(c.name,'small')}"
  onerror=...>` text. A helper that builds such a tile exists (`cardMini`, 5417) but takes no option number or "AI pick" tag.
- READ: `digPanelHtml` (5507-5879, 373 lines) is about 20 branches of title, sentence, the same grid, and a decline button.
- READ: discard, dragon, sac_tutor, revive and rummage each have their own `...PanelHtml`, `toggle...`, `commit...Batch`, selection
  field and guard (6197-6341, 7316-7484), differing only in text, limit and whether zero is allowed. Discard sends a list of indices;
  the other four send one 0/1 flag per card.
- Change: `cardTile(c, {opt, def, sel, legal, caption, title, extra})`, `cardGrid(list, fn)` and `multiPick({title, body, min, max, ai,
  reply})`. Convert one panel at a time and compare HTML before and after.
- Estimate: the panels section is 2,434 lines and 179 KB (5464-7898); this should remove 700-900 of those lines.

### viewer-8. Prompts are chosen by matching the wording of `source`, in three places
- Theme: refactor. Value: medium. Effort M. Risk: medium: `source` is the replay identity, so it must not change.
- READ: the engine reuses the `dig` frame for many questions and marks which one with text such as "(may destroy)". COUNTED: 24 distinct
  regular-expression tests on `source` in index.html, plus 8 direct `d.source===` comparisons with card names. `src/main.cpp:5353-5561` tests the same
  tags again to write its `Note`, and `LineBuild.digPrompt` holds a third set. An unmatched tag falls through to the generic "look at the
  top N cards" text, which is the USER's Manabond complaint of 2026-11-19.
- Cards are also named in generic panels: "Bloodline Keeper", "Khalni Heart Expedition" and "Militia's Pride" are literal titles, so a
  second card using the same tag would be mislabelled.
- Change: `role` already exists on some frames (main.cpp:5328, `DigRoleScope`). Send it on every reuse of `dig`, and have the engine
  send `prompt: {title, body, yes, no}` from the one place that now writes `Note`. The page shows `prompt` when present. Keep `source`
  as it is. `digPrompt` and most `digPanelHtml` branches can then go.
- First step without engine work: move the remaining `digPanelHtml` branches into the `digPrompt` table, which Node can test.

### viewer-9. Split `index.html`; it needs no build step
- Theme: refactor. Value: high. Effort M. Risk: low if done as a pure move; it conflicts with every open viewer branch, so do it alone.
- COUNTED: 8,698 lines, 640 KB: 636 lines of style and 7,985 of script with 381 top-level names (349 functions). About 2,270 script
  lines are only comment.
- Suggested files, loaded in order by plain `<script src>` so globals keep working:

| File | From (lines) | Content |
|---|---|---|
| `play.css` | 7-643 | all styles |
| `state.js` | 711-800 | `S`, `cfg`, `post`, card images |
| `offers.js` | 856-1890 | hosts, badges, activations (shrinks with viewer-3) |
| `queue.js` | 1930-2457 | queueing, taps, repeat, loop, plan ahead |
| `board.js` | 2458-3990 | thumbs, zones, plan bar, hand, drag and drop |
| `commit.js` | 4033-4970 | commit, variants, verdicts |
| `panels.js` | 4973-7900 | decisions |
| `flow.js` | 7902-8696 | history, options, step, undo, save, deck list |

- Two things must change with it. The server serves only `/` and `/linebuild.js`: add one route with a fixed list of names. Six checks
  load the page by replacing the exact text `<script src="/linebuild.js"></script>` (client, deck_select, deck_beta, equip_target,
  upkeep_priority, search_default_async), and `viewer_modal_escape_check.js` and `viewer_decision_types_check.js` read the source as
  text. Give them one shared loader, `test/lib/viewer_dom.js`, first (viewer-14).
- Order: viewer-14, then the move with no other edits, then viewer-4 and viewer-7.

### viewer-10. The game state is defined twice and reset by hand in four places
- Theme: refactor. Value: medium. Effort S-M. Risk: low.
- COUNTED: about 90 different `S.` fields. `S` is built at 735 and again in `newGame()` (8327) with different fields (the first lacks
  `steps` and `checkpoints`; the second lacks `rest`). Lists of mode flags to clear are repeated in `advanceTo` (8109 on),
  `rollbackStep` (8372 on), `clearPlan` (1223) and `fireDig` (1540), and they differ. The comment in `newGame()` records a real bug from
  this: Jitte answers carried into the next game.
- Change: `newState()` used by both. Group fields by lifetime: `S.game`, `S.turn`, `S.frame`, `S.ui`. Replace `S.frame` and `S.ui` whole
  when a decision arrives or is undone, so a new field cannot be forgotten. This also hosts the first review's items 1 and 2.

### viewer-11. Loading the deck list parses a 640 KB file about 100 times
- Theme: inefficiency. Value: medium. Effort S (about 15 lines). Risk: very low.
- READ: `listDecks()` (server.js:1609) calls `deckMaturity` per list, which calls `benchState` (1136) and `manaState` (1174). Each call
  reads and parses its whole file; `manaState` also hashes the decklist. The comment above says "Read once per request".
- COUNTED: `test/mana_clean.json` is 641,634 bytes, `ref_bench.json` 10,425; 100 committed decklists (88 current, 12 archived). So about
  64 MB of JSON is parsed per page load, synchronously, while no other request is served. I did not time it.
- Change: read both files once in `listDecks()` and pass them down, or cache by modification time.

### viewer-12. Server: one reader for engine output, one runner, one waiter
- Theme: refactor. Value: medium. Effort S-M. Risk: low; behaviour covered by the save-parity and async checks.
- READ, in server.js: "find the decision or result block and parse it" is written six times (`runStepRaw`, `scanDecision`,
  `awaitIsession`, `runKeepHint`, `runAiHint`, `runSearchDefault`) and a seventh in `runValidate`. `awaitIsession` (495) and
  `awaitIvalidation` (517) are the same function apart from the marker. `runSearchDefault` repeats `spawnAsyncCollect`.
- `runStepRaw`'s `exhaustiveKeep` argument is `false` at both callers (`runStep`, `saveTrace`): remove it.
- `sess.buf` keeps the output of the whole game. Dropping what has been read after each frame is one line.
- Change: `parseEngineOutput(text)` returning decision, result, validation or error; `awaitBlock(sess, start, kind)`. About 100 lines
  less, and one place for the first review's items 5 (asynchronous spawns) and its UTF-8 fix.
- The file could then split into `engine.js`, `decks.js` (maturity, 995-1340), `session.js` and routes. Lower priority: at 1,936 lines,
  about 775 of them comment, it is readable now.

### viewer-13. Fixed default labels in some prompts do not read the engine's default
- Theme: bug. Value: low. Effort S; disappears with viewer-7.
- READ in `digPanelHtml`: Galadriel's reveal always tags the card "AI pick"; combat transform and combat crack always say "Keep it (the
  AI's default)"; attack pay and dies-to-library show no AI pick at all. None reads `d.heuristic_default`, which every frame carries.
  For transform and crack the text matches the engine's documented default today (main.cpp:5550-5572). I did not check Galadriel's.
- Change: the shared tile and decline button take the default from the frame.

### viewer-14. Test layout: one page loader, one block runner, and more in CI
- Theme: tests-tooling. Value: medium. Effort S-M. Risk: none.
- Coverage is good in breadth: about 8,600 lines in 18 `test/*.js` files, 37 test functions in `viewer_client_check.js`.
- COUNTED: `viewer_checks.sh` is 544 lines; its "is python here, is the binary here, run, report" block appears about 15 times. A
  `run_check "<title>" "<failure text>" <cmd>` function would remove about 150 lines. Move the long history paragraphs into each
  check's own header, where most of it already is.
- READ: CI (`build.yml:77, 84`) runs only the line-build and reference-safety checks. `viewer_decision_types_check.js` and
  `viewer_modal_escape_check.js` need only Node, and `build_deck_list.js --check` only the decks. All three could run there.
- READ: when jsdom is missing, `viewer_deck_select_check.js` exits 0 with "SKIP" while `viewer_client_check.js` exits 2. Use one rule.
- Gaps worth a test: viewer-1, viewer-2, viewer-5, and undo onto each multi-select panel (the client check calls `undo()` in three
  places).

### viewer-15. Three decklist readers in JavaScript, with different rules
- Theme: refactor. Value: low. Effort S. Risk: low.
- READ: `deckListOf` (server.js:90) accepts only `<card number=".." name="..">` in that order, decodes two XML entities, does not merge
  duplicates and does not strip " (SET)". `KeepCore.parseDecklist` (keepcore.js:327) is written to mirror `DeckLoader.cpp`. A wrong read
  affects only the "Plan ahead" picker. I could not test committed lists, since the snapshot has none. The engine is the third reader's
  reference; `folderDecklist` is a further copy of the file-finding rule kept in `deck_registry.py`.
- Change: move `parseDecklist` and `decodeXml` to `tools/lib/decklist.js` for both tools; delete `deckListOf` (15 lines).

### viewer-16. Rules knowledge held in the page
- Theme: refactor. Value: low-medium. Effort S each. Risk: low.
- The page mostly avoids this: costs, affordability and legality come from the engine. The exceptions I found:
  - `LB.oracleAbilities` and `LB.oracleCyclingCost` (linebuild.js:563, 580) read costs out of oracle text; `restCostInfo`
    (index.html:4452) matches that text to a plan action by equal mana cost to decide whether `{T}` is part of it. Two abilities with the
    same mana cost, one tapping, are confused. Change: have the engine add `taps: true` beside `activation_cost`.
  - `planCardFacts` (server.js:107) treats "not instant or sorcery" as permanent.
  - `sacBurstAuto` and `gyExileBurstAuto` predict the next frame's list to replay a multi-pick. They fall back to asking, so they are
    safe, but a single "pick N" frame (as `dragon` and `sac_tutor` have) would remove both. That changes the recorded reply shape, so
    existing references need the old route kept. Leave this last unless those frames are being changed anyway.

### viewer-17. Dead code to delete now
- Theme: dead-code. Value: medium. Effort S. Risk: very low. About 40 lines. Searched in `tools`, `test`, `scripts` and `src`, plus the
  worktree's `test`.

| Item | Where | Why it is dead |
|---|---|---|
| `kickedKFor` | index.html:1412-1415 | only its definition |
| `hasSacTag` | index.html:1797-1798 | only its definition |
| `S.skipGyLog` branch | index.html:7905 | read once, never set to true |
| `.thumb.sm` | index.html:172 | class never written |
| `#stagewrap h3` | index.html:134 | id never written |
| `#verdict .vthumbs`, its `img`, `.vlab` | index.html:427, 428, 430 | never written |
| `.vial .vrow` | index.html:466 | never written |
| `.lookoptrow`, `button.lookopt` and variants | index.html:469-473 | replaced by image rows |
| `.zone.targets .trow`, `button.tgt` and variants, `#tgtconfirm` | index.html:475-481 | replaced by board clicks |
| `#decpanel .dchip` and `b` | index.html:604-606 | never written |
| `LineBuild.choiceOf` | linebuild.js:1298 | only definition, export and comments |
| `LineBuild.isSacOut` | linebuild.js:100 | only definition and export |
| `exhaustiveKeep` argument | server.js:418, 456, 1561 | always false (viewer-12) |

- Exports nothing outside uses; keep the functions, drop the export. linebuild.js: `landDropsLeft`, `queuedLandGrants`,
  `offersLandAfter`, `topLandOffered`, `landPosition`, `karooPositionsOffered`, `queueEntryRestItem`, `CLUE_TOKEN`, `choicesOf`, `subOf`.
  server.js: `cancelSearchDefault`, `sessionFor`, `gameKey`, `PIN_BIN`, `benchState`, `manaState`, `referenceSafetyState`.
- Not dead, although a plain search suggests it: `.cnt.age/.hone/.luck/.p1p1/.m1m1/.verse` and `.ev-*`. Those names are built at run
  time from the engine's counter and event kinds (index.html:1227, 7926).

### viewer-18. Comments and documents: keep the rule, move the history
- Theme: docs. Value: medium. Effort M. Risk: none.
- COUNTED: about 2,270 comment lines in the page script, 775 of 1,937 lines in server.js, 695 of 1,506 in linebuild.js.
  `DECISIONS.md` is 1,417 lines and 294 KB, of which the registry takes about 850 lines (43-891), followed by dated incident notes.
- Many comments are the only record of a USER ruling, so do not strip them. Move the incident account to the design document it already
  cites, and leave the rule, the ruling's date and the link. Start with the server.js sections at 936-994 and 1300-1340.
- After viewer-4, the registry's per-type facts (panel, reply shape, auto-resolve) can be generated from the table; keep only the
  reasons by hand.
- `CLIENT_API` and `SERVER_API` are both 6 and must be raised together by hand; add an equality assertion to the client check.

## Suggested order
1. viewer-1, 2, 5, 6, 11, 17: small, independent, about a day of review between them.
2. viewer-14's shared loader, then viewer-9 as a pure move when no viewer branch is open.
3. viewer-4, 7, 10, which shrink the new files.
4. viewer-3 and viewer-8, which touch `main.cpp`; do them with the first review's items 4, 10 and 12.

## Healthy, leave alone
- `tools/mulligan/keepcore.js`: clear sections, no dependencies, streams large files, and says which C++ function each part mirrors.
  Its copy of the C++ table logic is deliberate and has a test against the shipped tables. It only needs that test to run (viewer-6).
- `tools/mulligan/build_deck_list.js`: small, with a proper `--check`.
- `linebuild.js` as a DOM-free shared module: the right pattern for the rest of the page. Its near-pure functions have a Node test.
- server.js: path checks, live-child reuse rules, and the cancel-and-cache handling of the search default.
- Inline scripts and no framework suit a local tool. I do not recommend a bundler, TypeScript or a rewrite.

## Coverage
- Read closely: server.js except lines 1356-1540 (session pin and save audit, covered by the first review); index.html 643-1010,
  1286-1560, 4033-4069, 4433-4481, 5005-5044, 5261-5350, 5507-5880, 6186-6260, 6822-7012, 7313-7500, 7807-8398; linebuild.js 440-608
  and 1370-1470; keepcore.js 1-140 and 300-900; decks.js and build_deck_list.js.
- Skimmed or searched only: the rest of index.html (activation options, `renderBoard`, `renderPlanbar`, `renderHand`, `wireBoard`,
  `renderChooseDialog`, `applyAccepted`), the rest of linebuild.js and keepcore.js, `tools/mulligan/index.html` (function list),
  `DECISIONS.md` and `README.md` (headings), and the tests (structure only).
- Not reached: refsafe.js (first review), browser rendering cost of full repaints, accessibility, `tools/replay`.
