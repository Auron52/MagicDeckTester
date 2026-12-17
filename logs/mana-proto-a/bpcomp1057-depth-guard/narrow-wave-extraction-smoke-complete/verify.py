#!/usr/bin/env python3
"""Verify the behavior-neutral deferred-wave scorer extraction smoke."""

import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE_MANIFEST = HERE.parent / 'narrow-depth2-probe-complete/focused/depth1/manifest.json'
FRESH_META = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json'
EXPECTED = {
    'reserve0': {
        ('Hydras', 1541284): (7, '5caf0d1c9843aa2f', 77389),
        ('StorageLands', 1542271): (6, '699575d473fd57ca', 53978),
        ('StorageLands', 1542473): (6, 'cbf48f3bec04f8a2', 32090),
        ('BloodSun', 1542373): (7, '22041ec1452e1bdb', 75426),
        ('Goblins', 1526322): (4, '123984371a199488', 109782),
        ('EldraziDisplacerFlicker', 1542488): (3, '95cce60d132babd5', 650),
        ('Elves', 1542919): (3, 'eeb1f059eee06ee1', 521)},
    'reserve10': {
        ('Hydras', 1541284): (6, '912008e578e5db59', 76366),
        ('StorageLands', 1542271): (7, '3a410d6d9d372067', 91246),
        ('BloodSun', 1542373): (6, '42fd91ddb226de5c', 124447),
        ('Goblins', 1526322): (4, '123984371a199488', 109782)},
}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def deck_of(job):
    stem = job['name'].split('__', 1)[1]
    return stem.split('_alpha_bloom_c', 1)[0] if '_alpha_bloom_c' in stem else 'Goblins'


def main():
    meta = json.loads((HERE / 'run/meta.json').read_text())
    fresh = json.loads(FRESH_META.read_text())
    source_jobs = json.loads(SOURCE_MANIFEST.read_text())['jobs']
    assert meta['status'] == 'ENGINE_COMPLETE'
    assert meta['reserve0_exit'] == meta['reserve10_exit'] == 0
    assert meta['source_tree'] == '16e7350c898c33d3bdc0e243f46e83a6853c006f'
    assert meta['source_commit'] == '93e80a908fb16ee478f998a4ef30da80e5795da4'
    assert len(meta['binary_sha256']) == 64
    assert meta['source_manifest_sha256'] == sha256(SOURCE_MANIFEST)
    assert meta['fresh_meta_sha256'] == sha256(FRESH_META)
    assert meta['runner_sha256'] == sha256(HERE / 'runner.py')
    assert meta['flags']['MTG_BP_DEPTH'] == '1'
    assert meta['flags']['MTG_RSS_CAP_GB'] == '12'
    assert all(meta['flags'][k] == v for k, v in fresh['flags'].items()
               if k not in ('MTG_RSS_CAP_GB', 'MTG_BP_WAVE_RESERVE_PCT'))
    assert meta['workers'] == 2
    for label, expected in EXPECTED.items():
        folder = HERE / 'run' / label
        jobs = json.loads((folder / 'manifest.json').read_text())['jobs']
        assert len(jobs) == len(expected)
        assert f'=== BATCH done ({len(jobs)} jobs, {len(jobs)} games) ===' in (folder / 'batch.out').read_text()
        assert '[fd-diverge]' not in (folder / 'batch.err').read_text()
        names = {p.name for p in (folder / 'wins').iterdir()}
        assert names == {j['name'] + ext for j in jobs for ext in ('.wins', '.units')}
        actual = {}
        for job in jobs:
            deck, seed = deck_of(job), job['seed']
            assert job['name'].startswith(label + '__')
            assert len([j for j in source_jobs if j['seed'] == seed and deck_of(j) == deck]) == 1
            w = (folder / 'wins' / (job['name'] + '.wins')).read_text().split()
            u = (folder / 'wins' / (job['name'] + '.units')).read_text().split()
            assert w[0] == u[0] == str(seed)
            actual[deck, seed] = (int(w[1]), w[2], int(u[1]))
        assert actual == expected
    print('verified: all 11 extraction smoke rows reproduce prior digests and units')


if __name__ == '__main__':
    main()
