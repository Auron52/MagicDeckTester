# Duel deck onboarding: a confidence bar, where each deck stands, and an order in small batches

Status: PLAN (2026-12-06). Read-only research; nothing was built or run. Parent session 9343bb0f.
Code basis: `wip/duel-wp11` at `4e826eb8f` (WP11 done: `DuelBase`, the 17 duel classes, the opponent profile). Every
file:line below is at that commit unless it names another branch. Abbreviations: `DP.h` / `DP.cpp` =
`src/ai/DecisionProviders.{h,cpp}`; `DPv.h` = `src/ai/DecisionProvider.h`; `TS.cpp` = `src/ai/TurnSolver.cpp`;
`SE.h` = `src/core/SpellEffects.h`; `DR.cpp` = `src/duel/DuelRunner.cpp`; `DC.cpp` / `DC.h` = `src/duel/DuelChannel.{cpp,h}`.

Inputs: `duel-audit-round2.md` (on `wip/duel-audit2`; rows R2-1..R2-65, general fixes G1-G10, work packages WP1-WP19),
`duel-provider.md` (A.3 inventory, B design), `duel-deferral-audit.md` (round 1), `duel-s1-results.md` (exp3, exp7),
`test/suite_cost.json`, `test/regression_cases.sh`, and five read-only per-deck surveys of the 50 decks outside the gauntlet
(Opus agents, 10 decks each, card claims checked against `cards.json`; their notes are summarised in section 3, not
copied).

**USER direction (verbatim, 2026-12-06):** *"We should add as many decks as we can to 1v1, but perhaps focus on only a few
at a time, so we increase our confidence in those decks."*

## 0. Summary

* **The bar (section 1)** has three levels: **D0 plays** (a registered duel class, runs, cost bounded), **D1 provisional**
  (no open HIGH/MED gap, every interactive card modelled or disclosed), **D2 confident** (every gap fixed or ruled, a
  reviewed duel sample, a stable measurement). Side A (Enchanted Evening) must itself be at the level claimed for any
  matchup, because every matchup reads EE's play.
* **The gauntlet (section 2):** no deck is at D1 today. Nearest: Breaching Dragonstorm (almost no rows), then the three
  burn decks (one legality fix plus the burn target axis), Giants and Dragons (mostly LOW or ruled rows). Furthest:
  Prevent Damage, Mill, Unpredictable Cyclone and Creature Giving (HIGH rows or missing cards).
  **Proposed first gauntlet batch: Burn, Giants, Anti-Lifegain** (three archetypes; their fixes are mostly already
  planned packages).
* **The other 50 (section 3):** 8 rated S, 24 M, 18 L. None has a duel class yet. The registry matches the exact
  goldfish class (`src/ai/duel/DuelProviders.cpp:166-173`), so a deck without one plays its goldfish provider, and a
  subclass deck (Lifegain Heliod Combo under Critter, Martyr under Equipment, Elves / Alchemist under Selesnya) does NOT
  inherit its parent's duel class.
* **Shared prerequisites (section 3.2):** twelve cross-deck items each unblock several decks; four of them (the removal
  gates, the burn axis, the lethal short-circuit's blocker term, empty duel classes for all decks) are cheap and should
  land before batch 1.
* **Order (section 4):** 17 batches of about 3. **Proposed first new batch: Midrange Burn, Jumbo Cactuar, Kithkin**
  (three S decks, three archetypes, all with keep table + value leaf).
* **Deck X vs deck Y** is supported by the engine as it stands (both sides are symmetric `Side`s); the experiment driver,
  the pairing source and the outcome metric are EE-specific and need work (section 4.3).

## 1. The confidence bar

### 1.1 Why a bar is needed

The 16-deck audit found 65 rows after two rounds, 42 of them over-stating EE (`duel-audit-round2.md` 2, counts). Most
were invisible in the win share: they were goldfish premises (a prune, an engine value gate, a face-only target, a card
half "inert vs the passive opponent") that only show up when someone reads the deck's code and cards against a real
opponent. A new deck added to 1v1 without that read carries the same class of defect. The bar says what must be read,
fixed, ruled and measured before a deck's duel numbers are trusted.

### 1.2 Levels

| level | meaning | what may be claimed |
|---|---|---|
| **D0 plays** | B1, B2, B9 below | the matchup runs; numbers are exploratory only |
| **D1 provisional** | D0 + B3, B4, B5 for every HIGH and MED gap, B6, B10 | numbers usable with the open LOW list beside them |
| **D2 confident** | D1 + B3-B5 for LOW gaps too (fixed, ruled, or disclosed with direction) + B7 + B8 | numbers reported without caveat beyond game-1-only |

A MATCHUP's level is the lower of its two sides. EE is side A of every gauntlet matchup, so EE's own rows are a
prerequisite of every matchup reaching D1 (section 2.1).

### 1.3 The items

**B1. A registered duel class.** `class <Deck>Duel final : public DuelBase<<Deck>Provider>` in `src/ai/duel/`, added to
the registry (`src/ai/duel/DuelProviders.cpp:89-110`). Without it the side plays its goldfish provider and prints
`[duel] provider X has no duel class` (`DuelProviders.cpp:199-200`). The lookup is by exact `typeid` (`:166-173`), so
each subclass provider needs its own entry. If the deck's goldfish answers to an opponent's profile matter (a lock or
combo piece), override `IsLockOrComboPiece` as 7 classes do (e.g. `src/ai/duel/AntiLifegainDuel.h:12`): it feeds the
OPPONENT's `relies_on_art_ench` bit (`OpponentProfile.h:17`).

**B2. Goldfish byte-identity kept.** The deck's goldfish smoke / regression / overnight rows are byte-identical after
its duel work, because duel classes only change duel play. Exception: a fix that is a RULES or legality fix (G1's target
legality, a "can't block" rule, ward) applies in every mode and goes through the normal play-change flow (A/B on the
decks that move, accept GT). Gate: smoke on Release (`MTG_PGO=0`) plus the goldfish/control identity job set
(`duel-audit-round2.md` 5, rules), and `scripts/duel_ident.py` for duel-side identity where no duel play should move.

**B3. Card fidelity against a real opponent.** Every card in the list with a use against the opponent is modelled for
that use, or the gap is written down. Concretely, for each card:
* no `goldfish_inert` param on a card that has a live target in the matchup (the gate is `SE.h:63093-63098`);
* no bracket note in its `oracle_text` saying the opponent-facing half is not modelled, unless that half is dead against
  every gauntlet opponent (say which);
* no choice made by the wrong player (the defender's sacrifices, the damaged player's payment: R2-7, R2-9 class);
* no "any target" collapsed to the face where a creature target exists (R2-40 / R2-41 class).
Card deferrals are USER-owned (CLAUDE.md): a card left unmodelled needs a USER-approved duel deferral, recorded with its
direction (pro- or anti-side-A).

**B4. Provider premises re-derived.** Every rule in the deck's goldfish provider, and in each parent class, whose comment
or logic assumes a passive opponent (no blockers, no creatures, no spells, no removal) is either shown valid in a duel
(a one-line note in the duel class saying why) or overridden in `<Deck>Duel`. The A.3 / R2-46..R2-65 rows are the
pattern. USER-owned rules (cast order, discard buckets, tutor lists, keep policy, a USER-ruled prune) keep their goldfish
form in the duel until the USER rules a duel version (`duel-provider.md` B.5 Q4/Q5); listing them is part of the bar,
deciding them is not the agent's.

**B5. Audit rows closed.** A round-2-style audit of the deck exists (both lists' cards, its provider, the engine paths
its cards reach). Every row is fixed, ruled by the USER, or (LOW only, for D1) open with its direction recorded. HIGH
and MED rows must be fixed or USER-ruled for D1.

**B6. The general fixes it depends on have landed.** For each row whose fix is a general mechanism (G1 legality, G3
defender choice, G6 statics in the other state, G7 cross-side triggers, G9 life events, G10 channel verbs, WP10 response
windows), that package is in. A deck whose interaction NEEDS a window that does not exist yet (a counterspell deck
before WP10d) stays at D0, however clean its provider.

**B7. A reviewed duel sample.** An Opus reviewer reads a stratified sample of the deck's duels (proposal: 20 per
matchup: 10 wins, 10 losses, both play and draw, the shortest and longest included) from `[duel]` logs and replays, in the
claude-play sweep style (`.claude/skills/claude-play.md`: card data from `cards.json` first), and every flag is verified
as a false positive or fixed. **USER ruling needed (Q1):** the sample size, and whether the USER's own hand-played
reference duels are part of D2 (the goldfish route has `references/`; the duel has `duel-references.md`).

**B8. A stable measurement.** A paired duel A/B of the deck's duel class against `"provider": "goldfish"` (the WP11
key, `duel-provider.md` B.3), 150 pairs (the exp7 shape: 100 set-1 + 50 `n` pairs), per-deck paired difference with se and
the sign test; and for every lossy item a `budget_ms: 0` completeness rerun of the changed duels. The deck's side-A win
share has se <= 4 pp (150 pairs gives about 4 pp at 50%).

**B9. Cost within a stated multiple.** Two parts:
* the deck is in the regression suite and passes the 3x-Hinata suite gate (`suite_gate.py --cost`; CLAUDE.md "A DECK
  MUST BE IN THE REGRESSION SUITE"); and
* mean duel CPU (mulligans excluded) <= **1.5x** (side A's solo game + the deck's solo game) at play settings, with no
  `SLOW-GAME` duel over 10x the mean. exp2 measured 0.43x-1.19x per deck (`duel-s1-results.md` 2), so 1.5x leaves room
  for the response windows still to come. **USER ruling needed (Q2):** the multiple.

**B10. Apparatus disclosed.** Keep table and value leaf present, or their absence written beside every number (the
keep-table asymmetry rule, `duel-s1-results.md` 0: "next to every anchor number"). Not required to exist: B.6 of
`duel-provider.md` shows duel keep tables are unaffordable, and goldfish ones are what every side uses.

### 1.4 What the bar deliberately does not require

* Sideboarding (game 1 only, as the whole duel model).
* A duel keep table or value leaf (B10 discloses instead).
* A target win share. The bar is about the model being true, not about the number; a fix that lowers side A's share is
  the model getting truer (`duel-audit-round2.md` 5).

## 2. The 16 gauntlet decks against the bar

### 2.1 Side A first: Enchanted Evening's own rows

Every matchup inherits these. EE is at D0 (duel class registered, empty: `src/ai/duel/EnchantedEveningDuel.h`).

| row / item | gap | dir | package |
|---|---|---|---|
| A.3 EE `TutorCandidates` (`DP.cpp:39687-39731`) | O-Ring never tutorable | anti-EE | WP14 / EE duel class (Q3 of duel-provider.md) |
| A.3 attack declaration (`MayDeclineAttack` false) | attacks with its only blockers | anti-EE | DuelBase B.2 item 1 |
| R2-2, R2-10 | Wave window: computed shroud; stale resources | pro-EE | WP2 (in flight) |
| R2-11 | sweep at the wrong time | anti-EE | WP9 (Q2) |
| R2-13 | no off-turn Wave / Grove / FoV answers | anti-EE | WP10b |
| R2-18, R2-19 | lock not applied in the opponent's state | anti-EE | WP5 |
| R2-47 | lock pieces valued as bodies by DefenderLeaf | anti-EE | WP14 |

So EE reaches D1 after WP2, WP5, WP9, WP14 and the DuelBase attack holds, and D2 after WP10b and a reviewed sample.

### 2.2 Per deck

Win share = EE's share in exp7 TS (b100 both sides, 150 pairs, `duel-s1-results.md` section 12); Mill from exp6b (it was
dropped from exp7). Cost = goldfish ms/game at the worst searched shape (`test/suite_cost.json`). "Open" lists the
round-2 rows that name the deck, HIGH and MED in bold. kt / vl = keep table / value leaf shipped.

| deck | EE % | cost ms | kt/vl | open rows (HIGH/MED bold) | packages to D1 | USER rulings pending | to D2 | verdict |
|---|---|---|---|---|---|---|---|---|
| Breaching Dragonstorm | 0.0 | 23 | y/y | R2-10 (Call Forth), R2-22 (Protege copy) | WP2 | none | S | nearest to D1; result already extreme (0%), so low information |
| Burn | 19.3 | 117 | y/y | **R2-1, R2-39, R2-40**, R2-51, R2-14 (burn after blocks) | WP1, WP12b, WP18 (axis on) | none | M | near; one legality fix + the axis |
| 1 Drop Burn | 4.7 | 507 | y/y | **R2-1, R2-40**, R2-9, R2-41 | WP1, WP18 | none | S-M | near |
| Modern RW Burn | 2.7 | 1130 | y/y | **R2-1, R2-39, R2-40**, R2-41; exalted attack rule (A.3) | WP1, WP12b, WP18 | none | M | near; sideboard not modelled |
| Giants | 70.0 | 147 | y/y | **R2-2**, R2-31, R2-40, R2-62 (ruled 5), R2-29 (Tectonic) | WP2, WP16, WP18 | Q6 (ruling 5 board vs deck) | M | near; mostly ruled |
| Dragons | 69.3 | 135 | y/y | R2-2, R2-6, **R2-40**, R2-14 (firebreathing), E7 (Glorybringer) | WP2, WP7, WP12b, WP18 | none | M | near |
| Stompy Surprise | 36.0 | 200 | y/y | R2-12, R2-32, R2-34 (ruled 6), R2-61, R2-63 (ruled 7); A.3 Natural Order pick | WP9, WP16, WP17, WP18 | Q1 (profile) | M | mostly ruled provider work |
| Anti-Lifegain | 24.0 | 223 | y/y | **R2-46 (HIGH)**, **R2-18** (Forest), R2-42; Swords Remedy gate (`TS.cpp:45320-45324`); exalted rule | WP5, WP18 | none | M | one HIGH row, provider-only fix |
| Spirits | 55.3 | 384 | y/y | **R2-1, R2-10, R2-14** (Vial), R2-12, R2-21, R2-49, R2-60; round 1: Drogskol hexproof, Wanderer counter | WP1, WP2, WP8, WP10c/d, WP18 | none | L | Vial + counter need WP10 |
| Merfolk | 55.3 | 194 | y/y | **R2-1, R2-14** (Vial), **R2-20**, R2-22, R2-29, R2-59; round 1: Hexcatcher counter | WP1, WP8, WP10c/d, WP18 | none | L | Vial + Seas + counter |
| Landfall Elementals | 42.0 | 1254 | y/y | **R2-1, R2-14, R2-45, R2-58**, R2-38, R2-49 | WP1, WP10c, WP12a/b, WP16 | Q1 (profile) | L | Vial-like Soulstoke, Fury |
| Critter Lifegain | 38.7 | 142 | y/y | **R2-37**, R2-4, R2-5, R2-23, R2-28, R2-33, R2-36, R2-64 | WP6, WP12a, WP18, WP19 | **Q3** (Unexpectedly Absent) | L | exp7 -7.0 pp vs old model not root-caused |
| Creature Giving | 67.3 | 482 | y/y | **R2-26, R2-43, R2-44, R2-54**, R2-55, R2-56 | WP6, WP12a, WP18 | **Q4** (gift rules) | L | gift economics |
| Prevent Damage | 62.0 | 2482 | y/y | **R2-25 (HIGH), R2-48, R2-50**, R2-27, R2-49 | WP6, WP7, WP15 | none (ruled 8, 9) | L | HIGH chain needs G9 |
| Unpredictable Cyclone | 79.3 | 3209 | y/y | **R2-7, R2-8, R2-15, R2-30**, R2-1, R2-3, R2-4, R2-57 | WP1, WP4, WP10d, WP13 | **Q5** | L | Toxic Deluge unimplemented; Remand window |
| Mill | 100 (exp6b) | 683 | y/n | A.3 `NeverCast` Counterspell / Drown / Push (HIGH, truth); R2-16, R2-24, R2-52, R2-53 | WP8, WP10d, WP18 | none | L | "matchup invalid" until counters exist |

### 2.3 Which gauntlet decks to bring to full confidence first

Ranked by (open HIGH/MED rows that are NOT behind WP10) and archetype spread:

1. **Burn** (burn race): three MED rows, all in packages already queued (WP1 legality, WP12b Blood pick, WP18 axis).
2. **Giants** (creature beatdown + Pyroclasm): one MED row (WP2, in flight), the rest ruled (5) or LOW.
3. **Anti-Lifegain** (the gauntlet's enchantment sweeper, the most direct threat to EE's lock): the one HIGH row is a
   provider-only fix (WP18), plus R2-18 (WP5) and the Swords Remedy gate (the same shape as R2-46, found in this survey:
   `TS.cpp:45320-45324` and the plan check `:18477-18496`).

**Recommended first batch: Burn, Giants, Anti-Lifegain.** It covers the three ways the gauntlet beats EE (burn reach,
creature pressure into the sweep, removal of the lock), and it needs no new response window. Breaching Dragonstorm is
nearly at D1 already; it can ride along as a fourth for almost nothing, but at 0% it tells us little. 1 Drop Burn and
Modern RW Burn follow Burn for free once WP1 / WP12b / the axis land (same fixes). Dragons and Stompy are the natural
batch 2. The WP10-bound decks (Spirits, Merfolk, Mill, Cyclone, Landfall Elementals) and the G9-bound Prevent Damage come
last, with their packages.

## 3. The 50 decks outside the gauntlet

### 3.1 Table

Every deck below is in the regression suite (`test/regression_cases.sh:20-107`) except **Blood Sun**. None has a duel
class. Cost = goldfish ms/game, worst searched shape (`test/suite_cost.json`; the yardstick Hinata is 29,847). kt/vl as
above. Effort: **S** = empty or near-empty duel class, no unimplemented opponent-facing card; **M** = a few provider
overrides and/or 1-3 card fixes; **L** = needs engine or channel work (response windows, cross-side statics, channel
verbs, defender choices) or a collapsed kill. Shared items X1-X12 are defined in 3.2.

| deck | provider (parent) | kt/vl | cost ms | interactive vs a real opponent | goldfish shortcuts wrong vs a real opponent | duel behaviour unimplemented | effort | vs EE |
|---|---|---|---|---|---|---|---|---|
| Accomplished Alchemist | AccomplishedAlchemist (Selesnya) `DP.h:4056` | y/y | 2307 | Stroke of Genius 4 (deck-out kill), Staff of Domination 4; lifegain | Stroke's opponent X = minimal lethal only (`DPv.h:2240-2257`) | **kill dead in duel:** no opponent library dealt for `draw_target_player` (`DC.cpp:96-107`), no Draw message (`DC.h:88`); Staff's tap not modelled | L (X8) | non-combat combo that ignores EE's board |
| Angels | Angels `DP.h:1085` | y/y | 192 | Swords 2, Unexpectedly Absent 3, Lightstall Inquisitor 4, Greaves 1; lifegain | Swords Remedy gate (`TS.cpp:45320-45324`); UA never cast (`DPv.h:2825-2834`) | Lightstall's hand exile; Serra loyalty (R2-33) | M (X2) | fliers EE's bodies cannot block; 5 answers to the lock, all pruned |
| Auras | Auras `DP.h:3062` | y/y | 153 | hexproof Bogle 4 / Scout 3; umbra armor; lifelink Auras | Aura host is one engine pick with a goldfish key (`SE.h:64098-64128`) | Alpha Authority hexproof grant; Rancor / Audacity / Gryff's Boon returns; Mask/Armor count under EE (R2-18) | M | Calming Verse wipes them; hexproof blanks O-Ring and Wave |
| Beasts | Beasts `DP.h:682` | **n/n** | **33683** | Migloz 2 (destroy art/ench), Contested Cliffs 2 (fight), Thragtusk / Gargaroth lifegain, Cavern | Migloz menace mode never offered (`DP.cpp:9831`) | Gargaroth "or blocks"; Krosan Warchief regenerate | M | Migloz breaks the lock; the most expensive suite deck (inside the 3x gate) |
| Blood Sun | BloodSun `DP.h:4496` | n/n | not in suite | Blood Sun 4 (EE's fetches off), Ulamog 1, Emrakul 2, Time Warp 2, Dimir Machinations 2 | Machinations never targets the opponent (`DP.cpp:75221-75224`) | Blood Sun static does not reach EE's state; Burgeoning dead (`DC.h:335-337`); Emrakul annihilator (R2-7) | L (X7, X9) | very interesting; blocked by B9 (not in suite) |
| Boars | Boars `DP.h:641` | y/y | 769 | Zhur-Taa Druid 3, Greaves 1 | exalted-aware attack rule (`DP.cpp:12599`) | Ilharg's exile half (Wave / O-Ring) | M (small) | ramp beatdown, no lock answers |
| Bruna | Bruna `DP.h:1143` | y/y | 777 | Boseiju 1, Mother of Runes 2, Greaves 3, Eldrazi Conscription 4, Wish: Detention Sphere / Linvala | Wish excludes Detention Sphere (`DP.cpp:37808`); board-lethal short-circuit (`DP.cpp:37705`); Aura host pick | Conscription annihilator; Boseiju channel; Mother of Runes `{}`; Detention Sphere `{}` | L | Aura voltron into Calming Verse; answers unmodelled |
| Colossus Hammer | ColossusHammer `DP.h:1208` | y/y | 256 | Path 2, Magnetic Theft 4, Sigarda's Aid 4, Forge Anew 1, Raubahn (ward) | Path never cast (`DP.cpp:67217`), opponent target refused (`:66914-66933`) | Aid flash, Forge Anew instant equip, ward, Dragonfire Blade hexproof | L (X5, X10) | one big threat: Wave / O-Ring / FoV blow it out |
| Creature Burn | CreatureBurn (RedElementals) `DP.h:4397` | y/y | 3173 | Bolt 4, Magma Jet 4, Fireblast 3, Blaze 2, pingers | axis off (`DPv.h:314`); Blaze first-creature pick (`AIEngine.cpp:11361`); Peaks plain fold (`DP.cpp:2743-2756`); Vulshok ping face (`SE.h:42405-42420`) | Browbeat's choice by the passive policy (`SE.h:17069`) | M (X3, X9) | burn race that can hit Opalescence bodies once the axis is on |
| Dragonstorm | Dragonstorm `DP.h:2163` | y/y | 157 | none targeted; Scourge pings | lethal projection counts Scourge as face (`DP.h:2306-2310`) | Scourge "any target" face-only | S | pure storm race; low information |
| Eldrazi Displacer Flicker | EldraziFlicker `DP.h:6064` | y/y | 1434 | Displacer 3 (blink any creature), Emiel 4, Living Wish 4 | blinks only untappers (`DP.cpp:62413-62418`, USER rule) | Infiltrator deck-out probably dead (sideboard not scanned, `DR.cpp:1136`; `DC.cpp:103-104`) | M | creature combo vs the end-step sweep; Displacer unused as tempo |
| Elves | Elves (Selesnya) `DP.h:3982` | **n/n** | 1499 | none real (Taunting Elf, Crossroads) | post-combat "only the top survives" (`DP.cpp:75642`); Genesis Wave put-all (`DP.h:4025`) | Crossroads haste does not reach EE | L | go-wide race into the sweep |
| Extra Turns | ExtraTurns `DP.h:861` | y/y | 3515 | 19 extra-turn spells, Emrakul 1, Ulamog 1, Howling Mine 4, Horn of Greed 3 | finisher rule has no blocker / Wave term (`DP.cpp:8266`) | Mine / Horn do not give EE draws (`DC.cpp:79-83`); Expropriate vote + control change (`SE.h:23563-23587`, `DC.cpp:353`); annihilator (R2-7) | L (X7, X8, X9) | extra turns work in the driver (`DR.cpp:1265-1273`); result hinges on the draw bias |
| Five Colour | FiveColour `DP.h:2472` | y/y | 9825 | Nicol Bolas 2, Unite the Coalition 2, Oko 1, Garth 1, Mana Cannons 3, Progenitus | attack-all when summed power lethal (`DP.cpp:24372-24382`); Bolas +3 first-in-order (`SE.h:19088-19096`); Garth Disenchant skipped (`TS.cpp:51205`) | Unite's art/ench mode dropped; Oko -5 / +1 opp; planeswalkers unattackable (R2-33) | L | goodstuff with real lock answers it cannot use |
| Fluctuator | Fluctuator `DP.h:3135` | y/y | 146 | Drannith Stinger 4 (kill), Forsake the Worldly 1 | Forsake ranked dead (`DP.cpp:35863`, `:36945`) | Forsake `goldfish_inert` (`SE.h:63095`) | S | unblockable ping race; one lock answer |
| Fungus | Fungus `DP.h:3565` | y/y | 255 | none | main-1 pinning "nothing blocks" (`DP.h:3700-3705`; no devour card in list) | Crossroads haste to EE; exiled Saprolings (R2-17) | S | token swarm; clean race baseline |
| Galadriel | Galadriel `DP.h:4243` | y/y | 177 | Crackle with Power 2 | none opponent-dependent | Crackle single-target, face only | S | ramp into Crackle; low interest |
| Gods | Gods `DP.h:4626` | y/y | 16565 | Stinkweed Imp 4, Keranos / Purphoros / Klothys / Mogis / Phenax / Pharika / Athreos, Replenish 4 | Keranos face only (`DP.cpp:27928-27936`); God target axes one pick (`:27949`, `:28160-28190`); Stinkweed Imp never cast, Gods not hard-cast through round 8 (`:28028-28033`) | Mogis sacrifice picked by Gods (`SE.h:32017-32023`) and Athreos pay-3 by a fixed policy (`SE.h:17816-17824`): defender choices; Klothys / Pharika graveyard and hand effects do not cross | M (X9) | indestructible Gods shrug off Verse and FoV; EE has no graveyard hate |
| Goblins | Goblins `DP.h:2318` | y/y | 1667 | Bolt 2, Siege-Gang 4, Twinshot 1, Pashalik 1, Chainwhirler 1, Stingscourger 1, Vial 2 | every "any target" trigger face (`SE.h:26774-26793`, `:16367-16374`, `:18264-18270`); axis off; lethal short-circuit (`DP.h:2351`, `TS.cpp:68531-68536`) | Stingscourger bounce `goldfish_inert` | L (X3, X10) | go-wide into the sweep |
| Hinata | Hinata `DP.h:1953` | y/y | **29847** (yardstick) | Remand 3, Memory Lapse 2, Distorting Wake 2, Icy Blast 1, Crackle 4, Soulfire 4, Hinata tax | `goldfish_inert` excludes Lapse / Wake / Blast (`SE.h:63093-63098`); Remand self-only (`SE.h:63083-63089`); Crackle hold (`DP.cpp:19663-19700`) | counters need WP10d; tax does not reach EE; Orchard gifts (R2-43) | L (X7, X10) | the counterspell matchup the USER named; most expensive deck |
| Hydras | Hydras `DP.h:4672` | y/**n** | 1528 | Steelbane 1 (art/ench), Voracious Hydra 4 (fight), Gargos 2 | Voracious fight never offered (`DP.cpp:57395-57410`) | ward (Neverwinter) unimplemented (`src/core/Card.h:135-141`); Gargos | M (X5) | Steelbane answers the lock |
| Jumbo Cactuar | JumboCactuar `DP.h:2950` | y/y | 297 | Greaves 1, Nylea 1; trample kill | GSZ / Tooth and Nail narrowing (`DP.cpp:30494-30534`, `:30825`), goldfish-speed premised, low duel risk | none (R2-2 for Greaves) | S | single-threat trample combo: clean test of EE's answer timing |
| Kithkin | Kithkin `DP.h:891` | y/y | 126 | Unexpectedly Absent 2, Knight of Meadowgrain 4, Vial 4 | UA never cast (`DPv.h:2830`); UA target largest-power pick (`TS.cpp:81392-81399`) | none | S (X2) | go-wide with two lock answers |
| Kitty Equipment | Equipment `DP.h:2672` | y/y | 750 | Deconstruction Hammer 1, Skateboard 1, Sigarda's Aid 1, Shadowspear 2 | consolidation onto one host (`DPv.h:3427-3437`); lethal short-circuit (`DP.h:2845`) | Deconstruction Hammer `goldfish_inert`; Skateboard tap unread; Aid flash | L | voltron into Wave / FoV |
| Knights | Knights (Vial) `DP.h:1533` | y/y | 160 | Haytham Kenway 3, Marshal of Zhalfir 4, Bodyguard 4, Exemplar 4, Vial 4 | none in provider | Haytham ETB exile, Marshal tap, Bodyguard `{}` | M | lord swarm; indestructible useless vs exile |
| Landfall | Landfall `DP.h:4938` | y/y | 1352 | Terastodon 1, Omnath 1 | Omnath face (card note) | Terastodon hits only OWN permanents (`etb_destroy_own_noncreature_max`) | M | Terastodon would break the lock |
| Lifegain Heliod Combo | LifegainHeliodCombo (Critter) `DP.h:3836` | y/y | 111 | Walking Ballista 2, UA 2, Ajani 3, Heliod 4, Ranger-Captain 2 | Ballista never pings creatures (`DP.cpp:68774-68781`); Ajani 0 (R2-36, `TS.cpp:51479`); UA never cast | Heliod + Ballista loop has no response window; Wardens don't see EE entries (R2-28) | L (X2, X10) | combo; Ajani 0 wipes EE's army |
| Martyr Lifegain | MartyrLifegain (Equipment) `DP.h:2886` | y/**n** | 1415 | Swords 1, UA 4, Curious Farm Animals 1, Jitte 1, Ranger-Captain 4, Mother of Runes 1 | removal never cast (`DP.h:2679-2680`); Farm refused at 30+ life (`DP.cpp:66900-66901`); tutor list (`:66644`); Jitte -1/-1 off (`DPv.h:2906-2915`) | Mother of Runes `{}`; Ranger-Captain stax inert | L | best anti-lock suite of the 50, all pruned |
| Maze's End | MazesEnd `DP.h:5485` | **n/n** | 4977 | Gates Ablaze 3, Archdruid's Charm 1 | Ablaze `NeverCast` (`DP.cpp:72364-72369`); Charm mode 3 gated on `ctrlperm` (`DP.cpp:72372`, inert in a duel) | Burgeoning never triggers (`DC.cpp:1122`); Talon Gates phasing | L (X7) | alt-win; EE cannot touch its lands |
| Melira Pod | MeliraPod `DP.h:5032` | y/y | 2633 | Chupacabra 1, Redcap 2, Rec Sage 1, Severance Priest 1, Finks 4, Chord 3 | Pod / Chord whitelist excludes answers (`DP.cpp:65476-65500`, `:65311`) | Rec Sage `{}`; Severance Priest; Redcap face; loop has no response (`TS.cpp:68439-68470`) | L | persist combo vs the sweep |
| Merfolk Turns | MerfolkTurns `DP.h:5253` | y/**n** | 1138 | Wanderwine Prophets 4, Douser 3, Dockhand 4, Tidal Warrior 4, Greaves 1 | `MTG_MERFOLK_CONTROL_ABILITY_PRUNE` self-targets only (`DP.cpp:1197-1310`); Seahunter pick (`:1150-1162`) | Svyelun ward; Dockhand upkeep tap needs an off-turn window | M | combat extra-turn loop into EE's blockers |
| Midrange Burn | MidrangeBurn `DP.h:1869` | y/y | 1416 | Bolt 4, Chain 4, Rift 4, Skewer 4, Blaze 4, Magma Jet 2, Chandra 3 | none: axis already on (`DP.h:1876`); passive prune safe (`SE.h:20541-20553`) | Chain Lightning copy (R2-9, dead vs EE) | S | the "burn that can aim at creatures" control case |
| Minotaur | Minotaur `DP.h:5094` | y/y | 328 | Boros Reckoner 2, Fanatic 3, Neheb 3, Vial 2 | none in provider | Neheb's opponent discard; Gnarled Scarhide can't-block; Slaughter-Priest | M (X4) | hasty first-strike aggro |
| Mirrorwing Dragon | Mirrorwing `DP.h:2561` | y/y | 313 | own-creature tricks only | lethal short-circuit (`DP.h:2603`); Gold Rush gate no blockers (`DP.h:2568-2575`) | no after-blocks trick window | M (X11) | pump swarm into the sweep |
| Morph | Morph `DP.h:545` | y/y | 718 | Berserk 4, Might of Old Krosa 4, Vines 2, Battle Rage 3, Spellskite 1 | largest-attacker trick target (USER, `DP.cpp:12678-12760`) | Vines / Spellskite unmodelled; tricks only in main | L (X10) | stacked pumps vs single-target exile |
| NivMizzetCombo | NivMizzetCombo `DP.h:4182` | y/y | 1753 | Remand 4, Niv 4 + Parun 2, Curiosity loop | Remand classed as draw (`DP.cpp:67683`) | Remand self-only; Niv pings face; Parun trigger not cross-side; loop resolves with no response | L (X10) | 4 Remand vs a sorcery-speed lock |
| Pirates | Pirates `DP.h:5969` | y/y | 244 | Kitesail Larcenist 2, Siren Stormtamer 2, Bolt 1, Vial 4 | Bolt face-only | Kitesail opponent side + revert (USER-approved deferral, "revisit if bounce"); Stormtamer counter | M | Kitesail answers an animated lock piece |
| Red Elementals | RedElementals `DP.h:4355` | y/y | 163 | Bolt 4, Legion Leadership 4 | axis off; trick fold (`DP.cpp:3012-3022`) | Legion Leadership first strike | M (small, X3) | end-step-sacrifice haste; poor targets for EE |
| Sea Creatures | SeaCreatures `DP.h:793` | y/y | 1230 | Leviathan 4, Whelming Wave 2, Hullbreaker 2, Brinelin 2, Kiora 2, Lorthos 1 | Whelming Wave never cast (`DP.cpp:222`); bounce declined (`:240`); main-1 Kraken only (`:422-500`); Kiora steal (`:483`), all USER-ruled | Lorthos; Kiora II rider; control change (`DC.cpp:353`); ward; Hullbreaker flash | L (X5, X8, X10) | mass bounce vs an Opalescence board |
| Selesnya Lifegain | SelesnyaLifegain `DP.h:3925` | y/y | 343 | none (Craterhoof 1) | Genesis Wave put-all (R2-34 class) | none | M (small) | wide race into the sweep |
| Shadowborn Apostle | Shadowborn `DP.h:5586` | y/(disabled) | 1075 | Reaper 1, Sire of Insanity 1, Overlord 1 | Demon list excludes Reaper / Sire (`DP.h:5691-5699`, USER table); lethal short-circuits (`DP.cpp:70725-70726`) | Reaper "each end step" own only (`SE.h:60987`); Sire's discard cannot cross | M | swarm vs the Wave |
| Slivers | Slivers (Vial) `DP.h:1513` | y/y | 111 | Crystalline Sliver 3, Hibernation Sliver 1, Leeching 2, Vial 4 | none in provider | Crystalline shroud `{}`; Hibernation `{}` (needs a response) | M | shroud blanks Wave / O-Ring |
| Snow | Snow `DP.h:3284` | y/y | 3905 | Skred 4, Abominable Treefolk 4, Ice-Fang Coatl 4 | Skred never cast (`DP.h:3374-3375`, USER 2026-10-03); Coldsteel colour rule (`:3363-3369`) | Treefolk rider; Rimescale ability; Coatl flash; Marit Lage exile (R2-17) | M | removal-carrying midrange |
| Soldiers | Soldiers (Vial) `DP.h:1632` | y/y | 154 | Thalia 2, Esper Sentinel 4, Cathar Commando 1, Brutal Cathar 1, Kudro 2, Ranger-Captain 1, Vial 4 | none in provider | Commando destroy; Kudro; Sentinel cross-side trigger; Thalia tax in EE's state; ward | L (X7) | the most anti-EE list: Thalia taxes the lock |
| Stuffy Doll | StuffyDoll `DP.h:4437` | **n/n** | 4092 | Blasphemous Act 4, Chain Reaction 4, reflectors, Loran's Escape 3, en-Kors | reflection never at an opposing creature (`DP.cpp:3079-3080`, `:3108-3110`); en-Kor only on own sweeper (`:3138-3143`); main-1 lethal "nothing blocks" (`~:3700-3707`) | reflection on EE's turn probably never fires (ability-less projections); Escape needs a window | M (L for full) | symmetric sweepers vs an Opalescence board |
| Treasure Hunt | TreasureHunt `DP.h:1405` | y/y | 252 | Land's Edge 2 | Edge fires only when lethal / overflow (`SE.h:373-399`) | Edge never fires in response | S | near-goldfish burn combo |
| Vampires | Vampires (Vial) `DP.h:1691` | y/y | 2310 | Captivating Vampire 2 (steal), Dire Moon 3, Bloodghast 2, Vial 4 | `MTG_VAMP_NO_STEAL` never steals (`DP.cpp:25980-25983`, USER rule) | Bloodghast can't-block not enforced (X4); steal needs control change (X8) | M | the steal can take a lock piece |
| White Knights | WhiteKnights (Knights) `DP.h:1597` | y/y | 56 | Swords 1, UA 1, Basri 1, Bodyguard 4, Vial 1 | Swords Remedy gate; UA never cast; UA target pick (`TS.cpp:81392-81399`) | Bodyguard, Basri cycling grant | M (X2) | UA tucks Opalescence / Wave |
| Worldfire | Worldfire `DP.h:5392` | y/y | 10302 | Worldfire 4, Rift Bolt 4, Memory Lapse 2, Halberdier 4 | Rift Bolt held for the combo (`DP.cpp:39819-39860`); tutors combo-only (`:39331`) | Lapse `goldfish_inert`; Worldfire's hand/graveyard exile never reaches EE (no message kind, `DC.h:88-89`) | M (X8) | answers the whole lock |
| Zombies | Zombies `DP.h:472` | **n/n** | 4539 | Fleshbag 1, Gray Merchant 2, Culling 1 | Fleshbag sacrifice chosen by the caster (`SE.h:22086-22098`) | Lord of the Accursed menace; Gravecrawler can't-block | M (X4, X9) | recursive aggro that survives sweeps |
| (EE itself) | EnchantedEvening `DP.h:5297` | n/n | goldfish-disabled (`decks/Enchanted Evening/Enchanted Evening.modes.json`) | see 2.1 | see 2.1 | see 2.1 | - | side A |

Effort totals: **S 8** (Dragonstorm, Fluctuator, Fungus, Galadriel, Jumbo Cactuar, Kithkin, Midrange Burn, Treasure Hunt;
Boars, Red Elementals and Selesnya Lifegain are "small M" bordering S), **M 24**, **L 18**.

**Cost outliers.** Blood Sun fails B9 before any duel work (not in the suite). Beasts (33,683 ms/game) is the most
expensive deck in the suite, above the yardstick Hinata (29,847) though inside the 3x gate; Gods (16,565), Worldfire
(10,302) and Five Colour (9,825) follow. A duel's CPU is roughly the sum of the two sides' solo games (B9), so these
matchups cost 5-30x a typical one and should be priced on a small probe before they are pooled.

**Stale card notes found (information, not gaps):** several "trample / evasion inert" notes are stale (`Blocking.cpp:114-117`
reads Trample and `temp_evasion`); Vampire of the Dire Moon's "deathtouch has no reader" is stale (`Blocking.cpp:303`,
`:384`); Galerider Sliver's flying note is stale. They belong in a WP19c-style notes pass.

### 3.2 Cross-deck items (one fix, several decks)

| id | item | decks it unblocks | where | cost / shape |
|---|---|---|---|---|
| X1 | Empty duel classes + registry entries for all 50 remaining providers (incl. the subclasses: exact-`typeid` registry, `DuelProviders.cpp:166-173`) | all | `src/ai/duel/` | mechanical, the WP11 shape; duel identity check like WP11's |
| X2 | Removal gates: `OffersTuckRemovalCast` default false (`DPv.h:2825-2834`); Swords gated on a Remedy (`TS.cpp:45320-45324`, `:18477-18496`); EquipmentProvider removal never-cast (`DP.h:2679-2680`); Colossus Path | Angels, Kithkin, White Knights, Martyr, LHC, Colossus; gauntlet AL, CL | DuelBase hook override + one engine gate -> provider hook (G2 shape) | small; Q3 of round 2 covers UA |
| X3 | "Any target" damage pinned to the face: the burn axis (`DPv.h:314`) and the ETB / dies / sac-outlet / tap-ping triggers with no creature path | Goblins, Pirates, Creature Burn, Red Elementals, Dragonstorm, Niv, Melira, Landfall (Omnath), Galadriel, Hinata, Five Colour; gauntlet BRN/1DB/MRW/DRG/GNT | WP12b extended | M |
| X4 | "Can't block" is not a param at all (no `cant_block` in `CardDatabase.h`; `CanBlock` `Blocking.cpp:203` never asks) | Zombies (Gravecrawler), Vampires (Bloodghast), Minotaur (Scarhide) | engine rules fix; goldfish never blocks, so expected goldfish-identical | S |
| X5 | Ward has no engine code (`src/core/Card.h:135-141`) | Hydras, Sea Creatures, Colossus, Soldiers, Merfolk Turns | engine (a tax on targeting) | M |
| X6 | Static self-protection modelled as inert (shroud / hexproof grants: Crystalline Sliver, Alpha Authority, Dragonfire Blade) | Slivers, Auras, Colossus, Kitty | card impls over G1's legality helper | S each |
| X7 | Statics / triggers that must act in the OTHER side's state (G6 / G7): Thalia, Esper Sentinel, Blood Sun, Howling Mine, Horn of Greed, Burgeoning, Crossroads, Parun, Hinata's tax, Stuffy reflection | Soldiers, Blood Sun, Extra Turns, Maze's End, Elves, Fungus, Niv, Hinata, Stuffy | WP5 / WP6 generalised | L |
| X8 | Channel verbs: control change (`DC.cpp:353`), hand / graveyard (no message kind, `DC.h:88-89`), opponent library + draw | Sea Creatures, Extra Turns, Vampires, Five Colour, Worldfire, Shadowborn (Sire), Angels (Lightstall), Alchemist, EDF | WP8 / G10 extended | L |
| X9 | Defender's choices (G3): Fleshbag, Mogis, Athreos, Browbeat, annihilator (Emrakul, Conscription) | Zombies, Gods, Creature Burn, Extra Turns, Blood Sun, Bruna | WP4 | M (after WP4) |
| X10 | Response windows (WP10): counters (Remand, Memory Lapse, Stormtamer, Hullbreaker), Vial on the other turn, tricks after blocks, protection in response | Niv, Hinata, Worldfire, Pirates, Sea Creatures, Morph, LHC, Colossus, every Vial deck | WP10a-d | L |
| X11 | Board-lethal short-circuit without a blocker term (`DPv.h:3107-3113`, the R2-61 class) | Goblins, Bruna, Kitty, Martyr, Mirrorwing, Shadowborn; Five Colour's and Stuffy's attack / sweep rules | DuelBase: `UseLethalShortCircuit` false in a duel, or a blocker term | S |
| X12 | Attack holds (`MayDeclineAttack`) | all | DuelBase (duel-provider.md B.2 item 1) | already planned |

X1, X2, X4 and X11 are small and deck-independent; landing them before batch 1 turns several M decks into S.

## 4. Proposed order

### 4.1 Rules used to order

1. **Side A's prerequisites first** (section 2.1), in the order of `duel-audit-round2.md` 5. No new deck reaches D1 before
   EE does.
2. **Low effort first,** so confidence grows quickly and the bar itself is exercised on easy cases.
3. **Archetype variety in every batch**, judged by what the deck does against EE: (a) pure race into the sweep, (b) burn
   reach, (c) an answer to the lock (enchantment removal, tuck, bounce, Worldfire), (d) a combo that ignores the board,
   (e) protection that blanks EE's targeted answers.
4. **Apparatus present** (keep table + value leaf, B10): decks without them go later.
5. **Recency of USER work** breaks ties: their rulings are fresh, and the USER can judge their duel play. Last commit
   touching `decks/<Deck>/` on this branch, newest first: Zombies 11-27, Worldfire and Elves 11-26, Creature Burn and
   1 Drop Burn 11-25, Hinata and Beasts 11-23, Blood Sun 11-22, Red Elementals, Boars, Sea Creatures and Merfolk Turns
   11-20, Maze's End and Stuffy Doll 11-18 (`git log -1 -- decks/<Deck>`).
6. **Shared engine items gate the L decks:** each L deck sits in the batch after the X-item it needs.

### 4.2 Batches (about 3 decks each)

| batch | decks | archetypes vs EE | needs first | why now |
|---|---|---|---|---|
| G1 (gauntlet) | Burn, Giants, Anti-Lifegain (+ Breaching as a free fourth) | (b), (a), (c) | WP1, WP2, WP5, WP12b, WP18 | section 2.3 |
| N1 | **Midrange Burn, Jumbo Cactuar, Kithkin** | (b) with a creature axis, (d) single threat, (a)+(c) two UA | X1, X2 | three S decks with kt+vl; Midrange Burn is the control case for the burn axis |
| N2 | Fluctuator, Fungus, Treasure Hunt | (b) unblockable pings + one answer, (a), (d) | X1 | S; Fluctuator is a one-card fix (Forsake) |
| N3 | Red Elementals, Creature Burn, Galadriel | (b), (b), (d) | X3, X9 (Browbeat) | recent USER work; share X3 |
| N4 | White Knights, Angels, Boars | (c), (c) fliers, (a) | X2 | lock answers pruned today; Boars recent |
| N5 | Knights, Minotaur, Selesnya Lifegain | (a) lords, (a) haste, (a) wide | X4, X11 | M, mostly card fixes |
| N6 | Zombies, Vampires, Slivers | (a) recursive, (c) steal, (e) shroud | X4, X6, X9 | Zombies most recent USER work (no kt/vl: disclosed); Vampires' steal is a USER rule (Q6) |
| N7 | Hydras, Landfall, Snow | (c) Steelbane, (c) Terastodon, (c) Skred | X5; Terastodon's opponent mode | removal-carrying midrange; Snow's Skred rule is USER-owned (Q6) |
| N8 | Auras, Gods, Mirrorwing Dragon | (e) hexproof, (e) indestructible enchantments, (a) | X6, X9, X11 | enchantment-heavy opponents meet Calming Verse |
| N9 | Merfolk Turns, Eldrazi Displacer Flicker, Shadowborn Apostle | (d) combat turns, (d) blink combo, (a) | X1; USER rules (Q6) | M with USER-owned prunes |
| N10 | Pirates, Worldfire, Stuffy Doll | (c) Kitesail, (c) Worldfire, (c) symmetric sweepers | X8 (hand/graveyard), X10 for Stormtamer later | answer-heavy; Stuffy has no kt/vl |
| N11 | Dragonstorm, Elves, Sea Creatures | (d) storm, (a), (c) mass bounce | X7 (Crossroads), X8 (control change) | Sea Creatures recent USER work, its rulings are USER-owned (Q6) |
| N12 | Martyr Lifegain, Kitty Equipment, Colossus Hammer | (c), (a) voltron, (a) voltron | X2, X5, X6, X11 | equipment family together (one parent provider) |
| N13 | Bruna, Lifegain Heliod Combo, Morph | (a) voltron, (d) combo, (e) tricks | X9, X10 | need response windows |
| N14 | Soldiers, Maze's End, Extra Turns | (c) tax, (d) alt-win, (d) turns | X7, X8, X9 | cross-side statics |
| N15 | NivMizzetCombo, Hinata, Melira Pod | counters, counters, (d) persist | X10 (WP10d) | the counterspell matchups; Hinata is the costliest |
| N16 | Five Colour, Accomplished Alchemist | (c) goodstuff, (d) deck-out | X3, X8 (library + draw), planeswalker combat (R2-33) | most collapsed modes |
| N17 | Beasts, Blood Sun | (c), (c) | Blood Sun into the suite; a cost probe for Beasts (no kt/vl either) | Blood Sun blocked on B9; Beasts is the costliest deck |

The gauntlet's own remaining decks run in parallel batches on the same engine packages: G2 = 1 Drop Burn, Modern RW Burn,
Dragons (after G1's fixes); G3 = Stompy, Critter Lifegain, Creature Giving (WP12a, WP16, WP17, Q3/Q4); G4 = Spirits,
Merfolk, Landfall Elementals (WP10c); G5 = Prevent Damage, Unpredictable Cyclone, Mill (WP7, WP13, WP15, WP10d).

**Cost of adding a deck to the standing gauntlet:** 150 pairs at about 35-59 s CPU per duel excluding mulligans
(`duel-provider.md` B.4 / B.6: 34.8 s at b20, 58.8 s at b100) is roughly 1.5-2.5 core-hours per deck per arm for a
typical deck, so a batch's A/B (2 arms x 3 decks) is a short pooled run on a full box. The cost outliers in 3.1 are the
exception.

### 4.3 Deck X vs deck Y (a non-EE side A)

**The engine supports it now.**
* The two sides are symmetric `Side`s: each half-turn picks `X` and the other is `Y` (`DR.cpp:1275`,
  `Side& Y = (xp == &A) ? B : A`).
* The manifest takes any deck as side A (the job's own `deck`/`profile`/`depth`/`budget_ms`/`seed`) and any deck as side
  B (the `"duel"` block, `src/runner/BatchRunner.cpp:225-226`, `:1160-1180`). Per-side keys use the `a_` / `b_` pattern,
  including `provider`.
* The opponent profile is derived for both sides (`DuelProviders.cpp:184-192`).
* The response windows key on card names, not on side A: the Wave window on whichever side holds a Parallax Wave
  (`DR.cpp:296-322`), FoV on a cycle.
* A non-EE pairing has already run: the RSS probe `duelleak` played Merfolk vs Goblins d3 (`duel-s1-results.md:295`).

**What needs work:**
1. **The experiment driver is EE-pinned.** `scripts/duel_compare.py` fixes `EE_DECK` (line 53) and draws its pairs from the
   control-mode cache of EE's 200 games (`CM` line 50; `ee-v2-d-results.json`, lines 83-86). An X-vs-Y driver needs plain
   paired seeds (both `seed`+`game_index` per side, with play/draw swapped), and no control-mode prediction column.
2. **The outcome metric.** Today a pair is an EE race WIN by round H = 12 (`duel_compare.py`, docstring). For X vs Y the
   natural metric is a symmetric win share by `max_turns` with draws counted half, both play/draw orders per seed.
3. **Confidence compounds.** A matchup is at the lower of its sides' levels (1.2). Two D2 decks give a D2 matchup;
   until then X vs Y numbers are exploratory.
4. **Windows only for EE's cards.** Today the only off-turn interaction is the Wave and Force of Vigor. Between two
   non-EE decks the duel is pure sorcery speed until WP10 generalises the windows.
5. **Cost.** Two expensive decks (Hinata, Worldfire, Five Colour) at play settings make the most expensive matchups;
   price them before pooling a round-robin.

So X vs Y is in scope of the current engine for exploratory use; a driver (items 1-2) is about a day's work, and trusted
X-vs-Y numbers follow the per-deck bar.

## 5. Questions for the USER (each with the default work proceeds on)

**Q1. The reviewed-sample part of the bar (B7).** How many duels per matchup must a reviewer read for D2, and do your own
hand-played reference duels count toward it (or are they required)? **Default:** 20 duels per matchup (10 wins, 10
losses, both play/draw) read by an Opus reviewer in the claude-play style, every flag verified; reference duels welcome
but not required.

**Q2. The cost multiple (B9).** Mean duel CPU (mulligans excluded) at most what multiple of (side A solo + side B solo)?
**Default: 1.5x**, with no duel over 10x the mean. Measured today: 0.43x-1.19x (exp2).

**Q3. Gauntlet growth.** Does "adding a deck to 1v1" mean adding it to EE's standing gauntlet (side B vs EE), with X vs Y
(section 4.3) as a later stage? **Default: yes**, EE's gauntlet first; a round-robin only after the X-vs-Y driver lands
and both sides of a pair are at D1.

**Q4. The first gauntlet batch to bring to D2.** **Default: Burn, Giants, Anti-Lifegain** (plus Breaching as a free
fourth).

**Q5. The first new batch.** **Default: Midrange Burn, Jumbo Cactuar, Kithkin**, after X1 (empty duel classes for all
decks) and X2 (the removal gates).

**Q6. Your goldfish rules that would need a duel version** (each is yours; each keeps its goldfish form in the duel until
you rule): Vampires `MTG_VAMP_NO_STEAL` (`DP.cpp:25980-25983`); Snow's Skred never-cast (`DP.h:3374-3375`); Sea Creatures'
Whelming Wave never-cast, bounce declines, Kraken-only main 1 and Kiora steal filter (`DP.cpp:222`, `:240`, `:422-500`,
`:483`); Shadowborn's Demon list (`DP.h:5691-5699`); Colossus Hammer's Path exclusion (`DP.cpp:67217`); EDF's
untapper-only blinks (`DP.cpp:62413-62418`); Morph's largest-attacker trick target (`DP.cpp:12678-12760`); Creature Burn's
Peaks plain fold (`DP.cpp:2743-2756`); Merfolk Turns' control-ability prune (`DP.cpp:1197-1310`); Bruna's Wish list
excluding Detention Sphere (`DP.cpp:37808`); Pirates' Kitesail deferral ("revisit if bounce"). **Default for each, in the
duel class only:** offer the excluded option whenever the opponent has a legal target for it (a widening; the goldfish
rule stays). Asked as each deck's batch comes up, with its numbers.

**Q7. Decks without a keep table or value leaf** (Beasts, Elves, Maze's End, Stuffy Doll, Zombies, Blood Sun; no value
leaf: Hydras, Martyr Lifegain, Merfolk Turns, Mill; Shadowborn's is DISABLED). Onboard them with the asymmetry disclosed
(B10), or wait for their artifacts? **Default: onboard, disclosed**, ordered after the decks that have both.

**Q8. Blood Sun and the expensive decks.** Blood Sun is not in the regression suite. Beasts (33,683 ms/game), Hinata
(29,847), Gods (16,565), Worldfire and Five Colour make the costliest duels. **Default:** Blood Sun waits until it is in
the suite (B9); the expensive decks are onboarded in their batches after a small cost probe, and Beasts stays in the last
batch with Blood Sun.

**Information (not questions).**
* origin's shared branch now has five decks not on `wip/duel-wp11` (Black Drain, Clerics, Storage Lands, Treefolk,
  Walls). They need the same survey before they enter section 3; the table here covers the 67 on this branch.
* None of the per-deck effort ratings has been measured; they come from reading code and cards. The first batch will
  calibrate them.

## USER answers 2026-12-06 ~12:10 UTC (VERBATIM, then the reading)
* A6 (duel cast orders): "Cast order is probably okay, though with counterspells we'll have to give it a double-check. It is trickier there just because sometimes you want to bait the counterspell. But casting cheaper stuff is somewhat reasonable in most of those cases and our orders tend to lean that way, so it might mostly be okay. The only exception perhaps would be crucial cards going early when they can wait a bit." -> goldfish orders kept; when a counterspell opponent is onboarded, review each deck's order vs counters (bait first; crucial cards not early when they can wait).
* Onboarding Q1: "Sure 20 per matchup sounds good." -> 20 reviewed duels per matchup for D2.
* Onboarding Q2: "It can be more than that I think. I can't see a way to get something at all accurate in near the same time as goldfish games. 10x the cost is acceptable. Beyond that we'll have to make a call and in some cases look for prunes we can make." -> duel cost bar = 10x the two decks' goldfish game cost; above that, a USER call / look for prunes.
* Onboarding Q3: "Sure, yes. Versus Enchanted Evening first and then later I would like to go through each deck in our set. I would like to add more, but I imagine our current set will already take a ton of work." -> onboarding = vs EE first; later every deck vs every deck in our set.
* Onboarding Q4: "That's fine." -> first gauntlet focus Burn, Giants, Anti-Lifegain (+ Breaching).
* Onboarding Q5: "Okay, sure." -> first new batch Midrange Burn, Jumbo Cactuar, Kithkin (after X1/X2).
* Onboarding Q6: "Yes, we need to allow these in a real match." -> goldfish bans (Vampires steal, Snow Skred, Sea Creatures prunes, Shadowborn Demon list, ...) lifted in each deck's duel class whenever a legal target exists.
* Onboarding Q7: "Sure, though if the table gets added to the other shared branch we should pull them in. I would add these decks last to our set because they will be slower." -> decks without keep table / value leaf onboard LAST; pull their tables in when they land on the shared branch.
* Onboarding Q8: "Yes, Blood Sun should wait. Beasts has a mulligan profile in the other branch now and the cost is now reasonable, so it could be integrated at some point." -> Blood Sun waits for the suite; Beasts can be integrated (pull its keep table from the shared branch).
