#!/usr/bin/env python3
"""Verify the first priced-stream focused and A-gain same-binary comparisons."""

import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
HYDRAS = HERE.parent / 'bp-wave-balanced-positive-hydras1541284-pgo-complete'
GOBLINS = HERE.parent / 'bp-wave-balanced-positive-goblins1526322-complete'
TREE = '0efb95cf62027ebe0f631d340ad0cfea08e9778c'
EXPECTED_FOCUS = {
    ('StorageLands', 1542271): (6, '699575d473fd57ca', 53978),
    ('StorageLands', 1542473): (6, 'cbf48f3bec04f8a2', 32090),
    ('Hydras', 1541284): (7, '5caf0d1c9843aa2f', 77389),
    ('Goblins', 1526322): (4, '123984371a199488', 109782),
    ('EldraziDisplacerFlicker', 1542488): (3, '95cce60d132babd5', 650),
    ('Elves', 1542919): (3, 'eeb1f059eee06ee1', 521),
}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_arm(folder, label, expected_n):
    jobs = json.loads((folder / label / 'manifest.json').read_text())['jobs']
    assert len(jobs) == expected_n and len({job['name'] for job in jobs}) == expected_n
    assert f'=== BATCH done ({expected_n} jobs, {expected_n} games) ===' in (folder / label / 'batch.out').read_text()
    assert '[fd-diverge]' not in (folder / label / 'batch.err').read_text()
    names = {p.name for p in (folder / label / 'wins').iterdir()}
    assert names == {job['name'] + ext for job in jobs for ext in ('.wins', '.units')}
    rows = {}
    for job in jobs:
        stem = job['name'].split('__', 1)[1].rsplit('_', 1)[0]
        if '_alpha_bloom_c' in stem:
            deck = stem.split('_alpha_bloom_c', 1)[0]
        else:
            assert stem.startswith('Goblins_fresh_c')
            deck = 'Goblins'  # its source job uses the published fresh_c name
        seed = job['seed']
        assert job['name'].startswith(label + '__')
        assert job['name'].endswith('_' + str(seed))
        assert job['seed'] == job['game_index'] == seed and job['games'] == 1
        assert job['flags'].get('MTG_MANA_SOLVER_AUGMENT') is True
        w = (folder / label / 'wins' / (job['name'] + '.wins')).read_text().split()
        u = (folder / label / 'wins' / (job['name'] + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2
        assert w[0] == u[0] == str(seed) and len(w[2]) == 16 and int(u[1]) > 0
        assert (deck, seed) not in rows
        rows[deck, seed] = (int(w[1]), w[2], int(u[1]))
    return rows


def main():
    metas = {}
    for label in ('focused', 'gains'):
        folder = HERE / label
        meta = json.loads((folder / 'meta.json').read_text())
        metas[label] = meta
        assert meta['status'] == 'ENGINE_COMPLETE'
        assert meta['base_exit'] == meta['stream_exit'] == 0
        assert meta['source_tree'] == TREE
        assert meta['runner_sha256'] == sha256(HERE / (label + '-runner.py'))
        assert meta['fresh_manifest_sha256'] == sha256(FRESH / 'manifest.json')
        assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '0'
        assert meta['flags']['MTG_RSS_CAP_GB'] == '12'
        assert meta['workers'] == 2
    assert metas['focused']['binary_sha256'] == metas['gains']['binary_sha256']
    assert metas['focused']['source_commit'] == metas['gains']['source_commit']
    assert metas['focused']['flags'] == metas['gains']['flags']
    assert metas['focused']['hydras_manifest_sha256'] == sha256(HYDRAS / 'manifest.json')
    assert metas['focused']['goblins_manifest_sha256'] == sha256(GOBLINS / 'manifest.json')
    assert metas['gains']['fresh_result_sha256'] == sha256(FRESH / 'result.json')

    focus_base = read_arm(HERE / 'focused', 'base', 6)
    focus_stream = read_arm(HERE / 'focused', 'stream', 6)
    assert focus_base == EXPECTED_FOCUS
    assert set(focus_stream) == set(focus_base)
    assert all(focus_stream[k][:2] == focus_base[k][:2] for k in focus_base)
    assert {k for k in focus_base if focus_stream[k] != focus_base[k]} == {
        ('EldraziDisplacerFlicker', 1542488), ('Elves', 1542919)}
    assert focus_stream['EldraziDisplacerFlicker', 1542488][2] == 651
    assert focus_stream['Elves', 1542919][2] == 567

    gain_base = read_arm(HERE / 'gains', 'base', 34)
    gain_stream = read_arm(HERE / 'gains', 'stream', 34)
    result = json.loads((FRESH / 'result.json').read_text())
    earlier = {(row['deck'], row['seed']): row for row in result['changes'] if row['delta'] < 0}
    assert len(earlier) == result['earlier'] == 34
    assert set(gain_base) == set(gain_stream) == set(earlier)
    assert all(gain_base[k][0] == gain_stream[k][0] for k in earlier)
    assert {k for k, row in earlier.items() if gain_base[k][0] != row['trial_wt']} == {
        ('BloodSun', 1542373)}
    assert gain_base['BloodSun', 1542373][0] == 7
    assert sum(gain_base[k][1] == row['trial_digest'] for k, row in earlier.items()) == 33
    assert sum(gain_stream[k][1] == row['trial_digest'] for k, row in earlier.items()) == 32
    changed = {k for k in earlier if gain_base[k] != gain_stream[k]}
    digest_changed = {k for k in earlier if gain_base[k][1] != gain_stream[k][1]}
    assert len(changed) == 15
    assert digest_changed == {('Bruna', 1542114)}
    assert sum(v[2] for v in gain_base.values()) == 283254
    assert sum(v[2] for v in gain_stream.values()) == 283213

    blood = HERE / 'bloodsun_reserve'
    bm = json.loads((blood / 'meta.json').read_text())
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    assert bm['status'] == 'ENGINE_COMPLETE'
    assert bm['reserve0_exit'] == bm['reserve10_exit'] == 0
    assert bm['source_tree'] == fresh_meta['source_tree']
    assert bm['binary_sha256'] == fresh_meta['binary_sha256']
    assert bm['runner_sha256'] == sha256(HERE / 'bloodsun_reserve-runner.py')
    assert bm['fresh_manifest_sha256'] == sha256(FRESH / 'manifest.json')
    assert bm['seed'] == 1542373 and bm['workers'] == 1
    assert bm['flags']['MTG_RSS_CAP_GB'] == '12'
    blood_rows = {}
    for label in ('reserve0', 'reserve10'):
        group = blood / label
        jobs = json.loads((group / 'manifest.json').read_text())['jobs']
        assert len(jobs) == 1 and jobs[0]['seed'] == jobs[0]['game_index'] == 1542373
        assert jobs[0]['flags'].get('MTG_MANA_SOLVER_AUGMENT') is True
        assert '=== BATCH done (1 jobs, 1 games) ===' in (group / 'batch.out').read_text()
        assert '[fd-diverge]' not in (group / 'batch.err').read_text()
        name = jobs[0]['name']
        w = (group / 'wins' / (name + '.wins')).read_text().split()
        u = (group / 'wins' / (name + '.units')).read_text().split()
        assert w[0] == u[0] == '1542373'
        blood_rows[label] = (int(w[1]), w[2], int(u[1]))
    assert blood_rows == {
        'reserve0': (7, '22041ec1452e1bdb', 75426),
        'reserve10': (6, '42fd91ddb226de5c', 124447)}
    assert blood_rows['reserve0'][:2] == gain_base['BloodSun', 1542373][:2]
    assert blood_rows['reserve10'][:2] == (
        earlier['BloodSun', 1542373]['trial_wt'], earlier['BloodSun', 1542373]['trial_digest'])
    print('verified: 6 focused win turns exact; stream preserves all 34 baseline win turns; '
          'same-binary reserve ablation restores Blood Sun T6; Hydras T7 and Goblins T4 unchanged; '
          'one same-turn digest change')


if __name__ == '__main__':
    main()
