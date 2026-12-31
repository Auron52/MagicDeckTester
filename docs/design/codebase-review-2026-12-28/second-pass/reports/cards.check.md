# Check of cards.md

Read in the snapshot; counts redone by my own script. Nothing compiled or run. No finding is refuted outright, and none repeats the
first review (cards-11 checks and extends rules-8). Six need a correction before anyone acts on them.

## Corrections

### cards-5: the "hidden coupling" is wrong
- `SpellEffects.cpp:7386-7405` has an `else` branch: when `HasSubtypeRestrictedMana()` is false it still walks the battlefield for
  `BigSpellOnlySource`. In a pool without Giada and Smokebraider the Troyan key does NOT vanish. Delete that bullet.
- A new per-game flag must therefore cover both branches (restricted source OR big-spell source), as the report's change says.
- Four booleans are always true (token, counter, quest, subtype), not three.
- The comments at the readers already admit it (`SpellEffects.h:13055-13065`, `SpellEffects.cpp:7372`, `GameState.h:1257, 1388`). Only
  the `CardDatabase.h:6903-6931` comments are wrong. The doubler test is kept on purpose there as a "cheap first test";
  since it is always true, removing it is still byte-identical.
- The new `GameState` flag costs more than the stamp: `deck_has_token_doubler` is also merged at `GoldFishRunner.cpp:2920`, compared
  at `TurnSolver.cpp:138071`, and `sizeof(GameState)` is asserted.

### cards-10 (and cards-4): one `MakeFace(def, name)` for every face is not byte-identical
- The face-down form, the bestowed Aura and the nonland double-faced back are deliberately NOT copies of the front
  (comments in `CardDatabase.cpp`: "it is built from nothing, so no param of the real card ... can leak"). `MakeFace` fits only the
  land double-faced back, kicked and multikicked faces.
- Kicked faces inherit the front's audit bytes today. Those bytes are read for permanents on the battlefield
  (`bpput_land_reader` `TurnSolver.cpp:44805`; `etbc_board_inert` :117023; `walk_bound_audited` :16482; `upkeep_fold_audited`
  `SpellEffects.h:69077`). Resetting them in a shared helper can turn a fold off for a kicked creature and so may move play.
  Reset only name, `m_def`, name hash and identity there; treat the audit bytes as a separate change.

### cards-3: startup cost is overstated
- nlohmann is pinned at 3.11.3 (`CMakeLists.txt:100`) and the project is C++20, so its objects use `std::less<>` and
  `value(KeyType&&, default)` looks a literal up directly. No `std::string` is built from the key. The 1.46 million failed lookups are
  right (1,122 x 1,302); each is a few string compares in a tree of about 3 entries. The case for the table is maintainability and the unknown-key error, not speed.
- Two keys, `reflect_dealt_damage` and `grants_reflect_to_subtype`, are read through a local lambda (`CardDatabase.cpp:2154`) into an
  enum. They need their own overload, or "unknown key throws" would reject the five cards that use them.
- Counts confirmed: 1,113 simple assignments, field name equal to key in all; no bool or int default differs from the struct.

### cards-13: several of these merges move play
- `tap_draw_then_discard` into `tap_post_draw_discard`: they are different decisions. The first uses `ChooseNonCleanupDiscardIndex`; the
  second goes through `ResolvePutBackFromHand` and opens a searched discard axis (`SpellEffects.h:49511-49516`, `TurnSolver.cpp:35594`).
  Merging gives Troyan that axis.
- `etb_lifegain` and `etb_self_lifegain`: providers read them separately (`DecisionProviders.cpp:29994, 42447, 72591` against
  `76115, 76160, 76604`), so one field reclassifies cards in deck policies. It is not only a matter of trigger order.
- `sac_draw_cost` and `sacrifice_draw_cost`: the second marks a "dig source" (`HasAnyDigSource`, `SpellEffects.h:61160`); a Clue would
  become one unless every such reader also tests the tap flag. Rename only.
- Overall: drop the merges. The report already gives them low priority.

### cards-9: which audits lower-case, and what the spelling fix reaches
- Only two of the first three functions lower-case keywords (`DupLegendBytes`, `EtbcInertBytes`). `BpPutLandReader` only looks for "walk".
- 35 lists, 579 strings and five `in` lambdas: confirmed. The four audits do refuse `"First Strike"`.
- Of the five cards, only Cosmic Spider-Man (Five Colour) and Knight of Meadowgrain (Kithkin) would pass those four audits after the
  spelling fix (I ran the lists against `cards.json`). Striking Sliver, Knight Exemplar and Goblin Chainwhirler still fail on their
  template or parameters. So the play change is limited to those two decks.

### cards-2: two cautions
- A `static const CardDefinition` for the Chandra emblem would be shared by all workers, and `LookupCached(emblem.card)` fills `m_def`
  lazily on first use. The database pre-resolves its own prototypes to avoid exactly that race with struct copies
  (`RebuildInternedIndex` comment). Set `m_def` inside the initializer. A cache for `FetchParamsForSpec` must be `thread_local` or built at load.
- Most rows are one card at one resolution (Fiery Gambit, Finale, Bilbo, typecycling, Transmute). Only the fetch ranking is likely to matter.

## Confirmed, with additions

- **cards-1.** Checked against the live decklists: Ruby Medallion is only in Dragonstorm; the flashback cards are in CMC Burn, Gods,
  Shades and Spirits. No deck has both, so it is byte-identical today. Two more callers: `TurnSolver.cpp:40057, 40650`.
- **cards-4.** Identity is not reset, as said. The reader list was incomplete: `HandCardContentHash` (`TurnSolver.cpp:26203`) reads the
  identity and IS applied to battlefield permanents (:30546, :30562, :33083, :33382). Those sites take only creatures, Equipment or
  non-mana noncreatures, so no double-faced land reaches them. "No wrong play today" stands, and the margin is thinner than stated.
- **cards-6.** All 19 sites found. `SpellEffects.h:3115, 3117` pass the name to a lambda, so that lambda must take a definition.
  `main.cpp:3767` also spells the "(Face-down)" suffix.
- **cards-7.** I count 74 and 462 with looser patterns, against 70 and 460. The `InternedName` overload exists (`CardDatabase.h`, `Lookup`).
- **cards-8.** All 22 families found. The digest limit on JSON keys is real; the file is `src/analyzer/ExhaustiveKeep.cpp`.
- **cards-11.** (a) The ten unused loader keys match exactly; no other reader in `test`, `scripts` or `tools`. (b) All eight have no engine
  reader; three tests read them. (c) `CardTier` is never read, `CardTemplateToString` has no caller, no card uses `haste`. `tier`
  is written at eight places, not six.
- **cards-12.** Predicates and scattered fields as described. The report says the gain is unproven; keep it behind a profile.
- **cards-14.** The comment says six terms and "deliberately NOT" `own_creature_enters_draw`; the function has 15, including it.

## Not checked
Hand-computed `sizeof(CardParams)` and offsets; the claim that loaded string and vector defaults match; line-count savings.
