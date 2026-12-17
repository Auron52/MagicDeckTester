#!/usr/bin/env python3
"""Reconcile the compound-seed 34-game gain control from raw wins and units."""

import hashlib
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    run = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / 'compound_early_gains34'
    meta = json.loads((run / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['compound_early_exit'] == 0
    assert meta['runner_sha256'] == sha(HERE / 'run-narrow-compound-early-gains34.py')
    assert meta['fresh_result_sha256'] == sha(FRESH / 'result.json')
    assert meta['fresh_manifest_sha256'] == sha(FRESH / 'manifest.json')
    fresh = json.loads((FRESH / 'result.json').read_text())
    gains = {(row['deck'], row['seed']): row for row in fresh['changes'] if row['delta'] < 0}
    assert len(gains) == 34
    arm = run / 'compound_early'
    jobs = json.loads((arm / 'manifest.json').read_text())['jobs']
    assert len(jobs) == 34
    rows = []
    checksums = {}
    for job in jobs:
        name = job['name']
        deck = name.split('__', 1)[1].split('_alpha_bloom_c', 1)[0]
        key = (deck, job['seed'])
        assert key in gains and job['games'] == 1 and job['game_index'] == job['seed']
        win = arm / 'wins' / (name + '.wins')
        unit = arm / 'wins' / (name + '.units')
        seed, turn, digest = win.read_text().split()
        unit_seed, units = unit.read_text().split()
        assert int(seed) == int(unit_seed) == job['seed']
        expected = gains[key]
        rows.append({'deck': deck, 'seed': job['seed'], 'win_turn': int(turn),
                     'digest': digest, 'units': int(units),
                     'a_win_turn': expected['trial_wt'], 'a_digest': expected['trial_digest']})
        checksums[name] = {'wins': sha(win), 'units': sha(unit)}
    assert len({(row['deck'], row['seed']) for row in rows}) == 34
    effective = dict(meta['flags'], MTG_MANA_WAVE_TAIL='0', MTG_MANA_WAVE_CADENCE='0',
                     MTG_MANA_COMPOUND_EARLY='1', MTG_MANA_WAVE_BURST='16',
                     MTG_MANA_WAVE_EARLY_PCT='1', MTG_BP_DEPTH_ONLY_TURN='0',
                     MTG_BP_WAVE_RESERVE_PCT='10', MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='1',
                     MTG_BP_WAVE_RESERVE_MAX_SLOTS='4')
    result = {'status': 'COMPLETE', 'source_commit': meta['source_commit'],
              'source_file_sha256': meta['source_file_sha256'],
              'binary_sha256': meta['binary_sha256'], 'manifest_sha256': sha(arm / 'manifest.json'),
              'runner_sha256': meta['runner_sha256'], 'checker_sha256': sha(Path(__file__)),
              'effective_flags': effective, 'rows': rows, 'job_checksums': checksums,
              'preserved_turns': sum(row['win_turn'] == row['a_win_turn'] for row in rows),
              'preserved_digests': sum(row['digest'] == row['a_digest'] for row in rows),
              'total_units': sum(row['units'] for row in rows)}
    assert (result['preserved_turns'], result['preserved_digests'], result['total_units']) == (34, 34, 332275)
    (run / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print('verified: 34/34 A turns and digests; 332275 units')


if __name__ == '__main__':
    main()
