#!/usr/bin/env python3
"""Isolate the two shared breakpoint flags on the fresh Dragonstorm losses."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-dragonstorm-frozen/manifest.json'
OUT = S8 / 'bpcomp1057dg-dragonstorm-ablation-explicit'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
FLAGS = {
    'none': {'MTG_BP_DEV_SEQ_ALL': '0', 'MTG_DVS_DEFER_DEPTH_GUARD': '0'},
    'seq': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '0'},
    'guard': {'MTG_BP_DEV_SEQ_ALL': '0', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
    'both': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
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
    assert sha256(BINARY) == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip()
    assert tree == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    source = json.loads(SOURCE.read_text())
    assert source['same_seed_inflight'] == 0 and len(source['jobs']) == 4
    assert {job['seed'] for job in source['jobs']} == {1525305, 1525413}
    OUT.mkdir()
    meta = {'status': 'RUNNING', 'started_utc': utcnow(),
            'binary_sha256': sha256(BINARY), 'source_tree': tree,
            'source_manifest_sha256': sha256(SOURCE), 'workers': 1,
            'rss_cap_gb': 4, 'variants': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, flags in FLAGS.items():
        dest = OUT / label
        dest.mkdir()
        (dest / 'manifest.json').write_text(json.dumps(source, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_DUMP_UNITS='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_FD_ORACLE='1')
        env.update(flags)
        cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
               str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
               '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
        meta['variants'][label] = {'engine_exit': rc, 'flags': flags,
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
