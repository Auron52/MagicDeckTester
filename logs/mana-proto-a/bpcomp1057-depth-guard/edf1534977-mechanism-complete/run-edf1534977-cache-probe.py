#!/usr/bin/env python3
"""Pin EDF 1534977 cache ablations and per-decision search-pass trace."""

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
OUT = S8 / 'edf1534977-cache-probe'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SOURCES = {
    'old': BASE / 'edf1534977-old-d8-control',
    'A': BASE / 'full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977',
}
CASES = {
    'old_control': ('old', {}),
    'A_control': ('A', {}),
    'A_game_cache_off': ('A', {'MTG_GAME_LINE_CACHE': '0'}),
    'A_game_cache_verify': ('A', {'MTG_GAME_LINE_CACHE_VERIFY': '1'}),
}
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1',
    'MTG_MANA_SOLVER_PLAY_STATS': '1', 'MTG_P16_TRACE': '1',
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
    for label, (arm, overrides) in CASES.items():
        source = SOURCES[arm]
        source_result = json.loads((source / 'result.json').read_text())
        reference = source_result['old_depth8' if arm == 'old' else 'd8_replay']
        manifest = source / 'manifest.json'
        job = json.loads(manifest.read_text())['jobs'][0]
        assert job['seed'] == job['game_index'] == 1534977
        assert job['depth'] == 8 and job['budget_ms'] == 0
        folder = OUT / label
        folder.mkdir()
        shutil.copy2(manifest, folder / 'manifest.json')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(FLAGS)
        env.update(overrides)
        cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '6', '--',
               str(BINARY), '--batch', str(folder / 'manifest.json'), '--threads', '1',
               '--game-log-dir', str(folder / 'wins')]
        with (folder / 'batch.out').open('w') as stdout, (folder / 'batch.err').open('w') as stderr:
            rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
        assert rc == 0, (label, rc)
        wins = folder / 'wins' / (job['name'] + '.wins')
        units = folder / 'wins' / (job['name'] + '.units')
        w = wins.read_text().split()
        u = units.read_text().split()
        assert w[0] == u[0] == '1534977'
        row = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
        if not overrides:
            assert row == reference, (label, row, reference)
        lines = (folder / 'batch.err').read_text().splitlines()
        assert not any('[fd-diverge]' in line for line in lines)
        results[label] = {'arm': arm, 'flags': overrides, 'engine_exit': rc,
                          'row': row, 'manifest_sha256': sha256(manifest),
                          'p16_lines': [line for line in lines if line.startswith('[p16]')],
                          'game_cache_disagreements': [line for line in lines
                                                       if '[game-line-cache]' in line and 'disagree' in line]}
        print(label, row, 'p16', len(results[label]['p16_lines']), flush=True)
    meta = {'status': 'COMPLETE', 'seed': 1534977, 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'common_flags': FLAGS, 'runs': results}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
