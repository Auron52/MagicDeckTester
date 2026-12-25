#!/usr/bin/env python3
"""P13 static audit: which suite decks hold spell-cost reducers, and which hold a free-cast route
together with a fixed targeted burn spell (E10). Read-only. Usage: audit.py <tree>"""
import json, re, sys, os, xml.etree.ElementTree as ET

tree = sys.argv[1]
cards = json.load(open(os.path.join(tree, 'src/cards/data/cards.json')))['cards']
by = {c['name']: c for c in cards}
src = open(os.path.join(tree, 'test/regression_cases.sh')).read()
decks = sorted(set(re.findall(r'\[(\w+)\]="?(decks/[^"\n]+?\.(?:txt|cod))"?', src)))
primary = '/workspaces/MagicDeckTester'

def deck_cards(path):
    full = os.path.join(primary, path)
    names = set()
    if path.endswith('.cod'):
        for z in ET.parse(full).getroot().iter('zone'):
            for c in z.iter('card'):
                names.add(c.get('name'))
    else:
        for line in open(full):
            m = re.match(r'\s*(\d+)\s+(.+?)\s*$', line)
            if m: names.add(m.group(2))
    return names

def reducer_kinds(p):
    k = []
    if p.get('reduces_spell_color'): k.append('color')
    if p.get('reduces_spell_subtype'): k.append('subtype')
    if p.get('chooses_creature_type'): k.append('chooses')
    if p.get('reduces_subtype_colored_subtype') and p.get('reduces_subtype_colored_cost'): k.append('colored')
    if p.get('imprint_reduces_shared_type'): k.append('imprint')
    return k

def fixed_burn(c):
    p = c.get('parameters', {})
    if c.get('template') not in ('DirectDamage','direct_damage'): return False
    if '{X}' in (c.get('mana_cost') or ''): return False
    if p.get('damage_divided') or p.get('damage_equals_top_mv'): return False
    return str(p.get('targeting','')).lower() in ('any', 'multi', 'player')

ROUTES = {
    'cascade': lambda p: (p.get('cascade_max_mv') or 0) > 0,
    'etb_exile_free_cast': lambda p: (p.get('etb_exile_free_cast_max_mv') or 0) > 0,
    'ripple': lambda p: bool(p.get('ripple')) or bool(p.get('grants_ripple')) or (p.get('ripple_n') or 0) > 0,
    'shuffle_reveal_freecast': lambda p: bool(p.get('shuffle_reveal_freecast')),
    'cyclone': lambda p: bool(p.get('cycle_draw_exile_shared_type_freecast')),
    'garth': lambda p: bool(p.get('garth_copy_ability')),
    'combat_damage_free_cast': lambda p: bool(p.get('combat_damage_free_cast')),
    'suspend_time': lambda p: (p.get('suspend_time_counters') or 0) > 0,
    'suspend': lambda p: p.get('suspend_cost') is not None or (p.get('suspend_time') or 0) > 0,
}

seen = set()
rows_red, rows_e10 = [], []
for tag, path in decks:
    if path in seen: continue
    seen.add(path)
    try: names = deck_cards(path)
    except Exception as e:
        print('skip', path, e); continue
    red = []
    burn = []
    routes = {}
    for n in sorted(names):
        c = by.get(n)
        if not c: continue
        p = c.get('parameters', {})
        k = reducer_kinds(p)
        if k: red.append(f"{n}({'+'.join(k)})")
        if fixed_burn(c): burn.append(n)
        for r, f in ROUTES.items():
            if f(p): routes.setdefault(r, []).append(n)
    if red: rows_red.append((path, red))
    if routes: rows_e10.append((path, routes, burn))

print('== reducer decks (suite) ==')
for p, r in rows_red: print(f'  {p}: {", ".join(r)}')
print('== free-cast routes (suite) ==')
for p, routes, burn in rows_e10:
    print(f'  {p}: routes={routes} fixed_burn={burn}')
