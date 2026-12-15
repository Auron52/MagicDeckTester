#!/usr/bin/env python3
"""Serial ABBA 20-vs-24 ms Jumbo CPU replay on matched candidate games."""

import datetime
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/manifest.json'
OUT = S8 / 'bpcomp1057dg-jumbo-budget-cpu'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
SOURCE_SHA = 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
ORDER = ('b20_1', 'b24_1', 'b24_2', 'b20_2')
CPU_CORE = 2
AA_PID = 676305
CHUNKS = set(range(0, 20)) | set(range(100, 120))
JOB_RE = re.compile(r'(old|trial)__JumboCactuar_fresh_c(\d+)')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)$')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def preflight():
    assert not OUT.exists(), OUT
    assert sha256(SOURCE) == SOURCE_SHA and sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    for name in ('bpcomp1057dg-full-b24-1525000',
                 'bpcomp1057dg-full-b24-1526000'):
        meta = json.loads((S8 / name / 'meta.json').read_text())
        assert meta['status'] == 'COMPLETE', f'{name} is not complete'
    aa_name = 'bpcomp1057dg-oldaa-d8-1523401-cap12'
    aa = json.loads((S8 / aa_name / 'meta.json').read_text())
    assert aa['status'] in ('RUNNING', 'COMPLETE', 'FAILED')
    background_tail = {'status': aa['status']}
    assert os.sched_getaffinity(0) == {CPU_CORE}, 'CPU replay must be pinned to core 2'
    if aa['status'] == 'RUNNING':
        command = Path(f'/proc/{AA_PID}/cmdline').read_bytes().replace(b'\0', b' ').decode()
        assert str(S8 / aa_name / 'manifest.json') in command
        assert str(BINARY) in command
        assert os.sched_getaffinity(AA_PID) <= {0, 1}, 'Alchemist tail must use physical core 0'
        background_tail.update(pid=AA_PID, affinity=sorted(os.sched_getaffinity(AA_PID)))
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 8, f'insufficient memory headroom: {available:.2f} GiB'
    source = json.loads(SOURCE.read_text())
    selected = [job for job in source['jobs'] if (m := JOB_RE.fullmatch(job['name'])) and int(m.group(2)) in CHUNKS]
    assert len(selected) == 80 and sum(job['games'] for job in selected) == 800
    assert {JOB_RE.fullmatch(job['name']).group(1) for job in selected} == {'old', 'trial'}
    assert {int(JOB_RE.fullmatch(job['name']).group(2)) for job in selected} == CHUNKS
    assert all('budget_ms' not in job and job['games'] == 10 for job in selected)
    return selected, available, background_tail


def collect_run(directory, jobs):
    rows = {}
    for line in (directory / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in rows
            rows[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(rows) == {job['name'] for job in jobs}
    for job in jobs:
        name = job['name']
        wins = directory / 'wins' / (name + '.wins')
        units = directory / 'wins' / (name + '.units')
        win_rows = wins.read_text().splitlines()
        unit_rows = units.read_text().splitlines()
        assert len(win_rows) == len(unit_rows) == job['games']
        assert {int(row.split()[0]) for row in win_rows} == set(range(job['seed'], job['seed'] + job['games']))
        assert {int(row.split()[0]) for row in unit_rows} == set(range(job['seed'], job['seed'] + job['games']))
        assert rows[name]['games'] == job['games']
        assert rows[name]['units'] == sum(int(row.split()[1]) for row in unit_rows)
        rows[name]['wins_sha256'] = sha256(wins)
        rows[name]['units_sha256'] = sha256(units)
    return rows


def main():
    jobs, available, background_tail = preflight()
    OUT.mkdir(exist_ok=False)
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'order': ORDER,
            'source_manifest_sha256': SOURCE_SHA, 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'chunks': sorted(CHUNKS), 'jobs_per_pass': 80,
            'games_per_pass': 800, 'available_gb_at_start': available,
            'cpu_affinity': [CPU_CORE], 'background_tail_at_start': background_tail,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'runs': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_DUMP_UNITS='1', MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1')
    try:
        for label in ORDER:
            budget = int(label[1:3])
            directory = OUT / label
            directory.mkdir()
            manifest = {'same_seed_inflight': 0, 'jobs': [dict(job, budget_ms=budget) for job in jobs]}
            (directory / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
            cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(directory / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(directory / 'wins')]
            with (directory / 'batch.out').open('w') as stdout, (directory / 'batch.err').open('w') as stderr:
                rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
            assert rc == 0, f'{label}: engine exit {rc}'
            rows = collect_run(directory, manifest['jobs'])
            meta['runs'][label] = {'engine_exit': rc, 'completed_utc': utcnow(),
                                   'total_cpu_ms': sum(row['cpu_ms'] for row in rows.values()), 'rows': rows}
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        for budget in ('b20', 'b24'):
            first = meta['runs'][budget + '_1']['rows']
            second = meta['runs'][budget + '_2']['rows']
            for name in first:
                assert first[name]['units'] == second[name]['units']
                assert first[name]['wins_sha256'] == second[name]['wins_sha256']
                assert first[name]['units_sha256'] == second[name]['units_sha256']
        meta.update(status='COMPLETE', completed_utc=utcnow())
    except BaseException as exc:
        meta.update(status='FAILED', completed_utc=utcnow(), error=repr(exc))
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'cpu_ms': {label: run['total_cpu_ms']
                                                          for label, run in meta['runs'].items()}}), flush=True)


if __name__ == '__main__':
    main()
