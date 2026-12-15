#!/usr/bin/env python3
"""Reproduce the pinned A depth-8 EDF full-second-main diagnostic."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
HERE = Path(__file__).resolve().parent
BINARY = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/bpcomp1057/mtg-bpc1-dg')
EXPECTED_BINARY = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
EXPECTED_SOURCE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1',
    'MTG_MANA_SOLVER_PLAY_STATS': '1', 'MTG_FD_TRACE': '1',
    'MTG_EDF_M2': '1',
}


def main():
    assert hashlib.sha256(BINARY.read_bytes()).hexdigest() == EXPECTED_BINARY
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip() == EXPECTED_SOURCE
    folder = HERE / 'edf1534977-full-m2' / 'A'
    job = json.loads((folder / 'manifest.json').read_text())['jobs'][0]
    assert job['seed'] == job['game_index'] == 1534977
    assert job['depth'] == 8 and job['budget_ms'] == 0
    target = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf1534977-full-m2-recheck')
    assert not target.exists()
    target.mkdir()
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '6', '--',
           str(BINARY), '--batch', str(folder / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(target)]
    with (target / 'batch.out').open('w') as stdout, (target / 'batch.err').open('w') as stderr:
        rc = subprocess.call(cmd, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
    assert rc == 0, rc
    wins = (target / (job['name'] + '.wins')).read_text().split()
    units = (target / (job['name'] + '.units')).read_text().split()
    assert wins == ['1534977', '3', '7dbd5592fded06c8'], wins
    assert units == ['1534977', '417'], units
    assert '[fd-diverge]' not in (target / 'batch.err').read_text()
    print('PASS: A + EDF_M2=1 wins turn 3 in 417 units')


if __name__ == '__main__':
    main()
