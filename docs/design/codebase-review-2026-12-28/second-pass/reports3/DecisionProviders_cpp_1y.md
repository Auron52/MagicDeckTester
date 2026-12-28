# src/ai/DecisionProviders.cpp, lines 1-15258: second half of what the first reviewer skipped

Read-only; nothing was built or run. "READ" = read in the code or docs, "COUNTED" = counted by grep, "INFERRED" = reasoned, not run.
Line numbers without a file name are `src/ai/DecisionProviders.cpp` in the review2 snapshot.

**Overall.** This stretch is in fair shape. I found no unreachable function and no bug with a known failing game. The most useful items are
one fixed limit that conflicts with your "no widths" rule, comments that state the opposite of the shipped default, and attack-hold code
that computes the same answer two or three times.

## Findings, most valuable first

### DecisionProviders_cpp_1y-1. The searched Karoo bounce is cut to three lands at every budget (bug, high)
- **Evidence (READ).** `BounceSearchCandidates` ends with `if (out.size() > kBounceSearchWidth) { out.resize(kBounceSearchWidth); }` (9531).
  The constant is 3 (`src/ai/DecisionProvider.h:5145`). Untapped lands fold only by name, tapped state and depletion count (9513), so a board with
  four or more different untapped lands loses the fourth. No budget brings it back; only `MTG_UNPRUNE` does.
- The comment above it (9523-9525) says no rule can drop a needed candidate. That covers the front land only, not the ones cut here.
- **Second, smaller hole.** With no land in hand, all tapped lands with the same re-entry class share one key, `"T*c"` or `"T*t"` (9507-9509).
  The header gives the reason: the returned land is "next turn's drop", so its colour does not matter. The code does not check for a
  land drop still open this turn. With one, the land is replayed now and its colour matters.
- **Change.** (a) Remove the cut, or first count how often `out.size() > 3` with the existing `MTG_BOUNCE_STATS` census. If wide menus cost too
  much, narrow by a rule about colours, not by a count. (b) Add "no land drop left this turn" to the `T*` condition.
- **Other sites to change for (a).** Fixed arrays and index checks use the constant: `src/ai/TurnSolver.cpp:37401-37440, 115977, 122905` and
  `src/core/LandSearch.h:637` (a stride, so stored indices change meaning).
- **Size** about 30 lines. **Play:** can change in decks with Karoos. **Risk:** medium. **Effort:** M for (a), S for (b).

### DecisionProviders_cpp_1y-2. Comments that contradict the shipped mana and draw rules (docs, high)
- **11469-11483.** The first line says `MTG_DORK_TAP_LAST` is "DEFAULT ON, adopted 2026-08-26". The next paragraph starts "NOT adopted despite the
  numbers" and ends "adopting this half alone ... is a losing trade". The code is ON (11486), and `docs/design/mana-creature-tap-order.md:3` says
  adopted. Delete 11471-11483 and keep one line pointing to that document.
- **11441** names an off switch, `MTG_NO_DORK_TAP_LAST`, that no code reads (COUNTED: this comment is its only mention). The real one is `MTG_DORK_TAP_LAST=0`.
- **10775-10779** say `IdealOrderCantripMaxMv` is 2 and that Expressive Iteration, Light Up the Stage and Treasure Hunt qualify. The value is 1
  (10793), so they do not; 10784-10790 explain the change. Keep only the second paragraph.
- **13707-13716** argue that casting Invigorate first "defeats the very play" the order wants. The recorded A/B found the reverse: rank 21
  neutral, rank 17 worse by 0.0130 (`docs/design/cast-order-ideal-with-ranges.md`, table near line 868).
- **11063-11067** describe Rolling Earthquake but sit above the Walking Ballista block; its code is at 11086.
- **9827** calls the Extra Turns chain value "Experimental"; 9832 says it is on by default.
- **Size** about -30 lines. **Play:** none. **Risk:** none. **Effort:** S.

### DecisionProviders_cpp_1y-3. One attack decision, evaluated two or three times (refactor, medium)
- **Evidence (READ).** `DorkAtkContestedKindBase` (10685-10763) calls `prov.AttackWith(s, p)` for each creature. That already runs
  `HoldManaSourceForCollapsedMain`, `HoldForCombatAuraSwap` and `ShouldAttackWith` (10579-10585). For each creature that stays home it then calls
  the first again (10734) and either the second (10736) or the third (10740), only to learn which one refused.
- `HoldManaSourceForCollapsedMain` counts mana sources over the board and walks the hand for every creature. The counts are the same for
  every dork on one board. `Main2SpendsCreatureMana` (10612-10623) repeats that count line for line from 10296-10311.
- **Change.** (a) Add `CountDeferredMainMana(s, active) -> {total, creature_src}` for the two copies. (b) Make an internal `AttackVerdict(s, p)`
  return the reason (must attack, ping hold, mana hold, swap hold, provider, attack); `AttackWith` becomes a test on it and the contested
  check reads the reason. (c) Split the 156-line hold into "is this dork a candidate", "what does the hand need" and "exalted release".
- **Size** about -40 lines plus moves. **Play:** byte-identical if the order of tests stays. **Risk:** low to medium: executor and rollout share it, so
  change it once for both. **Effort:** M. I did not measure its share of run time.

### DecisionProviders_cpp_1y-4. The end-step hold check is written twice and one use is only for statistics (inefficiency, low)
- **Evidence (READ).** The loop at 10652-10657 is the body of `EotHoldContested` (10677-10682). When a dork kind has already won, 10649 runs
  the whole check just to bump an atomic counter that a census line prints (`src/ai/TurnSolver.cpp:144168`).
- **Change.** `return EotHoldContested(s) ? 4 : 0;`, and count shadowed holds only when the census is on.
- **Size** -7 lines. **Play:** byte-identical. Only decks with Incandescent Soulstoke reach it. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1y-5. `HoldForCombatAuraSwap` solves the same problem again for each mana creature (inefficiency, medium)
- **Evidence (READ).** 10421-10506. The set of creatures to hold depends on the board, not on `p`, yet every mana creature asked about copies
  the game state (10458), pays once (10473), then lists up to 1,023 subsets (10481-10488) and copies the state again per subset tried (10492).
- **Change.** Move the search to `SwapHoldSet(s) -> small list of card numbers`, computed once per attack declaration and passed or cached with the
  declaration; the per-creature question becomes a lookup. Undo the tap changes instead of copying the state for each subset.
- The cap of 10 creatures (10481) ignores the later ones by battlefield order. Sorting by power before the cut would be safer.
- **Size** about 30 lines touched. **Play:** byte-identical below the cap. **Risk:** low; a cache needs a key, a passed value does not. Reached only when a
  combat Aura swap is pinned (Bruna). **Effort:** S-M.

### DecisionProviders_cpp_1y-6. Levers in this stretch that can be deleted (dead-code, medium)
| Lever | Where | Why | References |
|---|---|---|---|
| `MTG_DORK_FORCE_HOLD_TURN` | 10265-10276 | One-off diagnostic, default 0; its question was answered (gi852) | `antilife-main-phase-split.md:812, 815, 880` only |
| `MTG_AL_SWORDS_RANK` | 13717 | A/B settled: 21 stays, 17 is worse. Replace by the number 21 | `cast-order-ideal-with-ranges.md:866` only |
| `MTG_ET_T1_TAPPED_FIRST`, `_T3_MYRIAD_PREFER`, `_EARLY_RAMP_VALUE`, `_MASTERY_BEFORE_NEXUS`, `_FINISHER_VALUE` | 9647, 9808, 9839, 9942, 9744 | On by default. COUNTED: not named in docs, tests, scripts or tools, and no per-job slot. I found no record of their A/B | none |

- The first two are byte-identical to remove. For the Extra Turns five, ask whoever owns that deck first: the rules stay, only the
  off switches go. Record in `analysis-Extra Turns.md` that no measurement was found.
- `MTG_ET_FINISHER_VALUE` also reads `getenv` directly (9742-9746) and `T3_MYRIAD_PREFER` is read on each call (9808, already known). If kept, use a static `EnvOn`.
- `MTG_ET_CHAIN_VALUE` is read by four separate statics (9740, 9833, 9957, 9996). Use one helper.
- **Size** about -35 lines. **Play:** same. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1y-7. Morph has fifteen on-by-default switches (dead-code, medium)
- **Evidence (COUNTED).** Fifteen `MTG_MORPH_*` flags between 14168 and 14542, all read with default true. `analysis-Morph.md` records each one (items A-E, R8-R13,
  INT-15), several with your ruling. Together they make the short rules hard to see: `MorphLargestTrickTargetOn` and `MorphInt8Open` guard most hooks,
  and `MorphInt8Open` is declared ahead twice (14260, 14297).
- `test/unit/test_morph_pumps.cpp` names six: `BERSERK_FIRST_LETHAL`, `FETCH_RULE`, `NO_POSTCOMBAT_SACUP`, `NO_POSTCOMBAT_TRICK`, `SAMETURN_HARD_CAST`, `TBR_DEAD_FOLD`.
- **Change.** Remove the switches the tests do not use, starting with `CAST_ORDER_R8`, `REDIRECT_GROUP`, `DEN_FLIP_INLINE`, `VINES_KICKED_ONLY`, `TBR_OTHER`, `TIE_NONMANA`.
  Keep the rules and `MTG_UNPRUNE=tricktarget`, which reopens most of the prunes. Decide on `BERSERK_FIRST` last: the lethal-only amendment sits on top of it.
- **Size** about -50 lines plus slots. **Play:** byte-identical. **Risk:** low. **Effort:** M. Tell the USER, since these were USER rulings.

### DecisionProviders_cpp_1y-8. A second opponent-draw rule still hides the two-turn deck-out (bug, low; your ruling)
- **Evidence (READ).** `DrawXCandidates` offers the largest payable X when the lethal X is too expensive (11168-11173). Its comment says leaving it out
  "made [the line] unfindable at any budget". `OpponentDrawCandidatesFor` (11218-11222, Garth's Braingeyser and Unite) still offers only
  the lethal count, and its comment says fewer cards "decks nobody".
- **Change.** The USER approved the second prune on 2026-11-17, so ask: should it follow the first? If yes, add the same `else if` line.
- **Size** 1 line. **Play:** can change in decks with those cards. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1y-9. The default for {X} spells is the largest X only, and its comment names a line that loses (bug, medium; needs a check)
- **Evidence (READ).** `GenericProvider::XCandidates` returns `{ max_affordable }` for every {X} spell without its own case (11107). The comment admits
  a counter-example: "a turn where holding mana for a second spell beats max-X" (11097). Four classes were given the full range later, each with a
  note that the rule "is WRONG for it" (11052, 11073, 11086).
- The callers size `max_affordable` from the whole turn's mana, for example `src/ai/TurnSolver.cpp:52561` and `54152`. **Not checked:** whether a later step
  lowers X so that a second spell fits. If it does, the comment is wrong instead of the code.
- **Change.** Check that first. If nothing lowers X, offer the values that leave room for each other castable hand card, or the whole range.
  Seven providers already override this hook.
- **Also:** the 0-to-max loop is written three times (11056-11059, 11075-11078, 11088-11091); one `XRange(lo, hi)` saves about 12 lines.
- **Play:** can change for the first part. **Risk:** medium (wider menus). **Effort:** S to check, M to change.

### DecisionProviders_cpp_1y-10. `AntiLifegainProvider::FetchCandidates` copies and repeats (inefficiency, low)
Adds to the known finding that this function is ranked twice per fetch.
- 13470: `const std::vector<Color>& prod = d ? d->params.produces : std::vector<Color>{};` looks like a reference but copies the vector for each
  matching library land, because one side is a temporary. Use a static empty vector. This is the only such site for colours in `src/` (COUNTED).
- `n_black_src` and `n_white_src` (13269, 13282-13283) always equal `src_cnt[Black]` and `src_cnt[White]`. Delete them.
- 13355-13366 and 13386-13396 are the same test on two subtypes. Make it `has_land_type(subtype)`.
- 13412-13416 and 13426-13430 spell out the five colours twice.
- To shorten it, split into supply, demand, critical subtype and scoring, and compare candidates as one `std::array<int, 8>` in place of the nine-branch chain at 13539-13547.
- **Size** about -45 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S-M.

### DecisionProviders_cpp_1y-11. Extra Turns value functions: fixed units, repeated scans, a state copy per Island (refactor, low)
- `WalkBuybackValueBonus` and `LensImprintValueBonus` return `6 * 100`, `-10 * 100`, `100 * ...` (9984, 9988, 9990, 10029, 10036), while the sibling functions
  use the `dmg_unit` they are given. If the unit changes, these two go wrong silently. Pass the unit or name the constant.
- "Is this a turn spell" (`extra_turns_on_resolve > 0 || expropriate_vote`) appears six times (9768, 9904, 9917, 9976, 10082, 10158) and "is this a draw engine" six
  times (9818, 9874, 9881, 10057, 10075, 10164). Two one-line helpers would remove the risk of missing one.
- With one Lens in play, `LensImprintValueBonus` copies the state and pays for a Lens for each Island offered (10017-10028). Identical Islands with the same
  tapped state get the same answer.
- **Size** about -20 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1y-12. Four different tests for vigilance in the attack rules (bug, low; no failing game known)
- **Evidence (READ).** `CreatureHasVigilance` (`src/core/SpellEffects.h:7990`) covers the keyword, the until-end-of-turn grant, equipment and Auras.
  `HoldForCombatAuraSwap` uses it. 10282, 10520 and 10722 test the keyword and the temporary grant only. 10539 (Soulstoke) and 10570 (pingers) test the
  keyword only. So a creature with vigilance from an Aura is held back although attacking costs it nothing.
- New sites of the same pattern later in the file: 26900, 29445, 29467.
- **Change.** Call `CreatureHasVigilance` at all of them. **Size** 8 lines. **Play:** only where a listed creature gets vigilance from elsewhere; I did not find such a deck.
  **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1y-13. Modern Auras discard order has ties (style, low)
- **Evidence (READ).** `ModernAurasLandRank` gives Plains and Forest the same rank, 3, and every unlisted land 2 (14879-14881). `ModernAurasAuraRank` gives every unlisted Aura 1
  (14869). Your rule of 2026-12-26 asks for a distinct rank for each card; ties here fall back to hand order.
- **Change.** Give Forest and Plains different ranks (USER to choose), check the decklist for unlisted cards, and add the unit test the rule suggests.
- **Size** 2 lines and a test. **Play:** slight. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1y-14. Small clean-ups (refactor, low)
- 10319-10343: 25 comment lines repeat the block above `M2ManaCandidate` (10223-10236), which now holds the rule. Delete them.
- 9503, 9517, 9533: `folded_identical` is set and then discarded. Delete it.
- 9417, 9443, 9501-9513: the bounce filter copies each name into a string and builds string keys. A small struct of flags, name pointer and count is enough.
- 11955, 12001: `EtbChosenColorFrom` never uses `def`. Drop the parameter (two callers).
- 11137-11138: `honest` is now just `max_affordable`; remove it and the unused `def` note.
- 14822-14833: Modern Auras builds a temporary `AurasProvider()` three times to borrow its rules. Make the one rule with a body (14730-14759) a free function.
- 10354-10366: the release rule relies on "exactly one dork ever swings". That holds only for providers with the exalted-aware attack rule. A new deck that classifies main
  phases, has several 0-power mana creatures and uses the default "attack with everything" would tap them all. Add a comment or a guard.
- **Size** about -50 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

## Healthy

- The Landfall pump prunes (9227-9373) check their assumptions on the live board and widen again when one fails.
- `EtbChosenColorFrom`, the Snow order flags, `ProliferateCollapseFor` and the Beasts hooks are short, and each lossy prune names its ruling.
- The Galadriel helpers at 12320-12402 and the Anti-Lifegain discard function (14602-14724) are long but easy to follow.

## Coverage

- The first reviewer's unread stretches total about 10,560 lines. The second half starts near line 9231; I began at 9168, a function boundary.
- **Read with comments:** 9168-9735, 9779-10833, 11042-11596, 11940-12215.
- **Read as code, comments mostly skipped:** 12216-12403, 12709-13022, 13103-14058, 14134-15258. Comment errors there may be missed.
- **Only partly read:** `AurasProvider::CleanupDiscardCandidates` from 15151; it continues past 15258. `GaladrielProvider::ScryKeepOnTop` (12404-12708) was left to known finding 1-13.
- **Not checked:** run time of anything; which decks reach findings 1, 8, 9 and 12 (the snapshot has no `decks/`); whether X is lowered later (finding 9).
