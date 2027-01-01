# TurnSolver.cpp 130838-145375, second pass, first half of the unread code

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. READ = seen in the code. COUNTED = counted by script.
INFERRED = my reasoning. Nothing was compiled or run; no gain below is measured.

**In one paragraph.** The most useful items are a rule that removes "do nothing" from the Extra Turns search, three pieces of state
missing from the main search key, and two cheap savings in that key. The rest is duplicated code and storage-price machinery that no longer
serves the shipped setting. The state-key builder itself is in good order: most fields I first thought missing are folded or explained.

## Findings, most valuable first

### TurnSolver_cpp_10x-1. Extra Turns: below seven mana, main 1 has no "do nothing" option (bug, high)
- **READ, 130901-130917.** In any solver enumeration for this deck, before combat, with `AvailableManaPool < 7`, every plan without a land drop
  is deleted whenever at least one plan has one. The pass goes too, and so does "cast now, play the land later". Default ON
  (`MTG_ET_FORCE_EARLY_LAND`). There is no budget test, so the lines are missing at every budget.
- **Why it matters.** It conflicts with three project rules: "do nothing" is offered at every search root; a line must be findable at a large
  budget; heuristics live in providers. Here the engine itself holds the constant 7. The first report listed the switch as "settled" (10-15); its checker
  noted that it removes options. The missing pass was not reported. I found no recorded approval of the rule in `docs/` or `test/`.
- **Change.** Smallest fix: always keep the empty plan. Better: move the rule into the Extra Turns provider as an ORDER (land plans first), so
  that a small budget still favours them.
- **Play.** Can change, Extra Turns only. **Lines** ~15. **Risk** medium: the comment says the rule fixed a real horizon problem. **Effort** S.
- **Check.** Compare per game at `--depth 8 --budget-ms 0` with the switch on and off, then smoke for the deck.

### TurnSolver_cpp_10x-2. The search key forgets three pieces of permanent or card state (bug, medium)
I compared every field of `GameState`, `Permanent`, `Player` and `Card` with `BuildSimKeyBase` (135916-136980) by script, then checked these three by reading.

| Missing | Why it matters | Where it is set or read |
|---|---|---|
| `Permanent::gained_control_this_turn` | A creature stolen this turn cannot attack; one stolen last turn can. The key folds only `entered_this_turn` (136761). "Steal on turn 5, sorcery on turn 6" and the reverse can meet on one key | set at `SpellEffects.h` 21067, 26102, 50307, 64583; read at `Permanent.h` 1097, 1108 |
| `Permanent::garth_chosen_mask` | Which of Garth One-Eye's names are used up, for the rest of the game | `SpellEffects.h` 20041-20047 |
| `Card::m_impulse_no_land` | A land exiled by Apex of Power cannot be played; the same land staged by another card with the same expiry can | set at `SpellEffects.h` 42417; read at `LandPlay.cpp` 484, 575, 716 |

- `FoldPhysicalCards` (131632) folds the first two, and `Dominance.h:1777` folds the Garth mask, so the plan caches and dominance check are safer than the leaf and line caches.
- **Not shown to happen in a game** (INFERRED). The third needs a deck with both kinds of card; deck lists are not in the snapshot.
- **Change.** Three folds, each only when the value is non-zero, so all other keys keep their value. ~4 lines.
- **Play.** Can change only where a wrong hit happens today. **Risk** low. **Effort** S.
- **Test.** Two boards that differ only in the field must give different keys.
- **Prevent.** The size guards in `Dominance.h` catch new fields, not old omissions. A unit test that flips each field and expects either a new key or an entry in a written "left out because" list would catch both.

### TurnSolver_cpp_10x-3. Every search key walks both libraries twice (inefficiency, medium)
- **READ, 136417-136432.** The first loop hashes the full ordered library into one value and folds it. The second, under `shuffle_keys`, folds the same card names, in the same order, again.
  `shuffle_keys` is `SearchShuffleEnabled()`, which is ON unless `MTG_NO_SEARCH_SHUFFLE` is set (`SpellEffects.h:3337`). So the shipped setting always pays for both, for both players. The first loop came later
  (2026-08-20) and carries all the order information; line 136397 folds the front card a third time.
- **Known neighbour.** `perf_hot-2` proposes caching the digest in `Library`. This is simpler, needs no cache, and can land first.
- **Change.** Delete the second loop, or, to keep its 128-bit strength, accumulate two 64-bit values in the first loop and fold both. I recommend the second form.
- **Play.** Every key value changes; which states are equal should not. Smoke digests and units should be identical. **Lines** ~10. **Risk** low. **Effort** S.

### TurnSolver_cpp_10x-4. `ObservedResolutionContext` and `ObservedNativeBreakpointContext` are one function written twice (refactor, medium)
- **COUNTED.** 137752-137845 and 137847-137950: 79 of the first function's 85 code lines occur in the second, in order. The first refuses in a few more
  contexts (`g_cantrip_order_site`, `CurrentPlanTraits`, `g_line_seq`, line holds, `g_line_unpaid_cost`, `g_bp_hand_before`, `g_apd_depth`). The second allows them and appends the breakpoint fields.
- **Why it matters.** Both are a list of about 60 thread-local pins that must be complete. A new pin added to one copy only is a silent wrong match.
- **Change.** `CommonObservedContext(state)` with the shared refusals and the shared vector. The first function adds its extra refusals before the call; the second appends its fields after it.
- **Lines** -80. **Play** byte-identical. **Risk** low; `test/unit/test_observed_continuation.cpp` covers this area. **Effort** S.

### TurnSolver_cpp_10x-5. Exact-price machinery outlived the price it was built for (refactor / dead-code, medium)
- **READ.** Lazy plan lists used to be charged at the size of the full list. Since 2026-10-28 they are charged at their stored size (`MTG_PLAN_CACHE_STORED_PRICE`, default ON, 132512-132526).
  The old prices, `PbLazyListBytes` (132482) and `BpLazyFullBytes` (132493), are now called only on the `=0` branch (132823, 133023, 167109) and in tests. `EntryHeapBytes` (131586) has one more live use: a conversion test at 133830.
- **What still pays for it.** `PbLazyCompactPreparedActions` deep-copies every plan it considers to prove that a copy has the same byte price (`copy_price_exact`, 133621). `InternLast` deep-copies a plan
  for the same proof (132447). `PbLazyCompactLandSearchActions` refuses a conversion when the old price would differ (133830). This runs on Triple Triad lists that comments size at hundreds of thousands of plans.
- **Change, in two steps.** (a) Delete the switch, the two old price functions and their test checks. (b) Replace the deep copies by a capacity check without copying, or drop the exactness condition.
- **Caution.** The comment at 6266 says stored capacities decide admission "i.e. play wherever the pool binds". The later priced ledger (131976-132270) is meant to make that untrue. Settle this before step (b).
- **Lines** ~60 for (a). **Play** (a) byte-identical at the default; (b) needs units compared with a binding pool (`MTG_PLAN_CACHE_KB=1`). **Risk** low / medium. **Effort** S / M.

### TurnSolver_cpp_10x-6. The search key repeats hand scans and per-player work (inefficiency, low)
- **READ.** Inside the two-player loop of `BuildSimKeyBase`:
  - Three separate walks of the hand ask "does any card read this counter?": cards drawn (136175), life gained (136221), cards cycled (136316). The cards-drawn walk runs on almost every key in our own turn, although few decks hold such a card.
  - `coin_flip_events_by_card`, `coin_flip_salt` and `phased_out_permanents` (136331-136352) belong to the game, not to a player, and are folded twice with the same content.
- **Change.** Three deck flags set once, like `deck_reads_lifegain_in_play`, tested before each walk. Move the coin and phasing block out of the loop.
- **Lines** ~25. **Play** same equality of keys; units should be identical. **Risk** low, if the flags also cover cards a deck can create or fetch. **Effort** S.

### TurnSolver_cpp_10x-7. `ScalarStateDiffForDiagnostics`: 159 hand-written lines, 66 of them for deck constants (style, low)
- **COUNTED, 138003-138166.** One long `if (stored.X != now.X) { d += " X=" ... }` per field. 66 name a `deck_*` field, which is set once per deck and is the same on both sides of any comparison inside one game.
- It has two callers, both diagnostic text (138184, 166212).
- **Change.** Drop the `deck_*` lines and write the rest with a local macro `DIFF(field)`. Or share the member table proposed in `merged-refactor` row 7.
- **Lines** -66, and the rest become short. **Play** none. **Effort** S.
- **Same pattern, new sites:** `PbPlanMemberDiff` (132317-132441, about 120 members), used only by `MTG_INTERN_DIAG`, whose investigation is written up in `triple-preparation-branching-20261218-claude.md:1023`. Both can go together.

### TurnSolver_cpp_10x-8. Two copies of the action-interning helper (refactor, low)
- **READ.** The `intern` lambda at 133678-133694 and at 133776-133793 is the same code; the second adds one `exact` result. Each has its own `action_index` map.
- **Change.** `struct ActionPoolIndex { pool; index; int Intern(const Action&, bool* exact = nullptr); void Truncate(size) }`. `Truncate` also replaces the hand-written rollback in the land-search version.
- **Lines** -25. **Play** byte-identical. **Risk** low. **Effort** S. Do it after item 5, which may remove `exact`.

### TurnSolver_cpp_10x-9. Small items (style, low)
- **Uncached environment reads.** `EnvOn("MTG_AXES_MEM_TRACE")` at 130930 runs on every plan enumeration and is evaluated before the cheap size test. The same flag is cached at 117820. `EnvOn("MTG_ET_CHAIN_STATS")` runs up to twice
  per chain trial (139243, 139289). Use a `static const bool`. Two edits, no play change.
- **Card names in engine code.** 137983 and 137993 name "Imperial Recruiter" and "Tavern Scoundrel" (`ObservedCoinNativePhaseSupported`, called from `AIEngine.cpp:4830, 4869`); 139200 names "Snow-Covered Island"; 136389 names "Kaheera, the Orphanguard", next to the
  number test 300000 that already identifies the card. The first two belong in the Coin Flip provider.
- **`ApproxReplayTraitsBytes` (130989) under-counts.** It descends into nested `breakpoint_casts` but does not count their storage, while `ApproxActionPayloadBytes` (131021) counts one level. This only loosens a memory limit. Fold it into item 5.

### TurnSolver_cpp_10x-10. The comment above the search key describes an older key (docs, low)
- **READ, 135788-135798.** It says the graveyard, exile and stack are never read and are left out, and that the library is "keyed by remaining size + top card". The function folds the whole ordered library (136417), the graveyard for every deck with a graveyard reader, and the size of the stack.
- It matters because someone deciding whether a new field needs a fold will read this first. Replace it with the current rule and the "left out because" list from item 2. **Effort** S.

## New sites of known patterns
- Diagnostic code inside the hot file: `ttprobe` (139365-139430, about 65 lines) belongs with the instruments of 10-13. Its results are in `snow-exact-unit-reductions.md:14` and `vampires-search-cost-2.md:37, 278`. Ask before deleting; it was reused more than once.
- `MTG_ROLLOUT_HORIZON` is also tested in `NoWinLeafMemoArmed` (137688); already covered by 10-6.
- `prepcensus` (133311-133475) is about 165 lines of counters for `MTG_PREP_CENSUS`, on top of the level-4 dump in 10-8. If that dump goes, review levels 2 to 4 here at the same time.

## Checked and healthy
- **`FoldPhysicalCards` (131632-131859).** Each group states what went wrong without it. `ring_bearer`, `temp_indestructible` and `islandize_target` are absent here but are in the base key.
- **`ClearPerGameCaches`.** Each clear says which cross-game leak it closes. The known Coin Flip gap is in `merged-bugs`.
- **Kill-only and edge-bound helpers (137000-137380).** Small, named, and each has a verify mode.
- **`ObservedPhaseMatches` (138170).** Compares the whole board before the context, so a key omission cannot cause a false match there.
- **Extra-turn chain trial (139182).** Its price cap and mana floor only skip a shortcut; the ordinary search still runs afterwards.
- **`PbLazyAppend` (133523).** Offsets are rebased consistently and there is a verify mode.

## Coverage
**How the range was split.** Stretches the first reviewer did not read closely, in file order: 130838-131113, 131485-131866, 132000-132130, 132316-132541, 133053-133110, 133312-134343, 135374-138560, 139151-139519,
140087-144088, 144309-145375. That is about 10,700 lines. The first half ends near 139,200; I continued to 139,440. **The colleague's half starts at 140087.**

- **Read with comments:** 130838-131113, 131485-131866, 132000-132130, 132316-132541, 133053-133110.
- **Read with most comment lines removed:** 133340-133871, 135506-137700, 137700-138000, 139151-139440. A wrong comment there could have escaped me.
- **Skimmed:** 133872-134343 (test-only storage checks, already covered by 10-3), 138000-138166 (counted by script).
- **Not reached:** 135378-135505 (three more test functions), 138180-138424 (`ApplyObservedPhase`, `ApplySecondMainInSearch`, `EtChainStateKey`), 138425-138560 (the first reviewer read part), 139440-139519 (`exhprobe`, listed in 10-13).
  `ApplySecondMainInSearch` (138276) is the one worth a later look.
- **Limits.** Deck lists are not in the snapshot, so I could not say which decks reach item 2. The field comparison finds names, not meaning; I checked only the fields reported here.
