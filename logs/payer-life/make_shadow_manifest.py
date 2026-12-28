#!/usr/bin/env python3
"""The payment-level shadow (MTG_LINE_PAYER_LIFE_SHADOW): ONE pooled manifest for the identity sample and the CPU table.
  identity: the 51 suite decks x 40 games (seed 8800001), arms `noshadow` (release on, shadow off) and `shadow` (default)
  cpu:      six decks x 300 games (seed 9740001, 10-game chunks, arms interleaved), arms `off` (release off), `noshadow`,
            `shadow`; the three cost decks' 300 games are also their 300-game identity sample.
Job names <deck>__<arm>__<part><chunk>. usage: make_shadow_manifest.py OUT.json"""
import json, sys
S3 = '/workspaces/MagicDeckTester/build/scratch/payer-life3'
base = {}
for f in ('screen2.json', 'ab.json'):
    for j in json.load(open(f'{S3}/{f}'))['jobs']:
        k = j['name'].split('__')[0]
        base.setdefault(k, {x: j[x] for x in ('deck', 'profile', 'max_turns') if x in j})
assert len(base) == 51, len(base)
ARMS = {'off': {'MTG_LINE_PAYER_LIFE': False}, 'noshadow': {'MTG_LINE_PAYER_LIFE_SHADOW': False}, 'shadow': {'MTG_LINE_PAYER_LIFE_SHADOW': True}}
CPU = ['selesnya_lifegain', 'cmc_burn', 'fungus', 'eldrazi_displacer_flicker', 'melira_pod', 'elves']
jobs = []
def job(k, arm, part, c, games, seed):
    j = dict(base[k]); j.update(name=f'{k}__{arm}__{part}{c:03d}', games=games, seed=seed, game_index=c)
    if ARMS[arm]:
        j['flags'] = ARMS[arm]
    jobs.append(j)
for c in range(0, 300, 10):          # CPU part first: the heavy identity decks then fill the tail
    for k in CPU:
        for arm in ('off', 'noshadow', 'shadow'):
            job(k, arm, 'c', c, 10, 9740001 + c)
for k in sorted(base):
    for arm in ('noshadow', 'shadow'):
        job(k, arm, 'i', 0, 40, 8800001)
json.dump({'jobs': jobs}, open(sys.argv[1], 'w'), indent=1)
print(len(jobs), 'jobs')
