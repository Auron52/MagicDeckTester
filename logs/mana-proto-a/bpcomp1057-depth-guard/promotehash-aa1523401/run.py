#!/usr/bin/env python3
"""A-only depth-8/unlimited Alchemist 1523401 on the isolated promotion-index variant."""

import argparse
import datetime
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
VARIANT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-promotehash')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-oldaa-d8-1523401-cap24'
BINARY = VARIANT / 'build/Release/mtg'
BINARY_SHA = 'df02cab21f3b757df3362e213fd2cbecc04f73bd71aefd33b5015424529a50b9'
SOURCE_TREE = 'e4b0dd5d8126f931e8b0e9195e11cf4d8c439504'
VARIANT_COMMIT = 'b399ad4c3'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cap-gb', type=int, default=6, choices=(6, 12))
    args = parser.parse_args()
    out = S8 / f'promotehash-aa1523401-cap{args.cap_gb}'
    assert not out.exists(), out
    assert sha256(BINARY) == BINARY_SHA
    tree = subprocess.check_output(['git', 'rev-parse', f'{VARIANT_COMMIT}:src'], cwd=VARIANT, text=True).strip()
    assert tree == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=VARIANT).strip()
    predecessor = json.loads((SOURCE / 'meta.json').read_text())
    assert predecessor['status'] in ('RUNNING', 'COMPLETE', 'FAILED') and predecessor['seed'] == 1523401
    assert predecessor['play_old_wt'] == 4 and predecessor['play_A_wt'] == 5
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert len(manifest['jobs']) == 1
    job = manifest['jobs'][0]
    assert job['name'] == 'trial__AccomplishedAlchemist_1523401_d8b0'
    assert job['games'] == 1 and job['seed'] == job['game_index'] == 1523401
    assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile']
    mem = Path('/proc/meminfo').read_text()
    available = int(next(line.split()[1] for line in mem.splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 2 * args.cap_gb, f'insufficient memory headroom: {available:.2f} GiB'

    out.mkdir(exist_ok=False)
    local_manifest = out / 'manifest.json'
    local_manifest.write_bytes((SOURCE / 'manifest.json').read_bytes())
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'seed': 1523401,
            'variant_commit': VARIANT_COMMIT, 'variant_source_tree': SOURCE_TREE,
            'binary_sha256': BINARY_SHA, 'source_manifest_sha256': sha256(local_manifest),
            'source_candidate_binary_sha256': predecessor['binary_sha256'],
            'play_old_wt': 4, 'play_A_wt': 5, 'rss_cap_gb': args.cap_gb, 'workers': 1,
            'available_gb_at_launch': available,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'scope': 'exploratory isolated variant A-only depth-8/unlimited recovery; original candidate remains in flight'}
    (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1', MTG_FD_ORACLE='1',
               MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(args.cap_gb), '--',
           str(BINARY), '--batch', str(local_manifest), '--threads', '1',
           '--game-log-dir', str(out / 'wins'), '--game-trace-dir', str(out / 'traces')]
    with (out / 'batch.out').open('w') as stdout, (out / 'batch.err').open('w') as stderr:
        rc = subprocess.call(cmd, cwd=VARIANT, env=env, stdout=stdout, stderr=stderr)
    win = out / 'wins' / (job['name'] + '.wins')
    units = out / 'wins' / (job['name'] + '.units')
    assert win.exists() == units.exists(), 'partial win/unit pair'
    row = None
    if win.exists():
        w, u = win.read_text().split(), units.read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == 1523401
        row = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    err = (out / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 and row is not None else 'FAILED',
                engine_exit=rc, result=row, recovered=(row['wt'] <= 4) if row else None,
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', err)),
                fd_lines=[line for line in err.splitlines() if '[fd-diverge]' in line],
                completed_utc=utcnow())
    (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'status': meta['status'], 'exit': rc, 'result': row,
                      'recovered': meta['recovered'], 'FD': len(meta['fd_lines'])}), flush=True)


if __name__ == '__main__':
    main()
