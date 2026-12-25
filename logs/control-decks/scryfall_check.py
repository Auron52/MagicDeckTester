#!/usr/bin/env python3
"""Verify every control-deck research draft's oracle text against Scryfall.

Uses /cards/collection (75 identifiers per request) so ~170 cards cost ~3 requests.
Writes logs/control-decks/scryfall-oracle.json (cache) and scryfall-check.md (report).
Generic client header; sends nothing about the user.
"""
import glob, json, os, re, sys, time, urllib.request

ROOT = os.path.dirname(os.path.abspath(__file__))
CACHE = os.path.join(ROOT, 'scryfall-oracle.json')
REPORT = os.path.join(ROOT, 'scryfall-check.md')
HDR = {'User-Agent': 'mdt-card-check/1.0', 'Accept': 'application/json',
       'Content-Type': 'application/json'}


def norm(s):
    s = (s or '').replace('\u2014', '-').replace('\u2212', '-').replace('\u2019', "'")
    s = re.sub(r'\([^)]*\)', '', s)          # reminder text
    return re.sub(r'[^a-z0-9{}+/-]+', ' ', s.lower()).strip()


def fetch(names):
    out = {}
    for i in range(0, len(names), 75):
        chunk = names[i:i + 75]
        body = json.dumps({'identifiers': [{'name': n} for n in chunk]}).encode()
        for attempt in range(8):
            req = urllib.request.Request('https://api.scryfall.com/cards/collection',
                                         data=body, headers=HDR, method='POST')
            try:
                with urllib.request.urlopen(req) as r:
                    j = json.load(r)
                break
            except urllib.error.HTTPError as e:
                if e.code == 429:
                    time.sleep(30 * (attempt + 1)); continue
                raise
        else:
            sys.exit('Scryfall kept returning 429')
        for c in j.get('data', []):
            faces = c.get('card_faces') or [c]
            out[c['name']] = {
                'mana_cost': c.get('mana_cost') or ' // '.join(f.get('mana_cost', '') for f in faces),
                'type_line': c.get('type_line'),
                'oracle_text': c.get('oracle_text') or '\n//\n'.join(f.get('oracle_text', '') for f in faces),
                'pt': (f"{c['power']}/{c['toughness']}" if 'power' in c else None),
                'faces': [f.get('name') for f in faces],
            }
        for nf in j.get('not_found', []):
            out.setdefault('__not_found__', []).append(nf.get('name'))
        time.sleep(0.5)
    return out


def main():
    drafts = []
    for f in sorted(glob.glob(os.path.join(ROOT, '*', '*.json'))):
        if os.path.basename(f).startswith('.'):
            continue
        try:
            j = json.load(open(f))
        except Exception:
            drafts.append((f, None)); continue
        if isinstance(j, dict) and "scryfall" in j:
            drafts.append((f, j))
    names = sorted({j['name'] for _, j in drafts if j and j.get('name')})
    # Scryfall wants the front face for split/adventure/MDFC names
    q = sorted({n.split(' // ')[0] for n in names})
    sf = fetch(q)
    json.dump(sf, open(CACHE, 'w'), indent=1)
    by_front = {}
    for k, v in sf.items():
        if k == '__not_found__':
            continue
        by_front[k] = v; by_front[k.split(' // ')[0]] = v
    lines = ['# Scryfall check of control-deck research drafts', '',
             f'{len(drafts)} drafts, {len(names)} names. Not found: {sf.get("__not_found__", [])}', '',
             '| Draft | Status | Detail |', '|---|---|---|']
    bad = 0
    for f, j in drafts:
        rel = os.path.relpath(f, ROOT)
        if j is None:
            lines.append(f'| {rel} | PARSE-ERROR | |'); bad += 1; continue
        v = by_front.get(j.get('name', '').split(' // ')[0])
        if not v:
            lines.append(f'| {rel} | NOT-FOUND | {j.get("name")} |'); bad += 1; continue
        d = j.get('scryfall') or {}
        issues = []
        if norm(d.get('oracle_text')) != norm(v['oracle_text']):
            issues.append('oracle differs')
        if (d.get('mana_cost') or '').replace(' ', '') not in (v['mana_cost'] or '').replace(' ', '') :
            issues.append(f"cost {d.get('mana_cost')!r} vs {v['mana_cost']!r}")
        if d.get('pt') and v['pt'] and str(d.get('pt')).replace(' ', '') != v['pt']:
            issues.append(f"pt {d.get('pt')} vs {v['pt']}")
        if issues:
            bad += 1
            lines.append(f"| {rel} | CHECK | {'; '.join(issues)} |")
        else:
            lines.append(f'| {rel} | ok | |')
    lines += ['', f'{bad} drafts need a look. For "oracle differs", compare the draft against '
              'scryfall-oracle.json: most are wording-only (Oracle updates); a semantic difference '
              'means the draft must be revised before integration.']
    open(REPORT, 'w').write('\n'.join(lines) + '\n')
    print(f'{len(drafts)} drafts; {bad} need a look; report {REPORT}')


if __name__ == '__main__':
    main()
