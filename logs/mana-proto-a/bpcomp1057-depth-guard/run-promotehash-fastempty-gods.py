#!/usr/bin/env python3
"""Run the isolated empty-index fast path on eight matched Gods jobs, serially."""

import argparse
import datetime
import gzip
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
FAST = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-promotehash-fastempty')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SOURCE = S8 / 'promotehash-cpu-match-1532000'
PUBLISHED = BASE / 'full-shipped-1532000-complete/all-games.json.gz'
OUT = S8 / 'promotehash-fastempty-gods-1532000'
BINARY = FAST / 'build/Release/mtg'
FAST_TREE = '36a31877593f0a812c37a1d69d38903a914b9dba'
SOURCE_MANIFEST_SHA = '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'
FLAGS = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
         'MTG_DUMP_UNITS': '1', 'MTG_FD_ORACLE': '1'}
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def batch_rows(path):
    rows = {}
    for line in path.read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in rows
            rows[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    return rows


def preflight():
    assert not OUT.exists(), OUT
    assert os.sched_getaffinity(0) == {2}, 'launch with taskset -c 2'
    assert sha256(BASE / 'full-shipped-1532000-complete/manifest.json') == SOURCE_MANIFEST_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=FAST,
                                   text=True).strip() == FAST_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=FAST)
    binary_sha = sha256(BINARY)
    parent = json.loads((SOURCE / 'meta.json').read_text())
    assert parent['status'] == 'COMPLETE' and set(parent['runs']) == {
        'fixed1', 'fixed2', 'variant1', 'variant2'}
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    jobs = [job for job in manifest['jobs'] if re.fullmatch(
        r'(?:old|trial)__Gods_fresh_c[0-3]', job['name'])]
    assert len(jobs) == 8 and all(job['games'] == 10 for job in jobs)
    assert set(job['name'] for job in jobs) == {
        f'{arm}__Gods_fresh_c{chunk}' for arm in ('old', 'trial') for chunk in range(4)}
    return binary_sha, parent, jobs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preflight', action='store_true')
    args = parser.parse_args()
    binary_sha, parent, jobs = preflight()
    print(json.dumps({'binary_sha256': binary_sha, 'source_tree': FAST_TREE,
                      'jobs': len(jobs), 'games': 80, 'output': str(OUT)}), flush=True)
    if args.preflight:
        return
    OUT.mkdir(exist_ok=False)
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'binary_sha256': binary_sha,
            'source_tree': FAST_TREE, 'cpu_affinity': [2], 'rss_cap_gb': 8,
            'engine_flags': FLAGS, 'source_manifest_sha256': SOURCE_MANIFEST_SHA,
            'runner_sha256': sha256(Path(__file__)), 'jobs': len(jobs), 'games': 80}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    try:
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(FLAGS)
        cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
               str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
               '--game-log-dir', str(OUT / 'wins')]
        with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=MAIN, env=env, stdout=stdout, stderr=stderr)
        assert rc == 0, rc
        assert sha256(BINARY) == binary_sha
        rows = batch_rows(OUT / 'batch.out')
        assert set(rows) == {job['name'] for job in jobs}
        with gzip.open(PUBLISHED, 'rt') as stream:
            published = json.load(stream)
        for job in jobs:
            name = job['name']
            arm = name.split('__', 1)[0]
            wins = OUT / 'wins' / (name + '.wins')
            units = OUT / 'wins' / (name + '.units')
            wlines, ulines = wins.read_text().splitlines(), units.read_text().splitlines()
            assert len(wlines) == len(ulines) == rows[name]['games'] == 10
            unit_sum = 0
            for wline, uline in zip(wlines, ulines):
                seed, wt, digest = wline.split()
                unit_seed, unit = uline.split()
                assert seed == unit_seed
                expected = published['Gods'][arm][seed]
                assert (int(wt), digest, int(unit)) == (
                    expected['wt'], expected['digest'], expected['units'])
                unit_sum += int(unit)
            assert unit_sum == rows[name]['units']
            baseline = parent['runs']['fixed1']['rows'][name]
            assert sha256(wins) == baseline['wins_sha256']
            assert sha256(units) == baseline['units_sha256']
            rows[name]['wins_sha256'] = sha256(wins)
            rows[name]['units_sha256'] = sha256(units)
        fd = sorted(line for line in (OUT / 'batch.err').read_text().splitlines()
                    if '[fd-diverge]' in line)
        reference_fd = sorted(line for line in (SOURCE / 'fixed1/batch.err').read_text().splitlines()
                              if '[fd-diverge]' in line and any(job['name'] in line for job in jobs))
        assert fd == reference_fd
        controls = {label: sum(run['rows'][job['name']]['cpu_ms'] for job in jobs)
                    for label, run in parent['runs'].items()}
        fast_cpu = sum(row['cpu_ms'] for row in rows.values())
        meta.update(status='COMPLETE', completed_utc=utcnow(), engine_exit=rc,
                    result={'fast_cpu_ms': fast_cpu, 'control_cpu_ms': controls,
                            'fast_over_fixed_geomean': (fast_cpu * fast_cpu /
                                                        (controls['fixed1'] * controls['fixed2'])) ** 0.5,
                            'fast_over_variant_geomean': (fast_cpu * fast_cpu /
                                                          (controls['variant1'] * controls['variant2'])) ** 0.5,
                            'fd_lines': len(fd), 'rows': rows})
    except BaseException as error:
        meta.update(status='FAILED', completed_utc=utcnow(), error=repr(error))
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({key: value for key, value in meta['result'].items() if key != 'rows'}), flush=True)


if __name__ == '__main__':
    main()
