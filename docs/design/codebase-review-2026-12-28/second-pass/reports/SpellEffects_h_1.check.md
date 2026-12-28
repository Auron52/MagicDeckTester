# Check of SpellEffects_h_1.md

Read-only: greps and code reading, nothing run. `:N` = `src/core/SpellEffects.h:N` in the snapshot. The snapshot has no
`decks/` or `references/`; those counts were re-taken in `.claude/worktrees/shrines-rb`.
All 20 items were looked at. None is refuted outright. **Three proposed changes would do harm if applied as written: 2, 7(c), 13.**

| Id | Verdict | Short reason |
|---|---|---|
| 1 | corrected | Fact right; "high" not supported; change list misses `Dominance.h` |
| 2 | corrected | Gap real; refusing `temp_indestructible` would undo a sound fold, so key it; one caller stays wrong |
| 3 | confirmed | Bodies identical test for test |
| 4 | confirmed | Third unlogged site at :3470 |
| 5 | corrected | Misses four more ungated writes, in the float drain |
| 6 | confirmed | One trap: the sixth walk's card is not in the anthem list |
| 7 | corrected | (c) is wrong for Niv-Mizzet, Parun |
| 8 | confirmed | Counts reproduce |
| 9 | confirmed | |
| 10 | confirmed | 39 references reproduced |
| 11 | corrected | All dead or finished; (h) is larger than stated |
| 12 | confirmed | Two sub-levers and one missing reader to add |
| 13 | corrected | "Every put site" double-doubles four sites; misses six raw sites; no deck moves today |
| 14 | confirmed | |
| 15 | confirmed | |
| 16 | confirmed | |
| 17 | confirmed | |
| 18 | corrected | `using` names cannot keep the call sites |
| 19 | confirmed | Advice; sizes not re-derived |
| 20 | confirmed | 20.7 is optional |

## Corrections

### 1. Quest anthem walk: true, but medium, and the change list is incomplete
- Confirmed: `HasQuestAnthem` is computed over all cards (`CardDatabase.cpp:1397-1403`). Argument counts reproduce (13 calls with 3,
  41 with 5, 3 with 7, 7 with 8 including the definition). Only Angels, Fungus and Minotaur hold the three cards.
- **Value.** The quoted 59.1% / 25.6% is Fungus, which plays the card and so gains nothing from a deck stamp; it also predates the
  prefilter. The main board loops already pass the list (`Combat.cpp:392, 651`; `TurnSolver.cpp:18896, 19031, 27602, 46253, 46329`).
  What remains is the 54 list-less calls. Some do run per creature or per hand card (`TurnSolver.cpp:18266, 21316, 56090`).
  `perf-pass-2026-09-11.md:79` puts the whole function at 1.87-3.43% on the decks measured then. So: medium, share unknown.
- **Missing steps.** `Dominance.h:776` has `static_assert(sizeof(GameState) == 2064`, and that file keeps a written classification of
  each new field. Use the bitfield run beside `deck_has_chosen_color_pump` (`GameState.h:1561`) and add a "deck constant, nothing
  to fold" line. Fix the comments at `CardDatabase.h:6923` and `CardDatabase.cpp:1396` too.

### 2. `LandfallTargetFoldKey`: right gap, wrong remedy for one field
- Confirmed: the body (:14112-14190) names none of `ring_bearer`, `ring_blocker_sacrifice_pending`, `temp_indestructible`,
  `islandize_target`, although the comment promises "identical in all state". The full key and equality read them
  (`TurnSolver.cpp:85127-85135, 136781, 136891, 136907`).
- **Do not refuse on `temp_indestructible`; mix it into the key.** Boros Charm sets it on every permanent we control (:32293-32300).
  A refusal would turn a board of identical creatures into singletons, which loses a sound collapse. :45755-45758 states the same
  principle for team pumps. Refusing is fine for the ring fields and `islandize_target`, which are per object.
- **The proposed change does not reach `StealAttackBodyKey`.** It clears `temp_indestructible` on its copy (:45772) before calling the
  key and does not mix it back (:45778-45783), although its comment says cleared fields are "mixed back in BY VALUE". Add the bit there.
- Value: medium. No game is known to hit it, and the report says so.

### 5. Audit counters: four more writes, probably the busier ones
- Confirmed: the listed writes do not test the audit level, and `PrepayWildTrack()` is true whenever the default-on lever is.
- Missed: :60140-60141 (`g_pwt_refused_units`, `_real`: every refused colour pip in the enforced drain) and :60156-60157
  (violations, lever off). The drain runs per payment, so gate these too.
- Gating is safe: the only other readers (`ManaPayment.cpp:1953, 2072`) are themselves under audit level 2 or more.
- The link to poor thread scaling is a guess, as the report says. The first review's item 10 gives other candidate causes.

### 7. Part (c) would break a card
- The report says all six unguarded clauses are "whenever YOU cast". Checked against `cards.json`: five are (Mana Cannons, Ancient
  Cornucopia, Aria of Flame, Worthy Knight, Kor Spiritdancer).
- **`cast_trigger_instant_sorcery_draw` (:9647) is not.** Niv-Mizzet, Parun reads "Whenever **a player** casts an instant or sorcery
  spell, you draw a card", and the comment above the clause says so. Leave it without a controller test.
- Parts (a) and (b), and the three early `continue`s, are as described. The `enter_watcher` precedent is real (:11603).

### 11. Dead code list
- a-g, i-k: references re-grepped over src, test, scripts, tools, docs, `.claude`; all as stated. For (a), the live functions
  `HasTopSpellCastPermission` and `PlayableTopSpellNumber` replace both test calls.
- (c): :13065 says the database test is "kept as the cheap first test", so its author kept it on purpose. It is still always true with
  the shipped card file, so deleting it is byte-identical.
- **(h) is under-counted.** There are five environment reads, not six (:7841, :27039, `main.cpp:4674, 4770`, `TurnSolver.cpp:3751`),
  but the `TurnSolver.cpp` one is used at 12 further places (23800, 25065, 25104, 31021, 53508, 56569, 56723, 57235, 57463, 59152,
  93504, 105783). Plan for some 20 edits, several inside compound conditions, not "about 12 lines".

### 12. Additions
- Every reader and use site reproduces. The doc lines the greps hit describe these as adopted or fixed; I did not read those docs in full.
- `LackeyDeclineOn` (:203, default on, one use at `TurnSolver.cpp:121527`) has the same shape but is not in the table.
- Two levers own sub-levers that "read nothing while it is off": `GOBLIN_ECHO_LAND_DROP` under `PLACEHOLDER_ECHO`, and
  `TECTONIC_KEEP_LAND` under `PLACEHOLDER_TECTONIC` (`HeuristicArm.h:743, 745`). Fix their comments; do not delete them along with the parent.

### 13. Counters: do not convert "every put site"
- Confirmed: the inconsistency, the stale comment (:5418-5430), and the 14 `AddPlusCounters(` lines.
- **Four `AddPlusCounters` sites already shift by hand** (:5757, :11627, :11650, :14525). Swapping the name alone doubles twice; remove
  the shift too. :5757 must keep `pre_shift`, the doubler count from before the event. :47753 is a what-if copy, not a put.
- Missed: raw +1/+1 `counters.Add` calls that also skip doubling, at :15417, :22158, :27898, :29898, :40323 and :64975, besides :11952.
  :15387 (Giada) is a further undoubled `AddPlusCounters`.
- The unanswered question: Fungus (and its two archived lists) is the only deck with a doubler, and it holds none of the watcher
  cards the report names. So nothing moves today. This is protection for a future deck: value low to medium.

### 18. Scope template: `using` aliases will not work
- An alias `using XScope = ScopedSet<T>` cannot carry WHICH variable to save, and a `thread_local` cannot be a template argument (its
  address is not a constant expression). `XScope s(value)` would have to become `ScopedSet s(g_x, value)` at each call site, or each
  name stays as a thin derived struct. That cuts the claimed 80 lines.
- `PayOwnPipsScope` (:1809) saves five ints from a `ManaCost`, so it is not a plain "save, set, restore" of one value.
- The copying point is right. The cheap first step is to delete copying on the ones that allow it.

## Notes on confirmed items
- **3:** the prefilter branch with `nullptr` runs exactly the second body. Same for `HasHasteFromLords`.
- **4:** `DrawIntoHand` writes no log line itself, and `TrickDraw` is already used in the same function, so no double line.
  `DrawTriggeredNow` (:3470) has the same gap.
- **6:** the sixth walk (:10190) cannot simply take the anthem list: `GatherBoardSources` does not admit `attack_count_team_power`.
  Add it there first, or that bonus vanishes wherever the list is passed.
- **8:** `FireOppLifeLossWatchers` returns at once for amounts <= 0 (:12139), so the "calls it for 0" difference is harmless.
- **9:** the only difference is the missing `RippleTraceNoteShuffle()`, a diagnostic.
- **10:** 264 references carry `opponent_land_model`; 39 of them lack `opponent_land_entry`.
- **17:** 358 .cpp and 4 .h files include the header.
- **20.7:** `PermanentIsEnchantmentNow` is documented as "the ONE reader" for the shroud grant. Drop the unused argument, keep the name.
