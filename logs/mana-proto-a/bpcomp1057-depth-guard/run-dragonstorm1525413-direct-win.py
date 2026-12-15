#!/usr/bin/env python3
"""Compare the immediate-win candidate menus on Dragonstorm seed 1525413."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm1525413-direct-win-20261215'
BINARY = ROOT / 'build/Release/mtg'
COMMIT = 'fe868cf6f9356d1e0b3725810bbbce87b3fb2e0c'
MANIFEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1525000-complete/manifest.json'
ARMS = {
    'old': {},
    'a_default': {},
    'a_gate_apex': {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '0',
                    'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'},
    'a_emit_gate_pay': {'MTG_AUGMENT_EMIT_GATE_PAY': '1',
                        'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'},
}


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip() == COMMIT
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    source = json.loads(MANIFEST.read_text())['jobs']
    templates = {job['name'].split('__')[0]: job for job in source
                 if job['name'].split('__')[1].startswith('Dragonstorm_')
                 and job['seed'] <= 1525413 < job['seed'] + job['games']}
    assert set(templates) == {'old', 'trial'}
    OUT.mkdir(parents=True)
    meta = {'source_commit': COMMIT, 'source_tree': tree,
            'binary_sha256': hashlib.sha256(BINARY.read_bytes()).hexdigest(),
            'source_manifest_sha256': hashlib.sha256(MANIFEST.read_bytes()).hexdigest(),
            'seed': 1525413, 'turn': 4, 'arms': {}}
    for arm, extra in ARMS.items():
        dest = OUT / arm
        dest.mkdir()
        job = dict(templates['old' if arm == 'old' else 'trial'])
        job.update(name=arm + '__Dragonstorm_1525413', games=1,
                   seed=1525413, game_index=1525413)
        (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1',
                   MTG_MANA_DIRECT_WIN_TRACE='1525413', MTG_MANA_DIRECT_WIN_TRACE_TURN='4')
        env.update(extra)
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins'), '--game-trace-dir', str(dest / 'traces')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
        wins = (dest / 'wins' / (job['name'] + '.wins')).read_text().split()
        units = (dest / 'wins' / (job['name'] + '.units')).read_text().split()
        stderr = (dest / 'batch.err').read_text()
        result = {'exit': rc, 'flags': {k: v for k, v in env.items() if k.startswith('MTG_')},
                  'row': {'wt': int(wins[1]), 'digest': wins[2], 'units': int(units[1])},
                  'fd_count': stderr.count('[fd-diverge]'),
                  'menu_lines': stderr.count('[mana-direct-win]')}
        meta['arms'][arm] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(arm, result, flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
