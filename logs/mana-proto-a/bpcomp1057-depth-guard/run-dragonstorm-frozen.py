#!/usr/bin/env python3
"""Replay the two fresh Dragonstorm losses on frozen i137 and the candidate."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1525000-complete/manifest.json'
OUT = S8 / 'bpcomp1057dg-dragonstorm-frozen'
SEEDS = (1525305, 1525413)
ARMS = {
    'candidate': (CANDIDATE, S8 / 'bpcomp1057/mtg-bpc1-dg',
                  'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4',
                  '949c0e3d77b59231a04f6c6305b34a6a76b31b12',
                  {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}),
    'frozen': (MAIN, S8 / 'mtg-i137-fd',
               '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af',
               'af72a96edba169359c4d9b0ca5653be1109c6c9a', {}),
}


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
    assert sha256(SOURCE) == 'b02b63dc7dcb9ac20076032ec33404722ddbebb03e8a5fc82aadf8a63d99e8ef'
    source = json.loads(SOURCE.read_text())
    jobs = []
    for seed in SEEDS:
        chunk = (seed - 1525000) // 10
        for arm in ('old', 'trial'):
            name = f'{arm}__Dragonstorm_fresh_c{chunk}'
            template = next(job for job in source['jobs'] if job['name'] == name)
            job = dict(template, games=1, seed=seed, game_index=seed)
            jobs.append(job)
    assert len(jobs) == 4 and len({job['name'] for job in jobs}) == 4
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'seeds': SEEDS,
            'source_manifest_sha256': sha256(SOURCE), 'jobs': len(jobs),
            'workers': 1, 'rss_cap_gb': 4, 'arms': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, (worktree, binary, binary_sha, source_tree, shared_flags) in ARMS.items():
        assert sha256(binary) == binary_sha, label
        tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=worktree, text=True).strip()
        assert tree == source_tree, label
        dest = OUT / label
        dest.mkdir()
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_DUMP_UNITS='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_FD_ORACLE='1')
        env.update(shared_flags)
        cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
               str(binary), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
               '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=worktree, env=env, stdout=stdout, stderr=stderr)
        meta['arms'][label] = {'engine_exit': rc, 'binary_sha256': binary_sha,
                               'source_tree': source_tree, 'shared_flags': shared_flags,
                               'completed_utc': utcnow()}
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        if rc != 0:
            meta['status'] = 'FAILED'
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            raise SystemExit(rc)
    meta.update(status='ENGINE_COMPLETE', completed_utc=utcnow())
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
