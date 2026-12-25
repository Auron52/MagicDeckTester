#!/usr/bin/env python3
"""Validate the JSON data files of a tree after a pick: parse, duplicate keys, duplicate card names."""
import json, sys, os, collections

root = sys.argv[1]
bad = False

def pairs(kv):
    seen = collections.Counter(k for k, _ in kv)
    d = [k for k, c in seen.items() if c > 1]
    if d:
        pairs.dups.extend(d)
    return dict(kv)

for rel in ['src/cards/data/cards.json', 'src/cards/data/scryfall_reference.json', 'src/cards/data/scryfall_divergences.json']:
    p = os.path.join(root, rel)
    pairs.dups = []
    try:
        data = json.load(open(p, encoding='utf-8'), object_pairs_hook=pairs)
    except Exception as e:
        print(f'{rel}: PARSE ERROR {e}'); bad = True; continue
    if not rel.endswith('cards.json') and pairs.dups:
        print(f'{rel}: duplicate keys {sorted(set(pairs.dups))[:20]}'); bad = True
    elif pairs.dups:
        # cards.json: duplicate keys inside one object are a defect
        print(f'{rel}: duplicate object keys {sorted(set(pairs.dups))[:20]}'); bad = True
    if rel.endswith('cards.json'):
        names = collections.Counter(c.get('name') for c in data['cards'])
        d = [n for n, c in names.items() if c > 1]
        if d:
            print(f'{rel}: duplicate card names {d}'); bad = True
sys.exit(1 if bad else 0)
