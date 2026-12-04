#!/usr/bin/env python3
"""Classify every gauntlet / EE card the keyword audit flagged; write logs/control-mode/ctrl-keyword-audit.md's table."""
import json
import re
import sys

W = sys.argv[1]
d = json.load(open(W + "/logs/control-mode/kwaudit/extract.json"))
cards = {c["name"]: c for c in json.load(open(W + "/src/cards/data/cards.json"))["cards"]}
BLOCK_KW = {"Fear", "Regenerate", "Umbra armor", "Jump", "Rampage", "Landwalk", "Swampwalk", "Islandwalk"}

FIXED = {  # this audit (C, now fixed)
    "Taunting Elf": "lure: `lure` -> HasLure / LureObeyed (RulePlan step 0, LegalDeclaration, enumeration, Threatened)",
    "Indrik Umbra": "lure (`aura_grants_lure`) + umbra armor (SaveFromCombatDeath / SurvivesCombatDeath)",
    "Hyena Umbra": "umbra armor: SaveFromCombatDeath (Aura destroyed instead) + SurvivesCombatDeath in the projection",
    "Spider Umbra": "umbra armor (as Hyena Umbra)", "Lion Umbra": "umbra armor (as Hyena Umbra)",
    "Crab Umbra": "umbra armor (as Hyena Umbra)",
    "Colossus Hammer": "'loses flying': `equip_removes_flying` -> EvasionOf",
    "Knight Exemplar": "indestructible to other Knights: `lord_grants_indestructible` -> IsIndestructible (projection + block-step SBA)",
    "Stinkweed Imp": "destroy the creature it damages: `combat_damage_destroys_creature` -> KillsByDamage",
    "Deathbellow Raider": "regenerate {2}{B}: `regenerate_self_cost` -> RegenerationFor (assumed bought when affordable)",
    "Golgari Grave-Troll": "regenerate {1} + a +1/+1 counter: `regenerate_self_cost` + `regenerate_remove_counter`",
    "Ezuri, Renegade Leader": "regenerate another Elf {G}: `regenerate_other_*` (team-pump trample was already A)",
    "Krosan Warchief": "regenerate target Beast {1}{G}: `regenerate_other_*`",
    "Ice-Fang Coatl": "deathtouch with 3 other snow permanents: `deathtouch_min_other_snow` -> KillsByDamage",
    "Dimir House Guard": "FEAR -> CanBlock (artifact / black blockers only). Sac-a-creature regeneration: assumed never used",
    "Shriekmaw": "FEAR -> CanBlock (artifact / black blockers only)",
    "Cid, Freeflier Pilot": "JUMP (flying on its controller's turn) -> EvasionOf",
    "Iroas, God of Victory": "prevent all damage to our attackers: `iroas_combat_guard` had NO reader -> CombatDamageToItPrevented (FinishBlockStep + projection); the menace lord was already A",
}
PRIOR = {"Varchild's War-Riders": "A (ad3a3cdb3, wip/ctrl-doubleblock): rampage pump in Combat.cpp + gang resolver; trample printed"}
OWED = {  # C, not fixed here (reason)
    "Lord of the Accursed": "'{1}{B},{T}: all Zombies gain menace' is not an action at all; needs a new searched activation (temp_evasion grant)",
    "Venerable Knight": "its dies trigger (+1/+1 counter on target Knight) has NO params; creatures now die in blocks",
    "Haytham Kenway": "ETB 'exile up to one target creature an opponent controls until it leaves' is not modelled: a blocker-removal now worth something",
    "Stingscourger": "ETB bounce of an opponent's creature is not modelled: removes a blocker for the turn",
    "Glorybringer": "exert (4 damage to a non-Dragon opponent creature) is not modelled: kills a blocker",
    "Apex Altisaur": "ETB / enrage fights are not modelled: each kills a blocker",
    "Voracious Hydra": "HydrasProvider admits NO fight target (premise: opponent creatures never block); under blocking a fight kills a blocker",
    "Contested Cliffs": "fight vs an opponent creature is collapsed to the trailing pass on the 'never blocks' premise; target choice not searched vs blockers",
    "Inferno Titan": "divided 3 damage auto-resolved to the face ('opponent creatures worth 0'); under blocking killing blockers can be better",
    "Fury": "ETB divided damage folds to NO targets (EtbDividedDamageAlloc dominance premise: creatures never block)",
    "Linvala, Shield of Sea Gate": "'can't attack or block' on an opponent permanent is not modelled: neutralises a blocker",
    "Detention Sphere": "exiling an opponent permanent (an animated EE enchantment, a body) is treated as worthless",
    "Lorthos, the Tidemaker": "tapping up to eight opponent permanents is treated as worthless: taps blockers",
    "Massacre Wurm": "-2/-2 collapsed to 'destroy toughness <= 2'; survivors' -2/-2 until end of turn changes this turn's blocks",
    "Umezawa's Jitte": "charges collapse to damage to a PLAYER; combat damage to a blocker also charges, and the -1/-1 mode can kill blockers",
    "Mother of Runes": "activated protection is not modelled: protection from a blocker's colour makes the attacker unblockable by it",
    "Eldrazi Conscription": "annihilator 2 (the defender sacrifices two permanents, blockers included) is not modelled",
    "Reaper from the Abyss": "end-step 'destroy target non-Demon creature': target choice vs the defender's blockers not checked",
    "Whelming Wave": "never cast autonomously (premise: opponent creatures never block); it would bounce the defender's blockers",
    "Hullbreaker Horror": "bounce mode never targets an opponent permanent autonomously (premise: worthless); bounces a blocker",
    "Serra the Benevolent": "-3 Angel token: check the token's flying / vigilance (no *_token_keywords param)",
    "Pharika, God of Affliction": "the Snake token's deathtouch has no *_token_keywords param",
    "Jared Carthalion": "the Kavu token's trample has no *_token_keywords param",
}
OVR = {
    "Steel of the Godhead": ("A", "blue clause 'can't be blocked' (AuraColorBonus::unblockable) read by EvasionOf"),
    "Street Wraith": ("A", "printed Swampwalk read by UnblockableEv (defender Swamp)"),
    "Stonybrook Banneret": ("A", "printed Islandwalk read by UnblockableEv"),
    "Rishadan Dockhand": ("A", "printed Islandwalk read by UnblockableEv; tapping a land is not blocking text (B)"),
    "Progenitus": ("A", "protection from everything read by UnblockableEv"),
    "Voice of the Blessed": ("A", "flying / indestructible written onto the Card copy (keyword mutation), read by EvasionOf / Indestructible"),
    "Heliod, Sun-Crowned": ("A", "printed Indestructible (SBA + projection); other clauses B"),
    "Marit Lage's Slumber": ("A", "Marit Lage's flying / indestructible carried (upkeep_sac_token_keywords)"),
    "Accorder's Shield": ("A", "+0/+3 read by LethalToughness; vigilance B (not blocking text)"),
    "Cathar's Shield": ("A", "+0/+3 read by LethalToughness; vigilance B (not blocking text)"),
    "Spidersilk Net": ("B", "reach on OUR creature: the gauntlet deck never blocks; +0/+2 read by LethalToughness"),
    "Dire Fleet Captain": ("A", "the toughness half is temp_tough_bonus, read by LethalToughness"),
    "Fortified Beachhead": ("A", "+1 toughness is temp_tough_bonus, read by LethalToughness"),
    "Raggadragga, Goreguts Boss": ("A", "'gains trample' applied by GrantTempEvasion (cast_trigger_untap_pump_grants_trample)"),
    "Decimator of the Provinces": ("A", "printed trample + the cast trigger's trample via GrantTempEvasion (cast_trigger_team_pump_trample)"),
    "Jetmir, Nexus of Revels": ("A", "six-creature trample tier read by EvasionOf (CountAnthemGrantsKeyword); vigilance B"),
    "Mogg Maniac": ("A", "reflector: IsReflector + the reflector damage path (dmgrx) in the block step"),
    "Spiteful Sliver": ("A", "reflector grant: IsReflector + the dmgrx block-step path"),
    "Screaming Nemesis": ("A", "reflector: IsReflector + dmgrx; life-gain lockout disclosed in design 5.6.1"),
    "Boros Reckoner": ("A", "reflector + {R/W} first strike read by CreatureHasFirstStrike"),
    "Forbidden Orchard": ("A", "the gifted Spirits are real defender creatures and block (IsGoldfishSpawn excludes only scheduled spawns)"),
    "Call Forth the Tempest": ("A", "damage to each opponent creature is modelled (kills blockers)"),
    "Spawning Kraken": ("A", "keyed on combat damage to a PLAYER, which a block now withholds"),
    "Pyrohemia": ("A", "1 damage to each creature is modelled (kills X/1 blockers); instant-speed timing B (design 5.6.1)"),
    "Brutal Cathar": ("C-owed", "ETB exile of an opponent creature IS modelled; which defender creature it takes (a blocker?) is not audited"),
    "Foundation Breaker": ("C-other", "destroy target artifact/enchantment: EE's permanents are enchantments; never targets an opponent's (not blocking text)"),
    "Acidic Slime": ("C-other", "deathtouch printed (A); its ETB destroy never weighs EE's enchantments (not blocking text)"),
    "Curious Farm Animals": ("C-other", "dies trigger modelled (A); destroy target art/ench never weighs EE's enchantments (not blocking text)"),
    "Steelbane Hydra": ("C-other", "destroy art/ench never weighs EE's enchantments (not blocking text)"),
    "Migloz, Maze Crusher": ("A", "menace grant via GrantTempEvasion (mode 8); destroy art/ench vs EE's enchantments is C-other"),
}
B_REASON = [
    (r"can't block|cant_block|never block.{0,40}we never|so we never block|never attacks, so (this|bruna|we)|or blocks",
     "our creature's own BLOCKING text: the gauntlet deck never blocks (the defender does not attack)"),
    (r"hexproof|ward|can't be countered|cant_be_countered|casts nothing|never casts|never targets|reveal",
     "opponent's spells / targeting / casting: blocking does not change it"),
    (r"instant-speed|instant speed|trailing pass", "instant-speed timing collapse: design 5.6.1 discloses no responses to blocks"),
]


def classify(g):
    n, ot = g["name"], g["oracle"]
    kws = set(g["kws"])
    if n in FIXED:
        return "C-fixed", FIXED[n]
    if n in OVR:
        return OVR[n]
    if n in PRIOR:
        return "A", PRIOR[n]
    if n in OWED:
        return "C-owed", OWED[n]
    if "[EVASION for control-mode BLOCKING" in ot:
        return "A", "evasion param read by EvasionOf (prior audit 67313fcbf..9deb58da2)"
    notes = ot[ot.find("["):] if "[" in ot else ""
    for pat, why in B_REASON:
        if re.search(pat, notes, re.I) and not re.search(r"flying|trample|menace|deathtouch|first strike|reach", notes[:0]):
            pass
    printed_combat = kws & {"Flying", "Trample", "Menace", "Reach", "Deathtouch", "First strike", "First Strike",
                            "Double strike", "Double Strike", "Lifelink", "Indestructible", "Vigilance"}
    if printed_combat and re.search(r"(flying|trample|menace|reach|deathtouch|first strike|indestructible)[^.\]]{0,80}"
                                    r"(inert|no blocker|never block|no reader|not modelled)", notes, re.I):
        extra = ""
        for pat, why in B_REASON:
            if re.search(pat, notes, re.I):
                extra = "; other inert clauses B: " + why
                break
        return "A", ("printed " + "/".join(sorted(printed_combat)) + " read by EvasionOf / HasReach / CreatureHasDeathtouch"
                     " / CreatureHasFirstStrike / CreatureHasLifelink / Indestructible keyword (the note is stale)" + extra)
    if re.search(r"token.{0,60}(flying|deathtouch|trample)", notes, re.I) and re.search(r"_token_keywords", json.dumps(g["params"])):
        return "A", "the token's keywords are carried (*_token_keywords) and read by the blocking readers"
    if re.search(r"dies|death trigger|creatures never die", notes, re.I) and re.search(r"dies_|death", json.dumps(g["params"])):
        return "A", "death trigger modelled (OnCreatureDies, which the block step's SBA calls)"
    for pat, why in B_REASON:
        if re.search(pat, notes, re.I):
            return "B", why
    if re.search(r"spawn|never block or attack|never attacks? or block", notes, re.I):
        return "B", "goldfish-spawn / opponent-attack premise unrelated to our attackers being blocked (no blocker-removal decision)"
    return "B", "inert clause unrelated to blocks (life total, opponent casting, our own blocks, rules notes)"


rows = []
seen = set()
for g in d["gaunt"]:
    if not (g["note_hit"] or set(g["kws"]) & BLOCK_KW or g["name"] in FIXED or g["name"] in OWED or g["name"] in OVR):
        continue
    if g["name"] in seen:
        continue
    seen.add(g["name"])
    c, why = classify(g)
    rows.append((c, g["name"], ",".join(g["decks"]), why))
order = {"C-fixed": 0, "C-owed": 1, "C-other": 2, "A": 3, "B": 4}
rows.sort(key=lambda r: (order[r[0]], r[1]))
from collections import Counter
cnt = Counter(r[0] for r in rows)
out = ["| class | card | decks (suite keys) | reason |", "|---|---|---|---|"]
for c, n, dk, why in rows:
    out.append(f"| {c} | {n} | {dk} | {why.replace('|', '/')} |")
open(sys.argv[2], "w").write("\n".join(out) + "\n")
print(dict(cnt), "total", len(rows))
