#!/usr/bin/env python3
"""Same-PGO-binary late-wave comparison on seven controls and Treefolk."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = ROOT / 'narrow-slotbound-depth1-focused/depth1slots4/manifest.json'
FLAGS = ROOT / 'narrow-slotbound-depth1-published/meta.json'
TREEFOLK = ROOT / 'narrow-slotbound-depth1-all-new-losses/manifest.json'
OUT = ROOT / 'narrow-slotbound-depth1-tail3-focused'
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
    source_meta = json.loads(FLAGS.read_text())
    assert source_meta['status'] == 'ENGINE_COMPLETE' and source_meta['binary_sha256'] == sha(BINARY)
    jobs = json.loads(BASE.read_text())['jobs']
    treefolk_jobs = json.loads(TREEFOLK.read_text())['jobs']
    jobs.append(next(job for job in treefolk_jobs if job['name'] == 'depth1__Treefolk_1541796'))
    assert len(jobs) == 8 and all(job['games'] == 1 for job in jobs)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(source_meta['flags'], MTG_RSS_CAP_GB='6',
                 MTG_MANA_WAVE_CADENCE='0', MTG_MANA_WAVE_TAIL='3')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'binary_sha256': sha(BINARY), 'source_manifest_sha256': sha(BASE),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'flags': flags, 'workers': 1, 'jobs': len(jobs)}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                 '--game-log-dir', str(OUT / 'wins')],
                                cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, flush=True)
        rc = proc.wait()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    assert rc == 0
    result = {}
    for job in jobs:
        seed, turn, digest = (OUT / 'wins' / (job['name'] + '.wins')).read_text().split()
        assert int(seed) == job['seed']
        result[job['name']] = {'seed': int(seed), 'wt': int(turn), 'digest': digest}
        print(job['name'], turn, digest, flush=True)
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
