#!/usr/bin/env python3
"""Focused same-binary comparison of known-slot bound with the candidate stream."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
PROBE = ROOT / 'narrow-depth2-probe-complete/focused/depth1/manifest.json'
FRESH = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-wave-slotbound-focused')
BINARY = SOURCE / 'build/Release/mtg'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    source_jobs = json.loads(PROBE.read_text())['jobs']
    assert len(source_jobs) == 7
    flags = dict(json.loads(FRESH.read_text())['flags'])
    flags.update(MTG_RSS_CAP_GB='12', MTG_BP_DEPTH='1', MTG_BP_WAVE_RESERVE_PCT='0')
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip(),
            'binary_sha256': sha256(BINARY), 'source_manifest_sha256': sha256(PROBE),
            'fresh_meta_sha256': sha256(FRESH), 'runner_sha256': sha256(Path(__file__)),
            'flags': flags, 'workers': 2}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, cadence, burst, depth, reserve, cap, maxturn in [
        ('reserve0', 3, 16, 2, 0, 1, 0),
        ('slots0', 3, 16, 2, 10, 1, 0),
        ('slots4', 3, 16, 2, 10, 1, 4),
        ('slots5', 3, 16, 2, 10, 1, 5),
        ('slots6', 3, 16, 2, 10, 1, 6),
        ('slots4uncapped', 3, 16, 2, 10, 0, 4)]:
        group = OUT / label
        group.mkdir()
        jobs = []
        for source in source_jobs:
            job = dict(source)
            job['name'] = f"{label}__{source['name'].split('__', 1)[1]}"
            jobs.append(job)
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
        env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
        env.update(flags)
        env['MTG_MANA_WAVE_TAIL'] = '0'
        env['MTG_MANA_WAVE_CADENCE'] = str(cadence)
        env['MTG_MANA_WAVE_BURST'] = str(burst)
        env['MTG_MANA_WAVE_EARLY_PCT'] = str(cap)
        env['MTG_BP_WAVE_RESERVE_MAX_TURN'] = '0'
        env['MTG_BP_WAVE_RESERVE_MAX_UNSCANNED'] = '1'
        env['MTG_BP_DEPTH_ONLY_TURN'] = '3'
        env['MTG_BP_WAVE_RESERVE_MAX_SLOTS'] = str(maxturn)
        env['MTG_BP_DEPTH'] = str(depth)
        env['MTG_BP_WAVE_RESERVE_PCT'] = str(reserve)
        cmd = [str(BINARY), '--batch', str(manifest), '--threads', '2',
               '--game-log-dir', str(group / 'wins')]
        with (group / 'batch.out').open('w') as stdout, (group / 'batch.err').open('w') as stderr:
            engine = subprocess.Popen(cmd, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
            meta[label + '_pid'] = engine.pid
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            print(label, 'pid', engine.pid, flush=True)
            rc = engine.wait()
        meta[label + '_exit'] = rc
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        assert rc == 0, (label, rc)
    meta['status'] = 'ENGINE_COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('complete', flush=True)


if __name__ == '__main__':
    main()
