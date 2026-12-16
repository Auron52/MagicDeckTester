#!/usr/bin/env python3
"""Verify every fresh A-later game against its exact depth-8 replay."""

import gzip
import hashlib
import json
import tarfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    result = json.loads((FRESH / 'result.json').read_text())
    manifest = json.loads((HERE / 'manifest.json').read_text())
    source = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    later = {(row['deck'], row['seed']): row for row in result['changes']
             if row['delta'] > 0}
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['source_tree'] == fresh_meta['source_tree'] == result['source_tree']
    assert meta['binary_sha256'] == fresh_meta['binary_sha256'] == result['binary_sha256']
    assert meta['fresh_manifest_sha256'] == sha256(FRESH / 'manifest.json')
    assert meta['manifest_sha256'] == sha256(HERE / 'manifest.json')
    assert meta['flags'] == fresh_meta['flags']
    assert len(later) == result['later_or_lost'] == len(manifest['jobs']) == meta['jobs']
    assert len({job['name'] for job in manifest['jobs']}) == len(later)
    assert f"=== BATCH done ({len(later)} jobs, {len(later)} games) ===" in (HERE / 'batch.out').read_text()
    assert '[fd-diverge]' not in gzip.open(HERE / 'batch.err.gz', 'rt').read()
    wins = {}
    with tarfile.open(HERE / 'wins.tar.gz', 'r|gz') as archive:
        for member in archive:
            assert member.isfile()
            name = Path(member.name).name
            assert name not in wins
            wins[name] = archive.extractfile(member).read().decode().splitlines()
    assert len(wins) == 2 * len(later)
    same = improved = 0
    for job in manifest['jobs']:
        deck = job['name'].split('__', 1)[1].rsplit('_alpha_bloom_c', 1)[0]
        seed = job['seed']
        row = later[deck, seed]
        assert job['name'].startswith(f'trial__{deck}_alpha_bloom_c')
        assert job['name'].endswith(f'_d8b0_{seed}')
        assert job['seed'] == job['game_index'] == seed and job['games'] == 1
        assert job['depth'] == 8 and job['budget_ms'] == 0
        assert job['ignore_play_profile'] is True and job['max_turns'] == 8
        matches = [item for item in source
                   if item['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and item['seed'] <= seed < item['seed'] + item['games']]
        assert len(matches) == 1
        assert all(job[key] == matches[0][key]
                   for key in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
        win = wins[job['name'] + '.wins'][0].split()
        units = wins[job['name'] + '.units'][0].split()
        assert win[0] == units[0] == str(seed)
        assert len(win[2]) == 16 and int(units[1]) > 0
        assert 0 < int(win[1]) <= row['old_wt']
        same += int(win[1]) == row['old_wt']
        improved += int(win[1]) < row['old_wt']
    assert (same, improved) == (8, 1)
    print(f'verified: all {len(later)} fresh A-later games recover or improve at depth 8/unlimited (8 same, 1 earlier)')


if __name__ == '__main__':
    main()
