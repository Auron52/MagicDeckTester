#!/usr/bin/env python3
"""Replay the remaining Dragonstorm/Jumbo finite-budget losses with action traces."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'failing-play-traces-next-20261215'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
CASES = [('full-shipped-1534000-complete', 'Dragonstorm', 1534904),
         ('full-shipped-1533000-complete', 'JumboCactuar', 1533316)]
FLAGS = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
         'MTG_DUMP_UNITS': '1', 'MTG_FD_ORACLE': '1'}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'],
                                   cwd=MAIN / '../mana-proto-a-fd', text=True).strip() == SOURCE_TREE
    jobs = []
    hashes = {}
    for archive, deck, seed in CASES:
        path = BASE / archive / 'manifest.json'
        hashes[archive] = sha256(path)
        source = json.loads(path.read_text())['jobs']
        selected = [job for job in source if job['name'].split('__', 1)[1].startswith(deck + '_')
                    and job['seed'] <= seed < job['seed'] + job['games']]
        assert len(selected) == 2 and {job['name'].split('__', 1)[0] for job in selected} == {'old', 'trial'}
        for job in selected:
            assert job['max_turns'] == 8 and 'depth' not in job and 'budget_ms' not in job
            replay = dict(job)
            replay['name'] = f"{job['name']}_{seed}"
            replay['seed'] = replay['game_index'] = seed
            replay['games'] = 1
            jobs.append(replay)
    manifest = {'same_seed_inflight': 0, 'jobs': jobs}
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'source_manifests_sha256': hashes, 'manifest_sha256': sha256(OUT / 'manifest.json'),
            'flags': FLAGS, 'jobs': len(jobs), 'seeds': [case[2] for case in CASES]}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    command = ['bash', 'scripts/box_lane.sh', '--slots', '2', '--cap-gb', '4', '--',
               str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '2',
               '--game-log-dir', str(OUT / 'wins'), '--game-trace-dir', str(OUT / 'traces')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        run = subprocess.run(command, cwd=MAIN, env=env, stdout=stdout, stderr=stderr)
    meta['engine_exit'] = run.returncode
    meta['status'] = 'ENGINE_COMPLETE' if run.returncode == 0 else 'ENGINE_FAILED'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', run.returncode, 'output', OUT)
    assert run.returncode == 0


if __name__ == '__main__':
    main()
