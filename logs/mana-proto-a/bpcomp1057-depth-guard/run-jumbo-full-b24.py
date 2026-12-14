#!/usr/bin/env python3
"""Replay the candidate's full-population Jumbo seeds at comparison-only 24 ms."""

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
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-complete/manifest.json'
OUT = S8 / 'bpcomp1057dg-jumbo-full-b24'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BASE_SHA = '8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
NAME_RE = re.compile(r'(old|trial)__JumboCactuar_fresh_c\d+')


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
    assert sha256(BASE) == BASE_SHA and sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    frozen = json.loads((S8 / 'recover1019-f1059b-profile36-1523401/meta.json').read_text())
    assert frozen['status'] in ('COMPLETE', 'FAILED'), 'preserve the live frozen d8 run'
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 8, f'insufficient memory headroom: {available:.2f} GiB'
    source = json.loads(BASE.read_text())
    jobs = [dict(job, budget_ms=24) for job in source['jobs'] if NAME_RE.fullmatch(job['name'])]
    assert len(jobs) == 200 and sum(job['games'] for job in jobs) == 2000
    assert {job['seed'] for job in jobs} == set(range(1524000, 1525000, 10))
    assert all(job['games'] == 10 and 'depth' not in job and 'budget_ms' not in source_job
               for job, source_job in zip(jobs, (j for j in source['jobs'] if NAME_RE.fullmatch(j['name']))))
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'scope': 'candidate full held-out Jumbo at comparison-only 24 ms',
            'source_manifest_sha256': BASE_SHA, 'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'jobs': 200, 'games': 2000, 'seed_base': 1524000, 'budget_ms': 24,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'workers': 1, 'rss_cap_gb': 4, 'available_gb_at_start': available}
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
    print(json.dumps({'status': meta['status'], 'engine_exit': meta['engine_exit']}), flush=True)


if __name__ == '__main__':
    main()
