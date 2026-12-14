#!/usr/bin/env python3
"""Identify which prototype flag drives the two known Jumbo budget losses.

One exact play-setting game per seed/arm, frozen i137 binary. Diagnostic only:
an ablation on two known seeds does not establish all-deck quality.
"""

import copy
import datetime
import gzip
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'jumbo-flag-ablation-1072'
BINARY = S8 / 'mtg-i137-fd'
BINARY_SHA = '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
SEEDS = {1519021: 'fresh1049', 1520125: 'fresh1051'}
FLAGS = ('MTG_MANA_SOLVER_AUGMENT', 'MTG_MANA_PLAN_CERT', 'MTG_MANA_IDEAL_ORDER',
         'MTG_MANA_NATIVE_TAIL', 'MTG_AUGMENT_NONBINDING_BOUND',
         'MTG_AUGMENT_NO_PLAN_PRICE', 'MTG_AUGMENT_LAZY_CAND_RESET')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def source_job(population, seed, prefix):
    folder = MAIN / 'logs/mana-proto-a' / (population + '-complete')
    manifest = folder / 'manifest.json'
    jobs = json.loads(manifest.read_text())['jobs']
    matching = [job for job in jobs if job['name'].startswith(prefix + '__JumboCactuar_')
                and job['seed'] <= seed < job['seed'] + job['games']]
    assert len(matching) == 1
    job = matching[0]
    assert job['games'] == 10 and job['game_index'] == job['seed']
    assert job['flags'].get('MTG_MANA_SOLVER_AUGMENT', False) == (prefix == 'trial')
    return job, sha256(manifest)


def main():
    assert not OUT.exists(), OUT
    assert sha256(BINARY) == BINARY_SHA
    source = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=MAIN, text=True).strip()
    assert source == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    mem = Path('/proc/meminfo').read_text()
    available = int(next(line.split()[1] for line in mem.splitlines() if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 8, f'insufficient memory headroom: {available:.2f} GiB'
    jobs = []
    sources = {}
    baseline = {}
    for seed, population in SEEDS.items():
        old, old_sha = source_job(population, seed, 'old')
        trial, trial_sha = source_job(population, seed, 'trial')
        assert old_sha == trial_sha
        sources[population] = old_sha
        assert old['deck'] == trial['deck'] and old['profile'] == trial['profile']
        data = json.load(gzip.open(MAIN / 'logs/mana-proto-a' / (population + '-complete') / 'all-games.json.gz', 'rt'))
        for prefix in ('old', 'trial'):
            baseline[(seed, prefix)] = data['JumboCactuar'][prefix][str(seed)]
        for label, original, flag in [('old', old, None), ('full', trial, None)] + [
            ('minus_' + flag.removeprefix('MTG_'), trial, flag) for flag in FLAGS
        ]:
            job = copy.deepcopy(original)
            job.update(name=f'{label}__JumboCactuar_{seed}', seed=seed, game_index=seed, games=1)
            if flag:
                assert job['flags'][flag] is True
                job['flags'][flag] = False
            jobs.append(job)
    assert len(jobs) == 18
    OUT.mkdir(exist_ok=False)
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'source_tree': source,
            'binary_sha256': BINARY_SHA, 'source_manifests': sources,
            'available_gb_at_start': available, 'jobs': len(jobs), 'scope': 'two known Jumbo budget losses, single-flag ablations'}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
           str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        rc = subprocess.call(cmd, cwd=MAIN, env=env, stdout=stdout, stderr=stderr)
    results = {}
    for job in jobs:
        wins = OUT / 'wins' / (job['name'] + '.wins')
        units = OUT / 'wins' / (job['name'] + '.units')
        assert wins.exists() == units.exists(), job['name']
        if wins.exists():
            w, u = wins.read_text().split(), units.read_text().split()
            assert int(w[0]) == int(u[0]) == job['seed']
            results[job['name']] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    err = (OUT / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 and len(results) == len(jobs) else 'FAILED',
                engine_exit=rc, completed_utc=utcnow(), results=results,
                fd_lines=[line for line in err.splitlines() if '[fd-diverge]' in line])
    if meta['status'] == 'COMPLETE':
        for seed in SEEDS:
            for label, arm in (('old', 'old'), ('full', 'trial')):
                actual = results[f'{label}__JumboCactuar_{seed}']
                expected = baseline[(seed, arm)]
                assert all(actual[key] == expected[key] for key in ('wt', 'digest', 'units'))
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'engine_exit': rc, 'results': results,
                      'fd_count': len(meta['fd_lines'])}), flush=True)


if __name__ == '__main__':
    main()
