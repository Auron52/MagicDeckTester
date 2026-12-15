#!/usr/bin/env python3
"""Isolate A's scalar walk widening on Dragonstorm seed 1534904."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm1534904-walk-extra-ablation-20261215'
BINARY = ROOT / 'build/Release/mtg'
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-pass-cost-complete'
CONTROLS = {
    'old_default': ('old_on', None),
    'old_walk_off': ('old_on', '0'),
    'a_default': ('trial_on', None),
    'a_walk_on': ('trial_on', '1'),
    'a_walk_off': ('trial_on', '0'),
}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    assert commit == '0b90c0aa9a53759331a3e8353aace18bfd28284d', commit
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    OUT.mkdir(parents=True)
    meta = {'source_commit': commit, 'source_tree': tree, 'binary_sha256': sha256(BINARY),
            'controls': {}}
    for label, (source_label, walk_flag) in CONTROLS.items():
        dest = OUT / label
        dest.mkdir()
        manifest = json.loads((SOURCE / source_label / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1 and manifest['jobs'][0]['seed'] == 1534904
        manifest['jobs'][0]['name'] = label + '__Dragonstorm_1534904'
        (dest / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1',
                   MTG_MANA_SOLVER_PLAY_STATS='1',
                   MTG_LA_PASS_TRACE='1534904', MTG_LA_PASS_TRACE_TURN='2',
                   MTG_LA_CAND_TRACE='1534904', MTG_LA_CAND_TRACE_TURN='2')
        if walk_flag is not None:
            env['MTG_AUGMENT_WALK_EXTRA'] = walk_flag
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=out, stderr=err)
        stderr = (dest / 'batch.err').read_text()
        name = manifest['jobs'][0]['name']
        win = (dest / 'wins' / (name + '.wins')).read_text().split()
        units = (dest / 'wins' / (name + '.units')).read_text().split()
        result = {'exit': rc, 'flags': {key: value for key, value in env.items() if key.startswith('MTG_')},
                  'win_turn': int(win[1]), 'digest': win[2], 'units': int(units[1]),
                  'fd_count': stderr.count('[fd-diverge]')}
        meta['controls'][label] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, result['win_turn'], result['digest'], result['units'], 'FD', result['fd_count'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
