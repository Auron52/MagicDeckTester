#!/usr/bin/env python3
"""Print-only projected-line trace for the pinned EDF 1534977 depth-8 pair."""

import hashlib
import json
import os
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'edf1534977-fsw-path-line'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SOURCES = {
    'old': BASE / 'edf1534977-old-d8-control',
    'A': BASE / 'full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977',
}
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1',
    'MTG_MANA_SOLVER_PLAY_STATS': '1',
    'MTG_FSW_TRACE': '1', 'MTG_FSW_TURN': '2',
    'MTG_FSW_PATH': '1', 'MTG_FSW_BOARD': '1', 'MTG_FSW_LINE': '1',
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not OUT.exists(), OUT
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'],
                                   cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    OUT.mkdir()
    results = {}
    for arm, source in SOURCES.items():
        source_result = json.loads((source / 'result.json').read_text())
        reference = source_result['old_depth8' if arm == 'old' else 'd8_replay']
        manifest = source / 'manifest.json'
        job = json.loads(manifest.read_text())['jobs'][0]
        assert job['seed'] == job['game_index'] == 1534977
        assert job['depth'] == 8 and job['budget_ms'] == 0
        folder = OUT / arm
        folder.mkdir()
        shutil.copy2(manifest, folder / 'manifest.json')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(FLAGS)
        cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '6', '--',
               str(BINARY), '--batch', str(folder / 'manifest.json'), '--threads', '1',
               '--game-log-dir', str(folder / 'wins')]
        with (folder / 'batch.out').open('w') as stdout, (folder / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
        assert rc == 0, (arm, rc)
        wins = folder / 'wins' / (job['name'] + '.wins')
        units = folder / 'wins' / (job['name'] + '.units')
        w = wins.read_text().split()
        u = units.read_text().split()
        assert w[0] == u[0] == '1534977'
        assert (int(w[1]), w[2], int(u[1])) == (
            reference['wt'], reference['digest'], reference['units'])
        lines = (folder / 'batch.err').read_text().splitlines()
        assert not any('[fd-diverge]' in line for line in lines)
        results[arm] = {'exit': rc, 'wt': int(w[1]), 'digest': w[2], 'units': int(u[1]),
                        'manifest_sha256': sha256(manifest),
                        'fsw_lines': sum('[fsw]' in line for line in lines),
                        'fsw_board_lines': sum('[fsw-board]' in line for line in lines),
                        'fsw_line_lines': sum('[fsw-line]' in line for line in lines),
                        'fsw_path_lines': sum('[fsw]' in line and '|' in line for line in lines)}
        print(arm, results[arm], flush=True)
    meta = {'status': 'COMPLETE', 'seed': 1534977, 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'flags': FLAGS, 'runs': results}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
