#!/usr/bin/env python3
"""Screen depth-one wave reservation on every published A turn-change."""

import datetime
import fcntl
import gzip
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-walk-cut-20261216')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/bp-wave-reserve-changed248')
BINARY = SOURCE / 'build/PGO/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
COMMIT = 'f1f6e1657'
TREE = '0d2af815131be59773862130b028ee2fa53e0230'
POPULATIONS = [ROOT / name for name in (
    'full-complete', 'full-b24-1525000-complete', 'full-b24-1526000-complete',
    'full-shipped-1532000-complete', 'full-shipped-1533000-complete',
    'full-shipped-1534000-complete', 'full-alpha-bloom-1541000-complete',
)]
BASE_FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_AUGMENT_HASTE_SPLIT': '1', 'MTG_EDF_EMPTY_M2_MIRROR': '1',
    'MTG_DRAGONSTORM_T1_BLOOM_FRONT': '1', 'MTG_LA_START_ALPHA_PCT': '126',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1', 'MTG_RSS_CAP_GB': '30',
    'MTG_AUGMENT_WALK_CUT': '0',
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def canonical(job):
    return job['name'].split('_fresh_c')[0].split('_alpha_bloom_c')[0].removeprefix('trial__')


def selected():
    jobs, expected = [], {}
    for population in POPULATIONS:
        games = json.load(gzip.open(population / 'all-games.json.gz', 'rt'))
        manifest = json.loads((population / 'manifest.json').read_text())
        templates = {(canonical(job), job['seed']): job for job in manifest['jobs']
                     if job['name'].startswith('trial__')}
        assert len(templates) == 6900, (population, len(templates))
        for deck, arms in games.items():
            for seed_text, old in arms['old'].items():
                trial = arms['trial'][seed_text]
                if old['wt'] == trial['wt']:
                    continue
                seed = int(seed_text)
                template = templates[(deck, seed - seed % 10)]
                job = dict(template, name=f'trial__{deck}_{seed}', games=1,
                           seed=seed, game_index=seed)
                assert job['name'] not in expected
                jobs.append(job)
                expected[job['name']] = {'population': population.name,
                                         'old': old, 'trial': trial}
    assert len(jobs) == 248, len(jobs)
    assert len({j['name'] for j in jobs}) == len(jobs)
    return jobs, expected


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip().startswith(COMMIT)
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    jobs, expected = selected()
    workers = len(os.sched_getaffinity(0))
    assert workers >= 2
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': COMMIT,
            'source_tree': TREE, 'binary_sha256': sha256(BINARY),
            'workers': workers, 'jobs': len(jobs), 'expected': expected,
            'arms': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for pct in (0, 10):
        arm = f'reserve{pct}'
        dest = OUT / arm
        dest.mkdir()
        arm_jobs = [dict(job, name=job['name'].replace('trial__', f'trial__reserve{pct}__', 1))
                    for job in jobs]
        manifest = dest / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': arm_jobs}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(BASE_FLAGS)
        env['MTG_BP_WAVE_RESERVE_PCT'] = str(pct)
        command = [str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            process = subprocess.Popen(command, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
            meta['arms'][arm] = {'status': 'RUNNING', 'engine_pid': process.pid,
                                 'flags': {key: env[key] for key in sorted(env) if key.startswith('MTG_')},
                                 'manifest_sha256': sha256(manifest)}
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            print(arm, 'engine_pid', process.pid, flush=True)
            rc = process.wait()
        rows = {}
        for job in arm_jobs:
            name = job['name']
            wins = (dest / 'wins' / (name + '.wins')).read_text().split()
            units = (dest / 'wins' / (name + '.units')).read_text().split()
            rows[name.replace(f'trial__reserve{pct}__', 'trial__', 1)] = {
                'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
        out = (dest / 'batch.out').read_text()
        err = (dest / 'batch.err').read_text()
        meta['arms'][arm].update(status='COMPLETE' if rc == 0 else 'FAILED', exit=rc,
                                  rows=rows, fd_count=err.count('[fd-diverge]'),
                                  cpu_ms=sum(map(int, re.findall(r'\bcpu=(\d+)', out))),
                                  completed_utc=now())
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(arm, 'exit', rc, 'FD', meta['arms'][arm]['fd_count'],
              'CPU ms', meta['arms'][arm]['cpu_ms'], 'rows', len(rows), flush=True)
        assert rc == 0 and len(rows) == len(jobs)
    off = meta['arms']['reserve0']['rows']
    on = meta['arms']['reserve10']['rows']
    changed = [(name, off[name], on[name], expected[name]) for name in off
               if off[name] != on[name]]
    meta['changed_rows'] = changed
    meta['status'] = 'COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('changed_rows', len(changed), flush=True)


if __name__ == '__main__':
    main()
