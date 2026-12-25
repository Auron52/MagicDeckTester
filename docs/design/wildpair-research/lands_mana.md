# Wild Pair -- mana base + implemented non-creature cards (read-only research, 2026-12-25)

Tree read: `.claude/worktrees/wildpair-20261225-claude` (HEAD 14d7dac3d). No file edited, nothing built or run.
All line numbers below are in that tree. Oracle text from `research/oracle.txt` only.

## 0. Corrections to the brief

* The deck has **27 lands**, not 26: Hangar 3 + Rushwood 4 + Hollow Trees 2 + Hickory 4 + Peat Bog 4 + Remote Farm 4 +
  Gemstone 4 + Tendo 1 + Tomb 1 = 27 (60 cards total with the spells), plus 4 Lotus Bloom.
  21 of the 27 enter tapped (all except Gemstone x4, Tendo, Tomb).
* Sterling Grove costs **{G}{W}** (oracle.txt:101). {1} is the cost of its sacrifice-tutor ability.

## 1. TOP FINDING -- provider routing (affects every card below)

`DetectDecisionProvider` (src/ai/DecisionProviders.cpp:40120-40125) sets `storage_lands = true` for any card with
`storage_land` AND `produces` containing Green. **Rushwood Grove and Hollow Trees trip it.** `storage_lands` returns at
DecisionProviders.cpp:40841, above `enchanted_evening` (Sterling Grove's `grants_other_enchantments_shroud`,
40126) and above `anti` (Enlightened Tutor's `tutor_to_top`). So with no new signature, **Wild Pair routes to
StorageLandsProvider**. That means its Drop-of-Honey prune, the 5i cleanup-discard buckets, `SlLandRank`'s hard-coded
storage-name ranking (DecisionProviders.cpp:23361-23376; "Subterranean Hangar" would fall to k=4), and
`StorageActivationAmount = PlanExact` (DecisionProviders.h:6514).
**Fix:** the Wild Pair provider's signature must return **above** `storage_lands` (line 40841). It should key on a
Wild Pair param, not on a land. The provider-design agent owns this; recorded here because it changes how every mana
card plays.

## 2. Subterranean Hangar (MISSING -> Tier 1, data-only)

**Precedent:** Mercadian Bazaar (cards.json:1606-1624) is a textual copy of Rushwood Grove (cards.json:1625-1643)
with the colour letter changed (verified in python: equal after the {G}/{R} and "produces G"/"produces R" swap). Hangar is
the same copy with B. I produced it with `sed` from the raw Rushwood lines (cards.json:1625-1643), replacing the name,
`Add {G} for each` -> `{B}`, `produces G;` -> `produces B;`, `VARIABLE {G} source` -> `{B}`, and `"G"` -> `"B"`. No G
remains, and the oracle prefix equals oracle.txt:105-108 exactly. The full text is saved verbatim in
`research/subterranean_hangar.entry.json.txt`. Insert it textually after Hollow Trees' closing `},` (cards.json:1662,
before Tinder Farm) to keep the storage lands together. Do not use json.dumps. Parameters:

```
   "template": "basic_land",
   "parameters": {
    "produces": [
     "B"
    ],
    "enters_tapped": true,
    "storage_land": true,
    "storage_charge_mode": "tap"
   }
```

The oracle prefix is `"This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters from this land: Add {B} for each storage counter removed this way. [STORAGE-COUNTER BATTERY (storage_land, storage_charge_mode:tap, produces B; ...` and it continues with Rushwood's bracket note unchanged except `VARIABLE {B} source`.

**No C++ change is needed.**
* Grepping quoted `"Rushwood Grove"` across src/scripts/tools finds exactly one code use: `SlLandRank`'s name table
  (DecisionProviders.cpp:23367). That table belongs to the StorageLandsProvider and is moot once routing is fixed (§1).
  Everything else is comments. `"Mercadian Bazaar"` is name-keyed only in Worldfire-provider-gated payment code
  (ManaPayment.cpp:16341 gates on `ResolveProvider(state).Name()=="Worldfire"`; ApplyWorldfire* at 20526/20667). The
  viewer (tools/play/index.html) has no storage-land names: storage_hold is a generic decision (#6).
* Every behaviour reads params: `storage_land`, `produces`, `storage_charge_mode` (AIEngine.cpp:4737-4738).
  `LandAbilityClasses.h:82,85` already classifies `storage_charge_mode` / `storage_land` (the Blood Sun key pin test
  works by key, not by name).
* Hangar is BLACK, so it does not trip the green storage signature by itself.

**Audit scripts**
* `scripts/audit_card_costs.py` is **pure python** (stdlib urllib + `analyze_deck.LoadDeckCounts` for `--deck`; that
  import pulls `engine_bin` but runs no build at import). It needs **network** (api.scryfall.com). It **skips every
  entry whose local mana_cost is empty** (line ~120 `if not local_cost: continue`), so it never checks Hangar or any
  land, and Lotus Bloom too (cost "").
* `scripts/audit_card_fields.py` (offline default) is pure python with **no network and no build**. It audits **all of
  cards.json** (not deck-scoped) against `src/cards/data/scryfall_reference.json`. It **fails closed (exit 1) on any
  card missing from the snapshot**, so Hangar (absent from the snapshot) would turn the `card_fields` gate in
  verify_deck.py red. The same applies to every other new card this deck adds (Griselbrand, Iona, Hunted Horror,
  Dreadnought, Wild Pair, Gisela, Ashen Rider, Rhonas, Arbiter, Serra's Emissary are all absent from cards.json today).
* `--update` needs network only, no build. But `do_update` re-fetches **every** card (~1090 at a 0.25 s throttle, about 5+ min)
  and would bring in unrelated Scryfall drift. **Cleaner:** call `do_update` with a filtered card list. It loads the
  existing snapshot, overwrites only the passed names, and rewrites with
  `json.dumps(indent=2, sort_keys=True, ensure_ascii=False)`. I verified the committed snapshot round-trips
  byte-for-byte through exactly that dump (True, 1082 keys), so only the new keys change:
  `python3 -c "import sys,json; sys.path.insert(0,'scripts'); import audit_card_fields as a; N={...new names...}; a.do_update([c for c in json.load(open(a.CARDS))['cards'] if c['name'] in N], 0.25)"`
  (the json.dumps rule is about cards.json, not the snapshot). Hangar's snapshot entry: `{"cmc": 0.0, "keywords": [],
  "mana_cost": "", "oracle_text": <oracle.txt:106-108>, "power": null, "toughness": null, "type_line": "Land"}`,
  sorted between "Stuffy Doll" and "Sulfur Falls".
* As with Rushwood, the bracket note will raise the usual **advisory** oracle_text divergence (similarity ~0.11). That is
  expected for every bracket-noted card and does not block.

## 3. Storage lands (Rushwood Grove x4, Hollow Trees x2, Hangar x3) -- OK

* **Charge model:** +1 `storage_counters` at end of OUR turn on every untapped storage land. Executor:
  GameEngine.cpp:2284-2290 (CleanupStep). Rollout: TurnSolver.cpp:96475-96482 (SimulateEndAndStartNextTurn). Combat
  probe: Combat.cpp:905-910. Identical code in both worlds.
* **Correct for Hangar's '{T}: Put a storage counter'?** Yes. It is the same rule as Rushwood/Bazaar. Literal optimal
  play taps the land to charge at the end of the opponent's turn, which keeps it available as a burst on our own turn.
  It gets one tap per untap cycle, and a burst turn leaves it tapped through the opponent's turn, so it cannot charge.
  The model's "+1 if untapped at end of our turn" gives the same counter count every turn and the same earliest burst
  (played T -> first burst T+2 for 1). Hollow Trees' upkeep-if-tapped (don't untap, +1 at upkeep) gives the same series too.
* **Burst as a variable source:** `PermanentManaYield` (SpellEffects.h:41616-41620) returns `storage_counters`. This
  yield is threaded through BuildPool / BuildAvailableMana / the greedy / the backtracker (the DFS mode carries
  `remove_storage`, ManaPayment.cpp:19691). A tap floats every counter (TapSourceIntoFloat, ManaPayment.cpp:662/796).
  The colour is the land's single `produces`, so Hangar gives B: Hunted Horror needs Hangar at >= 2, and Griselbrand's
  BBBB can come from Hangar at 4, or Hangar 2 + Peat Bog.
* **Selection** (which storage land to tap and how much): the payer's StorageSelectKey (SpellEffects.h:37042)
  chooses it. That is mana-solver work and **not a search branch**, which is consistent with "no branching on mana". The
  autonomous hold decision (`DecisionProvider::StorageLandHold`, DecisionProvider.h:5646-5662) defaults to false. It
  is consulted once per turn at the start of main 1 (AIEngine.cpp:4729-4748) and never branched. The payer leaves
  storage lands untouched when the bill is payable without them, and an untouched land charges.
* **AMOUNT (provider default -- surface to USER):** base `StorageActivationAmount` = All (DecisionProvider.h:381):
  every counter bursts and any surplus floats away at phase end. StorageLandsProvider uses PlanExact (USER 2026-12-04,
  "You need to choose the amount and that should just be based on what you need to cast", given for Storage Lands; the
  USER's reason, "not how it works in real games", is general). For Wild Pair, PlanExact keeps unspent counters for
  the later 8-9 mana hard-cast. **Recommended default: PlanExact for the Wild Pair provider (one-line override).
  This is a per-deck USER rule, so state it.**
* Dominance: DomAxis::StorageCounters is MoreDominates (DecisionProvider.h:181), so lands at different counts are not folded.
* Viewer: decision #6 storage_hold already covers both charge modes (main.cpp:6903-6921; index.html `storageHold`).
  Nothing new to wire.

## 4. Tendo Ice Bridge -- OK, no mis-model

* Enters with 1 charge counter: LandPlay.cpp:230-232 (`charge_counters = enters_with_mana_counters << DoublerShift`).
  No `enters_tapped`, so it enters untapped, which is correct.
* Counter spent ONLY on a coloured tap: ManaPayment.cpp:937-939 decrements when
  `mana_counters_are_mining || col != produces.front()`. `produces.front()` is C, so the {C} mode is free. The
  backtracker uses the same predicate (`mode.remove_charge`, ManaPayment.cpp:19696-19698), and so do the DFS
  `mana_counter_spend` (SpellEffects.cpp:6429-6431) and the bt-flex label gate (SpellEffects.cpp:5823-5825).
* With 0 counters it offers only {C} (EffectiveProducesFor, SpellEffects.h:58155-58162, returns kC). It is not
  sacrificed, because `sacrifice_when_mana_counters_empty` is absent (SacrificeDepletedLands, SpellEffects.h:69648-69652).
* The prepay laundering guard (a {C} riding `wild` cannot pay a coloured pip) is `MTG_PREPAY_COUNTER_C`, default ON
  (TurnSolver.cpp:80007-80018). Covered by the Gods deck (which runs Tendo).

## 5. Depletion lands (Hickory Woodlot / Peat Bog / Remote Farm x4) and Gemstone Mine x4 -- OK

* Depletion: `enters_tapped` + `enters_tapped_with_depletion 2` is stamped at the land drop (LandPlay.cpp:229
  PutDepletionCounters). `produces_amount 2` gives two of the one colour per tap, and DecrementDepletionOnTap
  (SpellEffects.h:68280) takes one counter. The sacrifice at 0 is SacrificeDepletedLands (SpellEffects.h:69635),
  called by the executor's SBA (GameEngine.cpp:2383) and the rollout (TurnSolver.cpp:95575, 96056, 84703). Colours:
  Hickory G, Peat Bog B, Remote Farm W. All three carry byte-identical parameters apart from the colour letter.
* Gemstone Mine: 3 mining counters (`mana_counters_are_mining`, so every tap spends one), any of WUBRG, no mana at 0
  (SpellEffects.h:58161). Sacrificed when empty through `sacrifice_when_mana_counters_empty` on the same sweep.
* Each of these cards is already exercised by shipped decks (Fungus, Dragonstorm, Breaching, Storage Lands, Gods, many
  white decks).
* **Old wording on Peat Bog / Remote Farm:** their oracle_text names the card ("Peat Bog enters tapped ... on it,
  sacrifice it."), the old form. audit_card_fields does **not** flag it: `norm_oracle` maps the card name and "this land"
  to "~", and the similarity is 0.99, above the 0.80 advisory threshold (verified by calling `diff_card` in python: no
  hard, no advisory). Refreshing both to current Scryfall wording (oracle.txt:65-67, 78-80: "This land enters tapped
  with two depletion counters on it.\n{T}, Remove a depletion counter from this land: Add {B}{B}. If there are no
  depletion counters on this land, sacrifice it." / {W}{W}) is **play-neutral**, because CardDatabase strips oracle_text
  from the canonical hash (CardDatabase.cpp:23, `canon.erase("oracle_text")`). It is optional and cosmetic. Hickory
  Woodlot (oracle.txt:40-42) already uses the new wording. Both cards are fully parameterised with nothing unmodelled,
  so no bracket note is required, though a one-line "[byte-identical params to Hickory Woodlot ...]" would match house style.

## 6. Ancient Tomb -- OK (damage sites, for the Gisela/Elderscale agent)

`produces C`, `produces_amount 2`, `tap_self_damage 2`, `tap_self_damage_any_mode`. The damage is applied in
**TapSourceIntoFloat** (ManaPayment.cpp:662):
* armed board (`state.dmg_events_armed`): `dmgev::PainForTap` (DamageEvents.h:230-240) -> `dmgev::ArmedManaTap`
  (DamageEvents.h:198). This is a real damage event.
* **unarmed board: `lifechange::ChangeNoEvents(state, active, -pain)` (ManaPayment.cpp:773). This is a bare life
  change with NO damage event.** Gisela's "prevent half" and Elderscale's "reduces it to 7 instead" can only see Tomb
  damage if the deck is armed. Arming is the closed predicate in GoldFishRunner.cpp:2482-2498
  (noncreature_damage_lifegain / land_tap_damage_each_player / prevent_noncombat_to_self_gain / lifegain_multiplier /
  lifegain_plus). Neither card is a term today.
* The DFS/backtracker prices the same pain via `mode.self_damage` (ManaPayment.cpp:19685-19690), and the DFS
  activation at SpellEffects.cpp:5845-5848.
* Elderscale's current `etb_life_floor` (SpellEffects.h:17148) is only the ETB "becomes 7" clause.

## 7. Lotus Bloom -- OK

Suspend 3 (`suspend_time_counters 3`, Action::Kind::Suspend; CastOffSuspend arrival in both worlds). Sac for mana is
ON DEMAND (`IsOnDemandSacDef`, SpellEffects.h:55069: sac_for_mana_amount 3, no produces). The shared payer sacrifices
it only when the cost is otherwise unpayable and floats **three of ONE colour**, picked by "the pip the cost is shortest
of, then the line's, the hand's, WUBRG" (oracle bracket). The gates credit it as three wild (`OnDemandSacSupplyNow`,
SpellEffects.h:55110). So it can pay Wild Pair's GG (+1 generic), three of Griselbrand's BBBB, Iona's WWW, or Gisela's R.
It is a solver source in both worlds. The name-keyed Lotus Bloom sites in ManaPayment.cpp (16481, 16990, 17105,
17240, 20568, 20672) all sit in Worldfire-gated branches or Worldfire-named functions, so they are inert here.

## 8. Enlightened Tutor -- OK

`tutor_to_top`, `tutor_types ["Artifact","Enchantment"]`. `CardMatchesTypeName("Artifact")` uses
`HasType(Artifact)` (SpellEffects.h:3182), so **Phyrexian Dreadnought (Artifact Creature) qualifies**, as do Wild
Pair, Sterling Grove and Lotus Bloom. DeckProvider (DecisionProviders.h:461-466) has no override, so
`GenericProvider::TutorCandidates` (DecisionProviders.cpp:2457) returns every distinct legal library name
(GenericTutorList, 2406). There is no width cap. Timings: main-phase cast, and the searched UPKEEP window
`GameEngine::UpkeepTutorOptions` (GameEngine.cpp:749), which the executor (1382/1403) and the rollout
(TurnSolver.cpp:97075) both read. The upkeep cast makes the card this turn's draw.
Mana note: in upkeep, a single {W} from Remote Farm spends a depletion counter and the second W is lost at the end of
the upkeep (CrossManaBoundary). That is mana-solver business and not a branch.
(Provider caveat: with routing fixed, a Wild Pair provider may want to ORDER Wild Pair first. A prune is lossy, so it
stays default OFF and is a USER decision.)

## 9. Sterling Grove -- OK

`grants_other_enchantments_shroud`, `sac_tutor_top_cost {1}`, `sac_tutor_top_types [Enchantment]`. The activation is
enumerated as `PermAbilityMode::SacTutorTop` (TurnSolver.cpp:39342) and resolved through SpellEffects.h:48803. It also
appears in the upkeep window (GameEngine.cpp:777-801). Its targets are the Enchantment names in the library, which here
means Wild Pair (and another Grove; the deck runs 1).
**What the shroud binds here:** our own targeting of our OTHER enchantments, which in this deck means only Wild Pair.
Rhonas's pump targets creatures, so it is unaffected. The one live interaction is **Ashen Rider's "exile target permanent"**:
with a Grove out it cannot target our Wild Pair, and we would never want it to. Its real target is Hunted Horror's
opponent Centaur tokens. The Ashen Rider implementer must route target legality through PermanentHasShroud, as the
Enchanted Evening cards do. Shroud is gated by the deck stamp `deck_has_enchantment_shroud` (GoldFishRunner.cpp:2225, 2403).
The static is effectively inert-but-correct here, and no bracket change is needed.

## 10. Colour coverage and speed (informs the provider; mulligan = USER decision)

Sources: **W** Remote Farm 4 (WW), Gemstone 4, Tendo 1 (once), Bloom 4. **B** Peat Bog 4 (BB), Hangar 3 (variable),
Gemstone, Tendo, Bloom. **G** Hickory 4 (GG), Rushwood 4 + Hollow 2 (variable), Gemstone, Tendo, Bloom. **R**
Gemstone / Tendo / Bloom only. That is fine because Gisela normally arrives off Wild Pair (Rhonas 5/5 -> total 10 ->
Gisela/Ashen Rider/Arbiter). **C** Ancient Tomb 2.

Speed: the depletion lands are two-shot "Sol lands" (T1 land -> 2 mana on T2 and T3, then sacrificed), so a steady
pair of depletion lands sustains ~4 mana a turn. Storage lands add +1 per idle turn from T+2. Lines:
* T2 Hunted Horror: Peat Bog T1 (~40% to hold one of 4 in 7).
* T3 Wild Pair (6): only with T1+T2 depletion lands and a T3 Ancient Tomb (2+2+2).
* T4 Wild Pair: common (two depletion lands live + Tomb/Gemstone + a banked storage land; or a T1-suspended Lotus Bloom
  arriving T4 for +3). Wild Pair access (4 WP + 4 ET) by T3 on the play is ~75%.
* 8 (Griselbrand BBBB / Ashen Rider) and 9 (Iona WWW) hard-casts are backups. They need banked storage plus Bloom,
  around T5-T6. The designed route is a cheap cast-from-hand trigger: Horror (BB, total 14) fetches Griselbrand / Iona /
  Serra's Emissary / Elderscale Wurm; Rhonas (3, total 10) fetches Gisela / Ashen Rider / Arbiter.
* Opening 7: E[lands] = 3.15. P(0-1 land) = 8.8%, P(>=1 depletion land) = 81%, P(>=1 G-capable land) = 88%.
* Hazards for the solver: 21/27 lands enter tapped, so curving out depends on the land-drop ORDER (searched). Depletion
  lands disappear, so land count shrinks over the game. A single {W} for Enlightened Tutor off Remote Farm wastes a W.

## 11. Second-main relevance (2c-bis) -- none

None of these cards has a main-1-vs-main-2 difference that is not already handled:
* Storage hold is decided once at the start of main 1. Charging depends only on the end-of-turn tapped state.
* Lotus Bloom's suspend is sorcery-timed with no combat interaction.
* Enlightened Tutor / Sterling Grove: the next draw is identical whether they resolve in main 1 or main 2. The upkeep
  window is searched separately.
* The depletion / Gemstone / Tendo / Tomb choices are payment choices, not timing choices.

## Open questions (for the parent to surface)
1. Wild Pair provider `StorageActivationAmount`: PlanExact (recommended) vs All (base). This is a per-deck USER rule.
2. The provider signature must return above `storage_lands` (§1). This is mandatory, not a question, but the provider
   agent must do it.
3. Whether to refresh Peat Bog / Remote Farm oracle_text to the current wording. It is cosmetic and play-neutral; my
   default is to refresh.
