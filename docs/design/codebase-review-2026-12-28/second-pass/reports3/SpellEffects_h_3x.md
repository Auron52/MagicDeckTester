# SpellEffects.h, region 3, first half of the unread code

Read-only. Line numbers are `src/core/SpellEffects.h` in the snapshot unless a file is named (TS = `src/ai/TurnSolver.cpp`,
GE = `src/core/GameEngine.cpp`). Nothing was compiled or run. "Same play" is a reading of the code; confirm it with smoke.

**State of the code.** I read 5,025 lines, 1,353 of them comments. The logic is careful: positions are re-found by card number after
sacrifices, one function serves both worlds almost everywhere, and rules are cited. There is no large dead block. The gains
are a few searches that offer the same choice many times, some work done on every simulated turn, and small repeated loops.
Nothing here was measured for speed.

## Findings, most valuable first

### SpellEffects_h_3x-1. Klothys offers one branch per graveyard card, most of them identical (inefficiency, high for Gods)
- **Read.** `PerformKlothysFirstMain` (35970-36051) lists every card in both graveyards (35985-35992) and makes one search mode per card, two for a land
  (35997-36003). TS:145230 and 144612 cross the turn once per mode.
- **Why it is wasted.** Four copies of Golgari Grave-Troll give four branches with the same result. Gods fills its own graveyard
  (Grave-Troll, Stinkweed Imp, Faithless Looting, Magus of the Bazaar), so the list gets long.
- **Change.** Keep one mode per (player, card name, colour), first copy wins. This drops identical cards only, so it is a sound fold. A second step could fold all
  *opponent* nonlands into one entry, but first prove that nothing in the deck reads which card remains there.
- **Also.** Each candidate builds a text label (35989-35991) on every simulated first main. Only the human chooser (36014) reads it. Build it there.
- **Mana note.** The {R}/{G} choice is a branch on mana. `docs/design/shrines/firstmain.md:77` already says not to copy it. The 2026-12-16 rule asks
  for a source of one unit that pays either colour. Treat that as a separate change.
- **Size.** About 15 lines. **Play:** the same lines stay findable; budgeted games may move because budget is freed. `test_gods_timing.cpp:69, 95` pins modes 1 and 2 and still
  passes (different names). **Risk:** low. **Effort:** S.

### SpellEffects_h_3x-2. The Morph end-step menu repeats equal choices and equal payments (inefficiency, medium, Morph)
- **Equal choices (read 37714-37730).** Two flipped Den Protectors with T distinct graveyard names give T x T entries. Taking (A, B) or (B, A) returns the same two cards.
  (A, A) with one copy of A falls back to the provider's pick, which the comment at 37686 already calls a duplicate.
  Offer each unordered pair once, and a name at most as often as it has copies. Morph runs 4 Den Protectors.
- **Equal payments (37659-37666).** Every subset of the face-down creatures copies the whole state and pays from the start. Payments are in a fixed order, so if a subset without its last
  creature cannot be paid, neither can the full subset. Skip those: `if (!payable[m & ~top_bit]) continue;`. One line, same result.
- **Rebuilt at every crossing (37813-37821).** The width probe is set for each rank, so the full menu is rebuilt per rank. The Defense of the Heart twin had the same
  shape, and its cache comment (36501) reports about 10% of a Creature Giving game before the cache. Measure Morph first.
- **Play.** The payment skip is identical. The menu fold keeps every distinct result but shifts the ranks, so budgeted Morph games may move. Keep entry 0 first.
  **Size.** About 20 lines. **Risk:** low. **Effort:** S.

### SpellEffects_h_3x-3. Unpinned madness tries every way to pay, then uses the first (inefficiency, medium, Vampires)
- **Read.** `ResolvePendingMadness` calls `MadnessOptionsNow` (31074), which copies the whole state and runs the payer for every cost and convoke arm (30923-30939).
  The base provider then returns 0 or -1 (`DecisionProviders.cpp:3092`), and the only override (`VampiresProvider`, 28568) returns the base answer or -1.
- **Change.** With no human chooser installed, stop at the first payable option. State in the provider contract that autonomous defaults are "first or none".
  TS:49162 calls the same hook with its own list and is not affected.
- **Benefit.** Not measured. It applies to rollouts, cleanup discards and depth 0; pinned casts already probe once.
- **Size.** About 6 lines. **Play:** same. **Risk:** low. **Effort:** S.

### SpellEffects_h_3x-4. About a dozen upkeep scans run in every deck on every simulated turn (inefficiency, medium)
- **Read.** `SimulateUpkeepAfterArrivals` and its caller (TS:100500-100790) and GE:688-1446 call one helper per upkeep card. These scan the board with no
  deck test first: `PerformUpkeepHellbentDraw` 35834, `PerformUpkeepDrawLoseLife` 35896, `ResolveUpkeepCoinWins` 39805, `PerformUpkeepSporeCounters` 35739,
  `PerformUpkeepMoveSelfCounters` 68940, `PerformUpkeepDoubleSelfCounters` 5638, `PerformUpkeepFading` 36064, `PerformUpkeepCumulativeGifts` 36284, `PerformUpkeepSlumber` 36901,
  `PerformUpkeepReorder` 63762, `RefreshRepeatingUpkeepObligations` 36209, `PerformUpkeepCumulativeRedMana` 37352, plus the charge and token loops written in TS.
- **The better pattern is already here.** Shrines, reanimation, Demon, Drop of Honey, gods and exchange helpers return at once on a `deck_has_*` bit.
- **Change.** One stamped bit, `deck_has_upkeep_param`, set when any card of the deck or sideboard has one of these parameters, tested at the head of each helper. One bit is enough.
- **Watch out.** The review already found trait flags missing from the hand-written merge (runner_main-5); add this one there too. Cards made by name in play (Garth's copies, tokens) must also set it.
- **Benefit.** Not measured. Each scan is a cached pointer test per permanent, so expect most on wide boards. Take a profile first.
- **Size.** About 25 lines. **Play:** same. **Risk:** low-medium. **Effort:** S-M.

### SpellEffects_h_3x-5. The echo census writes shared counters on every run (inefficiency, low-medium)
- **Read.** `NoteEchoCover` (36255-36266) does 2 or 3 atomic additions for each echo decision in every rollout, on counters shared by all threads. They are printed only with
  `MTG_ECHO_AXIS_STATS` (TS:116686). Its Defense of the Heart twin is gated for exactly this reason (comment and test at 36484-36489).
- **Change.** The same gate, `EchoCensusOn()`, at 36257 and at `AIEngine.cpp:2253`. A grep finds no unit test that reads the `g_echo_*` counters.
- **Who gains.** Decks with echo or a mana cumulative upkeep (Goblins, Creature Burn, CMC Burn, Donate). **Size.** 4 lines. **Play:** same. **Risk:** none. **Effort:** S.

### SpellEffects_h_3x-6. The estimate for a creature in hand forgets The Mycotyrant (bug, latent)
- **Read.** `DynamicBasePower` (37021) and `DynamicBaseToughness` (37043) have an arm for `pt_equals_creatures_you_control_subtypes`. Their twins for a card still in hand,
  `ProjectedEntryCdaPower` (37072) and `ProjectedEntryCdaToughness` (37093), do not, although their comments say "0 for every other creature".
- **Effect.** The leaf's card value (TS:20968), the haste host score (TS:56557) and the keep-model summary (`KeepModel.cpp:599`) price it as a 0/0.
  TS:46323 has its own correction for the same card elsewhere. It is not in the current Fungus list, so nothing is wrong today. It would matter in a Fungus screen.
- **Cause.** One list of rules is written four times (37021-37113, about 90 lines). **Change.** One table function `CdaCount(def, state, who, entering, toughness)`; `entering` adds the card itself.
  Mycotyrant is itself a Fungus, so it adds 1.
- **Size.** About -45 lines. **Play:** same for current decks. **Risk:** low. **Effort:** S.

### SpellEffects_h_3x-7. One helper for "draw a card now" (refactor, medium; also fixes missing log lines)
- **Read.** Draw, test for an empty library, count it, tell the viewer. This is written out at 32181-32185, 32202-32206, 32231-32235, 33007-33018 and 35954-35965. `DrawCardsLogged` (35797) already does all of it.
- **They already differ.** The first four never call `LogDraw` and do not test `g_tap_speculating`. The other two do both. So attack draws (Two-Headed Hellkite, Yusri,
  Summon: Leviathan, Elder Gargaroth) reach the viewer but not the game log as a DRAW. I saw no other logging around the call at GE:2032.
- **Change.** Move `DrawCardsLogged` above 32137 and call it. Build its joined name string only when a sink is open: today `drawn_names` (35800-35812) is built in every
  rollout and used only by an event. Keep 33011's `combat_resource_turn` stamp at its site.
- **Size.** About -30 lines. **Play:** same; logs gain lines. **Risk:** low. **Effort:** S.

### SpellEffects_h_3x-8. Permanents that leave by hand-written code: new sites of a known pattern (bug, mostly latent)
For the shared helper in merged-refactor item 5 and merged-bugs items 11 and 12:

| Site | What it skips compared with the shared path |
|---|---|
| 37428-37436 `DestroyLargestOppCreature` (Ravenous Chupacabra) | no death event, no "opponent's creature died" watchers, attached Auras and Equipment keep pointing at it |
| 36100-36115 fading sacrifice (Saproling Burst, in Fungus) | sacrifice watchers; vanishing at 36162 uses `SacrificePermanentAt` |
| 36923-36931 Marit Lage's Slumber (in Snow) | the same, and it pushes to `players[].graveyard` directly, without `CardOwnersGraveyard` / `RevealedCard` |
| 35107-35111 noncreature mana sacrifice (Lotus Bloom) | sacrifice watchers |
| 37888-37895 Brutal Cathar's exile | leaves triggers of the exiled creature |

- **Change.** Call `SacrificePermanentAt` for the three sacrifices. Its unearth and death-damage handling must be a superset; I did not compare line by line.
- **Size.** About -25 lines. **Play:** same unless a watcher is present. **Risk:** low-medium. **Effort:** S each.

### SpellEffects_h_3x-9. Two mill loops beside the shared one (refactor; small rules gap)
- **Read.** `MillPlayerLibrary` (4566) handles both players, batches graveyard shuffles and fires graveyard-entry triggers. `ApplyPhenaxTapMill` (37248-37259) repeats it exactly in two branches:
  replace with one call. `ApplyRadMill` (35268-35289) moves cards itself and fires no entry trigger, so an Emrakul-type card milled by rad counters would not shuffle.
- **Reach.** Latent: Mariposa Military Base is in Eldrazi Displacer Flicker only, and I found no such card in that list.
- **Also.** `ApplyPhenaxGodsMassMill` (37269-37272) runs a full board scan per permanent through `PhenaxTapMillLive`. Test for Phenax once, then check each God.
- **Size.** About -15 lines. **Play:** same. **Effort:** S.

### SpellEffects_h_3x-10. Convoke: the same three loops written several times (refactor)

| Loop | Copies | Helper |
|---|---|---|
| Tap up to N of these card numbers | 30442-30457, 30555-30566 | `TapBodies(state, who, ids, want, out)` |
| "Name #number" for a list of bodies | 30469-30477, 30583-30591, 30599-30608, 30638-30643 | `BodyLabels(state, who, nums)` |
| Untap these numbers | 31143-31147, 30616-30620 | `UntapBodies` |
| Pay outside an ability's scope (save, clear, restore a flag) | 30902-30906, 31128-31132 | a small scope object; it also restores on early exit |

- `ConvokeCastTaps::Tap` copies the card name into a string (30552) for a recorder that is null outside the viewer. Set it only when `g_convoke_tap_record` is open.
- `ResolvePendingMadness` ignores its `source` argument (31043), and all 19 calls in `src/` pass one. Drop it; `pend.cause` is what the events print.
- **Size.** About -50 lines. **Play:** same. **Risk:** low. **Effort:** S-M.

### SpellEffects_h_3x-11. New sites for known patterns (compact)
- **Find a permanent by number (34 hand-written tests):** the ones that need a position are 31242, 31284, 35017, 35063, 36082, 36145, 36296, 36349, 37745 and 37756. Use `BattlefieldIndexOfNumber`; add a controller test.
  Four upkeep functions also share "collect numbers, then re-find each": 36069-36088, 36135-36151, 36287-36302, 36340-36355. One `ForEachSourceByNumber(state, who, pred, fn)` covers them, about -35 lines.
- **Card in hand by position, else by name:** 31350-31355 and 31386-31391 are identical; similar at 28547, 49520, 67109.
- **Printing without the speculation test:** 34796, 34940, 35076, 35093, 36105, 36311, 36952 (all known).
- **Subtype tests that forget all-types animated lands:** 35326 `CreatureSubtypeCount`, 37015 Treefolk count, 35769 Fungus. Latent, like Dwynen; Mutavault with Treefolk is the case to check.
- **Strings or vectors built before anyone needs them:** 31468-31494 and 31533-31577 (token specs), 34931, 34957-34958, 35905, 36920. Hold a `CardParams` pointer.
- **Largest opposing creature by power:** 37418-37425, 37875-37880, 38064-38071. The first and third skip animated creatures, the second does not.

### SpellEffects_h_3x-12. Fixed numbers that belong in card data (style, low)
- Yusri (32193-32196): `count == 5 && wins == 5`, 2 damage (32189-32190) and 60 free casts are literals, while the maximum is a parameter (`attack_coin_flips_max`).
  60 stands for "no limit"; name the constant.
- Boros Charm (32279, 32292): looked up by name, 4 damage written in the code. Pass the definition the caller already has.
- Marit Lage's legend flag (36937-36946): with a token doubler only the first Marit Lage becomes legendary. Latent (Snow has no doubler). Pass the supertype to `CreateToken`.
- Menu limits: `0x7FFF` at 37640 and 37722 returns early without a counter. The seven-creature limit at 37553 is already reported. Count both together.

### SpellEffects_h_3x-13. Comments in the wrong place or out of date (docs, low)

| Line | Problem |
|---|---|
| 31628-31638 | describes Piledriver / Muxus pumps, but sits on the quest-counter function |
| 32678-32680 | "projection twin of ApplyAttackTriggerDamage" sits on `CountAttackHonePump`; it appears to mean `CountAttackTriggerDamageAny` at 32708 |
| 34065-34073 | suspend description sits on `ResolveSingleTargetBurn` |
| 34725-34728 | describes `ApplySuspend`, 47 lines above it, with cipher and hideaway declarations between |
| 34807-34811 | Lake of the Dead rule sits on `LandLotusSacrificeCount`; its function is at 34858 |
| 34899 | "TOKENS are unnumbered (m_number 0)". Tokens get a number from `next_token_number` (13190); 35058 says so |
| 35557-35559 | asks for Raggadragga's clause to be added; the clause is there (35569) |
| 35710-35715 | Creature Giving triggers, placed on the spore counters |
| 36963-36966 | `DynamicBasePower`'s description, 55 lines above its body |
| 37161 | credits `DynamicBaseToughness` with Faeburrow's domain; that is in the lord bonus (9899) |
| 37343-37347 | describes `CrossManaBoundary`, placed on Braid of Fire |
| 37468-37853 | the whole morph block sits inside the day / night section and separates "The trigger body" (37855) from its heading at 37440 |

- **Change.** Move or fix each. About 60 lines touched. **Play:** none. **Effort:** S.

### SpellEffects_h_3x-14. Two long functions worth a split (refactor, low)
- `ApplySacForMana` (34891-35114, 224 lines) holds three abilities: Lake of the Dead (34928-34948), the repeatable creature sacrifice (34971-35084) and Lotus / Servant (35085-35112). They share only the source search.
  Three functions behind one finder read more easily. 35017-35023 repeats what `ChooseSacOutletVictimIndex` should return. 35028-35049 is the history of a deleted lever; keep two lines.
- `ProcessSuspendArrivals` (35149-35164) and `FinishSuspendArrivalsForNode` (35176-35184) are the same loop with a different start. One `RunArrivalsFrom(i)` keeps the two in step.
- **Size.** About -40 lines. **Play:** same. **Risk:** medium (order of effects). **Effort:** M.

## Checked and healthy
- Convoke arms (30698-30805): the grid, the free-body rule and the "contention" exception agree with the cover functions (30814-30858).
- Fading and vanishing use opposite edges, and both match the rules text.
- Day / night boundary (38046): both untap steps are applied in the right order with our spell count.
- Echo and Defense of the Heart pins: packing, cover and clamping are consistent. The menu cache key (36516) contains the inputs its comment lists;
  I read only the first 80 lines of the menu builder against it.
- Storage-land key (37301-37317), mana boundary (37379) and Lotus-land folds (34835) match their stated rules.
- `CountAttackTriggerModalDamage` agrees with the default mode logic in the lines I read.

## Coverage
- **Unread by the first reviewer:** 9,642 lines in 24 stretches. **My half (first 5,025), all read, comments included:** 29539-29567, 30389-31685, 32096-32332, 32591-32738,
  32911-32968, 33076-33154, 33261-33315, 34063-34140, 34341-34457, 34723-35564, 35709-36596, 36891-38087.
- **For the colleague:** 38481-40445, 40798-41331, 41361-42364, 42399-42770, 42796-43093, 43158-43594, 44301-44307.
- **Outside the region** I read only the call sites named above. Deck claims come from the decklists of Morph, Gods, Fungus, Snow and Eldrazi Displacer Flicker, or from other reports.
