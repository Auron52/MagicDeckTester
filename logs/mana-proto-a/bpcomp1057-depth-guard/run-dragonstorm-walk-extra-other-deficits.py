#!/usr/bin/env python3
"""Compare isolated scalar-walk ablation on the other Dragonstorm deficits."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm-walk-extra-other-deficits-20261215'
BINARY = ROOT / 'build/Release/mtg'
SOURCE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-budget-grid-complete/manifest.json'
SOURCE_COMMIT = '0b90c0aa9a53759331a3e8353aace18bfd28284d'
BINARY_SHA256 = '2200ea14c2d10568b8df51dde80e4c818e4c9c8879c95a06ed79ebb536d41d09'


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip() == SOURCE_COMMIT
    assert hashlib.sha256(BINARY.read_bytes()).hexdigest() == BINARY_SHA256
    source = json.loads(SOURCE.read_text())
    OUT.mkdir(parents=True)
    meta = {'source_commit': SOURCE_COMMIT, 'binary_sha256': BINARY_SHA256, 'controls': {}}
    for label, arm, walk_flag in (('old', 'old', None), ('a_default', 'trial', None),
                                  ('a_walk_off', 'trial', '0')):
        dest = OUT / label
        dest.mkdir()
        jobs = []
        for job in source['jobs']:
            if (job['budget_ms'] != 20 or job['seed'] not in (1525305, 1525413)
                    or not job['name'].startswith(arm + '__')):
                continue
            copy = dict(job)
            copy['name'] = label + '__Dragonstorm_' + str(job['seed'])
            jobs.append(copy)
        assert len(jobs) == 2 and {job['seed'] for job in jobs} == {1525305, 1525413}
        manifest = {'same_seed_inflight': 0, 'jobs': jobs}
        (dest / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
        if walk_flag is not None:
            env['MTG_AUGMENT_WALK_EXTRA'] = walk_flag
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
        rows = {}
        for job in jobs:
            name = job['name']
            win = (dest / 'wins' / (name + '.wins')).read_text().split()
            units = (dest / 'wins' / (name + '.units')).read_text().split()
            rows[str(job['seed'])] = {'win_turn': int(win[1]), 'digest': win[2], 'units': int(units[1])}
        result = {'exit': rc, 'flags': {key: value for key, value in env.items() if key.startswith('MTG_')},
                  'rows': rows, 'fd_count': (dest / 'batch.err').read_text().count('[fd-diverge]')}
        meta['controls'][label] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, result['rows'], 'FD', result['fd_count'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
