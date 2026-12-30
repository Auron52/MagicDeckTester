# addcf-bound: what the addition counterfactual costs, and a bound on it (2026-12-30)

Branch `wip/addcf-bound`, based on `origin/wip/ctl-int13` (6509ff0033 = int13f). Not built: syntax checks only
(`-fsyntax-only` on every changed TU, clean). Two replays were run on the int13f binary (`build/scratch/duel/int13f/mtg.kab`,
`MTG_DUEL_FC_TRACE=1`, one lane slot each, cut after round 2). Their scratch is in `build/scratch/addcf-bound/{on,burn}`,
and the analysis scripts are `ana.py`, `ana2.py` and `ana3.py` in the same place.

What prompted it: the cost ledger (wip/duel-cost, `logs/duel/cost-ledger.md` 3c / P0). It measured R13__EE__Stompy__01
rounds 1-2 on int13f at **2,127 CPU-s with `MTG_DUEL_FC_ADD_CF` ON against 1,111 with `=0`**. Set9's int13c, before the
flag existed, spent 952.

## 1. Mechanism

`MTG_DUEL_FC_ADD_CF` (s9fix-cycgap item 1, Gap B) adds one lazy forecast game for every DISTINCT addition set that a
lookahead line reaches inside the horizon, per world. An addition is one of OUR nontoken, nonland, printed-noncreature,
non-Aura permanents that is not on the forecast's starting board (`FcAddEligible`). It is keyed by
`round << 24 | FcAddKey(projection)`, and that 24-bit hash includes tapped, fade / charge counters, temporary P/T and so
on. The game is the other side's development forecast, played with the additions put on its board.

**Where the cost is: the forecast side's game, not the count.** Per half-turn of R13__EE__Stompy__01 (replay `on`;
"cf" = every counterfactual game of the half-turn, land / hand / addition; wall = sum of each game's own wall):

| half-turn | searching side -> forecast read | main games | cf games | cf wall | cf with output identical to main (units too) | cf repeating an earlier game of its world | ledger fc CPU-s, ON / `=0` |
|---|---|---|---|---|---|---|---|
| r1 A | EE -> Stompy | 8 (10 s) | 91 | 100 s | 75 (68) | 81 | 87 / 7 |
| r1 B | Stompy -> EE | 8 (34 s) | 20 | 104 s | 1 (0) | 1 | 347 / 283 |
| r2 A | EE -> Stompy | 8 (2 s) | 327 | 98 s | 139 (132) | 279 | 214 / 10 |
| r2 B | Stompy -> EE | 8 (91 s) | 29 | **727 s** | 2 (2) | 2 | **988 / 133** |

* **About 70% of the counterfactual wall, and 855 of the ledger's +1,016 CPU-s, is r2 B: Stompy's search reading
  EE's forecast with Stompy's additions.** Stompy has exactly two eligible cards, Sol Ring and Call of the Wild, so each
  world builds only 2-6 addition sets (29 games in all). But each is an EE forecast game, at ~25 s against ~11 s for
  EE's main forecast games: EE's search does more when it has something to answer.
* **Those games are genuine.** 27 of 29 differ from the main forecast, and they differ from each other: 2 repeat an
  earlier game of their world. EE answers the additions or changes plan around them. It holds Parallax Wave
  (`Wild Growth; Parallax Wave` -> `Wild Growth`, 3 games), holds Enchantress's Presence (3) or Opalescence (2),
  aims the Wave at a different creature (4), and casts Force of Vigor (2). That last one is the same shape as Gap B,
  the Calming Verse on a Cyclone. EE can also see every addition: Force of Vigor, Oblivion Ring and Calming Verse
  answer them, and Opalescence with Enchanted Evening turns any of them into a creature.
* EE's searches (r1 A, r2 A) build many sets: up to 66 games in one world in r2 A. EE adds several enchantments per
  line, and a Wave's fade count and tapped state are in the key. The Stompy games are cheap (~0.3 s), and 85% of them
  repeat an earlier game of their world. They are cheap, but not invisible. Stompy's Terastodon destroys an added
  noncreature (Elephant tokens appear for EE in r1 A), and StompyDuel / OpponentProfile read lock pieces by name.
  So in r2 A Stompy holds back Elvish Mystic, Worldly Tutor and Sol Ring in front of an added Wave.

So **on R13__EE__Stompy__01 the addition counterfactual is doing what it was built for, in both directions**. The
forecast side sees and answers the additions. No sound fold removes a game there.

## 2. The bound: THE BLIND FOLD (`MTG_DUEL_FC_ADD_BLIND`, DEFAULT ON, a sound identity fold)

When the forecast side provably cannot see an addition, the addition is dropped from the set. The line then reads the
game it would read without the addition. With nothing else in the set, that is the plain forecast, exactly the read
before Gap B. Code: `FcAddBlindPremise` / `FcAddInert` / `FcAddBlindCard` (`src/duel/DuelChannel.cpp`, the comment
"THE BLIND FOLD" in `DuelChannel.h`), the fold in `RemovalCounterfactual` (`src/duel/DuelLandForecast.cpp`), and the
premise computed in `FillForecast` (`src/duel/DuelRunner.cpp`) on the forecast side's frozen state and open list.
Every part fails closed.

**Forecast side (`ForecastRemovalAlt::add_blind`, fixed when the forecast is made). All of these must hold:**
* every card of its list (main and sideboard), and every nontoken permanent it controls, is on a reviewed list
  (`FcAddBlindCard`). A listed card cannot target, count, destroy, exile, bounce, tap, force a sacrifice of, copy or
  take control of an opponent's noncreature, nonland, non-planeswalker permanent;
* the frozen state holds no type-static source: `TypeStaticsOnBattlefield` is empty, no permanent carries an
  `m_ts_mask` / coated / animation / petrify mark, and no land definition has a type static or control-layer bits;
* nothing of ours is lent there (`duel_lent` empty), and every nonland permanent of ours there is a vanilla projection
  (`def_absent`: no live twin, no cross-side card).

**The reviewed list today:**
* Midrange Burn: Chain Lightning, Chandra's Incinerator, Chandra, Torch of Defiance, Fiery Islet, Fireblast,
  Grim Lavamancer, Light Up the Stage, Lightning Bolt, Magma Jet, Monastery Swiftspear, Mountain, Price of Progress
  (it counts nonbasic LANDS only), Rift Bolt, Searing Blaze, Skewer the Critics. Every damage target is a creature,
  player or planeswalker. Chandra's +1 exiles from her owner's library, and her -3 targets a creature.
* Merfolk Turns: Aether Vial, Cavern of Souls, Deeproot Pilgrimage, Emperor Mihail II, Island, Lightning Greaves (it
  equips its controller's creatures), Merfolk Sovereign, Rishadan Dockhand (it taps LANDS), Rogue's Passage, Seahunter,
  Silvergill Douser (it taps creatures), Sol Ring, Stonybrook Banneret, Svyelun of Sea and Sky, Three Tree City, Tidal
  Warrior (it makes a LAND an Island), Wanderwine Prophets.
* Every other small-set deck fails the premise:
  * EE: Force of Vigor, Oblivion Ring, Calming Verse, Opalescence.
  * Stompy: Terastodon.
  * Cyclone: Ulamog, Emrakul, Toxic Deluge.
  * Merfolk (`decks/Merfolk`): Sink into Stupor bounces a nonland permanent, and Phantasmal Image copies.
  * Any deck holding a card not on the list.
  * Adding a deck means reviewing each card and adding the names.

**The addition (`FcAddInert`, per read):**
* its card is `duel_add_inert`. That is a new `CardDefinition` bit, set at load by `DuelAddInertFromJson`: the
  template is `custom`, and every parameter key is on a reviewed list of 16 keys with no effect across the table
  (mana, land drops, draw-on-cast, cycling, equip, its own-enchantments shroud, an ETB exile of the OPPONENT's
  nonland that is not ours to see in the forecast). A card with any other key, or with another template, is not inert;
* it is not a cross-side card and has no live twin;
* its projection is `def_absent`, and is an artifact and / or enchantment with no creature, planeswalker, battle, land,
  instant or sorcery type. Neither the real permanent nor the projection is a token or a creature now;
* it carries none of the public state another side reads: fade, charge, loyalty and petrification counters,
  petrified, monstrous, a walker deterrent, a Tezzeret animation, an islandize or Aura link, a chosen player, a copy
  name;
* its name does not start with "Parallax Wave". That is the one prefix-name reader (`rfind("Parallax Wave", 0)`).

**The set:** when any eligible addition of the line keeps a definition in the forecast state (`!def_absent`: a
cross-side Opalescence or Enchanted Evening, whose type statics would animate the rest), nothing is dropped.

**Why that is an identity.** A projection reaches the forecast game through only five channels, enumerated in the
source:
1. the forecast side's own effects, through the projection's printed characteristics;
2. definition lookups by stripped name:
   * `ProjectionBaseDef` (DuelDefenderModel: the Wave fade, the Opal / Grove loop, Aether Vial, lords);
   * `FloorDefOf` (`etb_life_floor`);
   * `ProjectionPtMods`, `PetrifyPrintedDefOf`, `CopiableCardOf`, `SameNameKey`, `ProjectedLandAuraOnIllegalHost`,
     `AltisaurDefinition` and `DuelHydrateTakenProjection`;
   * the attack-exile count;
   * the deck providers (EE, MerfolkDuel, the Terastodon prune);
3. the projection's public fields (counters, petrify, and the like);
4. the one prefix-name reader;
5. type statics.

The premise closes 1 (no card of the side can name or count it, by review), 2 (every lookup needs a definition or a
listed card; `duel_add_inert` excludes every key those lookups test), 3 and 4 (`FcAddInert`), and 5 (no type static
there, and none it can cast). So every decision of the forecast game is the same with and without the addition.

**What is not identical, disclosed:**
* **The search's hash-keyed caches.** The projection is in the forecast side's state keys, so a transposition-table
  slot collision or eviction can differ. Replay `burn` shows exactly that, once: 1 of the 67 EE-search counterfactual games
  it covered matched the main forecast in every decision but spent 72,775 units on forecast turn 3 against 71,392.
  At an unlimited budget the cache returns exact values (ties aside), so this is search noise, not a line made
  unfindable. Under a finite budget it can, in principle, move a decision of the forecast game.
* **The H5 counter replay comes back.** A line with an addition reads no H5 counter replay (`csrc.ctr = nullptr`, as for a land
  counterfactual; the s9fix-cycgap record lists it as an approximation). A line whose only additions were folded
  reads `F.turns` with `F.ctr`, which is what the ideal read (the forecast with an invisible permanent added) holds. It
  differs from the un-folded read only for a line that returns a forecast spell (Remand, Memory Lapse) in the same
  turn. In the small set that is Cyclone (Remand) reading Burn's forecast; there the fold is a model improvement, not a
  byte identity.
* **A line that also removed one of the forecast side's noncreature starting permanents** (`ForecastAlt` covers it)
  read the removal SET game when the addition was there, not ForecastAlt's least-burning single. So when an addition is
  dropped and such a removal exists, the fold keeps reading the set game, now without the addition. It does not fall
  back to ForecastAlt.
* The instrumentation counters `dev_land_alt_used` / `dev_alt_used` drop.

**`=0`** replays every eligible addition: the identity check's control arm and a bisect handle. Heurarm slot
`DUEL_FC_ADD_BLIND` (tail of the enum and `kNames`).

## 3. The re-price: `MTG_DUEL_FC_ADD_CF_CHARGE` (DEFAULT OFF until its A/B and the USER's call)

No sound fold reaches the R13 EE-vs-Stompy cost, so the brief's fallback is built. A read whose set holds an addition
is charged to the decision budget exactly as FCOST R1 (`MTG_FCAST_CF_CHARGE`) charges every counterfactual read. The
charge is the game's units, once per decision (`ChargeForecastCf(id, units, add)`), with R1 itself off. It is inert at
an unlimited budget: `ChargeForecastCfTo` returns at a null decision budget before touching anything. Heurarm slot
`DUEL_FC_ADD_CF_CHARGE`.

* It does not stop the first read of an addition set from playing its game. It makes the search that caused the game
  pay for it, so a Stompy decision that has spent ~25 s of EE forecast games has less budget left to reach further
  addition sets. The saving therefore depends on the decision budget and is not predictable from one trace. It needs
  the A/B.
* **R1 (`MTG_FCAST_CF_CHARGE`, default OFF) already covers addition reads**, together with every other counterfactual
  read. ADD_CF_CHARGE is the narrower lever: only the reads the new flag created, so it can be A/B'd against the
  int13c cost without also re-pricing land and ForecastAlt reads.
* On integration with s9slow-cyc, its `MTG_FCAST_CPU_PRICE` multiplier (x16, applied inside `ChargeForecastCf`) applies
  to this charge as well, because the charge goes through the same function.

## 4. Expected saving

* **R13__EE__Stompy__01: about 0 from the blind fold.** Neither EE nor Stompy is blind, and the r2 B games are genuine
  answers. The re-price is the only built lever that reaches this game, and its size needs the A/B.
* **Pairings with a blind forecast side** (EE before Opalescence, Stompy, Cyclone and Merfolk reading Midrange Burn's
  forecasts; any deck reading Merfolk Turns'): every eligible inert addition folds. Replay `burn` (R13__EE__MBurn__01,
  int13f, rounds 1-2, 740 CPU-s in all):

  | half-turn | cpu_ms | cf games | cf wall | cf identical to main in decisions (units too) | first divergence |
  |---|---|---|---|---|---|
  | r1 A (EE -> Burn) | 181,556 | 12 | 13 s | 12 (11) | never 11, units-only on forecast turn 3: 1 |
  | r1 B (Burn -> EE) | 185,579 | 0 | 0 | - | - |
  | r2 A (EE -> Burn) | 168,189 | 55 | 47 s | 43 (43) | never 43, forecast turn 1: 12 |
  | r2 B (Burn -> EE) | 205,015 | 0 | 0 | - | - |

  * The 12 r2 A games that diverge change how many Swiftspears attack, or Burn's casts. They are consistent with sets
    that removed a Burn creature (`ForecastAlt` covers creatures when the forecast burns: `alt#25:lazy`) or added a
    Parallax Wave (a reader, never folded). The fold leaves all of these.
  * **Upper bound on the fold's saving here: the 55 games identical to main, ~30 s of wall, about 4% of the game's
    rounds-1-2 CPU (9% of EE's two half-turns).** It is an upper bound because the trace does not mark which games came
    from addition-only sets, and an identical game can also come from a Wave addition or a removal Burn ignored.
  * Burn's own searches build no addition games: Burn's only eligible card is Chandra, and it was not cast.
* For scale: in set9, Burn forecasts are cheap (~1 s a game), so the fold's CPU saving is small in absolute terms even
  where it fires on every game. Its value is (a) that it is free and sound, and (b) that it keeps those pairings at
  their pre-Gap-B cost as the small set widens to more blind decks.

## 5. Repros the combined build must run

1. **R13__EE__Stompy__01 rounds 1-2, CPU with the flags on against off.**
   `--seed`/`--game-index` from `build/scratch/duel/set9/manifest.json` (gi 9701),
   `MTG_DUEL_STOP_AFTER_ROUND=2`. Arms:
   * default (ADD_CF on, ADD_BLIND on);
   * `MTG_DUEL_FC_ADD_CF=0`;
   * `MTG_DUEL_FC_ADD_CF_CHARGE=1`;
   * optionally `MTG_FCAST_CF_CHARGE=1`.

   Expected: the default arm is the same as int13f (~2,100 CPU-s; the blind fold never fires here). The charge arm
   should come in below it. How far below, and at what play cost, is the A/B.
2. **S9__Cyclone__EE__01 keeps Gap B:** `--seed 10410022 --game-index 9821`,
   `MTG_DUEL_STOP_AFTER_ROUND=6 MTG_NCK_TRACE=1`, r6 A seq 70-71. The Cyclone-tapped-out candidate must lose its T7/T8
   credit in the worlds where EE holds Calming Verse / Force of Vigor, and `Mountain` (hold Remand) must win the vote,
   as with s9fix-cycgap alone. EE is not blind, so the fold never fires on that line; this checks that it does not.
3. **The identity check, R13__EE__MBurn__01** (seed 10300032, gi 9731), rounds 1-2, `MTG_DUEL_FC_TRACE=1`, with
   `MTG_DUEL_FC_ADD_BLIND=1` against `=0`. Expected:
   * fewer `[fc-trace] ... start` lines in EE's half-turns;
   * every remaining forecast game the same in decisions;
   * the same duel digest.

   If the digest differs, find the forecast game whose decisions differ first. If only units differ (the transposition-
   table residual, section 2), report it as that. If decisions differ, the review list or the channel enumeration has a
   hole: fix it before shipping.
4. Unit tests: `test/unit/test_addcf_bound.cpp` (6 cases: slots and defaults, the `duel_add_inert` bits, `FcAddInert`,
   the premise failing closed, the fold on a fixture with a counting maker including the control arm, the Wave / Opal
   / alt-removal cases, and the charge inert at a null budget). Registered in `CMakeLists.txt`.

## 6. Not built (design notes)

* **Prefix resume for later-round additions.** An addition entering at round 2 or 3 shares the first rounds with the
  set game without it. Resuming from that game's snapshot at the start of its round is an identity, and saves those
  rounds. It needs `MTG_DUEL_CTR_RESUME`'s FcSnap with a per-turn cache scope, which is itself a play change (default
  OFF today). The trace cannot separate games by entry round, so the share is unmeasured.
* **Canonicalising invisible projection fields** (tapped, temporary P/T) in the key is sound only under a forecast-side
  premise: no reader of tapped state, and no animator. EE fails it, because Enchanted Evening plus Opalescence animates
  an artifact, so it does not reach r2 B.
* **Deduplicating on the forecast's numbers** (sharing a game between keys whose outputs agreed elsewhere) is not
  sound, because a hit names the permanent's number.

## 7. USER questions (lossy options, none adopted)

The data, for all three: in EE's searches about half the addition games reproduce the main forecast and 85% repeat an
earlier game of their world, but they are cheap (Stompy forecasts, ~0.3 s). In Stompy's searches nearly every addition
game is a genuine EE answer, and they cost ~25 s each. That is where the money is.

* **(a) Read additions only where the forecast side holds an answer.** This is the s9fix-cycgap record's own narrowing:
  the side's open list or hand holds a card that can remove, bounce, tap or animate a noncreature permanent. It does NOT
  reach r2 B, because EE holds those answers. It only saves where the blind fold already does, or a little more (a
  hand without the answer in a deck that has one). Recommendation: no, the blind fold covers the sound part.
* **(b) Ignore additions from deeper own turns** (entry round >= 2, i.e. cast in a rollout turn, not at the root turn).
  This is lossy: a Cyclone cast next turn into a Calming Verse is exactly Gap B's shape one turn later. Its saving is
  unmeasured. It would need the trace extended with the entry round (a one-line change), then a held-out A/B on the
  Cyclone-EE and EE-Stompy pairings, then the USER's agreement.
* **(c) Cap the number of addition sets per world** (for example the first N distinct keys, then read the nearest
  key's game). This is lossy and order-dependent, so it is not recommended.

**Recommendation:** ship the blind fold (sound, ON). Then A/B `MTG_DUEL_FC_ADD_CF_CHARGE=1` (and R1 for comparison) on
the gate panel's EE-Stompy and Cyclone-EE pairings. It is the preferred shape (inert at unlimited budget), and it is
the only built lever that reaches the r2 B cost. Adopting it is the parent's / the USER's call after that A/B. Take
(b) up only if the charge does not bring EE-Stompy back near the int13c cost.

## 8. Flags

| flag | heurarm slot | default | kind |
|---|---|---|---|
| `MTG_DUEL_FC_ADD_BLIND` | `DUEL_FC_ADD_BLIND` | ON | sound identity fold; `=0` replays every addition |
| `MTG_DUEL_FC_ADD_CF_CHARGE` | `DUEL_FC_ADD_CF_CHARGE` | OFF | re-price, inert at unlimited budget; A/B + USER call |
| `MTG_DUEL_FC_ADD_CF` (existing) | `DUEL_FC_ADD_CF` | ON | the Gap B counterfactual itself |
| `MTG_FCAST_CF_CHARGE` (existing, R1) | — | OFF | charges every counterfactual read, additions included |
