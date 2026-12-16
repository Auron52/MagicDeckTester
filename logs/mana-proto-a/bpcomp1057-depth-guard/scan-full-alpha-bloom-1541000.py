#!/usr/bin/env python3
"""Read-only paired-row census while the alpha/Bloom held-out population runs."""

import hashlib
import json
from collections import Counter, defaultdict
from pathlib import Path


SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/full-alpha-bloom-1541000')
MANIFEST_SHA = '94100feee27cf3d47818da28cc50aa3c618d8601105c73caff3d3a442a89de2d'
BINARY_SHA = '83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39'
SOURCE_TREE = 'db5b06c86ba40786de0cadf1bd2b15f2a6492774'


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
    status = 'COMPLETE' if '=== BATCH done (13800 jobs, 138000 games) ===' in (SOURCE / 'batch.out').read_text() else 'RUNNING'
    manifest = json.loads(manifest_path.read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 13800
    by_pair = defaultdict(dict)
    complete_jobs = 0
    for job in manifest['jobs']:
        name = job['name']
        arm, rest = name.split('__', 1)
        assert arm in ('old', 'trial')
        deck, chunk_text = rest.rsplit('_alpha_bloom_c', 1)
        chunk = int(chunk_text)
        assert job['seed'] == job['game_index'] == 1541000 + 10 * chunk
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
    print(json.dumps({'status': status, 'complete_jobs': complete_jobs,
                      'complete_pairs': paired, 'paired_games': paired * 10,
                      'complete_decks': complete_decks,
                      'changes': sorted(changes, key=lambda row: (row['deck'], row['seed'])),
                      'later_or_lost': sorted((row for row in changes if row['delta'] > 0),
                                              key=lambda row: (row['deck'], row['seed']))},
                     sort_keys=True))


if __name__ == '__main__':
    main()
