#!/usr/bin/env python3
"""Same-binary reserve ablation on the fresh Blood Sun A gain."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bp-wave-balanced-20261216')
FRESH = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-bloodsun-reserve-ablation')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = 'b686d64021ee8da4d445dd80f13f443af61205f5'
SEED = 1542373


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    assert fresh_meta['source_tree'] == TREE
    assert fresh_meta['binary_sha256'] == sha256(BINARY)
    jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    matches = [j for j in jobs if j['name'].startswith('trial__BloodSun_alpha_bloom_c')
               and j['seed'] <= SEED < j['seed'] + j['games']]
    assert len(matches) == 1
    source_job = dict(matches[0])
    source_job['seed'] = source_job['game_index'] = SEED
    source_job['games'] = 1
    flags = dict(fresh_meta['flags'])
    flags['MTG_RSS_CAP_GB'] = '12'
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': fresh_meta['source_commit'], 'binary_sha256': sha256(BINARY),
            'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'runner_sha256': sha256(Path(__file__)), 'flags': flags, 'workers': 1, 'seed': SEED}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, pct in [('reserve0', '0'), ('reserve10', '10')]:
        group = OUT / label
        group.mkdir()
        job = dict(source_job)
        job['name'] = f'{label}__BloodSun_{SEED}'
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(flags)
        env['MTG_BP_WAVE_RESERVE_PCT'] = pct
        cmd = [str(BINARY), '--batch', str(manifest), '--threads', '1',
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
