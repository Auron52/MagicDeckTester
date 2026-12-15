#!/usr/bin/env python3
"""Check the original arm at d8/b0 for sixth-block EDF seed 1534977."""

import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FULL = S8 / 'bpcomp1057dg-full-shipped-1534000'
TRIAL = BASE / 'full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977'
OUT = S8 / 'bpcomp1057dg-edf1534977-old-d8-control'
ARCHIVE = BASE / 'edf1534977-old-d8-control'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
MANIFEST_SHA = '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'
SEED = 1534977
DECK = 'EldraziDisplacerFlicker'
FLAGS = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
         'MTG_FD_ORACLE': '1', 'MTG_MANA_SOLVER_PLAY_STATS': '1', 'MTG_DUMP_UNITS': '1'}


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def row(path, count):
    found = [parts for line in path.read_text().splitlines()
             if len(parts := line.split()) == count and int(parts[0]) == SEED]
    assert len(found) == 1, path
    return found[0]


def preflight():
    assert not OUT.exists() and not ARCHIVE.exists()
    assert sha256(BINARY) == BINARY_SHA
    assert sha256(FULL / 'manifest.json') == MANIFEST_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'],
                                       cwd=CANDIDATE).strip()
    full_meta = json.loads((FULL / 'meta.json').read_text())
    assert full_meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    assert full_meta['source_tree'] == SOURCE_TREE and full_meta['binary_sha256'] == BINARY_SHA
    trial = json.loads((TRIAL / 'result.json').read_text())
    assert trial['target'] == f'{DECK}:{SEED}' and trial['engine_exit'] == 0
    assert trial['play']['old']['wt'] == 3 and trial['play']['trial']['wt'] == 4
    assert trial['d8_replay']['wt'] == 4 and trial['recovered'] is False
    receipt = json.loads((TRIAL / 'receipt.json').read_text())
    for name, expected in receipt.items():
        assert sha256(TRIAL / name) == expected, name
    chunk = (SEED - 1534000) // 10
    original = next(job for job in json.loads((FULL / 'manifest.json').read_text())['jobs']
                    if job['name'] == f'old__{DECK}_fresh_c{chunk}')
    win = row(FULL / 'wins' / (original['name'] + '.wins'), 3)
    units = row(FULL / 'wins' / (original['name'] + '.units'), 2)
    assert (int(win[1]), win[2], int(units[1])) == (
        trial['play']['old']['wt'], trial['play']['old']['digest'], trial['play']['old']['units'])
    job = {**original, 'name': f'old__{DECK}_{SEED}_d8b0', 'games': 1,
           'seed': SEED, 'game_index': SEED, 'depth': 8,
           'budget_ms': 0, 'ignore_play_profile': True}
    meminfo = Path('/proc/meminfo').read_text()
    available = int(next(line.split()[1] for line in meminfo.splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= 10, available
    return job, trial, available


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preflight', action='store_true')
    args = parser.parse_args()
    job, trial, available = preflight()
    print(json.dumps({'seed': SEED, 'old_play_wt': 3, 'trial_d8_wt': 4,
                      'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
                      'available_gib': available, 'output': str(OUT)}), flush=True)
    if args.preflight:
        return

    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0,
                                                   'jobs': [job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'seed': SEED,
            'arm': 'old', 'depth': 8, 'budget_ms': 0, 'workers': 1, 'rss_cap_gb': 6,
            'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'full_manifest_sha256': MANIFEST_SHA,
            'trial_recovery_receipt_sha256': sha256(TRIAL / 'receipt.json'),
            'runner_sha256': sha256(Path(__file__)), 'engine_flags': FLAGS,
            'available_gib_at_start': available}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '6', '--',
           str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(OUT / 'wins'), '--game-trace-dir', str(OUT / 'traces')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
    name = job['name']
    win_path, unit_path = (OUT / 'wins' / (name + suffix) for suffix in ('.wins', '.units'))
    assert win_path.exists() == unit_path.exists()
    replay = None
    if win_path.exists():
        win, unit = row(win_path, 3), row(unit_path, 2)
        replay = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
    err = (OUT / 'batch.err').read_text()
    assert len(re.findall(r'depth=8 budget=0ms source=cli', err)) == 1
    fd_lines = [line for line in err.splitlines() if '[fd-diverge]' in line]
    meta.update(status='COMPLETE' if rc == 0 and replay else 'FAILED',
                completed_utc=utcnow(), engine_exit=rc, result=replay,
                fd_lines=fd_lines, original_play=trial['play']['old'])
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    ARCHIVE.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(OUT / name, ARCHIVE / name)
    for name in ('wins', 'traces'):
        if (OUT / name).exists():
            shutil.copytree(OUT / name, ARCHIVE / name)
    (ARCHIVE / 'result.json').write_text(json.dumps(
        {'seed': SEED, 'original_play': trial['play']['old'],
         'A_depth8': trial['d8_replay'], 'old_depth8': replay,
         'engine_exit': rc, 'fd_lines': fd_lines}, indent=2) + '\n')
    (ARCHIVE / 'receipt.json').write_text(json.dumps({
        str(path.relative_to(ARCHIVE)): sha256(path)
        for path in sorted(ARCHIVE.rglob('*')) if path.is_file()}, indent=2) + '\n')
    print(json.dumps({'engine_exit': rc, 'old_depth8': replay,
                      'A_depth8': trial['d8_replay'], 'fd_count': len(fd_lines)}), flush=True)


if __name__ == '__main__':
    main()
