#!/usr/bin/env python3
"""Matched q1 instruction-count screen for frozen i137 vs composite guard.

Twenty jobs / 200 games per pass (one ten-game chunk per arm in each of ten
q1 decks), serial frozen/candidate/candidate/frozen, one worker and 4 GiB cap.
This focused screen is safe beside the pinned d8 long tails when memory allows.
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
OUT = S8 / 'bpcomp1057dg-instr-match'
BINARIES = {
    'frozen': (S8 / 'mtg-i137-fd', '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af', MAIN),
    'candidate': (S8 / 'bpcomp1057/mtg-bpc1-dg', 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4', CANDIDATE),
}
ORDER = ('frozen1', 'candidate1', 'candidate2', 'frozen2')
NAME_RE = re.compile(r'(old|trial)__(.+)_fresh_c(\d+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def preflight():
    assert not OUT.exists(), OUT
    assert sha256(SOURCE) == '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
    for label, (binary, expected, cwd) in BINARIES.items():
        assert sha256(binary) == expected, label
        tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=cwd, text=True).strip()
        assert tree == ('af72a96edba169359c4d9b0ca5653be1109c6c9a' if label == 'frozen'
                        else '949c0e3d77b59231a04f6c6305b34a6a76b31b12')
    mem = Path('/proc/meminfo').read_text()
    available = int(next(line.split()[1] for line in mem.splitlines() if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 10, f'insufficient memory headroom: {available:.2f} GiB'
    source = json.loads(SOURCE.read_text())
    jobs = []
    counts = {}
    for job in source['jobs']:
        match = NAME_RE.fullmatch(job['name'])
        assert match, job['name']
        if int(match.group(3)) == 0:
            jobs.append(job)
            counts[(match.group(2), match.group(1))] = counts.get((match.group(2), match.group(1)), 0) + 1
    assert len(counts) == 20 and set(counts.values()) == {1}
    assert len(jobs) == 20 and sum(job['games'] for job in jobs) == 200
    return {'same_seed_inflight': 0, 'jobs': jobs}, available


def result_rows(directory, jobs):
    rows = {}
    for job in jobs:
        name = job['name']
        wins = directory / 'wins' / (name + '.wins')
        units = directory / 'wins' / (name + '.units')
        assert wins.exists() and units.exists(), name
        assert len(wins.read_text().splitlines()) == len(units.read_text().splitlines()) == job['games']
        rows[name] = {'wins_sha256': sha256(wins), 'units_sha256': sha256(units)}
    return rows


def instruction_count(directory):
    lines = (directory / 'perf.csv').read_text().splitlines()
    matches = [line for line in lines if ',instructions:u,' in line]
    assert len(matches) == 1, lines
    value = matches[0].split(',')[0]
    assert value.isdigit(), matches[0]
    return int(value)


def main():
    manifest, available = preflight()
    OUT.mkdir(exist_ok=False)
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'order': ORDER,
            'available_gb_at_start': available, 'source_manifest_sha256': sha256(SOURCE),
            'binary_sha256': {key: value[1] for key, value in BINARIES.items()},
            'jobs_per_pass': 20, 'games_per_pass': 200, 'runs': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    try:
        for label in ORDER:
            arm = re.sub(r'\d+$', '', label)
            binary, _, cwd = BINARIES[arm]
            directory = OUT / label
            directory.mkdir()
            env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
            env.update(MTG_DUMP_UNITS='1')
            if arm == 'candidate':
                env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1')
            cmd = ['perf', 'stat', '-x', ',', '-o', str(directory / 'perf.csv'), '-e', 'instructions:u', '--',
                   'bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(binary), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(directory / 'wins')]
            with (directory / 'batch.out').open('w') as stdout, (directory / 'batch.err').open('w') as stderr:
                rc = subprocess.call(cmd, cwd=cwd, env=env, stdout=stdout, stderr=stderr)
            assert rc == 0, f'{label}: exit {rc}'
            rows = result_rows(directory, manifest['jobs'])
            meta['runs'][label] = {'engine_exit': rc, 'completed_utc': utcnow(),
                                   'instructions_user': instruction_count(directory), 'rows': rows}
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        for arm in ('frozen', 'candidate'):
            assert meta['runs'][arm + '1']['rows'] == meta['runs'][arm + '2']['rows']
        meta.update(status='COMPLETE', completed_utc=utcnow())
    except BaseException as exc:
        meta.update(status='FAILED', completed_utc=utcnow(), error=repr(exc))
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'],
                      'instructions': {name: run['instructions_user'] for name, run in meta['runs'].items()}}), flush=True)


if __name__ == '__main__':
    main()
