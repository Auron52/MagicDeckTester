#!/usr/bin/env python3
"""The release's CPU table: ONE pooled manifest, six decks x GAMES games (seed 9740001, 10-game chunks, arms interleaved):
`off` (MTG_LINE_PAYER_LIFE=0) and `on` (default). Job names <deck>__<arm>__c<chunk>. usage: make_cpu_manifest.py OUT.json [GAMES]"""
import json, sys
S3 = '/workspaces/MagicDeckTester/build/scratch/payer-life3'
base = {}
for f in ('screen2.json', 'ab.json'):
    for j in json.load(open(f'{S3}/{f}'))['jobs']:
        k = j['name'].split('__')[0]
        base.setdefault(k, {x: j[x] for x in ('deck', 'profile', 'max_turns') if x in j})
ARMS = {'off': {'MTG_LINE_PAYER_LIFE': False}, 'on': {'MTG_LINE_PAYER_LIFE': True}}
CPU = ['melira_pod', 'eldrazi_displacer_flicker', 'selesnya_lifegain', 'fungus', 'cmc_burn', 'elves']   # heavy first
games = int(sys.argv[2]) if len(sys.argv) > 2 else 300
jobs = []
for c in range(0, games, 10):
    for k in CPU:
        for arm in ('off', 'on'):
            j = dict(base[k]); j.update(name=f'{k}__{arm}__c{c:03d}', games=10, seed=9740001 + c, game_index=c, flags=ARMS[arm])
            jobs.append(j)
json.dump({'jobs': jobs}, open(sys.argv[1], 'w'), indent=1)
print(len(jobs), 'jobs')
