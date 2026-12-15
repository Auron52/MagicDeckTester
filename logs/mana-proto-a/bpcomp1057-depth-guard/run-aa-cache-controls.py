#!/usr/bin/env python3
"""Replay five exact candidate AA d8 controls with an 8 GiB cache budget."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
PRIOR = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-d8'
OUT = S8 / 'bpcomp1057dg-aa-cache8-controls'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SEEDS = (1523453, 1523669, 1523850, 1523885, 1523948)


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 16, f'insufficient memory headroom: {available:.2f} GiB'
    jobs = []
    prior = {}
    for seed in SEEDS:
        archive = PRIOR / str(seed)
        meta = json.loads((archive / 'meta.json').read_text())
        assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
        assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
        assert meta['recovered'] is True and meta['result'] is not None
        manifest = json.loads((archive / 'manifest.json').read_text())
        assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['name'] == f'trial__AccomplishedAlchemist_{seed}_d8b0'
        assert job['seed'] == job['game_index'] == seed and job['games'] == 1
        assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile'] is True
        jobs.append(job)
        prior[str(seed)] = {'result': meta['result'],
                            'manifest_sha256': sha256(archive / 'manifest.json')}
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(),
            'scope': 'exact candidate AA d8 control replay at 8 GiB cache budget',
            'seeds': list(SEEDS), 'prior': prior,
            'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'manifest_sha256': sha256(OUT / 'manifest.json'),
            'workers': 1, 'rss_cap_gb': 8, 'mem_budget_mb': 8192,
            'available_gb_at_start': available,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1',
                                    'MTG_DVS_DEFER_DEPTH_GUARD': '1'}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1',
               MTG_DUMP_UNITS='1', MTG_MEM_BUDGET_MB='8192')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
           str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(OUT / 'wins'), '--game-trace-dir', str(OUT / 'traces')]
    try:
        with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
        meta.update(status='COMPLETE' if rc == 0 else 'FAILED',
                    engine_own_exit=rc, completed_utc=utcnow())
    except BaseException as exc:
        meta.update(status='FAILED', error=repr(exc), completed_utc=utcnow())
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'engine_own_exit': rc}), flush=True)


if __name__ == '__main__':
    main()
