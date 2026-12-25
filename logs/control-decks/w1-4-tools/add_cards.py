# W1-4 helper: insert cards.json entries (text insertion after a named card, existing formatting) and
# scryfall_reference.json rows (alphabetical, from the verified oracle cache). Usage: add_cards.py <wt> <spec.json>
import json, re, sys
wt, spec = sys.argv[1], json.load(open(sys.argv[2]))
oracle = json.load(open('/workspaces/MagicDeckTester/logs/control-decks/scryfall-oracle.json'))
cp = wt + '/src/cards/data/cards.json'
rp = wt + '/src/cards/data/scryfall_reference.json'
cards = open(cp).read()
ref = open(rp).read()
def cmc(cost):
    n = 0.0
    for sym in re.findall(r'\{([^}]*)\}', cost or ''):
        if sym.isdigit(): n += int(sym)
        elif sym in ('X',): pass
        else: n += 1
    return n
for item in spec:
    e, after = item['entry'], item['after']
    name = e['name']
    assert f'"name": {json.dumps(name, ensure_ascii=False)},' not in cards, name + ' already in cards.json'
    body = json.dumps(e, indent=1, ensure_ascii=False)
    body = '\n'.join('  ' + l if i == 0 else '  ' + l for i, l in enumerate(body.split('\n')))
    key = f'   "name": {json.dumps(after, ensure_ascii=False)},'
    i = cards.index(key)
    j = cards.index('\n  },\n', i)        # end of that entry
    cards = cards[:j + len('\n  },')] + '\n' + body + ',' + cards[j + len('\n  },'):]
    o = oracle[name]
    pt = o.get('pt')
    pw, tg = (None, None)
    if pt:
        pw, tg = pt.split('/')
    row = {'cmc': cmc(o['mana_cost']), 'keywords': item.get('ref_keywords', e.get('keywords', [])),
           'mana_cost': o['mana_cost'], 'oracle_text': o['oracle_text'], 'power': pw, 'toughness': tg,
           'type_line': o['type_line']}
    rows = json.loads(ref)
    assert name not in rows, name + ' already in reference'
    rows[name] = row
    names = sorted(rows.keys())
    k = names.index(name)
    rtxt = json.dumps({name: row}, indent=2, ensure_ascii=False)[2:-2]   # '  "Name": {...}'
    if k + 1 < len(names):
        nxt = '\n  ' + json.dumps(names[k + 1], ensure_ascii=False) + ': {'
        pos = ref.index(nxt)
        ref = ref[:pos] + '\n' + rtxt + ',' + ref[pos:]
    else:
        pos = ref.rindex('\n  }\n}')
        ref = ref[:pos + 4] + ',\n' + rtxt + ref[pos + 4:]
json.loads(cards); json.loads(ref)
open(cp, 'w').write(cards); open(rp, 'w').write(ref)
print('added', [i['entry']['name'] for i in spec])
