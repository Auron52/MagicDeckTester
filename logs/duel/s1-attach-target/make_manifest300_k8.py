#!/usr/bin/env python3
"""Freeze 300 K8 duel cases for the final S1 behavior audit."""

import copy
import hashlib
import json
from collections import defaultdict
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
SOURCE = ROOT / 'build/scratch/duel/nckK/ab/manifest2.json'
OUTPUT = ROOT / 'build/scratch/duel/s1_attach_target_validation/manifest300_k8.json'


def main():
    source_bytes = SOURCE.read_bytes()
    jobs = json.loads(source_bytes)['jobs']
    k8 = [job for job in jobs if job['name'].startswith('K8__')]
    if len(k8) != 1199 or len({job['name'] for job in k8}) != 1199:
        raise ValueError('expected 1199 distinct K8 source jobs')
    by_deck = defaultdict(list)
    for job in k8:
        if job['games'] != 1 or (job['duel']['a_nc_k'], job['duel']['b_nc_k']) != (8, 8):
            raise ValueError(f'not a one-game K8 job: {job["name"]}')
        by_deck[job['duel']['deck']].append(job)
    if len(by_deck) != 20:
        raise ValueError(f'expected 20 opponent decks, got {len(by_deck)}')

    selected = []
    for deck, deck_jobs in sorted(by_deck.items()):
        deck_jobs.sort(key=lambda job: job['name'])
        if len(deck_jobs) < 59:
            raise ValueError(f'{deck}: only {len(deck_jobs)} jobs')
        for job in deck_jobs[::4][:15]:
            chosen = copy.deepcopy(job)
            chosen['name'] = 'S1K8__' + job['name'].removeprefix('K8__')
            selected.append(chosen)
    if len(selected) != 300 or len({job['name'] for job in selected}) != 300:
        raise ValueError('selection is not 300 distinct duels')

    manifest = {'jobs': selected}
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    if OUTPUT.exists() and json.loads(OUTPUT.read_text()) != manifest:
        raise ValueError(f'refusing to replace a different manifest: {OUTPUT}')
    OUTPUT.write_text(json.dumps(manifest, indent=2) + '\n')
    print(f'300 K8 duels; 15 per 20 decks; source sha256={hashlib.sha256(source_bytes).hexdigest()}')
    print(f'manifest sha256={hashlib.sha256(OUTPUT.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
