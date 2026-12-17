#!/usr/bin/env python3
"""Candidate depth-8 controls: nine A-later recoveries and three EDF gains."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
RECOVER = ROOT / 'bp-wave-balanced-positive-fresh1542000-recover-complete/manifest.json'
EDF = MAIN / 'logs/mana-proto-a/bpcomp1057-edf-focused/all-d8/manifest.json'
FRESH_META = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-exact-controls')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    jobs = json.loads(RECOVER.read_text())['jobs']
    assert len(jobs) == 9
    edf = json.loads(EDF.read_text())['jobs']
    edf = [job for job in edf if job['name'].startswith('trial__')
           and job['seed'] in (1519243, 1519309, 1519700)]
    assert len(edf) == 3
    for job in jobs + edf:
        job['name'] = 'candidate__' + job['name'].split('__', 1)[1]
    jobs.extend(edf)
    assert len({job['name'] for job in jobs}) == 12
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = json.loads(FRESH_META.read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='12', MTG_BP_DEPTH='1', MTG_BP_DEPTH_ONLY_TURN='0',
                 MTG_MANA_WAVE_TAIL='0', MTG_MANA_WAVE_CADENCE='3',
                 MTG_MANA_WAVE_BURST='16', MTG_MANA_WAVE_EARLY_PCT='1',
                 MTG_BP_WAVE_RESERVE_PCT='10', MTG_BP_WAVE_RESERVE_MAX_TURN='0',
                 MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='1',
                 MTG_BP_WAVE_RESERVE_MAX_SLOTS='4')
    env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary_sha256': sha(BINARY),
            'recover_manifest_sha256': sha(RECOVER), 'edf_manifest_sha256': sha(EDF),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'flags': flags, 'workers': 1, 'jobs': 12}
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


if __name__ == '__main__':
    main()
