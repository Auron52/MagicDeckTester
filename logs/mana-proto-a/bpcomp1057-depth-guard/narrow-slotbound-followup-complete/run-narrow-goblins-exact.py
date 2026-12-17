#!/usr/bin/env python3
"""Verify current-source Goblins recovery at depth 8 with unlimited budget."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-recover/Goblins-1526322/manifest.json')
FLAGS = ROOT / 'narrow-slotbound-depth1-published/meta.json'
OUT = ROOT / 'narrow-slotbound-goblins-exact'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    base_meta = json.loads(FLAGS.read_text())
    assert base_meta['status'] == 'ENGINE_COMPLETE' and base_meta['binary_sha256'] == sha(BINARY)
    jobs = json.loads(BASE.read_text())['jobs']
    assert len(jobs) == 1 and jobs[0]['name'] == 'trial__Goblins_1526322_d8b0'
    job = jobs[0]
    job.update(name='exact__Goblins_1526322', depth=8, budget_ms=0, ignore_play_profile=True)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    flags = dict(base_meta['flags'], MTG_RSS_CAP_GB='12')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'binary_sha256': sha(BINARY), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'flags': flags, 'workers': 1,
            'expected_play_wt': 3, 'source_manifest_sha256': sha(BASE)}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                 '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE,
                                env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, flush=True)
        rc = proc.wait()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    assert rc == 0
    win = (OUT / 'wins' / (job['name'] + '.wins')).read_text().split()
    assert int(win[0]) == job['seed']
    result = {'status': 'COMPLETE', 'source_tree': TREE, 'binary_sha256': sha(BINARY),
              'seed': job['seed'], 'win_turn': int(win[1]), 'digest': win[2],
              'expected_play_wt': 3, 'recovers': 0 < int(win[1]) <= 3}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(result, flush=True)


if __name__ == '__main__':
    main()
