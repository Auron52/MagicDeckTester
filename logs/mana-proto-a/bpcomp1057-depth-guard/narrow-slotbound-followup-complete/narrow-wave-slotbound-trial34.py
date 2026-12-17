#!/usr/bin/env python3
"""Same-source A trial comparison for the candidate's 34 earlier-win seeds."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
CONTROL = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-wave-slotbound-gains')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-wave-slotbound-trial34')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    source = CONTROL / 'candidate/manifest.json'
    jobs = json.loads(source.read_text())['jobs']
    assert len(jobs) == 34
    for job in jobs:
        job['name'] = job['name'].replace('candidate__', 'trial__', 1)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
    flags = json.loads((CONTROL / 'meta.json').read_text())['flags']
    flags.update(MTG_BP_DEPTH='1', MTG_BP_WAVE_RESERVE_PCT='10',
                 MTG_MANA_WAVE_CADENCE='0', MTG_MANA_WAVE_BURST='1',
                 MTG_MANA_WAVE_EARLY_PCT='0', MTG_BP_DEPTH_ONLY_TURN='0',
                 MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='0', MTG_BP_WAVE_RESERVE_MAX_SLOTS='0')
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
            'source_tree': TREE, 'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'binary_sha256': sha(BINARY), 'source_manifest_sha256': sha(source),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'flags': flags, 'workers': 2, 'games': 34}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '2',
                                 '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE,
                                env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, flush=True)
        rc = proc.wait()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    meta['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    assert rc == 0


if __name__ == '__main__':
    main()
