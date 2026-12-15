#!/usr/bin/env python3
"""Read-only paired-row census while the sixth held-out population runs."""

import hashlib
import json
from collections import Counter, defaultdict
from pathlib import Path


SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/bpcomp1057dg-full-shipped-1534000')
MANIFEST_SHA = '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def rows(path, width, seeds):
    if not path.exists():
        return None
    lines = path.read_text().splitlines()
    if len(lines) != 10:
        return None  # A writer may still have this job open.
    result = {}
    for line in lines:
        fields = line.split()
        assert len(fields) == width, (path, line)
        seed = int(fields[0])
        assert seed not in result
        result[seed] = fields[1:]
    assert set(result) == seeds, path
    return result


def main():
    manifest_path = SOURCE / 'manifest.json'
    assert hashlib.sha256(manifest_path.read_bytes()).hexdigest() == MANIFEST_SHA
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] in ('RUNNING', 'RUNNING_RESUME', 'ENGINE_COMPLETE', 'COMPLETE')
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['seed_base'] == 1534000 and meta['games_per_arm'] == 1000
    manifest = json.loads(manifest_path.read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 13800
    by_pair = defaultdict(dict)
    complete_jobs = 0
    for job in manifest['jobs']:
        name = job['name']
        arm, rest = name.split('__', 1)
        assert arm in ('old', 'trial')
        deck, chunk_text = rest.rsplit('_fresh_c', 1)
        chunk = int(chunk_text)
        assert job['seed'] == job['game_index'] == 1534000 + 10 * chunk
        assert job['games'] == 10 and 0 <= chunk < 100
        seeds = set(range(job['seed'], job['seed'] + 10))
        wins = rows(SOURCE / 'wins' / (name + '.wins'), 3, seeds)
        units = rows(SOURCE / 'wins' / (name + '.units'), 2, seeds)
        if wins is None or units is None:
            continue
        complete_jobs += 1
        by_pair[(deck, chunk)][arm] = {
            seed: (int(wins[seed][0]), wins[seed][1], int(units[seed][0]))
            for seed in seeds}
    changes = []
    pair_counts = Counter()
    deck_delta = Counter()
    score = lambda wt: wt if wt > 0 else 9
    for (deck, chunk), arms in by_pair.items():
        if set(arms) != {'old', 'trial'}:
            continue
        pair_counts[deck] += 1
        old, trial = arms['old'], arms['trial']
        assert set(old) == set(trial)
        for seed in old:
            old_wt, trial_wt = old[seed][0], trial[seed][0]
            delta = score(trial_wt) - score(old_wt)
            deck_delta[deck] += delta
            if delta:
                changes.append({'deck': deck, 'seed': seed, 'old_wt': old_wt,
                                'trial_wt': trial_wt, 'delta': delta,
                                'kind': ('recovered' if old_wt <= 0 < trial_wt else
                                         'lost' if trial_wt <= 0 < old_wt else
                                         'earlier' if delta < 0 else 'later')})
    paired = sum(pair_counts.values())
    complete_decks = {deck: {'paired_seeds': 1000, 'turn_sum_delta': deck_delta[deck]}
                      for deck, chunks in pair_counts.items() if chunks == 100}
    print(json.dumps({'status': meta['status'], 'complete_jobs': complete_jobs,
                      'complete_pairs': paired, 'paired_games': paired * 10,
                      'complete_decks': complete_decks,
                      'changes': sorted(changes, key=lambda row: (row['deck'], row['seed'])),
                      'later_or_lost': sorted((row for row in changes if row['delta'] > 0),
                                              key=lambda row: (row['deck'], row['seed']))},
                     sort_keys=True))


if __name__ == '__main__':
    main()
