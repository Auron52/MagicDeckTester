#!/usr/bin/env python3
"""Run matched Jumbo 5k seeds at a comparison-only play budget.

Set JUMBO_BUDGET_MS=24 for the 24 ms follow-up; the default is 40 ms.
"""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/manifest.json'
BUDGET = int(os.environ.get('JUMBO_BUDGET_MS', '40'))
assert BUDGET in (24, 40)
OUT = S8 / f'bpcomp1057dg-jumbo-b{BUDGET}'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    source_sha = sha256(SOURCE)
    assert source_sha == 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 8, f'insufficient memory headroom: {available:.2f} GiB'
    source = json.loads(SOURCE.read_text())
    assert len(source['jobs']) == 1000 and sum(job['games'] for job in source['jobs']) == 10000
    assert all(job['name'].startswith(('old__JumboCactuar_', 'trial__JumboCactuar_')) for job in source['jobs'])
    assert all('budget_ms' not in job and 'depth' not in job for job in source['jobs'])
    manifest = json.loads(json.dumps(source))
    for job in manifest['jobs']:
        job['budget_ms'] = BUDGET
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'scope': f'comparison-only Jumbo candidate b{BUDGET}; 5000 matched seeds per arm',
            'source_manifest_sha256': source_sha, 'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'jobs': len(manifest['jobs']), 'games': 10000,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'budget_ms': BUDGET, 'workers': 1, 'rss_cap_gb': 4, 'available_gb_at_start': available}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_DUMP_UNITS='1', MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--', str(BINARY),
           '--batch', str(OUT / 'manifest.json'), '--threads', '1', '--game-log-dir', str(OUT / 'wins')]
    try:
        with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
        meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_exit=rc, completed_utc=utcnow())
    except BaseException as exc:
        meta.update(status='FAILED', error=repr(exc), completed_utc=utcnow())
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'engine_exit': meta['engine_exit'], 'output': str(OUT)}), flush=True)


if __name__ == '__main__':
    main()
