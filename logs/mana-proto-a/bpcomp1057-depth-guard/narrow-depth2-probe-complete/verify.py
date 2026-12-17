#!/usr/bin/env python3
"""Verify the same-binary depth-one/depth-two breakpoint probe."""

import hashlib
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
HYDRAS = HERE.parent / 'bp-wave-balanced-positive-hydras1541284-pgo-complete'
GOBLINS = HERE.parent / 'bp-wave-balanced-positive-goblins1526322-complete'
FOCUS = {
    ('Hydras', 1541284): (7, 7, '5caf0d1c9843aa2f', 77389, 90486),
    ('StorageLands', 1542271): (6, 6, '699575d473fd57ca', 53978, 57283),
    ('StorageLands', 1542473): (6, 6, 'cbf48f3bec04f8a2', 32090, 35110),
    ('BloodSun', 1542373): (7, 7, '22041ec1452e1bdb', 75426, 86785),
    ('Goblins', 1526322): (4, 3, None, 109782, 1800),
    ('EldraziDisplacerFlicker', 1542488): (3, 3, '95cce60d132babd5', 650, 739),
    ('Elves', 1542919): (3, 3, 'eeb1f059eee06ee1', 521, 552),
}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_arm(folder, label, expected_n):
    jobs = json.loads((folder / label / 'manifest.json').read_text())['jobs']
    assert len(jobs) == expected_n and len({j['name'] for j in jobs}) == expected_n
    out = (folder / label / 'batch.out').read_text()
    assert f'=== BATCH done ({expected_n} jobs, {expected_n} games) ===' in out
    assert '[fd-diverge]' not in (folder / label / 'batch.err').read_text()
    cpu = [int(x) for x in re.findall(r' cpu=(\d+)', out)]
    assert len(cpu) == expected_n
    names = {p.name for p in (folder / label / 'wins').iterdir()}
    assert names == {j['name'] + ext for j in jobs for ext in ('.wins', '.units')}
    rows = {}
    for j in jobs:
        stem = j['name'].split('__', 1)[1].rsplit('_', 1)[0]
        deck = stem.split('_alpha_bloom_c', 1)[0] if '_alpha_bloom_c' in stem else 'Goblins'
        if deck == 'Goblins':
            assert stem.startswith('Goblins_fresh_c')
        seed = j['seed']
        assert j['name'].startswith(label + '__') and j['name'].endswith('_' + str(seed))
        assert j['seed'] == j['game_index'] == seed and j['games'] == 1
        assert j['flags'].get('MTG_MANA_SOLVER_AUGMENT') is True
        w = (folder / label / 'wins' / (j['name'] + '.wins')).read_text().split()
        u = (folder / label / 'wins' / (j['name'] + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2
        assert w[0] == u[0] == str(seed) and len(w[2]) == 16 and int(u[1]) > 0
        assert (deck, seed) not in rows
        rows[deck, seed] = (int(w[1]), w[2], int(u[1]))
    return rows, sum(cpu)


def main():
    metas = {}
    for name in ('focused', 'gains'):
        folder = HERE / name
        meta = json.loads((folder / 'meta.json').read_text())
        metas[name] = meta
        assert meta['status'] == 'ENGINE_COMPLETE'
        assert meta['depth1_exit'] == meta['depth2_exit'] == 0
        assert meta['source_tree'] == json.loads((FRESH / 'meta.json').read_text())['source_tree']
        assert meta['binary_sha256'] == json.loads((FRESH / 'meta.json').read_text())['binary_sha256']
        assert meta['runner_sha256'] == sha256(HERE / f'narrow-depth2-{name}.py')
        assert meta['fresh_manifest_sha256'] == sha256(FRESH / 'manifest.json')
        assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '0'
        assert meta['flags']['MTG_RSS_CAP_GB'] == '12'
        assert meta['workers'] == 2
    assert metas['focused']['flags'] == metas['gains']['flags']
    assert metas['focused']['hydras_manifest_sha256'] == sha256(HYDRAS / 'manifest.json')
    assert metas['focused']['goblins_manifest_sha256'] == sha256(GOBLINS / 'manifest.json')
    assert metas['gains']['fresh_result_sha256'] == sha256(FRESH / 'result.json')
    f1, f1_cpu = read_arm(HERE / 'focused', 'depth1', 7)
    f2, f2_cpu = read_arm(HERE / 'focused', 'depth2', 7)
    assert set(f1) == set(f2) == set(FOCUS)
    for key, (w1, w2, digest, u1, u2) in FOCUS.items():
        assert (f1[key][0], f2[key][0], f1[key][2], f2[key][2]) == (w1, w2, u1, u2)
        if digest is not None:
            assert f1[key][1] == f2[key][1] == digest
    assert f1['Goblins', 1526322][1] == '123984371a199488'
    assert f2['Goblins', 1526322][1] == '34b1c87e556b9bf2'
    assert (f1_cpu, f2_cpu) == (4768, 4523)

    g1, g1_cpu = read_arm(HERE / 'gains', 'depth1', 34)
    g2, g2_cpu = read_arm(HERE / 'gains', 'depth2', 34)
    result = json.loads((FRESH / 'result.json').read_text())
    earlier = {(r['deck'], r['seed']): r for r in result['changes'] if r['delta'] < 0}
    assert len(earlier) == result['earlier'] == 34
    assert set(g1) == set(g2) == set(earlier)
    assert all(g1[k][:2] == g2[k][:2] for k in earlier)
    assert {k for k, r in earlier.items() if g1[k][0] != r['trial_wt']} == {('BloodSun', 1542373)}
    assert {k for k, r in earlier.items() if g1[k][1] != r['trial_digest']} == {('BloodSun', 1542373)}
    assert sum(g1[k][2] != g2[k][2] for k in earlier) == 26
    assert (sum(v[2] for v in g1.values()), sum(v[2] for v in g2.values())) == (283254, 320095)
    assert (g1_cpu, g2_cpu) == (8652, 9032)
    print('verified: depth 2 restores published Goblins T3, retains 34 baseline gain turns; '
          'Hydras and Blood Sun remain T7; gain-sweep units +13.0%')


if __name__ == '__main__':
    main()
