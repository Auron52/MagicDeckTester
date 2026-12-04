# Control-mode keyword audit: combat text the goldfish never needed (2026-12-04)

Branch `wip/ctrl-keyword-audit` (off `origin/wip/ctrl-doubleblock` at ad3a3cdb3, the rampage fix). Worktree
`.claude/worktrees/ctrl-keyword-audit`. Scripts: `logs/control-mode/kwaudit/` (`extract.py` the grep, `classify.py` the
table, `edit_cards.py` the cards.json edits).

## Scope and method

* The grep: every `src/cards/data/cards.json` entry whose notes say something is inert because the opponent never
  blocks (`never block|inert vs the passive/goldfish|opponent never blocks|nothing blocks|no blocker|...`): **210 cards,
  198 of them in a gauntlet deck** (a deck of `test/regression_cases.sh`, main + side, plus Enchanted Evening). Added to
  those: every gauntlet card with a blocking keyword (Fear, Regenerate, Umbra armor, Jump, Rampage, landwalk) and every
  card the review named. **204 rows.**
* EE's own side: EE has no creature cards. Its blockers are Opalescence-animated enchantments (white / green), the
  harness's `body` creatures (colourless, non-artifact, keyword list from the schedule) and gifted tokens. None of EE's
  cards carries blocking text the ctrlblock rule ignores.
* Classes: **A** already honoured by ctrlblock (the note is stale), **B** irrelevant to blocking even now, **C-fixed** a
  gap fixed here, **C-owed** a gap NOT fixed here (reason given), **C-other** not blocking text but a control-mode gap
  found on the way (removal never weighs EE's enchantments).

## Counts

| class | cards |
|---|---|
| C-fixed (this branch) | 18 |
| C-owed | 22 |
| C-other | 4 |
| A | 132 |
| B | 28 |

## The fixes (all reached only with `ctrl_block != 0`; goldfish byte-identical by construction)

The projection (OneOnOne, ResolveBlock / BestGang, RulePlan, Threatened, the clock) and the real combat (Combat.cpp
FinishBlockStep, `ApplyCombatCreatureDamage`) read the same new predicates (Blocking.h, "COMBAT TEXT"):

| mechanism | cards (decks) | code |
|---|---|---|
| FEAR (CR 702.36b) | Shriekmaw, Dimir House Guard (pd) | `CanBlock`: only artifact and/or black blockers; the harness bodies are colourless |
| JUMP | Cid, Freeflier Pilot (kittyv3) | `EvasionOf`: flying while its controller is the active player |
| "loses flying" | Colossus Hammer (colossus, kittyv3) | `equip_removes_flying` -> `EvasionOf` clears flying |
| UMBRA ARMOR (CR 702.89a) | Hyena / Spider / Lion Umbra (auras), Crab Umbra (alchemist), Indrik Umbra (bruna) | `SaveFromCombatDeath` destroys the Aura instead and removes the damage; `SurvivesCombatDeath` in the projection |
| REGENERATION (CR 701.19) | Deathbellow Raider (minotaur), Golgari Grave-Troll (gods), Ezuri (elves, alchemist), Krosan Warchief (beasts) | `regenerate_self_cost` / `regenerate_remove_counter` / `regenerate_other_*` -> `RegenerationFor`; paid with `TapForCostShared` at the block step; creature tapped, damage removed |
| LURE (CR 509.1c) | Taunting Elf (elves), Indrik Umbra (bruna) | `lure` / `aura_grants_lure` -> `HasLure`; `LureObeyed` in LegalDeclaration and the enumeration; RulePlan step 0 (every able blocker blocks a lure attacker); Threatened = the whole forced gang kills it |
| lord INDESTRUCTIBLE | Knight Exemplar (knights, whiteknights) | `lord_grants_indestructible` -> `IsIndestructible`; damage stays marked |
| damage PREVENTION to attackers | Iroas, God of Victory (gods) | `iroas_combat_guard` had NO reader -> `CombatDamageToItPrevented` (blocker hits skipped; projection: unkillable) |
| destroy on combat damage | Stinkweed Imp (gods) | `combat_damage_destroys_creature` -> `KillsByDamage` (a destroy: indestructible / regeneration / umbra still save) |
| conditional deathtouch | Ice-Fang Coatl (snow) | `deathtouch_min_other_snow` -> `KillsByDamage` |

During the step's damage event a creature a replacement may save is held `temp_indestructible` (the reflector path's
dmgrx batch runs its own SBA), then the replacements apply before the step's SBA.

New cards.json keys are BLOCKING-ONLY (`IsBlockingOnlyParamKey`), so the loader's fail-toward-reader whitelists skip them.

### Assumptions taken (attacker decisions the rule makes for the gauntlet deck)

1. A regeneration shield is bought whenever the creature would otherwise die in the block step and the mana is there
   (first source found: its own ability, else another permanent's). The projection treats an affordable shield as
   "no block kills it", checking each creature against the whole pool (two shields competing for one pool are not
   netted).
2. Dimir House Guard's "Sacrifice a creature: Regenerate" is never used (it costs a creature).
3. When both a regeneration shield and umbra armor could save a creature, the shield is used (the Aura is kept).
4. A creature regenerated in a first-strike step is not removed from combat (it would still deal regular damage).
   Disclosed approximation; no gauntlet regenerator has first strike, the bodies rarely do.
5. Colossus Hammer's "loses flying" applies after every grant (layer-6 timestamp order not modelled).
6. A lure attacker's pull on blockers is not fed back into the OTHER attackers' Threatened test (the rule's declaration
   and the clock projection do see it).

## C-owed: gaps NOT fixed here

Most are not keyword text but **blocker removal**: an effect that kills, taps, bounces or exiles an opponent creature was
folded or pruned on the premise "the opponent's creatures never block, so they are worth 0". Under blocking that premise
is false, so those decks under-use their removal against the defender's blockers (their control score is biased
pessimistic). Each needs a searched target over the defender's creatures (a provider change, then the "never blocks"
premise checked with `BlockerPossibleThisTurn`). The table lists each. Also owed: Lord of the Accursed's menace
activation (no action exists), Venerable Knight's dies trigger (no params), and three token keyword lists (Serra the
Benevolent's Angel, Pharika's Snake, Jared Carthalion's Kavu).

## C-other

Foundation Breaker, Acidic Slime, Curious Farm Animals, Steelbane Hydra, Migloz's destroy: "destroy target artifact or
enchantment" never weighs EE's permanents, which are ALL enchantments (the Opalescence blockers among them). Not blocking
text, so outside this audit's code, but a real control-mode gap.

## Census (2026-12-04): v4 vs the audit binary, arm (a) cells

Tools, inputs and outputs: `build/scratch/ctrl-keyword-audit/census/` (scripts and `census.txt` / `census.json` also in
`logs/control-mode/kwaudit/census/`). One pooled manifest of 869 arm (a) cell jobs (2,304 games: 14 EE games x 6 gauntlet
seeds, 13 decks, `--ctrl-block rule --ctrl-attack hold`, cap none, bodies schedule), run by the frozen v4 binary + v4
cards.json and by the audit binary (`e96d6708d`) + its cards.json, 2 lane slots per half.

**The comparison is v4 vs (gang blocks + rampage fix + this audit), not the audit alone.** This branch sits on
`ad3a3cdb3` (ctrl-doubleblock), so the "new" arm also carries the sibling's gang blocks and the rampage fix. The
sibling's census covered other decks (hinata, creature_giving, stuffy, ...); these 13 decks are first measured here.
A third arm separates the two (below).

**Goldfish identity (ctrl_block 0): 119 / 119 games identical** (win turn + digest): 39 baseline40-v4 games (GF__) and
80 arm (a) cells with ctrl_block / ctrl_attack removed (GI__). The audit's new cards.json keys are inert without blocking.

### Per deck (dK = gauntlet kill round, new - v4, unwon = 16; se clustered on distinct game pairs (gi, v4 digest, new digest))

| deck | cells | moved | distinct pairs (moved) | 1st diff: attack / block / none | dK (cluster se) | dE_d chain (se) | dE_d prefix (se) |
|---|---|---|---|---|---|---|---|
| alchemist | 194 | 4 | 87 (3) | 0 / 0 / 4 | 0.000 | 0 | 0 |
| auras | 137 | 1 | 28 (1) | 1 / 0 / 0 | 0.000 | 0 | 0 |
| beasts | 214 | 59 | 103 (29) | 20 / 0 / 39 | **+0.215 (0.139)** | -0.071 (0.038) | 0 |
| bruna | 214 | 0 | 73 (0) | - | 0 | 0 | 0 |
| colossus | 83 | 4 | 29 (1) | 0 / 0 / 4 | 0.000 | 0 | 0 |
| elves | 180 | 52 | 129 (35) | 21 / 7 / 24 | **-0.056 (0.019)** | **+0.119 (0.044)** | +0.095 (0.042) |
| gods | 220 | 0 | 16 (0) | - | 0 | 0 | 0 |
| kittyv3 | 64 | 1 | 32 (1) | 1 / 0 / 0 | 0.000 | 0 | 0 |
| knights | 193 | 31 | 131 (26) | 7 / 5 / 19 | +0.021 (0.016) | 0 | 0 |
| minotaur | 210 | 49 | 135 (24) | 14 / 0 / 35 | -0.019 (0.016) | +0.024 (0.024) | 0 |
| pd | 215 | 2 | 87 (1) | 2 / 0 / 0 | 0.000 | 0 | 0 |
| snow | 215 | 13 | 127 (9) | 9 / 0 / 4 | +0.014 (0.008) | -0.071 (0.052) | -0.071 (0.052) |
| whiteknights | 165 | 23 | 109 (16) | 9 / 0 / 14 | -0.006 (0.006) | +0.024 (0.024) | 0 |

E (lower = better for EE) is paired by EE game, 14 games; that se is optimistic (EE games share gauntlet games).
**Full-gauntlet E from these 13 decks, if the other 52 do not move: +0.0004 (se 0.0013) in both forms.** Effectively
zero for EE. "none" = no differing attack/block line before the outcome differs (a search butterfly: the gauntlet's
rollouts play the defender's rule, so a changed rule changes leaf values; same mechanism as the sibling's Stuffy gi 4).

### What moves, by mechanism (from the first differing [ctrl-inject] line, `cells.py <deck>`)

(Read with the attribution table below, which measures the split: Elves' E and most of Minotaur's movement are the
GANG change, not the audit.)

* **Beasts dK +0.215** is one cluster plus a few: gi 1 (4 cells, each v4 kill r9 -> new unwon, +28 of the +46) and gi 5
  (+15). The first difference is the hold-back on **Cragplate Baloth** (7/7) and **Elder Gargaroth** (6/6): newly
  threatened by a GANG of EE's 3/3 + 4/4 + 4/4 bodies (no single body kills them), so held. That is the BASE (gang
  threat), not the audit. Krosan Warchief regeneration (audit) is named in 5 first lines.
* **Elves dK -0.056, dE_d +0.119 (worse for EE)**: two mechanisms. (1) **Taunting Elf lure (audit)**: 12 first
  differences name it; e.g. r6 blocks become `Oblivion Ring 3/3, Enchantress's Presence 3/3, Parallax Wave 4/4 >
  Taunting Elf` (every able blocker must block it, CR 509.1c) and the other elves walk in: gauntlet one round faster
  (dK -1) in 3 of the 6 game pairs whose first difference is such a lure block (the other 3: dK 0). (2) Lords-pumped elves (Joraga Warcaller, Archdruid, Galadhrim Brigade) newly
  threatened by gangs of bodies (base) and held. Ezuri's regeneration (audit) cuts the other way (fewer threats).
* **Minotaur**: **Deathbellow Raider regeneration (audit)**: 10 first lines; with {2}{B} open it is no longer
  threatened (threat bit 1 -> 0) and attacks. dK -0.019 (se 0.016).
* **White Knights / Knights**: **Knight Exemplar's indestructible grant (audit)**: Worthy Knight, Dauntless Bodyguard,
  Venerable Knight unthreatened (e.g. whiteknights r4 rule mask 255 -> 0, the whole team attacks; dK -1). Knights
  +0.021 is mixed (a hold flips both ways), within 1.3 se.
* **Snow +0.014**: Abominable Treefolk newly threatened by a gang (base). Ice-Fang Coatl named once.
* **Auras, Bruna, Alchemist, Gods, PD, Kitty, Colossus: ~0.** Umbra armor, Indrik's lure, Iroas, Stinkweed Imp, fear and
  jump/Hammer barely reach a combat in these cells (bodies rarely block what they carry, or they never attack into one).

### Attribution arm: the audit alone vs gang blocks + rampage (measured)

`run_base.sh` replayed the 239 moved cells with the BASE binary (`build/scratch/ctrl-gang-rootcause/mtg.fix`,
ad3a3cdb3 src: gang blocks + rampage fix, NO audit) + v4 cards.json (`manifest_base.json`, 143 jobs, 2 lane slots,
rc=0, 2026-12-04 18:11-19:37 UTC). A moved cell is the AUDIT's when base == v4, the BASE's when base == new, both
otherwise. dK audit = new - base, dK base = base - v4 (cluster se); E via `ebase.py` (map_base = map_v4 with the 239
cells replaced; unmoved cells are taken as base == v4 == new, not re-played).

| deck | moved | audit / base / both | dK audit (se) | dK base (se) | dE_d chain audit (se) | dE_d chain base (se) |
|---|---|---|---|---|---|---|
| beasts | 59 | 1 / 35 / 23 | -0.014 (0.008) | +0.229 (0.139) | 0 | -0.071 (0.038) |
| elves | 52 | 11 / 36 / 5 | -0.028 (0.015) | -0.028 (0.012) | +0.024 (0.024) | **+0.095 (0.042)** |
| knights | 31 | 20 / 9 / 2 | +0.016 (0.016) | +0.005 (0.005) | 0 | 0 |
| minotaur | 49 | 2 / 40 / 7 | -0.005 (0.005) | -0.014 (0.016) | +0.024 (0.024) | 0 |
| snow | 13 | 0 / 13 / 0 | 0 | +0.014 (0.008) | 0 | -0.071 (0.052) |
| whiteknights | 23 | 19 / 0 / 4 | -0.006 (0.006) | 0 | +0.024 (0.024) | 0 |
| alchemist / auras / colossus / kittyv3 / pd | 4 / 1 / 4 / 1 / 2 | 7 / 5 / 0 in total | 0 | 0 | 0 | 0 |

Prefix form: elves base +0.095 (0.042), snow base -0.071 (0.052), every audit term 0.

**Reading.** The audit ALONE moves no deck's kill round or E beyond its se: its largest effects are Elves dK -0.028
(se 0.015; Taunting Elf's lure pulling every blocker) and Knights +0.016 (se 0.016; Knight Exemplar), and one EE game
in each of Elves / Minotaur / White Knights (+0.024 each, se 0.024). Most of the movement in this census, including
Elves' E +0.095 (worse for EE) and Beasts' dK +0.229, comes from the sibling's GANG blocks on decks its census did not
cover (lord-pumped elves, Cragplate Baloth, Elder Gargaroth, Abominable Treefolk held back against a gang of EE's
bodies). Minotaur's Deathbellow Raider lines above are mostly base too (40 of 49 moved cells): the gang threat, not
the regeneration shield, flips most of its holds. The mechanism notes above are corrected by this table.

## Table

| class | card | decks (suite keys) | reason |
|---|---|---|---|
| C-fixed | Cid, Freeflier Pilot | kittyv3 | JUMP (flying on its controller's turn) -> EvasionOf |
| C-fixed | Colossus Hammer | colossus,kittyv3 | 'loses flying': `equip_removes_flying` -> EvasionOf |
| C-fixed | Crab Umbra | alchemist | umbra armor (as Hyena Umbra) |
| C-fixed | Deathbellow Raider | minotaur | regenerate {2}{B}: `regenerate_self_cost` -> RegenerationFor (assumed bought when affordable) |
| C-fixed | Dimir House Guard | pd | FEAR -> CanBlock (artifact / black blockers only). Sac-a-creature regeneration: assumed never used |
| C-fixed | Ezuri, Renegade Leader | alchemist,elves | regenerate another Elf {G}: `regenerate_other_*` (team-pump trample was already A) |
| C-fixed | Golgari Grave-Troll | gods | regenerate {1} + a +1/+1 counter: `regenerate_self_cost` + `regenerate_remove_counter` |
| C-fixed | Hyena Umbra | auras | umbra armor: SaveFromCombatDeath (Aura destroyed instead) + SurvivesCombatDeath in the projection |
| C-fixed | Ice-Fang Coatl | snow | deathtouch with 3 other snow permanents: `deathtouch_min_other_snow` -> KillsByDamage |
| C-fixed | Indrik Umbra | bruna | lure (`aura_grants_lure`) + umbra armor (SaveFromCombatDeath / SurvivesCombatDeath) |
| C-fixed | Iroas, God of Victory | gods | prevent all damage to our attackers: `iroas_combat_guard` had NO reader -> CombatDamageToItPrevented (FinishBlockStep + projection); the menace lord was already A |
| C-fixed | Knight Exemplar | knights,whiteknights | indestructible to other Knights: `lord_grants_indestructible` -> IsIndestructible (projection + block-step SBA) |
| C-fixed | Krosan Warchief | beasts | regenerate target Beast {1}{G}: `regenerate_other_*` |
| C-fixed | Lion Umbra | auras | umbra armor (as Hyena Umbra) |
| C-fixed | Shriekmaw | pd | FEAR -> CanBlock (artifact / black blockers only) |
| C-fixed | Spider Umbra | auras | umbra armor (as Hyena Umbra) |
| C-fixed | Stinkweed Imp | gods | destroy the creature it damages: `combat_damage_destroys_creature` -> KillsByDamage |
| C-fixed | Taunting Elf | elves | lure: `lure` -> HasLure / LureObeyed (RulePlan step 0, LegalDeclaration, enumeration, Threatened) |
| C-owed | Apex Altisaur | stompy | ETB / enrage fights are not modelled: each kills a blocker |
| C-owed | Brutal Cathar | soldiers | ETB exile of an opponent creature IS modelled; which defender creature it takes (a blocker?) is not audited |
| C-owed | Contested Cliffs | beasts | fight vs an opponent creature is collapsed to the trailing pass on the 'never blocks' premise; target choice not searched vs blockers |
| C-owed | Detention Sphere | bruna | exiling an opponent permanent (an animated EE enchantment, a body) is treated as worthless |
| C-owed | Eldrazi Conscription | bruna | annihilator 2 (the defender sacrifices two permanents, blockers included) is not modelled |
| C-owed | Fury | elementals | ETB divided damage folds to NO targets (EtbDividedDamageAlloc dominance premise: creatures never block) |
| C-owed | Glorybringer | dragons | exert (4 damage to a non-Dragon opponent creature) is not modelled: kills a blocker |
| C-owed | Haytham Kenway | knights | ETB 'exile up to one target creature an opponent controls until it leaves' is not modelled: a blocker-removal now worth something |
| C-owed | Hullbreaker Horror | sea | bounce mode never targets an opponent permanent autonomously (premise: worthless); bounces a blocker |
| C-owed | Inferno Titan | giants | divided 3 damage auto-resolved to the face ('opponent creatures worth 0'); under blocking killing blockers can be better |
| C-owed | Linvala, Shield of Sea Gate | bruna | 'can't attack or block' on an opponent permanent is not modelled: neutralises a blocker |
| C-owed | Lord of the Accursed | zombies | '{1}{B},{T}: all Zombies gain menace' is not an action at all; needs a new searched activation (temp_evasion grant) |
| C-owed | Lorthos, the Tidemaker | sea | tapping up to eight opponent permanents is treated as worthless: taps blockers |
| C-owed | Massacre Wurm | creature_giving | -2/-2 collapsed to 'destroy toughness <= 2'; survivors' -2/-2 until end of turn changes this turn's blocks |
| C-owed | Mother of Runes | bruna,martyr | activated protection is not modelled: protection from a blocker's colour makes the attacker unblockable by it |
| C-owed | Pharika, God of Affliction | gods | the Snake token's deathtouch has no *_token_keywords param |
| C-owed | Reaper from the Abyss | shadowborn | end-step 'destroy target non-Demon creature': target choice vs the defender's blockers not checked |
| C-owed | Stingscourger | goblins | ETB bounce of an opponent's creature is not modelled: removes a blocker for the turn |
| C-owed | Umezawa's Jitte | kittyv3,martyr | charges collapse to damage to a PLAYER; combat damage to a blocker also charges, and the -1/-1 mode can kill blockers |
| C-owed | Venerable Knight | knights,whiteknights | its dies trigger (+1/+1 counter on target Knight) has NO params; creatures now die in blocks |
| C-owed | Voracious Hydra | hydras | HydrasProvider admits NO fight target (premise: opponent creatures never block); under blocking a fight kills a blocker |
| C-owed | Whelming Wave | sea | never cast autonomously (premise: opponent creatures never block); it would bounce the defender's blockers |
| C-other | Acidic Slime | pd | deathtouch printed (A); its ETB destroy never weighs EE's enchantments (not blocking text) |
| C-other | Curious Farm Animals | martyr | dies trigger modelled (A); destroy target art/ench never weighs EE's enchantments (not blocking text) |
| C-other | Foundation Breaker | elementals | destroy target artifact/enchantment: EE's permanents are enchantments; never targets an opponent's (not blocking text) |
| C-other | Steelbane Hydra | hydras | destroy art/ench never weighs EE's enchantments (not blocking text) |
| A | Abhorrent Overlord | shadowborn | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Accorder's Shield | kittyv3 | +0/+3 read by LethalToughness; vigilance B (not blocking text) |
| A | Alpha Authority | auras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Ancestral Anger | mirrorwing | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Annoyed Altisaur | breaching | printed Reach/Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| A | Arcanum Wings | bruna | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Archangel of Thune | angels,critter | printed Flying/Lifelink read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Armadillo Cloak | auras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Armored Skyhunter | kittyv3 | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Atsushi, the Blazing Sky | dragons | printed Flying/Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| A | Audacity | auras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Berserk | morph | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Bishop of Wings | angels | the token's keywords are carried (*_token_keywords) and read by the blocking readers |
| A | Bloated Contaminator | beasts | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Bloodline Keeper | vampires | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Blossoming Bogbeast | selesnyav2 | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Borderland Behemoth | giants | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Boros Reckoner | minotaur,stuffy | reflector + {R/W} first strike read by CreatureHasFirstStrike |
| A | Bruna, Light of Alabaster | bruna | printed Flying/Vigilance read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| A | Brushfire Elemental | elementals | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Call Forth the Tempest | breaching | damage to each opponent creature is modelled (kills blockers) |
| A | Cathar's Shield | kittyv3 | +0/+3 read by LethalToughness; vigilance B (not blocking text) |
| A | Chariot of Victory | jumbo | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Cloud of Faeries | edf | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Cloudshredder Sliver | slivers | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Cosmic Spider-Man | fivecolour | printed First Strike/Flying/Lifelink/Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Craterhoof Behemoth | beasts,selesnyav2,stompy | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Decimator of the Provinces | boars | printed trample + the cast trigger's trample via GrantTempEvasion (cast_trigger_team_pump_trample) |
| A | Den Protector | morph | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Dimensional Infiltrator | edf | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: instant-speed timing collapse: design 5.6.1 discloses no responses to blocks |
| A | Dire Fleet Captain | pirates | the toughness half is temp_tough_bonus, read by LethalToughness |
| A | Dragonlord Kolaghan | dragonstorm | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Drana, Liberator of Malakir | vampires | printed First strike/Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Drogskol Captain | spirits | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Elder Gargaroth | beasts | printed Reach/Trample/Vigilance read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| A | Elderscale Wurm | stompy | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Emrakul, the Aeons Torn | cyclone,extraturns | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| A | End-Raze Forerunners | boars | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Fists of Flame | mirrorwing | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Forbidden Orchard | creature_giving,hinata,stuffy | the gifted Spirits are real defender creatures and block (IsGoldfishSpawn excludes only scheduled spawns) |
| A | Fortified Beachhead | soldiers | +1 toughness is temp_tough_bonus, read by LethalToughness |
| A | Galerider Sliver | slivers | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Geist of Saint Traft | spirits | the token's keywords are carried (*_token_keywords) and read by the blocking readers |
| A | Giada, Font of Hope | angels | printed Flying/Vigilance read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Goblin King | goblins | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Gryff's Boon | auras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Harbin, Vanguard Aviator | soldiers | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Heliod, Sun-Crowned | critter,gods,lhc | printed Indestructible (SBA + projection); other clauses B |
| A | Hellspark Elemental | creatureburn,redelem | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: instant-speed timing collapse: design 5.6.1 discloses no responses to blocks |
| A | Herald of Ilharg | beasts,boars | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Hinata, Dawn-Crowned | hinata | printed Flying/Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Hornet Queen | stompy | printed Deathtouch/Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Hunted Phantasm | creature_giving | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Ilharg, the Raze-Boar | boars | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Inferno of the Star Mounts | dragons | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Jetmir, Nexus of Revels | shadowborn | six-creature trample tier read by EvasionOf (CountAnthemGrantsKeyword); vigilance B |
| A | Kalonian Hydra | hydras | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Karrthus, Tyrant of Jund | dragonstorm | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Keldon Halberdier | worldfire | printed First strike read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Koma, World-Eater | sea | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Lathliss, Dragon Queen | dragons,dragonstorm | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Lingering Souls | spirits | the token's keywords are carried (*_token_keywords) and read by the blocking readers |
| A | Lord of Atlantis | merfolk | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Loxodon Warhammer | boars,colossus | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Lyra Dawnbringer | angels | printed First strike/Flying/Lifelink read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Lyra, Archangel of Dawn | angels | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Maelstrom Archangel | fivecolour | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Malcolm, the Eyes | pirates | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Marit Lage's Slumber | snow | Marit Lage's flying / indestructible carried (upkeep_sac_token_keywords) |
| A | Master of the Pearl Trident | merfolk | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Mausoleum Wanderer | spirits | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Migloz, Maze Crusher | beasts | menace grant via GrantTempEvasion (mode 8); destroy art/ench vs EE's enchantments is C-other |
| A | Millicent, Restless Revenant | spirits | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Mirrorwing Dragon | mirrorwing | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Mogg Maniac | stuffy | reflector: IsReflector + the reflector damage path (dmgrx) in the block step |
| A | Mossborn Hydra | elementals | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Mythic Proportions | bruna | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Niv-Mizzet, Parun | niv | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Niv-Mizzet, the Firemind | niv | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Nylea, God of the Hunt | gods,jumbo | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Omnath, Locus of Rage | landfall | death trigger modelled (OnCreatureDies, which the block step's SBA calls) |
| A | Patrician Geist | spirits | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Peregrine Drake | edf | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Primordial Hydra | hydras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Prodigious Growth | bruna | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Progenitus | fivecolour | protection from everything read by UnblockableEv |
| A | Purity | pd | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Pyrohemia | pd | 1 damage to each creature is modelled (kills X/1 blockers); instant-speed timing B (design 5.6.1) |
| A | Questing Beast | beasts | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Rageblood Shaman | minotaur | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Raggadragga, Goreguts Boss | boars | 'gains trample' applied by GrantTempEvasion (cast_trigger_untap_pump_grants_trample) |
| A | Rampaging Baloths | landfall | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Rancor | auras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Resplendent Angel | angels | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Reveillark | melira | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Righteous Valkyrie | angels | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Rishadan Dockhand | merfolkturns | printed Islandwalk read by UnblockableEv; tapping a land is not blocking text (B) |
| A | Scourge of Valkas | dragons,dragonstorm | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Screaming Nemesis | stuffy | reflector: IsReflector + dmgrx; life-gain lockout disclosed in design 5.6.1 |
| A | Serpent of Yawning Depths | sea | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Serra Ascendant | critter,lhc,martyr | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Sethron, Hurloon General | minotaur | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Severance Priest | melira | printed Deathtouch read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Shacklegeist | spirits | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Shadowspear | kittyv3 | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Shroofus Sproutsire | fungusv3 | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Sin, Unending Cataclysm | sea | printed Flying/Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Siren Stormtamer | pirates | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Spawning Kraken | sea | keyed on combat damage to a PLAYER, which a block now withholds |
| A | Speaker of the Heavens | colossus,martyr | printed Lifelink/Vigilance read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Spirit Mantle | auras | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Spiteful Sliver | stuffy | reflector grant: IsReflector + the dmgrx block-step path |
| A | Squadron Hawk | martyr | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale); other inert clauses B: opponent's spells / targeting / casting: blocking does not change it |
| A | Steel of the Godhead | bruna | blue clause 'can't be blocked' (AuraColorBonus::unblockable) read by EvasionOf |
| A | Stonybrook Banneret | merfolkturns | printed Islandwalk read by UnblockableEv |
| A | Street Wraith | cyclone | printed Swampwalk read by UnblockableEv (defender Swamp) |
| A | Sunrise Sovereign | giants | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Supreme Phantom | spirits | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Surrak and Goreclaw | jumbo | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Swiftblade Vindicator | colossus | printed Double strike/Trample/Vigilance read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Temur Battle Rage | morph | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Unflinching Courage | bruna | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Utvara Hellkite | dragons,dragonstorm | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Vampire Socialite | vampires | printed Menace read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Vampire of the Dire Moon | vampires | printed Deathtouch/Lifelink read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Varchild's War-Riders | creature_giving | A (ad3a3cdb3, wip/ctrl-doubleblock): rampage pump in Combat.cpp + gang resolver; trample printed |
| A | Vaultborn Tyrant | stompy | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Voice of Resurgence | melira | death trigger modelled (OnCreatureDies, which the block step's SBA calls) |
| A | Voice of the Blessed | critter,lhc | flying / indestructible written onto the Card copy (keyword mutation), read by EvasionOf / Indestructible |
| A | World War Hulk | stompy | evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2) |
| A | Worldspine Wurm | stompy | printed Trample read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| A | Youthful Valkyrie | angels | printed Flying read by EvasionOf / HasReach / CreatureHasDeathtouch / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale) |
| B | Auriok Champion | critter,lhc | opponent's spells / targeting / casting: blocking does not change it |
| B | Basilisk Gate | mazesend | our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| B | Beseech the Queen | pd | opponent's spells / targeting / casting: blocking does not change it |
| B | Bloodghast | vampires | our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| B | Carrion Feeder | melira | our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| B | Coppercoat Vanguard | soldiers | opponent's spells / targeting / casting: blocking does not change it |
| B | Cragplate Baloth | beasts | opponent's spells / targeting / casting: blocking does not change it |
| B | Dragonfire Blade | colossus,kittyv3 | opponent's spells / targeting / casting: blocking does not change it |
| B | Esper Sentinel | soldiers | opponent's spells / targeting / casting: blocking does not change it |
| B | Falkenrath Pit Fighter | vampires | instant-speed timing collapse: design 5.6.1 discloses no responses to blocks |
| B | Ghalta, Stampede Tyrant | stompy | opponent's spells / targeting / casting: blocking does not change it |
| B | Gladecover Scout | auras | opponent's spells / targeting / casting: blocking does not change it |
| B | Glittering Wish | bruna | opponent's spells / targeting / casting: blocking does not change it |
| B | Gnarled Scarhide | minotaur | our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack) |
| B | Haunted Fengraf | landfall | instant-speed timing collapse: design 5.6.1 discloses no responses to blocks |
| B | Jirina, Dauntless General | soldiers | opponent's spells / targeting / casting: blocking does not change it |
| B | Kíli the Resourceful | kittyv3 | instant-speed timing collapse: design 5.6.1 discloses no responses to blocks |
| B | Manabarbs | pd | opponent's spells / targeting / casting: blocking does not change it |
| B | Martyr of Sands | lhc,martyr | opponent's spells / targeting / casting: blocking does not change it |
| B | Myriad Landscape | cyclone,elementals,extraturns,landfall | instant-speed timing collapse: design 5.6.1 discloses no responses to blocks |
| B | Nykthos Paragon | selesnyav2 | inert clause unrelated to blocks (life total, opponent casting, our own blocks, rules notes) |
| B | Radiant Fountain | landfall | inert clause unrelated to blocks (life total, opponent casting, our own blocks, rules notes) |
| B | Ranger-Captain of Eos | critter,lhc,martyr,soldiers | opponent's spells / targeting / casting: blocking does not change it |
| B | Slippery Bogle | auras | opponent's spells / targeting / casting: blocking does not change it |
| B | Spidersilk Net | kittyv3 | reach on OUR creature: the gauntlet deck never blocks; +0/+2 read by LethalToughness |
| B | Sunspine Lynx | redelem | opponent's spells / targeting / casting: blocking does not change it |
| B | Thalia, Guardian of Thraben | soldiers | opponent's spells / targeting / casting: blocking does not change it |
| B | Vexing Shusher | bruna,edf,pd | opponent's spells / targeting / casting: blocking does not change it |
