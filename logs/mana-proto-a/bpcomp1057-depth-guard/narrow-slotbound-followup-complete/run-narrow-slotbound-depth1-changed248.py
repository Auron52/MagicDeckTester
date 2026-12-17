#!/usr/bin/env python3
"""PGO depth-one replay of all 248 known changed-win-turn witnesses."""

import datetime
import hashlib
import io
import json
import os
import subprocess
import tarfile
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-reserve-changed248/runs.tar.gz'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-changed248')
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
    with tarfile.open(ARCHIVE, 'r:gz') as tar:
        member = tar.extractfile('bp-wave-reserve-changed248/reserve10/manifest.json')
        assert member is not None
        source_manifest = member.read()
        member = tar.extractfile('bp-wave-reserve-changed248/meta.json')
        assert member is not None
        prior_meta = member.read()
    jobs = json.load(io.BytesIO(source_manifest))['jobs']
    assert len(jobs) == 248 and all(job['games'] == 1 for job in jobs)
    for job in jobs:
        job['name'] = job['name'].replace('trial__reserve10__', 'candidate__', 1)
        assert job['name'].startswith('candidate__')
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = json.loads((MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete/meta.json').read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='6', MTG_BP_DEPTH='1', MTG_BP_DEPTH_ONLY_TURN='0',
                 MTG_MANA_WAVE_TAIL='0', MTG_MANA_WAVE_CADENCE='3',
                 MTG_MANA_WAVE_BURST='16', MTG_MANA_WAVE_EARLY_PCT='1',
                 MTG_BP_WAVE_RESERVE_PCT='10', MTG_BP_WAVE_RESERVE_MAX_TURN='0',
                 MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='1',
                 MTG_BP_WAVE_RESERVE_MAX_SLOTS='4')
    env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary_sha256': sha(BINARY), 'pgo_trained_on': 'suite',
            'archive_sha256': sha(ARCHIVE),
            'prior_manifest_sha256': hashlib.sha256(source_manifest).hexdigest(),
            'prior_meta_sha256': hashlib.sha256(prior_meta).hexdigest(),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'flags': flags, 'workers': 1, 'jobs': 248}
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
