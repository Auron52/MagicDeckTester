#!/usr/bin/env python3
"""Verify isolated Hydras, Storage and Blood Sun reserve/wave traces."""

import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
HYDRAS = HERE.parent / 'bp-wave-balanced-positive-hydras1541284-pgo-complete'
EXPECTED = {
    ('Hydras', 1541284): {
        'win': (6, '912008e578e5db59', 76366),
        'cut': '[bp-wave-reserve] T6 d1 used=16868 remaining=1132 scanned=75/78 known=10',
        'wave': '[fsw-wave-win-units] T6 d1 used=17254 node=11696 choice=0 at=1'},
    ('StorageLands', 1542271): {
        'win': (7, '3a410d6d9d372067', 91246),
        'cut': '[bp-wave-reserve] T2 d1 used=17842 remaining=158 scanned=83/85 known=10',
        'wave': None},
    ('BloodSun', 1542373): {
        'win': (6, '42fd91ddb226de5c', 124447),
        'cut': '[bp-wave-reserve] T1 d1 used=17118 remaining=882 scanned=31/32 known=4',
        'wave': None},
}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    meta = json.loads((HERE / 'separate/meta.json').read_text())
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    source_jobs = [j for source in (FRESH, HYDRAS)
                   for j in json.loads((source / 'manifest.json').read_text())['jobs']]
    assert meta['status'] == 'ENGINE_COMPLETE'
    assert meta['source_tree'] == fresh_meta['source_tree']
    assert meta['binary_sha256'] == fresh_meta['binary_sha256']
    assert meta['fresh_manifest_sha256'] == sha256(FRESH / 'manifest.json')
    assert meta['hydras_manifest_sha256'] == sha256(HYDRAS / 'manifest.json')
    assert meta['runner_sha256'] == sha256(HERE / 'runner.py')
    assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '10'
    assert meta['flags']['MTG_BP_WAVE_RESERVE_TRACE'] == '1'
    assert meta['flags']['MTG_FSW_WAVE_WIN_UNITS'] == '1'
    assert meta['flags']['MTG_FSW_TURN'] == '6'
    assert meta['workers'] == 1
    assert [tuple(t) for t in meta['targets']] == list(EXPECTED)
    for (deck, seed), wanted in EXPECTED.items():
        group = HERE / 'separate' / f'{deck}_{seed}'
        jobs = json.loads((group / 'manifest.json').read_text())['jobs']
        assert len(jobs) == 1
        job = jobs[0]
        assert job['name'] == f'trace__{deck}_{seed}'
        assert job['seed'] == job['game_index'] == seed and job['games'] == 1
        assert job['flags'].get('MTG_MANA_SOLVER_AUGMENT') is True
        matches = [j for j in source_jobs if j['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(matches) == 1
        assert all(job[k] == matches[0][k] for k in
                   ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
        assert meta[f'{deck}_{seed}_exit'] == 0
        assert '=== BATCH done (1 jobs, 1 games) ===' in (group / 'batch.out').read_text()
        err = (group / 'batch.err').read_text()
        assert '[fd-diverge]' not in err
        cuts = [line for line in err.splitlines() if '[bp-wave-reserve]' in line]
        waves = [line for line in err.splitlines() if '[fsw-wave-win-units]' in line]
        assert cuts == [wanted['cut']]
        assert waves == ([] if wanted['wave'] is None else [wanted['wave']])
        win = (group / 'wins' / (job['name'] + '.wins')).read_text().split()
        units = (group / 'wins' / (job['name'] + '.units')).read_text().split()
        assert win[0] == units[0] == str(seed)
        assert (int(win[1]), win[2], int(units[1])) == wanted['win']
    print('verified: one reserve cut per witness; Hydras T6 wave win 386 units after its cut')


if __name__ == '__main__':
    main()
