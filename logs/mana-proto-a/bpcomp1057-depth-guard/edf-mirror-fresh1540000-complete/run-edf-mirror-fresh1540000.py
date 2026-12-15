#!/usr/bin/env python3
"""One pooled old/A/A+mirror EDF screen on 1,000 fresh paired seeds."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from collections import Counter
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
PROBE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-edf-m2-mirror')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-complete/manifest.json'
OUT = S8 / 'edf-mirror-fresh1540000'
BINARY = PROBE / 'build/Release/mtg'
SOURCE_COMMIT = '0b8259f810d651790dadc1ec8c05a5baab4839bc'
SOURCE_TREE = '11553d2f4f1c09c445d5637aed82efc909ada9bf'
FIRST_SEED = 1540000
LAST_SEED = FIRST_SEED + 999
BIG_LOCK = S8.parent.parent / 'claude_box.lock'
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1',
    'MTG_MANA_SOLVER_PLAY_STATS': '1',
}


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def available_gib():
    row = next(line.split() for line in Path('/proc/meminfo').read_text().splitlines()
               if line.startswith('MemAvailable:'))
    return int(row[1]) / (1024 ** 2)


def make_manifest():
    original = json.loads(SOURCE.read_text())
    jobs = []
    counts = Counter()
    seen = set()
    for source_job in original['jobs']:
        name = source_job['name']
        if not name.startswith(('old__EldraziDisplacerFlicker_fresh_c',
                                'trial__EldraziDisplacerFlicker_fresh_c')):
            continue
        arm, _, chunk_text = name.partition('__EldraziDisplacerFlicker_fresh_c')
        chunk = int(chunk_text)
        assert arm in ('old', 'trial') and 0 <= chunk < 100
        assert source_job['games'] == 10
        assert source_job['seed'] == source_job['game_index'] == 1534000 + 10 * chunk
        assert (arm, chunk) not in seen
        seen.add((arm, chunk))
        job = dict(source_job)
        job['seed'] = job['game_index'] = FIRST_SEED + 10 * chunk
        job['flags'] = dict(source_job['flags'])
        job['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = False
        jobs.append(job)
        counts[arm] += 1
        if arm == 'trial':
            mirror = dict(job)
            mirror['name'] = name.replace('trial__', 'mirror__', 1)
            mirror['flags'] = dict(job['flags'])
            mirror['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
            jobs.append(mirror)
            counts['mirror'] += 1
    assert counts == Counter({'old': 100, 'trial': 100, 'mirror': 100}), counts
    assert len(jobs) == 300 and sum(j['games'] for j in jobs) == 3000
    return {'same_seed_inflight': 0, 'jobs': jobs}


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=PROBE, text=True).strip() == SOURCE_COMMIT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=PROBE, text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=PROBE).strip()
    assert BINARY.is_file()
    assert available_gib() >= 32, available_gib()
    workers = len(os.sched_getaffinity(0))
    assert workers >= 2
    lock = BIG_LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir()
    manifest = make_manifest()
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {
        'status': 'RUNNING', 'started_utc': now(), 'source_commit': SOURCE_COMMIT,
        'source_tree': SOURCE_TREE, 'binary_sha256': sha256(BINARY),
        'source_manifest_sha256': sha256(SOURCE), 'runner_sha256': sha256(Path(__file__)),
        'first_seed': FIRST_SEED, 'last_seed': LAST_SEED,
        'arms': ['old', 'trial', 'mirror'], 'jobs': 300, 'games': 3000,
        'workers': workers, 'affinity': sorted(os.sched_getaffinity(0)),
        'rss_cap_gb': 30, 'available_gib_at_start': available_gib(), 'flags': FLAGS,
    }
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    env['MTG_RSS_CAP_GB'] = '30'
    command = [str(BINARY), '--batch', str(OUT / 'manifest.json'),
               '--threads', str(workers), '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=PROBE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'workers', workers, 'output', OUT, flush=True)
        rc = engine.wait()
    meta['finished_utc'] = now()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, 'output', OUT, flush=True)
    assert rc == 0, rc


if __name__ == '__main__':
    main()
