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
