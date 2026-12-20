#!/usr/bin/env python3
"""Land-drop prune manifests: EE K8 vs a spread of opponents (template: k16_extension's E315B jobs, both sides K8).
usage: mkman.py <out.json> <deals_per_opp> <arms comma list: ctl,p1,p2> [opponent slugs comma list | all] [deal_offset]
The census used deals 00-03 (offset 0); the held-out A/B uses offset 4 (deals 04..).
Each deal is played once per arm with identical seeds/game_index; the arm is a per-job heurarm "flags" block."""
import json, sys, copy
from pathlib import Path
R = Path('/workspaces/MagicDeckTester')
tpl = json.loads((R / 'build/scratch/duel/k16_extension/manifest.json').read_text())['jobs']
out, per, arms = sys.argv[1], int(sys.argv[2]), sys.argv[3].split(',')
opps = sys.argv[4].split(',') if len(sys.argv) > 4 and sys.argv[4] != 'all' else None
off = int(sys.argv[5]) if len(sys.argv) > 5 else 0
flags = {'ctl': {'MTG_EE_LANDDROP_P1': False, 'MTG_EE_LANDDROP_P2': False},
         'p1': {'MTG_EE_LANDDROP_P1': True, 'MTG_EE_LANDDROP_P2': False},
         'p2': {'MTG_EE_LANDDROP_P1': False, 'MTG_EE_LANDDROP_P2': True}}
base = [j for j in tpl if j['name'].startswith('E315B__') and j['duel'].get('a_nc_k') == 8 and j['duel'].get('b_nc_k') == 8]
by = {}
for j in base:
    _, opp, idx = j['name'].split('__')
    if opps is not None and opp not in opps:
        continue
    by.setdefault(opp, []).append(j)
jobs = []
for opp in sorted(by):
    deals = sorted(by[opp], key=lambda j: j['name'])[off:off + per]
    assert len(deals) == per, (opp, len(deals))
    for j in deals:
        _, _, idx = j['name'].split('__')
        for arm in arms:
            k = copy.deepcopy(j)
            k['name'] = f'LD_{arm}__{opp}__{idx}'
            k['flags'] = flags[arm]
            jobs.append(k)
Path(out).write_text(json.dumps({'jobs': jobs}, indent=1))
print(f'{len(jobs)} jobs, {len(by)} opponents x {per} deals x {len(arms)} arms -> {out}')
