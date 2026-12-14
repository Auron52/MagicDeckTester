#!/usr/bin/env python3
"""Comparison-only budget grid on the two known Jumbo play losses."""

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
OUT = S8 / 'bpcomp1057dg-jumbo-budget-grid'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
SEEDS = (1519021, 1520125)
BUDGETS = (20, 24, 28, 30, 32, 36, 40)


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
    assert sha256(SOURCE) == 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
    assert sha256(BINARY) == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    source = json.loads(SOURCE.read_text())
    jobs = []
    for seed in SEEDS:
        chunk = (seed - 1519000) // 10
        for side in ('old', 'trial'):
            source_name = f'{side}__JumboCactuar_fresh_c{chunk}'
            template = next(job for job in source['jobs'] if job['name'] == source_name)
            for budget in BUDGETS:
                job = dict(template)
                job.update(name=f'{side}__JumboCactuar_{seed}_b{budget}', games=1,
                           seed=seed, game_index=seed, budget_ms=budget)
                jobs.append(job)
    assert len(jobs) == 28
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'seeds': SEEDS, 'budgets_ms': BUDGETS,
            'jobs': len(jobs), 'source_manifest_sha256': sha256(SOURCE), 'binary_sha256': sha256(BINARY),
            'source_tree': '949c0e3d77b59231a04f6c6305b34a6a76b31b12',
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'workers': 1, 'rss_cap_gb': 4}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_DUMP_UNITS='1', MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
           str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(OUT / 'wins')]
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
