#!/usr/bin/env python3
"""Fresh paired 5,000-seed remeasure of the candidate's failing decks."""

import copy
import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-complete/manifest.json'
OUT = S8 / 'bpcomp1057dg-failing-decks-fresh-1527000'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BASE_SHA = 'b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
DECKS = ('Dragonstorm', 'Goblins')
SEED_BASE = 1527000
CHUNKS = 500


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
    assert sha256(BASE) == BASE_SHA and sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 24, f'insufficient memory headroom: {available:.2f} GiB'
    source = json.loads(BASE.read_text())
    assert source['same_seed_inflight'] == 0
    templates = {}
    for deck in DECKS:
        for arm in ('old', 'trial'):
            matches = [job for job in source['jobs']
                       if job['name'] == f'{arm}__{deck}_fresh_c0']
            assert len(matches) == 1
            job = matches[0]
            assert job['games'] == 10 and job['seed'] == job['game_index'] == 1526000
            assert 'budget_ms' not in job and 'depth' not in job
            templates[(deck, arm)] = job
    jobs = []
    for deck in DECKS:
        for chunk in range(CHUNKS):
            arms = ('old', 'trial') if chunk % 2 == 0 else ('trial', 'old')
            for arm in arms:
                job = copy.deepcopy(templates[(deck, arm)])
                job.update(name=f'{arm}__{deck}_fresh_c{chunk}',
                           seed=SEED_BASE + chunk * 10,
                           game_index=SEED_BASE + chunk * 10)
                jobs.append(job)
    assert len(jobs) == 2000 and sum(job['games'] for job in jobs) == 20000
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(),
            'scope': 'candidate fresh paired Dragonstorm and Goblins at shipped play settings',
            'source_manifest_sha256': BASE_SHA, 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'decks': list(DECKS), 'seed_base': SEED_BASE,
            'games_per_arm_per_deck': CHUNKS * 10, 'jobs': len(jobs),
            'games': 20000, 'workers': 2, 'rss_cap_gb': 8,
            'available_gb_at_start': available,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '2', '--cap-gb', '8', '--',
           str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '2',
           '--game-log-dir', str(OUT / 'wins')]
    try:
        with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
        meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_own_exit=rc,
                    completed_utc=utcnow())
    except BaseException as exc:
        meta.update(status='FAILED', error=repr(exc), completed_utc=utcnow())
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'engine_own_exit': rc}), flush=True)


if __name__ == '__main__':
    main()
