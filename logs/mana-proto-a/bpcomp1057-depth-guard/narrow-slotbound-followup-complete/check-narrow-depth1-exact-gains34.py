#!/usr/bin/env python3
"""Reconcile 34 completed exact gain replays by (deck, seed)."""

import hashlib
import json
import re
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FRESH = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete'
ORIGINAL = ROOT / 'narrow-original-unlimited-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-exact-gains34')
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'
PRINTED = re.compile(r'^([^:]+): played=1 .*? units=(\d+) cpu=(\d+)(?: .*)?$')


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not (OUT / 'result.json').exists()
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['source_tree'] == TREE and meta['jobs'] == 34
    manifest = OUT / 'manifest.json'
    assert sha(manifest) == meta['manifest_sha256']
    jobs = json.loads(manifest.read_text())['jobs']
    assert len(jobs) == 34 and len({j['name'] for j in jobs}) == 34
    gains = [row for row in json.loads((FRESH / 'result.json').read_text())['changes'] if row['delta'] < 0]
    assert len(gains) == 34
    gain_by_key = {(row['deck'], row['seed']): row for row in gains}
    assert len(gain_by_key) == 34
    original_exact = {}
    for group in ('non_alchemist', 'alchemist'):
        for path in (ORIGINAL / group / 'wins').glob('*.wins'):
            deck = path.stem.split('__', 1)[1].split('_alpha_bloom_c', 1)[0]
            seed, turn, digest = path.read_text().split()
            key = (deck, int(seed))
            assert key not in original_exact
            original_exact[key] = {'wt': int(turn), 'digest': digest}
    assert set(original_exact) == set(gain_by_key)
    printed = {}
    batch = (OUT / 'batch.out').read_text()
    assert '=== BATCH done (34 jobs, 34 games) ===' in batch
    for line in batch.splitlines():
        if match := PRINTED.fullmatch(line):
            name = match[1]
            assert name not in printed
            printed[name] = {'units': int(match[2]), 'cpu_ms': int(match[3])}
    assert set(printed) == {job['name'] for job in jobs}
    rows = []
    checksums = {}
    for job in jobs:
        assert job['games'] == 1 and job['depth'] == 8 and job['budget_ms'] == 0
        assert job['ignore_play_profile'] is True
        name = job['name']
        deck = name.split('__', 1)[1].rsplit('_', 2)[0]
        key = (deck, job['seed'])
        gain = gain_by_key[key]
        assert job['game_index'] == job['seed']
        win_path = OUT / 'wins' / (name + '.wins')
        unit_path = OUT / 'wins' / (name + '.units')
        seed, turn, digest = win_path.read_text().split()
        unit_seed, units = unit_path.read_text().split()
        assert int(seed) == int(unit_seed) == job['seed']
        assert int(units) == printed[name]['units']
        rows.append({'deck': deck, 'seed': job['seed'],
                     'play_a_wt': gain['trial_wt'], 'play_a_digest': gain['trial_digest'],
                     'original_exact': original_exact[key],
                     'candidate_exact': {'wt': int(turn), 'digest': digest, 'units': int(units)},
                     'cpu_ms': printed[name]['cpu_ms']})
        checksums[name] = {'wins': sha(win_path), 'units': sha(unit_path)}
    result = {'status': 'COMPLETE', 'source_tree': TREE,
              'binary_sha256': meta['binary_sha256'], 'manifest_sha256': sha(manifest),
              'launch_runner_sha256': meta['runner_sha256'], 'checker_sha256': sha(Path(__file__)),
              'rows': rows, 'job_checksums': checksums,
              'candidate_keeps_play_turn': sum(0 < row['candidate_exact']['wt'] <= row['play_a_wt'] for row in rows),
              'candidate_beats_original_exact': sum(row['candidate_exact']['wt'] > 0 and
                   (row['original_exact']['wt'] <= 0 or row['candidate_exact']['wt'] < row['original_exact']['wt'])
                   for row in rows)}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print('keeps_play_turn', result['candidate_keeps_play_turn'],
          'beats_original_exact', result['candidate_beats_original_exact'])
    print('mismatches', [(row['deck'], row['seed'], row['play_a_wt'], row['candidate_exact']['wt'])
          for row in rows if not 0 < row['candidate_exact']['wt'] <= row['play_a_wt']])


if __name__ == '__main__':
    main()
