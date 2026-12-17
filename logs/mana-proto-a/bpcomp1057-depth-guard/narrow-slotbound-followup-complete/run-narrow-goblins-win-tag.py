#!/usr/bin/env python3
"""Identify the winning plan origin in the global depth-two Goblins control."""

import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-recover/Goblins-1526322/manifest.json'
FLAGS = ROOT / 'narrow-slotbound-published/meta.json'
OUT = ROOT / 'narrow-goblins-win-tag'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    base_meta = json.loads(FLAGS.read_text())
    assert base_meta['status'] == 'ENGINE_COMPLETE' and base_meta['binary_sha256'] == sha(BINARY)
    assert base_meta['flags']['MTG_BP_DEPTH'] == '2'
    jobs = json.loads(BASE.read_text())['jobs']
    assert len(jobs) == 1 and jobs[0]['seed'] == 1526322
    job = dict(jobs[0], name='tag__Goblins_1526322')
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    flags = dict(base_meta['flags'], MTG_RSS_CAP_GB='6', MTG_FD_TRACE='1', MTG_BP_WAVE_PROBE='1')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                               '--game-log-dir', str(OUT / 'wins')],
                              cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
    assert proc.returncode == 0
    win = (OUT / 'wins' / (job['name'] + '.wins')).read_text().split()
    assert int(win[0]) == 1526322
    lines = (OUT / 'batch.err').read_text().splitlines()
    tags = [line for line in lines if line.startswith('[fd-plan] T') and 'mana_added=' in line]
    wave = [line for line in lines if line.startswith('[bp-waves]')]
    result = {'status': 'COMPLETE', 'source_tree': TREE, 'binary_sha256': sha(BINARY),
              'manifest_sha256': sha(manifest), 'source_manifest_sha256': sha(BASE),
              'runner_sha256': sha(Path(__file__)), 'win_turn': int(win[1]),
              'digest': win[2], 'fd_plan_tags': tags, 'bp_wave_probe': wave}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print('win', win[1], win[2], 'plan tags', len(tags), 'wave probe', len(wave), flush=True)
    for line in tags:
        print(line, flush=True)


if __name__ == '__main__':
    main()
