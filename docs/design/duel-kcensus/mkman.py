#!/usr/bin/env python3
"""K census manifest: EE (side A) vs the four review-set-1 opponents, K8 both sides, the E315B job shape (k16-extension).
Deal i of opponent o: EE seed 8200001+e / game_index e (e = 300+max(20,per)*o+i: a distinct EE seed per job, so the census line's
seed names the job), opponent seed 8100001+i / game_index i.
usage: mkman.py <out.json> <deals_per_opp> [K[,K2,...]]   (several K = one pooled paired A/B: same deals in every arm,
side B fixed at K8, only a_nc_k differs; arms interleaved per deal so a partial run stays paired)"""
import copy, json, sys
from pathlib import Path
R = Path('/workspaces/MagicDeckTester')
out, per = sys.argv[1], int(sys.argv[2])
KS = [int(x) for x in sys.argv[3].split(',')] if len(sys.argv) > 3 else [8]
tpl = json.loads((R / 'logs/duel/k16-extension/manifest.json').read_text())['jobs']
opps = {'stompy': 'Stompy Surprise', 'merfolk': 'Merfolk', 'cyclone': 'Unpredictable Cyclone', 'burn': 'Burn'}
jobs = []
for i in range(per):
    for o, (slug, deck) in enumerate(opps.items()):
        base = [j for j in tpl if j['name'].startswith('E315B__') and j['duel']['deck'].split('/')[1] == deck
                and j['duel'].get('a_nc_k') == 8 and j['duel'].get('b_nc_k') == 8]
        assert base, deck
        e = 300 + max(20, per) * o + i   # stride >= deals so opponents never share an EE deal
        for K in KS:
          j = copy.deepcopy(base[0])
          j['name'] = f'KC{K}__{slug}__{i:02d}'
          j['seed'], j['game_index'] = 8200001 + e, e
          j['duel']['seed'], j['duel']['game_index'] = 8100001 + i, i
          j['duel']['a_nc_k'] = K
          j['duel']['b_nc_k'] = 8
          j.pop('flags', None)
          jobs.append(j)
Path(out).write_text(json.dumps({'jobs': jobs}, indent=1) + '\n')
print(out, len(jobs))
