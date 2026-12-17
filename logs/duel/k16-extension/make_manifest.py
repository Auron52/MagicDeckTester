#!/usr/bin/env python3
"""Prepare 15 new matched K8/K16 deals per opponent in one pooled batch."""
import copy
import hashlib
import json
import random
from collections import defaultdict
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/build/scratch/duel')
PILOT = ROOT / 'k16_independent/base/manifest.json'
POOL = ROOT / 'nckK/ab/manifest2.json'
OUT = ROOT / 'k16_extension/manifest.json'
PILOT_SHA = '451c64eb9944f2d1ba97ae41c2a0966a14132d1796d6cd195b6ee9dd61ee6bf0'
POOL_SHA = 'd8e373d386ca97fc94d30a87a7e1ade36eb0acaa0f0ee29565e8297b89d9a49e'


def load(path):
    return json.loads(path.read_text())['jobs']


def deal(job):
    return (job['seed'], job['game_index'], job['duel']['seed'], job['duel']['game_index'])


def main():
    assert hashlib.sha256(PILOT.read_bytes()).hexdigest() == PILOT_SHA
    assert hashlib.sha256(POOL.read_bytes()).hexdigest() == POOL_SHA
    pilot = load(PILOT)
    assert len(pilot) == 105
    templates = defaultdict(list)
    for job in pilot:
        templates[job['duel']['deck']].append(job)
    assert len(templates) == 21 and {len(v) for v in templates.values()} == {5}
    seen = {deck: {deal(j) for j in js} for deck, js in templates.items()}
    pool = defaultdict(list)
    for job in load(POOL):
        deck = job['duel']['deck']
        if job['name'].startswith('K8__') and deck in templates and deal(job) not in seen[deck]:
            pool[deck].append(job)
    rng = random.Random(20261216)
    pairs = []
    for deck in sorted(templates):
        sample = pool[deck]
        if Path(deck).stem == 'Mill':
            sample = []
            for i in range(15):
                job = copy.deepcopy(templates[deck][0])
                job['seed'], job['game_index'] = 8200201 + i, 200 + i
                job['duel']['seed'], job['duel']['game_index'] = 8100021 + i, 20 + i
                sample.append(job)
        else:
            assert len(sample) >= 15, (deck, len(sample))
            sample = rng.sample(sample, 15)
        assert len({deal(j) for j in sample}) == 15
        assert not ({deal(j) for j in sample} & seen[deck])
        for i, source in enumerate(sample):
            stem = f'{Path(deck).stem.lower().replace(" ", "_")}__{i:02d}'
            base = copy.deepcopy(templates[deck][0])
            base['name'] = f'E315B__{stem}'
            base['seed'], base['game_index'] = source['seed'], source['game_index']
            base['duel']['seed'] = source['duel']['seed']
            base['duel']['game_index'] = source['duel']['game_index']
            base['duel']['a_nc_k'] = 8
            base['duel']['b_nc_k'] = 8
            high = copy.deepcopy(base)
            high['name'] = f'E315H__{stem}'
            high['duel']['a_nc_k'] = 16
            pairs.extend((base, high))
    assert len(pairs) == 630 and len({j['name'] for j in pairs}) == 630
    assert {len([j for j in pairs if j['duel']['deck'] == deck]) for deck in templates} == {30}
    OUT.write_text(json.dumps({'jobs': pairs}, indent=2) + '\n')
    print(f'{OUT}: {len(pairs)} jobs, 315 matched new deals, SHA256={hashlib.sha256(OUT.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    main()
