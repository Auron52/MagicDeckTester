#!/usr/bin/env python3
"""Serial ABBA CPU replay of matched frozen/candidate q1 jobs.

Uses four ten-game chunks per arm in each of the ten q1 decks.  This is a
focused causal CPU sample, not an all-deck population or adoption gate.
Run after both 69-deck b24 batches have terminated. A single pinned Alchemist
d8 long tail may remain live on another physical core; record that load.
"""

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
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/manifest.json'
OUT = S8 / 'bpcomp1057dg-cpu-match'
BINARIES = {
    'frozen': (S8 / 'mtg-i137-fd', '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'),
    'candidate': (S8 / 'bpcomp1057/mtg-bpc1-dg', 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'),
}
ORDER = ('frozen1', 'candidate1', 'candidate2', 'frozen2')
CPU_CORE = 2
AA_PID = 676305
JOB_RE = re.compile(r'(old|trial)__(.+)_fresh_c(\d+)')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def preflight():
    assert not OUT.exists(), f'output already exists: {OUT}'
    assert sha256(SOURCE) == '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=MAIN, text=True).strip() == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    for binary, expected in BINARIES.values():
        assert sha256(binary) == expected, binary
    frozen_aa = json.loads((S8 / 'recover1019-f1059b-profile36-1523401/meta.json').read_text())
    assert frozen_aa['status'] in ('COMPLETE', 'FAILED')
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
        assert str(BINARIES['candidate'][0]) in command
        assert os.sched_getaffinity(AA_PID) <= {0, 1}, 'Alchemist tail must use physical core 0'
        background_tail.update(pid=AA_PID, affinity=sorted(os.sched_getaffinity(AA_PID)))
    mem = Path('/proc/meminfo').read_text()
    available = int(next(line.split()[1] for line in mem.splitlines() if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 16, f'insufficient memory headroom: {available:.2f} GiB'
    source = json.loads(SOURCE.read_text())
    selected = []
    counts = {}
    for job in source['jobs']:
        match = JOB_RE.fullmatch(job['name'])
        assert match, job['name']
        if int(match.group(3)) < 4:
            selected.append(job)
            counts[(match.group(2), match.group(1))] = counts.get((match.group(2), match.group(1)), 0) + 1
    assert len(counts) == 20 and set(counts.values()) == {4}
    assert len(selected) == 80 and sum(job['games'] for job in selected) == 800
    return {'same_seed_inflight': 0, 'jobs': selected}, available, background_tail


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
        assert wins.exists() and units.exists(), name
        assert len(wins.read_text().splitlines()) == len(units.read_text().splitlines()) == job['games']
        assert rows[name]['games'] == job['games']
        rows[name]['wins_sha256'] = sha256(wins)
        rows[name]['units_sha256'] = sha256(units)
    return rows


def main():
    manifest, available, background_tail = preflight()
    OUT.mkdir(exist_ok=False)
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'order': ORDER,
            'available_gb_at_start': available, 'jobs_per_run': len(manifest['jobs']),
            'games_per_run': sum(job['games'] for job in manifest['jobs']),
            'cpu_affinity': [CPU_CORE], 'background_tail_at_start': background_tail,
            'source_manifest_sha256': sha256(SOURCE),
            'binary_sha256': {key: value[1] for key, value in BINARIES.items()},
            'runs': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    try:
        for label in ORDER:
            arm = re.sub(r'\d+$', '', label)
            binary = BINARIES[arm][0]
            directory = OUT / label
            directory.mkdir()
            env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
            env.update(MTG_DUMP_UNITS='1')
            if arm == 'candidate':
                env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1')
            cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
                   str(binary), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(directory / 'wins')]
            cwd = CANDIDATE if arm == 'candidate' else MAIN
            with (directory / 'batch.out').open('w') as stdout, (directory / 'batch.err').open('w') as stderr:
                rc = subprocess.call(cmd, cwd=cwd, env=env, stdout=stdout, stderr=stderr)
            assert rc == 0, f'{label}: engine exit {rc}'
            rows = collect_run(directory, manifest['jobs'])
            meta['runs'][label] = {'engine_exit': rc, 'completed_utc': utcnow(),
                                   'total_cpu_ms': sum(row['cpu_ms'] for row in rows.values()),
                                   'rows': rows}
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        for arm in ('frozen', 'candidate'):
            first, second = (meta['runs'][arm + str(n)]['rows'] for n in (1, 2))
            for job in first:
                assert first[job]['units'] == second[job]['units']
                assert first[job]['wins_sha256'] == second[job]['wins_sha256']
                assert first[job]['units_sha256'] == second[job]['units_sha256']
        meta.update(status='COMPLETE', completed_utc=utcnow())
    except BaseException as exc:
        meta.update(status='FAILED', completed_utc=utcnow(), error=repr(exc))
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'cpu_ms': {name: run['total_cpu_ms'] for name, run in meta['runs'].items()}}), flush=True)


if __name__ == '__main__':
    main()
