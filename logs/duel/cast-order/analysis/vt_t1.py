#!/usr/bin/env python3
"""T1 of EE (side A) for the vt follow-up: recorded CO_{draft,generic} (ab), value-tie ON (vt/on VT_*),
identity control (vt/off VC_*), ranged-last (vt/rl RL_*). Prints one row per deal x arm, then pass counts.
A "pass" = T1 plays no spell (land / fetch only) while the hand holds Exploration / Utopia Sprawl / Wild Growth."""
import json, glob, collections
D = '/workspaces/MagicDeckTester/build/scratch/duel/castorder'
RAMP = {'Exploration', 'Utopia Sprawl', 'Wild Growth'}
SRC = [('CO_draft', 'ab/out/trace'), ('CO_generic', 'ab/out/trace'), ('VT_draft', 'vt/on/trace'),
       ('VT_generic', 'vt/on/trace'), ('VC_draft', 'vt/off/trace'), ('VC_generic', 'vt/off/trace'),
       ('RL_draft', 'vt/rl/trace')]


def t1(path):
    d = json.load(open(path)); st = d['steps']
    ts = [s for s in st if s['actor'] == 'A' and s['kind'] == 'TURN']
    if not ts: return None, None, None
    r = ts[0]['round']
    acts = [s for s in st if s['actor'] == 'A' and s['round'] == r and s['kind'] not in ('TURN', 'END_TURN')]
    hand = sorted(c['cardName'] for c in ts[0]['boards']['A']['hand'])
    txt = ' '.join(f"{s['kind'][:4]}:{(s.get('action') or {}).get('cardName')}" for s in acts)
    casts = [s for s in acts if s['kind'].startswith('CAST')]
    return txt, hand, casts


deals = sorted({p.split('__', 1)[1].rsplit('_gi', 1)[0] for p in glob.glob(f'{D}/vt/on/trace/VT_*_duel.json')})
passes = collections.Counter(); rows = collections.Counter()
for deal in deals:
    seen = {}
    for arm, sub in SRC:
        fs = glob.glob(f'{D}/{sub}/{arm}__{deal}_gi*_duel.json')
        if not fs: continue
        txt, hand, casts = t1(fs[0])
        if txt is None: continue
        ramp_in_hand = bool(RAMP & set(hand))
        ps = ramp_in_hand and not casts
        rows[arm] += 1; passes[arm] += ps
        seen[arm] = txt
        print(f"{deal:12s} {arm:11s} {'PASS' if ps else '    '} T1: {txt}")
    print('   hand:', sorted(set(seen and hand)) if False else hand)
print()
for arm, _ in SRC:
    if rows[arm]: print(f'{arm:11s} T1 passes {passes[arm]}/{rows[arm]}')
