#!/usr/bin/env python3
"""Trace the fresh Cyclone decision displaced by wave cadence."""

import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = ROOT / 'narrow-depth1-cyclone1542744'
OUT = ROOT / 'narrow-cyclone1542744-trace'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    source_result = json.loads((BASE / 'result.json').read_text())
    assert source_result['status'] == 'COMPLETE' and source_result['binary_sha256'] == sha(BINARY)
    manifest = BASE / 'depth1/manifest.json'
    jobs = json.loads(manifest.read_text())['jobs']
    assert len(jobs) == 1 and jobs[0]['seed'] == 1542744
    OUT.mkdir(parents=True)
    result = {'status': 'RUNNING', 'source_tree': TREE, 'binary_sha256': sha(BINARY),
              'source_result_sha256': sha(BASE / 'result.json'),
              'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
              'arms': {}}
    for label in ('depth1', 'no_stream'):
        arm = OUT / label
        arm.mkdir()
        flags = dict(next(row['flags'] for row in source_result['rows'] if row['arm'] == label))
        flags['MTG_RSS_CAP_GB'] = '6'
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                   '--game-log-dir', str(arm / 'wins'),
                                   '--game-trace-dir', str(arm / 'trace')],
                                  cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert proc.returncode == 0
        win = (arm / 'wins' / (jobs[0]['name'] + '.wins')).read_text().split()
        traces = list((arm / 'trace').glob('*.json'))
        assert len(traces) == 1
        result['arms'][label] = {'flags': flags, 'wt': int(win[1]), 'digest': win[2],
                                 'trace_sha256': sha(traces[0]), 'trace_file': traces[0].name}
        print(label, win[1], win[2], traces[0].name, flush=True)
    result['status'] = 'COMPLETE'
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
