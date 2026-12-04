#!/usr/bin/env python3
"""Targeted cards.json text edits for the control-mode keyword audit (keeps the file's mixed formatting)."""
import json
import re
import sys

PATH = sys.argv[1]
raw = open(PATH, encoding="utf-8").read()

TAG = "CONTROL-MODE BLOCKING (keyword audit 2026-12-04): "
PARAMS = {
    "Taunting Elf": {"lure": True},
    "Indrik Umbra": {"aura_grants_lure": True},
    "Colossus Hammer": {"equip_removes_flying": True},
    "Knight Exemplar": {"lord_grants_indestructible": True},
    "Stinkweed Imp": {"combat_damage_destroys_creature": True},
    "Deathbellow Raider": {"regenerate_self_cost": "{2}{B}"},
    "Golgari Grave-Troll": {"regenerate_self_cost": "{1}", "regenerate_remove_counter": True},
    "Ezuri, Renegade Leader": {"regenerate_other_cost": "{G}", "regenerate_other_subtype": "Elf",
                               "regenerate_other_excludes_self": True},
    "Krosan Warchief": {"regenerate_other_cost": "{1}{G}", "regenerate_other_subtype": "Beast"},
    "Ice-Fang Coatl": {"deathtouch_min_other_snow": 3},
}
NOTES = {
    "Taunting Elf": "the lure clause is now HONOURED under control-mode blocking (lure -> ctrlblock::HasLure / LureObeyed: the defender's rule step 0, LegalDeclaration, the enumeration and Threatened); still inert in goldfish (nothing blocks).",
    "Indrik Umbra": "the lure clause (aura_grants_lure) and umbra armor are now HONOURED under control-mode blocking (ctrlblock::HasLure / LureObeyed; umbra armor in ctrlblock::SaveFromCombatDeath and SurvivesCombatDeath: the Aura is destroyed instead, CR 702.89a); still inert in goldfish.",
    "Colossus Hammer": "'loses flying' is now HONOURED under control-mode blocking (equip_removes_flying, read by ctrlblock::EvasionOf); still inert in goldfish.",
    "Knight Exemplar": "the indestructible grant to other Knights is now HONOURED under control-mode blocking (lord_grants_indestructible, read by ctrlblock::IsIndestructible / SurvivesCombatDeath and the block step's SaveFromCombatDeath); still inert in goldfish (nothing damages our Knights).",
    "Stinkweed Imp": "the combat-damage destroy trigger is now HONOURED under control-mode blocking (combat_damage_destroys_creature, read by ctrlblock::KillsByDamage: a destroy, so indestructible / regeneration / umbra armor still apply); still unreachable in goldfish.",
    "Deathbellow Raider": "regeneration is now HONOURED under control-mode blocking (regenerate_self_cost, ctrlblock::RegenerationFor: the shield is bought whenever the Raider would die to a block and {2}{B} is available -- an assumed attacker choice; the regenerated creature is tapped, its damage removed; 'removed from combat' between first-strike and regular damage is not modelled); still inert in goldfish.",
    "Golgari Grave-Troll": "regeneration is now HONOURED under control-mode blocking (regenerate_self_cost {1} + regenerate_remove_counter, ctrlblock::RegenerationFor: bought whenever it would die to a block and {1} plus a +1/+1 counter are available -- an assumed attacker choice); still inert in goldfish.",
    "Ezuri, Renegade Leader": "'{G}: Regenerate another target Elf' is now HONOURED under control-mode blocking (regenerate_other_cost / _subtype / _excludes_self, ctrlblock::RegenerationFor: bought whenever an Elf would die to a block and {G} is available -- an assumed attacker choice); still inert in goldfish.",
    "Krosan Warchief": "'{1}{G}: Regenerate target Beast' is now HONOURED under control-mode blocking (regenerate_other_cost / _subtype, ctrlblock::RegenerationFor: bought whenever a Beast would die to a block and {1}{G} is available -- an assumed attacker choice); still inert in goldfish.",
    "Ice-Fang Coatl": "the conditional deathtouch is now HONOURED under control-mode blocking (deathtouch_min_other_snow 3, read by ctrlblock::KillsByDamage); goldfish still never reads it.",
    "Dimir House Guard": "FEAR is now HONOURED under control-mode blocking (ctrlblock::CanBlock: only artifact and/or black creatures may block it -- the control harness's colourless bodies cannot). 'Sacrifice a creature: Regenerate' stays unmodelled under blocking too (an assumed attacker choice: a creature is never sacrificed to save it).",
    "Shriekmaw": "FEAR is now HONOURED under control-mode blocking (ctrlblock::CanBlock: only artifact and/or black creatures may block it).",
    "Cid, Freeflier Pilot": "JUMP ('during your turn, Cid has flying') is now HONOURED under control-mode blocking (ctrlblock::EvasionOf); still inert in goldfish.",
    "Hyena Umbra": "umbra armor is now HONOURED under control-mode blocking (ctrlblock::SaveFromCombatDeath / SurvivesCombatDeath: the Aura is destroyed instead, CR 702.89a); still inert in goldfish.",
    "Spider Umbra": "umbra armor is now HONOURED under control-mode blocking (ctrlblock::SaveFromCombatDeath / SurvivesCombatDeath: the Aura is destroyed instead, CR 702.89a); still inert in goldfish.",
    "Iroas, God of Victory": "'Prevent all damage that would be dealt to attacking creatures you control' is now HONOURED under control-mode blocking (iroas_combat_guard had no reader; ctrlblock::CombatDamageToItPrevented: the blockers' damage to our attackers is prevented, and the projection treats our attackers as unkillable); still inert in goldfish.",
}


def card_span(name):
    m = re.search(r'\n(\s*)\{\s*\n\s*"name": ' + re.escape(json.dumps(name, ensure_ascii=True)) + r",", raw)
    if m is None:
        m = re.search(r'\n(\s*)\{\s*\n\s*"name": ' + re.escape(json.dumps(name, ensure_ascii=False)) + r",", raw)
    assert m is not None, name
    start = m.start() + 1
    # the card object ends at the next line "<indent>}" with the same indentation
    end = raw.index("\n" + m.group(1) + "}", start) + 1
    return start, end


for name in sorted(set(PARAMS) | set(NOTES)):
    a, b = card_span(name)
    block = raw[a:b]
    if name in PARAMS:
        for k, v in PARAMS[name].items():
            assert f'"{k}"' not in block, (name, k)
        mm = re.search(r'"parameters": \{(\s*)', block)
        assert mm is not None, name
        inner = ", ".join(f'"{k}": {json.dumps(v)}' for k, v in PARAMS[name].items())
        if block[mm.end()] == "}":
            block = block[:mm.end()] + inner + block[mm.end():]
        else:
            ws = mm.group(1)
            block = block[:mm.end()] + inner.replace(", ", "," + ws) + "," + ws + block[mm.end():]
    if name in NOTES:
        mo = re.search(r'"oracle_text": "((?:[^"\\]|\\.)*)"', block)
        assert mo is not None, name
        add = " [" + TAG + NOTES[name] + "]"
        block = block[:mo.end(1)] + json.dumps(add, ensure_ascii=False)[1:-1] + block[mo.end(1):]
    raw = raw[:a] + block + raw[b:]

json.loads(raw)  # still valid
open(PATH, "w", encoding="utf-8").write(raw)
print("edited", len(set(PARAMS) | set(NOTES)), "cards")
