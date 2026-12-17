#!/usr/bin/env python3
"""Trace the depth-one stream decision that moves Treefolk 1541796."""

import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
OUT = ROOT / 'narrow-slotbound-treefolk-trace'
BASE = ROOT / 'narrow-slotbound-depth1-all-new-losses'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    source_meta = json.loads((BASE / 'meta.json').read_text())
    assert source_meta['status'] == 'ENGINE_COMPLETE'
    assert source_meta['binary_sha256'] == sha(BINARY)
    jobs = json.loads((BASE / 'manifest.json').read_text())['jobs']
    job = next(j for j in jobs if j['name'] == 'depth1__Treefolk_1541796')
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    result = {'status': 'RUNNING', 'source_tree': TREE, 'binary_sha256': sha(BINARY),
              'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
              'arms': {}}
    for label, overrides in [('stream', {}), ('no_stream', {'MTG_MANA_WAVE_CADENCE': '0'})]:
        arm = OUT / label
        arm.mkdir()
        flags = dict(source_meta['flags'], MTG_RSS_CAP_GB='6')
        flags.update(overrides)
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                   '--game-log-dir', str(arm / 'wins'),
                                   '--game-trace-dir', str(arm / 'trace')],
                                  cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert proc.returncode == 0
        win = (arm / 'wins' / (job['name'] + '.wins')).read_text().split()
        traces = list((arm / 'trace').glob('*.json'))
        assert len(traces) == 1
        result['arms'][label] = {'flags': flags, 'wt': int(win[1]), 'digest': win[2],
                                 'trace_sha256': sha(traces[0]), 'trace_file': traces[0].name}
        print(label, win[1], win[2], traces[0].name, flush=True)
    result['status'] = 'COMPLETE'
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
