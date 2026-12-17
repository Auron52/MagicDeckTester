#!/usr/bin/env python3
"""Same-PGO-binary, one-seed isolation of the published Blood Sun 1541874 loss.

usage: run-...py <label> [EXTRA_ENV=VAL ...]
Arms 'off' and 'sidecar' use the exact published-screen flags with the compound
switches 0/1. Extra KEY=VAL arguments add trace flags (print-only) for both arms.
"""

import copy
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
PUBLISHED = ROOT / 'narrow-compound-isolated-walker-published-sidecar'
SOURCE = Path(os.environ.get('BS_SOURCE', '/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-compound-sidecar-20261217'))
BINARY = Path(os.environ.get('BS_BINARY', str(SOURCE / 'build/PGO/mtg')))
SEED = 1541874


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    label = sys.argv[1]
    extra = dict(arg.split('=', 1) for arg in sys.argv[2:])
    out = ROOT / f'bloodsun1541874-{label}'
    assert not out.exists(), out
    published = json.loads((PUBLISHED / 'meta.json').read_text())
    assert published['status'] == 'ENGINE_COMPLETE'
    job = next(j for j in json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
               if j['name'] == 'trial__BloodSun_alpha_bloom_c87')
    assert job['seed'] == job['game_index'] == 1541870
    job = copy.deepcopy(job)
    job.update(name='bloodsun__1541874', games=1, seed=SEED, game_index=SEED)
    flags = published['flags'].copy()
    flags['MTG_RSS_CAP_GB'] = '6'
    flags.update(extra)
    out.mkdir(parents=True)
    (out / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    result = {'source_tree': subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip(),
              'binary': str(BINARY), 'binary_sha256': sha(BINARY), 'extra': extra,
              'published_manifest_sha256': published['manifest_sha256'],
              'manifest_sha256': sha(out / 'manifest.json'), 'arms': {}}
    arms = os.environ.get('BS_ARMS', 'off,sidecar').split(',')
    for arm_name in arms:
        enabled = '1' if arm_name == 'sidecar' else '0'
        arm = out / arm_name
        arm.mkdir()
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        for k in ('MTG_MANA_COMPOUND_EARLY', 'MTG_MANA_COMPOUND_SIDECAR', 'MTG_MANA_COMPOUND_NOW_ONLY'):
            env[k] = enabled
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            run = subprocess.run([str(BINARY), '--batch', str(out / 'manifest.json'),
                                  '--threads', '1', '--game-log-dir', str(arm / 'wins')],
                                 cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert run.returncode == 0, (arm_name, run.returncode)
        win = (arm / 'wins/bloodsun__1541874.wins').read_text().strip().split()
        unit = (arm / 'wins/bloodsun__1541874.units').read_text().strip().split()
        assert win[0] == unit[0] == str(SEED)
        result['arms'][arm_name] = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1]),
                                    'flags': {k: env[k] for k in sorted(env) if k.startswith('MTG_')}}
        print(arm_name, result['arms'][arm_name]['wt'], win[2], unit[1], flush=True)
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
