# Second look: src/core/SpellEffects.h, first half of the stretches not read closely before

Read-only. Nothing built or run. `:N` = `src/core/SpellEffects.h:N` in the snapshot. TS = `src/ai/TurnSolver.cpp`,
SE.cpp = `src/core/SpellEffects.cpp`, GR = `src/runner/GoldFishRunner.cpp`.
READ = seen in the code. COUNTED = by grep or script. INFERRED = reasoned, not run.

**In short:** this stretch is mostly careful code. The one item to take first is 1x-1: every deck pays for a check that only two
decks can use. Items 1x-2, 1x-7, 1x-8 and 1x-9 are latent rules gaps with no affected deck today. The rest is tidying.

---

### SpellEffects_h_1x-1. "May I cast the top card of my library?" walks the board for every deck
- **Theme:** inefficiency. **Value:** medium (share of run time not measured).
- **Evidence (READ):**
  - `PlayableTopSpellNumber` (:3102) has no per-deck test. It looks up the top card; if that is not a land, `TopSpellPermissionAllows` (:3082)
    loops over the card's subtype strings (creatures and Kindred), then walks the whole battlefield with a card lookup per permanent.
  - Its land twin is gated: `TopLandPlayStaticSource` (:2903) returns at once on `deck_has_top_land_play`.
  - The search calls it on its hottest path. Per plan apply: TS:88511 and TS:98419. Per cast inside `apply_one`: TS:90476 and
    TS:94630 (through `TopSpellNewlyPlayable`, reached when the earlier tests are false, the usual case). Per breakpoint:
    TS:89434. Per action enumeration: TS:50759.
  - The comments beside those calls say "0 (one bool test) for every deck without a play-from-top card" (TS:88509, 90474). That is
    true of the land line and false of the spell line below it. The repo's own note there says `apply_one` runs "~200k times a game".
  - `HasTopSpellCastPermission` (:3068) is ungated too, and runs per plan (TS:113588). The inefficiency page already covers that
    caller (its E3); the same stamp fixes it.
  - COUNTED: `cards.json` has two cards with these permissions (Emperor Mihail II, One with the Multiverse), held by two decks
    (Merfolk Turns, Triple Triad) out of 88 deck folders.
- **Change:** add `deck_has_top_spell_cast` to `GameState`, stamped like `deck_has_top_land_play` (GR:2078, 2425, 2921; held open by
  Garth). Return 0 / false on it at the top of :3068, :3082 and :3102. In the same edit give
  `FreeHandOrTopCastSourceNumbers` (:2979, one walk per enumeration at TS:50763) its own stamp or share this one.
- **Careful:** `TopSpellPermissionAllows` returning false must stay correct for a permanent the opponent gives us; copy the land stamp's
  scan set. `Dominance.h:776` asserts the size of `GameState`: use the existing flag bits and add the classification line.
- **Size:** about 20 lines. **Play:** byte-identical if the stamp covers the same zones as the land one. **Risk:** low. **Effort:** S.

### SpellEffects_h_1x-2. Cards that enter together: three of four callers decide "do I need the doubler?" from an incomplete list
- **Theme:** bug (latent). **Value:** medium.
- **Evidence (READ):** `ApplyEntersWithOnPut` (:5730) applies four kinds of as-enters counters: a fixed number, one per creature card in
  the graveyard, one per other creature of a type, and time counters. Its callers compute the doubler shift only when a listed field is set:

| Caller | Fixed | Per type | Time | Per graveyard creature |
|---|---|---|---|---|
| Genesis Wave, SE.cpp:1145 | yes | yes | yes | **missing** |
| mass deploy, :17292 | yes | yes | yes | **missing** |
| graveyard return, SE.cpp:1394 | yes | **missing** | yes | **missing** |
| put from library, :36664 | calls `DoublerShift` always, so nothing can be missing | | | |

  - A second gap: with zero creature cards in the graveyard, `ApplyEntersWithOnPut` does not record the graveyard-counting card as done
    (:5753-5757 records only the other two kinds). `FireEtbWatchers` (:15096) then counts again later, against a graveyard that may
    have changed.
- **Failure case:** Golgari Grave-Troll put in by Genesis Wave with Doubling Season out enters with half its counters. **No deck does this
  today** (COUNTED: only Gods holds Grave-Troll, and it has no counter doubler), so this protects future lists.
- **Change:** delete the three gate loops and call `DoublerShift(state, controller, false)` always, as :36664 does. It already returns 0 on a
  deck flag (:13070), so the gate saves nothing for other decks. Record the graveyard-counting card in `done` as well.
- **Size:** about -20 lines. **Play:** byte-identical for current decks. **Risk:** low. **Effort:** S. Add one unit test.
- **Nearby:** the "already applied?" search is written out four times in `FireEtbWatchers` (:15098, 15120, 15139, 15173). One local
  lambda removes about 9 lines.

### SpellEffects_h_1x-3. Tokens made one call at a time although the bulk call exists
- **Theme:** inefficiency. **Value:** medium.
- **Evidence (READ, COUNTED):** `CreateTokens` (:13377) builds the token's card once and counts doublers once per event. Its comment says a
  per-token loop was 79% of the run time on one Fungus cell. Nine loops still call `CreateToken` per token, rebuilding the card
  each time: :5815 (`ApplyCastCreatesTokens`: Fungus Frolic, Spore Swarm, Saproling Migration, Lingering Souls, Sprout Swarm), :17581,
  :17592, :17694, :19989 (a token per controlled creature of a type, so it can be long), :31501, :38472, :49977 and :50102 (Fungus).
- **Change:** replace each loop with one `CreateTokens(...)` call. The two at :49977 and :50102 matter most: they run on token boards.
- **Leave alone:** :38369 and :40725 need the index of each token, and :13279 (Deeproot Pilgrimage) is several separate triggers.
- **Size:** about -25 lines. **Play:** byte-identical by the argument at :13365-13376 (same count, same order, same token numbers), whose one
  stated exception is a doubler changing controller mid-loop. Confirm with the Fungus and Buyback smoke rows. **Risk:** low. **Effort:** S.

### SpellEffects_h_1x-4. Convoke re-reads the board's haste sources for every creature
- **Theme:** inefficiency. **Value:** medium for token boards, nil elsewhere.
- **Evidence (READ):** `ClassifyConvokeBodiesEx` (:6211-6235) calls the three-argument `CanAttackFull` for each untapped creature. For a creature
  that entered this turn, each call walks the whole battlefield up to twice (haste lords, haste Equipment). `HasteSources` (:6830) exists
  for exactly this, and its comment (:6813-6829) names the fresh-token board as the bad case. Sprout Swarm (Buyback) makes and taps
  fresh tokens; Vampires and Melira Pod also convoke.
  - The attack test also runs before the cheap `pw > 0` test (:6223).
  - The result is rebuilt at each step of one cast: :30441, :30554, :30637, :30703, TS:51728, TS:65597.
- **Change:** gather `HasteSources` once at the top and pass it to both `CanTapNow` and `CanAttackFull`; test `pw > 0` first.
- **Size:** 4 lines. **Play:** byte-identical (the prefilter holds every permanent that could answer yes). **Risk:** none seen. **Effort:** S.
- COUNTED: 33 lines in this file and about 50 in TS use the three-argument form. Most test one creature. Convert only those inside a
  loop over creatures.

### SpellEffects_h_1x-5. Settled switches and one diagnostic in this stretch
- **Theme:** dead-code. **Value:** medium. None is in the merged dead-code list (COUNTED by grep for each name).

| Switch | Where | What the off arm does | Action |
|---|---|---|---|
| `MTG_PROFANE_RESOLVE_FAN` (on) | :4847; used at :34650, :73834, TS:124624, 143880, 143906 | brings back staging the fetch a turn early, which you ruled out (quoted at `HeuristicArm.h:843`, 2026-11-04) | delete the switch and the off branches |
| `MTG_TERA_DRAIN_DOOMED` (on) | :4866; used at :17503 | lets a doomed land die untapped; the drain only adds mana | delete the switch |
| `MTG_FADE_PREFLOAT_DOOMED` (on) | :4876; used at :49942 | same, for doomed Saproling Burst tokens | delete the switch; keep `t_fade_prefloat_suppress` |
| `MTG_PLAY_TUTOR_FAN_COLLAPSE` (on) | :5083 | restores a duplicate viewer dialog you asked to remove; no test, script or document names it | delete the switch |
| `MTG_WHIFF_TRACE` (off) | :4439 | prints failed searches; used once, in `analysis-Unpredictable Cyclone.md` | delete with `MTG_LEGACY_WHIFF_NO_SHUFFLE` (already listed) |

- **Keep `MTG_NO_SEARCH_SHUFFLE` (:3339).** It looks settled, but documents use it to remove shuffle foresight from a comparison
  (`fetch-tapped-typed-land.md:129, 381`; `midphase-ordering-audit.md:100`), and the screening skill names it as an instrument (`deck-screening.md:266, 275`).
- The unit tests that set the off arm must go too: `test_terastodon_k.cpp`, `test_searing_legacy_deaths.cpp`, `test_fungus_revision.cpp`,
  `test_shadowborn_lakeprof.cpp`. I did not read the deck documents in full for these four; check them before deleting.
- **Size:** about 60 lines plus tests. **Play:** byte-identical at defaults. **Risk:** low. Do it with the other `HeuristicArm.h` removals.
  **Effort:** S-M.

### SpellEffects_h_1x-6. Lists built on every untap for a tool that is normally off
- **Theme:** inefficiency. **Value:** low.
- **Evidence (READ):** `NoteUntapChoice` (:1736) feeds a counter read only by the mana oracle (`ManaOracle.cpp:5372, 5403`). Its three callers
  (:42786, :43067, :52575) allocate and fill a vector first, always; the first walks the battlefield just for that. The function then
  compares card names as strings, although `InternedName` compares directly.
- **Change:** a thread-local "oracle is watching" flag, set by the oracle around its apply and tested before the vector is built.
- **Size:** 10 lines. **Play:** byte-identical. **Risk:** none. **Effort:** S. Affects decks with untap effects.

### SpellEffects_h_1x-7. Worldfire misses the second opponent's graveyard, and forgets whose card it exiled
- **Theme:** bug (latent). **Value:** low.
- **Evidence (READ):**
  - `ResolveExileAllAndSetLife` (:7215) empties both players' graveyards and `opponent2_hand`, not `opponent2_graveyard`. The comment (:7206)
    says the second head has none. It does now: `GameState.h:503`, filled through `CardOwnersGraveyard` for cards with a recorded owner.
  - Its `printed` helper (:7225-7236) rebuilds the card and copies back only `m_number`. Everywhere else in this stretch uses
    `PreservePhysicalIdentityFrom`, which also keeps the owner (`Card.h:609`).
  - Owners are recorded only by Triple Triad (`TriadPermissions.h:74`), and no deck holds both cards, so nothing is wrong today.
- **Change:** one more `exile_zone` call, use `PreservePhysicalIdentityFrom`, fix the comment. **Size:** 4 lines. **Play:** none today.
  **Risk:** none. **Effort:** S.

### SpellEffects_h_1x-8. "Modified" ignores Equipment
- **Theme:** bug (latent). **Value:** low.
- **Evidence (READ):** `CreatureIsModified` (:7365, comment :7363) says "Equipment (none in this engine)". COUNTED: `cards.json` has 21 Equipment. So an
  equipped creature is refused as a host for Lion Umbra at all four callers (:7873, :8082, SE.cpp:818, TS:53526). Only Auras holds Lion Umbra,
  and it has no Equipment.
- **Change:** also return true for an Equipment attached to the creature: `CountEquipmentAttachedTo(...) > 0` (:7596; needs a forward
  declaration). **Size:** 3 lines. **Play:** none today. **Risk:** none. **Effort:** S.

### SpellEffects_h_1x-9. New sites of patterns already reported
- **Theme:** bug (latent). **Value:** low. One list, no repeat of the argument.
  1. **Destroyed permanents skip leave duties** (merged bugs, rank 12): `DestroyAllEnchantments` (:7148-7180). It pushes the card straight into a
     graveyard, so it skips the owner lookup, `RevealedCard`, graveyard-entry and leave triggers; it also files tokens there. One card
     (Reverent Silence, Anti-Lifegain), whose own enchantments need none of these. Convert it with the shared helper.
  2. **Automatic picks in engine code** (merged refactor, decision 5): `FindSurvivingOwnCreature` (:7095) picks the toughest own creature
     for a self-aimed burn spell, in the engine and not in a provider. Callers include TS:87023, 87054, 90747 and `AIEngine.cpp:8047, 8132`. Whether
     another survivor could ever be better was not traced.
  3. **Hand-written token test** (merged bugs, "is it a token?"): the lambda at :7220. `Card::IsTokenCard()` covers the off-battlefield use.

### SpellEffects_h_1x-10. Life from the Loam: every physical combination is built as text, then parsed back
- **Theme:** inefficiency. **Value:** low (one deck, Gods).
- **Evidence (READ):**
  - `GraveyardLandTargetSubsets` (:5477) emits every set of up to three physical cards: 299 strings for 12 lands. Two Forests give separate
    but equal options.
  - The provider then removes the equal ones by parsing each string back into numbers and names (`DecisionProviders.cpp:33550-33573`).
  - The same comma-list parser is written three times: :5445, :5504, and Surgical's at :4362, which uses `std::stoi` and would throw on bad text.
  - Two look the same card up twice in one expression (:5463, :5524).
- **Change:** (a) one `ParseCardNumbers(string_view, vector<int>&)`; (b) a "distinct names" option in the generator, so it never builds
  duplicates. Keep the first physical copy, as the provider does, and keep the full list for the Magus of the Bazaar exception it documents.
- **Size:** about -40 lines. **Play:** byte-identical if the option order is kept. **Risk:** low. **Effort:** S.

### SpellEffects_h_1x-11. Small exact repeats
- **Theme:** refactor. **Value:** low. All byte-identical, effort S.
  1. **Random numbers.** The same six-line bit mixer is written out at :3352, :5595, :23020, :28292, :39681 and SE.cpp:725, and is the body of
     `SaltSeed` (`GameState.h:21-30`). Four of them then apply the same shuffle salt. Add `SplitMixFinish(x)` beside `SaltSeed`, and
     `SeededEventRoll(state, mixed)` for the four game events (dice, random return, random discard, Gamble). About -25 lines. The input
     formulas differ and must stay as they are.
  2. **Reshuffle.** "Stable ? ShuffleByKey : Shuffle" appears at :3395, :3400-3415, :3428 and :4223. One `ReshuffleLibrary(Library&, seed)`: about -10.
  3. **Counter puts.** `PutSporeCounters`, `PutQuestCounters`, `PutFadeCounters` and `PutHoneCounters` (:5761-6091) differ only in the field, and time
     counters shift by hand (:5738, :15143). One `PutFieldCounters(state, p, &Permanent::x, n)` behind the four names: about -10. Oil keeps its clamp.

### SpellEffects_h_1x-12. Comments above the wrong code, or out of date
- **Theme:** docs. **Value:** low. New rows for the merged style list (its section 8b). All READ. No play effect, effort S.

| Where | Problem |
|---|---|
| :3209-3223 | describes the Anti-Lifegain tutor choice, sits above `TutorZoneView` |
| :4954-4959 | Progenitus "cannot die or be otherwise discarded here". The function also serves Worldspine Wurm, Purity and Nexus of Fate, every hand discard (:28274) and madness (:31158); deaths are handled at :19740 |
| :4716 | the look-top pin returns "-1, 0 or 1"; it can also return 2 (flip, :4690) |
| :5103-5120 | describes `PerformTutorToBattlefield` (:6305), sits above `CardHasColorNamed` |
| :5181-5191 | describes `AnnihilateCounters` (:5230), sits above `RefreshCounterThresholdKeywords` |
| :5259 | "Total -1/-1 counters" belongs to `MinusCountersOn` (:5323), sits above the lifegain block |
| :5784-5804 | describes the depletion and fade puts (:6079-6099), sits above `ApplyCastCreatesTokens`, 280 lines earlier |
| :5920 | "it left before its trigger resolved: CR 707.4 -- last known info", but the code makes no copies in that case. Either copy from last known information or say it is a simplification |
| :7206, :7363 | see 1x-7 and 1x-8 |
| TS:88509, TS:90474 | "one bool test" (see 1x-1) |

---

## Checked and healthy
- **Shuffle and search ordinals** (:3337-3431): both heads keep separate ordinals and salts; a failed search shuffles too.
- **Deferred draws until the shuffle** (`SearchPutTriggerScope`, :3492-3520): queues only for its own state, drops the queue on an unwind.
- **Fastbond, Exploration and Grim Tutor life loss** (:3522-3727): deck-gated; the 8-event array adds any excess to the last event, so nothing is lost.
- **Opponent land policy** (:3730-3858): fixed policy, clearly documented as provisional.
- **Graveyard-shuffle trigger batch** (:4448-4564) and **look-top queue** (:4740-4804).
- **Packed upkeep pins** (:4806-4925): the limits (five land searches, two suspended tutors, 64 choices) are encoding limits, and searches past the
  tutor cover go to the executor's own search. I did not test whether a menu can exceed 64.
- **Pre-float at the type-statics lock** (:1427-1488): a sound extra-mana step.
- **`AuraBonusFor`, `EquipBonusFor`, `EquipAttachDeltaFor`** (:7413-7592): one pass, exact scaling, good prefilter.
- **Exalted, haste prefilter, landfall condition** (:6701-7079).

## Suggested order
1x-1, 1x-4 and 1x-3 (speed, same play); then 1x-2, 1x-7 and 1x-8 with unit tests; then 1x-5 with the other switch removals; the rest when
those lines are next touched.

## Coverage
- **Stretches the first reviewer did not read closely, in file order:** 1183-1960, 2300-2335, 2880-3858, 4275-6292, 6700-9178, 9775-9886,
  10413-10749, 10976-11087, 11150-11468, 12005-12770, 13000-14112, 14190-14347, 14756-14769. About 9,200 lines (this includes the parts that
  reviewer read as code without comments).
- **My half ends near :7500.** I read all of 1183-1960, 2300-2335, 2880-3858, 4275-6292 and 6700-7665, code and comments, about 4,770 lines.
- **Read outside it, only to check a finding:** parts of :11087-11148, :13188-13412, :15080-15235, :17286-17312, :28195-28320, :34640-34665, :36655-36690,
  :40700-40730, and the call sites named above in `TurnSolver.cpp`, `SpellEffects.cpp`, `DecisionProviders.cpp`.
- **Not reached:** :7665 onward in the list above is my colleague's half.
- **Limits:** counts come from text searches. Speed gains are not measured. Deck contents were read from `.claude/worktrees/shrines-rb/decks`,
  because the snapshot has none.
