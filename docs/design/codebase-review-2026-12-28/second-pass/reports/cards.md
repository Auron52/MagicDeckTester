# Card data and loader: `src/cards/*`, `cards.json`, and how `src/core` / `src/ai` read parameters

Paths are relative to the snapshot. COUNTED = script over the snapshot with C++ comments stripped (strings kept).
READ = I read the code. Nothing was compiled, run or timed: every speed item below is reasoning, not a measurement.

## Picture

| | Count |
|---|---|
| Cards in `cards.json` | 1,122 (1.6 MB; 1,185,328 characters are `oracle_text`, 870,683 of them bracket notes) |
| Distinct top-level parameter keys used | 1,293 (3,442 uses, about 3 per card) |
| `CardParams` fields | 1,312: 519 bool, 489 int, 112 string, 104 `optional<ManaCost>`, 73 string vectors, others |
| Fields used by exactly one card | 918 |
| `sizeof(CardParams)`, computed by hand from the declared types | about 14.7 KB, 230 cache lines (`optional<ManaCost>` alone 5.8 KB) |
| `CardDatabase.h` | 558 KB, 85% of it comments; 443 files include it directly |
| `BuildParamsFromJson` | 1,862 lines, 1,191 `params.value` + 111 `params.contains` |

**Healthy, no action.** Every key a card uses is loaded. No key is loaded twice, no loaded field has a name different from its
key, and no scalar default differs between struct and loader. No duplicate card names. All keys in the loader's audit
whitelists and all 149 entries of `LandAbilityClasses.h` are real keys that some card uses. `LookupCached` is well built.

---

## cards-1. Graveyard-cast pricing copies a whole 15 KB card definition per call
- **READ** `src/ai/ManaPayment.cpp:5141-5150`. `GraveyardCastSpellCost` does `CardDefinition pay_def = def;` only to change
  `m_mana_cost` to the flashback cost. That copies 112 strings, 80-odd vectors, two `shared_ptr` and the `param_mana_costs` vector.
- It runs inside loops over the graveyard: `ManaPayment.cpp:270, 277` (per flashback card, in a payment helper) and
  `TurnSolver.cpp:56174, 66470, 72415, 79696, 79704`; plus `AIEngine.cpp:8207`, `TurnSolver.cpp:90879`.
- **Change:** `EffectiveSpellCostImpl(def, state, copies, &*def.params.flashback_cost)`. The `alternate_base` argument exists for
  this, and miracle and emerge already use it (`EffectiveSpellCostWithBase`, :5052, :5163). About 5 lines.
- **Play:** the two forms differ in three places inside the Impl that read `def.card.m_mana_cost` or test for no alternate base:
  1. the Medallion test (`reduces_spell_color`, "printed pips") would read the PRINTED colours. That is the correct rule: today
     Mystic Retrieval (blue, flashback `{2}{R}`) would be discounted by Ruby Medallion;
  2. `has_x`: none of the five flashback cards has X;
  3. surge / spectacle: no flashback card has either; splice copies are 1 except for a spliced cast.
  So it is byte-identical unless a list holds Ruby Medallion (the only `reduces_spell_color` card) and Mystic Retrieval. The
  snapshot has no `decks/`, so check that first.
- **Cards affected:** Faithless Looting, Mystic Retrieval, Lingering Souls, Calibrated Blast, Increasing Ambition.
- **Risk** low. **Effort** S.

## cards-2. Other full definition / parameter objects built during play
COUNTED: by-value `CardParams` / `CardDefinition` locals outside the loader. The function-local `static` ones are fine. The rest:

| Where | What | Better |
|---|---|---|
| `SpellEffects.h:9213` | a blank `CardDefinition` per spell cast while a Chandra emblem exists | `static const` |
| `DecisionProviders.cpp:2573-2604` | `FetchParamsForSpec` builds `CardParams` to carry two subtype names; called twice per land-search pick list (Anti-Lifegain, Five Colour, Morph) | cache per (subtype, alt) pair |
| `SpellEffects.h:31374`, `TurnSolver.cpp:63593` | `TransmuteSearchParams`, per hand card per enumeration | build at load, like `activated_tutor` |
| `SpellEffects.h:5036` | `ResolveTypecycling` | build at load |
| `SpellEffects.h:44769` | Finale of Devastation copies `pp` to set one bool | build at load |
| `SpellEffects.h:50020` | Bilbo's search | `static const` |
| `EffectHandler.cpp:514` | Fiery Gambit copies `def` to change `damage` | pass the damage |

`SpellEffects.h:14437` and `:48029` are human-play only: leave them.
- **Pattern to follow:** `CardDefinition::activated_tutor` / `tap_tutor_hand_spec` (`CardDatabase.cpp`, `RebuildInternedIndex`).
- **Play:** byte-identical. **Risk** low. **Effort** S each, about 60 lines in all.

## cards-3. Load parameters from a table, driven by the card's own keys
- **COUNTED.** 1,113 of the loader's assignments are exactly `p.X = params.value("X", default)`, 99 are the
  `if contains → ManaCostFromString` form, 64 are string-vector loops. Every name appears three times (struct, field, string).
- Each card asks for about 1,302 keys and has about 3: roughly 1.46 million failed map lookups per process start, each building
  a `std::string` from the literal. Every `mtg` start pays it, including single-game replays and scenario tests.
- **Change:** one table `{"key", &CardParams::field}` with overloads for bool, int, string, string vector, colour vector and
  cost. Loop over the card's keys and look each up; an unknown key throws. Keep the real derivations (about 30: `on_cast_trigger_any_mv`,
  `bounce_all_creatures`, `etb_choose_color_menu`, saga masks, loyalty abilities and so on) in one short function afterwards.
- **Benefits:** the function drops from about 1,860 lines to roughly 1,350 table lines plus derivations; adding a parameter is one
  declaration and one line; a misspelled key fails at load. That closes rules-5 of the first review in the engine itself, not
  only in an offline check. It also gives cards-9 its list of names for free.
- **Take care:** keep nlohmann's conversions (a wrong type throws today), and `""` as a set-but-free cost (13 lands carry
  `land_search_activation_cost: ""`; `contains` is what makes that work).
- **Play:** byte-identical. Verify by dumping every field of every card before and after. **Risk** low-medium. **Effort** M.
- **Timing:** conflicts with every branch that adds a card. Do it when the tree is quiet.

## cards-4. A double-faced card's back keeps its front's behavioural identity
- **READ** `CardDatabase.cpp`, back-face synthesis (`CardDefinition back = def;`). It resets `mana_only_identity` and
  `land_ungated_ability` but not `behaviour_identity`. The kicked, multikicked and face-down faces all set it to 0, with a
  comment saying an inherited identity "would be false".
- So Branchloft Pathway (`G`) and Boulderloft Pathway (`W`) claim to be interchangeable, as do Darkbore / Slitherbore. For
  Turntimber Symbiosis, Sink into Stupor and Legion Leadership a sorcery or instant shares an identity with a land.
- The same copy keeps the front's audit bytes (`watch_free`, `hand_gain_audited`, `walk_bound_audited`, `param_mana_costs`, ...)
  although `params` is replaced for the nonland fronts.
- **Reach today: I found no wrong play.** The readers I followed (`LandSearch.h:145, 715, 749, 863`, `RevelationPackages.h:112`,
  the hand-cast fold) work on library and hand cards, where only the front appears. The first reader that compares lands on the
  battlefield would fold two colours into one.
- **Change:** `back.behaviour_identity = 0;` and reset the audit bytes to their conservative defaults for nonland fronts. 1 to 10
  lines, plus a unit test that no two database entries of different names share an identity unless their JSON does.
- **Play:** expected byte-identical; clearing audit bytes could disable a prune, so smoke the decks holding these five cards.
- **Risk** low. **Effort** S.

## cards-5. Database-wide "does any card ..." gates are constants
- **READ** `CardDatabase.cpp` `RebuildInternedIndex`, `CardDatabase.h:6919-6931`. The five flags / bounds are computed over all of
  `cards.json`, which holds Beastmaster Ascension, Doubling Season, Giada and so on. So three booleans are always true.

| Gate | Reader | State |
|---|---|---|
| `HasTokenDoubler`, `HasCounterDoubler` | `SpellEffects.h:13069` only | dead: the next line tests the real per-game flags |
| `HasQuestAnthem` | `SpellEffects.h:10318` | always true; `SpellEffects_h_1.md` covers the fix |
| `HasSubtypeRestrictedMana` | `SpellEffects.cpp:7386` | always true, so every payment-key build walks the battlefield with `LookupCached`, and without the usual `def_absent` skip |
| `MaxHandSizeAnthemMax`, `MinLifeAboveStartAnthem` | `SpellEffects.h:10220, 10266` | real tests against live values, but one card each decides them for all decks |

- **Hidden coupling (READ):** the `HasSubtypeRestrictedMana` block also finds Troyan's big-spell-only source (`board_big`). The
  gate's name and header comment mention only Giada and Smokebraider. In a card pool without them the Troyan key would vanish.
- **Change:** delete the first two getters, members and the test (about 12 lines). Replace the fourth with a per-game flag
  (restricted source OR big-spell source in the deck), stamped in `GoldFishRunner` beside `token_doubler` (:2047), default true.
- **Wrong comments to fix:** `CardDatabase.h` "False for every deck but Fungus", "a deck with no doubler pays one bool test",
  "INT_MAX on every deck that carries no such card", "every other deck's mana-cache keys are bit-for-bit unchanged".
- **Play:** byte-identical if the stamp includes sideboard, Garth and token copies, as its neighbours do. **Risk** low. **Effort** S.

## cards-6. Alternate faces are found by building a string during search
- **COUNTED** 16 non-loader sites build `name + " (Kicked)"`, `" (Bestowed)"` or `" (Face-down)"` and hash it, plus three
  `MultikickFaceName` sites: `TurnSolver.cpp:14776, 48875, 50182, 52682, 53578, 53623, 53701, 53926, 54208, 66636, 73716, 90567, 90596`;
  `SpellEffects.h:3115, 3117, 5940, 5942`; `AIEngine.cpp:7677, 7695`.
- They sit in action enumeration, prepay and apply. All are gated on the card having that cost, so only decks with one of the 15 such
  cards pay (7 kicker, 3 multikicker / squad, 1 bestow, 4 morph / megamorph).
- **Change:** pointers on `CardDefinition` (`kicked_face`, `bestow_face`, `face_down_face`, and `kick_faces` for the counts), set in
  `RebuildInternedIndex` where `m_def` is already resolved. `KickedFaceFor` becomes a field read. The same can serve
  `adventure_face_name`, `daybound_back_name`, `nightbound_front_name`, `transform_back_name` and `kicked_base_name`.
- **Benefit** is as much about safety as speed: the suffix strings are written out in four files, and a typo returns null silently.
- **Play:** byte-identical. Null stays null. About 40 lines. **Risk** low (reset the pointers when a definition is copied). **Effort** S-M.

## cards-7. Name lookups: 70 hash a full string for no reason, 460 repeat one idiom
- **COUNTED** 70 calls of `Lookup(x.card_name.str())` (or `m_name`, `tutor_target`, or a `static_cast` to string): `TurnSolver.cpp` 42,
  `DecisionProviders.cpp` 19, `main.cpp` 7, `ManaPayment.cpp` 1, `analyzer/main.cpp` 1. `Lookup` has an `InternedName` overload that
  probes by pointer; `.str()` bypasses it. **Change:** delete `.str()`. Mechanical, byte-identical.
- **COUNTED** 460 copies of `a.def ? a.def : CardDatabase::Instance().Lookup...(a.card_name)`: `TurnSolver.cpp` 289,
  `DecisionProviders.cpp` 82, `ManaPayment.cpp` 49, `main.cpp` 37, others 3. The `TurnSolver_cpp_*` reports ask for `DefOf(a)`;
  the new point is that it is needed in four files, so it belongs in `TurnSolver.h` beside `Action`.
- **Next step:** `InternedName` already points at one registry node per name. If that node held the definition pointer beside the
  string, `LookupInterned` would be two loads instead of a hash-map probe, and `m_by_name_ptr` could go. The pointer must be
  atomic or set only at load. Unit tests call `Register`, which rebuilds the index, so that path must refresh it.
- **Play:** byte-identical. **Risk** low. **Effort** S for the first two, M for the node change.

## cards-8. One `TokenSpec` for 22 parameter families
- **COUNTED** 100 fields in 22 families repeat power / toughness / subtypes / colour / keywords / name (/ count): `attack_`,
  `attack_choose_`, `attack_one_or_more_`, `attack_per_`, `cast_`, `cast_created_`, `combat_damage_`, `dies_`, `endstep_`,
  `etb_created_`, `fade_`, `landfall_`, `ltb_`, `pay_`, `sac_outlet_`, `saga_ch1_`, `spore_`, `tap_`, `tap_created_`, `trick_`,
  `upkeep_`, `upkeep_sac_`.
- They have drifted: `ltb_`, `tap_created_`, `trick_` have no colour or keywords; `created_token_color` is shared by several
  families; `cast_token_*` (cast trigger) and `cast_created_token_*` (spell's own effect) are one word apart.
- **Change:** `struct TokenSpec { int count, power, toughness; vector<string> subtypes, keywords; string color, name; }`, one field per
  family, and a `CreateTokens(state, ctrl, spec)` overload. In the loader, one helper per prefix.
- **KEEP THE JSON KEYS.** `DefHash` and `behaviour_identity` digest the raw entry, `LandAbilityClasses.h` and the audit whitelists
  match raw keys, and a stored keep table compares `card_defs` (`ExhaustiveKeep.cpp:1485, 1669`). Renaming keys would mark cards as
  changed in tables that took days to generate. **The same limit applies to any other parameter merge.**
- **Play:** byte-identical. Removes about 80 fields and 80 loader lines. **Risk** low-medium (many call sites). **Effort** M.
- The 36 `power` / `tough` pairs could become a `PtBonus` the same way, but the gain is smaller. Not recommended on its own.

## cards-9. Eight hand-written card audits share one shape: about 700 lines to one table
- **READ** `CardDatabase.cpp:94-392` (three functions) and `:505-905` (inside `LoadFromJson`). Each re-walks the raw entry and tests
  templates, parameter keys and keywords against its own lists: `BpPutLandReader`, `DupLegendBytes`, `EtbcInertBytes`, upkeep fold,
  hand gain, library reach, walk bound, fodder. COUNTED: 35 lists, 579 strings; the `in` lambda is defined five times.
- **They disagree on spelling.** The first three lower-case keywords. Upkeep fold, hand gain, library reach and walk bound accept
  only `"First strike"`; fodder accepts both. Five cards say `"First Strike"` (Striking Sliver, Knight Exemplar, Goblin Chainwhirler,
  Cosmic Spider-Man, Knight of Meadowgrain), so those four audits refuse them. That fails safe: a fold is lost, never wrong.
- **Change:** move to `src/cards/CardAudits.cpp` as `struct Audit { templates, params, keywords, special }`, one evaluator, and
  one predicate per real special case (loyalty effects, `equip_cost_generic == 0`, lands must be `basic_land`). Compare keywords as
  the `Keyword` enum.
- **Play:** the move is byte-identical. The keyword fix can let a fold fire on those five cards: do it separately, as a play change.
- **Do not** merge the lists themselves: each is a separate proof. **Risk** low-medium. **Effort** M.

## cards-10. Split `LoadFromJson` and share its three digests
- **READ** `CardDatabase.cpp:394-1287`, one 893-line function: audits, identity, subtype interning, five kinds of synthesized face,
  three built-in cards, the Blood Sun twins.
- The FNV digest is written three times (`CardDefHash`, `behaviour_identity`, `mana_only_identity`). For every card that is not a Gate
  or Planar Nexus, `behaviour_identity` is the same digest as `CardDefHash`, on a second deep copy of the entry.
- **Change:** `SynthesizeBackFace`, `SynthesizeBestow`, `SynthesizeKicked`, `SynthesizeMultikicked`, `SynthesizeFaceDown`,
  `AddBuiltInCards`, and one `DigestEntry(entry, drop_keys)`. A shared `MakeFace(def, name)` that resets name, `m_def`, name hash,
  identity and audit bytes would have prevented cards-4.
- **Memory note:** each multikicker / squad card stores 40 full copies (about 0.6 MB each, three cards). Harmless; mention only.
- **Play:** byte-identical; digest values must not change. **Risk** low. **Effort** M.

## cards-11. Parameters that can be deleted now
**(a) No card uses them (checks the list in rules-8 of the first review).** COUNTED: exactly ten loader keys are used by no card,
top level or nested. Eight are deletable. All have default values that make their readers do nothing, so removal is byte-identical.

| Parameter | Declared (`CardDatabase.h`) | Readers to remove |
|---|---|---|
| `dies_impulse_requires_type` | 3782 | `SpellEffects.h:19943-19944` |
| `equip_scale_tough_per_equipment` | 2207 | `SpellEffects.h:7515, 7564, 7569`; `TurnSolver.cpp:33845, 47195` |
| `etb_target_creature_pump_toughness` | 2029 | `SpellEffects.h:65422-65451`; `GoldFishRunner.cpp:2283`; `TurnSolver.cpp:44562`; one test |
| `hand_size_anthem_tough` | 4999 | `SpellEffects.h:10247`; `DecisionProviders.cpp:2907` |
| `landfall_token_keywords` | 372 | `SpellEffects.h:14488` (keep if cards-8 is done) |
| `ripple` (innate) | 920 | `SpellEffects.h:73418, 73465`; `GoldFishRunner.cpp:2298`; `TurnSolver.cpp:29294, 48255`. `grants_ripple` is live |
| `scales_per_matching` | 484 | `SpellEffects.h:10111`; `GoldFishRunner.cpp:567, 885`; `TurnSolver.cpp:45044, 45532` |
| `splice_cost` | 2660 | `ManaPayment.cpp:4743, 5095`; `TurnSolver.cpp:103454` |

**Not deletable:** `bounce_all_creatures` (rules-8 lists it, but the loader sets it from `..._except_subtypes` at `CardDatabase.cpp:2139` and
six places read it; only its JSON read is unused) and `phase_mana_source` (set by the built-in Shrine Mana cards).
Also drop the matching rows in `scripts/audit_viewer_decisions.py`. About 60 lines. **Risk** low. **Effort** S.
`splice_cost` and `equip_scale_tough...` are general rules support; keep them if such a card is expected soon.

**(b) Loaded, used by one card, read by no engine code.** COUNTED, 8 besides the loader-only `on_cast_trigger_any_mv`:
`attack_trigger_impulse_playable`, `iroas_combat_guard`, `attack_may_pay_tap_permanents`, `destroy_target_creature`,
`grants_temp_hexproof`, `cast_trigger_untap_pump_grants_trample`, `cast_trigger_team_pump_trample`, `resolve_team_pump_trample`.
This confirms the first review's list. They document modelling choices, so keep the JSON, but the struct fields could go: with cards-3,
a table entry `{"key", Inert}` would accept the key, record the intent and store nothing. Three tests read such fields.

**(c) Loader leftovers.** COUNTED across `src test scripts tools`: `CardTier` and `CardDefinition::tier` are written at six places and
read nowhere; `CardTemplateToString` has no caller. `CardTemplate::Haste` and `"haste"` are used by no card and guard branches in
`EffectHandler.cpp:561`, `GoldFishRunner.cpp:552, 879`, `SpellEffects.h:39936`, `TurnSolver.cpp:36037, 45527`. About 45 lines. **Effort** S.
`src/cards/custom/` holds only `.gitkeep`, and the "Tier 3: C++ file in custom/" comments describe a design never used.

## cards-12. `CardParams` layout: hot fields are spread over the whole object
- **COUNTED** (computed offsets): the 60 most-read fields occupy 39 different cache lines. The fields a mana walk wants first are on
  lines 7 (`produces`), 36 (`enters_tapped`), 43 (`produces_amount`), 75 (`mana_rock`), 170 (`is_land_aura`).
- **Change, cheapest first:**
  1. More load-time flags beside `enter_watcher` on `CardDefinition`. Candidates that read only the definition: `IsScaledManaLand`
     (57 name occurrences, 4 fields on 4 lines), `IsScaledManaDork` (50, 6 on 6), `IsLordPermanent` (14, 6 on 5), `IsOnDemandSacDef` (14).
  2. Move the 104 `optional<ManaCost>` (5.8 KB, mostly empty) into a small sorted list with an accessor. Larger change.
- **Not proven:** I did not find a loop that touches many lines per permanent often enough to be sure this pays. Profile before
  step 2; step 1 is worth doing where a function already shows up. **Play:** byte-identical. **Effort** S per flag, L for step 2.

## cards-13. Near-duplicate parameters: few real merges
I compared the lifegain, draw, drain and choose-type families with their comments. Most look alike but differ in trigger or rule
(damage against life loss; conditional against not). The defensible merges, at struct level only (see cards-8 on keys):

| Pair | Difference | Suggestion |
|---|---|---|
| `etb_lifegain` (4 lands) / `etb_self_lifegain` (3 permanents) | which code path fires it | one field, both paths read it |
| `sac_draw_cost` (Clue) / `sacrifice_draw_cost` (6 cards) | the second also taps | one cost plus `sac_draw_taps`; at least rename, the names say nothing |
| `chooses_creature_type` / `choose_type_on_enter` | the first also means "cost reducer" | choice flag plus the existing `reduces_spell_subtype_amount`; about 20 readers want the reducer meaning |
| `tap_draw_then_discard` (bool) / `tap_post_draw_discard` (int) | count | one int |
| `upkeep_draw` + `upkeep_life_loss` / `hellbent_upkeep_*` | an intervening "if" | one trigger with a condition flag |

- **Single-card names on general effects:** `horn_draw_on_land_play`, `kruphix_banks_mana`, `karametra_cast_land_search`,
  `keranos_first_draw`, `ephara_upkeep_draw`, `hinata_cost_reducer`. Rename or generalize one only when a second card needs it.
  918 single-card fields is the normal cost of this design, not a defect.
- **Play:** the first row must keep trigger order. **Risk** medium for little gain. **Effort** S each. Low priority.

## cards-14. Comments and card text
- **Stale and dangerous (READ):** the comment above `DefHasCreatureEnterWatcher` says it has "six terms" and that
  `own_creature_enters_draw` is "deliberately NOT" one. It has 15, and that is one of them. `CardDefinition::enter_watcher` repeats
  "six". This function decides whether a trigger is skipped, so its contract should be right. (I compared it with
  `FireCreatureEnterWatchers`: the other parameters read there are filters, or the separately gated Emiel loop. It is in step today.)
- **Header size:** 472 KB of `CardDatabase.h` is comment. Move the per-card history (dates, quotes, measurements) to `docs/`, keep one
  or two lines of meaning per field. No effect on code; it makes the file readable.
- **`cards.json`:** 73% of the `oracle_text` characters are bracketed modelling notes. A separate `"notes"` key would let tools compare
  real card text directly. It must be added to the ignored keys in both digests (`CardDefHash` and `behaviour_identity`) and in
  `mana_only_identity` first, or every edited card's hash changes. Tools that read bracket notes need the same change.
- **Play:** byte-identical. **Risk** low; for the last, medium. **Effort** S, M, M.

---

## Suggested order
1. Now-safe small items: 1, 4, 5, 7 (first part), 11, 14 (first bullet).
2. Then 2 and 6.
3. When the tree is quiet: 3, then 9 and 10 together, then 8.
4. 12 only with a profile; 13 only when touching those cards anyway.

## Coverage
- **Read closely:** `CardDatabase.cpp` 1-1500 and 1732-1960; `CardDatabase.h` 1-140 and 6457-6985; `CardTemplate.h`; `LandAbilityClasses.h`;
  the code quoted above.
- **By script only:** the other 1,700 lines of `BuildParamsFromJson`, the 6,300-line struct body, all of `cards.json`, and reads of each
  field across `src test tools scripts`.
- **Limits:** reads are matched by member name, so a same-named field of another struct could hide an unread parameter. The size and
  offsets are hand-computed, assuming `ManaCost` is 52 bytes.
- **Not reached:** whether oracle text matches the parameters; the Scryfall reference files; `NameRegistry` / `SubtypeRegistry` beyond the
  lookup path; `decks/`, which is not in the snapshot.
