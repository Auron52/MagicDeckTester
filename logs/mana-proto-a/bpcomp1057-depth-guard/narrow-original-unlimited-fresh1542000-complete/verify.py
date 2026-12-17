#!/usr/bin/env python3
"""Verify the original-arm depth-8 inventory of all fresh A-earlier games."""

import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    result = json.loads((FRESH / 'result.json').read_text())
    source_jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    assert meta['status'] == 'ENGINE_COMPLETE'
    assert meta['source_tree'] == fresh_meta['source_tree'] == result['source_tree']
    assert meta['binary_sha256'] == fresh_meta['binary_sha256'] == result['binary_sha256']
    assert meta['fresh_manifest_sha256'] == sha256(FRESH / 'manifest.json')
    assert meta['fresh_result_sha256'] == sha256(FRESH / 'result.json')
    assert meta['runner_sha256'] == sha256(HERE / 'runner.py')
    assert meta['flags'] == fresh_meta['flags']
    earlier = {(row['deck'], row['seed']): row for row in result['changes']
               if row['delta'] < 0}
    assert len(earlier) == result['earlier'] == meta['jobs'] == 34
    counted = set()
    unique = recoverable = 0
    by_deck = {}
    for label, expected_workers in [('non_alchemist', 8), ('alchemist', 2)]:
        group = HERE / label
        info = json.loads((group / 'meta.json').read_text())
        jobs = json.loads((group / 'manifest.json').read_text())['jobs']
        assert info['status'] == 'ENGINE_COMPLETE' and info['engine_exit'] == 0
        assert info['source_tree'] == meta['source_tree']
        assert info['binary_sha256'] == meta['binary_sha256']
        assert info['flags'] == meta['flags']
        assert info['workers'] == expected_workers and info['jobs'] == len(jobs)
        assert info['manifest_sha256'] == sha256(group / 'manifest.json')
        assert f"=== BATCH done ({len(jobs)} jobs, {len(jobs)} games) ===" in (group / 'batch.out').read_text()
        assert '[fd-diverge]' not in (group / 'batch.err').read_text()
        names = {p.name for p in (group / 'wins').iterdir()}
        assert names == {job['name'] + suffix for job in jobs for suffix in ('.wins', '.units')}
        for job in jobs:
            deck = job['name'].split('__', 1)[1].rsplit('_alpha_bloom_c', 1)[0]
            seed = job['seed']
            row = earlier[deck, seed]
            assert (deck, seed) not in counted
            counted.add((deck, seed))
            assert job['name'].startswith(f'old__{deck}_alpha_bloom_c')
            assert job['name'].endswith(f'_d8b0_{seed}')
            assert job['seed'] == job['game_index'] == seed and job['games'] == 1
            assert job['depth'] == 8 and job['budget_ms'] == 0
            assert job['ignore_play_profile'] is True and job['max_turns'] == 8
            matches = [item for item in source_jobs
                       if item['name'].startswith(f'old__{deck}_alpha_bloom_c')
                       and item['seed'] <= seed < item['seed'] + item['games']]
            assert len(matches) == 1
            assert all(job[key] == matches[0][key]
                       for key in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
            win = (group / 'wins' / (job['name'] + '.wins')).read_text().split()
            units = (group / 'wins' / (job['name'] + '.units')).read_text().split()
            assert win[0] == units[0] == str(seed)
            assert len(win) == 3 and len(win[2]) == 16 and len(units) == 2
            assert int(units[1]) > 0
            old_d8 = int(win[1])
            is_unique = old_d8 <= 0 or old_d8 > row['trial_wt']
            unique += is_unique
            recoverable += not is_unique
            deck_count = by_deck.setdefault(deck, {'unique': 0, 'recoverable': 0})
            deck_count['unique' if is_unique else 'recoverable'] += 1
    assert counted == set(earlier)
    assert unique + recoverable == 34
    print(json.dumps({'A_unique_at_d8': unique, 'original_recovers_at_d8': recoverable,
                      'by_deck': by_deck}, indent=2, sort_keys=True))


if __name__ == '__main__':
    main()
