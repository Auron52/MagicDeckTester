#!/usr/bin/env python3
"""Same-PGO-binary, one-seed isolation of the published Mazes End loss."""

import copy
import hashlib
import json
import os
import subprocess
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
PUBLISHED = ROOT / 'narrow-compound-early-published'
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-compound-sidecar-20261217')
OUT = ROOT / 'narrow-compound-now-maze-fsw'
TREE = '962d9eb8509f6321d4541da4186e0a2a7f932ca7'
SEED = 1541424


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    published = json.loads((PUBLISHED / 'meta.json').read_text())
    assert published['status'] == 'ENGINE_COMPLETE'
    binary = SOURCE / 'build/Release/mtg'
    assert binary.exists()
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    job = next(j for j in json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
               if j['name'] == 'trial__MazesEnd_alpha_bloom_c42')
    assert job['seed'] == job['game_index'] == 1541420
    job = copy.deepcopy(job)
    job.update(name='maze__1541424', games=1, seed=SEED, game_index=SEED)
    manifest = {'same_seed_inflight': 0, 'jobs': [job]}
    flags = published['flags'].copy()
    flags['MTG_RSS_CAP_GB'] = os.environ['MTG_RSS_CAP_GB']
    flags['MTG_FD_TRACE'] = '1'
    flags['MTG_FSW_TRACE'] = '1'
    flags['MTG_FSW_TURN'] = '5'
    flags['MTG_MANA_WAVE_CADENCE'] = '0'
    OUT.mkdir(parents=True)
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    result = {'source_tree': TREE, 'binary_sha256': sha(binary),
              'published_manifest_sha256': published['manifest_sha256'],
              'manifest_sha256': sha(OUT / 'manifest.json'), 'arms': {}}
    for label, enabled in (('off', '0'), ('on', '1')):
        arm = OUT / label
        arm.mkdir()
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        env['MTG_MANA_COMPOUND_EARLY'] = enabled
        env['MTG_MANA_COMPOUND_SIDECAR'] = enabled
        env['MTG_MANA_COMPOUND_NOW_ONLY'] = enabled
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            run = subprocess.run([str(binary), '--batch', str(OUT / 'manifest.json'),
                                  '--threads', '1', '--game-log-dir', str(arm / 'wins')],
                                 cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert run.returncode == 0, (label, run.returncode)
        win = (arm / 'wins/maze__1541424.wins').read_text().strip().split()
        unit = (arm / 'wins/maze__1541424.units').read_text().strip().split()
        assert win[0] == unit[0] == str(SEED)
        result['arms'][label] = {'wt': int(win[1]), 'digest': win[2],
                                 'units': int(unit[1]), 'stdout_sha256': sha(arm / 'batch.out'),
                                 'stderr_sha256': sha(arm / 'batch.err')}
    published_win = next(line.split() for line in
                         (PUBLISHED / 'wins/trial__MazesEnd_alpha_bloom_c42.wins').read_text().splitlines()
                         if line.startswith(str(SEED) + ' '))
    assert (result['arms']['on']['wt'], result['arms']['on']['digest']) == (int(published_win[1]), published_win[2])
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result['arms'], indent=2), flush=True)


if __name__ == '__main__':
    main()
