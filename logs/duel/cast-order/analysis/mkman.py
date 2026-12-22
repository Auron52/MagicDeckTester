#!/usr/bin/env python3
"""EE cast-order A/B: generic vs draft (duel.a_ee_cast; EE is side A). Job shape from k16-extension E315B (K8 both
sides). Deal i: EE seed 8200001+e / game_index e (e = 300+i), opponent seed 8100001+i / game_index i.
usage: mkman.py <out.json> <deals_per_opp>"""
import copy, json, sys
from pathlib import Path
R = Path('/workspaces/MagicDeckTester')
out, per = sys.argv[1], int(sys.argv[2])
tpl = json.loads((R / 'logs/duel/k16-extension/manifest.json').read_text())['jobs']
opps = {'stompy': 'Stompy Surprise', 'merfolk': 'Merfolk', 'cyclone': 'Unpredictable Cyclone', 'burn': 'Burn'}
jobs = []
for slug, deck in opps.items():
    base = [j for j in tpl if j['name'].startswith('E315B__') and j['duel']['deck'].split('/')[1] == deck
            and j['duel'].get('a_nc_k') == 8 and j['duel'].get('b_nc_k') == 8]
    assert base, deck
    for i in range(per):
        e = 300 + i
        for arm in ('generic', 'draft'):
            j = copy.deepcopy(base[0])
            j['name'] = f'CO_{arm}__{slug}__{i:02d}'
            j['seed'], j['game_index'] = 8200001 + e, e
            j['duel']['seed'], j['duel']['game_index'] = 8100001 + i, i
            j['duel']['a_nc_k'] = j['duel']['b_nc_k'] = 8
            j['duel']['a_ee_cast'] = arm
            j.pop('flags', None)
            jobs.append(j)
Path(out).write_text(json.dumps({'jobs': jobs}, indent=1) + '\n')
print(out, len(jobs))
